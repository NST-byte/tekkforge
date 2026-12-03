#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

#include "dsp/TekkEngine.h"

namespace tekk
{
    // Pegel fuer die Meter. Audio-Thread schreibt, UI liest. Kein Lock.
    struct LevelData
    {
        static constexpr int maxChannels = 2;

        std::array<std::atomic<float>, maxChannels> peak {}; // Max seit letztem UI-Abruf (UI setzt per exchange zurueck)
        std::array<std::atomic<float>, maxChannels> rms {};  // geglaettet (~300 ms)
        std::atomic<int>  numChannels { 2 };
        std::atomic<bool> clipped { false };                 // > 0 dBFS gesehen, UI setzt zurueck

        void update (const juce::AudioBuffer<float>& buffer, int numSamples, float rmsCoef) noexcept;
        void clear() noexcept;

    private:
        std::array<float, maxChannels> rmsState {};
    };

    class TekkforgeProcessor final : public juce::AudioProcessor,
                                     private juce::Timer
    {
    public:
        // Wird mit dem FL-Projekt gespeichert. Bei inkompatiblen Aenderungen hochzaehlen
        // und in migrateState() alte Staende umbauen.
        static constexpr int stateVersion = 2; // 2 = v0.3.0 (Module)

        TekkforgeProcessor();
        ~TekkforgeProcessor() override;

        // --- AudioProcessor -------------------------------------------------
        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;
        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;
        using AudioProcessor::processBlockBypassed;

        juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override { return true; }

        const juce::String getName() const override { return JucePlugin_Name; }
        bool acceptsMidi() const override  { return false; }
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
        LevelData& getInputLevels() noexcept  { return inputLevels; }
        LevelData& getOutputLevels() noexcept { return outputLevels; }
        ClipperModule& getClipper() noexcept { return engine.getClipper(); }

        // Gemeldete Latenz + aktive Samplerate fuer die Info-Anzeige
        int getReportedLatency() const noexcept { return reportedLatency.load(); }
        double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }

        float getUiScale() const;
        void setUiScale (float scale);

    private:
        void timerCallback() override;
        void updateLatencyFromParameter();
        void runEngine (juce::AudioBuffer<float>& buffer, bool forceBypass);
        void pushModuleParameters() noexcept;

        static BusesProperties makeBusesProperties();
        static void migrateState (juce::ValueTree& state, int fromVersion);

        juce::AudioProcessorValueTreeState apvts;

        std::atomic<float>* pInputGain   = nullptr;
        std::atomic<float>* pOutputGain  = nullptr;
        std::atomic<float>* pMix         = nullptr;
        std::atomic<float>* pOversampling = nullptr;
        std::atomic<float>* pBypass      = nullptr;
        juce::AudioProcessorParameter* bypassParam = nullptr;

        struct DistPtrs
        {
            std::atomic<float>* on = nullptr;
            std::atomic<float>* type = nullptr;
            std::atomic<float>* drive = nullptr;
            std::atomic<float>* bias = nullptr;
            std::atomic<float>* preTilt = nullptr;
            std::atomic<float>* postTone = nullptr;
            std::atomic<float>* mix = nullptr;
        };

        std::atomic<float>* pSatOn = nullptr;
        std::atomic<float>* pSatType = nullptr;
        std::atomic<float>* pSatDrive = nullptr;
        std::atomic<float>* pSatTone = nullptr;
        std::atomic<float>* pSatMix = nullptr;
        DistPtrs pDistA, pDistB;
        std::atomic<float>* pClipOn = nullptr;
        std::atomic<float>* pClipCeiling = nullptr;
        std::atomic<float>* pClipSoftness = nullptr;
        std::atomic<float>* pClipMix = nullptr;

        TekkEngine engine;

        // OS-Index, fuer den die Latenz bereits an den Host gemeldet ist. Der Audio-Thread
        // folgt diesem Wert, nicht direkt dem Parameter: so passen Latenz und Verarbeitung
        // zusammen und setLatencySamples() laeuft nie im Audio-Thread.
        std::atomic<int> latencyOsIndex { 1 };
        std::atomic<int> reportedLatency { 0 };
        std::atomic<double> currentSampleRate { 44100.0 };

        LevelData inputLevels, outputLevels;
        float rmsCoefPerSample = 0.0f;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TekkforgeProcessor)
    };
}
