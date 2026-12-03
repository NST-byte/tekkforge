#include "ui/ModuleViews.h"
#include "ui/TekkLookAndFeel.h"
#include "params/ParameterIDs.h"
#include "params/Parameters.h"
#include "dsp/Shapers.h"
#include "dsp/modules/ClipperModule.h"
#include "dsp/modules/DistortionModule.h"
#include "dsp/modules/SaturationModule.h"

namespace tekk
{
    //==========================================================================
    LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                              const juce::String& name, const juce::String& tooltip)
    {
        addAndMakeVisible (label);
        addAndMakeVisible (slider);

        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        label.setTooltip (tooltip);

        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        slider.setTooltip (tooltip);

        auto* param = apvts.getParameter (paramId);
        jassert (param != nullptr);
        slider.setDoubleClickReturnValue (true, static_cast<double> (
            apvts.getParameterRange (paramId).convertFrom0to1 (param->getDefaultValue())));

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    }

    void LabeledKnob::resized()
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (18));
        slider.setBounds (r);
    }

    //==========================================================================
    std::vector<ModuleUiSpec> createModuleUiSpecs()
    {
        using C = ModuleUiSpec::Curve;

        const char* distTypeTip =
            "Kennlinie: Soft Clip rund, Hard Clip brutal, Overdrive asymmetrisch, Foldback/Wavefolder "
            "falten den Ton metallisch, Rectify klingt eine Oktave hoeher, Bitcrush macht digitalen Dreck.";

        auto distKnobs = [] (const pid::DistIds& ids)
        {
            return std::vector<ModuleUiSpec::Knob> {
                { ids.drive,    "Drive",     "Wie hart das Signal in die Kennlinie gefahren wird; mehr = mehr Verzerrung (bei Bitcrush: weniger Bits und Samplerate)." },
                { ids.bias,     "Bias",      "Verschiebt den Arbeitspunkt: macht die Verzerrung asymmetrisch und erzeugt rauere, gerade Obertoene." },
                { ids.preTilt,  "Pre-Tilt",  "Kippt den Klang vor der Verzerrung: nach rechts werden die Hoehen staerker verzerrt, nach links der Bass." },
                { ids.postTone, "Post-Tone", "Klangfarbe nach der Verzerrung: links dunkler und weicher, rechts heller und aggressiver." },
                { ids.mix,      "Mix",       "Mischt die verzerrte Stufe mit dem Signal davor; 100 % = nur verzerrt." },
            };
        };

        return {
            { "Saturation", pid::satOn, pid::satType,
              "Charakter: Tape rund und warm, Tube asymmetrisch mit mehr Obertoenen, Transistor mit haerterem Knick.",
              "Weiche Saettigung fuer Waerme und Dichte.",
              {
                  { pid::satDrive, "Drive", "Wie stark gesaettigt wird; mehr = dichter und lauter." },
                  { pid::satTone,  "Tone",  "Klangfarbe danach: links dunkler, rechts heller." },
                  { pid::satMix,   "Mix",   "Mischt die Saettigung mit dem Original; 100 % = nur gesaettigt." },
              },
              C::saturation },

            { "Distortion A", pid::distA.on, pid::distA.type, distTypeTip,
              "Hauptverzerrung, das Herzstueck fuer den Hardtekk-Sound.",
              distKnobs (pid::distA), C::distortionA },

            { "Distortion B", pid::distB.on, pid::distB.type, distTypeTip,
              "Zweite Verzerrung zum Stapeln, z.B. Soft Clip in A und Foldback in B.",
              distKnobs (pid::distB), C::distortionB },

            { "Clipper", pid::clipOn, nullptr, nullptr,
              "Schneidet alles ueber der Ceiling ab, damit nichts ueber 0 dB geht.",
              {
                  { pid::clipCeiling,  "Ceiling",  "Hoechster Pegel, der rauskommt; alles darueber wird abgeschnitten." },
                  { pid::clipSoftness, "Softness", "0 % = harte Kante (lauter, kantiger), hoeher = weicher Uebergang (runder, etwas leiser)." },
                  { pid::clipMix,      "Mix",      "Mischt den Clipper mit dem Signal davor; unter 100 % kann die Ceiling ueberschritten werden." },
              },
              C::clipper },
        };
    }

    //==========================================================================
    ModuleView::ModuleView (TekkforgeProcessor& p, const ModuleUiSpec& s)
        : processor (p), spec (s)
    {
        auto& apvts = processor.getApvts();

        if (spec.typeId != nullptr)
        {
            addAndMakeVisible (typeLabel);
            typeLabel.setText ("Type", juce::dontSendNotification);
            typeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            typeLabel.setJustificationType (juce::Justification::centredRight);

            addAndMakeVisible (typeBox);
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (spec.typeId)))
                typeBox.addItemList (choice->choices, 1);
            typeBox.setTooltip (spec.typeTooltip);
            typeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, spec.typeId, typeBox);
        }

        for (const auto& k : spec.knobs)
        {
            knobs.push_back (std::make_unique<LabeledKnob> (apvts, k.id, k.name, k.tooltip));
            addAndMakeVisible (*knobs.back());
        }

        addAndMakeVisible (curve);
        updateCurve();
    }

    float ModuleView::raw (const char* id) const
    {
        auto* v = processor.getApvts().getRawParameterValue (id);
        return v != nullptr ? v->load() : 0.0f;
    }

    std::vector<float> ModuleView::currentCurveKey() const
    {
        using C = ModuleUiSpec::Curve;
        switch (spec.curve)
        {
            case C::saturation:  return { raw (pid::satType), raw (pid::satDrive) };
            case C::distortionA: return { raw (pid::distA.type), raw (pid::distA.drive), raw (pid::distA.bias) };
            case C::distortionB: return { raw (pid::distB.type), raw (pid::distB.drive), raw (pid::distB.bias) };
            case C::clipper:     return { raw (pid::clipCeiling), raw (pid::clipSoftness) };
        }
        return {};
    }

    void ModuleView::updateCurve()
    {
        using C = ModuleUiSpec::Curve;
        lastKey = currentCurveKey();

        if (spec.curve == C::saturation)
        {
            const auto type = SaturationModule::shapeFor (juce::roundToInt (raw (pid::satType)));
            const double g = juce::Decibels::decibelsToGain (static_cast<double> (raw (pid::satDrive)));
            curve.setCurve ([type, g] (double x) { return shape::f (type, g * x); }, 1.0);
            return;
        }

        if (spec.curve == C::clipper)
        {
            const double c = juce::Decibels::decibelsToGain (static_cast<double> (raw (pid::clipCeiling)));
            const double k = c * (1.0 - raw (pid::clipSoftness) * 0.01);
            curve.setCurve ([c, k] (double x) { return ClipperModule::curve (x, c, k); }, 1.5, c);
            return;
        }

        const auto& ids = spec.curve == C::distortionA ? pid::distA : pid::distB;
        const int type = juce::roundToInt (raw (ids.type));
        const float driveDb = raw (ids.drive);
        const double g = juce::Decibels::decibelsToGain (static_cast<double> (driveDb));
        const double b = raw (ids.bias) * 0.01 * DistortionModule::maxBias;
        const auto kind = DistortionModule::kindFor (type);

        if (kind.crush)
        {
            const double step = 2.0 / std::pow (2.0, DistortionModule::crushBitsFor (driveDb));
            curve.setCurve ([step, b] (double x)
            {
                const double v = juce::jlimit (-1.0, 1.0, x + b);
                return std::round (v / step) * step - std::round (b / step) * step;
            }, 1.0);
        }
        else
        {
            const auto sh = kind.shape;
            curve.setCurve ([sh, g, b] (double x) { return shape::f (sh, g * x + b) - shape::f (sh, b); }, 1.0);
        }
    }

    void ModuleView::tick()
    {
        if (currentCurveKey() != lastKey)
            updateCurve();

        if (spec.curve == ModuleUiSpec::Curve::clipper)
        {
            constexpr float dt = 1.0f / 30.0f;
            const float over = processor.getClipper().fetchMaxOverDb();

            if (over >= clipDisplayDb)
            {
                clipDisplayDb = over;
                clipHoldSeconds = 0.0f;
            }
            else
            {
                clipHoldSeconds += dt;
                if (clipHoldSeconds > 1.0f)
                    clipDisplayDb = juce::jmax (0.0f, clipDisplayDb - 20.0f * dt);
            }

            repaint (clipArea);
        }
    }

    void ModuleView::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (44);

        g.setColour (colours::text);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (spec.name, top.removeFromTop (26), juce::Justification::centredLeft);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (spec.description, top, juce::Justification::centredLeft);

        if (spec.curve == ModuleUiSpec::Curve::clipper && ! clipArea.isEmpty())
        {
            const bool clipping = clipDisplayDb > 0.05f;
            auto a = clipArea;
            auto led = a.removeFromLeft (18).withSizeKeepingCentre (14, 14).toFloat();
            g.setColour (clipping ? juce::Colour (0xffff2020) : colours::panelEdge);
            g.fillEllipse (led);

            a.removeFromLeft (8);
            g.setColour (clipping ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (clipping ? "CLIP  -" + juce::String (clipDisplayDb, 1) + " dB" : juce::String ("CLIP  -"),
                        a, juce::Justification::centredLeft);
        }
    }

    void ModuleView::resized()
    {
        auto r = getLocalBounds();
        r.removeFromTop (50);

        auto right = r.removeFromRight (270);
        curve.setBounds (right.withSizeKeepingCentre (260, 260).withY (right.getY()));

        r.removeFromRight (20);

        if (spec.typeId != nullptr)
        {
            auto row = r.removeFromTop (30);
            typeLabel.setBounds (row.removeFromLeft (50));
            row.removeFromLeft (10);
            typeBox.setBounds (row.removeFromLeft (180));
            r.removeFromTop (10);
        }
        else
        {
            clipArea = r.removeFromTop (30).withWidth (220);
            r.removeFromTop (10);
        }

        constexpr int knobW = 120, knobH = 112, perRow = 3;
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int col = static_cast<int> (i) % perRow;
            const int row = static_cast<int> (i) / perRow;
            knobs[i]->setBounds (r.getX() + col * (knobW + 14), r.getY() + row * (knobH + 6), knobW, knobH);
        }
    }

    //==========================================================================
    RackList::RackList (TekkforgeProcessor& p, const std::vector<ModuleUiSpec>& specs)
    {
        auto& apvts = p.getApvts();

        for (const auto& s : specs)
        {
            Row row;
            row.name = s.name;
            row.power = std::make_unique<juce::ToggleButton>();
            row.power->setTooltip (juce::String (s.name) + " ein- oder ausschalten (blendet knackfrei um).");
            addAndMakeVisible (*row.power);
            row.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, s.onId, *row.power);
            rows.push_back (std::move (row));
        }

        for (auto& row : rows)
            row.power->onStateChange = [this] { repaint(); };
    }

    void RackList::setSelected (int index)
    {
        selected = juce::jlimit (0, static_cast<int> (rows.size()) - 1, index);
        repaint();
        if (onSelect)
            onSelect (selected);
    }

    void RackList::paint (juce::Graphics& g)
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            const bool isSel = static_cast<int> (i) == selected;
            const bool isOn = row.power->getToggleState();

            g.setColour (isSel ? colours::panelEdge.brighter (0.1f) : colours::panelEdge.withAlpha (0.5f));
            g.fillRoundedRectangle (row.bounds.toFloat(), 5.0f);

            if (isSel)
            {
                g.setColour (colours::accent);
                g.fillRoundedRectangle (row.bounds.withWidth (4).toFloat(), 2.0f);
            }

            g.setColour (isOn ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (14.0f, isSel ? juce::Font::bold : juce::Font::plain));
            g.drawText (row.name, row.bounds.withTrimmedLeft (48), juce::Justification::centredLeft);
        }
    }

    void RackList::resized()
    {
        auto r = getLocalBounds();
        for (auto& row : rows)
        {
            row.bounds = r.removeFromTop (44);
            row.power->setBounds (row.bounds.withTrimmedLeft (12).withWidth (28).withSizeKeepingCentre (28, 28));
            r.removeFromTop (6);
        }
    }

    void RackList::mouseDown (const juce::MouseEvent& e)
    {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].bounds.contains (e.getPosition()))
                setSelected (static_cast<int> (i));
    }
}
