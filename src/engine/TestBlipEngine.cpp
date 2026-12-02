#include "engine/TestBlipEngine.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tekk
{
    namespace
    {
        // Koeffizient fuer exponentiellen Abfall auf -60 dB (Faktor 0.001) in timeMs.
        float coefFor60dB (float timeMs, double sampleRate) noexcept
        {
            const double samples = std::max (1.0, static_cast<double> (timeMs) * 0.001 * sampleRate);
            return static_cast<float> (std::pow (0.001, 1.0 / samples));
        }
    }

    void TestBlipEngine::prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        for (auto& s : slots)
            s = Slot {};
        updateCoefficients();
    }

    void TestBlipEngine::setSettings (const Settings& newSettings)
    {
        settings = newSettings;
        updateCoefficients();
    }

    void TestBlipEngine::updateCoefficients() noexcept
    {
        envCoef      = coefFor60dB (settings.decayMs, sampleRate);
        freqCoef     = coefFor60dB (settings.sweepMs, sampleRate);
        attackLength = std::max (1, static_cast<int> (0.001 * sampleRate));                 // 1 ms
        fadeLength   = std::max (1, static_cast<int> (settings.fadeMs * 0.001f * sampleRate));
    }

    void TestBlipEngine::startFade (Slot& s) noexcept
    {
        if (s.active && s.fadeLeft == 0)
            s.fadeLeft = fadeLength;
    }

    void TestBlipEngine::trigger (float velocity)
    {
        // Choke: alles, was noch klingt, wird ausgeblendet.
        for (auto& s : slots)
            startFade (s);

        // Freien Slot nehmen, sonst den, der am weitesten ausgeblendet ist.
        Slot* target = nullptr;
        for (auto& s : slots)
            if (! s.active) { target = &s; break; }

        if (target == nullptr)
        {
            target = &slots[0];
            for (auto& s : slots)
                if (s.fadeLeft < target->fadeLeft)
                    target = &s;
        }

        target->active    = true;
        target->phase     = 0.0;    // Phase-Reset: jeder Hit identisch
        target->freq      = settings.startHz;
        target->env       = 1.0f;
        target->gain      = std::clamp (velocity, 0.0f, 1.0f);
        target->attackPos = 0;
        target->fadeLeft  = 0;
    }

    void TestBlipEngine::stopAll()
    {
        for (auto& s : slots)
            startFade (s);
    }

    bool TestBlipEngine::isActive() const noexcept
    {
        return std::any_of (slots.begin(), slots.end(), [] (const Slot& s) { return s.active; });
    }

    void TestBlipEngine::render (float* left, float* right, int numSamples) noexcept
    {
        constexpr double twoPi = 2.0 * std::numbers::pi;
        const double invSr     = 1.0 / sampleRate;
        const float  endHz     = settings.endHz;
        const float  invAttack = 1.0f / static_cast<float> (attackLength);
        const float  invFade   = 1.0f / static_cast<float> (fadeLength);

        for (auto& s : slots)
        {
            if (! s.active)
                continue;

            for (int i = 0; i < numSamples; ++i)
            {
                float amp = s.env * s.gain;

                if (s.attackPos < attackLength)
                    amp *= static_cast<float> (s.attackPos++) * invAttack;

                if (s.fadeLeft > 0)
                {
                    amp *= static_cast<float> (s.fadeLeft) * invFade;
                    if (--s.fadeLeft == 0)
                    {
                        s.active = false;
                        break;
                    }
                }

                const float sample = static_cast<float> (std::sin (twoPi * s.phase)) * amp;
                left[i]  += sample;
                right[i] += sample;

                s.phase += static_cast<double> (s.freq) * invSr;
                if (s.phase >= 1.0)
                    s.phase -= 1.0;

                s.freq = endHz + (s.freq - endHz) * freqCoef;
                s.env *= envCoef;

                if (s.env < 1.0e-4f)
                {
                    s.active = false;
                    break;
                }
            }
        }
    }
}
