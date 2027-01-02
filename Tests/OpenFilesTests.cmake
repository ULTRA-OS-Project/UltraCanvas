# Tests/OpenFilesTests.cmake
# OpenFilesTest: the files the system hands an application itself reach one
# that listens for later starts (UltraCanvasSingleInstance), headless on every
# platform. MacOpenFilesTest, on macOS alone: files from Finder and the Dock
# arrive, and nothing from the command line with them. Included by
# Tests/CMakeLists.txt under BUILD_TESTS, and by the top-level CMakeLists.txt
# on its own under ULTRACANVAS_BUILD_OPEN_FILES_TESTS - so the macOS CI rows,
# which build no full test suite, run it on the platform it is about.
# Paths are relative to this file, so either includer works.

set(_OFT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_OFT_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../UltraCanvas/include")
# On Windows beside the core DLL, where an executable finds it.
if(WIN32)
    set(_OFT_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_OFT_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

if(TARGET UltraCanvas AND NOT EMSCRIPTEN AND NOT ANDROID)
    message(STATUS "  Building OpenFilesTest...")
    add_executable(OpenFilesTest ${_OFT_DIR}/OpenFilesTest.cpp)
    ultracanvas_single_instance(OpenFilesTest)
    set(_OFT_TESTS OpenFilesTest)
    if(APPLE)
        add_executable(MacOpenFilesTest ${_OFT_DIR}/MacOpenFilesTest.mm)
        set_source_files_properties(${_OFT_DIR}/MacOpenFilesTest.mm PROPERTIES
            LANGUAGE OBJCXX
            COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(MacOpenFilesTest PRIVATE "-framework Cocoa")
        list(APPEND _OFT_TESTS MacOpenFilesTest)
    endif()
    foreach(_oft_test IN LISTS _OFT_TESTS)
        target_include_directories(${_oft_test} PRIVATE ${_OFT_INCLUDE_DIR})
        target_compile_features(${_oft_test} PRIVATE cxx_std_20)
        target_link_libraries(${_oft_test} PRIVATE UltraCanvas)
        set_target_properties(${_oft_test} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_OFT_BIN_DIR})
        add_test(NAME ${_oft_test} COMMAND ${_oft_test} WORKING_DIRECTORY ${_OFT_BIN_DIR})
        set_tests_properties(${_oft_test} PROPERTIES TIMEOUT 120)
        message(STATUS "    Test registered: ${_oft_test}")
    endforeach()
else()
    message(STATUS "  OpenFilesTest skipped (UltraCanvas target not present)")
endif()
