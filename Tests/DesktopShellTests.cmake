# Tests/DesktopShellTests.cmake
# DesktopShellTest. Included by Tests/CMakeLists.txt under BUILD_TESTS, and by
# the top-level CMakeLists.txt on its own under
# ULTRACANVAS_BUILD_DESKTOPSHELL_TESTS - so the Windows CI row, which builds
# no full test suite, runs the Win32 backend of UltraCanvasDesktopShell
# against a real desktop: its window list, monitor, screen edges, hot keys,
# screenshot, the Start menu, the shell guard and the notification area.
# On Linux a second entry, DesktopShellTrayTest, runs the StatusNotifier
# host under a session bus of its own. Paths are relative to this file, so
# either includer works.
#
# Also ConsoleCompanionTest (Windows Release builds, where console companions
# exist): the .com an application's command line runs through, on real
# Windows - redirected, and on a console of its own with typed input and
# Ctrl+C.
#
# And CrashReporterTest (Windows): every way a program can crash leaves a
# dump and a report, those the unhandled-exception filter never hears of too.
#
# And WindowsLayeredPixelsTest (Windows): a dock's soft edges on the screen,
# and the pointer where its window is to take it.

set(_DST_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_DST_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../UltraCanvas/include")
# On Windows beside the core DLL (libUltraCanvas.dll, at the build root like
# the apps): an executable finds its DLLs in its own directory, and build/bin
# is on no search path.
if(WIN32)
    set(_DST_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_DST_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

# ===== DESKTOP SHELL TEST =====
# The platform-neutral half of UltraCanvasDesktopShell: the notices an
# application publishes for the desktop, the program lookup, the application
# list from desktop entries, the screenshot file name, and the monitor's
# lifetime. Points XDG_RUNTIME_DIR and XDG_DATA_HOME at a throwaway directory,
# so it never depends on what the machine has installed and needs no display.
# With an X display (the Linux CI rows run it again under xvfb-run) also the
# X11 backend; on Windows the Win32 backend, on the runner's desktop.
if(TARGET UltraCanvas)
    message(STATUS "  Building DesktopShellTest...")
    add_executable(DesktopShellTest
        ${_DST_DIR}/DesktopShellTest.cpp
    )
    target_include_directories(DesktopShellTest PRIVATE ${_DST_INCLUDE_DIR})
    if(WIN32)
        # UltraCanvasWindowsPackage.h, internal and header-only: what kind of
        # window a package's application shows (KindOfApplication).
        target_include_directories(DesktopShellTest PRIVATE ${_DST_DIR}/../UltraCanvas/OS/MSWindows)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # UltraCanvasLinuxDeviceProbes.h, internal: the cameras' switch.
        target_include_directories(DesktopShellTest PRIVATE ${_DST_DIR}/../UltraCanvas/OS/Linux)
    endif()
    target_compile_features(DesktopShellTest PRIVATE cxx_std_20)
    target_link_libraries(DesktopShellTest PRIVATE UltraCanvas)
    set_target_properties(DesktopShellTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR}
    )
    # On Windows the test starts UltraCanvasShellGuard from beside itself
    # (both are built to the build root): built first.
    if(TARGET UltraCanvasShellGuard)
        add_dependencies(DesktopShellTest UltraCanvasShellGuard)
    endif()
    add_test(NAME DesktopShellTest COMMAND DesktopShellTest
             WORKING_DIRECTORY ${_DST_BIN_DIR})
    message(STATUS "    Test registered: DesktopShellTest")

    # ===== SYSTEM POWER PROBE (by hand, on real hardware) =====
    # What UltraCanvasSystemPower and the battery reading answer on the
    # computer it is run on, with --dim, --watch and --suspend to try the
    # backlight, the inhibitors and the suspend there. Not a registered
    # test: a runner has no backlight and must not be suspended.
    add_executable(SystemPowerProbe ${_DST_DIR}/SystemPowerProbe.cpp)
    target_include_directories(SystemPowerProbe PRIVATE ${_DST_INCLUDE_DIR})
    target_compile_features(SystemPowerProbe PRIVATE cxx_std_20)
    target_link_libraries(SystemPowerProbe PRIVATE UltraCanvas)
    set_target_properties(SystemPowerProbe PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR}
    )

    # ===== THE NOTIFICATION AREA ON LINUX (DesktopShellTrayTest) =====
    # The StatusNotifierWatcher and host over D-Bus, driven by a fake
    # StatusNotifierItem the test exports itself through GDBus - so the test
    # needs gio, and a session bus of its own from dbus-run-session (without
    # one the block prints that it is skipped, so the entry is registered
    # only where dbus-run-session exists).
    if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
        find_package(PkgConfig QUIET)
        if(PKG_CONFIG_FOUND)
            pkg_check_modules(DST_GIO QUIET gio-2.0)
        endif()
        if(DST_GIO_FOUND)
            target_compile_definitions(DesktopShellTest PRIVATE DESKTOPSHELLTEST_HAVE_GIO=1)
            target_include_directories(DesktopShellTest PRIVATE ${DST_GIO_INCLUDE_DIRS})
            target_link_libraries(DesktopShellTest PRIVATE ${DST_GIO_LINK_LIBRARIES})
            find_program(_DST_DBUS_RUN_SESSION dbus-run-session)
            if(_DST_DBUS_RUN_SESSION)
                add_test(NAME DesktopShellTrayTest
                         COMMAND ${_DST_DBUS_RUN_SESSION} -- $<TARGET_FILE:DesktopShellTest> --tray
                         WORKING_DIRECTORY ${_DST_BIN_DIR})
                set_tests_properties(DesktopShellTrayTest PROPERTIES TIMEOUT 120)
                message(STATUS "    Test registered: DesktopShellTrayTest")
                # A program's own tray icon (UltraCanvasTrayIcon's
                # StatusNotifierItem) against the host, both in one process.
                add_executable(TrayIconTest ${_DST_DIR}/TrayIconTest.cpp)
                target_include_directories(TrayIconTest PRIVATE ${_DST_INCLUDE_DIR})
                target_compile_features(TrayIconTest PRIVATE cxx_std_20)
                target_link_libraries(TrayIconTest PRIVATE UltraCanvas)
                set_target_properties(TrayIconTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR})
                add_test(NAME TrayIconTest
                         COMMAND ${_DST_DBUS_RUN_SESSION} -- $<TARGET_FILE:TrayIconTest>
                         WORKING_DIRECTORY ${_DST_BIN_DIR})
                set_tests_properties(TrayIconTest PROPERTIES TIMEOUT 120)
                message(STATUS "    Test registered: TrayIconTest")
                # The Wayland backend's screenshots and global shortcuts go
                # through the freedesktop portals: driven against a fake
                # portal the test exports itself, under a bus of its own.
                if(ULTRACANVAS_WAYLAND)
                    add_test(NAME DesktopShellPortalTest
                             COMMAND ${_DST_DBUS_RUN_SESSION} -- $<TARGET_FILE:DesktopShellTest> --portals
                             WORKING_DIRECTORY ${_DST_BIN_DIR})
                    set_tests_properties(DesktopShellPortalTest PROPERTIES TIMEOUT 120)
                    message(STATUS "    Test registered: DesktopShellPortalTest")
                endif()
            else()
                message(STATUS "    DesktopShellTrayTest skipped (no dbus-run-session)")
            endif()
        else()
            message(STATUS "    DesktopShellTrayTest skipped (no gio-2.0)")
        endif()
    endif()

    # ===== CRASH REPORTER TEST (Windows) =====
    # Crashes copies of itself, one per kind of crash, with the crash reporter
    # of the core DLL installed (OS/MSWindows/UltraCanvasWindowsDiagnostics.h).
    if(WIN32)
        add_executable(CrashReporterTest ${_DST_DIR}/CrashReporterTest.cpp)
        target_include_directories(CrashReporterTest PRIVATE ${_DST_INCLUDE_DIR}
            ${_DST_DIR}/../UltraCanvas/OS/MSWindows)
        target_compile_features(CrashReporterTest PRIVATE cxx_std_20)
        target_link_libraries(CrashReporterTest PRIVATE UltraCanvas)
        set_target_properties(CrashReporterTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR})
        add_test(NAME CrashReporterTest COMMAND CrashReporterTest
                 WORKING_DIRECTORY ${_DST_BIN_DIR})
        message(STATUS "    Test registered: CrashReporterTest")
    endif()

    # ===== LAYERED PIXELS TEST (Windows) =====
    # A window shown with its pixels' own transparency, read back from the
    # screen (OS/MSWindows/UltraCanvasWindowsLayeredPixels.h). Win32 alone.
    if(WIN32)
        add_executable(WindowsLayeredPixelsTest ${_DST_DIR}/WindowsLayeredPixelsTest.cpp)
        target_include_directories(WindowsLayeredPixelsTest PRIVATE ${_DST_DIR}/../UltraCanvas/OS/MSWindows)
        target_compile_features(WindowsLayeredPixelsTest PRIVATE cxx_std_20)
        target_link_libraries(WindowsLayeredPixelsTest PRIVATE gdi32 user32)
        set_target_properties(WindowsLayeredPixelsTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR})
        add_test(NAME WindowsLayeredPixelsTest COMMAND WindowsLayeredPixelsTest
                 WORKING_DIRECTORY ${_DST_BIN_DIR})
        set_tests_properties(WindowsLayeredPixelsTest PROPERTIES TIMEOUT 120)
        message(STATUS "    Test registered: WindowsLayeredPixelsTest")
    endif()

    # ===== CONSOLE COMPANION TEST (Windows Release) =====
    # ConsoleCompanionProbe.exe / .com are made the way the applications'
    # are (ultracanvas_windows_console_companion()), so the test drives the
    # real companion and the real console attach of the .exe.
    if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")
        include(${_DST_DIR}/../cmake/UltraCanvasWindowsGuiApp.cmake)
        add_executable(ConsoleCompanionProbe ${_DST_DIR}/ConsoleCompanionProbe.cpp)
        target_compile_features(ConsoleCompanionProbe PRIVATE cxx_std_20)
        target_link_libraries(ConsoleCompanionProbe PRIVATE UltraCanvas)
        set_target_properties(ConsoleCompanionProbe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR})
        ultracanvas_windows_console_companion(ConsoleCompanionProbe)

        add_executable(ConsoleCompanionTest ${_DST_DIR}/ConsoleCompanionTest.cpp)
        target_compile_features(ConsoleCompanionTest PRIVATE cxx_std_20)
        target_link_libraries(ConsoleCompanionTest PRIVATE shell32)
        set_target_properties(ConsoleCompanionTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_DST_BIN_DIR})
        add_dependencies(ConsoleCompanionTest ConsoleCompanionProbe)
        add_test(NAME ConsoleCompanionTest COMMAND ConsoleCompanionTest
                 WORKING_DIRECTORY ${_DST_BIN_DIR})
        message(STATUS "    Test registered: ConsoleCompanionTest")
    endif()
else()
    message(STATUS "  DesktopShellTest skipped (UltraCanvas target not present)")
endif()
