# UltraAI/CMakeLists.txt
# UltraAI module — a sibling of UltraCanvas providing AI capabilities
# (LLM, embeddings, speech-to-text, text-to-speech, image generation,
# vision analysis) behind provider-agnostic interfaces.
# Version: 0.1.0
# Last Modified: 2026-05-08
# Author: UltraAI Module

cmake_minimum_required(VERSION 3.16)

project(UltraAI
    VERSION 0.1.0
    DESCRIPTION "UltraAI — provider-agnostic AI capability module for UltraOS"
    LANGUAGES CXX
)

# ===== Build options =====
option(ULTRAAI_BUILD_ADAPTERS    "Build provider adapter implementations" ON)
option(ULTRAAI_ADAPTER_MOCK      "Build in-process mock adapter"          ON)
option(ULTRAAI_ADAPTER_OPENAI    "Build OpenAI adapter"                   ON)
option(ULTRAAI_ADAPTER_ANTHROPIC "Build Anthropic adapter"                ON)
option(ULTRAAI_ADAPTER_LLAMACPP  "Build local llama.cpp adapter"          OFF)
option(ULTRAAI_ADAPTER_MINIMAX   "Build MiniMax (Hailuo) adapter"         ON)
option(ULTRAAI_ADAPTER_ELEVENLABS "Build ElevenLabs speech adapter"      ON)
option(ULTRAAI_ADAPTER_QWEN      "Build local Qwen adapter"               ON)
option(ULTRAAI_ADAPTER_QWENCLOUD "Build the hosted Qwen adapter (Alibaba Cloud, DashScope)" ON)
option(ULTRAAI_ADAPTER_COLIBRI   "Build the colibri adapter (a local colibri server)" ON)
option(ULTRAAI_ADAPTER_COMFYUI   "Build local ComfyUI adapter"            ON)
option(ULTRAAI_ADAPTER_SDCPP     "Build the stable-diffusion.cpp adapter (pictures from sd-server; the local provider's too)" ON)
option(ULTRAAI_LOCAL_RUNTIME     "Build the local runtime and the local provider (in-tree: needs UltraNet, UltraCrypt, VirtualFS)" ON)
option(ULTRAAI_ADAPTER_WHISPER   "Build local whisper.cpp STT adapter"    OFF)
option(ULTRAAI_ADAPTER_PIPER     "Build local Piper TTS adapter"          OFF)
option(ULTRAAI_ADAPTER_MOONSHINE "Build local Moonshine Voice TTS adapter (fetches its prebuilt library)" OFF)
option(ULTRAAI_ADAPTER_MARIAN    "Build the offline translator (own engine, no library; ChatCube builds it for itself)" OFF)
option(ULTRAAI_BUILD_TESTS       "Build UltraAI unit tests"               OFF)

# Sibling-module integration (see Docs/UltraNetIntegration.md, Docs/UltraVault.md).
# Default OFF so the module builds cleanly when only mock adapters are present.
option(ULTRAAI_USE_ULTRANET   "Enable adapters that depend on UltraNet"   OFF)
option(ULTRAAI_USE_ULTRAVAULT "Enable UltraVault credential lookup"       OFF)

# ===== Header-only interface library =====
# The module ships its capability interfaces as a header-only INTERFACE
# target. Adapters depend on this target and add their own translation units.
add_library(UltraAI INTERFACE)
add_library(UltraAI::UltraAI ALIAS UltraAI)

target_include_directories(UltraAI INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(UltraAI INTERFACE cxx_std_20)

set(ULTRAAI_PUBLIC_HEADERS
    include/UltraAI.h
    include/UltraAICommon.h
    include/UltraAIRouting.h
    include/UltraAITextLLM.h
    include/UltraAIEmbeddings.h
    include/UltraAISpeechToText.h
    include/UltraAITextToSpeech.h
    include/UltraAIImageGen.h
    include/UltraAIVisionAnalyzer.h
    include/UltraAITranslator.h
    include/UltraAITextLLMTranslator.h
    include/UltraAIVideoGen.h
    include/UltraAIMusicGen.h
    include/UltraAICodeAssist.h
    include/UltraAIAgent.h
    include/UltraAIBatch.h
)

# ===== Core static library =====
# Holds the factory / registry for capability interfaces. Adapters extend
# the registry by linking into this library (or registering at runtime).
add_library(UltraAI_Core STATIC
    src/TextLLMFactory.cpp
    src/CapabilityFactories.cpp
    src/Routing.cpp
    src/TextLLMTranslator.cpp
    src/Agent.cpp
    src/Batch.cpp
)
add_library(UltraAI::Core ALIAS UltraAI_Core)

target_link_libraries(UltraAI_Core PUBLIC UltraAI)
target_compile_features(UltraAI_Core PUBLIC cxx_std_20)

if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(UltraAI_Core PUBLIC Threads::Threads)
endif()

# ===== Sibling-module probes (do not fail the build if missing) =====
if(ULTRAAI_USE_ULTRANET)
    if(NOT TARGET UltraNet)
        find_package(UltraNet QUIET)
    endif()
    if(TARGET UltraNet)
        message(STATUS "UltraAI: UltraNet target found; network adapters may link against it.")
        set(ULTRAAI_HAS_ULTRANET TRUE)
    else()
        message(STATUS "UltraAI: ULTRAAI_USE_ULTRANET=ON but no 'UltraNet' target visible. "
                       "Network adapters that need it will be skipped. The parent project "
                       "is expected to add_subdirectory(UltraNet) before add_subdirectory(UltraAI).")
        set(ULTRAAI_HAS_ULTRANET FALSE)
    endif()
endif()

if(ULTRAAI_USE_ULTRAVAULT)
    if(NOT TARGET UltraVault)
        find_package(UltraVault QUIET)
    endif()
    if(TARGET UltraVault)
        message(STATUS "UltraAI: UltraVault target found; credential lookup enabled.")
        target_link_libraries(UltraAI_Core PUBLIC UltraVault)
        target_compile_definitions(UltraAI_Core PUBLIC ULTRAAI_HAS_ULTRAVAULT=1)
        set(ULTRAAI_HAS_ULTRAVAULT TRUE)
    else()
        message(STATUS "UltraAI: ULTRAAI_USE_ULTRAVAULT=ON but no 'UltraVault' target visible. "
                       "Credential resolution falls back to ProviderConfig::apiKey only.")
    endif()
endif()

# ===== Adapters =====
if(ULTRAAI_BUILD_ADAPTERS)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/adapters/CMakeLists.txt")
        add_subdirectory(adapters)
    else()
        message(STATUS "UltraAI: ULTRAAI_BUILD_ADAPTERS=ON but adapters/ not present yet.")
    endif()

    # Adapters declared above register themselves with UltraAI_Core via
    # ULTRAAI_HAS_<NAME>_ADAPTER compile definitions.
    if(TARGET UltraAI_AdapterMock)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterMock)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_MOCK_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterAnthropic)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterAnthropic)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_ANTHROPIC_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterOpenAI)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterOpenAI)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_OPENAI_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterLlama)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterLlama)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_LLAMACPP_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterMoonshine)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterMoonshine)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_MOONSHINE_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterMarian)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterMarian)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_MARIAN_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterMiniMax)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterMiniMax)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_MINIMAX_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterElevenLabs)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterElevenLabs)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_ELEVENLABS_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterQwen)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterQwen)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_QWEN_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterQwenCloud)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterQwenCloud)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_QWENCLOUD_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterColibri)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterColibri)
        # PUBLIC: an application offers colibri's start, stop and status
        # (UltraAIColibri.h) only in a build that has it.
        target_compile_definitions(UltraAI_Core PUBLIC ULTRAAI_HAS_COLIBRI_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterComfyUI)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterComfyUI)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_COMFYUI_ADAPTER=1)
    endif()
    if(TARGET UltraAI_AdapterStableDiffusionCpp)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterStableDiffusionCpp)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_SDCPP_ADAPTER=1)
    endif()
    # The runtime travels with the core so applications reach
    # UltraAILocalRuntime.h (the inventory, the install jobs) through it.
    if(TARGET UltraAI_Runtime)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_Runtime)
    endif()
    if(TARGET UltraAI_AdapterLocal)
        target_link_libraries(UltraAI_Core PUBLIC UltraAI_AdapterLocal)
        target_compile_definitions(UltraAI_Core PRIVATE ULTRAAI_HAS_LOCAL_ADAPTER=1)
    endif()
endif()

# This computer as a donor of an Ultra AI Pool (UltraAIPool.h). Applications
# link UltraAI_Pool beside UltraAI_Core.
if(TARGET UltraAI_Core AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/pool/CMakeLists.txt")
    add_subdirectory(pool)
endif()

# The one library of the module that draws: the "Get a local model" dialog
# (UltraAI_UI). Applications link it beside UltraAI_Core; it is not part
# of the core, which stays free of the UI.
if(ULTRAAI_LOCAL_RUNTIME AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ui/CMakeLists.txt")
    add_subdirectory(ui)
endif()

# ===== Tests =====
if(ULTRAAI_BUILD_TESTS)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
        enable_testing()
        add_subdirectory(tests)
    endif()
endif()

# ===== Install =====
include(GNUInstallDirs)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.h"
)

# Only the header-only interface target is exported: UltraAI_Core's link
# interface reaches adapter libraries (and through them possibly UltraNet),
# none of which have export sets — CMake rejects an export referencing a
# non-exported target. Core and the adapters install as plain archives and
# are consumed in-tree.
install(TARGETS UltraAI
    EXPORT UltraAITargets
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(TARGETS UltraAI_Core
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(EXPORT UltraAITargets
    FILE UltraAITargets.cmake
    NAMESPACE UltraAI::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UltraAI
)

message(STATUS "UltraAI ${PROJECT_VERSION} configured (header-only interface)")
