# UltraAI/adapters/sdcpp/CMakeLists.txt
# Pictures from stable-diffusion.cpp's server (sd-server), over its job API.
# The engine itself is a program of its own (MIT): nothing of it is vendored,
# fetched or linked here. The local runtime downloads and starts it for the
# `local` provider; this adapter also speaks to a server the user runs.
# JSON handling uses the repo's vendored nlohmann/json (already licensed in
# THIRD_PARTY_LICENSES.md); when the monorepo layout is not present the
# adapter is skipped.

set(_ULTRAAI_NLOHMANN_DIR "")
foreach(_candidate
        "${CMAKE_CURRENT_SOURCE_DIR}/../../../UltraCanvas/third_party")
    if(EXISTS "${_candidate}/nlohmann/json.hpp")
        set(_ULTRAAI_NLOHMANN_DIR "${_candidate}")
        break()
    endif()
endforeach()

if(NOT _ULTRAAI_NLOHMANN_DIR)
    message(STATUS "UltraAI: stable-diffusion.cpp adapter skipped — vendored "
                   "nlohmann/json.hpp not found (monorepo layout required).")
    return()
endif()

add_library(UltraAI_AdapterStableDiffusionCpp STATIC
    src/StableDiffusionCppImageGen.cpp
)
add_library(UltraAI::AdapterStableDiffusionCpp ALIAS UltraAI_AdapterStableDiffusionCpp)

target_include_directories(UltraAI_AdapterStableDiffusionCpp
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE
        ${_ULTRAAI_NLOHMANN_DIR}
)

target_link_libraries(UltraAI_AdapterStableDiffusionCpp PUBLIC
    UltraAI
    UltraAI_AdapterShared
)
target_compile_features(UltraAI_AdapterStableDiffusionCpp PUBLIC cxx_std_20)

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
# Not in the UltraAITargets export set for the same reason as
# UltraAI_AdapterShared: its link interface reaches UltraNet, which has no
# export set of its own.
install(TARGETS UltraAI_AdapterStableDiffusionCpp
    ARCHIVE DESTINATION lib
)
