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

# 2. Optional ONNX Runtime (MIT License)
# Supports separate x64 (full) and x86 (Win32) SDK drops.
# If YOWELL_ONNXRUNTIME_DIR is not provided, YO WELL compiles with the built-in
# deterministic DSP Vocal Cleaner fallback (zero external DLL dependency).
set(YOWELL_HAS_ONNX OFF)
if(YOWELL_ENABLE_ONNX AND YOWELL_ONNXRUNTIME_DIR)
    set(_ort_include "${YOWELL_ONNXRUNTIME_DIR}/include")
    set(_ort_lib "${YOWELL_ONNXRUNTIME_DIR}/lib/onnxruntime.lib")
    if(EXISTS "${_ort_include}/onnxruntime_cxx_api.h" AND EXISTS "${_ort_lib}")
        add_library(onnxruntime::onnxruntime UNKNOWN IMPORTED)
        set_target_properties(onnxruntime::onnxruntime PROPERTIES
            IMPORTED_LOCATION "${_ort_lib}"
            INTERFACE_INCLUDE_DIRECTORIES "${_ort_include}"
        )
        set(YOWELL_HAS_ONNX ON)
        message(STATUS "[YO WELL] ONNX Runtime (${YOWELL_ARCH_NAME}) enabled from ${YOWELL_ONNXRUNTIME_DIR}")
    else()
        message(WARNING "[YO WELL] YOWELL_ONNXRUNTIME_DIR provided (${YOWELL_ONNXRUNTIME_DIR}) but headers/lib missing; using DSP fallback.")
    endif()
else()
    message(STATUS "[YO WELL] ONNX Runtime SDK not configured; building with deterministic DSP Vocal Cleaner backend.")
endif()
