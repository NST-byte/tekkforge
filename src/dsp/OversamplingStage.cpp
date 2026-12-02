#include "dsp/OversamplingStage.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace tekk
{
    OversamplingStage::OversamplingStage()
    {
        for (int i = 1; i < numFactors; ++i)
        {
            stages[static_cast<size_t> (i)] = std::make_unique<juce::dsp::Oversampling<float>> (
                static_cast<size_t> (maxChannels),
                static_cast<size_t> (i), // Anzahl 2x-Stufen
                juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                true,  // max. Qualitaet (steilere Filter)
                true); // ganzzahlige Latenz -> Dry-Delay passt exakt

            // Nicht getLatencyInSamples() vertrauen: bei 4x/8x liegt JUCE dort 1 Sample daneben,
            // was beim Mischen mit Dry schon hoerbare Kammfilter ergibt. Deshalb einmal messen.
            latencies[static_cast<size_t> (i)] = measureLatency (*stages[static_cast<size_t> (i)]);
        }
    }

    int OversamplingStage::measureLatency (juce::dsp::Oversampling<float>& os)
    {
        constexpr int blockSize = 256;
        constexpr int length = 4096;
        constexpr int maxSearch = 1024;

        os.initProcessing (blockSize);
        os.reset();

        // Breitbandiges, aber bandbegrenztes Testsignal (mehrere Sinusse weit unter Nyquist)
        std::vector<float> input (length), output (length);
        for (int i = 0; i < length; ++i)
        {
            const double t = static_cast<double> (i);
            input[static_cast<size_t> (i)] = static_cast<float> (0.3 * std::sin (0.013 * t) + 0.3 * std::sin (0.071 * t + 1.0)
                                                                 + 0.2 * std::sin (0.29 * t + 2.0));
        }

        juce::AudioBuffer<float> buf (maxChannels, blockSize);
        for (int pos = 0; pos < length; pos += blockSize)
        {
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                buf.copyFrom (ch, 0, input.data() + pos, blockSize);

            juce::dsp::AudioBlock<float> block (buf);
            os.processSamplesUp (block);
            os.processSamplesDown (block);

            std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + blockSize, output.begin() + pos);
        }

        int best = 0;
        double bestErr = std::numeric_limits<double>::max();
        for (int d = 0; d < maxSearch; ++d)
        {
            double err = 0.0;
            for (int i = maxSearch + 200; i < length; ++i)
            {
                const double e = output[static_cast<size_t> (i)] - input[static_cast<size_t> (i - d)];
                err += e * e;
            }
            if (err < bestErr) { bestErr = err; best = d; }
        }

        os.reset();
        return best;
    }

    void OversamplingStage::prepare (int maxBlockSize)
    {
        for (int i = 1; i < numFactors; ++i)
        {
            stages[static_cast<size_t> (i)]->initProcessing (static_cast<size_t> (juce::jmax (1, maxBlockSize)));
            stages[static_cast<size_t> (i)]->reset();
        }
    }

    void OversamplingStage::reset() noexcept
    {
        for (int i = 1; i < numFactors; ++i)
            stages[static_cast<size_t> (i)]->reset();
    }

    int OversamplingStage::getLatencySamples (int index) const noexcept
    {
        return latencies[static_cast<size_t> (juce::jlimit (0, numFactors - 1, index))];
    }

    int OversamplingStage::getMaxLatencySamples() const noexcept
    {
        int m = 0;
        for (auto l : latencies)
            m = juce::jmax (m, l);
        return m;
    }

    void OversamplingStage::process (int index, juce::dsp::AudioBlock<float>& block, FxRack& rack) noexcept
    {
        index = juce::jlimit (0, numFactors - 1, index);

        if (index == 0)
        {
            rack.process (block);
            return;
        }

        auto& os = *stages[static_cast<size_t> (index)];
        auto up = os.processSamplesUp (block);
        rack.process (up);
        os.processSamplesDown (block);
    }
}
