#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "params/ParameterIDs.h"
#include "params/Parameters.h"

namespace tekk
{
    namespace
    {
        const juce::Identifier propStateVersion  { "stateVersion" };
        const juce::Identifier propPluginVersion { "pluginVersion" };
        const juce::Identifier propUiScale       { "uiScale" };

        constexpr int minScratchSize = 512;

        TestBlipEngine::Settings blipSettingsFor (Engine e)
        {
            switch (e)
            {
                case Engine::kick:    return { 220.0f, 50.0f,  50.0f, 300.0f, 3.0f };
                case Engine::snare:   return { 400.0f, 190.0f, 20.0f, 140.0f, 3.0f };
                case Engine::revBass: return { 110.0f, 55.0f, 120.0f, 200.0f, 3.0f };
            }
            return {};
        }
    }

    //==========================================================================
    TekkforgeProcessor::BusesProperties TekkforgeProcessor::makeBusesProperties()
    {
        return BusesProperties()
            .withOutput ("Main",         juce::AudioChannelSet::stereo(), true)
            .withOutput ("Kick",         juce::AudioChannelSet::stereo(), true)
            .withOutput ("Snare",        juce::AudioChannelSet::stereo(), true)
            .withOutput ("Reverse Bass", juce::AudioChannelSet::stereo(), true);
    }

    TekkforgeProcessor::TekkforgeProcessor()
        : AudioProcessor (makeBusesProperties()),
          apvts (*this, nullptr, "TEKKFORGE", createParameterLayout())
    {
        pMultiOut    = apvts.getRawParameterValue (pid::multiOut);
        pMasterGain  = apvts.getRawParameterValue (pid::masterGain);
        pNoteKick    = apvts.getRawParameterValue (pid::noteKick);
        pNoteSnare   = apvts.getRawParameterValue (pid::noteSnare);
        pNoteRoll    = apvts.getRawParameterValue (pid::noteRoll);
        pNoteRevBass = apvts.getRawParameterValue (pid::noteRevBass);

        jassert (pMultiOut && pMasterGain && pNoteKick && pNoteSnare && pNoteRoll && pNoteRevBass);

        apvts.state.setProperty (propUiScale, 1.0f, nullptr);
    }

    //==========================================================================
    bool TekkforgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        if (! layouts.inputBuses.isEmpty())
            return false;

        if (layouts.outputBuses.size() != numOutputBuses)
            return false;

        // Main muss Stereo sein, Einzel-Outs Stereo oder vom Host deaktiviert.
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;

        for (int i = 1; i < numOutputBuses; ++i)
        {
            const auto& set = layouts.outputBuses.getReference (i);
            if (! set.isDisabled() && set != juce::AudioChannelSet::stereo())
                return false;
        }

        return true;
    }

    void TekkforgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
        scratchCapacity = juce::jmax (samplesPerBlock, minScratchSize);

        engineScratch.setSize (numEngines * 2, scratchCapacity, false, true, false);
        gainScratch.allocate (static_cast<size_t> (scratchCapacity), true);

        for (int i = 0; i < numEngines; ++i)
        {
            auto& eng = engines[static_cast<size_t> (i)];
            eng.prepare (sampleRate);
            eng.setSettings (blipSettingsFor (static_cast<Engine> (i)));
        }

        masterGainSmoothed.reset (sampleRate, 0.05);
        masterGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pMasterGain->load()));
    }

    void TekkforgeProcessor::releaseResources()
    {
    }

    //==========================================================================
    void TekkforgeProcessor::requestPreview (Engine engine) noexcept
    {
        pendingPreviews.fetch_or (1u << static_cast<uint32_t> (engine), std::memory_order_relaxed);
    }

    void TekkforgeProcessor::markTrigger (Trigger t) noexcept
    {
        triggerCounts[static_cast<size_t> (t)].fetch_add (1, std::memory_order_relaxed);
    }

    void TekkforgeProcessor::triggerEngine (Engine engine, float velocity)
    {
        engines[static_cast<size_t> (engine)].trigger (velocity);
    }

    void TekkforgeProcessor::handleMidiMessage (const juce::MidiMessage& msg)
    {
        if (msg.isNoteOn())
        {
            const int note     = msg.getNoteNumber();
            const float velo   = msg.getFloatVelocity();

            // Bewusst unabhaengige ifs: liegen zwei Funktionen auf derselben Note,
            // werden beide ausgeloest (Layering).
            if (note == noteKick)    { triggerEngine (Engine::kick, velo);    markTrigger (Trigger::kick); }
            if (note == noteSnare)   { triggerEngine (Engine::snare, velo);   markTrigger (Trigger::snare); }
            if (note == noteRoll)    { triggerEngine (Engine::snare, velo);   markTrigger (Trigger::roll); }
            if (note == noteRevBass) { triggerEngine (Engine::revBass, velo); markTrigger (Trigger::revBass); }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            for (auto& e : engines)
                e.stopAll();
        }
    }

    void TekkforgeProcessor::cacheBusPointers (juce::AudioBuffer<float>& buffer)
    {
        for (int bus = 0; bus < numOutputBuses; ++bus)
        {
            auto& ptrs = busPtr[static_cast<size_t> (bus)];
            ptrs = { nullptr, nullptr };

            const int numCh = getChannelCountOfBus (false, bus);
            int found = 0;

            for (int ch = 0; ch < juce::jmin (numCh, 2); ++ch)
            {
                const int idx = getChannelIndexInProcessBlockBuffer (false, bus, ch);
                if (idx >= 0 && idx < buffer.getNumChannels())
                    ptrs[static_cast<size_t> (found++)] = buffer.getWritePointer (idx);
            }

            busChannels[static_cast<size_t> (bus)] = found;
        }
    }

    void TekkforgeProcessor::renderRange (int startSample, int numSamples)
    {
        while (numSamples > 0)
        {
            const int n = juce::jmin (numSamples, scratchCapacity);

            for (int i = 0; i < n; ++i)
                gainScratch[i] = masterGainSmoothed.getNextValue();

            for (int e = 0; e < numEngines; ++e)
            {
                auto& eng = engines[static_cast<size_t> (e)];
                if (! eng.isActive())
                    continue;

                float* l = engineScratch.getWritePointer (e * 2);
                float* r = engineScratch.getWritePointer (e * 2 + 1);
                juce::FloatVectorOperations::clear (l, n);
                juce::FloatVectorOperations::clear (r, n);

                eng.render (l, r, n);

                // Multi-Out an: nur auf den eigenen Out. Ist der Aux-Bus im Host aus,
                // faellt das Signal auf Main zurueck, damit nichts verloren geht.
                const int auxBus = e + 1;
                const bool toAux = multiOutActive && busChannels[static_cast<size_t> (auxBus)] > 0;
                const int targetBus = toAux ? auxBus : 0;

                const auto& dst = busPtr[static_cast<size_t> (targetBus)];
                const int dstCh = busChannels[static_cast<size_t> (targetBus)];

                if (dstCh >= 1) juce::FloatVectorOperations::addWithMultiply (dst[0] + startSample, l, gainScratch.get(), n);
                if (dstCh >= 2) juce::FloatVectorOperations::addWithMultiply (dst[1] + startSample, r, gainScratch.get(), n);
            }

            startSample += n;
            numSamples  -= n;
        }
    }

    void TekkforgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        juce::ScopedNoDenormals noDenormals;

        const int numSamples = buffer.getNumSamples();
        buffer.clear();

        if (numSamples <= 0 || scratchCapacity <= 0)
            return;

        // Parameter einmal pro Block lesen
        noteKick       = juce::roundToInt (pNoteKick->load());
        noteSnare      = juce::roundToInt (pNoteSnare->load());
        noteRoll       = juce::roundToInt (pNoteRoll->load());
        noteRevBass    = juce::roundToInt (pNoteRevBass->load());
        multiOutActive = pMultiOut->load() >= 0.5f;
        masterGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (pMasterGain->load()));

        cacheBusPointers (buffer);

        // Preview-Buttons aus dem UI (am Blockanfang)
        if (const auto previews = pendingPreviews.exchange (0, std::memory_order_relaxed); previews != 0)
        {
            for (int e = 0; e < numEngines; ++e)
                if ((previews & (1u << static_cast<uint32_t> (e))) != 0)
                    triggerEngine (static_cast<Engine> (e), 1.0f);
        }

        // Sample-genaues MIDI: bis zum Event rendern, dann Event verarbeiten.
        int pos = 0;
        for (const auto meta : midi)
        {
            const int eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
            if (eventPos > pos)
            {
                renderRange (pos, eventPos - pos);
                pos = eventPos;
            }
            handleMidiMessage (meta.getMessage());
        }

        if (pos < numSamples)
            renderRange (pos, numSamples - pos);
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

        if (loadedVersion > stateVersion)
        {
            // State aus einer neueren Plugin-Version: laden, was passt. Unbekannte
            // Parameter ignoriert der APVTS, fehlende bleiben auf Default.
            DBG ("TEKKFORGE: State-Version " << loadedVersion << " ist neuer als " << stateVersion);
        }

        migrateState (tree, loadedVersion);
        apvts.replaceState (tree);
    }

    void TekkforgeProcessor::migrateState (juce::ValueTree& state, int fromVersion)
    {
        // Version 0 = State ohne Versionsnummer (gibt es nur theoretisch). Nichts zu tun.
        // Hier kommen spaeter Umbauten rein, z.B. "if (fromVersion < 2) { ... }".
        juce::ignoreUnused (fromVersion);

        if (! state.hasProperty (propUiScale))
            state.setProperty (propUiScale, 1.0f, nullptr);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new tekk::TekkforgeProcessor();
}
