#pragma once

#include <array>

namespace tekk
{
    // Phase-1-Testklangerzeuger: Sinus mit Pitch-Sweep und exponentiellem Decay.
    // Dient nur dazu, MIDI-Mapping, sample-genaues Timing und Output-Routing in FL
    // zu pruefen. Wird ab Phase 2 durch die echten Engines ersetzt.
    //
    // Monophon mit Choke: ein neuer Trigger blendet laufende Hits in fadeMs aus,
    // waehrend der neue Hit sofort startet (kein Klick, kein Versatz).
    class TestBlipEngine
    {
    public:
        struct Settings
        {
            float startHz = 200.0f;
            float endHz   = 50.0f;
            float sweepMs = 60.0f;  // Zeit bis Pitch praktisch am Endwert
            float decayMs = 250.0f; // Zeit bis -60 dB
            float fadeMs  = 3.0f;   // Choke-Fade
        };

        void prepare (double sampleRate);
        void setSettings (const Settings& newSettings);

        void trigger (float velocity);
        void stopAll(); // alles weich ausblenden

        // Addiert das (Mono-)Signal auf beide Kanaele.
        void render (float* left, float* right, int numSamples) noexcept;

        bool isActive() const noexcept;

    private:
        struct Slot
        {
            bool   active      = false;
            double phase       = 0.0;
            float  freq        = 0.0f;
            float  env         = 0.0f;
            float  gain        = 0.0f;
            int    attackPos   = 0;
            int    fadeLeft    = 0;     // > 0: Slot blendet gerade aus
        };

        void updateCoefficients() noexcept;
        void startFade (Slot& s) noexcept;

        static constexpr int numSlots = 4;
        std::array<Slot, numSlots> slots {};

        Settings settings;
        double sampleRate   = 44100.0;
        float  envCoef      = 0.999f;
        float  freqCoef     = 0.999f;
        int    attackLength = 44;
        int    fadeLength   = 132;
    };
}
