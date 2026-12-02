#pragma once

// Zentrale Liste aller Parameter-IDs.
// WICHTIG: IDs nie umbenennen, sonst passen gespeicherte FL-Projekte und
// Controller-Links nicht mehr. Neue Parameter bekommen eine neue ID.
namespace tekk::pid
{
    // Version, mit der ein Parameter eingefuehrt wurde (juce::ParameterID::versionHint).
    inline constexpr int introducedV1 = 1;

    // Global
    inline constexpr const char* inputGain    = "inputGain";
    inline constexpr const char* outputGain   = "outputGain";
    inline constexpr const char* mix          = "mix";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* bypass       = "bypass";
}
