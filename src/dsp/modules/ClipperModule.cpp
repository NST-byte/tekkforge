#include "dsp/modules/ClipperModule.h"
#include "dsp/Shapers.h"

namespace tekk
{
    double ClipperModule::curve (double x, double c, double k) noexcept
    {
        const double a = std::abs (x);
        if (a <= k)
            return x;

        const double w = c - k;
        const double y = w < 1.0e-9 ? c : k + w * std::tanh ((a - k) / w);
        return x >= 0.0 ? y : -y;
    }

    double ClipperModule::curveF (double x, double c, double k) noexcept
    {
        const double a = std::abs (x);
        if (a <= k)
            return 0.5 * a * a;

        const double w = c - k;
        if (w < 1.0e-9)
            return c * a - 0.5 * c * c;

        return k * a + w * w * shape::logCosh ((a - k) / w) - 0.5 * k * k;
    }

    void ClipperModule::setCeilingDb (float db) noexcept
    {
        ceiling.setTargetValue (juce::Decibels::decibelsToGain (juce::jlimit (minCeilingDb, 0.0f, db)));
    }

    void ClipperModule::setSoftness (float s) noexcept { softness.setTargetValue (juce::jlimit (0.0f, 1.0f, s)); }

    void ClipperModule::setMix (float m) noexcept
    {
        mixTarget = juce::jlimit (0.0f, 1.0f, m);
        mixer.setMix (mixTarget);
    }

    void ClipperModule::snapParameters() noexcept
    {
        ceiling.setCurrentAndTargetValue (ceiling.getTargetValue());
        softness.setCurrentAndTargetValue (softness.getTargetValue());
        mixer.snap();
    }

    void ClipperModule::prepareModule (int maxBlockSize, int numChannels)
    {
        mixer.prepare (maxBlockSize, numChannels);
    }

    void ClipperModule::sampleRateChanged (double sr) noexcept
    {
        mixer.setSampleRate (sr);
        ceiling.reset (sr, 0.02);
        softness.reset (sr, 0.02);
    }

    void ClipperModule::resetModule() noexcept
    {
        x1 = {};
        mixer.reset();
    }

    void ClipperModule::processBlock (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), maxDspChannels);
        const int n = static_cast<int> (block.getNumSamples());

        mixer.storeDry (block);

        float maxRatio = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const double c = ceiling.getNextValue();
            const double k = c * (1.0 - softness.getNextValue());

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* d = block.getChannelPointer (static_cast<size_t> (ch));
                const double x = d[i];
                auto& prev = x1[static_cast<size_t> (ch)];

                maxRatio = juce::jmax (maxRatio, static_cast<float> (std::abs (x) / c));

                // ADAA mit den aktuellen (evtl. gerade geglaetteten) Parametern
                const double diff = x - prev;
                const double y = std::abs (diff) > 1.0e-6
                                     ? (curveF (x, c, k) - curveF (prev, c, k)) / diff
                                     : curve (0.5 * (x + prev), c, k);
                prev = x;
                d[i] = static_cast<float> (y);
            }
        }

        mixer.applyMix (block);

        if (maxRatio > 1.0f)
        {
            const float over = juce::Decibels::gainToDecibels (maxRatio);
            if (over > maxOverDb.load (std::memory_order_relaxed))
                maxOverDb.store (over, std::memory_order_relaxed);
        }
    }
}
