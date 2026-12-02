#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace tekk
{
    // Baut das komplette Parameter-Layout fuer den AudioProcessorValueTreeState.
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Notenname im FL-Studio-Format (MIDI 60 = C5, 36 = C3) plus Nummer, z.B. "C3 (36)".
    juce::String midiNoteToFlName (int midiNote);

    // Default-Noten (FL-Anzeige: C3, D3, E3, C#3)
    inline constexpr int defaultNoteKick    = 36;
    inline constexpr int defaultNoteSnare   = 38;
    inline constexpr int defaultNoteRoll    = 40;
    inline constexpr int defaultNoteRevBass = 37;
}
