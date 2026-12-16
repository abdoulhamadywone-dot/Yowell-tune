# Dependency resolution with strict commercial-license compatibility and x86/x64 support

include(FetchContent)

# 1. JUCE Framework (v8.0.4)
# Commercial license note:
#   JUCE 8 is dual-licensed (GPLv3 or JUCE Commercial Starter/Indie/Pro).
#   No GPL-only JUCE modules or third-party GPL libraries are linked.
if(YOWELL_JUCE_DIR AND EXISTS "${YOWELL_JUCE_DIR}/CMakeLists.txt")
    message(STATUS "[YO WELL] Using local JUCE directory: ${YOWELL_JUCE_DIR}")
    add_subdirectory("${YOWELL_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce_build" EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    message(STATUS "[YO WELL] Using bundled third_party/JUCE checkout")
    add_subdirectory("${CMAKE_SOURCE_DIR}/third_party/JUCE" "${CMAKE_BINARY_DIR}/juce_build" EXCLUDE_FROM_ALL)
elseif(YOWELL_FETCH_JUCE)
    message(STATUS "[YO WELL] Fetching JUCE 8.0.4 via CMake FetchContent...")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
else()
    message(FATAL_ERROR "JUCE not found. Provide -DYOWELL_JUCE_DIR=<path> or enable -DYOWELL_FETCH_JUCE=ON.")
endif()

# 2. Neural denoiser: RNNoise 0.2 (BSD licence), vendored in third_party/rnnoise with its model.
