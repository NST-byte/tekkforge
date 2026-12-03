#pragma once

// Zentrale Liste aller Parameter-IDs.
// WICHTIG: IDs nie umbenennen, sonst passen gespeicherte FL-Projekte und
// Controller-Links nicht mehr. Neue Parameter bekommen eine neue ID.
namespace tekk::pid
{
    // Version, mit der ein Parameter eingefuehrt wurde (juce::ParameterID::versionHint).
    inline constexpr int introducedV1 = 1; // v0.2.0
    inline constexpr int introducedV2 = 2; // v0.3.0

    // Global
    inline constexpr const char* inputGain    = "inputGain";
    inline constexpr const char* outputGain   = "outputGain";
    inline constexpr const char* mix          = "mix";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* bypass       = "bypass";

    // Saturation
    inline constexpr const char* satOn    = "sat_on";
    inline constexpr const char* satType  = "sat_type";
    inline constexpr const char* satDrive = "sat_drive";
    inline constexpr const char* satTone  = "sat_tone";
    inline constexpr const char* satMix   = "sat_mix";

    // Distortion A / B: gleiche Suffixe, Praefix "distA_" bzw. "distB_"
    struct DistIds
    {
        const char* on;
        const char* type;
        const char* drive;
        const char* bias;
        const char* preTilt;
        const char* postTone;
        const char* mix;
    };

    inline constexpr DistIds distA { "distA_on", "distA_type", "distA_drive", "distA_bias",
                                     "distA_preTilt", "distA_postTone", "distA_mix" };
    inline constexpr DistIds distB { "distB_on", "distB_type", "distB_drive", "distB_bias",
                                     "distB_preTilt", "distB_postTone", "distB_mix" };

    // Clipper
    inline constexpr const char* clipOn       = "clip_on";
    inline constexpr const char* clipCeiling  = "clip_ceiling";
    inline constexpr const char* clipSoftness = "clip_softness";
    inline constexpr const char* clipMix      = "clip_mix";
}
