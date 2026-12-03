#include "ui/TransferCurve.h"
#include "ui/TekkLookAndFeel.h"

namespace tekk
{
    TransferCurve::TransferCurve()
    {
        setTooltip ("Kennlinie: links rein, hoch raus; je staerker die Kurve von der Diagonale abweicht, desto mehr Verzerrung.");
    }

    void TransferCurve::setCurve (const std::function<double (double)>& fn, double inRange, double ceiling)
    {
        constexpr int numPoints = 257;
        range = inRange;
        ceilingLine = ceiling;
        points.resize (numPoints);

        for (int i = 0; i < numPoints; ++i)
        {
            const double x = -inRange + 2.0 * inRange * i / (numPoints - 1);
            points[static_cast<size_t> (i)] = static_cast<float> (fn (x));
        }

        repaint();
    }

    void TransferCurve::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat().reduced (1.0f);

        g.setColour (colours::background);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (colours::panelEdge);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        auto plot = bounds.reduced (10.0f);
        const double yRange = range * 1.15;

        auto toX = [&] (double x) { return plot.getX() + static_cast<float> ((x + range) / (2.0 * range)) * plot.getWidth(); };
        auto toY = [&] (double y)
        {
            const double c = juce::jlimit (-yRange, yRange, y);
            return plot.getCentreY() - static_cast<float> (c / yRange) * plot.getHeight() * 0.5f;
        };

        // Achsen + Diagonale
        g.setColour (colours::panelEdge);
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
        g.drawVerticalLine (juce::roundToInt (plot.getCentreX()), plot.getY(), plot.getBottom());

        g.setColour (colours::textDim.withAlpha (0.35f));
        g.drawLine (toX (-range), toY (-range), toX (range), toY (range), 1.0f);

        if (ceilingLine > 0.0)
        {
            const float dash[] = { 4.0f, 4.0f };
            g.setColour (juce::Colour (0xffff5050).withAlpha (0.7f));
            g.drawDashedLine ({ plot.getX(), toY (ceilingLine), plot.getRight(), toY (ceilingLine) }, dash, 2);
            g.drawDashedLine ({ plot.getX(), toY (-ceilingLine), plot.getRight(), toY (-ceilingLine) }, dash, 2);
        }

        if (points.size() < 2)
            return;

        juce::Path p;
        const auto n = points.size();
        for (size_t i = 0; i < n; ++i)
        {
            const double x = -range + 2.0 * range * static_cast<double> (i) / static_cast<double> (n - 1);
            const auto pt = juce::Point<float> (toX (x), toY (points[i]));
            if (i == 0) p.startNewSubPath (pt);
            else        p.lineTo (pt);
        }

        g.setColour (colours::accent);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}
