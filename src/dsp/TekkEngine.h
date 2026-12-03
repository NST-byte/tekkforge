#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/DelayLine.h"
#include "dsp/FxRack.h"
#include "dsp/OversamplingStage.h"
#include "dsp/modules/ClipperModule.h"
#include "dsp/modules/DistortionModule.h"
#include "dsp/modules/SaturationModule.h"

namespace tekk
{
    // Komplette Effekt-Kette ohne JUCE-Plugin-Abhaengigkeit (testbar ohne Host):
    //
    //   Input -> Input Gain -> [Oversampling: FX-Rack] -> Mix (mit latenzkomp. Dry) -> Output Gain -> Bypass-Fade
    //
    // Dry-Signal = Original-Input ohne Input Gain, um die Oversampling-Latenz verzoegert.
    // Output Gain wirkt auf Dry + Wet. Bypass blendet auf das verzoegerte Original um,
    // dadurch gibt's weder Knackser noch Zeitversatz.
    class TekkEngine
    {
    public:
        struct Params
        {
            float inputGainDb  = 0.0f;
            float outputGainDb = 0.0f;
            float mix          = 1.0f;  // 0..1
            bool  bypass       = false;
            int   osIndex      = 1;     // 0..3 = 1x/2x/4x/8x
        };

        static constexpr int numOsFactors = OversamplingStage::numFactors;
        static constexpr int maxChannels  = OversamplingStage::maxChannels;

        // Intern wird in Haeppchen von max. so vielen Samples gerechnet. Haelt die
        // Stille beim Oversampling-Wechsel kurz und die Puffer klein.
        static constexpr int maxChunkSize = 512;

        TekkEngine();

        FxRack& getRack() noexcept { return rack; }

        SaturationModule& getSaturation() noexcept { return saturation; }
        DistortionModule& getDistortionA() noexcept { return distortionA; }
        DistortionModule& getDistortionB() noexcept { return distortionB; }
        ClipperModule& getClipper() noexcept { return clipper; }

        void prepare (double sampleRate, int maxBlockSize, int numChannels);
        void reset() noexcept;

        // Einmal pro Block aufrufen. Wechsel von osIndex wird mit kurzem Fade umgesetzt.
        void setParams (const Params& p) noexcept;

        // Springt bei allen Glaettungen sofort auf den Zielwert und uebernimmt osIndex ohne Fade.
        // Fuer Tests und nach prepare().
        void snapToTargets() noexcept;

        // In-place. buffer.getNumChannels() darf 1 oder 2 sein, beliebige Blockgroesse.
        void process (juce::AudioBuffer<float>& buffer) noexcept;

        int getLatencySamples (int osIndex) const noexcept { return oversampling.getLatencySamples (osIndex); }
        int getActiveOsIndex() const noexcept { return activeOs; }
        double getSampleRate() const noexcept { return sampleRate; }

    private:
        void processChunk (float* const* channels, int numChannels, int numSamples) noexcept;
        void applyFinalCeiling (float* const* channels, int numChannels, int numSamples) noexcept;
        void applyOsIndex (int index) noexcept;

        enum class SwitchState { idle, fadingOut, warmingUp, fadingIn };

        // Module (Besitz hier, Reihenfolge im Rack). Erweiterung in spaeteren Phasen.
        SaturationModule saturation;
        DistortionModule distortionA { "distA", "Distortion A" };
        DistortionModule distortionB { "distB", "Distortion B" };
        ClipperModule clipper;
        int clipperSlot = -1;

        FxRack rack;
        OversamplingStage oversampling;
        DelayLine dryDelay;
        juce::AudioBuffer<float> dryBuffer;

        juce::SmoothedValue<float> inputGain, outputGain, mix, bypassAmount;

        double sampleRate = 44100.0;
        int numPreparedChannels = 2;
        int activeOs = 1;
        int requestedOs = 1;

        SwitchState switchState = SwitchState::idle;
        float switchGain = 1.0f;
        float switchStep = 0.01f;
        int warmupLeft = 0; // Samples Stille nach dem Umschalten, bis die neuen Filter eingeschwungen sind

        bool prepared = false;
    };
}
