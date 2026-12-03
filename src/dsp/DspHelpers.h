#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>
#include <numbers>

namespace tekk
{
    inline constexpr int maxDspChannels = 2;

    // Tilt-EQ um eine feste Mittenfrequenz: ein Einpol-Tiefpass trennt in Tief/Hoch,
    // die beiden Anteile werden gegenlaeufig verstaerkt. Bei 0 dB exakt transparent.
    class TiltFilter
    {
    public:
        void setSampleRate (double sr, double pivotHz = 1000.0) noexcept
        {
            coef = static_cast<float> (1.0 - std::exp (-2.0 * std::numbers::pi * pivotHz / sr));
            gainLow.reset (sr, 0.02);
            gainHigh.reset (sr, 0.02);
        }

        void reset() noexcept
        {
            lp = {};
            gainLow.setCurrentAndTargetValue (gainLow.getTargetValue());
            gainHigh.setCurrentAndTargetValue (gainHigh.getTargetValue());
        }

        // tiltDb > 0: heller (Hoehen +tiltDb/2, Tiefen -tiltDb/2)
        void setTiltDb (float tiltDb) noexcept
        {
            gainHigh.setTargetValue (juce::Decibels::decibelsToGain (0.5f * tiltDb));
            gainLow.setTargetValue (juce::Decibels::decibelsToGain (-0.5f * tiltDb));
        }

        void snap() noexcept
        {
            gainLow.setCurrentAndTargetValue (gainLow.getTargetValue());
            gainHigh.setCurrentAndTargetValue (gainHigh.getTargetValue());
        }

        bool isNeutral() const noexcept
        {
            return ! gainLow.isSmoothing() && ! gainHigh.isSmoothing()
                   && juce::exactlyEqual (gainLow.getTargetValue(), 1.0f)
                   && juce::exactlyEqual (gainHigh.getTargetValue(), 1.0f);
        }

        // Einmal pro Sample: naechste Gains holen (gilt fuer alle Kanaele)
        void advance() noexcept
        {
            curLow  = gainLow.getNextValue();
            curHigh = gainHigh.getNextValue();
        }

        float process (int ch, float x) noexcept
        {
            auto& s = lp[static_cast<size_t> (ch)];
            s += coef * (x - s);
            return s * curLow + (x - s) * curHigh;
        }

    private:
        std::array<float, maxDspChannels> lp {};
        float coef = 0.1f;
        float curLow = 1.0f, curHigh = 1.0f;
        juce::SmoothedValue<float> gainLow { 1.0f }, gainHigh { 1.0f };
    };

    // Entfernt Gleichanteil (Hochpass ~10 Hz), noetig nach asymmetrischer Verzerrung.
    class DcBlocker
    {
    public:
        void setSampleRate (double sr) noexcept
        {
            r = static_cast<float> (std::exp (-2.0 * std::numbers::pi * 10.0 / sr));
        }

        void reset() noexcept { x1 = {}; y1 = {}; }

        float process (int ch, float x) noexcept
        {
            const auto i = static_cast<size_t> (ch);
            const float y = x - x1[i] + r * y1[i];
            x1[i] = x;
            y1[i] = y;
            return y;
        }

    private:
        std::array<float, maxDspChannels> x1 {}, y1 {};
        float r = 0.999f;
    };

    // Dry/Wet pro Modul. Das Dry-Signal wird um 0,5 Samples verzoegert (Mittelwert aus
    // aktuellem und vorherigem Sample), genau wie ADAA es mit dem Wet-Signal macht.
    // Dadurch gibt's beim Mischen keine Phasenverschiebung zwischen Dry und Wet.
    class ModuleMixer
    {
    public:
        void prepare (int maxBlockSize, int numChannels)
        {
            dry.setSize (juce::jlimit (1, maxDspChannels, numChannels), juce::jmax (1, maxBlockSize), false, true, false);
        }

        void setSampleRate (double sr) noexcept { mix.reset (sr, 0.02); }

        void reset() noexcept
        {
            last = {};
            mix.setCurrentAndTargetValue (mix.getTargetValue());
        }

        void setMix (float m01) noexcept { mix.setTargetValue (juce::jlimit (0.0f, 1.0f, m01)); }
        void snap() noexcept { mix.setCurrentAndTargetValue (mix.getTargetValue()); }

        bool isFullyWet() const noexcept { return ! mix.isSmoothing() && mix.getTargetValue() >= 1.0f; }

        // Vor der Verarbeitung: Dry sichern (halbes Sample verzoegert)
        void storeDry (const juce::dsp::AudioBlock<float>& block) noexcept
        {
            const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), dry.getNumChannels());
            const int n     = juce::jmin (static_cast<int> (block.getNumSamples()), dry.getNumSamples());

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float* in = block.getChannelPointer (static_cast<size_t> (ch));
                float* d = dry.getWritePointer (ch);
                float prev = last[static_cast<size_t> (ch)];
                for (int i = 0; i < n; ++i)
                {
                    d[i] = 0.5f * (in[i] + prev);
                    prev = in[i];
                }
                last[static_cast<size_t> (ch)] = prev;
            }
        }

        // Nach der Verarbeitung: mischen
        void applyMix (juce::dsp::AudioBlock<float>& block) noexcept
        {
            const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), dry.getNumChannels());
            const int n     = juce::jmin (static_cast<int> (block.getNumSamples()), dry.getNumSamples());

            if (isFullyWet())
                return;

            for (int i = 0; i < n; ++i)
            {
                const float m = mix.getNextValue();
                for (int ch = 0; ch < numCh; ++ch)
                {
                    float* w = block.getChannelPointer (static_cast<size_t> (ch));
                    const float d = dry.getSample (ch, i);
                    w[i] = d + (w[i] - d) * m;
                }
            }
        }

    private:
        juce::AudioBuffer<float> dry;
        std::array<float, maxDspChannels> last {};
        juce::SmoothedValue<float> mix { 1.0f };
    };
}
