#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include "PluginProcessor.h"

namespace tekk
{
    // Vertikales Peak/RMS-Meter (L/R) mit Peak-Hold und Clip-Anzeige.
    // Klick auf die Clip-LED setzt sie zurueck. update() vom Editor-Timer aufrufen.
    class LevelMeter final : public juce::Component,
                             public juce::SettableTooltipClient
    {
    public:
        LevelMeter (LevelData& source, juce::String title);

        void update (float elapsedSeconds);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        static float toDb (float gain) noexcept;
        float dbToY (float db, juce::Rectangle<float> area) const noexcept;

        static constexpr float minDb = -48.0f;
        static constexpr float maxDb = 6.0f;

        LevelData& data;
        juce::String title;

        std::array<float, 2> peakDb { minDb, minDb };
        std::array<float, 2> rmsDb  { minDb, minDb };
        std::array<float, 2> holdDb { minDb, minDb };
        std::array<float, 2> holdTime {};
        int channels = 2;
        bool clipLatched = false;
        float maxHoldDb = minDb; // Zahlenanzeige

        juce::Rectangle<int> clipLedArea;
    };
}
