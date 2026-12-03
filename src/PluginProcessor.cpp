#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "params/ParameterIDs.h"
#include "params/Parameters.h"

#include <cmath>

namespace tekk
{
    namespace
    {
        const juce::Identifier stateType         { "TEKKFORGE_FX" };
        const juce::Identifier propStateVersion  { "stateVersion" };
        const juce::Identifier propPluginVersion { "pluginVersion" };
        const juce::Identifier propUiScale       { "uiScale" };
    }

    //==========================================================================
    void LevelData::update (const juce::AudioBuffer<float>& buffer, int numSamples, float rmsCoef) noexcept
    {
        const int chans = juce::jmin (buffer.getNumChannels(), maxChannels);
        numChannels.store (chans, std::memory_order_relaxed);

        if (numSamples <= 0)
            return;

        // Glaettung ueber den ganzen Block: coef^n
        const float blockCoef = 1.0f - std::pow (1.0f - rmsCoef, static_cast<float> (numSamples));

        for (int ch = 0; ch < chans; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            float pk = 0.0f;
            double sumSq = 0.0;

            for (int i = 0; i < numSamples; ++i)
            {
                const float a = std::abs (d[i]);
                pk = juce::jmax (pk, a);
                sumSq += static_cast<double> (d[i]) * d[i];
            }

            const auto idx = static_cast<size_t> (ch);
            const float ms = static_cast<float> (sumSq / numSamples);
            rmsState[idx] += (ms - rmsState[idx]) * blockCoef;
            rms[idx].store (std::sqrt (juce::jmax (0.0f, rmsState[idx])), std::memory_order_relaxed);

            if (pk > peak[idx].load (std::memory_order_relaxed))
                peak[idx].store (pk, std::memory_order_relaxed);

            if (pk > 1.0f)
                clipped.store (true, std::memory_order_relaxed);
        }
    }

    void LevelData::clear() noexcept
    {
        for (size_t i = 0; i < maxChannels; ++i)
        {
            peak[i].store (0.0f);
            rms[i].store (0.0f);
            rmsState[i] = 0.0f;
        }
        clipped.store (false);
    }

    //==========================================================================
    TekkforgeProcessor::BusesProperties TekkforgeProcessor::makeBusesProperties()
    {
        return BusesProperties()
            .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
            .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    }

    TekkforgeProcessor::TekkforgeProcessor()
        : AudioProcessor (makeBusesProperties()),
          apvts (*this, nullptr, stateType, createParameterLayout())
    {
        pInputGain    = apvts.getRawParameterValue (pid::inputGain);
        pOutputGain   = apvts.getRawParameterValue (pid::outputGain);
        pMix          = apvts.getRawParameterValue (pid::mix);
        pOversampling = apvts.getRawParameterValue (pid::oversampling);
        pBypass       = apvts.getRawParameterValue (pid::bypass);
        bypassParam   = apvts.getParameter (pid::bypass);

        jassert (pInputGain && pOutputGain && pMix && pOversampling && pBypass && bypassParam);

        auto get = [this] (const char* id)
        {
            auto* p = apvts.getRawParameterValue (id);
            jassert (p != nullptr);
            return p;
        };

        pSatOn = get (pid::satOn);
        pSatType = get (pid::satType);
        pSatDrive = get (pid::satDrive);
        pSatTone = get (pid::satTone);
        pSatMix = get (pid::satMix);

        auto getDist = [&get] (const pid::DistIds& ids)
        {
            return DistPtrs { get (ids.on), get (ids.type), get (ids.drive), get (ids.bias),
                              get (ids.preTilt), get (ids.postTone), get (ids.mix) };
        };
        pDistA = getDist (pid::distA);
        pDistB = getDist (pid::distB);

        pClipOn = get (pid::clipOn);
        pClipCeiling = get (pid::clipCeiling);
        pClipSoftness = get (pid::clipSoftness);
        pClipMix = get (pid::clipMix);

        apvts.state.setProperty (propUiScale, 1.0f, nullptr);

        updateLatencyFromParameter();
        startTimerHz (20);
    }

    TekkforgeProcessor::~TekkforgeProcessor()
    {
        stopTimer();
    }

    //==========================================================================
    bool TekkforgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto in  = layouts.getMainInputChannelSet();
        const auto out = layouts.getMainOutputChannelSet();

        if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
            return false;

        return in == out; // Mono -> Mono oder Stereo -> Stereo
    }

    void TekkforgeProcessor::updateLatencyFromParameter()
    {
        const int idx = juce::jlimit (0, TekkEngine::numOsFactors - 1, juce::roundToInt (pOversampling->load()));
        const int latency = engine.getLatencySamples (idx);

        if (latency != reportedLatency.load() || getLatencySamples() != latency)
        {
            setLatencySamples (latency);
            reportedLatency.store (latency);
        }

        latencyOsIndex.store (idx);
    }

    void TekkforgeProcessor::timerCallback()
    {
        // Message-Thread: Oversampling-Aenderung -> erst Latenz melden, dann Audio umschalten lassen.
        const int idx = juce::jlimit (0, TekkEngine::numOsFactors - 1, juce::roundToInt (pOversampling->load()));
        if (idx != latencyOsIndex.load())
            updateLatencyFromParameter();
    }

    void TekkforgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
        currentSampleRate.store (sampleRate);

        updateLatencyFromParameter();

        const int numChannels = juce::jmax (1, getMainBusNumOutputChannels());
        pushModuleParameters();
        engine.setParams ({ pInputGain->load(), pOutputGain->load(), pMix->load() * 0.01f,
                            pBypass->load() >= 0.5f, latencyOsIndex.load() });
        engine.prepare (sampleRate, samplesPerBlock, numChannels);

        // Nach prepare: Glaettungen direkt auf Zielwert, kein Hochfahren beim Start
        engine.getSaturation().snapParameters();
        engine.getDistortionA().snapParameters();
        engine.getDistortionB().snapParameters();
        engine.getClipper().snapParameters();

        // RMS-Glaettung ~300 ms
        rmsCoefPerSample = static_cast<float> (1.0 - std::exp (-1.0 / (0.3 * sampleRate)));
        inputLevels.clear();
        outputLevels.clear();
    }

    void TekkforgeProcessor::releaseResources()
    {
    }

    //==========================================================================
    void TekkforgeProcessor::runEngine (juce::AudioBuffer<float>& buffer, bool forceBypass)
    {
        juce::ScopedNoDenormals noDenormals;

        const int numSamples = buffer.getNumSamples();
        const int numIn  = getTotalNumInputChannels();
        const int numOut = getTotalNumOutputChannels();

        for (int ch = numIn; ch < numOut; ++ch)
            buffer.clear (ch, 0, numSamples);

        inputLevels.update (buffer, numSamples, rmsCoefPerSample);

        TekkEngine::Params p;
        p.inputGainDb  = pInputGain->load();
        p.outputGainDb = pOutputGain->load();
        p.mix          = pMix->load() * 0.01f;
        p.bypass       = forceBypass || pBypass->load() >= 0.5f;
        p.osIndex      = latencyOsIndex.load (std::memory_order_relaxed);
        engine.setParams (p);
        pushModuleParameters();

        engine.process (buffer);

        outputLevels.update (buffer, numSamples, rmsCoefPerSample);
    }

    void TekkforgeProcessor::pushModuleParameters() noexcept
    {
        auto on = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed) >= 0.5f; };
        auto val = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
        auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load (std::memory_order_relaxed)); };

        auto& sat = engine.getSaturation();
        sat.setEnabled (on (pSatOn));
        sat.setType (idx (pSatType));
        sat.setDriveDb (val (pSatDrive));
        sat.setTone (val (pSatTone) * 0.01f);
        sat.setMix (val (pSatMix) * 0.01f);

        auto pushDist = [&] (DistortionModule& d, const DistPtrs& p)
        {
            d.setEnabled (on (p.on));
            d.setType (idx (p.type));
            d.setDriveDb (val (p.drive));
            d.setBias (val (p.bias) * 0.01f);
            d.setPreTiltDb (val (p.preTilt));
            d.setPostToneDb (val (p.postTone));
            d.setMix (val (p.mix) * 0.01f);
        };
        pushDist (engine.getDistortionA(), pDistA);
        pushDist (engine.getDistortionB(), pDistB);

        auto& clip = engine.getClipper();
        clip.setEnabled (on (pClipOn));
        clip.setCeilingDb (val (pClipCeiling));
        clip.setSoftness (val (pClipSoftness) * 0.01f);
        clip.setMix (val (pClipMix) * 0.01f);
    }

    void TekkforgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        midi.clear();
        runEngine (buffer, false);
    }

    void TekkforgeProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        // Host-Bypass ohne Bypass-Parameter: trotzdem durch die Engine, damit das Signal
        // latenzkompensiert bleibt und weich umgeblendet wird.
        midi.clear();
        runEngine (buffer, true);
    }

    //==========================================================================
    juce::AudioProcessorEditor* TekkforgeProcessor::createEditor()
    {
        return new TekkforgeEditor (*this);
    }

    float TekkforgeProcessor::getUiScale() const
    {
        return static_cast<float> (apvts.state.getProperty (propUiScale, 1.0f));
    }

    void TekkforgeProcessor::setUiScale (float scale)
    {
        apvts.state.setProperty (propUiScale, juce::jlimit (0.75f, 2.0f, scale), nullptr);
    }

    //==========================================================================
    void TekkforgeProcessor::getStateInformation (juce::MemoryBlock& destData)
    {
        auto state = apvts.copyState();
        state.setProperty (propStateVersion, stateVersion, nullptr);
        state.setProperty (propPluginVersion, JucePlugin_VersionString, nullptr);

        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
    }

    void TekkforgeProcessor::setStateInformation (const void* data, int sizeInBytes)
    {
        const auto xml = getXmlFromBinary (data, sizeInBytes);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            return;

        auto tree = juce::ValueTree::fromXml (*xml);
        const int loadedVersion = static_cast<int> (tree.getProperty (propStateVersion, 0));

        // Neuere Version: laden, was passt. Unbekannte Parameter ignoriert der APVTS,
        // fehlende bleiben auf Default.
        migrateState (tree, loadedVersion);
        apvts.replaceState (tree);
    }

    void TekkforgeProcessor::migrateState (juce::ValueTree& state, int fromVersion)
    {
        // v0.2.0 (State-Version 1) hatte noch keine Module. Damit alte Projekte genauso
        // klingen wie vorher, werden die Module dort ausgeschaltet statt auf Default (an).
        if (fromVersion == 1)
        {
            for (const auto& id : moduleOnParameterIds())
            {
                auto child = state.getChildWithProperty ("id", id);
                if (! child.isValid())
                {
                    child = juce::ValueTree ("PARAM");
                    child.setProperty ("id", id, nullptr);
                    state.appendChild (child, nullptr);
                }
                child.setProperty ("value", 0.0f, nullptr);
            }
        }

        if (! state.hasProperty (propUiScale))
            state.setProperty (propUiScale, 1.0f, nullptr);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new tekk::TekkforgeProcessor();
}
