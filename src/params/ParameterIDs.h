#pragma once

// Zentrale Liste aller Parameter-IDs.
// WICHTIG: IDs nie umbenennen, sonst passen gespeicherte FL-Projekte und
// Controller-Links nicht mehr. Neue Parameter bekommen eine neue ID.
namespace tekk::pid
{
    // Version, mit der ein Parameter eingefuehrt wurde (juce::ParameterID::versionHint).
    inline constexpr int introducedV1 = 1;

    // Global / Routing
    inline constexpr const char* multiOut   = "multiOut";
    inline constexpr const char* masterGain = "masterGain";

    // MIDI-Notenbelegung
    inline constexpr const char* noteKick    = "noteKick";
    inline constexpr const char* noteSnare   = "noteSnare";
    inline constexpr const char* noteRoll    = "noteRoll";
    inline constexpr const char* noteRevBass = "noteRevBass";
}
