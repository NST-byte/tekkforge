#include "ui/LevelMeter.h"
#include "ui/TekkLookAndFeel.h"

#include <cmath>

namespace tekk
{
    LevelMeter::LevelMeter (LevelData& source, juce::String meterTitle)
        : data (source), title (std::move (meterTitle))
    {
        setTooltip ("Pegel: der helle Balken zeigt die Spitzen, der volle Balken die Lautheit (RMS); "
                    "rote LED = ueber 0 dB, Klick drauf setzt sie zurueck.");
    }

    float LevelMeter::toDb (float gain) noexcept
    {
        return gain > 0.0f ? 20.0f * std::log10 (gain) : -120.0f;
    }

    float LevelMeter::dbToY (float db, juce::Rectangle<float> area) const noexcept
    {
        const float norm = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
        return area.getBottom() - norm * area.getHeight();
    }

    void LevelMeter::update (float elapsed)
    {
        channels = juce::jlimit (1, 2, data.numChannels.load (std::memory_order_relaxed));

        const float fallDb = 26.0f * elapsed; // Peak faellt mit 26 dB/s

        for (size_t ch = 0; ch < 2; ++ch)
        {
            const float pk = toDb (data.peak[ch].exchange (0.0f, std::memory_order_relaxed));
            const float rm = toDb (data.rms[ch].load (std::memory_order_relaxed));

            peakDb[ch] = juce::jmax (pk, peakDb[ch] - fallDb, minDb);
            rmsDb[ch]  = juce::jmax (rm, minDb);

            if (pk >= holdDb[ch])
            {
                holdDb[ch] = pk;
                holdTime[ch] = 0.0f;
            }
            else
            {
                holdTime[ch] += elapsed;
                if (holdTime[ch] > 1.5f)
                    holdDb[ch] = juce::jmax (minDb, holdDb[ch] - fallDb);
            }

            maxHoldDb = (ch == 0) ? holdDb[ch] : juce::jmax (maxHoldDb, holdDb[ch]);
        }

        if (data.clipped.exchange (false, std::memory_order_relaxed))
            clipLatched = true;

        repaint();
    }

    void LevelMeter::mouseDown (const juce::MouseEvent& e)
    {
        if (clipLedArea.contains (e.getPosition()))
        {
            clipLatched = false;
            repaint();
        }
    }

    void LevelMeter::paint (juce::Graphics& g)
    {
        auto area = getLocalBounds();

        // Titel + Clip-LED
        auto top = area.removeFromTop (18);
        clipLedArea = top.removeFromRight (18).reduced (3);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, top, juce::Justification::centredLeft);

        g.setColour (clipLatched ? juce::Colour (0xffff2020) : colours::panelEdge);
        g.fillEllipse (clipLedArea.toFloat());

        // Zahlenwert (Peak-Hold)
        auto bottom = area.removeFromBottom (16);
        g.setColour (maxHoldDb > 0.0f ? juce::Colour (0xffff5050) : colours::text);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (maxHoldDb <= minDb ? juce::String ("-inf") : juce::String (maxHoldDb, 1),
                    bottom, juce::Justification::centred);

        area.removeFromTop (4);
        area.removeFromBottom (4);

        // Skala rechts
        auto scale = area.removeFromRight (22).toFloat();
        auto bars  = area.toFloat();

        g.setFont (juce::FontOptions (9.0f));
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f })
        {
            const float y = dbToY (db, bars);
            g.setColour (colours::textDim.withAlpha (0.8f));
            g.drawText (juce::String (static_cast<int> (db)), scale.withY (y - 6.0f).withHeight (12.0f),
                        juce::Justification::centredRight);
            g.setColour (colours::panelEdge.withAlpha (juce::exactlyEqual (db, 0.0f) ? 1.0f : 0.5f));
            g.drawHorizontalLine (juce::roundToInt (y), bars.getX(), bars.getRight());
        }

        // Balken
        const float gap = 3.0f;
        const float barW = (bars.getWidth() - gap * static_cast<float> (channels - 1)) / static_cast<float> (channels);

        for (int ch = 0; ch < channels; ++ch)
        {
            const auto idx = static_cast<size_t> (ch);
            auto bar = juce::Rectangle<float> (bars.getX() + static_cast<float> (ch) * (barW + gap), bars.getY(),
                                               barW, bars.getHeight());

            g.setColour (colours::background);
            g.fillRect (bar);

            const float yPeak = dbToY (peakDb[idx], bar);
            const float yRms  = dbToY (rmsDb[idx], bar);
            const float y0    = dbToY (0.0f, bar);

            // Peak: duenn/hell
            g.setColour (colours::accent.withAlpha (0.35f));
            g.fillRect (bar.withTop (yPeak));

            // RMS: voll
            g.setColour (colours::accent);
            g.fillRect (bar.withTop (yRms));

            // Ueber 0 dB rot
            if (yPeak < y0)
            {
                g.setColour (juce::Colour (0xffff2020));
                g.fillRect (bar.withTop (yPeak).withBottom (y0));
            }

            // Peak-Hold-Linie
            g.setColour (colours::text);
            g.fillRect (bar.withY (dbToY (holdDb[idx], bar) - 1.0f).withHeight (2.0f));
        }
    }
}
