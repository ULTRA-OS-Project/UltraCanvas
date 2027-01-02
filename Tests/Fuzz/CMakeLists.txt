# Tests/Fuzz/CMakeLists.txt
# Fuzzing the HTMLReader's parser and CSS, the drawing readers - Adobe
# Illustrator, DXF, DWG, CorelDRAW, EMF, WMF, OpenDocument Drawing, Xara and
# EPS - the Word, icon, QOI and zip package readers, and VirtualFS's archive
# reader and stream decompressors (Tests/Fuzz/README.md).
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
#     without them, Word needs tinyxml2 (libtinyxml2-dev); the archive and
#     decompressor targets need libarchive
#     and zlib (libarchive-dev). CorelDRAW, OpenDocument Drawing, Xara, EPS and the icons
#     are read through plug-ins and the core library, so they have no build
#     of their own.
# ULTRACANVAS_BUILD_FUZZERS adds the libFuzzer targets, with AddressSanitizer
# and UndefinedBehaviorSanitizer, compiled from the sources again so the
# reader itself is instrumented for coverage. The targets of the readers in
# the plug-ins and the core library are in ReaderFuzzers.cmake.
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
    # The PDF writer's pictures; nothing here decodes one (the readers are
    # what is fuzzed), so the stand-in without the image pipeline will do.
    ${FUZZ_VECTOR_DIR}/UltraCanvasVectorPictures.cpp
    ${FUZZ_VECTOR_DIR}/UltraCanvasVectorPictureDecodeNone.cpp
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
# seeds - sample drawings under media/, too large to keep twice.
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
    ${FUZZ_SAMPLES_DIR}/AI/lighthouse.ai)
ultracanvas_add_reader_fuzz_target(DxfReader DxfReaderFuzz.cpp dxf 1500 65536)
ultracanvas_add_reader_fuzz_target(DwgReader DwgReaderFuzz.cpp dwg 1500 1048576
    ${FUZZ_REPO_ROOT}/media/3D/DWG/bagno_3d_1.dwg)

ultracanvas_add_reader_fuzz_target(EmfReader EmfReaderFuzz.cpp emf 3000 65536)
ultracanvas_add_reader_fuzz_target(WmfReader WmfReaderFuzz.cpp wmf 3000 65536)
# The EMF+ records an .emf carries in its comments, on their own: through
# EmfReader the fuzzer reaches next to none of their player.
ultracanvas_add_reader_fuzz_target(EmfPlus EmfPlusFuzz.cpp emfplus 3000 16384)

# ===== READERS THAT EXIST ONLY IN THE MAIN BUILD =====
# CorelDRAW, OpenDocument Drawing, Xara, EPS and the icons are read by
# plug-ins and the core library: their targets (CDRReaderFuzzSmoke ...,
# CDRReaderFuzzer ...) are in ReaderFuzzers.cmake, which the top-level
# CMakeLists.txt includes once the plug-ins are defined.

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

# ===== WORD DOCUMENTS =====
# .docx, the .doc of Word 97-2003 and OpenDocument text, read by
# Plugins/Documents/Word. In the
# main build the smoke runs link the library, which has the readers. On its
# own this project compiles them and what they stand on: the document model
# (and the HTML importer it names), the zip and compound-file containers,
# tinyxml2 - and, because one class opens every word-processing format and
# reads and writes, LaTeX, encryption and the writers' picture copy, whose
# stand-in without the image pipeline will do.
# UltraCrypt is compiled without libsodium: no password is given here, so
# nothing is ever decrypted; what is read of an encrypted document is its
# description.
set(FUZZ_WORD_DIR "${FUZZ_REPO_ROOT}/UltraCanvas/Plugins/Documents/Word")
set(WORD_READER_FUZZ_SOURCES
    ${FUZZ_WORD_DIR}/UltraCanvasWordDocumentIO.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasDocxFormat.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasDocLegacyFormat.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasOfficeArt.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasMathToLatex.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasSymbolFonts.cpp
    ${FUZZ_WORD_DIR}/UltraCanvasOdtFormat.cpp
    ${FUZZ_REPO_ROOT}/UltraCanvas/Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasRichDocument.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasDrawingML.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasOdfChart.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasCompoundFile.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasZipPackage.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasOfficeEncryption.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasOdfEncryption.cpp
    ${FUZZ_CORE_DIR}/UltraCrypt/UltraCryptCore.cpp
    ${FUZZ_CORE_DIR}/UltraCrypt/UltraCryptAes.cpp
    ${FUZZ_CORE_DIR}/UltraCrypt/UltraCryptArgon2.cpp
    ${FUZZ_CORE_DIR}/UltraCanvasBase32.cpp
    ${FUZZ_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
    ${HTMLREADER_CORE_SOURCES}
    ${FUZZ_DIR}/../OfficeSvgPngCopyStandIn.cpp
    ${FUZZ_REPO_ROOT}/UltraCanvas/third_party/miniz/miniz.c
)
set(WORD_READER_FUZZ_DEPS_FOUND FALSE)
if(PkgConfig_FOUND)
    pkg_check_modules(FUZZ_TINYXML2 QUIET tinyxml2)
    if(FUZZ_TINYXML2_FOUND)
        set(WORD_READER_FUZZ_DEPS_FOUND TRUE)
    endif()
endif()

# What a library compiled from WORD_READER_FUZZ_SOURCES needs, and hands on.
function(ultracanvas_fuzz_use_word_sources target)
    target_include_directories(${target} PUBLIC ${FUZZ_INCLUDE_DIR})
    target_include_directories(${target} PRIVATE
        ${FUZZ_WORD_DIR} ${FUZZ_REPO_ROOT}/UltraCanvas/third_party/miniz ${FUZZ_TINYXML2_INCLUDE_DIRS})
    target_link_directories(${target} PUBLIC ${FUZZ_TINYXML2_LIBRARY_DIRS})
    target_link_libraries(${target} PUBLIC ${FUZZ_TINYXML2_LIBRARIES})
    target_compile_features(${target} PUBLIC cxx_std_20)
endfunction()

if(NOT TARGET UltraCanvas AND WORD_READER_FUZZ_DEPS_FOUND)
    add_library(WordReaderFuzzCore STATIC ${WORD_READER_FUZZ_SOURCES})
    ultracanvas_fuzz_use_word_sources(WordReaderFuzzCore)
endif()

function(ultracanvas_add_word_fuzz_target name source corpus runs max_len)
    if(TARGET UltraCanvas)
        set(FUZZ_WORD_LIBRARY UltraCanvas)
    elseif(TARGET WordReaderFuzzCore)
        set(FUZZ_WORD_LIBRARY WordReaderFuzzCore)
    else()
        message(STATUS "    ${name}FuzzSmoke skipped (needs the library, or tinyxml2)")
        return()
    endif()
    add_executable(${name}FuzzSmoke ${FUZZ_DIR}/${source} ${FUZZ_DIR}/FuzzSmokeMain.cpp)
    target_include_directories(${name}FuzzSmoke PRIVATE ${FUZZ_INCLUDE_DIR})
    target_link_libraries(${name}FuzzSmoke PRIVATE ${FUZZ_WORD_LIBRARY})
    target_compile_features(${name}FuzzSmoke PRIVATE cxx_std_20)
    set_target_properties(${name}FuzzSmoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ${name}FuzzSmoke
             COMMAND ${name}FuzzSmoke -runs=${runs} -seed=7 -max_len=${max_len}
                     -dict=${FUZZ_DIR}/${corpus}.dict ${FUZZ_DIR}/corpus/${corpus}
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(${name}FuzzSmoke PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: ${name}FuzzSmoke")

    if(ULTRACANVAS_BUILD_FUZZERS AND WORD_READER_FUZZ_DEPS_FOUND)
        if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            message(FATAL_ERROR "ULTRACANVAS_BUILD_FUZZERS needs clang (libFuzzer)")
        endif()
        # The readers once, instrumented, for all of these targets.
        if(NOT TARGET WordReaderFuzzInstrumented)
            add_library(WordReaderFuzzInstrumented STATIC ${WORD_READER_FUZZ_SOURCES})
            ultracanvas_fuzz_use_word_sources(WordReaderFuzzInstrumented)
            target_compile_options(WordReaderFuzzInstrumented PRIVATE
                -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
                -fno-sanitize-recover=undefined)
        endif()
        add_executable(${name}Fuzzer ${FUZZ_DIR}/${source})
        target_link_libraries(${name}Fuzzer PRIVATE WordReaderFuzzInstrumented)
        target_compile_options(${name}Fuzzer PRIVATE
            -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
            -fno-sanitize-recover=undefined)
        target_link_options(${name}Fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
        set_target_properties(${name}Fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

ultracanvas_add_word_fuzz_target(DocxReader DocxReaderFuzz.cpp docx 1500 65536)
ultracanvas_add_word_fuzz_target(DocReader DocReaderFuzz.cpp doc 1500 65536)
ultracanvas_add_word_fuzz_target(OdtReader OdtReaderFuzz.cpp odt 1500 65536)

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
