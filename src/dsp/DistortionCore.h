#pragma once

#include <array>
#include <cmath>

#include "dsp/DspHelpers.h"
#include "dsp/Shapers.h"

namespace tekk
{
    // Kennlinie oder Bitcrusher, mit knackfreiem Umschalten (10 ms Crossfade zwischen
    // alter und neuer Kennlinie). Gemeinsamer Kern von Saturation und Distortion.
    class DistortionCore
    {
    public:
        struct Kind
        {
            bool crush = false;
            shape::Type shape = shape::Type::tanhSoft;

            bool operator== (const Kind& o) const noexcept { return crush == o.crush && (crush || shape == o.shape); }
        };

        void setSampleRate (double sr) noexcept
        {
            sampleRate = sr;
            fadeStep = 1.0 / juce::jmax (1.0, 0.010 * sr);
        }

        void reset() noexcept
        {
            cur.reset();
            prev.reset();
            fading = false;
            fadeGain = 1.0;
        }

        void setKind (Kind k) noexcept
        {
            if (k == cur.kind)
                return;

            prev = cur;           // alte Kennlinie laeuft nahtlos weiter und wird ausgeblendet
            cur.kind = k;
            cur.retarget();
            fading = true;
            fadeGain = 0.0;
        }

        // Bitcrusher: Bittiefe und Haltefrequenz (in Hz, unabhaengig vom Oversampling)
        void setCrush (double bits, double rateHz) noexcept
        {
            crushStep = 2.0 / std::pow (2.0, juce::jlimit (1.0, 24.0, bits));
            crushInc = juce::jlimit (0.0, 1.0, rateHz / sampleRate);
        }

        // Einmal pro Sample vor process() fuer alle Kanaele.
        void advance() noexcept
        {
            cur.advance (crushInc);
            if (fading)
            {
                prev.advance (crushInc);
                fadeGain += fadeStep;
                if (fadeGain >= 1.0)
                {
                    fadeGain = 1.0;
                    fading = false;
                }
            }
        }

        // x: Eingang (nach Pre-Filter), gain: Drive, bias: Offset vor der Kennlinie.
        // Der statische Anteil f(bias) wird abgezogen, Stille bleibt Stille.
        double process (int ch, double x, double gain, double bias) noexcept
        {
            double y = cur.process (ch, x, gain, bias, crushStep);
            if (fading)
            {
                const double yp = prev.process (ch, x, gain, bias, crushStep);
                y = yp + (y - yp) * fadeGain;
            }
            return y;
        }

    private:
        struct Slot
        {
            Kind kind;
            std::array<shape::AdaaState, maxDspChannels> adaa {};
            std::array<double, maxDspChannels> hold {};
            double phase = 1.0;
            bool trigger = true;

            void reset() noexcept
            {
                for (auto& a : adaa)
                    a.reset (kind.shape);
                hold = {};
                phase = 1.0;
                trigger = true;
            }

            void retarget() noexcept
            {
                for (auto& a : adaa)
                    a.retarget (kind.shape);
            }

            void advance (double inc) noexcept
            {
                phase += inc;
                trigger = phase >= 1.0;
                if (trigger)
                    phase -= std::floor (phase);
            }

            double process (int ch, double x, double gain, double bias, double step) noexcept
            {
                const auto i = static_cast<size_t> (ch);

                if (kind.crush)
                {
                    // Drive steuert beim Bitcrusher die Staerke, nicht den Pegel
                    if (trigger)
                    {
                        const double v = juce::jlimit (-1.0, 1.0, x + bias);
                        hold[i] = std::round (v / step) * step - std::round (bias / step) * step;
                    }
                    return hold[i];
                }

                return adaa[i].process (kind.shape, gain * x + bias) - shape::f (kind.shape, bias);
            }
        };

        Slot cur, prev;
        double sampleRate = 44100.0;
        double fadeStep = 0.002;
        double fadeGain = 1.0;
        bool fading = false;
        double crushStep = 2.0 / 65536.0;
        double crushInc = 1.0;
    };
}
