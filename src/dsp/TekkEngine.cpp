#include "dsp/TekkEngine.h"

namespace tekk
{
    TekkEngine::TekkEngine()
    {
        // Default-Reihenfolge (Phase 2): Saturation -> Distortion A -> Distortion B -> Clipper
        rack.addModule (saturation);
        rack.addModule (distortionA);
        rack.addModule (distortionB);
        clipperSlot = rack.addModule (clipper);
    }

    void TekkEngine::applyFinalCeiling (float* const* channels, int numChannels, int numSamples) noexcept
    {
        // Der Clipper arbeitet auf der Oversampling-Rate. Die Downsampling-Filter koennen danach
        // wieder leicht ueber die Ceiling schwingen (bis ca. +0,8 dB). Ist der Clipper das letzte
        // Modul und voll an, wird hier auf der Basis-Rate nochmal exakt auf Ceiling begrenzt.
        if (clipperSlot < 0 || rack.getLastEnabledSlot() != clipperSlot)
            return;
        if (! clipper.isFullyOn() || clipper.getMixTarget() < 0.999f)
            return;

        const float c = clipper.getCeilingGainTarget();
        for (int ch = 0; ch < numChannels; ++ch)
            juce::FloatVectorOperations::clip (channels[ch], channels[ch], -c, c, numSamples);
    }

    void TekkEngine::prepare (double newSampleRate, int maxBlockSize, int numChannels)
    {
        juce::ignoreUnused (maxBlockSize); // intern wird immer in maxChunkSize-Haeppchen gerechnet

        sampleRate = newSampleRate;
        numPreparedChannels = juce::jlimit (1, maxChannels, numChannels);

        oversampling.prepare (maxChunkSize);

        // Rack einmal fuer die hoechste Rate anlegen, Rate selbst wird pro Faktor gesetzt.
        const int maxFactor = OversamplingStage::factorForIndex (numOsFactors - 1);
        rack.prepare (maxChunkSize * maxFactor, numPreparedChannels);

        dryDelay.prepare (numPreparedChannels, oversampling.getMaxLatencySamples());
        dryBuffer.setSize (numPreparedChannels, maxChunkSize, false, true, false);

        inputGain.reset (sampleRate, 0.02);
        outputGain.reset (sampleRate, 0.02);
        mix.reset (sampleRate, 0.02);
        bypassAmount.reset (sampleRate, 0.01);

        switchStep = static_cast<float> (1.0 / juce::jmax (1.0, 0.005 * sampleRate)); // 5 ms

        prepared = true;
        applyOsIndex (requestedOs);
        snapToTargets();
        reset();
    }

    void TekkEngine::reset() noexcept
    {
        oversampling.reset();
        rack.reset();
        dryDelay.reset();
        switchState = SwitchState::idle;
        switchGain = 1.0f;
    }

    void TekkEngine::applyOsIndex (int index) noexcept
    {
        activeOs = juce::jlimit (0, numOsFactors - 1, index);
        rack.setSampleRate (sampleRate * OversamplingStage::factorForIndex (activeOs));
        dryDelay.setDelay (oversampling.getLatencySamples (activeOs));
    }

    void TekkEngine::setParams (const Params& p) noexcept
    {
        inputGain.setTargetValue (juce::Decibels::decibelsToGain (p.inputGainDb, -100.0f));
        outputGain.setTargetValue (juce::Decibels::decibelsToGain (p.outputGainDb, -100.0f));
        mix.setTargetValue (juce::jlimit (0.0f, 1.0f, p.mix));
        bypassAmount.setTargetValue (p.bypass ? 1.0f : 0.0f);

        requestedOs = juce::jlimit (0, numOsFactors - 1, p.osIndex);

        if (requestedOs != activeOs && switchState != SwitchState::fadingOut)
            switchState = SwitchState::fadingOut;
    }

    void TekkEngine::snapToTargets() noexcept
    {
        inputGain.setCurrentAndTargetValue (inputGain.getTargetValue());
        outputGain.setCurrentAndTargetValue (outputGain.getTargetValue());
        mix.setCurrentAndTargetValue (mix.getTargetValue());
        bypassAmount.setCurrentAndTargetValue (bypassAmount.getTargetValue());

        if (requestedOs != activeOs && prepared)
        {
            applyOsIndex (requestedOs);
            oversampling.reset();
            rack.reset();
            dryDelay.reset();
        }

        switchState = SwitchState::idle;
        switchGain = 1.0f;
    }

    void TekkEngine::process (juce::AudioBuffer<float>& buffer) noexcept
    {
        if (! prepared)
            return;

        const int numChannels = juce::jmin (buffer.getNumChannels(), numPreparedChannels);
        const int numSamples  = buffer.getNumSamples();

        if (numChannels <= 0 || numSamples <= 0)
            return;

        float* channels[maxChannels] {};
        int pos = 0;

        while (pos < numSamples)
        {
            const int n = juce::jmin (maxChunkSize, numSamples - pos);

            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch] = buffer.getWritePointer (ch) + pos;

            processChunk (channels, numChannels, n);
            pos += n;
        }
    }

    void TekkEngine::processChunk (float* const* channels, int numChannels, int numSamples) noexcept
    {
        // Oversampling-Wechsel: nach dem Ausblenden umschalten (an Chunk-Grenzen).
        if (switchState == SwitchState::fadingOut && switchGain <= 0.0f)
        {
            // Dry-Delay laeuft weiter (enthaelt echte Vorgeschichte), nur die Laenge aendert sich.
            // Die frisch zurueckgesetzten FIRs liefern erst nach ihrer Latenz sinnvolles Signal,
            // so lange bleibt der Ausgang stumm, danach wird eingeblendet.
            applyOsIndex (requestedOs);
            oversampling.reset();
            rack.reset();
            warmupLeft = oversampling.getLatencySamples (activeOs) + 8;
            switchState = SwitchState::warmingUp;
        }

        // 1) Dry sichern und latenzkompensieren
        float* dry[maxChannels] {};
        for (int ch = 0; ch < numChannels; ++ch)
        {
            dry[ch] = dryBuffer.getWritePointer (ch);
            juce::FloatVectorOperations::copy (dry[ch], channels[ch], numSamples);
        }
        dryDelay.process (dry, numChannels, numSamples);

        // 2) Input Gain (nur Wet-Pfad)
        if (inputGain.isSmoothing())
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float g = inputGain.getNextValue();
                for (int ch = 0; ch < numChannels; ++ch)
                    channels[ch][i] *= g;
            }
        }
        else
        {
            const float g = inputGain.getTargetValue();
            for (int ch = 0; ch < numChannels; ++ch)
                juce::FloatVectorOperations::multiply (channels[ch], g, numSamples);
        }

        // 3) Oversampling + Rack
        juce::dsp::AudioBlock<float> block (channels, static_cast<size_t> (numChannels), static_cast<size_t> (numSamples));
        oversampling.process (activeOs, block, rack);
        applyFinalCeiling (channels, numChannels, numSamples);

        // 4) Mix, Output Gain, Bypass, OS-Wechsel-Fade
        for (int i = 0; i < numSamples; ++i)
        {
            const float m   = mix.getNextValue();
            const float out = outputGain.getNextValue();
            const float byp = bypassAmount.getNextValue();

            float sw = 1.0f;
            if (switchState == SwitchState::fadingOut)
            {
                switchGain = juce::jmax (0.0f, switchGain - switchStep);
                sw = switchGain;
            }
            else if (switchState == SwitchState::warmingUp)
            {
                sw = 0.0f;
                if (--warmupLeft <= 0)
                    switchState = SwitchState::fadingIn;
            }
            else if (switchState == SwitchState::fadingIn)
            {
                switchGain = juce::jmin (1.0f, switchGain + switchStep);
                sw = switchGain;
                if (switchGain >= 1.0f)
                    switchState = SwitchState::idle;
            }

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float d = dry[ch][i];
                const float w = channels[ch][i];
                const float processed = (d + (w - d) * m) * out;
                channels[ch][i] = (processed + (d - processed) * byp) * sw;
            }
        }
    }
}
