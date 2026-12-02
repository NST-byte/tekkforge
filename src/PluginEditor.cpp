#include "PluginEditor.h"
#include "params/ParameterIDs.h"
#include "params/Parameters.h"

namespace tekk
{
    namespace
    {
        constexpr std::array<int, 5> scalePercents { 75, 100, 125, 150, 200 };

        void drawSection (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
        {
            g.setColour (colours::panel);
            g.fillRoundedRectangle (area.toFloat(), 6.0f);
            g.setColour (colours::panelEdge);
            g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 6.0f, 1.0f);

            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (title, area.removeFromTop (30).reduced (14, 0), juce::Justification::centredLeft);
        }
    }

    //==========================================================================
    void ActivityLed::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (colours::accentDim.darker (0.6f).interpolatedWith (colours::accent, level));
        g.fillEllipse (r);
        g.setColour (colours::panelEdge.brighter (0.3f));
        g.drawEllipse (r, 1.0f);
    }

    //==========================================================================
    MainPanel::MainPanel (TekkforgeProcessor& p) : processor (p)
    {
        auto& apvts = processor.getApvts();

        // --- Routing --------------------------------------------------------
        addAndMakeVisible (multiOutButton);
        multiOutButton.setTooltip ("Multi-Out: Kick, Snare und Reverse Bass gehen NUR auf ihre eigenen Outs "
                                   "(Out 2/3/4) und nicht zusaetzlich auf den Main-Out. "
                                   "Aus: alles auf Out 1. Ist ein Einzel-Out im Host deaktiviert, "
                                   "landet das Signal trotzdem auf Main.");
        multiOutAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            apvts, pid::multiOut, multiOutButton);

        addAndMakeVisible (masterGainSlider);
        masterGainSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        masterGainSlider.setTooltip ("Master Gain: Gesamtpegel aller Outputs (-24 bis +6 dB), geglaettet.");
        masterGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, pid::masterGain, masterGainSlider);

        addAndMakeVisible (masterGainLabel);
        masterGainLabel.setText ("Master Gain", juce::dontSendNotification);
        masterGainLabel.setJustificationType (juce::Justification::centred);

        // --- Notenbelegung --------------------------------------------------
        const std::array<const char*, numTriggers> ids    { pid::noteKick, pid::noteSnare, pid::noteRoll, pid::noteRevBass };
        const std::array<const char*, numTriggers> labels { "Kick", "Snare", "Snare Roll", "Reverse Bass" };
        const std::array<const char*, numTriggers> tips   {
            "MIDI-Note, die die Kick ausloest.",
            "MIDI-Note, die die Snare ausloest.",
            "MIDI-Note fuer den Snare-Roll (Roll-Logik kommt in Phase 6, bis dahin ein einzelner Snare-Hit).",
            "MIDI-Note, die den Reverse Bass ausloest."
        };

        for (size_t i = 0; i < noteRows.size(); ++i)
        {
            auto& row = noteRows[i];

            addAndMakeVisible (row.led);
            addAndMakeVisible (row.label);
            addAndMakeVisible (row.box);

            row.label.setText (labels[i], juce::dontSendNotification);

            for (int n = 0; n < 128; ++n)
                row.box.addItem (midiNoteToFlName (n), n + 1);

            row.box.setTooltip (tips[i]);
            row.label.setTooltip (tips[i]);

            row.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
                apvts, ids[i], row.box);
        }

        // --- Preview --------------------------------------------------------
        const std::array<const char*, numEngines> previewNames { "Kick", "Snare", "Reverse Bass" };
        for (size_t i = 0; i < previewButtons.size(); ++i)
        {
            auto& b = previewButtons[i];
            addAndMakeVisible (b);
            b.setButtonText (juce::String ("Preview ") + previewNames[i]);
            b.setTooltip (juce::String ("Loest ") + previewNames[i] + " ohne MIDI aus (volle Velocity).");
            b.onClick = [this, i] { processor.requestPreview (static_cast<Engine> (i)); };
        }

        // --- Skalierung -----------------------------------------------------
        addAndMakeVisible (scaleBox);
        for (size_t i = 0; i < scalePercents.size(); ++i)
            scaleBox.addItem (juce::String (scalePercents[i]) + " %", static_cast<int> (i) + 1);
        scaleBox.setTooltip ("UI-Groesse. Fenster laesst sich auch an der Ecke ziehen (75-200 %).");

        for (auto& c : lastTriggerCounts)
            c = 0;
        for (int t = 0; t < numTriggers; ++t)
            lastTriggerCounts[static_cast<size_t> (t)] = processor.getTriggerCount (static_cast<Trigger> (t));
    }

    void MainPanel::pollActivity()
    {
        for (int t = 0; t < numTriggers; ++t)
        {
            const auto idx = static_cast<size_t> (t);
            const auto now = processor.getTriggerCount (static_cast<Trigger> (t));
            if (now != lastTriggerCounts[idx])
            {
                lastTriggerCounts[idx] = now;
                noteRows[idx].led.flash();
            }
            else
            {
                noteRows[idx].led.decay();
            }
        }
    }

    void MainPanel::paint (juce::Graphics& g)
    {
        g.fillAll (colours::background);

        // Header
        auto header = getLocalBounds().removeFromTop (64);
        g.setColour (colours::panel);
        g.fillRect (header);
        g.setColour (colours::accent);
        g.fillRect (header.removeFromBottom (2));

        g.setColour (colours::text);
        g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
        g.drawText ("TEKKFORGE", 24, 0, 300, 62, juce::Justification::centredLeft);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (juce::String ("v") + JucePlugin_VersionString + "  |  Hardtekk Kick & Snare Synth",
                    230, 0, 400, 62, juce::Justification::centredLeft);

        drawSection (g, routingArea, "ROUTING");
        drawSection (g, notesArea,   "MIDI-NOTEN (FL-Notennamen, C5 = 60)");
        drawSection (g, previewArea, "PREVIEW");
        drawSection (g, infoArea,    "INFO");

        auto info = infoArea.reduced (14).withTrimmedTop (24);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText ("Phase 1: Infrastruktur-Build. Die Sounds sind Test-Blips (Sinus mit Pitch-Sweep), "
                          "damit MIDI-Mapping, Timing und Output-Routing geprueft werden koennen.\n\n"
                          "Outs: 1 = Main, 2 = Kick, 3 = Snare, 4 = Reverse Bass.\n"
                          "Multi-Out an: Einzelsignale nur auf ihren eigenen Outs.",
                          info, juce::Justification::topLeft, 8);
    }

    void MainPanel::resized()
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop (64);
        scaleBox.setBounds (header.removeFromRight (130).reduced (16, 18));

        area.reduce (20, 20);

        auto top = area.removeFromTop (330);
        routingArea = top.removeFromLeft (300);
        top.removeFromLeft (20);
        notesArea = top;

        area.removeFromTop (20);
        previewArea = area.removeFromLeft (620);
        area.removeFromLeft (20);
        infoArea = area;

        // Routing
        {
            auto r = routingArea.reduced (14).withTrimmedTop (24);
            multiOutButton.setBounds (r.removeFromTop (36));
            r.removeFromTop (16);
            masterGainLabel.setBounds (r.removeFromTop (22));
            masterGainSlider.setBounds (r.removeFromTop (150).withSizeKeepingCentre (140, 150));
        }

        // Noten
        {
            auto r = notesArea.reduced (14).withTrimmedTop (30);
            for (auto& row : noteRows)
            {
                auto line = r.removeFromTop (44);
                row.led.setBounds (line.removeFromLeft (18).withSizeKeepingCentre (14, 14));
                line.removeFromLeft (10);
                row.label.setBounds (line.removeFromLeft (160));
                row.box.setBounds (line.removeFromLeft (200).reduced (0, 6));
                r.removeFromTop (12);
            }
        }

        // Preview
        {
            auto r = previewArea.reduced (14).withTrimmedTop (34);
            const int w = (r.getWidth() - 2 * 14) / 3;
            for (auto& b : previewButtons)
            {
                b.setBounds (r.removeFromLeft (w).withHeight (90));
                r.removeFromLeft (14);
            }
        }
    }

    //==========================================================================
    TekkforgeEditor::TekkforgeEditor (TekkforgeProcessor& p)
        : AudioProcessorEditor (p), processor (p), panel (p)
    {
        // Vor setResizeLimits lesen: das loest schon resized() aus und wuerde den Wert ueberschreiben.
        const float initialScale = processor.getUiScale();

        setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (panel);
        panel.setBounds (0, 0, MainPanel::baseWidth, MainPanel::baseHeight);

        setResizable (true, true);
        setResizeLimits (juce::roundToInt (MainPanel::baseWidth * 0.75f), juce::roundToInt (MainPanel::baseHeight * 0.75f),
                         MainPanel::baseWidth * 2, MainPanel::baseHeight * 2);
        getConstrainer()->setFixedAspectRatio (static_cast<double> (MainPanel::baseWidth) / MainPanel::baseHeight);

        panel.scaleBox.onChange = [this]
        {
            const int idx = panel.scaleBox.getSelectedItemIndex();
            if (idx >= 0 && idx < static_cast<int> (scalePercents.size()))
                applyScale (static_cast<float> (scalePercents[static_cast<size_t> (idx)]) / 100.0f);
        };

        applyScale (initialScale);
        startTimerHz (30);
    }

    TekkforgeEditor::~TekkforgeEditor()
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void TekkforgeEditor::applyScale (float scale)
    {
        scale = juce::jlimit (0.75f, 2.0f, scale);
        setSize (juce::roundToInt (MainPanel::baseWidth * scale), juce::roundToInt (MainPanel::baseHeight * scale));
    }

    void TekkforgeEditor::paint (juce::Graphics& g)
    {
        g.fillAll (colours::background);
    }

    void TekkforgeEditor::resized()
    {
        const float scale = static_cast<float> (getWidth()) / static_cast<float> (MainPanel::baseWidth);
        panel.setTransform (juce::AffineTransform::scale (scale));
        processor.setUiScale (scale);

        // Combobox auf passenden Eintrag setzen, ohne erneut zu skalieren
        const int percent = juce::roundToInt (scale * 100.0f);
        int match = 0;
        for (size_t i = 0; i < scalePercents.size(); ++i)
            if (std::abs (scalePercents[i] - percent) <= 1)
                match = static_cast<int> (i) + 1;

        if (match > 0)
            panel.scaleBox.setSelectedId (match, juce::dontSendNotification);
        else
            panel.scaleBox.setText (juce::String (percent) + " %", juce::dontSendNotification);
    }

    void TekkforgeEditor::timerCallback()
    {
        panel.pollActivity();
    }
}
