cmake_minimum_required(VERSION 3.22)

project(YoWellVocalStudio
    VERSION 1.0.0
    DESCRIPTION "YO WELL — Professional Vocal Studio (Your Voice. Your Identity. Your Sound.)"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(YOWELL_BUILD_TESTS "Build YO WELL DSP & core unit tests" ON)
option(YOWELL_ENABLE_ONNX "Enable ONNX Runtime AI backend when SDK is available" ON)
option(YOWELL_FETCH_JUCE "Fetch JUCE 8 automatically if YOWELL_JUCE_DIR is not provided" ON)
set(YOWELL_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")
set(YOWELL_ONNXRUNTIME_DIR "" CACHE PATH "Optional path to ONNX Runtime SDK (arch-specific)")

include(cmake/ArchitectureConfig.cmake)
include(cmake/Dependencies.cmake)

# Compiler warnings & runtime configuration
add_library(yowell_compile_options INTERFACE)
if(MSVC)
    target_compile_options(yowell_compile_options INTERFACE
        /W4
        /permissive-
        /Zc:__cplusplus
        /MP
        $<$<CONFIG:Release>:/O2>
        $<$<CONFIG:Release>:/Oi>
        $<$<CONFIG:Release>:/GL>
    )
    if(YOWELL_ARCH_X86)
        # Ensure SSE2 baseline on 32-bit Windows for deterministic SIMD DSP
        target_compile_options(yowell_compile_options INTERFACE /arch:SSE2)
    endif()
    target_link_options(yowell_compile_options INTERFACE
        $<$<CONFIG:Release>:/LTCG>
    )
    target_compile_definitions(yowell_compile_options INTERFACE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _CRT_SECURE_NO_WARNINGS
    )
else()
    target_compile_options(yowell_compile_options INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Core + DSP + AI + Localization static library (shared across Plugin & Unit Tests)
add_library(YoWellCore STATIC
    src/core/AutoUpdater.cpp
    src/core/Localization.cpp
    src/dsp/PitchDetector.cpp
    src/dsp/ScaleQuantizer.cpp
    src/dsp/PitchShifter.cpp
    src/dsp/VocalChain.cpp
    src/dsp/SpectrumAnalyzer.cpp
    src/dsp/YoWellEngine.cpp
    src/ai/VocalAiProcessor.cpp
)

target_include_directories(YoWellCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(YoWellCore PUBLIC
    yowell_compile_options
    juce::juce_audio_basics
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    $<$<PLATFORM_ID:Windows>:winhttp>
    $<$<PLATFORM_ID:Windows>:bcrypt>
)

target_compile_definitions(YoWellCore PUBLIC
    YOWELL_VERSION_STR="${PROJECT_VERSION}"
    YOWELL_GITHUB_REPO="abdoulhamadywone-dot/Yowell-tune"
    YOWELL_ARCH_X86=$<BOOL:${YOWELL_ARCH_X86}>
    YOWELL_ARCH_X64=$<BOOL:${YOWELL_ARCH_X64}>
    YOWELL_AI_LITE=$<BOOL:${YOWELL_ARCH_X86}>
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

if(YOWELL_HAS_ONNX)
    target_link_libraries(YoWellCore PUBLIC onnxruntime::onnxruntime)
    target_compile_definitions(YoWellCore PUBLIC YOWELL_HAS_ONNX=1)
else()
    target_compile_definitions(YoWellCore PUBLIC YOWELL_HAS_ONNX=0)
endif()

# JUCE Audio Plugin (Standalone + VST3)
# Commercial hygiene: VST3 via JUCE built-in VST3 interface (no GPL3 third-party libs)
set(YOWELL_PLUGIN_NAME "YO WELL")
if(YOWELL_ARCH_X86)
    set(YOWELL_OUTPUT_NAME "YO_WELL_x86")
else()
    set(YOWELL_OUTPUT_NAME "YO_WELL_x64")
endif()

juce_add_plugin(YoWellVocalStudio
    COMPANY_NAME "Yo Well Audio"
    COMPANY_WEBSITE "https://yowellaudio.com"
    COMPANY_EMAIL "support@yowellaudio.com"
    BUNDLE_ID "com.yowellaudio.yowellstudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE YoWl
    PLUGIN_CODE YWVS
    FORMATS VST3 Standalone
    PRODUCT_NAME "${YOWELL_PLUGIN_NAME}"
    VST3_CATEGORIES "Fx|Pitch Shift|Vocals"
)

juce_generate_juce_header(YoWellVocalStudio)

target_sources(YoWellVocalStudio PRIVATE
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.cpp
    src/ui/YoWellLookAndFeel.cpp
    src/ui/HeaderBar.cpp
    src/ui/PitchGraphComponent.cpp
    src/ui/SpectrumComponent.cpp
    src/ui/ModuleCards.cpp
)

target_link_libraries(YoWellVocalStudio PRIVATE
    YoWellCore
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

target_compile_definitions(YoWellVocalStudio PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:YoWellVocalStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:YoWellVocalStudio,JUCE_VERSION>"
)

# Unit tests executable
if(YOWELL_BUILD_TESTS)
    enable_testing()
    add_executable(YoWellTests
        tests/TestPitchAndDsp.cpp
    )
    target_link_libraries(YoWellTests PRIVATE
        YoWellCore
    )
    add_test(NAME YoWellCoreUnitTests COMMAND YoWellTests)
endif()
