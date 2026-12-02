#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>

namespace tekk
{
    // Mehrkanalige Integer-Delay-Line (Ringpuffer). Speicher nur in prepare(),
    // process() ist allokationsfrei. Wird fuer die Latenzkompensation des Dry-Signals benutzt.
    class DelayLine
    {
    public:
        void prepare (int numChannels, int maxDelaySamples)
        {
            const int needed = juce::nextPowerOfTwo (juce::jmax (1, maxDelaySamples + 1));
            buffer.setSize (juce::jmax (1, numChannels), needed, false, true, false);
            mask = needed - 1;
            maxDelay = maxDelaySamples;
            reset();
        }

        void reset() noexcept
        {
            buffer.clear();
            writePos = 0;
        }

        void setDelay (int samples) noexcept { delay = std::clamp (samples, 0, maxDelay); }
        int getDelay() const noexcept { return delay; }
        int getMaxDelay() const noexcept { return maxDelay; }

        // Verzoegert numSamples in-place. Alle Kanaele muessen pro Aufruf gemeinsam durch.
        void process (float* const* channels, int numChannels, int numSamples) noexcept
        {
            const int chans = juce::jmin (numChannels, buffer.getNumChannels());
            int pos = writePos;

            for (int ch = 0; ch < chans; ++ch)
            {
                float* ring = buffer.getWritePointer (ch);
                float* data = channels[ch];
                pos = writePos;

                for (int i = 0; i < numSamples; ++i)
                {
                    ring[pos] = data[i];
                    data[i] = ring[(pos - delay) & mask];
                    pos = (pos + 1) & mask;
                }
            }

            writePos = pos;
        }

    private:
        juce::AudioBuffer<float> buffer;
        int mask = 0;
        int writePos = 0;
        int delay = 0;
        int maxDelay = 0;
    };
}
