#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace tekk
{
    // Zeigt die Kennlinie (Eingang -> Ausgang) eines Verzerrers. Diagonale = unbearbeitet.
    class TransferCurve final : public juce::Component,
                                public juce::SettableTooltipClient
    {
    public:
        TransferCurve();

        // fn wird ueber den Eingangsbereich [-inRange, inRange] abgetastet.
        // ceiling > 0 zeichnet gestrichelte Linien bei +-ceiling.
        void setCurve (const std::function<double (double)>& fn, double inRange, double ceiling = 0.0);

        void paint (juce::Graphics&) override;

    private:
        std::vector<float> points;
        double range = 1.0;
        double ceilingLine = 0.0;
    };
}
