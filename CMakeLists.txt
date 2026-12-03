cmake_minimum_required(VERSION 3.22)

project(TEKKFORGE VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Statische MSVC-Runtime: die .vst3 braucht kein VC++ Redistributable auf dem Zielrechner.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Kopiert die .vst3 nach dem Build automatisch nach C:\Program Files\Common Files\VST3.
# Braucht Admin-Rechte (Visual Studio / Terminal als Admin starten), deshalb default OFF.
option(TEKKFORGE_COPY_AFTER_BUILD "VST3 nach dem Build in den System-VST3-Ordner kopieren (Admin noetig)" OFF)
option(TEKKFORGE_BUILD_TESTS "Unit-Tests (TekkforgeTests) mitbauen" ON)

include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON) # nicht bei jedem Configure neu nach JUCE-Updates suchen

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.6
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(JUCE)

# DSP-Quellen: UI-unabhaengig, werden von Plugin UND Tests kompiliert.
set(TEKKFORGE_DSP_SOURCES
    src/dsp/FxModule.cpp
    src/dsp/FxRack.cpp
    src/dsp/OversamplingStage.cpp
    src/dsp/TekkEngine.cpp
    src/dsp/modules/SaturationModule.cpp
    src/dsp/modules/DistortionModule.cpp
    src/dsp/modules/ClipperModule.cpp
)

set(TEKKFORGE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

#==============================================================================
# Plugin
#==============================================================================
juce_add_plugin(Tekkforge
    COMPANY_NAME                "TEKKFORGE"
    PRODUCT_NAME                "TEKKFORGE"
    VERSION                     ${PROJECT_VERSION}
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${TEKKFORGE_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE    Tkfg
    PLUGIN_CODE                 Tkfx
    VST3_CATEGORIES             Fx Distortion
    BUNDLE_ID                   com.tekkforge.tekkforge
)

target_sources(Tekkforge PRIVATE
    ${TEKKFORGE_DSP_SOURCES}
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/params/Parameters.cpp
    src/ui/TekkLookAndFeel.cpp
    src/ui/LevelMeter.cpp
    src/ui/TransferCurve.cpp
    src/ui/ModuleViews.cpp
)

target_include_directories(Tekkforge PRIVATE src)
target_compile_definitions(Tekkforge PUBLIC ${TEKKFORGE_DEFINITIONS})

if(MSVC)
    target_compile_options(Tekkforge PRIVATE /utf-8 /MP)
endif()

target_link_libraries(Tekkforge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

#==============================================================================
# Unit-Tests (Konsolen-App, laeuft ohne DAW)
#==============================================================================
if(TEKKFORGE_BUILD_TESTS)
    juce_add_console_app(TekkforgeTests PRODUCT_NAME "TekkforgeTests")

    target_sources(TekkforgeTests PRIVATE
        ${TEKKFORGE_DSP_SOURCES}
        tests/TestMain.cpp
        tests/DelayLineTests.cpp
        tests/FxRackTests.cpp
        tests/EngineTests.cpp
        tests/ShaperTests.cpp
        tests/ModuleTests.cpp
    )

    target_include_directories(TekkforgeTests PRIVATE src tests)
    target_compile_definitions(TekkforgeTests PRIVATE ${TEKKFORGE_DEFINITIONS} JUCE_UNIT_TESTS=1)

    if(MSVC)
        target_compile_options(TekkforgeTests PRIVATE /utf-8 /MP)
    endif()

    target_link_libraries(TekkforgeTests
        PRIVATE
            juce::juce_core
            juce::juce_audio_basics
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    enable_testing()
    add_test(NAME TekkforgeTests COMMAND TekkforgeTests)
endif()
