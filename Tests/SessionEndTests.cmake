# Tests/SessionEndTests.cmake
# UltraPaintRecoveryTest and, on Windows and macOS, SessionEndTest: what a
# program writes down when the system ends it without a question; and, on macOS
# and X11, QuitRequestTest: what Quit asks when somebody is there. Included by
# Tests/CMakeLists.txt under BUILD_TESTS, and by the top-level CMakeLists.txt
# on its own under ULTRACANVAS_BUILD_SESSION_END_TESTS - so the Windows and
# macOS CI rows, which build no full test suite, run them where the end of a
# session is announced and answered each in its own way (WM_ENDSESSION,
# applicationShouldTerminate:). On Linux it is a signal: ExitFromSignalTest.
# Paths are relative to this file, so either includer works.

set(_SE_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_SE_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
# On Windows beside the core DLL (libUltraCanvas.dll, at the build root like
# the apps), where an executable finds it; build/bin is on no search path.
if(WIN32)
    set(_SE_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_SE_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

# ===== ULTRAPAINT RECOVERY TEST =====
# The copies UltraPaint keeps of unsaved images when it has to quit without
# asking come back whole, with their file and their password
# (Apps/UltraPaint/UltraPaintRecovery.h). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraPaintRecoveryTest...")
    add_executable(UltraPaintRecoveryTest
        ${_SE_DIR}/UltraPaintRecoveryTest.cpp
        ${_SE_ROOT}/Apps/UltraPaint/UltraPaintRecovery.cpp
    )
    target_include_directories(UltraPaintRecoveryTest PRIVATE
        ${_SE_ROOT}/UltraCanvas/include
        ${_SE_ROOT}/Apps/UltraPaint
    )
    target_compile_features(UltraPaintRecoveryTest PRIVATE cxx_std_20)
    target_link_libraries(UltraPaintRecoveryTest PRIVATE UltraCanvas)
    set_target_properties(UltraPaintRecoveryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SE_BIN_DIR}
    )
    add_test(NAME UltraPaintRecoveryTest COMMAND UltraPaintRecoveryTest
             WORKING_DIRECTORY ${_SE_BIN_DIR})
    message(STATUS "    Test registered: UltraPaintRecoveryTest")
else()
    message(STATUS "  UltraPaintRecoveryTest skipped (UltraCanvas target not present)")
endif()

# ===== QUIT REQUEST TEST =====
# Quit asks the windows one after the other and ends the program when none
# refuses (UltraCanvasApplicationBase::RequestQuit). Opens windows, starts
# itself once per case.
if(TARGET UltraCanvas AND UNIX AND NOT IOS AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building QuitRequestTest...")
    add_executable(QuitRequestTest ${_SE_DIR}/QuitRequestTest.cpp)
    target_include_directories(QuitRequestTest PRIVATE ${_SE_ROOT}/UltraCanvas/include)
    target_compile_features(QuitRequestTest PRIVATE cxx_std_20)
    target_link_libraries(QuitRequestTest PRIVATE UltraCanvas)
    set_target_properties(QuitRequestTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SE_BIN_DIR}
    )
    add_test(NAME QuitRequestTest COMMAND QuitRequestTest
             WORKING_DIRECTORY ${_SE_BIN_DIR})
    set_tests_properties(QuitRequestTest PROPERTIES TIMEOUT 300)
    message(STATUS "    Test registered: QuitRequestTest")
else()
    message(STATUS "  QuitRequestTest skipped (UltraCanvas target not present, or neither macOS nor X11)")
endif()

# ===== SESSION END TEST =====
# The system announces the end of the session and the application is asked
# (onApplicationExitRequest) before its process is ended. Opens windows.
if(TARGET UltraCanvas AND (WIN32 OR (APPLE AND NOT IOS)))
    message(STATUS "  Building SessionEndTest...")
    if(WIN32)
        add_executable(SessionEndTest ${_SE_DIR}/SessionEndTest.cpp)
    else()
        add_executable(SessionEndTest ${_SE_DIR}/SessionEndTest.mm)
        set_source_files_properties(${_SE_DIR}/SessionEndTest.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(SessionEndTest PRIVATE "-framework Cocoa")
    endif()
    target_include_directories(SessionEndTest PRIVATE ${_SE_ROOT}/UltraCanvas/include)
    target_compile_features(SessionEndTest PRIVATE cxx_std_20)
    target_link_libraries(SessionEndTest PRIVATE UltraCanvas)
    set_target_properties(SessionEndTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_SE_BIN_DIR}
    )
    add_test(NAME SessionEndTest COMMAND SessionEndTest
             WORKING_DIRECTORY ${_SE_BIN_DIR})
    set_tests_properties(SessionEndTest PROPERTIES TIMEOUT 180)
    message(STATUS "    Test registered: SessionEndTest")
else()
    message(STATUS "  SessionEndTest skipped (UltraCanvas target not present, or neither Windows nor macOS)")
endif()
