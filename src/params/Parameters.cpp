#include "params/Parameters.h"
#include "params/ParameterIDs.h"

namespace tekk
{
    juce::StringArray oversamplingChoices()  { return { "1x", "2x", "4x", "8x" }; }
    juce::StringArray saturationTypeNames()  { return { "Tape", "Tube", "Transistor" }; }
    juce::StringArray distortionTypeNames()
    {
        return { "Soft Clip", "Hard Clip", "Overdrive", "Foldback", "Wavefolder", "Rectify", "Bitcrush" };
    }

    juce::StringArray moduleOnParameterIds()
    {
        return { pid::satOn, pid::distA.on, pid::distB.on, pid::clipOn };
    }

    namespace
    {
        using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

        juce::String formatDb (float v)
        {
            return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
        }

        juce::String formatSignedPercent (float v)
        {
            return (v > 0.0f ? "+" : "") + juce::String (v, 0) + " %";
        }

        float parseNumber (const juce::String& t) { return t.retainCharacters ("-+.0123456789").getFloatValue(); }

        void addDb (Layout& layout, const char* id, const juce::String& name, float minDb, float maxDb,
                    float def, int version, float skewCentre = 0.0f)
        {
            juce::NormalisableRange<float> range (minDb, maxDb, 0.01f);
            if (skewCentre > minDb && skewCentre < maxDb)
                range.setSkewForCentre (skewCentre);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, version }, name, range, def,
                juce::AudioParameterFloatAttributes()
                    .withLabel ("dB")
                    .withStringFromValueFunction ([] (float v, int) { return formatDb (v); })
                    .withValueFromStringFunction (parseNumber)));
        }

        void addPercent (Layout& layout, const char* id, const juce::String& name, float minV, float maxV,
                         float def, int version, bool isSigned)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, version }, name,
                juce::NormalisableRange<float> (minV, maxV, 0.1f), def,
                juce::AudioParameterFloatAttributes()
                    .withLabel ("%")
                    .withStringFromValueFunction ([isSigned] (float v, int)
                    {
                        return isSigned ? formatSignedPercent (v) : juce::String (v, 0) + " %";
                    })
                    .withValueFromStringFunction (parseNumber)));
        }

        void addOnOff (Layout& layout, const char* id, const juce::String& name, bool def, int version)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { id, version }, name, def,
                juce::AudioParameterBoolAttributes()
                    .withStringFromValueFunction ([] (bool v, int) { return v ? juce::String ("On") : juce::String ("Off"); })));
        }

        void addChoice (Layout& layout, const char* id, const juce::String& name, const juce::StringArray& choices,
                        int def, int version)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { id, version }, name, choices, def));
        }

        void addDistortion (Layout& layout, const pid::DistIds& ids, const juce::String& prefix,
                            bool on, int type, float drive)
        {
            const int v = pid::introducedV2;
            addOnOff   (layout, ids.on,       prefix + " On",        on, v);
            addChoice  (layout, ids.type,     prefix + " Type",      distortionTypeNames(), type, v);
            addDb      (layout, ids.drive,    prefix + " Drive",     0.0f, 36.0f, drive, v);
            addPercent (layout, ids.bias,     prefix + " Bias",      -100.0f, 100.0f, 0.0f, v, true);
            addDb      (layout, ids.preTilt,  prefix + " Pre-Tilt",  -12.0f, 12.0f, 0.0f, v);
            addDb      (layout, ids.postTone, prefix + " Post-Tone", -12.0f, 12.0f, 0.0f, v);
            addPercent (layout, ids.mix,      prefix + " Mix",       0.0f, 100.0f, 100.0f, v, false);
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        Layout layout;

        // --- Global ---------------------------------------------------------
        addDb (layout, pid::inputGain,  "Input",  -24.0f, 24.0f, 0.0f, pid::introducedV1);
        addDb (layout, pid::outputGain, "Output", -24.0f, 24.0f, 0.0f, pid::introducedV1);
        addPercent (layout, pid::mix, "Mix", 0.0f, 100.0f, 100.0f, pid::introducedV1, false);

        // Nicht automatisierbar: jede Aenderung aendert die Latenz, das will man nicht per Automation.
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { pid::oversampling, pid::introducedV1 },
            "Oversampling",
            oversamplingChoices(),
            defaultOversamplingIndex,
            juce::AudioParameterChoiceAttributes().withAutomatable (false)));

        // Wird als VST3-Bypass gemeldet: FL schaltet darueber knackfrei und ohne Versatz.
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { pid::bypass, pid::introducedV1 },
            "Bypass",
            false,
            juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction ([] (bool v, int) { return v ? juce::String ("On") : juce::String ("Off"); })));

        // --- Saturation (Default an: sofort brauchbare Waerme) -------------
        {
            const int v = pid::introducedV2;
            addOnOff   (layout, pid::satOn,    "Sat On",    true, v);
            addChoice  (layout, pid::satType,  "Sat Type",  saturationTypeNames(), 0, v);
            addDb      (layout, pid::satDrive, "Sat Drive", 0.0f, 24.0f, 6.0f, v);
            addPercent (layout, pid::satTone,  "Sat Tone",  -100.0f, 100.0f, 0.0f, v, true);
            addPercent (layout, pid::satMix,   "Sat Mix",   0.0f, 100.0f, 100.0f, v, false);
        }

        // --- Distortion A (Default an) / B (Default aus) -------------------
        addDistortion (layout, pid::distA, "Dist A", true,  0, 12.0f);
        addDistortion (layout, pid::distB, "Dist B", false, 1, 6.0f);

        // --- Clipper (Default an, am Ende) ----------------------------------
        {
            const int v = pid::introducedV2;
            addOnOff   (layout, pid::clipOn,       "Clip On",       true, v);
            addDb      (layout, pid::clipCeiling,  "Clip Ceiling",  -24.0f, 0.0f, -0.3f, v);
            addPercent (layout, pid::clipSoftness, "Clip Softness", 0.0f, 100.0f, 25.0f, v, false);
            addPercent (layout, pid::clipMix,      "Clip Mix",      0.0f, 100.0f, 100.0f, v, false);
        }

        return layout;
    }
}
