#include "params/Parameters.h"
#include "params/ParameterIDs.h"

namespace tekk
{
    juce::String midiNoteToFlName (int midiNote)
    {
        // FL Studio zaehlt Middle C (60) als C5.
        return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 5)
               + " (" + juce::String (midiNote) + ")";
    }

    namespace
    {
        std::unique_ptr<juce::AudioParameterInt> makeNoteParam (const char* id, const juce::String& name, int defaultNote)
        {
            auto attributes = juce::AudioParameterIntAttributes()
                                  .withStringFromValueFunction ([] (int value, int) { return midiNoteToFlName (value); })
                                  .withValueFromStringFunction ([] (const juce::String& text)
                                  {
                                      // akzeptiert "36" oder "C3 (36)"
                                      const auto inBrackets = text.fromFirstOccurrenceOf ("(", false, false)
                                                                  .upToFirstOccurrenceOf (")", false, false);
                                      const auto source = inBrackets.isNotEmpty() ? inBrackets : text;
                                      return juce::jlimit (0, 127, source.getIntValue());
                                  })
                                  .withAutomatable (false);

            return std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, pid::introducedV1 },
                                                              name, 0, 127, defaultNote, attributes);
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        // --- Global ---------------------------------------------------------
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid::masterGain, pid::introducedV1 },
            "Master Gain",
            juce::NormalisableRange<float> (-24.0f, 6.0f, 0.01f),
            0.0f,
            juce::AudioParameterFloatAttributes()
                .withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { pid::multiOut, pid::introducedV1 },
            "Multi-Out",
            false,
            juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction ([] (bool v, int) { return v ? juce::String ("On") : juce::String ("Off"); })
                .withAutomatable (false)));

        // --- MIDI-Notenbelegung --------------------------------------------
        layout.add (makeNoteParam (pid::noteKick,    "Note Kick",         defaultNoteKick));
        layout.add (makeNoteParam (pid::noteSnare,   "Note Snare",        defaultNoteSnare));
        layout.add (makeNoteParam (pid::noteRoll,    "Note Snare Roll",   defaultNoteRoll));
        layout.add (makeNoteParam (pid::noteRevBass, "Note Reverse Bass", defaultNoteRevBass));

        return layout;
    }
}
