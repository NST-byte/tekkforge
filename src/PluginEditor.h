#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

#include "PluginProcessor.h"
#include "ui/LevelMeter.h"
#include "ui/ModuleViews.h"
#include "ui/TekkLookAndFeel.h"

namespace tekk
{
    // Kompletter Inhalt in fester Basisgroesse (1000x650). Skalierung macht der Editor per Transform.
    class MainPanel final : public juce::Component
    {
    public:
        static constexpr int baseWidth  = 1000;
        static constexpr int baseHeight = 650;

        explicit MainPanel (TekkforgeProcessor& p);

        void paint (juce::Graphics&) override;
        void resized() override;

        void tick (float elapsedSeconds);

        juce::ComboBox scaleBox;

    private:
        void showModule (int index);

        TekkforgeProcessor& processor;

        juce::ToggleButton bypassButton { "Bypass" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

        LabeledKnob inputKnob, mixKnob, outputKnob;

        juce::Label osLabel;
        juce::ComboBox osBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAttachment;
        juce::Label latencyLabel;

        LevelMeter inputMeter, outputMeter;

        std::vector<ModuleUiSpec> moduleSpecs;
        RackList rackList;
        std::vector<std::unique_ptr<ModuleView>> moduleViews;
        int shownModule = 0;

        juce::Rectangle<int> headerArea, rackArea, moduleArea, globalArea;
        int lastLatency = -1;
        double lastSampleRate = 0.0;
        int lastOsIndex = -1;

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
        double lastTickMs = 0.0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TekkforgeEditor)
    };
}
