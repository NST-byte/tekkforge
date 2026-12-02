#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>

#include "PluginProcessor.h"
#include "ui/TekkLookAndFeel.h"

namespace tekk
{
    // Kleine LED fuer MIDI-/Trigger-Aktivitaet.
    class ActivityLed final : public juce::Component
    {
    public:
        void flash() { level = 1.0f; repaint(); }
        void decay()
        {
            if (level <= 0.0f) return;
            level = juce::jmax (0.0f, level - 0.12f);
            repaint();
        }
        void paint (juce::Graphics& g) override;

    private:
        float level = 0.0f;
    };

    // Kompletter Inhalt in fester Basisgroesse (1100x700). Skalierung macht der Editor per Transform.
    class MainPanel final : public juce::Component
    {
    public:
        static constexpr int baseWidth  = 1100;
        static constexpr int baseHeight = 700;

        explicit MainPanel (TekkforgeProcessor& p);

        void paint (juce::Graphics&) override;
        void resized() override;

        void pollActivity();

        juce::ComboBox scaleBox;

    private:
        struct NoteRow
        {
            ActivityLed led;
            juce::Label label;
            juce::ComboBox box;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        };

        TekkforgeProcessor& processor;

        juce::ToggleButton multiOutButton { "Multi-Out" };
        juce::Slider masterGainSlider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label masterGainLabel;

        std::array<NoteRow, numTriggers> noteRows;
        std::array<juce::TextButton, numEngines> previewButtons;

        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> multiOutAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterGainAttachment;

        std::array<uint32_t, numTriggers> lastTriggerCounts {};

        juce::Rectangle<int> routingArea, notesArea, previewArea, infoArea;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
    };

    class TekkforgeEditor final : public juce::AudioProcessorEditor,
                                  private juce::Timer
    {
    public:
        explicit TekkforgeEditor (TekkforgeProcessor&);
        ~TekkforgeEditor() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void timerCallback() override;
        void applyScale (float scale);

        TekkforgeProcessor& processor;
        TekkLookAndFeel lookAndFeel;
        MainPanel panel;
        juce::TooltipWindow tooltipWindow { this, 500 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TekkforgeEditor)
    };
}
