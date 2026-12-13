# UltraAI/adapters/colibri/CMakeLists.txt
# The `colibri` provider: chat on colibri (github.com/JustVugg/colibri), a
# server the user installs and runs, over its OpenAI-compatible API. It
# delegates the wire protocol to the OpenAI adapter, so it is skipped when
# that adapter is not in the build. With the UltraCanvas core in the build
# it can also start and stop colibri through colibri's own launcher
# (RunProcessCaptured); without it, it only talks to a running server.

if(NOT TARGET UltraAI_AdapterOpenAI)
    message(STATUS "UltraAI: colibri adapter skipped — it delegates to the "
                   "OpenAI adapter, which is not enabled.")
    return()
endif()

set(_ULTRAAI_COLIBRI_NLOHMANN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../UltraCanvas/third_party")
set(_ULTRAAI_COLIBRI_UC_INCLUDE   "${CMAKE_CURRENT_SOURCE_DIR}/../../../UltraCanvas/include")
if(NOT EXISTS "${_ULTRAAI_COLIBRI_NLOHMANN_DIR}/nlohmann/json.hpp"
   OR NOT EXISTS "${_ULTRAAI_COLIBRI_UC_INCLUDE}/UltraCanvasPathUtf8.h")
    message(STATUS "UltraAI: colibri adapter skipped — vendored nlohmann/json.hpp "
                   "or UltraCanvasPathUtf8.h not found (monorepo layout required).")
    return()
endif()

add_library(UltraAI_AdapterColibri STATIC
    src/ColibriSetup.cpp
    src/ColibriTextLLM.cpp
)
add_library(UltraAI::AdapterColibri ALIAS UltraAI_AdapterColibri)

# UltraCanvasPathUtf8.h is header-only: UTF-8 paths and environment
# variables (colibri's setup folder) without linking the core.
target_include_directories(UltraAI_AdapterColibri
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE
        ${_ULTRAAI_COLIBRI_NLOHMANN_DIR}
        ${_ULTRAAI_COLIBRI_UC_INCLUDE}
)

target_link_libraries(UltraAI_AdapterColibri PUBLIC
    UltraAI
    UltraAI_AdapterShared
    UltraAI_AdapterOpenAI
)
target_compile_features(UltraAI_AdapterColibri PUBLIC cxx_std_20)

# Starting and stopping colibri runs its launcher, through the core's
# RunProcessCaptured (an argv, never a shell).
if(ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    target_link_libraries(UltraAI_AdapterColibri PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_definitions(UltraAI_AdapterColibri PRIVATE ULTRAAI_COLIBRI_HAS_PROCESS=1)
    message(STATUS "UltraAI: colibri adapter starts and stops colibri through RunProcessCaptured.")
endif()

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
# Not in the UltraAITargets export set, as UltraAI_AdapterShared: its link
# interface reaches UltraNet, which has no export set of its own.
install(TARGETS UltraAI_AdapterColibri
    ARCHIVE DESTINATION lib
)
