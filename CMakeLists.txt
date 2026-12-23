cmake_minimum_required(VERSION 3.22)

project(YoWellVocalStudio
    VERSION 1.3.3
    DESCRIPTION "YO WELL — Professional Vocal Studio (Your Voice. Your Identity. Your Sound.)"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    # static runtime: the plugin works on PCs without the Visual C++ redistributable (Cubase 5 era PCs)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Export compile commands for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(YOWELL_BUILD_TESTS "Build YO WELL DSP & core unit tests" ON)
option(YOWELL_FETCH_JUCE "Fetch JUCE 8 automatically if YOWELL_JUCE_DIR is not provided" ON)
option(YOWELL_LTO "Link-time optimisation for release builds" ON)
option(YOWELL_BUILD_HOSTTEST "Build the VST3 host test (loads the plugin like a DAW)" ON)
set(YOWELL_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")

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

# ------------------------------------------------------------------ Neural denoiser (RNNoise 0.2, BSD)
set(RNN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rnnoise")
add_library(yowell_rnnoise STATIC
    ${RNN_DIR}/src/denoise.c
    ${RNN_DIR}/src/rnn.c
    ${RNN_DIR}/src/pitch.c
    ${RNN_DIR}/src/kiss_fft.c
    ${RNN_DIR}/src/celt_lpc.c
    ${RNN_DIR}/src/nnet.c
    ${RNN_DIR}/src/nnet_default.c
    ${RNN_DIR}/src/parse_lpcnet_weights.c
    ${RNN_DIR}/src/rnnoise_data.c
    ${RNN_DIR}/src/rnnoise_tables.c
)
target_include_directories(yowell_rnnoise PUBLIC "${RNN_DIR}/include" PRIVATE "${RNN_DIR}/src")
set_target_properties(yowell_rnnoise PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86|x86|i[3-6]86)$")
    # SSE4.1 / AVX2 versions of the network, chosen at run time from the CPU (works on 32 and 64 bits)
    target_sources(yowell_rnnoise PRIVATE
        ${RNN_DIR}/src/x86/x86cpu.c
        ${RNN_DIR}/src/x86/x86_dnn_map.c
        ${RNN_DIR}/src/x86/nnet_sse4_1.c
        ${RNN_DIR}/src/x86/nnet_avx2.c)
    target_compile_definitions(yowell_rnnoise PRIVATE
        RNN_ENABLE_X86_RTCD CPU_INFO_BY_C)
    if(MSVC)
        # MSVC does not announce the SIMD level with the GCC macros RNNoise tests: give them explicitly.
        # SSE2 is the baseline of every x64 CPU and of the 32-bit build (/arch:SSE2).
        target_compile_definitions(yowell_rnnoise PRIVATE __SSE__ __SSE2__)
        set_source_files_properties(${RNN_DIR}/src/x86/nnet_sse4_1.c PROPERTIES
            COMPILE_DEFINITIONS "__SSE3__;__SSSE3__;__SSE4_1__")
        set_source_files_properties(${RNN_DIR}/src/x86/nnet_avx2.c PROPERTIES
            COMPILE_OPTIONS "/arch:AVX2"
            COMPILE_DEFINITIONS "__SSE3__;__SSSE3__;__SSE4_1__;__FMA__")
    else()
        set_source_files_properties(${RNN_DIR}/src/x86/nnet_sse4_1.c PROPERTIES COMPILE_OPTIONS "-msse4.1")
        set_source_files_properties(${RNN_DIR}/src/x86/nnet_avx2.c PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma")
    endif()
endif()
if(MSVC)
    target_compile_options(yowell_rnnoise PRIVATE /W0 /O2 /fp:fast)
    target_compile_definitions(yowell_rnnoise PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(yowell_rnnoise PRIVATE -O2 -w)
    target_link_libraries(yowell_rnnoise PUBLIC m)
endif()

# Core + DSP + AI + Localization static library (shared across Plugin & Unit Tests)
add_library(YoWellCore STATIC
    src/core/AutoUpdater.cpp
    src/core/Localization.cpp
    src/dsp/VoiceCorrector.cpp
    src/dsp/VocalChain.cpp
    src/dsp/Crystal.cpp
    src/dsp/SpectrumAnalyzer.cpp
    src/dsp/YoWellEngine.cpp
    src/ai/NeuralDenoiser.cpp
    src/ai/VocalAssistant.cpp
)

target_include_directories(YoWellCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(YoWellCore PUBLIC
    yowell_compile_options
    yowell_rnnoise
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
    YOWELL_HAS_ONNX=0
    YOWELL_ARCH_X86=$<BOOL:${YOWELL_ARCH_X86}>
    YOWELL_ARCH_X64=$<BOOL:${YOWELL_ARCH_X64}>
    YOWELL_AI_LITE=$<BOOL:${YOWELL_ARCH_X86}>
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)


# JUCE Audio Plugin (Standalone + VST3)
# Commercial hygiene: VST3 via JUCE built-in VST3 interface (no GPL3 third-party libs)
set(YOWELL_PLUGIN_NAME "YO WELL")
if(YOWELL_ARCH_X86)
    set(YOWELL_OUTPUT_NAME "YO_WELL_x86")
else()
    set(YOWELL_OUTPUT_NAME "YO_WELL_x64")
endif()

juce_add_plugin(YoWellVocalStudio
    COMPANY_NAME "Diagnostic Music"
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
    VST3_CATEGORIES Fx "Pitch Shift"
)

juce_generate_juce_header(YoWellVocalStudio)

target_sources(YoWellVocalStudio PRIVATE
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.cpp
    src/plugin/SmartController.cpp
    src/ui/YoWellLookAndFeel.cpp
    src/ui/HeaderBar.cpp
    src/ui/PitchGraphComponent.cpp
    src/ui/SpectrumComponent.cpp
    src/ui/ModuleCards.cpp
    src/ui/HardwareStyle.cpp
    src/ui/DetachableWindow.cpp
)

target_link_libraries(YoWellVocalStudio PRIVATE
    YoWellCore
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
if(YOWELL_LTO)
    target_link_libraries(YoWellVocalStudio PRIVATE juce::juce_recommended_lto_flags)
endif()
if(MSVC)
    target_compile_options(YoWellVocalStudio PRIVATE /utf-8)
    target_compile_options(YoWellCore PRIVATE /utf-8)
else()
    target_compile_options(YoWellVocalStudio PRIVATE -Wno-float-equal)
    target_compile_options(YoWellCore PRIVATE -Wno-float-equal)
endif()

# Single-file VST3 next to the bundle: the original VST3 layout, the only one that old hosts
# such as Cubase 5 (2009) recognise. The installer puts this file in Common Files\VST3.
if(WIN32)
    add_custom_command(TARGET YoWellVocalStudio_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/dist/plugins/${YOWELL_ARCH_NAME}"
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:YoWellVocalStudio_VST3>"
                "${CMAKE_SOURCE_DIR}/dist/plugins/${YOWELL_ARCH_NAME}/YO WELL.vst3"
        COMMENT "Single-file VST3 for Cubase 5: dist/plugins/${YOWELL_ARCH_NAME}/YO WELL.vst3")
endif()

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
    if(MSVC)
        target_compile_options(YoWellTests PRIVATE /utf-8)
    endif()
    add_test(NAME YoWellCoreUnitTests COMMAND YoWellTests)

    # Developer tool: measures how strongly the full engine tunes a sung melody
    add_executable(YoWellAutotuneProbe tests/AutotuneProbe.cpp)
    target_link_libraries(YoWellAutotuneProbe PRIVATE YoWellCore)
    if(MSVC)
        target_compile_options(YoWellAutotuneProbe PRIVATE /utf-8)
    endif()
endif()

# VST3 host test: loads the single-file plugin like a DAW, runs audio through it, opens the editor
# pictures of the interface (not a test: run by hand with YOWELL_SHOTS=<folder>), not built by default
juce_add_console_app(YoWellShots PRODUCT_NAME "YO WELL Shots")
target_sources(YoWellShots PRIVATE tests/Screenshots.cpp)
target_link_libraries(YoWellShots PRIVATE YoWellVocalStudio)
target_include_directories(YoWellShots PRIVATE $<TARGET_PROPERTY:YoWellVocalStudio,INCLUDE_DIRECTORIES>)
target_compile_definitions(YoWellShots PRIVATE $<TARGET_PROPERTY:YoWellVocalStudio,COMPILE_DEFINITIONS>)
if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(YOWELL_SHOTS_LIBS REQUIRED freetype2 fontconfig)
    target_link_libraries(YoWellShots PRIVATE ${YOWELL_SHOTS_LIBS_LIBRARIES} curl dl pthread rt)
endif()
set_target_properties(YoWellShots PROPERTIES EXCLUDE_FROM_ALL TRUE)

if(YOWELL_BUILD_HOSTTEST)
    juce_add_console_app(YoWellHostTest PRODUCT_NAME "YO WELL Host Test")
    target_sources(YoWellHostTest PRIVATE tests/HostSmokeTest.cpp)
    target_compile_definitions(YoWellHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(YoWellHostTest PRIVATE
        juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})
endif()
