#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace tekk
{
    // Gemeinsames Interface aller Rack-Module (Saturation, Distortion, EQ ...).
    //
    // Ablauf:
    //   prepare()        Speicher anlegen (Message-Thread). maxBlockSize ist die maximale
    //                    Blockgroesse auf der OVERSAMPELTEN Rate.
    //   setSampleRate()  Rate setzen, Koeffizienten neu rechnen. Darf KEIN Speicher anlegen,
    //                    weil es beim Oversampling-Wechsel im Audio-Thread aufgerufen wird.
    //   reset()          Zustaende (Filter, Envelopes) loeschen.
    //   processBlock()   wird nur aufgerufen, wenn das Modul an ist oder gerade ein-/ausblendet.
    //
    // Ein-/Ausschalten blendet die Basisklasse knackfrei ueber (Dry-Kopie + Crossfade).
    class FxModule
    {
    public:
        virtual ~FxModule() = default;

        virtual const char* getId() const noexcept = 0;   // stabil, fuer State/Reihenfolge
        virtual const char* getName() const noexcept = 0; // Anzeige im Rack

        void prepare (int maxBlockSize, int numChannels);
        void setSampleRate (double newSampleRate) noexcept;
        void reset() noexcept;

        // Ein/Aus mit Crossfade. Thread-sicher genug fuer Audio-Thread-Aufrufe pro Block.
        void setEnabled (bool shouldBeEnabled) noexcept { targetEnabled = shouldBeEnabled; }
        bool isEnabled() const noexcept { return targetEnabled; }

        // true, solange das Modul hoerbar ist oder gerade blendet
        bool isActive() const noexcept { return targetEnabled || enableGain > 0.0f; }

        // true, wenn das Modul an ist und nicht gerade ein-/ausblendet
        bool isFullyOn() const noexcept { return targetEnabled && enableGain >= 1.0f; }

        // Vom Rack aufgerufen: kuemmert sich um Ein-/Ausblenden und ruft processBlock().
        void process (juce::dsp::AudioBlock<float>& block) noexcept;

    protected:
        virtual void prepareModule (int maxBlockSize, int numChannels) = 0;
        virtual void sampleRateChanged (double newSampleRate) noexcept = 0;
        virtual void resetModule() noexcept = 0;
        virtual void processBlock (juce::dsp::AudioBlock<float>& block) noexcept = 0;

        double getSampleRate() const noexcept { return sampleRate; }

    private:
        void processWithFade (juce::dsp::AudioBlock<float>& block) noexcept;

        juce::AudioBuffer<float> dryCopy;
        double sampleRate = 44100.0;
        bool  targetEnabled = false;
        float enableGain = 0.0f;   // 0 = aus, 1 = an
        float enableStep = 0.001f; // pro Sample, ergibt ca. 10 ms Fade
    };
}
