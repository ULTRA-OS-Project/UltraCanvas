# Tests/StartPageTests.cmake
# StartPageTest (UltraCanvasStartPage without a window), AppSettingsTest
# (UltraCanvasAppSettings on a temp folder) and ProxySettingsTest
# (UltraCanvasProxySettings on a temp settings folder). Included by Tests/CMakeLists.txt
# under BUILD_TESTS, and by the top-level CMakeLists.txt on its own under
# ULTRACANVAS_BUILD_STARTPAGE_TESTS - so the macOS and Windows CI rows, which
# build no full test suite, still run the two on their own path rules and
# settings folders. Paths are relative to this file, so either includer works.

set(_SPT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_SPT_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../UltraCanvas/include")
# Where the test executables go. On Windows beside the core DLL: an
# executable finds its DLLs in its own directory, and build/bin is on no
# search path (see VectorFormatsTests.cmake).
if(WIN32)
    set(_SPT_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_SPT_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

# On Windows each test runs under scripts/run_test_with_hang_report.py: a
# test still running after two minutes (they take well under a second) has
# the call stacks of its threads printed by a debugger and is ended. A hang
# on the way out of the process - StartPageTest's on PR #1480, after
# "57 checks, 0 failures" - cannot be reported from inside it, and without
# this cost ctest's 1500 s and said nothing about where it stood.
# The tests now end through UltraCanvasTest::EndTest (TestProcessExit.h),
# which skips that phase of the exit on Windows; the report stays for a
# hang before it.
if(WIN32)
    find_package(Python3 QUIET COMPONENTS Interpreter)
endif()
function(_spt_add_test name)
    if(WIN32 AND Python3_Interpreter_FOUND)
        add_test(NAME ${name}
                 COMMAND ${Python3_EXECUTABLE}
                         ${_SPT_DIR}/../scripts/run_test_with_hang_report.py 120
                         $<TARGET_FILE:${name}>
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        # Room after the 120 s for installing a debugger and the report.
        set_tests_properties(${name} PROPERTIES TIMEOUT 900)
    else()
        add_test(NAME ${name} COMMAND ${name}
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
endfunction()

if(TARGET UltraCanvas)
    # UltraCanvasStartPage without a window: the parts laid out top to bottom,
    # the preferred height growing by what each takes, the recent entries as
    # buttons, the action as wide as the column, a section at the margin and
    # the rows AddField, AddNote and AddButton put in it, the status line in
    # the error colour. Headless.
    message(STATUS "  Building StartPageTest...")
    add_executable(StartPageTest
        ${_SPT_DIR}/StartPageTest.cpp
    )
    target_include_directories(StartPageTest PRIVATE ${_SPT_INCLUDE_DIR})
    target_compile_features(StartPageTest PRIVATE cxx_std_20)
    target_link_libraries(StartPageTest PRIVATE UltraCanvas)
    set_target_properties(StartPageTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SPT_BIN_DIR}
    )
    _spt_add_test(StartPageTest)
    message(STATUS "    Test registered: StartPageTest")

    # UltraCanvasAppSettings: an application's preferences in one JSON file -
    # typed values, dotted keys, a recent list, the file written and read back,
    # a broken one as the defaults, the file under the settings folder.
    message(STATUS "  Building AppSettingsTest...")
    add_executable(AppSettingsTest
        ${_SPT_DIR}/AppSettingsTest.cpp
    )
    target_include_directories(AppSettingsTest PRIVATE ${_SPT_INCLUDE_DIR})
    target_compile_features(AppSettingsTest PRIVATE cxx_std_20)
    target_link_libraries(AppSettingsTest PRIVATE UltraCanvas)
    set_target_properties(AppSettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SPT_BIN_DIR}
    )
    _spt_add_test(AppSettingsTest)
    message(STATUS "    Test registered: AppSettingsTest")

    # UltraCanvasProxySettings: Proxy.conf on a temp settings folder, the
    # remembered password, UltraNet following the file, the connection check.
    message(STATUS "  Building ProxySettingsTest...")
    add_executable(ProxySettingsTest
        ${_SPT_DIR}/ProxySettingsTest.cpp
    )
    target_include_directories(ProxySettingsTest PRIVATE ${_SPT_INCLUDE_DIR})
    target_compile_features(ProxySettingsTest PRIVATE cxx_std_20)
    target_link_libraries(ProxySettingsTest PRIVATE UltraCanvas)
    set_target_properties(ProxySettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SPT_BIN_DIR}
    )
    _spt_add_test(ProxySettingsTest)
    message(STATUS "    Test registered: ProxySettingsTest")
else()
    message(STATUS "  StartPageTest and AppSettingsTest skipped (UltraCanvas target not present)")
endif()
