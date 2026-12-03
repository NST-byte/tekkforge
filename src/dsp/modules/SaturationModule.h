#pragma once

#include "dsp/DistortionCore.h"
#include "dsp/DspHelpers.h"
#include "dsp/FxModule.h"

namespace tekk
{
    // Weiche Saettigung: Tape (symmetrisch, rund), Tube (asymmetrisch, gerade Obertoene),
    // Transistor (haerterer Knick). Drive, Tone (Tilt danach), Mix.
    class SaturationModule final : public FxModule
    {
    public:
        enum Type { tape = 0, tube, transistor, numTypes };

        static constexpr float maxDriveDb = 24.0f;
        static constexpr float toneRangeDb = 9.0f; // Tone +-100 % = +-9 dB Tilt

        const char* getId() const noexcept override { return "saturation"; }
        const char* getName() const noexcept override { return "Saturation"; }

        static shape::Type shapeFor (int type) noexcept;

        // Pro Block aus dem Audio-Thread
        void setType (int type) noexcept;
        void setDriveDb (float db) noexcept;
        void setTone (float minus1to1) noexcept;
        void setMix (float m01) noexcept;

        void snapParameters() noexcept;

    protected:
        void prepareModule (int maxBlockSize, int numChannels) override;
        void sampleRateChanged (double sr) noexcept override;
        void resetModule() noexcept override;
        void processBlock (juce::dsp::AudioBlock<float>& block) noexcept override;

    private:
        DistortionCore core;
        TiltFilter tone;
        DcBlocker dc;
        ModuleMixer mixer;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive { 1.0f };
    };
}
