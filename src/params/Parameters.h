#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace tekk
{
    // Baut das komplette Parameter-Layout fuer den AudioProcessorValueTreeState.
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Anzeigetexte der Oversampling-Stufen, Index = TekkEngine-OS-Index
    juce::StringArray oversamplingChoices();
    inline constexpr int defaultOversamplingIndex = 1; // 2x

    // Typ-Namen, Index = Modul-Enum
    juce::StringArray saturationTypeNames();
    juce::StringArray distortionTypeNames();

    // Alle Modul-Ein/Aus-Parameter (fuer State-Migration)
    juce::StringArray moduleOnParameterIds();
}
