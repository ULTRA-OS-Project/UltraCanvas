# UltraAI/adapters/moonshine/CMakeLists.txt
# Local text to speech through Moonshine Voice (moonshine-ai/moonshine, MIT).
# Opt-in (ULTRAAI_ADAPTER_MOONSHINE) because it links Moonshine's prebuilt
# library, which carries ONNX Runtime (MIT).
#
# Library resolution:
#   ULTRAAI_MOONSHINE_LIBRARY_DIR - an extracted moonshine-voice-<platform>
#                                   archive (include/ and lib/ inside)
#   otherwise                     - the release archive pinned below, fetched
#                                   from GitHub and checked against its SHA-256
#
# Moonshine publishes archives for Linux x86_64 and arm64 (shared library),
# macOS arm64 (static library) and Windows x86_64 (MSVC static libraries).
# Only the Linux x86_64 one has been built and run with this adapter
# (.github/workflows/ultraai-moonshine.yml); the other three are wired from
# their archives' contents and untested. There is no archive for macOS x86_64
# or Windows arm64.

set(ULTRAAI_MOONSHINE_LIBRARY_DIR "" CACHE PATH
    "Extracted moonshine-voice archive to link instead of fetching one")
set(ULTRAAI_MOONSHINE_VERSION "v0.1.6" CACHE STRING
    "Moonshine release the archive is fetched from")

set(_ultraai_moonshine_platform "")
set(_ultraai_moonshine_sha256 "")
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _ultraai_moonshine_cpu)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND _ultraai_moonshine_cpu MATCHES "^(x86_64|amd64)$")
    set(_ultraai_moonshine_platform "linux-x86_64")
    set(_ultraai_moonshine_sha256 "0e6074838d47f174b0188533f1819d502f376e77dccb771df5c09380737b76ec")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND _ultraai_moonshine_cpu MATCHES "^(aarch64|arm64)$")
    set(_ultraai_moonshine_platform "linux-arm64")
    set(_ultraai_moonshine_sha256 "1e0a88f27c428cab43590ce1635fe122406ef9e70236b58d077daf4b95cf162c")
elseif(APPLE AND _ultraai_moonshine_cpu MATCHES "^(aarch64|arm64)$")
    set(_ultraai_moonshine_platform "macos-arm64")
    set(_ultraai_moonshine_sha256 "809555a4e2c9a6972c0960a4cbf08b95121763ca17bce69f817adaac3b804fd0")
elseif(WIN32 AND MSVC AND _ultraai_moonshine_cpu MATCHES "^(x86_64|amd64)$")
    set(_ultraai_moonshine_platform "windows-x86_64")
    set(_ultraai_moonshine_sha256 "9e33fa88c1dd627314072ffe005af94888515c534cc599617462bc72ed3770f3")
endif()

if(ULTRAAI_MOONSHINE_LIBRARY_DIR)
    set(_ultraai_moonshine_dir "${ULTRAAI_MOONSHINE_LIBRARY_DIR}")
elseif(_ultraai_moonshine_platform)
    include(FetchContent)
    FetchContent_Declare(moonshine_voice
        URL "https://github.com/moonshine-ai/moonshine/releases/download/${ULTRAAI_MOONSHINE_VERSION}/moonshine-voice-${_ultraai_moonshine_platform}.tar.gz"
        URL_HASH SHA256=${_ultraai_moonshine_sha256}
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(moonshine_voice)
    set(_ultraai_moonshine_dir "${moonshine_voice_SOURCE_DIR}")
else()
    message(FATAL_ERROR "UltraAI: Moonshine publishes no library for "
                        "${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR} "
                        "(on Windows: MSVC only). Set "
                        "ULTRAAI_MOONSHINE_LIBRARY_DIR to one you built, or "
                        "turn ULTRAAI_ADAPTER_MOONSHINE off.")
endif()

if(NOT EXISTS "${_ultraai_moonshine_dir}/include/moonshine-c-api.h")
    message(FATAL_ERROR "UltraAI: ${_ultraai_moonshine_dir} has no "
                        "include/moonshine-c-api.h; check "
                        "ULTRAAI_MOONSHINE_LIBRARY_DIR.")
endif()

# The library as an imported target. Shared on Linux (with its own
# libonnxruntime.so.1 beside it, found through its $ORIGIN runpath), static
# elsewhere.
set(_ultraai_moonshine_lib "${_ultraai_moonshine_dir}/lib")
add_library(UltraAI_MoonshineLibrary INTERFACE)
target_include_directories(UltraAI_MoonshineLibrary INTERFACE
    "${_ultraai_moonshine_dir}/include")
set(_ultraai_moonshine_runtime_files "")
if(EXISTS "${_ultraai_moonshine_lib}/libmoonshine.so")
    target_link_libraries(UltraAI_MoonshineLibrary INTERFACE
        "${_ultraai_moonshine_lib}/libmoonshine.so")
    file(GLOB _ultraai_moonshine_runtime_files
         "${_ultraai_moonshine_lib}/libmoonshine.so"
         "${_ultraai_moonshine_lib}/libonnxruntime.so*")
elseif(EXISTS "${_ultraai_moonshine_lib}/libmoonshine.a")
    target_link_libraries(UltraAI_MoonshineLibrary INTERFACE
        "${_ultraai_moonshine_lib}/libmoonshine.a")
    if(APPLE)
        target_link_libraries(UltraAI_MoonshineLibrary INTERFACE
            "-framework Foundation" "-framework CoreML")
    endif()
elseif(EXISTS "${_ultraai_moonshine_lib}/moonshine.lib")
    file(GLOB _ultraai_moonshine_static "${_ultraai_moonshine_lib}/*.lib")
    target_link_libraries(UltraAI_MoonshineLibrary INTERFACE
        ${_ultraai_moonshine_static})
    file(GLOB _ultraai_moonshine_runtime_files "${_ultraai_moonshine_lib}/*.dll")
else()
    message(FATAL_ERROR "UltraAI: no Moonshine library in "
                        "${_ultraai_moonshine_lib}.")
endif()
# For a program that links the adapter: the files to carry beside it.
set_property(GLOBAL PROPERTY ULTRAAI_MOONSHINE_RUNTIME_FILES
             "${_ultraai_moonshine_runtime_files}")
set_property(GLOBAL PROPERTY ULTRAAI_MOONSHINE_LIBRARY_PATH
             "${_ultraai_moonshine_lib}")

add_library(UltraAI_AdapterMoonshine STATIC
    src/MoonshineTextToSpeech.cpp
)
add_library(UltraAI::AdapterMoonshine ALIAS UltraAI_AdapterMoonshine)

target_include_directories(UltraAI_AdapterMoonshine PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(UltraAI_AdapterMoonshine
    PUBLIC UltraAI UltraAI_AdapterShared
    PRIVATE UltraAI_MoonshineLibrary
)
target_compile_features(UltraAI_AdapterMoonshine PUBLIC cxx_std_20)
# The shared library is found at run time beside the program, or where the
# build left it.
if(_ultraai_moonshine_runtime_files AND NOT WIN32)
    set_target_properties(UltraAI_AdapterMoonshine PROPERTIES
        INTERFACE_LINK_OPTIONS "LINKER:-rpath,${_ultraai_moonshine_lib};LINKER:-rpath,$ORIGIN")
endif()

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
install(TARGETS UltraAI_AdapterMoonshine ARCHIVE DESTINATION lib)
if(_ultraai_moonshine_runtime_files)
    install(FILES ${_ultraai_moonshine_runtime_files} DESTINATION lib)
endif()
