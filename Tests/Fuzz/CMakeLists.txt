# Tests/Fuzz/CMakeLists.txt
# Fuzzing the HTMLReader's parser and CSS, the drawing readers - Adobe
# Illustrator, DXF, DWG, CorelDRAW, EMF, WMF, OpenDocument Drawing, Xara and
# EPS - the icon, QOI and zip package readers, and VirtualFS's archive reader
# and stream decompressors (Tests/Fuzz/README.md).
#
# Two ways to build it:
#   - from Tests/CMakeLists.txt (BUILD_TESTS): the smoke runs, registered in
#     ctest, on the shared HTMLReaderTestCore objects and on the Vector and
#     CDR plug-ins - any compiler;
#   - on its own, for fuzzing without the rest of the project's dependencies:
#       cmake -S Tests/Fuzz -B build-fuzz -DCMAKE_C_COMPILER=clang \
#             -DCMAKE_CXX_COMPILER=clang++ -DULTRACANVAS_BUILD_FUZZERS=ON
#     (the CI workflow html-fuzz.yml does this). The HTML, QOI and zip
#     targets need nothing but the compiler; AI, DXF, DWG, EMF and WMF also
#     need cairo and zlib (libcairo2-dev, zlib1g-dev) and are left out
#     without them; the archive and decompressor targets need libarchive
#     and zlib (libarchive-dev). CorelDRAW, OpenDocument Drawing, Xara, EPS and the icons
#     are read through plug-ins and the core library, so they have no build
#     of their own.
# ULTRACANVAS_BUILD_FUZZERS adds the libFuzzer targets, with AddressSanitizer
# and UndefinedBehaviorSanitizer, compiled from the sources again so the
# reader itself is instrumented for coverage. In the main build it adds a
# libFuzzer binary for the targets that exist only there too: the reader's
# sources instrumented, in front of the project's libraries as they are
# (ultracanvas_fuzz_instrumented below; MainBuildFuzz.cmake is a small
# configuration of the main build for just these).
# Version: 1.4.0 - the main build's libFuzzer binaries compile their reader's
#                  sources instrumented (ultracanvas_fuzz_instrumented)
# Version: 1.3.0 - archives (VirtualFS over libarchive) and the stream
#                  decompressors; EMF+ records on their own
# Version: 1.2.0 - EMF, WMF, QOI and zip packages (smoke runs and libFuzzer
#                  targets); ODG, XAR, EPS and icons (smoke runs, and libFuzzer
#                  binaries in a main build with ULTRACANVAS_BUILD_FUZZERS)
# Version: 1.1.0 - the drawing readers: AI, DXF, DWG (smoke runs and libFuzzer
#                  targets) and CDR (smoke run)
# Version: 1.0.0
# Last Modified: 2026-12-05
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

# C: the bundled miniz under the zip package reader. Named here because a
# language enabled in another directory of the main build is not enabled in
# this one.
enable_language(C)

option(ULTRACANVAS_BUILD_FUZZERS "Build the libFuzzer targets (clang)" OFF)
if(ULTRACANVAS_BUILD_FUZZERS AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang for C as well "
                        "(the bundled miniz is instrumented too): -DCMAKE_C_COMPILER=clang")
endif()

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
# Adobe Illustrator, DXF, DWG, EMF and WMF are read by code of the Vector
# plug-in's own (UltraCanvasAIReader, UltraCanvasDXFReader,
# UltraCanvasDWGDecoder, UltraCanvasEMFReader, UltraCanvasWMFReader). In the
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
    ${FUZZ_VECTOR_DIR}/UltraCanvasEMFReader.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasEMFPlus.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasEMFConverter.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasWMFReader.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasWMFConverter.cpp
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
        # The readers once, instrumented, for all the targets.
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

ultracanvas_add_reader_fuzz_target(EmfReader EmfReaderFuzz.cpp emf 3000 65536)
ultracanvas_add_reader_fuzz_target(WmfReader WmfReaderFuzz.cpp wmf 3000 65536)
# The EMF+ records an .emf carries in its comments, on their own: through
# EmfReader the fuzzer reaches next to none of their player.
ultracanvas_add_reader_fuzz_target(EmfPlus EmfPlusFuzz.cpp emfplus 3000 16384)

# ===== READERS THAT EXIST ONLY IN THE MAIN BUILD =====
# These are read by plug-ins and the core library, so their targets link the
# project's libraries. The smoke run always. With ULTRACANVAS_BUILD_FUZZERS a
# libFuzzer binary too, in which the reader's own sources are compiled a
# second time under AddressSanitizer and UndefinedBehaviorSanitizer and with
# coverage (ultracanvas_fuzz_instrumented) and stand in front of the copies
# in the libraries: the reader is instrumented, the rest of the library is
# the ordinary build. Putting the whole library under the sanitizers
# (-DCMAKE_CXX_FLAGS=...) works as well and takes an hour longer.
#
# The rest being uninstrumented, AddressSanitizer's container annotations do
# not hold across the boundary (a std::vector filled by one side and grown by
# the other): run these binaries with
#   ASAN_OPTIONS=detect_container_overflow=0:detect_leaks=0
# (leaks: the uninstrumented start-up of GLib and Pango is reported otherwise).
set(FUZZ_SANITIZER_COMPILE_OPTIONS
    -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
    -fno-sanitize-recover=undefined)

# name: an object library of SOURCES, compiled as FROM compiles them (its
# include directories, definitions, options and C++ standard) plus the
# sanitizers. Nothing without ULTRACANVAS_BUILD_FUZZERS or without FROM.
function(ultracanvas_fuzz_instrumented name)
    cmake_parse_arguments(FUZZ "" "FROM" "SOURCES" ${ARGN})
    if(NOT ULTRACANVAS_BUILD_FUZZERS OR NOT TARGET ${FUZZ_FROM})
        return()
    endif()
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
    endif()
    add_library(${name} OBJECT ${FUZZ_SOURCES})
    target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:${FUZZ_FROM},INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:${FUZZ_FROM},COMPILE_DEFINITIONS>)
    target_compile_options(${name} PRIVATE
        $<TARGET_PROPERTY:${FUZZ_FROM},COMPILE_OPTIONS> ${FUZZ_SANITIZER_COMPILE_OPTIONS})
    get_target_property(standard ${FUZZ_FROM} CXX_STANDARD)
    if(NOT standard)
        set(standard 20)
    endif()
    set_target_properties(${name} PROPERTIES CXX_STANDARD ${standard} CXX_STANDARD_REQUIRED ON)
endfunction()

# name source corpus runs max_len, then LIBS <targets>, SEEDS <more seeds> and
# INSTRUMENTED <object libraries from ultracanvas_fuzz_instrumented>.
# Skipped, with a line saying so, where one of the libraries is not built.
function(ultracanvas_add_plugin_fuzz_target name source corpus runs max_len)
    cmake_parse_arguments(FUZZ "" "" "LIBS;SEEDS;INSTRUMENTED" ${ARGN})
    foreach(library ${FUZZ_LIBS})
        if(NOT TARGET ${library})
            message(STATUS "    ${name}FuzzSmoke skipped (needs ${library})")
            return()
        endif()
    endforeach()
    add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp)
    target_include_directories(${name}FuzzSmoke PRIVATE ${FUZZ_INCLUDE_DIR})
    target_link_libraries(${name}FuzzSmoke PRIVATE ${FUZZ_LIBS})
    target_compile_features(${name}FuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(${name}FuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ${name}FuzzSmoke
             COMMAND ${name}FuzzSmoke -runs=${runs} -seed=7 -max_len=${max_len}
                     -dict=${FUZZ_DIR}/${corpus}.dict ${FUZZ_DIR}/corpus/${corpus} ${FUZZ_SEEDS}
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(${name}FuzzSmoke PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: ${name}FuzzSmoke")

    if(ULTRACANVAS_BUILD_FUZZERS)
        if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
        endif()
        add_executable(${name}Fuzzer ${FUZZ_DIR}/${source})
        target_include_directories(${name}Fuzzer PRIVATE ${FUZZ_INCLUDE_DIR})
        target_compile_features(${name}Fuzzer PRIVATE cxx_std_20)
        target_compile_options(${name}Fuzzer PRIVATE ${FUZZ_SANITIZER_COMPILE_OPTIONS})
        # The instrumented objects first: the linker takes a reader from them
        # and leaves the library's own copy of that file in its archive.
        foreach(objects ${FUZZ_INSTRUMENTED})
            if(TARGET ${objects})
                target_sources(${name}Fuzzer PRIVATE $<TARGET_OBJECTS:${objects}>)
            endif()
        endforeach()
        target_link_libraries(${name}Fuzzer PRIVATE ${FUZZ_LIBS})
        target_link_options(${name}Fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}Fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

if(TARGET UltraCanvas)
    set(FUZZ_PLUGIN_DIR "${FUZZ_REPO_ROOT}/UltraCanvas/Plugins/Vector")
    # The patched libcdr, whole, and the plug-in's painter.
    if(TARGET ultracanvas_libcdr)
        get_target_property(FUZZ_LIBCDR_SOURCES ultracanvas_libcdr SOURCES)
        ultracanvas_fuzz_instrumented(FuzzInstrumentedLibcdr FROM ultracanvas_libcdr
            SOURCES ${FUZZ_LIBCDR_SOURCES})
    endif()
    ultracanvas_fuzz_instrumented(FuzzInstrumentedCdr FROM UltraCanvasCDRPlugin
        SOURCES ${FUZZ_PLUGIN_DIR}/CDR/UltraCanvasCDRPlugin.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedOdg FROM UltraCanvasVectorPlugin
        SOURCES ${FUZZ_PLUGIN_DIR}/UltraCanvasODGReader.cpp
                ${FUZZ_PLUGIN_DIR}/UltraCanvasODGConverter.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedZip FROM UltraCanvas
        SOURCES ${FUZZ_CORE_DIR}/UltraCanvasZipPackage.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedXar FROM UltraCanvasXARPlugin
        SOURCES ${FUZZ_PLUGIN_DIR}/XAR/UltraCanvasXARPlugin.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedXarConverter FROM UltraCanvasVectorPlugin
        SOURCES ${FUZZ_PLUGIN_DIR}/UltraCanvasXARConverter.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedEps FROM UltraCanvasEPSPlugin
        SOURCES ${FUZZ_PLUGIN_DIR}/EPS/UltraCanvasEPSPlugin.cpp)
    ultracanvas_fuzz_instrumented(FuzzInstrumentedIcon FROM UltraCanvas
        SOURCES ${FUZZ_CORE_DIR}/UltraCanvasIconResource.cpp)

    # CorelDRAW: libcdr and the CDR plug-in's painter. The second seed is a
    # sample as CorelDRAW X4 and later write it - a zip of streams.
    ultracanvas_add_plugin_fuzz_target(CdrReader CdrReaderFuzz.cpp cdr 1500 131072
        LIBS UltraCanvasCDRPlugin UltraCanvas
        SEEDS ${FUZZ_SAMPLES_DIR}/CDR/dubai-atlantis.cdr
        INSTRUMENTED FuzzInstrumentedLibcdr FuzzInstrumentedCdr)
    ultracanvas_add_plugin_fuzz_target(OdgReader OdgReaderFuzz.cpp odg 1500 65536
        LIBS UltraCanvasVectorPlugin UltraCanvas
        SEEDS ${FUZZ_SAMPLES_DIR}/ODG/gradients.odg
        INSTRUMENTED FuzzInstrumentedOdg FuzzInstrumentedZip)
    ultracanvas_add_plugin_fuzz_target(XarReader XarReaderFuzz.cpp xar 1500 131072
        LIBS UltraCanvasVectorPlugin UltraCanvasXARPlugin UltraCanvas
        SEEDS ${FUZZ_SAMPLES_DIR}/XAR/Apple5.xar
        INSTRUMENTED FuzzInstrumentedXar FuzzInstrumentedXarConverter)
    ultracanvas_add_plugin_fuzz_target(EpsReader EpsReaderFuzz.cpp eps 3000 16384
        LIBS UltraCanvasEPSPlugin UltraCanvas
        SEEDS ${FUZZ_SAMPLES_DIR}/EPS/demo.eps ${FUZZ_SAMPLES_DIR}/EPS/gears.eps
        INSTRUMENTED FuzzInstrumentedEps)
    ultracanvas_add_plugin_fuzz_target(IconReader IconReaderFuzz.cpp icon 3000 16384
        LIBS UltraCanvas
        SEEDS ${FUZZ_REPO_ROOT}/media/images/dice.ico
        INSTRUMENTED FuzzInstrumentedIcon)
else()
    message(STATUS "    Cdr/Odg/Xar/Eps/IconReaderFuzzSmoke skipped (need the main build)")
endif()

# ===== READERS THAT ARE A FILE OR TWO =====
# name source corpus runs max_len, then SOURCES <the reader> and SEEDS <more
# seeds>. Compiled from the reader's sources in either build.
function(ultracanvas_add_source_fuzz_target name source corpus runs max_len)
    cmake_parse_arguments(FUZZ "" "" "SOURCES;SEEDS" ${ARGN})
    add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp ${FUZZ_SOURCES})
    target_include_directories(${name}FuzzSmoke PRIVATE ${FUZZ_INCLUDE_DIR})
    target_compile_features(${name}FuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(${name}FuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ${name}FuzzSmoke
             COMMAND ${name}FuzzSmoke -runs=${runs} -seed=7 -max_len=${max_len}
                     -dict=${FUZZ_DIR}/${corpus}.dict ${FUZZ_DIR}/corpus/${corpus} ${FUZZ_SEEDS}
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(${name}FuzzSmoke PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: ${name}FuzzSmoke")

    if(ULTRACANVAS_BUILD_FUZZERS)
        if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
        endif()
        add_executable(${name}Fuzzer ${FUZZ_DIR}/${source} ${FUZZ_SOURCES})
        target_include_directories(${name}Fuzzer PRIVATE ${FUZZ_INCLUDE_DIR})
        target_compile_features(${name}Fuzzer PRIVATE cxx_std_20)
        target_compile_options(${name}Fuzzer PRIVATE
            -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
            -fno-sanitize-recover=undefined)
        target_link_options(${name}Fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}Fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

ultracanvas_add_source_fuzz_target(QoiImage QoiImageFuzz.cpp qoi 3000 16384
    SOURCES ${FUZZ_REPO_ROOT}/UltraCanvas/libspecific/Cairo/qoi.cpp)
ultracanvas_add_source_fuzz_target(ZipPackage ZipPackageFuzz.cpp zip 3000 16384
    SOURCES ${FUZZ_CORE_DIR}/UltraCanvasZipPackage.cpp
            ${FUZZ_REPO_ROOT}/UltraCanvas/third_party/miniz/miniz.c)
target_include_directories(ZipPackageFuzzSmoke PRIVATE ${FUZZ_REPO_ROOT}/UltraCanvas/third_party/miniz)
if(TARGET ZipPackageFuzzer)
    target_include_directories(ZipPackageFuzzer PRIVATE ${FUZZ_REPO_ROOT}/UltraCanvas/third_party/miniz)
endif()

# ===== ARCHIVES AND COMPRESSED STREAMS =====
# VirtualFS's archive reader and the stream decompressors of VirtualFS and its
# UltraCanvas bridge, compiled from their sources in either build: the main
# build's VirtualFS target would be neither instrumented nor always there.
# They need libarchive and zlib (libarchive-dev, zlib1g-dev) and are left out
# without them; Zstandard and LZ4 (libzstd-dev, liblz4-dev) join in where they
# are installed - VirtualFS itself builds them in only on request, the fuzzer
# always, so those two code paths are not left to the builds that ask.
set(FUZZ_VFS_DIR "${FUZZ_REPO_ROOT}/VirtualFS")
set(FUZZ_ARCHIVE_DEPS_FOUND FALSE)
if(PkgConfig_FOUND AND UNIX)
    pkg_check_modules(FUZZ_LIBARCHIVE QUIET libarchive)
    pkg_check_modules(FUZZ_ZLIB QUIET zlib)
    pkg_check_modules(FUZZ_ZSTD QUIET libzstd)
    pkg_check_modules(FUZZ_LZ4 QUIET liblz4)
    if(FUZZ_LIBARCHIVE_FOUND AND FUZZ_ZLIB_FOUND)
        set(FUZZ_ARCHIVE_DEPS_FOUND TRUE)
    endif()
endif()

function(ultracanvas_fuzz_use_virtualfs target)
    target_include_directories(${target} PRIVATE
        ${FUZZ_VFS_DIR}/include ${FUZZ_VFS_DIR}/include/VirtualFS ${FUZZ_VFS_DIR}/providers
        ${FUZZ_LIBARCHIVE_INCLUDE_DIRS} ${FUZZ_ZLIB_INCLUDE_DIRS}
        ${FUZZ_ZSTD_INCLUDE_DIRS} ${FUZZ_LZ4_INCLUDE_DIRS})
    target_link_directories(${target} PRIVATE
        ${FUZZ_LIBARCHIVE_LIBRARY_DIRS} ${FUZZ_ZLIB_LIBRARY_DIRS}
        ${FUZZ_ZSTD_LIBRARY_DIRS} ${FUZZ_LZ4_LIBRARY_DIRS})
    target_link_libraries(${target} PRIVATE ${FUZZ_LIBARCHIVE_LIBRARIES} ${FUZZ_ZLIB_LIBRARIES})
    target_compile_definitions(${target} PRIVATE VIRTUALFS_HAS_LIBARCHIVE VIRTUALFS_HAS_ZLIB)
    if(FUZZ_ZSTD_FOUND)
        target_link_libraries(${target} PRIVATE ${FUZZ_ZSTD_LIBRARIES})
        target_compile_definitions(${target} PRIVATE VIRTUALFS_HAS_ZSTD)
    endif()
    if(FUZZ_LZ4_FOUND)
        target_link_libraries(${target} PRIVATE ${FUZZ_LZ4_LIBRARIES})
        target_compile_definitions(${target} PRIVATE VIRTUALFS_HAS_LZ4)
    endif()
endfunction()

if(FUZZ_ARCHIVE_DEPS_FOUND)
    if(APPLE)
        set(FUZZ_VFS_PLATFORM ${FUZZ_VFS_DIR}/OS/MacOS/VirtualFSRamDiskPlatform.cpp)
    else()
        set(FUZZ_VFS_PLATFORM ${FUZZ_VFS_DIR}/OS/Linux/VirtualFSRamDiskPlatform.cpp)
    endif()
    set(FUZZ_VFS_SOURCES
        ${FUZZ_VFS_DIR}/core/VirtualFSManager.cpp
        ${FUZZ_VFS_DIR}/core/VirtualFSCompression.cpp
        ${FUZZ_VFS_DIR}/core/VirtualFSRamDisk.cpp
        ${FUZZ_VFS_PLATFORM}
        ${FUZZ_VFS_DIR}/providers/VirtualFSLibArchiveProvider.cpp)
    ultracanvas_add_source_fuzz_target(ArchiveReader ArchiveReaderFuzz.cpp archive 1500 16384
        SOURCES ${FUZZ_VFS_SOURCES})
    ultracanvas_add_source_fuzz_target(Decompress DecompressFuzz.cpp decompress 3000 4096
        SOURCES ${FUZZ_VFS_SOURCES} ${FUZZ_CORE_DIR}/UltraCanvasVirtualFSBridge.cpp)
    foreach(target ArchiveReaderFuzzSmoke DecompressFuzzSmoke ArchiveReaderFuzzer DecompressFuzzer)
        if(TARGET ${target})
            ultracanvas_fuzz_use_virtualfs(${target})
        endif()
    endforeach()
else()
    message(STATUS "    ArchiveReader/DecompressFuzzSmoke skipped (need libarchive and zlib)")
endif()
