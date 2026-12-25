# UltraAI/adapters/marian/CMakeLists.txt
# Offline translation with small dedicated models (Firefox's). The engine is
# the C++ below: nothing is fetched and no library linked. Opt-in
# (ULTRAAI_ADAPTER_MARIAN) while it is a prototype.

add_library(UltraAI_AdapterMarian STATIC
    src/MarianClockTimes.cpp
    src/MarianInt8Kernel.cpp
    src/MarianMessageText.cpp
    src/MarianModelFile.cpp
    src/MarianNetwork.cpp
    src/MarianTranslator.cpp
    src/MarianVocabulary.cpp
)
add_library(UltraAI::AdapterMarian ALIAS UltraAI_AdapterMarian)

target_include_directories(UltraAI_AdapterMarian PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(UltraAI_AdapterMarian PUBLIC UltraAI)
target_compile_features(UltraAI_AdapterMarian PUBLIC cxx_std_20)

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
