#include "ui/TekkLookAndFeel.h"

namespace tekk
{
    TekkLookAndFeel::TekkLookAndFeel()
    {
        using namespace colours;

        setColourScheme ({ background, panel, panel, panelEdge, text, accent,
                           juce::Colours::white, accent, text });

        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::Slider::rotarySliderFillColourId, accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, panelEdge);
        setColour (juce::Slider::thumbColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::outlineWhenEditingColourId, accent);
        setColour (juce::TextEditor::outlineColourId, panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::TextEditor::backgroundColourId, background);
        setColour (juce::ComboBox::backgroundColourId, panelEdge);
        setColour (juce::ComboBox::outlineColourId, panelEdge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
        setColour (juce::TextButton::buttonColourId, panelEdge);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::ToggleButton::textColourId, text);
        setColour (juce::ToggleButton::tickColourId, accent);
        setColour (juce::ToggleButton::tickDisabledColourId, textDim);
        setColour (juce::TooltipWindow::backgroundColourId, panel.brighter (0.1f));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, panelEdge);
    }

    void TekkLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float pos, float startAngle, float endAngle, juce::Slider& slider)
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax (2.0f, radius * 0.14f);
        const float arcR = radius - lineW * 0.5f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        juce::Path bg;
        bg.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderOutlineColourId));
        g.strokePath (bg, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Bipolare Regler (z.B. Bias, Tilt): Bogen startet in der Mitte bei 0
        float fromAngle = startAngle;
        if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)
            fromAngle = startAngle + static_cast<float> (slider.valueToProportionOfLength (0.0)) * (endAngle - startAngle);

        juce::Path val;
        val.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (val, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto tip = centre.getPointOnCircumference (arcR * 0.65f, angle);
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.drawLine ({ centre, tip }, lineW * 0.6f);
    }

    void TekkLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& bgColour,
                                                bool highlighted, bool down)
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto c = bgColour;
        if (down)             c = colours::accent;
        else if (highlighted) c = c.brighter (0.15f);

        g.setColour (c);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (colours::panelEdge.brighter (0.2f));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }
}
