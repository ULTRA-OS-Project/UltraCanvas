# Tests/Fuzz/ReaderFuzzers.cmake
# Fuzzing the file readers that are the framework's own code: CorelDRAW (the
# patched libcdr and the CDR plug-in), Xara, OpenDocument Drawing, EPS and
# icons (.ico, .icns, PE resources). Included by the top-level CMakeLists.txt
# once the plug-ins are defined (Tests/Fuzz/README.md).
#
#   - BUILD_TESTS: <Name>ReaderFuzzSmoke, a ctest for each - the seeds once,
#     then deterministic mutations (FuzzSmokeMain.cpp) - with any compiler;
#   - ULTRACANVAS_BUILD_FUZZERS (clang): <Name>ReaderFuzzer, a libFuzzer
#     binary. The library is built as usual; the reader's own sources are
#     compiled into the fuzzer again with AddressSanitizer,
#     UndefinedBehaviorSanitizer and libFuzzer's coverage, and stand in for
#     the library's uninstrumented copies of them (an archive member whose
#     every symbol is already defined is never linked). html-fuzz.yml runs
#     them.
# Version: 1.0.1
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework

set(UC_FUZZ_DIR ${CMAKE_CURRENT_LIST_DIR})
set(UC_VECTOR_DIR ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector)
set(UC_FUZZ_FLAGS -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined
                  -fno-sanitize-recover=undefined)
set(UC_FUZZ_SMOKE_RUNS 600 CACHE STRING "Mutations per reader fuzz smoke test")

if(ULTRACANVAS_BUILD_FUZZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
endif()

# name: target stem; source: the LLVMFuzzerTestOneInput file; corpus: the
# seed directory under Tests/Fuzz/corpus; LIBS: what the reader links;
# READER: the reader's sources, instrumented in the fuzzer; LIKE: the targets
# whose include directories and definitions those sources compile with;
# OBJECTS: instrumented object libraries to add.
function(ultracanvas_add_reader_fuzz name source corpus)
    cmake_parse_arguments(F "" "MAX_LEN" "LIBS;READER;LIKE;OBJECTS" ${ARGN})
    if(NOT F_MAX_LEN)
        set(F_MAX_LEN 65536)
    endif()

    if(BUILD_TESTS)
        add_executable(${name}ReaderFuzzSmoke ${UC_FUZZ_DIR}/${source} ${UC_FUZZ_DIR}/FuzzSmokeMain.cpp)
        target_include_directories(${name}ReaderFuzzSmoke PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        target_link_libraries(${name}ReaderFuzzSmoke PRIVATE ${F_LIBS} ${ULTRACANVAS_LIBRARY})
        target_compile_features(${name}ReaderFuzzSmoke PRIVATE cxx_std_20)
        set_target_properties(${name}ReaderFuzzSmoke PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        add_test(NAME ${name}ReaderFuzzSmoke
                 COMMAND ${name}ReaderFuzzSmoke -runs=${UC_FUZZ_SMOKE_RUNS} -seed=7 -max_len=${F_MAX_LEN}
                         ${UC_FUZZ_DIR}/corpus/${corpus}
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        set_tests_properties(${name}ReaderFuzzSmoke PROPERTIES TIMEOUT 600)
        message(STATUS "    Test registered: ${name}ReaderFuzzSmoke")
    endif()

    if(ULTRACANVAS_BUILD_FUZZERS)
        add_executable(${name}ReaderFuzzer ${UC_FUZZ_DIR}/${source}
                       ${UC_FUZZ_DIR}/FuzzLeakSuppressions.cpp ${F_READER})
        foreach(obj IN LISTS F_OBJECTS)
            target_sources(${name}ReaderFuzzer PRIVATE $<TARGET_OBJECTS:${obj}>)
        endforeach()
        target_include_directories(${name}ReaderFuzzer PRIVATE ${ULTRACANVAS_INCLUDE_DIRS})
        foreach(like IN LISTS F_LIKE)
            target_include_directories(${name}ReaderFuzzer PRIVATE
                $<TARGET_PROPERTY:${like},INCLUDE_DIRECTORIES>)
            target_compile_definitions(${name}ReaderFuzzer PRIVATE
                $<TARGET_PROPERTY:${like},COMPILE_DEFINITIONS>)
        endforeach()
        target_link_libraries(${name}ReaderFuzzer PRIVATE ${F_LIBS} ${ULTRACANVAS_LIBRARY})
        target_compile_features(${name}ReaderFuzzer PRIVATE cxx_std_20)
        target_compile_options(${name}ReaderFuzzer PRIVATE ${UC_FUZZ_FLAGS})
        target_link_options(${name}ReaderFuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}ReaderFuzzer PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

if(NOT TARGET ${ULTRACANVAS_LIBRARY})
    return()
endif()
message(STATUS "  Reader fuzz targets (Tests/Fuzz/ReaderFuzzers.cmake)")

# CorelDRAW. With the vendored libcdr, its parser is instrumented too: it is
# most of what reads a .cdr.
if(TARGET UltraCanvasCDRPlugin)
    set(_cdr_objects "")
    if(ULTRACANVAS_BUILD_FUZZERS AND TARGET ultracanvas_libcdr)
        get_target_property(_libcdr_sources ultracanvas_libcdr SOURCES)
        add_library(ultracanvas_libcdr_fuzz OBJECT ${_libcdr_sources})
        set_target_properties(ultracanvas_libcdr_fuzz PROPERTIES CXX_STANDARD 17)
        target_include_directories(ultracanvas_libcdr_fuzz PRIVATE
            $<TARGET_PROPERTY:ultracanvas_libcdr,INCLUDE_DIRECTORIES>)
        target_compile_definitions(ultracanvas_libcdr_fuzz PRIVATE
            $<TARGET_PROPERTY:ultracanvas_libcdr,COMPILE_DEFINITIONS>)
        target_compile_options(ultracanvas_libcdr_fuzz PRIVATE ${UC_FUZZ_FLAGS} -w)
        set(_cdr_objects ultracanvas_libcdr_fuzz)
    endif()
    ultracanvas_add_reader_fuzz(CDR CDRReaderFuzz.cpp cdr
        LIBS UltraCanvasCDRPlugin
        READER ${UC_VECTOR_DIR}/CDR/UltraCanvasCDRPlugin.cpp
        LIKE UltraCanvasCDRPlugin
        OBJECTS ${_cdr_objects})
endif()

# Xara: the record reader and the conversion into the vector model.
if(TARGET UltraCanvasXARPlugin AND TARGET UltraCanvasVectorPlugin)
    ultracanvas_add_reader_fuzz(XAR XARReaderFuzz.cpp xar
        LIBS UltraCanvasVectorPlugin UltraCanvasXARPlugin
        READER ${UC_VECTOR_DIR}/XAR/UltraCanvasXARPlugin.cpp
               ${UC_VECTOR_DIR}/UltraCanvasXARConverter.cpp
        LIKE UltraCanvasXARPlugin UltraCanvasVectorPlugin)
endif()

# OpenDocument Drawing: the reader and the ZIP package under it.
if(TARGET UltraCanvasVectorPlugin)
    ultracanvas_add_reader_fuzz(ODG ODGReaderFuzz.cpp odg
        LIBS UltraCanvasVectorPlugin
        READER ${UC_VECTOR_DIR}/UltraCanvasODGReader.cpp
               ${UC_VECTOR_DIR}/UltraCanvasODGConverter.cpp
               ${CMAKE_SOURCE_DIR}/UltraCanvas/core/UltraCanvasZipPackage.cpp
        LIKE UltraCanvasVectorPlugin ${ULTRACANVAS_LIBRARY})
endif()

# EPS: the header, the DSC comments and the PostScript interpreter.
if(TARGET UltraCanvasEPSPlugin)
    ultracanvas_add_reader_fuzz(EPS EPSReaderFuzz.cpp eps
        LIBS UltraCanvasEPSPlugin
        READER ${UC_VECTOR_DIR}/EPS/UltraCanvasEPSPlugin.cpp
        LIKE UltraCanvasEPSPlugin)
endif()

# Icons: .ico, .icns and the resources of a PE binary.
ultracanvas_add_reader_fuzz(Icon IconReaderFuzz.cpp icon
    MAX_LEN 262144
    READER ${CMAKE_SOURCE_DIR}/UltraCanvas/core/UltraCanvasIconResource.cpp
    LIKE ${ULTRACANVAS_LIBRARY})
