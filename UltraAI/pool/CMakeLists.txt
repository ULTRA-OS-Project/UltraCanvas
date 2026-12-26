# UltraAI/pool/CMakeLists.txt
# UltraAI_Pool: this computer as a donor of an Ultra AI Pool
# (Server/UltraAIPool, UltraAIPool.h) - joining, what is connected, and the
# worker that answers the pool's questions with a local model or an AI API.
# Applications link it beside UltraAI_Core. It speaks through ITransport, so
# it builds wherever UltraAI_Core does; without UltraNet the caller brings a
# transport.

if(NOT TARGET UltraAI_AdapterShared)
    message(STATUS "UltraAI: pool library skipped — the adapters are not in the build.")
    return()
endif()

set(_ULTRAAI_POOL_NLOHMANN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/third_party")
if(NOT EXISTS "${_ULTRAAI_POOL_NLOHMANN_DIR}/nlohmann/json.hpp")
    message(STATUS "UltraAI: pool library skipped — vendored nlohmann/json.hpp not found.")
    return()
endif()

add_library(UltraAI_Pool STATIC
    src/OllamaWatch.cpp
    src/PoolClient.cpp
    src/PoolShare.cpp
)
add_library(UltraAI::Pool ALIAS UltraAI_Pool)

target_include_directories(UltraAI_Pool
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${_ULTRAAI_POOL_NLOHMANN_DIR}
        # UltraCanvasPathUtf8.h, header-only.
        ${CMAKE_CURRENT_SOURCE_DIR}/../../UltraCanvas/include
)
target_link_libraries(UltraAI_Pool PUBLIC UltraAI UltraAI_Core UltraAI_AdapterShared)
target_compile_features(UltraAI_Pool PUBLIC cxx_std_20)

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
install(TARGETS UltraAI_Pool ARCHIVE DESTINATION lib)
