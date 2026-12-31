# UltraAI/adapters/qwencloud/CMakeLists.txt
# Hosted Qwen adapter (Alibaba Cloud Model Studio, the DashScope API): chat,
# embeddings, images and speech. Chat and embeddings delegate the wire
# protocol to the OpenAI adapter, so the adapter is skipped when that one is
# not in the build. JSON handling uses the repo's vendored nlohmann/json
# (already licensed in THIRD_PARTY_LICENSES.md).

if(NOT TARGET UltraAI_AdapterOpenAI)
    message(STATUS "UltraAI: hosted Qwen adapter skipped — it delegates to "
                   "the OpenAI adapter, which is not enabled "
                   "(ULTRAAI_ADAPTER_OPENAI=OFF or its own probe failed).")
    return()
endif()

set(_ULTRAAI_NLOHMANN_DIR "")
foreach(_candidate
        "${CMAKE_CURRENT_SOURCE_DIR}/../../../UltraCanvas/third_party")
    if(EXISTS "${_candidate}/nlohmann/json.hpp")
        set(_ULTRAAI_NLOHMANN_DIR "${_candidate}")
        break()
    endif()
endforeach()

if(NOT _ULTRAAI_NLOHMANN_DIR)
    message(STATUS "UltraAI: hosted Qwen adapter skipped — vendored "
                   "nlohmann/json.hpp not found (monorepo layout required).")
    return()
endif()

add_library(UltraAI_AdapterQwenCloud STATIC
    src/QwenCloudText.cpp
    src/QwenCloudImageGen.cpp
    src/QwenCloudTextToSpeech.cpp
    src/QwenCloudSpeechToText.cpp
)
add_library(UltraAI::AdapterQwenCloud ALIAS UltraAI_AdapterQwenCloud)

target_include_directories(UltraAI_AdapterQwenCloud
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE
        ${_ULTRAAI_NLOHMANN_DIR}
)

target_link_libraries(UltraAI_AdapterQwenCloud PUBLIC
    UltraAI
    UltraAI_AdapterShared
    UltraAI_AdapterOpenAI
)
target_compile_features(UltraAI_AdapterQwenCloud PUBLIC cxx_std_20)

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
# Not in the UltraAITargets export set for the same reason as
# UltraAI_AdapterShared: its link interface reaches UltraNet, which has no
# export set of its own.
install(TARGETS UltraAI_AdapterQwenCloud
    ARCHIVE DESTINATION lib
)
