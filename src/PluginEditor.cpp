#include "PluginEditor.h"
#include "params/ParameterIDs.h"
#include "params/Parameters.h"

namespace tekk
{
    namespace
    {
        constexpr std::array<int, 5> scalePercents { 75, 100, 125, 150, 200 };

        void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
        {
            g.setColour (colours::panel);
            g.fillRoundedRectangle (area.toFloat(), 6.0f);
            g.setColour (colours::panelEdge);
            g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 6.0f, 1.0f);

            if (title.isNotEmpty())
            {
                g.setColour (colours::textDim);
                g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
                g.drawText (title, area.removeFromTop (28).reduced (14, 0), juce::Justification::centredLeft);
            }
        }
    }

    //==========================================================================
    LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                              const juce::String& name, const juce::String& tooltip)
    {
        addAndMakeVisible (label);
        addAndMakeVisible (slider);

        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (13.0f, juce::Font::bold));

        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
        slider.setTooltip (tooltip);
        slider.setDoubleClickReturnValue (true, static_cast<double> (
            apvts.getParameterRange (paramId).convertFrom0to1 (apvts.getParameter (paramId)->getDefaultValue())));

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    }

    void LabeledKnob::resized()
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (18));
        slider.setBounds (r);
    }

    //==========================================================================
    MainPanel::MainPanel (TekkforgeProcessor& p)
        : processor (p),
          inputKnob  (p.getApvts(), pid::inputGain,  "Input",
                      "Pegel vor der Bearbeitung: mehr Input = die spaeteren Verzerrer werden haerter angefahren."),
          mixKnob    (p.getApvts(), pid::mix,        "Mix",
                      "Mischt das bearbeitete Signal mit dem Original; 100 % = nur bearbeitet."),
          outputKnob (p.getApvts(), pid::outputGain, "Output",
                      "Pegel am Ausgang, wirkt auf das fertige Signal inklusive Original-Anteil."),
          inputMeter (p.getInputLevels(), "IN"),
          outputMeter (p.getOutputLevels(), "OUT")
    {
        auto& apvts = processor.getApvts();

        addAndMakeVisible (bypassButton);
        bypassButton.setTooltip ("Schaltet das Plugin knackfrei auf das unbearbeitete Signal, ohne Zeitversatz.");
        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, pid::bypass, bypassButton);

        addAndMakeVisible (inputKnob);
        addAndMakeVisible (mixKnob);
        addAndMakeVisible (outputKnob);

        addAndMakeVisible (osLabel);
        osLabel.setText ("Oversampling", juce::dontSendNotification);
        osLabel.setJustificationType (juce::Justification::centred);
        osLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));

        addAndMakeVisible (osBox);
        osBox.addItemList (oversamplingChoices(), 1);
        osBox.setTooltip ("Rechnet die Verzerrung intern mit hoeherer Samplerate: weniger harsches Aliasing, "
                          "kostet CPU und etwas Latenz.");
        osAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pid::oversampling, osBox);

        addAndMakeVisible (latencyLabel);
        latencyLabel.setJustificationType (juce::Justification::centred);
        latencyLabel.setColour (juce::Label::textColourId, colours::textDim);
        latencyLabel.setFont (juce::FontOptions (11.0f));
        latencyLabel.setTooltip ("Latenz, die an FL gemeldet wird; FL gleicht sie automatisch aus.");

        addAndMakeVisible (inputMeter);
        addAndMakeVisible (outputMeter);

        addAndMakeVisible (scaleBox);
        for (size_t i = 0; i < scalePercents.size(); ++i)
            scaleBox.addItem (juce::String (scalePercents[i]) + " %", static_cast<int> (i) + 1);
        scaleBox.setTooltip ("UI-Groesse; das Fenster laesst sich auch an der Ecke ziehen.");
    }

    void MainPanel::tick (float elapsedSeconds)
    {
        inputMeter.update (elapsedSeconds);
        outputMeter.update (elapsedSeconds);

        const int latency = processor.getReportedLatency();
        const double sr = processor.getCurrentSampleRate();
        const int osIndex = osBox.getSelectedItemIndex();

        if (latency != lastLatency || ! juce::exactlyEqual (sr, lastSampleRate) || osIndex != lastOsIndex)
        {
            lastLatency = latency;
            lastSampleRate = sr;
            lastOsIndex = osIndex;

            const double ms = sr > 0.0 ? 1000.0 * latency / sr : 0.0;
            latencyLabel.setText ("Latenz: " + juce::String (latency) + " smp / " + juce::String (ms, 2) + " ms",
                                  juce::dontSendNotification);
            repaint (flowArea);
        }
    }

    void MainPanel::paintSignalFlow (juce::Graphics& g, juce::Rectangle<int> area)
    {
        // Signalkette als Boxen, damit man sieht, was aktiv ist.
        const int osIndex = juce::jmax (0, osBox.getSelectedItemIndex());
        const juce::String osText = osIndex == 0 ? juce::String ("OFF") : oversamplingChoices()[osIndex];

        struct Box { juce::String title, value; bool highlight; };
        const std::array<Box, 5> boxes { {
            { "INPUT",        "Gain",                 false },
            { "OVERSAMPLING", osText,                 osIndex > 0 },
            { "FX-RACK",      "Module ab Phase 2",    false },
            { "MIX",          "Dry latenzkomp.",      false },
            { "OUTPUT",       "Gain",                 false },
        } };

        area = area.reduced (30, 0).withSizeKeepingCentre (area.getWidth() - 60, 90);
        const int arrowW = 34;
        const int boxW = (area.getWidth() - arrowW * 4) / 5;

        for (size_t i = 0; i < boxes.size(); ++i)
        {
            auto box = area.removeFromLeft (boxW).toFloat();

            g.setColour (boxes[i].highlight ? colours::accentDim : colours::panelEdge);
            g.fillRoundedRectangle (box, 6.0f);
            g.setColour (boxes[i].highlight ? colours::accent : colours::panelEdge.brighter (0.3f));
            g.drawRoundedRectangle (box.reduced (0.5f), 6.0f, 1.0f);

            g.setColour (colours::text);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (boxes[i].title, box.withTrimmedBottom (box.getHeight() * 0.45f), juce::Justification::centredBottom);

            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (boxes[i].value, box.withTrimmedTop (box.getHeight() * 0.58f), juce::Justification::centredTop);

            if (i + 1 < boxes.size())
            {
                auto arrow = area.removeFromLeft (arrowW).toFloat();
                const auto c = arrow.getCentre();
                g.setColour (colours::textDim);
                g.drawArrow ({ c.x - 11.0f, c.y, c.x + 11.0f, c.y }, 2.0f, 9.0f, 9.0f);
            }
        }
    }

    void MainPanel::paint (juce::Graphics& g)
    {
        g.fillAll (colours::background);

        // Header
        auto header = headerArea;
        g.setColour (colours::panel);
        g.fillRect (header);
        g.setColour (colours::accent);
        g.fillRect (header.removeFromBottom (2));

        g.setColour (colours::text);
        g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
        g.drawText ("TEKKFORGE", 22, 0, 260, headerArea.getHeight(), juce::Justification::centredLeft);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (juce::String ("v") + JucePlugin_VersionString + "  |  Hardtekk Kick FX",
                    210, 0, 300, headerArea.getHeight(), juce::Justification::centredLeft);

        drawPanel (g, flowArea, "SIGNALKETTE");
        paintSignalFlow (g, flowArea.withTrimmedTop (28));

        drawPanel (g, globalArea, {});
    }

    void MainPanel::resized()
    {
        auto area = getLocalBounds();

        headerArea = area.removeFromTop (56);
        {
            auto h = headerArea.withTrimmedBottom (2);
            scaleBox.setBounds (h.removeFromRight (110).reduced (12, 14));
            bypassButton.setBounds (h.removeFromRight (100).reduced (6, 12));
        }

        area.reduce (16, 16);

        globalArea = area.removeFromBottom (190);
        area.removeFromBottom (16);
        flowArea = area;

        // Global-Leiste: Knobs links, Oversampling Mitte, Meter rechts
        auto g = globalArea.reduced (16, 12);

        auto meters = g.removeFromRight (170);
        inputMeter.setBounds (meters.removeFromLeft (78));
        meters.removeFromLeft (14);
        outputMeter.setBounds (meters.removeFromLeft (78));

        g.removeFromRight (24);

        const int knobW = 110;
        inputKnob.setBounds (g.removeFromLeft (knobW));
        g.removeFromLeft (10);
        mixKnob.setBounds (g.removeFromLeft (knobW));
        g.removeFromLeft (10);
        outputKnob.setBounds (g.removeFromLeft (knobW));
        g.removeFromLeft (30);

        auto os = g.removeFromLeft (170).withSizeKeepingCentre (170, 90);
        osLabel.setBounds (os.removeFromTop (20));
        osBox.setBounds (os.removeFromTop (30).reduced (20, 2));
        os.removeFromTop (6);
        latencyLabel.setBounds (os.removeFromTop (20));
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

        lastTickMs = juce::Time::getMillisecondCounterHiRes();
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
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float elapsed = static_cast<float> (juce::jlimit (0.0, 0.25, (now - lastTickMs) * 0.001));
        lastTickMs = now;
        panel.tick (elapsed);
    }
}
