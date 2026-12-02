#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

#include "engine/TestBlipEngine.h"

namespace tekk
{
    // Reihenfolge = Index fuer Engines, Aux-Busse (Engine + 1) und MIDI-Aktivitaet.
    enum class Engine : int { kick = 0, snare = 1, revBass = 2 };
    inline constexpr int numEngines = 3;

    // Fuer die MIDI-Aktivitaetsanzeige im UI (Roll ist eigene Note, aber keine eigene Engine).
    enum class Trigger : int { kick = 0, snare = 1, roll = 2, revBass = 3 };
    inline constexpr int numTriggers = 4;

    class TekkforgeProcessor final : public juce::AudioProcessor
    {
    public:
        // Wird mit dem FL-Projekt gespeichert. Bei inkompatiblen Aenderungen hochzaehlen
        // und in migrateState() alte Staende umbauen.
        static constexpr int stateVersion = 1;

        // Busse: 0 = Main, 1 = Kick, 2 = Snare, 3 = Reverse Bass (alle Stereo)
        static constexpr int numOutputBuses = 4;

        TekkforgeProcessor();
        ~TekkforgeProcessor() override = default;

        // --- AudioProcessor -------------------------------------------------
        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;
        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override { return true; }

        const juce::String getName() const override { return JucePlugin_Name; }
        bool acceptsMidi() const override  { return true; }
        bool producesMidi() const override { return false; }
        bool isMidiEffect() const override { return false; }
        double getTailLengthSeconds() const override { return 0.0; }

        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return "Default"; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

        // --- fuer das UI ----------------------------------------------------
        juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }

        // Thread-sicher, vom UI aufrufbar. Ausgeloest am Anfang des naechsten Blocks.
        void requestPreview (Engine engine) noexcept;

        // Zaehlt jeden Trigger hoch; das UI vergleicht mit dem letzten Stand.
        uint32_t getTriggerCount (Trigger t) const noexcept
        {
            return triggerCounts[static_cast<size_t> (t)].load (std::memory_order_relaxed);
        }

        // UI-Skalierung (nicht automatisierbar, wird im State gespeichert)
        float getUiScale() const;
        void setUiScale (float scale);

    private:
        static BusesProperties makeBusesProperties();
        static void migrateState (juce::ValueTree& state, int fromVersion);

        void handleMidiMessage (const juce::MidiMessage& msg);
        void triggerEngine (Engine engine, float velocity);
        void markTrigger (Trigger t) noexcept;
        void cacheBusPointers (juce::AudioBuffer<float>& buffer);
        void renderRange (int startSample, int numSamples);

        juce::AudioProcessorValueTreeState apvts;

        // Parameter-Pointer (Lock-frei lesbar im Audio-Thread)
        std::atomic<float>* pMultiOut    = nullptr;
        std::atomic<float>* pMasterGain  = nullptr;
        std::atomic<float>* pNoteKick    = nullptr;
        std::atomic<float>* pNoteSnare   = nullptr;
        std::atomic<float>* pNoteRoll    = nullptr;
        std::atomic<float>* pNoteRevBass = nullptr;

        // Pro Block gecachte Werte
        int  noteKick = 36, noteSnare = 38, noteRoll = 40, noteRevBass = 37;
        bool multiOutActive = false;

        std::array<TestBlipEngine, numEngines> engines;

        // Arbeitspuffer: pro Engine Stereo + Gain-Kurve. Groesse = maxBlock aus prepareToPlay.
        juce::AudioBuffer<float> engineScratch;     // numEngines * 2 Kanaele
        juce::HeapBlock<float>   gainScratch;
        int scratchCapacity = 0;

        juce::SmoothedValue<float> masterGainSmoothed;

        // Pro Block: Kanal-Pointer aller Output-Busse (nullptr = Bus deaktiviert)
        std::array<std::array<float*, 2>, numOutputBuses> busPtr {};
        std::array<int, numOutputBuses> busChannels {};

        std::atomic<uint32_t> pendingPreviews { 0 };
        std::array<std::atomic<uint32_t>, numTriggers> triggerCounts {};

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TekkforgeProcessor)
    };
}
