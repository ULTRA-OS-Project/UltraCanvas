# Tests/Fuzz/CMakeLists.txt
# Fuzzing the HTMLReader's parser and CSS, and the drawing readers - Adobe
# Illustrator, DXF, DWG and CorelDRAW (Tests/Fuzz/README.md).
#
# Two ways to build it:
#   - from Tests/CMakeLists.txt (BUILD_TESTS): the smoke runs, registered in
#     ctest, on the shared HTMLReaderTestCore objects and on the Vector and
#     CDR plug-ins - any compiler;
#   - on its own, for fuzzing without the rest of the project's dependencies:
#       cmake -S Tests/Fuzz -B build-fuzz -DCMAKE_CXX_COMPILER=clang++ \
#             -DULTRACANVAS_BUILD_FUZZERS=ON
#     (the CI workflow html-fuzz.yml does this). The HTML targets need
#     nothing but the compiler; the drawing readers also need cairo and zlib
#     (libcairo2-dev, zlib1g-dev) and are left out without them. CorelDRAW is
#     read through libcdr and the CDR plug-in, so it has no build of its own.
# ULTRACANVAS_BUILD_FUZZERS adds the libFuzzer targets, with AddressSanitizer
# and UndefinedBehaviorSanitizer, compiled from the sources again so the
# reader itself is instrumented for coverage.
# Version: 1.1.0 - the drawing readers: AI, DXF, DWG (smoke runs and libFuzzer
#                  targets) and CDR (smoke run)
# Version: 1.0.0
# Last Modified: 2026-12-04
# Author: UltraCanvas Framework

cmake_minimum_required(VERSION 3.16)

if(NOT TARGET HTMLReaderTestCore)
    project(HTMLReaderFuzz CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    get_filename_component(ULTRACANVAS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    set(ULTRACANVAS_INCLUDE_DIR "${ULTRACANVAS_ROOT}/UltraCanvas/include")
    set(ULTRACANVAS_CORE_DIR "${ULTRACANVAS_ROOT}/UltraCanvas/core")
    include(${CMAKE_CURRENT_SOURCE_DIR}/../HTMLReaderCoreSources.cmake)
    add_library(HTMLReaderTestCore OBJECT ${HTMLREADER_CORE_SOURCES})
    target_include_directories(HTMLReaderTestCore PUBLIC ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(HTMLReaderTestCore PUBLIC cxx_std_20)
    enable_testing()
endif()

option(ULTRACANVAS_BUILD_FUZZERS "Build the libFuzzer targets (clang)" OFF)

set(FUZZ_DIR ${CMAKE_CURRENT_SOURCE_DIR})
# Mutations per smoke run: a few seconds in a debug build.
set(ULTRACANVAS_FUZZ_SMOKE_RUNS 3000 CACHE STRING "Mutations per fuzz smoke test")

# name: target stem; source: the LLVMFuzzerTestOneInput file; corpus: the
# seed directory and dictionary under Tests/Fuzz.
function(ultracanvas_add_fuzz_target name source corpus)
    add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp)
    target_link_libraries(${name}FuzzSmoke PRIVATE HTMLReaderTestCore)
    target_include_directories(${name}FuzzSmoke PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    set_target_properties(${name}FuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ${name}FuzzSmoke
             COMMAND ${name}FuzzSmoke -runs=${ULTRACANVAS_FUZZ_SMOKE_RUNS}
                     -dict=${FUZZ_DIR}/${corpus}.dict ${FUZZ_DIR}/corpus/${corpus}
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(${name}FuzzSmoke PROPERTIES TIMEOUT 300)
    message(STATUS "    Test registered: ${name}FuzzSmoke")

    if(ULTRACANVAS_BUILD_FUZZERS)
        if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
        endif()
        add_executable(${name}Fuzzer ${FUZZ_DIR}/${source} ${HTMLREADER_CORE_SOURCES})
        target_include_directories(${name}Fuzzer PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
        target_compile_features(${name}Fuzzer PRIVATE cxx_std_20)
        target_compile_options(${name}Fuzzer PRIVATE
            -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined
            -fno-sanitize-recover=undefined)
        target_link_options(${name}Fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}Fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

ultracanvas_add_fuzz_target(HTMLParser HTMLParserFuzz.cpp html)
ultracanvas_add_fuzz_target(CSS CSSFuzz.cpp css)

# ===== THE DRAWING READERS =====
# Adobe Illustrator, DXF and DWG are read by code of the Vector plug-in's own
# (UltraCanvasAIReader, UltraCanvasDXFReader, UltraCanvasDWGDecoder). In the
# main build the smoke runs link the plug-in. On its own this project compiles
# the readers and the little of the plug-in and the core they stand on: the
# converters' writing halves come along because one class reads and writes,
# and with them the PNG encoder a drawing's pictures are written by - cairo.
get_filename_component(FUZZ_REPO_ROOT "${FUZZ_DIR}/../.." ABSOLUTE)
set(FUZZ_VECTOR_DIR "${FUZZ_REPO_ROOT}/UltraCanvas/Plugins/Vector")
set(FUZZ_CORE_DIR "${FUZZ_REPO_ROOT}/UltraCanvas/core")
set(FUZZ_INCLUDE_DIR "${FUZZ_REPO_ROOT}/UltraCanvas/include")
set(VECTOR_READER_FUZZ_SOURCES
    ${FUZZ_VECTOR_DIR}/UltraCanvasAIReader.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasAIConverter.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasPDFVectorConverter.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasDXFReader.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasDXFConverter.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasDWGDecoder.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasVectorFillRule.cpp
    ${FUZZ_CORE_DIR}/DataFormats/UltraCanvasVectorStorage.cpp
    ${FUZZ_CORE_DIR}/DataFormats/UltraCanvasCADPalette.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasClipboardDib.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasTextUtils.cpp
)

set(VECTOR_READER_FUZZ_DEPS_FOUND FALSE)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(FUZZ_CAIRO QUIET cairo)
    pkg_check_modules(FUZZ_ZLIB QUIET zlib)
    if(FUZZ_CAIRO_FOUND AND FUZZ_ZLIB_FOUND)
        set(VECTOR_READER_FUZZ_DEPS_FOUND TRUE)
    endif()
endif()

# What a target compiled from VECTOR_READER_FUZZ_SOURCES needs.
function(ultracanvas_fuzz_use_reader_sources target)
    target_include_directories(${target} PRIVATE
        ${FUZZ_INCLUDE_DIR} ${FUZZ_VECTOR_DIR} ${FUZZ_CAIRO_INCLUDE_DIRS} ${FUZZ_ZLIB_INCLUDE_DIRS})
    target_link_directories(${target} PRIVATE ${FUZZ_CAIRO_LIBRARY_DIRS} ${FUZZ_ZLIB_LIBRARY_DIRS})
    target_link_libraries(${target} PRIVATE ${FUZZ_CAIRO_LIBRARIES} ${FUZZ_ZLIB_LIBRARIES})
    target_compile_features(${target} PRIVATE cxx_std_20)
endfunction()

if(NOT TARGET UltraCanvasVectorPlugin AND VECTOR_READER_FUZZ_DEPS_FOUND)
    add_library(VectorReaderFuzzCore STATIC ${VECTOR_READER_FUZZ_SOURCES})
    ultracanvas_fuzz_use_reader_sources(VectorReaderFuzzCore)
endif()

# name: target stem; source: the LLVMFuzzerTestOneInput file; corpus: the
# seed directory and dictionary under Tests/Fuzz; runs and max_len: the smoke
# run's mutations and the longest input it makes. Further arguments are more
# seeds - sample drawings under media/vector, too large to keep twice.
function(ultracanvas_add_reader_fuzz_target name source corpus runs max_len)
    if(TARGET UltraCanvasVectorPlugin)
        add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp)
        target_include_directories(${name}FuzzSmoke PRIVATE ${FUZZ_INCLUDE_DIR})
        target_link_libraries(${name}FuzzSmoke PRIVATE UltraCanvasVectorPlugin UltraCanvas)
        target_compile_features(${name}FuzzSmoke PRIVATE cxx_std_20)
    elseif(TARGET VectorReaderFuzzCore)
        add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp)
        ultracanvas_fuzz_use_reader_sources(${name}FuzzSmoke)
        target_link_libraries(${name}FuzzSmoke PRIVATE VectorReaderFuzzCore)
    else()
        message(STATUS "    ${name}FuzzSmoke skipped (needs the Vector plug-in, or cairo and zlib)")
        return()
    endif()
    set_target_properties(${name}FuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ${name}FuzzSmoke
             COMMAND ${name}FuzzSmoke -runs=${runs} -seed=7 -max_len=${max_len}
                     -dict=${FUZZ_DIR}/${corpus}.dict ${FUZZ_DIR}/corpus/${corpus} ${ARGN}
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(${name}FuzzSmoke PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: ${name}FuzzSmoke")

    if(ULTRACANVAS_BUILD_FUZZERS AND VECTOR_READER_FUZZ_DEPS_FOUND)
        if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
        endif()
        # The readers once, instrumented, for the three targets.
        if(NOT TARGET VectorReaderFuzzInstrumented)
            add_library(VectorReaderFuzzInstrumented STATIC ${VECTOR_READER_FUZZ_SOURCES})
            ultracanvas_fuzz_use_reader_sources(VectorReaderFuzzInstrumented)
            target_compile_options(VectorReaderFuzzInstrumented PRIVATE
                -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
                -fno-sanitize-recover=undefined)
        endif()
        add_executable(${name}Fuzzer ${FUZZ_DIR}/${source})
        ultracanvas_fuzz_use_reader_sources(${name}Fuzzer)
        target_link_libraries(${name}Fuzzer PRIVATE VectorReaderFuzzInstrumented)
        target_compile_options(${name}Fuzzer PRIVATE
            -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
            -fno-sanitize-recover=undefined)
        target_link_options(${name}Fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}Fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

set(FUZZ_SAMPLES_DIR "${FUZZ_REPO_ROOT}/media/vector")
ultracanvas_add_reader_fuzz_target(AiReader AiReaderFuzz.cpp ai 1500 131072
    ${FUZZ_SAMPLES_DIR}/AI/mandalorian-star-wars.ai)
ultracanvas_add_reader_fuzz_target(DxfReader DxfReaderFuzz.cpp dxf 1500 65536)
ultracanvas_add_reader_fuzz_target(DwgReader DwgReaderFuzz.cpp dwg 1500 262144
    ${FUZZ_SAMPLES_DIR}/DWG/Audi-Q5-DWGFree.com_.dwg)

# CorelDRAW: libcdr and the CDR plug-in's painter, so only where the plug-in
# is built. The seed is the small RIFF drawing alone: the samples under
# media/vector/CDR are zips, and a zip sample with two bytes changed keeps
# libcdr busy for a minute and a half (README.md, "What the first runs
# found") - a finding still open, and not one to wait for in every build.
if(TARGET UltraCanvasCDRPlugin)
    add_executable(CdrReaderFuzzSmoke ${FUZZ_DIR}/CdrReaderFuzz.cpp ${FUZZ_DIR}/FuzzSmokeMain.cpp)
    target_include_directories(CdrReaderFuzzSmoke PRIVATE ${FUZZ_INCLUDE_DIR})
    target_link_libraries(CdrReaderFuzzSmoke PRIVATE UltraCanvasCDRPlugin UltraCanvas)
    target_compile_features(CdrReaderFuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(CdrReaderFuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME CdrReaderFuzzSmoke
             COMMAND CdrReaderFuzzSmoke -runs=1500 -seed=7
                     -dict=${FUZZ_DIR}/cdr.dict ${FUZZ_DIR}/corpus/cdr
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(CdrReaderFuzzSmoke PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: CdrReaderFuzzSmoke")
else()
    message(STATUS "    CdrReaderFuzzSmoke skipped (needs UltraCanvasCDRPlugin)")
endif()
