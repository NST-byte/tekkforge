#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <numbers>

namespace tekk::test
{
    inline void fillSine (juce::AudioBuffer<float>& buffer, double freq, double sampleRate, float amp, int startSample = 0)
    {
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                d[i] = amp * static_cast<float> (std::sin (2.0 * std::numbers::pi * freq * (startSample + i) / sampleRate));
        }
    }

    inline float maxAbsDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int from, int to)
    {
        float m = 0.0f;
        for (int ch = 0; ch < juce::jmin (a.getNumChannels(), b.getNumChannels()); ++ch)
            for (int i = from; i < to; ++i)
                m = juce::jmax (m, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return m;
    }

    inline float maxAbs (const juce::AudioBuffer<float>& a, int from, int to)
    {
        float m = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = from; i < to; ++i)
                m = juce::jmax (m, std::abs (a.getSample (ch, i)));
        return m;
    }
}
