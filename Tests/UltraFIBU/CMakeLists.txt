# Tests/UltraFIBU/CMakeLists.txt
# Builds UltraFIBUEngineTests. Enabled by ULTRACANVAS_BUILD_ULTRAFIBU_TESTS.
#
# The suite compiles the engine sources - plus UltraCanvasJSON and its vendored
# parser - directly, exactly as Tests/DataFormats/JSONTests does, instead of
# linking the UltraFIBUEngine archive. That is deliberate: it keeps the tests
# runnable where the UI library cannot be built (no pango, no vips), which is
# the common case on a CI runner and on a contributor's machine that only wants
# to check the bookkeeping logic. The engine is headless by design and this is
# what proves it.

cmake_minimum_required(VERSION 3.16)

# yyjson is C, and the top-level project() declares CXX only. This directory is
# processed before the JSONTests block that enables C further down the root
# CMakeLists, so it has to enable it here too - otherwise CMake emits a rule
# for yyjson.c.o with no compile command in it, and the link then fails on an
# object that was announced but never built.
enable_language(C)

set(ULTRAFIBU_TEST_SOURCES
    UltraFIBUEngineTests.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUDate.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUGeschaeftsjahr.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUTypes.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUUstIdNr.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUUstIdNrOnline.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUKontenrahmen.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUBeleg.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUBuchung.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUDatev.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUBank.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUUstva.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUBelegArchiv.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUOss.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUEinrichtung.cpp
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine/UltraFIBUStore.cpp
    # The invoice print, and the two framework sources its PDF writer
    # needs. Compiled here rather than linked as the Vector plugin for
    # the same reason the engine sources are: the plugin pulls in the
    # UltraCanvas core and with it the whole rendering stack, and this
    # suite has to run where that cannot be built.
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/report/UltraFIBURechnungPdf.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/core/DataFormats/UltraCanvasVectorStorage.cpp
    # VectorStorage reads and writes its numbers dot-decimal through
    # TryParseFloat / ParseFloatClassic / FormatFloatClassic, which live here.
    ${CMAKE_SOURCE_DIR}/UltraCanvas/core/UltraCanvasTextUtils.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector/UltraCanvasPDFVectorConverter.cpp
    # The writer's pictures and crops, with the stand-in that decodes
    # nothing in place of the core's decoder (UltraCanvasVectorPictures.h).
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector/UltraCanvasVectorPictures.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector/UltraCanvasVectorPictureDecodeNone.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson/yyjson.c
)

add_executable(UltraFIBUEngineTests ${ULTRAFIBU_TEST_SOURCES})
target_compile_features(UltraFIBUEngineTests PRIVATE cxx_std_20)
target_include_directories(UltraFIBUEngineTests PRIVATE
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine
    ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/report
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector
    ${CMAKE_SOURCE_DIR}/UltraCanvas/include
    ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
target_link_libraries(UltraFIBUEngineTests PRIVATE UltraDatabase)
# The PDF writer compresses its pictures with zlib.
find_package(ZLIB REQUIRED)
target_link_libraries(UltraFIBUEngineTests PRIVATE ZLIB::ZLIB)
# The DATEV column line of a real EXTF export lives in data/ next to this file.
# It is passed as a path rather than found relative to the working directory,
# because the test runs from ${CMAKE_BINARY_DIR}/bin and a fixture that is
# merely "not found" would turn the check that matters into a silent skip.
target_compile_definitions(UltraFIBUEngineTests PRIVATE
    ULTRAFIBU_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
# CAMT.053 is XML. tinyxml2 is already a REQUIRED core dependency, so this is
# an include path and a library name rather than a new dependency - and it is
# named here explicitly because this suite deliberately does not link the core
# library that would otherwise re-export it.
if(TINYXML2_FOUND)
    target_include_directories(UltraFIBUEngineTests PRIVATE ${TINYXML2_INCLUDE_DIRS})
    target_link_libraries(UltraFIBUEngineTests PRIVATE ${TINYXML2_LIBRARIES})
    if(TINYXML2_LIBRARY_DIRS)
        target_link_directories(UltraFIBUEngineTests PRIVATE ${TINYXML2_LIBRARY_DIRS})
    endif()
endif()
if(TARGET UltraCrypt)
    target_link_libraries(UltraFIBUEngineTests PRIVATE UltraCrypt)
endif()
# On Windows where the project's DLLs land (CMAKE_RUNTIME_OUTPUT_DIRECTORY,
# the build root): UltraDatabase is an INTERFACE target that resolves to the
# shared core there, so the suite needs libUltraCanvas.dll beside it - an
# executable finds its DLLs in its own directory, build/bin is on no search
# path, and the suite died at start with STATUS_DLL_NOT_FOUND (0xc0000135)
# on the Windows CI row. (TARGET_FILE_DIR does not take an INTERFACE target.)
if(WIN32)
    set_target_properties(UltraFIBUEngineTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
else()
    set_target_properties(UltraFIBUEngineTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

include(CTest)
add_test(NAME UltraFIBUEngine COMMAND UltraFIBUEngineTests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# The data-file tests read the shipped chart of accounts and tax keys. Pointing
# them at the source tree means they run before anything has been installed,
# and they say SKIP rather than fail if the files are ever missing.
set_tests_properties(UltraFIBUEngine PROPERTIES
    ENVIRONMENT "ULTRAFIBU_DATA_DIR=${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/data")

# ---------------------------------------------------------------------------
# The start window's page, without a window. Unlike the engine suite this one
# needs the UI library (the page is UltraCanvasStartPage), so it is built only
# where the UltraFIBU window is; it opens no window and needs no display.
# ---------------------------------------------------------------------------
if(TARGET UltraFIBU AND ULTRACANVAS_LIBRARY AND TARGET ${ULTRACANVAS_LIBRARY})
    add_executable(UltraFIBUStartTests
        UltraFIBUStartTests.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/ui/UltraFIBUStart.cpp
    )
    target_compile_features(UltraFIBUStartTests PRIVATE cxx_std_20)
    target_include_directories(UltraFIBUStartTests PRIVATE
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/ui
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include)
    target_link_libraries(UltraFIBUStartTests PRIVATE UltraFIBUEngine ${ULTRACANVAS_LIBRARY})
    # The window title names the version; the source refuses to build without it.
    include("${CMAKE_SOURCE_DIR}/cmake/UltraCanvasVersion.cmake")
    target_compile_definitions(UltraFIBUStartTests PRIVATE
        ULTRAFIBU_VERSION="${ULTRAFIBU_VERSION}")
    # On Windows beside the core DLL, where an executable finds it; build/bin
    # is on no search path there (Tests/VectorFormatsTests.cmake).
    if(WIN32)
        set_target_properties(UltraFIBUStartTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:${ULTRACANVAS_LIBRARY}>")
    else()
        set_target_properties(UltraFIBUStartTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
    add_test(NAME UltraFIBUStart COMMAND UltraFIBUStartTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(UltraFIBUStart PROPERTIES
        ENVIRONMENT "ULTRAFIBU_DATA_DIR=${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/data")
    message(STATUS "  [✓] UltraFIBU start window test - ENABLED (target: UltraFIBUStartTests)")
endif()

# ---------------------------------------------------------------------------
# The multi-user acceptance test.
#
# Built only where libpq is present, and it skips itself when no test server is
# configured. It is a separate binary because it forks: two processes drawing
# document numbers at once is the only thing that proves the server mode, and
# the single-process SQLite suite above passed for days while it was broken.
#
# libpq is looked for here rather than reusing the core's result, because that
# is set in another directory scope and a stale-looking "not found" would
# silently drop this test - which is the one test whose absence hides the
# expensive bug.
# ---------------------------------------------------------------------------
find_library(ULTRAFIBU_TEST_LIBPQ NAMES pq)
if(ULTRAFIBU_TEST_LIBPQ)
    set(ULTRAFIBU_SERVER_TEST_SOURCES ${ULTRAFIBU_TEST_SOURCES})
    # That list carries the SQLite suite's main(); this binary brings its own.
    list(REMOVE_ITEM ULTRAFIBU_SERVER_TEST_SOURCES UltraFIBUEngineTests.cpp)

    add_executable(UltraFIBUServerTests
        UltraFIBUServerTests.cpp
        ${ULTRAFIBU_SERVER_TEST_SOURCES}
    )
    target_compile_features(UltraFIBUServerTests PRIVATE cxx_std_20)
    target_include_directories(UltraFIBUServerTests PRIVATE
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/report
        ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
    target_link_libraries(UltraFIBUServerTests PRIVATE UltraDatabase)
    if(TINYXML2_FOUND)
        target_include_directories(UltraFIBUServerTests PRIVATE ${TINYXML2_INCLUDE_DIRS})
        target_link_libraries(UltraFIBUServerTests PRIVATE ${TINYXML2_LIBRARIES})
        if(TINYXML2_LIBRARY_DIRS)
            target_link_directories(UltraFIBUServerTests PRIVATE ${TINYXML2_LIBRARY_DIRS})
        endif()
    endif()
    if(TARGET UltraCrypt)
        target_link_libraries(UltraFIBUServerTests PRIVATE UltraCrypt)
    endif()
    set_target_properties(UltraFIBUServerTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    add_test(NAME UltraFIBUServer COMMAND UltraFIBUServerTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    # Server mode's password comes out of UltraVault. No server needed: the
    # test talks to a fake one on the loopback interface, so unlike the test
    # above it runs everywhere libpq does, not only where CI starts PostgreSQL.
    add_executable(UltraFIBUServerLoginTests
        UltraFIBUServerLoginTests.cpp
        ${ULTRAFIBU_SERVER_TEST_SOURCES}
    )
    target_compile_features(UltraFIBUServerLoginTests PRIVATE cxx_std_20)
    target_include_directories(UltraFIBUServerLoginTests PRIVATE
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/engine
        ${CMAKE_SOURCE_DIR}/Apps/UltraFIBU/report
        ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/Vector
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
    target_link_libraries(UltraFIBUServerLoginTests PRIVATE UltraDatabase UltraVault)
    if(TINYXML2_FOUND)
        target_include_directories(UltraFIBUServerLoginTests PRIVATE ${TINYXML2_INCLUDE_DIRS})
        target_link_libraries(UltraFIBUServerLoginTests PRIVATE ${TINYXML2_LIBRARIES})
        if(TINYXML2_LIBRARY_DIRS)
            target_link_directories(UltraFIBUServerLoginTests PRIVATE ${TINYXML2_LIBRARY_DIRS})
        endif()
    endif()
    if(TARGET UltraCrypt)
        target_link_libraries(UltraFIBUServerLoginTests PRIVATE UltraCrypt)
    endif()
    set_target_properties(UltraFIBUServerLoginTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

    add_test(NAME UltraFIBUServerLogin COMMAND UltraFIBUServerLoginTests
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()
