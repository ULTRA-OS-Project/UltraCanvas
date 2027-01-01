# UltraAI/adapters/marian/CMakeLists.txt
# Offline translation with small dedicated models (Firefox's). The engine is
# the C++ below: nothing is fetched at build time and no third-party library
# linked. Opt-in (ULTRAAI_ADAPTER_MARIAN); an application that offers
# translation adds this folder for itself, as Apps/ChatCube does.

add_library(UltraAI_AdapterMarian STATIC
    src/MarianClockPhrases.cpp
    src/MarianClockTimes.cpp
    src/MarianInt8Kernel.cpp
    src/MarianLanguageGuess.cpp
    src/MarianMessageText.cpp
    src/MarianModelFile.cpp
    src/MarianModels.cpp
    src/MarianNetwork.cpp
    src/MarianTranslator.cpp
    src/MarianVocabulary.cpp
)
add_library(UltraAI::AdapterMarian ALIAS UltraAI_AdapterMarian)

target_include_directories(UltraAI_AdapterMarian PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
# OwnUse, the mark that the user's own AI works. An application that adds this
# folder for itself has it also where the adapters are switched off.
if(NOT TARGET UltraAI_AdapterShared)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../_shared"
                     "${CMAKE_CURRENT_BINARY_DIR}/shared" EXCLUDE_FROM_ALL)
endif()
target_link_libraries(UltraAI_AdapterMarian PUBLIC UltraAI PRIVATE UltraAI_AdapterShared)
target_compile_features(UltraAI_AdapterMarian PUBLIC cxx_std_20)
# Fetching a language when a user asks for it (UltraAIMarianModels.h):
# UltraNet for the transfer, UltraCrypt for the SHA-256. Translating needs
# neither.
if(TARGET UltraNet AND TARGET UltraCrypt)
    target_link_libraries(UltraAI_AdapterMarian PRIVATE UltraNet UltraCrypt)
    target_compile_definitions(UltraAI_AdapterMarian PRIVATE ULTRAAI_MARIAN_HAS_DOWNLOAD=1)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    # The first lets rounding to an integer be one instruction: without it
    # lrint is a call, for the sake of an errno nobody reads. The second keeps
    # a * b + c two steps: ARM compilers make it one with its own rounding,
    # and a message then came out with another word than on x64.
    set_source_files_properties(src/MarianNetwork.cpp PROPERTIES
        COMPILE_OPTIONS "-fno-math-errno;-ffp-contract=off")
    # GCC on Windows x64 aligns the stack to 16 bytes yet spills 32-byte
    # vectors with aligned moves, which crashes (GCC bug 54412).
    if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
        set_source_files_properties(src/MarianInt8Kernel.cpp PROPERTIES
            COMPILE_OPTIONS "-Wa,-muse-unaligned-vector-move")
    endif()
endif()

install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
# Plain archive, no export set - see the install() note in the module's
# top-level CMakeLists.
install(TARGETS UltraAI_AdapterMarian ARCHIVE DESTINATION lib)
