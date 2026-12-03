#pragma once

#include "dsp/DistortionCore.h"
#include "dsp/DspHelpers.h"
#include "dsp/FxModule.h"

namespace tekk
{
    // Verzerrer mit 7 Kennlinien. Signalweg:
    //   Pre-Tilt -> Drive -> Kennlinie (+Bias) -> DC-Blocker -> Post-Tone -> Mix
    // Zwei Instanzen (A/B) fuer gestapelte Verzerrung.
    class DistortionModule final : public FxModule
    {
    public:
        enum Type { softClip = 0, hardClip, overdrive, foldback, wavefolder, rectify, bitcrush, numTypes };

        static constexpr float maxDriveDb = 36.0f;
        static constexpr float maxBias = 0.5f;     // Bias +-100 % = Offset +-0.5 vor der Kennlinie
        static constexpr float tiltRangeDb = 12.0f;

        DistortionModule (const char* moduleId, const char* moduleName) : id (moduleId), name (moduleName) {}

        const char* getId() const noexcept override { return id; }
        const char* getName() const noexcept override { return name; }

        static DistortionCore::Kind kindFor (int type) noexcept;

        // Bitcrush: Drive (0..36 dB) -> Bittiefe 16..3 und Haltefrequenz 44,1 kHz..~1,8 kHz
        static double crushBitsFor (float driveDb) noexcept;
        static double crushRateFor (float driveDb) noexcept;

        // Pro Block aus dem Audio-Thread
        void setType (int type) noexcept;
        void setDriveDb (float db) noexcept;
        void setBias (float minus1to1) noexcept;
        void setPreTiltDb (float db) noexcept;
        void setPostToneDb (float db) noexcept;
        void setMix (float m01) noexcept;

        void snapParameters() noexcept;

    protected:
        void prepareModule (int maxBlockSize, int numChannels) override;
        void sampleRateChanged (double sr) noexcept override;
        void resetModule() noexcept override;
        void processBlock (juce::dsp::AudioBlock<float>& block) noexcept override;

    private:
        const char* id;
        const char* name;

        DistortionCore core;
        TiltFilter preTilt, postTone;
        DcBlocker dc;
        ModuleMixer mixer;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive { 1.0f };
        juce::SmoothedValue<float> bias { 0.0f };
        float driveDbTarget = 0.0f;
    };
}
