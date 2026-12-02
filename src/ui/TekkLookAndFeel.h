#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tekk
{
    namespace colours
    {
        inline const juce::Colour background { 0xff121316 };
        inline const juce::Colour panel      { 0xff1b1d22 };
        inline const juce::Colour panelEdge  { 0xff2a2d34 };
        inline const juce::Colour text       { 0xffe6e6e6 };
        inline const juce::Colour textDim    { 0xff8a8f99 };
        inline const juce::Colour accent     { 0xffff4a1c }; // Hardtekk-Orange/Rot
        inline const juce::Colour accentDim  { 0xff7a2a14 };
    }

    class TekkLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        TekkLookAndFeel();

        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;

        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                                   bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    };
}
