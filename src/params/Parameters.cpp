#include "params/Parameters.h"
#include "params/ParameterIDs.h"

namespace tekk
{
    juce::StringArray oversamplingChoices()
    {
        return { "1x", "2x", "4x", "8x" };
    }

    namespace
    {
        juce::String formatDb (float v)
        {
            return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
        }

        std::unique_ptr<juce::AudioParameterFloat> makeGainParam (const char* id, const juce::String& name,
                                                                  float minDb, float maxDb)
        {
            return std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, pid::introducedV1 },
                name,
                juce::NormalisableRange<float> (minDb, maxDb, 0.01f),
                0.0f,
                juce::AudioParameterFloatAttributes()
                    .withLabel ("dB")
                    .withStringFromValueFunction ([] (float v, int) { return formatDb (v); })
                    .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); }));
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (makeGainParam (pid::inputGain,  "Input",  -24.0f, 24.0f));
        layout.add (makeGainParam (pid::outputGain, "Output", -24.0f, 24.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid::mix, pid::introducedV1 },
            "Mix",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
            100.0f,
            juce::AudioParameterFloatAttributes()
                .withLabel ("%")
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 0) + " %"; })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));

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

        return layout;
    }
}
