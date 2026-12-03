#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "PluginProcessor.h"
#include "ui/TransferCurve.h"

namespace tekk
{
    // Drehregler mit Name drueber und Wert drunter, an einen APVTS-Parameter gebunden.
    class LabeledKnob final : public juce::Component
    {
    public:
        LabeledKnob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                     const juce::String& name, const juce::String& tooltip);

        void resized() override;

    private:
        juce::Label label;
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // Beschreibung eines Moduls fuers UI
    struct ModuleUiSpec
    {
        struct Knob { const char* id; const char* name; const char* tooltip; };

        enum class Curve { saturation, distortionA, distortionB, clipper };

        const char* name;
        const char* onId;
        const char* typeId;      // nullptr = kein Typ-Auswahlfeld
        const char* typeTooltip;
        const char* description; // Ein Satz unter dem Titel
        std::vector<Knob> knobs;
        Curve curve;
    };

    std::vector<ModuleUiSpec> createModuleUiSpecs();

    // Rechte Seite: Regler eines Moduls + Kennlinie (+ Clip-Anzeige beim Clipper)
    class ModuleView final : public juce::Component
    {
    public:
        ModuleView (TekkforgeProcessor& p, const ModuleUiSpec& spec);

        void paint (juce::Graphics&) override;
        void resized() override;
        void tick();

    private:
        void updateCurve();
        std::vector<float> currentCurveKey() const;
        float raw (const char* id) const;

        TekkforgeProcessor& processor;
        const ModuleUiSpec spec;

        juce::Label typeLabel;
        juce::ComboBox typeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment;

        std::vector<std::unique_ptr<LabeledKnob>> knobs;
        TransferCurve curve;

        std::vector<float> lastKey;

        // Clipper
        float clipDisplayDb = 0.0f;
        float clipHoldSeconds = 0.0f;
        juce::Rectangle<int> clipArea;
    };

    // Linke Seite: Modulliste mit An/Aus und Auswahl
    class RackList final : public juce::Component
    {
    public:
        RackList (TekkforgeProcessor& p, const std::vector<ModuleUiSpec>& specs);

        std::function<void (int)> onSelect;

        void setSelected (int index);
        int getSelected() const noexcept { return selected; }

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        struct Row
        {
            std::unique_ptr<juce::ToggleButton> power;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
            juce::String name;
            juce::Rectangle<int> bounds;
        };

        std::vector<Row> rows;
        int selected = 0;
    };
}
