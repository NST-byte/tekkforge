#include "dsp/FxModule.h"

namespace tekk
{
    void FxModule::prepare (int maxBlockSize, int numChannels)
    {
        dryCopy.setSize (juce::jmax (1, numChannels), juce::jmax (1, maxBlockSize), false, true, false);
        prepareModule (maxBlockSize, numChannels);
        enableGain = targetEnabled ? 1.0f : 0.0f;
    }

    void FxModule::setSampleRate (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        enableStep = static_cast<float> (1.0 / juce::jmax (1.0, 0.010 * newSampleRate));
        sampleRateChanged (newSampleRate);
    }

    void FxModule::reset() noexcept
    {
        enableGain = targetEnabled ? 1.0f : 0.0f;
        resetModule();
    }

    void FxModule::process (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const float target = targetEnabled ? 1.0f : 0.0f;

        // Kein Fade aktiv: entweder komplett an oder komplett aus.
        if (juce::exactlyEqual (enableGain, target))
        {
            if (targetEnabled)
                processBlock (block);
            return;
        }

        // Fade braucht die Dry-Kopie: in Stuecken von max. dryCopy-Groesse arbeiten.
        const size_t maxChunk = static_cast<size_t> (dryCopy.getNumSamples());
        for (size_t pos = 0; pos < block.getNumSamples(); pos += maxChunk)
        {
            auto sub = block.getSubBlock (pos, juce::jmin (maxChunk, block.getNumSamples() - pos));

            if (juce::exactlyEqual (enableGain, target)) // Fade mitten im Block fertig geworden
            {
                if (targetEnabled)
                    processBlock (sub);
                continue;
            }

            processWithFade (sub);
        }
    }

    void FxModule::processWithFade (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const float target = targetEnabled ? 1.0f : 0.0f;

        if (juce::exactlyEqual (enableGain, 0.0f))
            resetModule(); // frischer Start beim Einschalten, keine alten Filterzustaende

        const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), dryCopy.getNumChannels());
        const int n     = static_cast<int> (block.getNumSamples());

        for (int ch = 0; ch < numCh; ++ch)
            juce::FloatVectorOperations::copy (dryCopy.getWritePointer (ch), block.getChannelPointer (static_cast<size_t> (ch)), n);

        processBlock (block);

        float endGain = enableGain;
        for (int ch = 0; ch < numCh; ++ch)
        {
            float g = enableGain;
            float* wet = block.getChannelPointer (static_cast<size_t> (ch));
            const float* dry = dryCopy.getReadPointer (ch);

            for (int i = 0; i < n; ++i)
            {
                g = target > g ? juce::jmin (target, g + enableStep) : juce::jmax (target, g - enableStep);
                wet[i] = dry[i] + (wet[i] - dry[i]) * g;
            }

            endGain = g;
        }

        enableGain = endGain;
    }
}
