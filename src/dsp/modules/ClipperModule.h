#pragma once

#include <array>
#include <atomic>

#include "dsp/DspHelpers.h"
#include "dsp/FxModule.h"

namespace tekk
{
    // Clipper: alles ueber Ceiling wird abgeschnitten. Softness 0 % = harte Kante,
    // 100 % = weicher Uebergang ab ganz unten. Mit ADAA gegen Aliasing.
    class ClipperModule final : public FxModule
    {
    public:
        static constexpr float minCeilingDb = -24.0f;

        const char* getId() const noexcept override { return "clipper"; }
        const char* getName() const noexcept override { return "Clipper"; }

        void setCeilingDb (float db) noexcept;
        void setSoftness (float s01) noexcept;
        void setMix (float m01) noexcept;
        void snapParameters() noexcept;

        float getCeilingGainTarget() const noexcept { return ceiling.getTargetValue(); }
        float getMixTarget() const noexcept { return mixTarget; }

        // Wie weit seit dem letzten Abruf ueber Ceiling gefahren wurde (dB, 0 = nicht geclippt).
        // Fuer die Clip-Anzeige, UI setzt per exchange zurueck.
        float fetchMaxOverDb() noexcept { return maxOverDb.exchange (0.0f, std::memory_order_relaxed); }

        // Kennlinie und Stammfunktion, auch fuer die UI-Grafik (c = Ceiling, k = Knie-Beginn)
        static double curve (double x, double c, double k) noexcept;
        static double curveF (double x, double c, double k) noexcept;

    protected:
        void prepareModule (int maxBlockSize, int numChannels) override;
        void sampleRateChanged (double sr) noexcept override;
        void resetModule() noexcept override;
        void processBlock (juce::dsp::AudioBlock<float>& block) noexcept override;

    private:
        ModuleMixer mixer;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> ceiling { 1.0f };
        juce::SmoothedValue<float> softness { 0.0f };
        std::array<double, maxDspChannels> x1 {};
        float mixTarget = 1.0f;
        std::atomic<float> maxOverDb { 0.0f };
    };
}
