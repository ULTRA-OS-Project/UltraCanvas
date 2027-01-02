# Tests/CMakeLists.txt
# UltraCanvas Test Applications
# Author: UltraCanvas Framework

cmake_minimum_required(VERSION 3.16)

message(STATUS "")
message(STATUS "── Building UltraCanvas Tests ──")

# ===== COMPILER SETTINGS =====
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ===== FIND ULTRACANVAS =====
# Check if we're being built as part of the main project
if(NOT DEFINED ULTRACANVAS_ROOT)
    # Standalone build - find UltraCanvas
    set(ULTRACANVAS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "UltraCanvas root directory")
endif()

# Include directories
set(ULTRACANVAS_INCLUDE_DIR "${ULTRACANVAS_ROOT}/UltraCanvas/include")
set(ULTRACANVAS_CORE_DIR "${ULTRACANVAS_ROOT}/UltraCanvas/core")

# Verify paths exist
if(NOT EXISTS "${ULTRACANVAS_INCLUDE_DIR}")
    message(WARNING "UltraCanvas include directory not found: ${ULTRACANVAS_INCLUDE_DIR}")
endif()

# ===== UCSTRING TEST =====
# UltraCanvasString.cpp is not currently part of the tree; skip the test when
# the source is absent instead of failing the configure.
set(UCSTRING_SOURCES "")
if(EXISTS "${ULTRACANVAS_CORE_DIR}/UltraCanvasString.cpp")
    set(UCSTRING_SOURCES ${ULTRACANVAS_CORE_DIR}/UltraCanvasString.cpp)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasString.cpp")
    set(UCSTRING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasString.cpp)
endif()

if(UCSTRING_SOURCES)
message(STATUS "  Building UCStringTest...")

# Create UCStringTest executable
add_executable(UCStringTest
    ${CMAKE_CURRENT_SOURCE_DIR}/UCStringTest.cpp
    ${UCSTRING_SOURCES}
)

# Include directories for UCStringTest
target_include_directories(UCStringTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Compile features
target_compile_features(UCStringTest PRIVATE cxx_std_20)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(UCStringTest PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

# Set executable properties
set_target_properties(UCStringTest PROPERTIES
    OUTPUT_NAME "UCStringTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

message(STATUS "    Executable: UCStringTest")

# Add UCStringTest as a CTest
add_test(
    NAME UCStringTest
    COMMAND UCStringTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

message(STATUS "    Test registered: UCStringTest")
else()
    message(STATUS "  UCStringTest skipped (UltraCanvasString.cpp not present)")
endif()

# ===== ENABLE CTEST =====
enable_testing()

# ===== FOCUS HISTORY TEST =====
# UCWeakMRUList (jump-to-last-window focus history) is header-only and
# framework-independent, so the test builds without linking UltraCanvas.
message(STATUS "  Building FocusHistoryTest...")

add_executable(FocusHistoryTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FocusHistoryTest.cpp
)
target_include_directories(FocusHistoryTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(FocusHistoryTest PRIVATE cxx_std_20)
set_target_properties(FocusHistoryTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FocusHistoryTest COMMAND FocusHistoryTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FocusHistoryTest")

# ===== IMAGE CURSOR CACHE TEST =====
# UCImageCursorCache (cursors drawn from a picture, one per screen scaling) is
# header-only and draws through a callable, so the test needs no display and
# no framework link.
message(STATUS "  Building ImageCursorCacheTest...")

add_executable(ImageCursorCacheTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ImageCursorCacheTest.cpp
)
target_include_directories(ImageCursorCacheTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ImageCursorCacheTest PRIVATE cxx_std_20)
set_target_properties(ImageCursorCacheTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ImageCursorCacheTest COMMAND ImageCursorCacheTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ImageCursorCacheTest")

# ===== RECENT FILES TEST =====
# UltraTexter's recent-files store lives in the header-only
# Apps/Texter/UltraCanvasTextEditorConfig.h, so the test builds without
# linking UltraCanvas or opening a display.
message(STATUS "  Building RecentFilesTest...")

add_executable(RecentFilesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/RecentFilesTest.cpp
)
target_include_directories(RecentFilesTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/Apps/Texter
)
target_compile_features(RecentFilesTest PRIVATE cxx_std_20)
set_target_properties(RecentFilesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME RecentFilesTest COMMAND RecentFilesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: RecentFilesTest")

# ===== TEXT WRAP TEST =====
# UltraCanvasTextWrapping.h is header-only and measures text through a callable
# instead of a render context, so the caption wrapper behind the Filer's tile
# names is tested against a synthetic font: no display, no framework link.
message(STATUS "  Building TextWrapTest...")

add_executable(TextWrapTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TextWrapTest.cpp
)
target_include_directories(TextWrapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(TextWrapTest PRIVATE cxx_std_20)
set_target_properties(TextWrapTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TextWrapTest COMMAND TextWrapTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TextWrapTest")

# ===== WASM HOST TEST =====
# The WebAssembly runner under UltraWeb (WasmHost). Its guests are written
# inline as WebAssembly text, so no wasm toolchain is needed; built without
# an engine it checks that every call says so.
if(TARGET WasmHost)
    message(STATUS "  Building WasmHostTest...")
    add_executable(WasmHostTest ${CMAKE_CURRENT_SOURCE_DIR}/WasmHostTest.cpp)
    target_link_libraries(WasmHostTest PRIVATE WasmHost)
    set_target_properties(WasmHostTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WasmHostTest COMMAND WasmHostTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WasmHostTest")
endif()

# ===== ULTRAWEB GUEST TEST =====
# UltraWeb's element bridge and loader (Apps/UltraWeb/host), built from the
# app's own sources: guests written as WebAssembly text and the built-in
# about:demo app build real UltraCanvas elements, without a window.
if(TARGET WasmHost AND TARGET UltraCanvas AND TARGET UltraNet)
    message(STATUS "  Building UltraWebGuestTest...")
    set(_uw_dir ${ULTRACANVAS_ROOT}/Apps/UltraWeb)
    add_executable(UltraWebGuestTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraWebGuestTest.cpp
        ${_uw_dir}/host/UltraWebFetch.cpp
        ${_uw_dir}/host/UltraWebSocket.cpp
        ${_uw_dir}/host/UltraWebRtc.cpp
        ${_uw_dir}/host/UltraWebGuest.cpp
        ${_uw_dir}/host/UltraWebLoader.cpp
        ${_uw_dir}/host/UltraWebStorage.cpp)
    target_include_directories(UltraWebGuestTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${_uw_dir} ${ULTRACANVAS_ROOT}/UltraWeb/guest)
    target_compile_features(UltraWebGuestTest PRIVATE cxx_std_20)
    # As the app links them: UltraNet through its home, which is the shared
    # core itself or the archive under a static core.
    target_link_libraries(UltraWebGuestTest PRIVATE WasmHost UltraNet UltraCanvas)
    set_target_properties(UltraWebGuestTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraWebGuestTest COMMAND UltraWebGuestTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraWebGuestTest")
endif()

# ===== ULTRAWEB TAB TEST =====
# One UltraWeb tab (Apps/UltraWeb/ui/UltraWebTab) without a window: pages
# from file:// with their titles and history, a download handed over, and
# the built-in app running in the tab's own area.
if(TARGET WasmHost AND TARGET UltraCanvas AND TARGET UltraNet)
    message(STATUS "  Building UltraWebTabTest...")
    set(_uw_dir ${ULTRACANVAS_ROOT}/Apps/UltraWeb)
    add_executable(UltraWebTabTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraWebTabTest.cpp
        ${_uw_dir}/host/UltraWebFetch.cpp
        ${_uw_dir}/host/UltraWebNetworkFetch.cpp
        ${_uw_dir}/host/UltraWebSocket.cpp
        ${_uw_dir}/host/UltraWebNetworkSocket.cpp
        ${_uw_dir}/host/UltraWebRtc.cpp
        ${_uw_dir}/host/UltraWebNetworkRtc.cpp
        ${_uw_dir}/host/UltraWebGuest.cpp
        ${_uw_dir}/host/UltraWebLoader.cpp
        ${_uw_dir}/host/UltraWebCookies.cpp
        ${_uw_dir}/host/UltraWebPages.cpp
        ${_uw_dir}/host/UltraWebStorage.cpp
        ${_uw_dir}/host/UltraWebPermissions.cpp
        ${_uw_dir}/ui/UltraWebTab.cpp)
    target_include_directories(UltraWebTabTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${_uw_dir} ${ULTRACANVAS_ROOT}/UltraWeb/guest)
    target_compile_features(UltraWebTabTest PRIVATE cxx_std_20)
    target_link_libraries(UltraWebTabTest PRIVATE WasmHost UltraNet UltraCanvas)
    if(TARGET UltraRTC)
        target_link_libraries(UltraWebTabTest PRIVATE UltraRTC)
        target_compile_definitions(UltraWebTabTest PRIVATE ULTRAWEB_HAS_RTC=1)
    endif()
    set_target_properties(UltraWebTabTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraWebTabTest COMMAND UltraWebTabTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraWebTabTest")
endif()

# ===== ULTRAWEB REALTIME TEST =====
# Apps' WebSockets and peer connections (ABI v3, uc_ws_* and uc_rtc_*): the
# rules, guests written as WebAssembly text against fake services, then the
# real services - UltraNet against a loopback WebSocket server (POSIX), and
# two UltraRTC peers that connect in one process and exchange data-channel
# messages (when the build has the engine).
if(TARGET WasmHost AND TARGET UltraCanvas AND TARGET UltraNet)
    message(STATUS "  Building UltraWebRealtimeTest...")
    set(_uw_dir ${ULTRACANVAS_ROOT}/Apps/UltraWeb)
    add_executable(UltraWebRealtimeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraWebRealtimeTest.cpp
        ${_uw_dir}/host/UltraWebFetch.cpp
        ${_uw_dir}/host/UltraWebSocket.cpp
        ${_uw_dir}/host/UltraWebNetworkSocket.cpp
        ${_uw_dir}/host/UltraWebRtc.cpp
        ${_uw_dir}/host/UltraWebNetworkRtc.cpp
        ${_uw_dir}/host/UltraWebGuest.cpp
        ${_uw_dir}/host/UltraWebStorage.cpp
        ${_uw_dir}/host/UltraWebPermissions.cpp)
    target_include_directories(UltraWebRealtimeTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${_uw_dir} ${ULTRACANVAS_ROOT}/UltraWeb/guest)
    target_compile_features(UltraWebRealtimeTest PRIVATE cxx_std_20)
    target_link_libraries(UltraWebRealtimeTest PRIVATE WasmHost UltraNet UltraCanvas)
    if(TARGET UltraRTC)
        target_link_libraries(UltraWebRealtimeTest PRIVATE UltraRTC)
        target_compile_definitions(UltraWebRealtimeTest PRIVATE ULTRAWEB_HAS_RTC=1)
    endif()
    set_target_properties(UltraWebRealtimeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraWebRealtimeTest COMMAND UltraWebRealtimeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraWebRealtimeTest")
endif()

# ===== ULTRAWEB COOKIES TEST =====
# UltraWeb's page services with a cookie jar (UltraNetCookieJar, whose rules
# Tests/UltraNet tests) against a loopback server - a login's redirect sets
# a cookie and the next hop sends it (POSIX only).
if(TARGET UltraCanvas AND TARGET UltraNet)
    set(_uw_dir ${ULTRACANVAS_ROOT}/Apps/UltraWeb)
    add_executable(UltraWebCookiesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraWebCookiesTest.cpp
        ${_uw_dir}/host/UltraWebCookies.cpp
        ${_uw_dir}/host/UltraWebPages.cpp)
    target_include_directories(UltraWebCookiesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_uw_dir})
    target_compile_features(UltraWebCookiesTest PRIVATE cxx_std_20)
    target_link_libraries(UltraWebCookiesTest PRIVATE UltraNet UltraCanvas)
    set_target_properties(UltraWebCookiesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraWebCookiesTest COMMAND UltraWebCookiesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraWebCookiesTest")
endif()

# ===== ULTRAWEB DOWNLOADS TEST =====
# UltraWeb's downloads (Apps/UltraWeb/host/UltraWebDownloads): bytes saved
# through a part file, a local file copied, and http downloads streamed to
# disk from a loopback server (POSIX only; skipped on Windows).
if(TARGET UltraCanvas AND TARGET UltraNet)
    set(_uw_dir ${ULTRACANVAS_ROOT}/Apps/UltraWeb)
    add_executable(UltraWebDownloadsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraWebDownloadsTest.cpp
        ${_uw_dir}/host/UltraWebDownloads.cpp
        ${_uw_dir}/host/UltraWebDownloadList.cpp
        ${_uw_dir}/ui/UltraWebDownloadsPanel.cpp)
    target_include_directories(UltraWebDownloadsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_uw_dir})
    target_compile_features(UltraWebDownloadsTest PRIVATE cxx_std_20)
    target_link_libraries(UltraWebDownloadsTest PRIVATE UltraNet UltraCanvas)
    target_compile_definitions(UltraWebDownloadsTest PRIVATE UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    set_target_properties(UltraWebDownloadsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraWebDownloadsTest COMMAND UltraWebDownloadsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraWebDownloadsTest")
endif()

# ===== FOLDER WATCHER TEST =====
# UltraCanvasFolderWatcher is built from its own sources - the core file plus
# this platform's backend - so the test needs no display and does not link
# UltraCanvas. Platforms without a backend still build and run it: there every
# Watch() fails by design and the test checks exactly that.
message(STATUS "  Building FolderWatcherTest...")

set(FOLDER_WATCHER_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/FolderWatcherTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasFolderWatcher.cpp
)
# The backend source and the define must be chosen together - the core file
# emits its fallback only when the define is absent - so both follow the single
# ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH decision made in the top-level CMakeLists.
if(ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
    if(WIN32)
        list(APPEND FOLDER_WATCHER_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsFolderWatcher.cpp)
    elseif(APPLE)
        list(APPEND FOLDER_WATCHER_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MacOS/UltraCanvasMacOSFolderWatcher.cpp)
    else()
        list(APPEND FOLDER_WATCHER_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxFolderWatcher.cpp)
    endif()
endif()

add_executable(FolderWatcherTest ${FOLDER_WATCHER_SOURCES})
target_include_directories(FolderWatcherTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(FolderWatcherTest PRIVATE cxx_std_20)
if(ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
    target_compile_definitions(FolderWatcherTest PRIVATE ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
endif()
find_package(Threads REQUIRED)
target_link_libraries(FolderWatcherTest PRIVATE Threads::Threads)
if(APPLE AND ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH)
    target_link_libraries(FolderWatcherTest PRIVATE "-framework CoreServices")
endif()
set_target_properties(FolderWatcherTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FolderWatcherTest COMMAND FolderWatcherTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FolderWatcherTest")

# ===== FILE LOCK TEST =====
# Same arrangement as the folder watcher above: UltraCanvasFileLock is built
# from its own sources (core plus this platform's backend), needs no display
# and does not link UltraCanvas. Platforms without a backend still build and
# run it: there every probe answers Unknown by design and the test checks that.
message(STATUS "  Building FileLockTest...")

set(FILE_LOCK_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/FileLockTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasFileLock.cpp
)
# Backend source and define chosen together, from the single
# ULTRACANVAS_HAS_NATIVE_FILE_LOCK decision in the top-level CMakeLists - the
# core file emits its fallback only when the define is absent.
if(ULTRACANVAS_HAS_NATIVE_FILE_LOCK)
    if(WIN32)
        list(APPEND FILE_LOCK_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsFileLock.cpp)
    else()
        list(APPEND FILE_LOCK_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxFileLock.cpp)
    endif()
endif()

add_executable(FileLockTest ${FILE_LOCK_SOURCES})
target_include_directories(FileLockTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
# FileLockText goes through Tr; UltraLocalisation is UI-free.
target_link_libraries(FileLockTest PRIVATE UltraLocalisation)
target_compile_features(FileLockTest PRIVATE cxx_std_20)
if(ULTRACANVAS_HAS_NATIVE_FILE_LOCK)
    target_compile_definitions(FileLockTest PRIVATE ULTRACANVAS_HAS_NATIVE_FILE_LOCK)
endif()
set_target_properties(FileLockTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FileLockTest COMMAND FileLockTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FileLockTest")

# ===== INSTANCE LOCK TEST =====
# Same arrangement as the file-lock test above: UltraCanvasInstanceLock is
# built from its own sources (core plus this platform's backend), needs no
# display and does not link UltraCanvas.
message(STATUS "  Building InstanceLockTest...")

set(INSTANCE_LOCK_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/InstanceLockTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasInstanceLock.cpp
)
# Backend source and define chosen together, from the single
# ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK decision in the top-level CMakeLists.
if(ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK)
    if(WIN32)
        list(APPEND INSTANCE_LOCK_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsInstanceLock.cpp)
    elseif(APPLE)
        list(APPEND INSTANCE_LOCK_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MacOS/UltraCanvasMacOSInstanceLock.cpp)
    else()
        list(APPEND INSTANCE_LOCK_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxInstanceLock.cpp)
    endif()
endif()

add_executable(InstanceLockTest ${INSTANCE_LOCK_SOURCES})
target_include_directories(InstanceLockTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(InstanceLockTest PRIVATE cxx_std_20)
if(ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK)
    target_compile_definitions(InstanceLockTest PRIVATE ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK)
endif()
set_target_properties(InstanceLockTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME InstanceLockTest COMMAND InstanceLockTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: InstanceLockTest")

# ===== ARCHIVE RUN TEST =====
# "Extract and run" without a display or an archive: which entries count as
# programs on each kind of host, the run folders (made, marked, removed, and
# swept up after an owner that went away), and the watched launch - that a
# program counts as running until it, and what it started, has ended.
# Built from the module's own sources like the file-lock test above.
message(STATUS "  Building ArchiveRunTest...")
set(ARCHIVE_RUN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ArchiveRunTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasArchiveRun.cpp
)
if(WIN32)
    list(APPEND ARCHIVE_RUN_SOURCES
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsArchiveRun.cpp)
endif()
add_executable(ArchiveRunTest ${ARCHIVE_RUN_SOURCES})
target_include_directories(ArchiveRunTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ArchiveRunTest PRIVATE cxx_std_20)
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(ArchiveRunTest PRIVATE Threads::Threads)
endif()
set_target_properties(ArchiveRunTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ArchiveRunTest COMMAND ArchiveRunTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ArchiveRunTest")

# ===== CSV FORMAT RECORD TEST =====
# CSVFormatRecord, the quoting both CSV writers share (the spreadsheet's export
# and UltraDBAdmin's streamed one), and a record read back by CSVParse.
# Header-only, no UI.
message(STATUS "  Building CSVFormatRecordTest...")
# CSVTryParseNumber reads numbers with ParseFloatClassic (UltraCanvasTextUtils.cpp).
add_executable(CSVFormatRecordTest ${CMAKE_CURRENT_SOURCE_DIR}/CSVFormatRecordTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp)
target_include_directories(CSVFormatRecordTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(CSVFormatRecordTest PRIVATE cxx_std_20)
set_target_properties(CSVFormatRecordTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME CSVFormatRecordTest COMMAND CSVFormatRecordTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: CSVFormatRecordTest")

# ===== CODER MODULE REPAIR TEST =====
# The repair of an installed Windows package whose ImageMagick coder carries
# a system DLL's name, on a scratch coder folder: the pseudo-formats deleted,
# a real format renamed with its .la pointed at the new file, the rest left
# alone, and nothing touched twice. Built from the module's own sources.
message(STATUS "  Building CoderModuleRepairTest...")
set(CODER_MODULE_REPAIR_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/CoderModuleRepairTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasCoderModuleRepair.cpp
)
if(WIN32)
    list(APPEND CODER_MODULE_REPAIR_SOURCES
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsCoderModuleRepair.cpp)
endif()
add_executable(CoderModuleRepairTest ${CODER_MODULE_REPAIR_SOURCES})
target_include_directories(CoderModuleRepairTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(CoderModuleRepairTest PRIVATE cxx_std_20)
set_target_properties(CoderModuleRepairTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME CoderModuleRepairTest COMMAND CoderModuleRepairTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: CoderModuleRepairTest")

# ===== TRASH TEST =====
# MoveToTrash's freedesktop.org backend (Linux, the BSDs), built from its own
# sources like the file-lock test above and pointed at a private
# XDG_DATA_HOME, so the user's real trash is never touched. The Windows and
# macOS backends are single calls into the shell / NSFileManager; a test there
# would fill the build machine's own Recycle Bin, so it is not built there.
if(ULTRACANVAS_HAS_NATIVE_TRASH AND UNIX AND NOT APPLE)
    message(STATUS "  Building TrashTest...")
    add_executable(TrashTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TrashTest.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasTrash.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxTrash.cpp
    )
    target_include_directories(TrashTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TrashTest PRIVATE cxx_std_20)
    target_compile_definitions(TrashTest PRIVATE ULTRACANVAS_HAS_NATIVE_TRASH)
    set_target_properties(TrashTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TrashTest COMMAND TrashTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TrashTest")
endif()

# ===== USER FONTS TEST =====
# Installing a font for the user (UltraCanvasUserFonts.h), Linux and the BSDs:
# into a private XDG_DATA_HOME, then found and lost again by a fresh
# fontconfig. The Windows and macOS backends would install into the build
# machine's own font folder, so it is not built there.
if(TARGET UltraCanvas AND ULTRACANVAS_HAS_NATIVE_USER_FONTS AND UNIX AND NOT APPLE)
    pkg_check_modules(USER_FONTS_TEST_FONTCONFIG fontconfig)
    if(USER_FONTS_TEST_FONTCONFIG_FOUND)
        message(STATUS "  Building UserFontsTest...")
        add_executable(UserFontsTest ${CMAKE_CURRENT_SOURCE_DIR}/UserFontsTest.cpp)
        target_include_directories(UserFontsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR}
                                   ${USER_FONTS_TEST_FONTCONFIG_INCLUDE_DIRS})
        target_compile_features(UserFontsTest PRIVATE cxx_std_20)
        target_compile_definitions(UserFontsTest PRIVATE
            ULTRACANVAS_TEST_FONTS_DIR="${ULTRACANVAS_ROOT}/media/fonts")
        target_link_libraries(UserFontsTest PRIVATE UltraCanvas ${USER_FONTS_TEST_FONTCONFIG_LIBRARIES})
        set_target_properties(UserFontsTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        add_test(NAME UserFontsTest COMMAND UserFontsTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        message(STATUS "    Test registered: UserFontsTest")
    endif()
endif()

# ===== FILE TIMES TEST =====
# CopyFileTimes (UltraCanvasFileTimes.h): a copy given the original's dates, a
# file and a folder, in a private temporary folder. Built from the core file
# plus this platform's backend - or the core file's std::filesystem fallback
# where there is none - so each CI row tests what its library ships.
message(STATUS "  Building FileTimesTest...")
set(_file_times_test_sources
    ${CMAKE_CURRENT_SOURCE_DIR}/FileTimesTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasFileTimes.cpp)
if(ULTRACANVAS_HAS_NATIVE_FILE_TIMES)
    if(WIN32)
        list(APPEND _file_times_test_sources
             ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsFileTimes.cpp)
    elseif(APPLE)
        list(APPEND _file_times_test_sources
             ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MacOS/UltraCanvasMacOSFileTimes.cpp)
    else()
        list(APPEND _file_times_test_sources
             ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxFileTimes.cpp)
    endif()
endif()
add_executable(FileTimesTest ${_file_times_test_sources})
target_include_directories(FileTimesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(FileTimesTest PRIVATE cxx_std_20)
if(ULTRACANVAS_HAS_NATIVE_FILE_TIMES)
    target_compile_definitions(FileTimesTest PRIVATE ULTRACANVAS_HAS_NATIVE_FILE_TIMES)
endif()
set_target_properties(FileTimesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FileTimesTest COMMAND FileTimesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FileTimesTest")

# ===== PORTABLE DEVICES TEST =====
# The platform-independent half of UltraCanvasPortableDevices - its path rules
# and what a build without a backend answers - from the core file alone, with
# no define, so every row runs the same checks. The Windows WPD backend needs
# a phone on a USB port and is not exercised in CI.
message(STATUS "  Building PortableDevicesTest...")
add_executable(PortableDevicesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/PortableDevicesTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasPortableDevices.cpp
)
target_include_directories(PortableDevicesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(PortableDevicesTest PRIVATE cxx_std_20)
# What a build without a backend answers goes through Tr; UltraLocalisation is
# UI-free.
target_link_libraries(PortableDevicesTest PRIVATE Threads::Threads UltraLocalisation)
set_target_properties(PortableDevicesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME PortableDevicesTest COMMAND PortableDevicesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: PortableDevicesTest")

# ===== NETWORK PLACES TEST =====
# The platform-independent half of UltraCanvasNetworkPlaces - which paths name
# a computer - from the core file alone, with no define, so every row runs the
# same checks. The Windows backend needs a network and is not exercised in CI.
message(STATUS "  Building NetworkPlacesTest...")
add_executable(NetworkPlacesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/NetworkPlacesTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasNetworkPlaces.cpp
)
target_include_directories(NetworkPlacesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(NetworkPlacesTest PRIVATE cxx_std_20)
set_target_properties(NetworkPlacesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME NetworkPlacesTest COMMAND NetworkPlacesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: NetworkPlacesTest")

# ===== VOLUME MONITOR TEST =====
# Same arrangement as the folder watcher above: UltraCanvasVolumeMonitor is
# built from its own sources, needs no display and does not link UltraCanvas.
# Mounting a filesystem needs privileges a test does not have, so the test
# checks the volume list and the monitor's lifetime rather than a real
# insertion - on the polling path as well as the native one.
message(STATUS "  Building VolumeMonitorTest...")

set(VOLUME_MONITOR_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/VolumeMonitorTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasVolumeMonitor.cpp
)
# macOS is deliberately left on the polling path HERE only: its backend is
# Objective-C++ and linking AppKit into a standalone test buys nothing the
# library build does not already cover. Everywhere else the backend source and
# the define are chosen together, because the core file emits its fallback
# definitions only when the define is absent.
set(VOLUME_MONITOR_NATIVE OFF)
if(ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR AND NOT APPLE)
    set(VOLUME_MONITOR_NATIVE ON)
    if(WIN32)
        list(APPEND VOLUME_MONITOR_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/MSWindows/UltraCanvasWindowsVolumeMonitor.cpp)
    else()
        list(APPEND VOLUME_MONITOR_SOURCES
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxVolumeMonitor.cpp)
    endif()
endif()

add_executable(VolumeMonitorTest ${VOLUME_MONITOR_SOURCES})
target_include_directories(VolumeMonitorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VolumeMonitorTest PRIVATE cxx_std_20)
if(VOLUME_MONITOR_NATIVE)
    target_compile_definitions(VolumeMonitorTest PRIVATE ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR)
endif()
target_link_libraries(VolumeMonitorTest PRIVATE Threads::Threads)
set_target_properties(VolumeMonitorTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VolumeMonitorTest COMMAND VolumeMonitorTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VolumeMonitorTest")

# ===== SPELL CHECKER TEST =====
# The spell service, tokenizer and Hunspell backend are framework-independent,
# so the test builds straight from the sources. The WASM backend stub supplies
# CreateNativeSpellCheckBackend(), which keeps the portable Hunspell path under
# test on every platform rather than whatever the host OS happens to provide.
message(STATUS "  Building SpellCheckerTest...")

add_executable(SpellCheckerTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpellCheckerTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasSpellChecker.cpp
    ${ULTRACANVAS_CORE_DIR}/SpellCheckSpacing.cpp
    ${ULTRACANVAS_CORE_DIR}/SpellCheckCommonWords.cpp
    ${ULTRACANVAS_CORE_DIR}/SpellCheckLanguageNames.cpp
    ${ULTRACANVAS_CORE_DIR}/SpellCheckBackendHunspell.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/WASM/UltraCanvasSpellCheckSupport.cpp
    # DetectPreferredLanguage asks UltraCanvasSystemLanguage.h; the Linux
    # backend answers from the POSIX variables alone, which is what the test
    # wants on every host.
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasSystemLanguage.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxSystemLanguage.cpp
)
target_include_directories(SpellCheckerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpellCheckerTest PRIVATE cxx_std_20)

find_package(Threads REQUIRED)
# The suggestion menu's labels go through Tr; UltraLocalisation is UI-free.
target_link_libraries(SpellCheckerTest PRIVATE Threads::Threads UltraLocalisation)

# HUNSPELL_FOUND is set in the UltraCanvas subdirectory scope, so it is not
# visible here - probe again rather than silently building the stub.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(HUNSPELL QUIET hunspell)
endif()

# Optional, exactly as in the framework build: without it the backend compiles
# to a stub, reports zero dictionaries, and the test skips those checks.
if(HUNSPELL_FOUND)
    target_compile_definitions(SpellCheckerTest PRIVATE ULTRACANVAS_HAS_HUNSPELL)
    target_include_directories(SpellCheckerTest PRIVATE ${HUNSPELL_INCLUDE_DIRS})
    target_link_directories(SpellCheckerTest PRIVATE ${HUNSPELL_LIBRARY_DIRS})
    target_link_libraries(SpellCheckerTest PRIVATE ${HUNSPELL_LIBRARIES})
endif()

set_target_properties(SpellCheckerTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpellCheckerTest COMMAND SpellCheckerTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpellCheckerTest")

# ===== TEXTAREA SPELL CHECK RUNTIME TEST =====
# Needs the real framework: the byte-offset to screen-rectangle mapping runs
# through live line layouts, scroll offsets and the gutter. Skips itself when
# no DISPLAY or no dictionary is present.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaSpellCheckTest...")
    add_executable(TextAreaSpellCheckTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaSpellCheckTest.cpp
    )
    target_include_directories(TextAreaSpellCheckTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaSpellCheckTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaSpellCheckTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaSpellCheckTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaSpellCheckTest COMMAND TextAreaSpellCheckTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaSpellCheckTest")
else()
    message(STATUS "  TextAreaSpellCheckTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXT INPUT SPELL CHECK RUNTIME TEST =====
# A one-line field: marks, the menu by mouse and key, words corrected as they
# are typed. Has a dictionary of its own; skips itself when there is no DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextInputSpellCheckTest...")
    add_executable(TextInputSpellCheckTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextInputSpellCheckTest.cpp
    )
    target_include_directories(TextInputSpellCheckTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextInputSpellCheckTest PRIVATE cxx_std_20)
    target_link_libraries(TextInputSpellCheckTest PRIVATE UltraCanvas)
    set_target_properties(TextInputSpellCheckTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextInputSpellCheckTest COMMAND TextInputSpellCheckTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextInputSpellCheckTest")
else()
    message(STATUS "  TextInputSpellCheckTest skipped (UltraCanvas target not present)")
endif()

# ===== RICH TEXT EDIT ELEMENT TEST =====
# UltraCanvasRichTextEdit against a real render context: block layout geometry,
# click-to-caret hit testing, drag selection, visual-line motion and typed
# input through real events. Needs the framework and a display; skips itself
# without one (runs headless under Xvfb).
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building RichTextEditElementTest...")
    add_executable(RichTextEditElementTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RichTextEditElementTest.cpp
    )
    target_include_directories(RichTextEditElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RichTextEditElementTest PRIVATE cxx_std_20)
    target_link_libraries(RichTextEditElementTest PRIVATE UltraCanvas)
    # The vector readers draw a metafile picture (a synthetic EMF of its own size).
    if(TARGET UltraCanvasVectorPlugin)
        target_link_libraries(RichTextEditElementTest PRIVATE UltraCanvasVectorPlugin)
        target_compile_definitions(RichTextEditElementTest PRIVATE RTE_TEST_HAS_VECTOR_PLUGIN=1)
    endif()
    set_target_properties(RichTextEditElementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RichTextEditElementTest COMMAND RichTextEditElementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RichTextEditElementTest")
else()
    message(STATUS "  RichTextEditElementTest skipped (UltraCanvas or charts not present)")
endif()

# ===== DOCUMENT RENDER PROBE =====
# Not a test: loads a word-processing document and writes what the rich text
# edit draws of it as a PDF, to compare with its own program's export.
if(TARGET UltraCanvas)
    add_executable(DocumentRenderProbe
        ${CMAKE_CURRENT_SOURCE_DIR}/DocumentRenderProbe.cpp
    )
    target_include_directories(DocumentRenderProbe PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DocumentRenderProbe PRIVATE cxx_std_20)
    target_link_libraries(DocumentRenderProbe PRIVATE UltraCanvas)
    # The vector readers draw a document's metafile pictures (a .doc's chart).
    if(TARGET UltraCanvasVectorPlugin)
        target_link_libraries(DocumentRenderProbe PRIVATE UltraCanvasVectorPlugin)
        target_compile_definitions(DocumentRenderProbe PRIVATE DOCUMENT_PROBE_HAS_VECTOR_PLUGIN=1)
    endif()
    set_target_properties(DocumentRenderProbe PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
endif()

# ===== AT-SPI BRIDGE TEST =====
# The Linux screen-reader bridge end to end: a libatspi client (as Orca uses
# it) finds AtspiBridgeTestApp on a private accessibility bus, reads its
# document through AT-SPI and checks the events it sends. Built when the
# libatspi headers are present; the test skips itself (77) without a display
# or at-spi2-core.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(ATSPI_CLIENT QUIET atspi-2 gobject-2.0)
    endif()
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(ATSPI_CLIENT_FOUND AND Python3_Interpreter_FOUND)
        message(STATUS "  Building AtspiBridgeTest...")
        add_executable(AtspiBridgeTestApp ${CMAKE_CURRENT_SOURCE_DIR}/AtspiBridgeTest/AtspiBridgeTestApp.cpp)
        target_include_directories(AtspiBridgeTestApp PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
        target_compile_features(AtspiBridgeTestApp PRIVATE cxx_std_20)
        target_link_libraries(AtspiBridgeTestApp PRIVATE UltraCanvas)
        add_executable(AtspiBridgeTestClient ${CMAKE_CURRENT_SOURCE_DIR}/AtspiBridgeTest/AtspiBridgeTestClient.c)
        target_include_directories(AtspiBridgeTestClient PRIVATE ${ATSPI_CLIENT_INCLUDE_DIRS})
        target_link_libraries(AtspiBridgeTestClient PRIVATE ${ATSPI_CLIENT_LINK_LIBRARIES})
        set_target_properties(AtspiBridgeTestApp AtspiBridgeTestClient PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        add_test(NAME AtspiBridgeTest
                 COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/AtspiBridgeTest/run_atspi_bridge_test.py
                         $<TARGET_FILE:AtspiBridgeTestApp> $<TARGET_FILE:AtspiBridgeTestClient>
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        set_tests_properties(AtspiBridgeTest PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
        message(STATUS "    Test registered: AtspiBridgeTest")
    else()
        message(STATUS "  AtspiBridgeTest skipped (needs the atspi-2 development package and Python 3)")
    endif()
endif()

# ===== TEXT INPUT UTF-8 TEST =====
# Caret movement, Backspace/Delete, hit testing, masking and the length limit of
# UltraCanvasTextInput all address the buffer by byte offset; this proves every
# one of those offsets lands on a character boundary, so a name like "Fröhling"
# never becomes invalid UTF-8. Drives the widget headless - no display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextInputUtf8Test...")
    add_executable(TextInputUtf8Test
        ${CMAKE_CURRENT_SOURCE_DIR}/TextInputUtf8Test.cpp
    )
    target_include_directories(TextInputUtf8Test PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextInputUtf8Test PRIVATE cxx_std_20)
    target_link_libraries(TextInputUtf8Test PRIVATE UltraCanvas)
    set_target_properties(TextInputUtf8Test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextInputUtf8Test COMMAND TextInputUtf8Test
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextInputUtf8Test")
else()
    message(STATUS "  TextInputUtf8Test skipped (UltraCanvas target not present)")
endif()

# ===== TEXT INPUT FONT TEST =====
# SetFontSize / SetStyle on a text field invalidate its layout and redraw it,
# headless, through a probe subclass.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextInputFontTest...")
    add_executable(TextInputFontTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextInputFontTest.cpp
    )
    target_include_directories(TextInputFontTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextInputFontTest PRIVATE cxx_std_20)
    target_link_libraries(TextInputFontTest PRIVATE UltraCanvas)
    set_target_properties(TextInputFontTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextInputFontTest COMMAND TextInputFontTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextInputFontTest")
else()
    message(STATUS "  TextInputFontTest skipped (UltraCanvas target not present)")
endif()

# ===== MENU AND TAB BEHAVIOUR TEST =====
# Menu items, the tabbed container's dropdown search and the text area's
# cursor setters do what their declarations say, headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building MenuAndTabBehaviourTest...")
    add_executable(MenuAndTabBehaviourTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MenuAndTabBehaviourTest.cpp
    )
    target_include_directories(MenuAndTabBehaviourTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MenuAndTabBehaviourTest PRIVATE cxx_std_20)
    target_link_libraries(MenuAndTabBehaviourTest PRIVATE UltraCanvas)
    set_target_properties(MenuAndTabBehaviourTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MenuAndTabBehaviourTest COMMAND MenuAndTabBehaviourTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MenuAndTabBehaviourTest")
else()
    message(STATUS "  MenuAndTabBehaviourTest skipped (UltraCanvas target not present)")
endif()

# ===== FONT CHANGE REPAINT TEST =====
# RefreshAfterFontChange() lays out and draws the whole window and its popups
# again (the system fonts arriving after a cold Windows start, a registered
# font), headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FontChangeRepaintTest...")
    add_executable(FontChangeRepaintTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FontChangeRepaintTest.cpp
    )
    target_include_directories(FontChangeRepaintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FontChangeRepaintTest PRIVATE cxx_std_20)
    target_link_libraries(FontChangeRepaintTest PRIVATE UltraCanvas)
    set_target_properties(FontChangeRepaintTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FontChangeRepaintTest COMMAND FontChangeRepaintTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontChangeRepaintTest")
else()
    message(STATUS "  FontChangeRepaintTest skipped (UltraCanvas target not present)")
endif()

# ===== PARTIAL REPAINT TEST =====
# What an element asks to have drawn again covers everything it draws, also at a
# fraction of a pixel: the frame of a change leaves the screen a frame of
# everything would, headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building PartialRepaintTest...")
    add_executable(PartialRepaintTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PartialRepaintTest.cpp
    )
    target_include_directories(PartialRepaintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PartialRepaintTest PRIVATE cxx_std_20)
    target_link_libraries(PartialRepaintTest PRIVATE UltraCanvas)
    set_target_properties(PartialRepaintTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PartialRepaintTest COMMAND PartialRepaintTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PartialRepaintTest")
else()
    message(STATUS "  PartialRepaintTest skipped (UltraCanvas target not present)")
endif()

# ===== FONT COVERAGE TEST =====
# CountCharactersWithoutFont(): the characters of a text no font covers,
# headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FontCoverageTest...")
    add_executable(FontCoverageTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FontCoverageTest.cpp
    )
    target_include_directories(FontCoverageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FontCoverageTest PRIVATE cxx_std_20)
    target_link_libraries(FontCoverageTest PRIVATE UltraCanvas)
    set_target_properties(FontCoverageTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FontCoverageTest COMMAND FontCoverageTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontCoverageTest")
else()
    message(STATUS "  FontCoverageTest skipped (UltraCanvas target not present)")
endif()

# ===== EMOJI SETTINGS TEST =====
# Defined in EmojiTests.cmake, which the top level also includes on its own
# (ULTRACANVAS_BUILD_EMOJI_TESTS) where BUILD_TESTS is off - the Windows row.
include(${CMAKE_CURRENT_SOURCE_DIR}/EmojiTests.cmake)

# ===== NEW DOCUMENT DIALOG LAYOUT TEST =====
# The new-document dialog's list names, "File name:" label and file preview
# are drawn on the rows and fields they belong to, headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building NewDocumentDialogLayoutTest...")
    add_executable(NewDocumentDialogLayoutTest
        ${CMAKE_CURRENT_SOURCE_DIR}/NewDocumentDialogLayoutTest.cpp
    )
    target_include_directories(NewDocumentDialogLayoutTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(NewDocumentDialogLayoutTest PRIVATE cxx_std_20)
    target_link_libraries(NewDocumentDialogLayoutTest PRIVATE UltraCanvas)
    set_target_properties(NewDocumentDialogLayoutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME NewDocumentDialogLayoutTest COMMAND NewDocumentDialogLayoutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: NewDocumentDialogLayoutTest")
else()
    message(STATUS "  NewDocumentDialogLayoutTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXT INPUT BEHAVIOUR TEST =====
# A text field's formatter, validation, input type and undo steps, headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextInputBehaviourTest...")
    add_executable(TextInputBehaviourTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextInputBehaviourTest.cpp
    )
    target_include_directories(TextInputBehaviourTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextInputBehaviourTest PRIVATE cxx_std_20)
    target_link_libraries(TextInputBehaviourTest PRIVATE UltraCanvas)
    set_target_properties(TextInputBehaviourTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextInputBehaviourTest COMMAND TextInputBehaviourTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextInputBehaviourTest")
else()
    message(STATUS "  TextInputBehaviourTest skipped (UltraCanvas target not present)")
endif()

# ===== CHART ELEMENT BEHAVIOUR TEST =====
# The basic chart elements: point radius, zoom and pan, the plot area after a
# resize, CSV headers, the bar baseline, the waterfall chart's loaders.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building ChartElementBehaviourTest...")
    add_executable(ChartElementBehaviourTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChartElementBehaviourTest.cpp
    )
    target_include_directories(ChartElementBehaviourTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ChartElementBehaviourTest PRIVATE cxx_std_20)
    target_link_libraries(ChartElementBehaviourTest PRIVATE UltraCanvas)
    set_target_properties(ChartElementBehaviourTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChartElementBehaviourTest COMMAND ChartElementBehaviourTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ChartElementBehaviourTest")
else()
    message(STATUS "  ChartElementBehaviourTest skipped (UltraCanvas or charts not present)")
endif()

# ===== ONE CHARACTER CENTRING TEST =====
# A centred one-character text ("+", "×", "‹") in the middle of a button, a
# label, a badge and a segment, by its ink; a button's word on its capitals.
# Measured from the drawn pixels.
if(TARGET UltraCanvas)
    add_executable(OneCharacterCentringTest
        ${CMAKE_CURRENT_SOURCE_DIR}/OneCharacterCentringTest.cpp
    )
    target_include_directories(OneCharacterCentringTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OneCharacterCentringTest PRIVATE cxx_std_20)
    target_link_libraries(OneCharacterCentringTest PRIVATE UltraCanvas)
    set_target_properties(OneCharacterCentringTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OneCharacterCentringTest COMMAND OneCharacterCentringTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OneCharacterCentringTest")
endif()

# ===== SPINNER GLYPH SIZE TEST =====
# The spinner's step arrows follow the text size (8 px at a 12-size text,
# 6 px at 9) and stay inside their buttons. Measured from the drawn pixels.
if(TARGET UltraCanvas)
    add_executable(SpinnerGlyphSizeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpinnerGlyphSizeTest.cpp
    )
    target_include_directories(SpinnerGlyphSizeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpinnerGlyphSizeTest PRIVATE cxx_std_20)
    target_link_libraries(SpinnerGlyphSizeTest PRIVATE UltraCanvas)
    set_target_properties(SpinnerGlyphSizeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpinnerGlyphSizeTest COMMAND SpinnerGlyphSizeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpinnerGlyphSizeTest")
endif()

# ===== SAVE SETTINGS LANGUAGE TEST =====
# Every caption, help text and choice of the built-in formats' save settings
# is in the English standard catalogue, so the settings dialog shows it in
# the reader's language.
if(TARGET UltraCanvas)
    add_executable(SaveSettingsLanguageTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SaveSettingsLanguageTest.cpp
    )
    target_include_directories(SaveSettingsLanguageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SaveSettingsLanguageTest PRIVATE cxx_std_20)
    target_link_libraries(SaveSettingsLanguageTest PRIVATE UltraCanvas)
    set_target_properties(SaveSettingsLanguageTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SaveSettingsLanguageTest COMMAND SaveSettingsLanguageTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SaveSettingsLanguageTest")
endif()

# ===== SEGMENTED ICON ABOVE TEST =====
# SegmentedControlStyle::iconAbove: a segment's icon over its caption, each
# centred across the segment, the two in the middle of its height; beside
# the caption without it. Measured from the drawn pixels.
if(TARGET UltraCanvas)
    add_executable(SegmentedIconAboveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SegmentedIconAboveTest.cpp
    )
    target_include_directories(SegmentedIconAboveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SegmentedIconAboveTest PRIVATE cxx_std_20)
    target_link_libraries(SegmentedIconAboveTest PRIVATE UltraCanvas)
    set_target_properties(SegmentedIconAboveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SegmentedIconAboveTest COMMAND SegmentedIconAboveTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SegmentedIconAboveTest")
endif()

# ===== TIMELINE DIAGRAM WAVE TEST =====
# The timeline diagram's Wave design: rings that chain into one wave, text
# clear of the rings and of each other at every axis angle, colours, clicks.
if(TARGET UltraCanvas)
    add_executable(TimelineDiagramWaveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TimelineDiagramWaveTest.cpp
    )
    target_include_directories(TimelineDiagramWaveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TimelineDiagramWaveTest PRIVATE cxx_std_20)
    target_link_libraries(TimelineDiagramWaveTest PRIVATE UltraCanvas)
    set_target_properties(TimelineDiagramWaveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TimelineDiagramWaveTest COMMAND TimelineDiagramWaveTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TimelineDiagramWaveTest")
endif()

# ===== GAUGE LINEAR MODES TEST =====
# The gauge's six bar modes: inside their box at every size and orientation,
# the bar drawn where there is room, the value following a changed range.
if(TARGET UltraCanvas)
    add_executable(GaugeLinearModesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/GaugeLinearModesTest.cpp
    )
    target_include_directories(GaugeLinearModesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(GaugeLinearModesTest PRIVATE cxx_std_20)
    target_link_libraries(GaugeLinearModesTest PRIVATE UltraCanvas)
    set_target_properties(GaugeLinearModesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME GaugeLinearModesTest COMMAND GaugeLinearModesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: GaugeLinearModesTest")
endif()

# ===== IMAGE AND RADIO BEHAVIOUR TEST =====
# The image element's error and tint, and radio groups that free their
# buttons, headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageAndRadioBehaviourTest...")
    add_executable(ImageAndRadioBehaviourTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageAndRadioBehaviourTest.cpp
    )
    target_include_directories(ImageAndRadioBehaviourTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageAndRadioBehaviourTest PRIVATE cxx_std_20)
    target_link_libraries(ImageAndRadioBehaviourTest PRIVATE UltraCanvas)
    set_target_properties(ImageAndRadioBehaviourTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageAndRadioBehaviourTest COMMAND ImageAndRadioBehaviourTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageAndRadioBehaviourTest")
else()
    message(STATUS "  ImageAndRadioBehaviourTest skipped (UltraCanvas target not present)")
endif()

# ===== PUBLIC HEADERS: NO UNUSED PARAMETERS =====
# An inline body in a public header is compiled into every file that
# includes it, so a parameter it leaves unused warns in every build that
# turns on -Wextra (the Models plugin, the tests, Texter, AnchorPoint): 48
# such warnings from 17 headers before they were marked (void). This target
# includes the framework's public headers and is compiled with
# -Werror=unused-parameter, so a new one fails the build here instead of
# warning everywhere. The check happens at compile time; the registered test
# only runs the empty program.
#
# Left out are the optional subsystems whose headers need a library a build
# may not have (UltraNet and UltraVault need curl, PixelFX needs libvips,
# the LaTeX backend MicroTeX; the databases, the IO devices, the network
# monitor and the messaging and window-server clients are optional too):
# they are compiled where their own targets are. The GL surface headers
# stop with #error unless ULTRACANVAS_ENABLE_GL is on, so they are in only
# then. GCC and Clang only, which is every CI leg - Linux and macOS
# natively, Windows through MSYS2's clang - since MSVC has no
# -Wunused-parameter. One file includes them all, in sorted order: the
# library's own sources include them in every order already, and the
# Win32 names <windows.h> would rename are kept out of our APIs by
# scripts/check_platform_names.py, so the order needs no care.
if(TARGET UltraCanvas AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    set(_ucHeaderGlobs
        ${ULTRACANVAS_INCLUDE_DIR}/*.h
        ${ULTRACANVAS_INCLUDE_DIR}/CSSLayout/*.h
        ${ULTRACANVAS_INCLUDE_DIR}/HTMLReader/*.h
        ${ULTRACANVAS_INCLUDE_DIR}/DataFormats/*.h)
    if(ULTRACANVAS_ENABLE_CHARTS)
        list(APPEND _ucHeaderGlobs
            ${ULTRACANVAS_INCLUDE_DIR}/Plugins/Charts/*.h
            ${ULTRACANVAS_INCLUDE_DIR}/Plugins/Charts/Engine/*.h
            ${ULTRACANVAS_INCLUDE_DIR}/Plugins/Diagrams/*.h)
    endif()
    file(GLOB _ucPublicHeaders RELATIVE ${ULTRACANVAS_INCLUDE_DIR} CONFIGURE_DEPENDS ${_ucHeaderGlobs})
    if(NOT ULTRACANVAS_ENABLE_GL)
        list(REMOVE_ITEM _ucPublicHeaders
            UltraCanvasGLSurface.h
            Plugins/Charts/UltraCanvasContourSurfaceGL.h)
    endif()
    list(SORT _ucPublicHeaders)
    set(_ucHeadersSource "// Generated by Tests/CMakeLists.txt: every public header the\n// unused-parameter check covers. Do not edit.\n")
    foreach(_ucHeader IN LISTS _ucPublicHeaders)
        string(APPEND _ucHeadersSource "#include \"${_ucHeader}\"\n")
    endforeach()
    string(APPEND _ucHeadersSource "int main() { return 0; }\n")
    # file(GENERATE) rewrites the file only when its content changes, so a
    # reconfigure does not rebuild the check for nothing.
    file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/PublicHeadersUnusedParamTest.cpp
         CONTENT "${_ucHeadersSource}")
    list(LENGTH _ucPublicHeaders _ucHeaderCount)
    message(STATUS "  Building PublicHeadersUnusedParamTest (${_ucHeaderCount} headers)...")
    add_executable(PublicHeadersUnusedParamTest ${CMAKE_CURRENT_BINARY_DIR}/PublicHeadersUnusedParamTest.cpp)
    target_include_directories(PublicHeadersUnusedParamTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PublicHeadersUnusedParamTest PRIVATE cxx_std_20)
    target_compile_options(PublicHeadersUnusedParamTest PRIVATE -Wunused-parameter -Werror=unused-parameter)
    target_link_libraries(PublicHeadersUnusedParamTest PRIVATE UltraCanvas)
    set_target_properties(PublicHeadersUnusedParamTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PublicHeadersUnusedParamTest COMMAND PublicHeadersUnusedParamTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PublicHeadersUnusedParamTest")
else()
    message(STATUS "  PublicHeadersUnusedParamTest skipped (needs the UltraCanvas target and GCC or Clang)")
endif()

# ===== TEXT INPUT ACCESSIBILITY TEST =====
# A text field tells assistive technology it is one, and a password field that
# its content is a secret (UI Automation IsPassword, AT-SPI password text).
# Headless - no display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextInputAccessibilityTest...")
    add_executable(TextInputAccessibilityTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextInputAccessibilityTest.cpp
    )
    target_include_directories(TextInputAccessibilityTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextInputAccessibilityTest PRIVATE cxx_std_20)
    target_link_libraries(TextInputAccessibilityTest PRIVATE UltraCanvas)
    set_target_properties(TextInputAccessibilityTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextInputAccessibilityTest COMMAND TextInputAccessibilityTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextInputAccessibilityTest")
else()
    message(STATUS "  TextInputAccessibilityTest skipped (UltraCanvas target not present)")
endif()

# ===== WIDGET ACCESSIBILITY TEST =====
# What the common widgets tell screen readers: role, name, description,
# checked state, value range, value text and default action, and that changes
# are announced. Headless - no display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building WidgetAccessibilityTest...")
    add_executable(WidgetAccessibilityTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WidgetAccessibilityTest.cpp
    )
    target_include_directories(WidgetAccessibilityTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WidgetAccessibilityTest PRIVATE cxx_std_20)
    target_link_libraries(WidgetAccessibilityTest PRIVATE UltraCanvas)
    set_target_properties(WidgetAccessibilityTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WidgetAccessibilityTest COMMAND WidgetAccessibilityTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WidgetAccessibilityTest")
else()
    message(STATUS "  WidgetAccessibilityTest skipped (UltraCanvas target not present)")
endif()

# ===== SLIDER DESIGNS TEST =====
# The slider's tick positions and labels, named stops, the double-click reset,
# and the relative drag of a knob and a ruler. Headless - no display needed.
if(TARGET UltraCanvas)
    add_executable(SliderDesignsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SliderDesignsTest.cpp
    )
    target_include_directories(SliderDesignsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SliderDesignsTest PRIVATE cxx_std_20)
    target_link_libraries(SliderDesignsTest PRIVATE UltraCanvas)
    set_target_properties(SliderDesignsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SliderDesignsTest COMMAND SliderDesignsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SliderDesignsTest")
endif()

# ===== CLIPBOARD HISTORY TEST =====
# The clipboard history the desktop shows is newest first, and never records
# content marked secret - a password copied from UltraPassword, or another
# program's copy carrying its platform's marker. Headless: a fake backend
# stands in for the platform clipboard.
if(TARGET UltraCanvas)
    message(STATUS "  Building ClipboardHistoryTest...")
    add_executable(ClipboardHistoryTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ClipboardHistoryTest.cpp
    )
    target_include_directories(ClipboardHistoryTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ClipboardHistoryTest PRIVATE cxx_std_20)
    target_link_libraries(ClipboardHistoryTest PRIVATE UltraCanvas)
    set_target_properties(ClipboardHistoryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ClipboardHistoryTest COMMAND ClipboardHistoryTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ClipboardHistoryTest")
else()
    message(STATUS "  ClipboardHistoryTest skipped (UltraCanvas target not present)")
endif()

# ===== CLIPBOARD HISTORY STORE TEST =====
# The persistent history UltraDesktop and UltraClipboard share: kinds, the
# encrypted store, search, pin/remove/undo/edit, limits, two instances on one
# folder, the recorder lease, and the recorder against a fake clipboard.
# Headless, in a temporary folder.
if(TARGET UltraClipboardHistory)
    message(STATUS "  Building ClipboardHistoryStoreTest...")
    add_executable(ClipboardHistoryStoreTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ClipboardHistoryStoreTest.cpp
    )
    target_include_directories(ClipboardHistoryStoreTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ClipboardHistoryStoreTest PRIVATE cxx_std_20)
    target_link_libraries(ClipboardHistoryStoreTest PRIVATE UltraClipboardHistory)
    set_target_properties(ClipboardHistoryStoreTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ClipboardHistoryStoreTest COMMAND ClipboardHistoryStoreTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ClipboardHistoryStoreTest")
else()
    message(STATUS "  ClipboardHistoryStoreTest skipped (UltraClipboardHistory not built)")
endif()

# ===== KANBAN FILE DROP TEST =====
# Files dropped onto UltraCanvasKanbanBoardElement reach onFilesDropped with
# the column under the pointer (and pass on without it), BeginColumnRename,
# and UltraDesktop's settings keeping its Sticker board. Offscreen, headless.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building KanbanFileDropTest...")
    add_executable(KanbanFileDropTest
        ${CMAKE_CURRENT_SOURCE_DIR}/KanbanFileDropTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(KanbanFileDropTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(KanbanFileDropTest PRIVATE cxx_std_20)
    target_link_libraries(KanbanFileDropTest PRIVATE UltraCanvas)
    set_target_properties(KanbanFileDropTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME KanbanFileDropTest COMMAND KanbanFileDropTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: KanbanFileDropTest")
else()
    message(STATUS "  KanbanFileDropTest skipped (UltraCanvas or charts not present)")
endif()

# ===== ULTRADESKTOP CARD CONTENT TEST =====
# What a paste brings to the Sticker board: the clipboard read into files, a
# text or a picture, a text split into a note, the files the board keeps for
# itself. Headless, over a clipboard of its own.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopCardContentTest...")
    add_executable(UltraDesktopCardContentTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopCardContentTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopCardContent.cpp
    )
    target_include_directories(UltraDesktopCardContentTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopCardContentTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopCardContentTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopCardContentTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopCardContentTest COMMAND UltraDesktopCardContentTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopCardContentTest")
else()
    message(STATUS "  UltraDesktopCardContentTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRADESKTOP APPLICATION MEMORY TEST =====
# The order of the Task Manager's Memory page: by name, processes or memory,
# either way round. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopApplicationMemoryTest...")
    add_executable(UltraDesktopApplicationMemoryTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopApplicationMemoryTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopApplicationMemory.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSystemReading.cpp
    )
    target_include_directories(UltraDesktopApplicationMemoryTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopApplicationMemoryTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopApplicationMemoryTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopApplicationMemoryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopApplicationMemoryTest COMMAND UltraDesktopApplicationMemoryTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopApplicationMemoryTest")
else()
    message(STATUS "  UltraDesktopApplicationMemoryTest skipped (UltraCanvas target not present)")
endif()

# ===== EMBEDDED WINDOW MANAGER TEST =====
# The in-program window manager (Android's desktop mode, MobilePC):
# placement, stacking bands, focus, title bars kept with their windows,
# maximize into the work area, pointer routing with the button grab, moving
# and resizing, damage, and the composited pixels. Needs no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building EmbeddedWindowManagerTest...")
    add_executable(EmbeddedWindowManagerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EmbeddedWindowManagerTest.cpp
    )
    target_include_directories(EmbeddedWindowManagerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EmbeddedWindowManagerTest PRIVATE cxx_std_20)
    target_link_libraries(EmbeddedWindowManagerTest PRIVATE UltraCanvas)
    set_target_properties(EmbeddedWindowManagerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EmbeddedWindowManagerTest COMMAND EmbeddedWindowManagerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EmbeddedWindowManagerTest")
else()
    message(STATUS "  EmbeddedWindowManagerTest skipped (UltraCanvas target not present)")
endif()

# ===== EMBEDDED WINDOW FRAME TEST =====
# The embedded window manager's title bar (UltraCanvasEmbeddedWindowFrame):
# its minimize, maximize and close buttons click - every press on one was
# taken for a press on the title, so MobilePC's windows moved instead of
# closing - and only the title moves the window or maximizes it on a double
# click. Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building EmbeddedWindowFrameTest...")
    add_executable(EmbeddedWindowFrameTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EmbeddedWindowFrameTest.cpp
    )
    target_include_directories(EmbeddedWindowFrameTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EmbeddedWindowFrameTest PRIVATE cxx_std_20)
    target_link_libraries(EmbeddedWindowFrameTest PRIVATE UltraCanvas)
    set_target_properties(EmbeddedWindowFrameTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EmbeddedWindowFrameTest COMMAND EmbeddedWindowFrameTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EmbeddedWindowFrameTest")
else()
    message(STATUS "  EmbeddedWindowFrameTest skipped (UltraCanvas target not present)")
endif()

# ===== WINDOW PLACEMENT TEST =====
# A window opened from another opens over it, on its monitor: Create()
# centres a window made with a parentWindow and no position on that parent,
# a position given is kept, and CenterOnActiveWindow() centres over the
# active window and leaves the first window alone. The MediaViewer's Curves
# window opened on the primary monitor while the viewer was on the second.
# Opens windows, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building WindowPlacementTest...")
    add_executable(WindowPlacementTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WindowPlacementTest.cpp
    )
    target_include_directories(WindowPlacementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WindowPlacementTest PRIVATE cxx_std_20)
    target_link_libraries(WindowPlacementTest PRIVATE UltraCanvas)
    set_target_properties(WindowPlacementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WindowPlacementTest COMMAND WindowPlacementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WindowPlacementTest")
else()
    message(STATUS "  WindowPlacementTest skipped (UltraCanvas target not present)")
endif()

# ===== SCREEN WINDOW STACK TEST =====
# UltraCanvasScreenWindowStack (header-only): which of a phone's windows has
# the screen and the input - the stack the Android and iOS backends keep.
# Needs no display and no library.
message(STATUS "  Building ScreenWindowStackTest...")
add_executable(ScreenWindowStackTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ScreenWindowStackTest.cpp
)
target_include_directories(ScreenWindowStackTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ScreenWindowStackTest PRIVATE cxx_std_20)
set_target_properties(ScreenWindowStackTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ScreenWindowStackTest COMMAND ScreenWindowStackTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ScreenWindowStackTest")

# ===== HOSTED APPS TEST =====
# Applications hosted inside their program (UltraCanvasHostedApps): the
# registry, the shortcut paths, and LaunchProgram starting the application that
# stands in for a program's name (MobilePC's UltraFiler) with its arguments.
# Needs no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building HostedAppsTest...")
    add_executable(HostedAppsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/HostedAppsTest.cpp
    )
    target_include_directories(HostedAppsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(HostedAppsTest PRIVATE cxx_std_20)
    target_link_libraries(HostedAppsTest PRIVATE UltraCanvas)
    set_target_properties(HostedAppsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HostedAppsTest COMMAND HostedAppsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: HostedAppsTest")
else()
    message(STATUS "  HostedAppsTest skipped (UltraCanvas target not present)")
endif()

# ===== LAUNCHER COUNTS TEST =====
# The numbers programs put on their icons, on a real session bus:
# UltraCanvasLauncherCounts (what UltraDesktop's taskbar hears) and
# SetBadgeCount's signal (LinuxLauncherEntry::SetCount) - arriving, found by
# class and StartupWMClass=, partial updates, a program leaving the bus, and
# Stop joining with no callback after it. Built from the one source file
# with GIO, no UltraCanvas library; ctest runs it under dbus-run-session, so
# the bus is a private one. Linux and the BSDs only.
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LAUNCHER_COUNTS_GIO QUIET gio-2.0)
    endif()
    if(LAUNCHER_COUNTS_GIO_FOUND)
        message(STATUS "  Building LauncherCountsTest...")
        add_executable(LauncherCountsTest
            ${CMAKE_CURRENT_SOURCE_DIR}/LauncherCountsTest.cpp
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxLauncherEntry.cpp
        )
        target_include_directories(LauncherCountsTest PRIVATE
            ${ULTRACANVAS_INCLUDE_DIR}
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux
            ${LAUNCHER_COUNTS_GIO_INCLUDE_DIRS})
        target_compile_features(LauncherCountsTest PRIVATE cxx_std_20)
        find_package(Threads REQUIRED)
        target_link_directories(LauncherCountsTest PRIVATE ${LAUNCHER_COUNTS_GIO_LIBRARY_DIRS})
        target_link_libraries(LauncherCountsTest PRIVATE ${LAUNCHER_COUNTS_GIO_LIBRARIES} Threads::Threads)
        set_target_properties(LauncherCountsTest PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        )
        # A private bus of its own; without dbus-run-session the test needs
        # the session's and says SKIP when there is none.
        find_program(DBUS_RUN_SESSION_PROGRAM dbus-run-session)
        if(DBUS_RUN_SESSION_PROGRAM)
            add_test(NAME LauncherCountsTest
                     COMMAND ${DBUS_RUN_SESSION_PROGRAM} -- $<TARGET_FILE:LauncherCountsTest>
                     WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
            set_tests_properties(LauncherCountsTest PROPERTIES
                ENVIRONMENT "ULTRACANVAS_TEST_DBUS_REQUIRED=1" TIMEOUT 60)
        else()
            add_test(NAME LauncherCountsTest COMMAND LauncherCountsTest
                     WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
            set_tests_properties(LauncherCountsTest PROPERTIES TIMEOUT 60)
        endif()
        message(STATUS "    Test registered: LauncherCountsTest")
    else()
        message(STATUS "  LauncherCountsTest skipped (gio-2.0 not found)")
    endif()
endif()

# ===== ULTRADESKTOP APP CATEGORIES TEST =====
# Where UltraDesktop's Apps window puts an application: freedesktop
# Categories=, Windows shortcuts by name and folder (English and German), the
# Games kinds, the split above the threshold, Recent from the history; and the
# history, view and threshold kept across a save of the desktop's settings;
# a program's number on its taskbar button (UltraDesktopProgramNumbers).
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopAppCategoriesTest...")
    add_executable(UltraDesktopAppCategoriesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopAppCategoriesTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppCatalogue.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppCategories.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopProgramNumbers.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(UltraDesktopAppCategoriesTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopAppCategoriesTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopAppCategoriesTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopAppCategoriesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopAppCategoriesTest COMMAND UltraDesktopAppCategoriesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopAppCategoriesTest")
else()
    message(STATUS "  UltraDesktopAppCategoriesTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRADESKTOP DOCK TEST =====
# UltraDesktop's dock in its window of its own: the height the windows leave
# it, its icons and their names under the pointer, lying down for a window,
# hiding and coming back, more applications than fit, and the taskbar that
# hides. Skips without a display, and fails there with
# ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (build.yml).
if(TARGET UltraCanvas AND (WIN32 OR (UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)))
    message(STATUS "  Building UltraDesktopDockTest...")
    add_executable(UltraDesktopDockTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopDockTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopDock.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEdgeBar.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopHidingBar.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(UltraDesktopDockTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopDockTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopDockTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopDockTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopDockTest COMMAND UltraDesktopDockTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopDockTest")
else()
    message(STATUS "  UltraDesktopDockTest skipped (UltraCanvas target not present, or neither a Linux desktop nor Windows)")
endif()

# ===== KEY SHORTCUT TEST =====
# Key combinations as text and from key events (KeyShortcut), the field that
# takes one by its being pressed (UltraCanvasShortcutInput, no window), and
# UltraDesktop's shortcuts: what they come with, chosen, across a save, taken
# twice, and let go while UOS-Settings asks for a new one.
if(TARGET UltraCanvas)
    message(STATUS "  Building KeyShortcutTest...")
    add_executable(KeyShortcutTest
        ${CMAKE_CURRENT_SOURCE_DIR}/KeyShortcutTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(KeyShortcutTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(KeyShortcutTest PRIVATE cxx_std_20)
    target_link_libraries(KeyShortcutTest PRIVATE UltraCanvas)
    set_target_properties(KeyShortcutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME KeyShortcutTest COMMAND KeyShortcutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: KeyShortcutTest")
else()
    message(STATUS "  KeyShortcutTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRADESKTOP WIDGET FEEDS TEST =====
# What the desktop's widgets read, with no network: Open-Meteo's forecast and
# place search, RSS 2.0 / RSS 1.0 / Atom feeds through the HTMLReader parser,
# Yahoo Finance's chart answer, the symbols a person types and the stock
# indexes' closes with their days; the request addresses in a comma-decimal
# locale; the widget settings across a save;
# Open-Meteo's air quality answer, the system monitor's readings and what the memory is used for;
# the news feeds the board offers. ctest runs it with no network; by hand,
# `UltraDesktopWidgetFeedsTest --check-sources [text]` reads those feeds from their publishers.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopWidgetFeedsTest...")
    add_executable(UltraDesktopWidgetFeedsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopWidgetFeedsTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopCurrencies.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopCountries.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEarthArchive.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopNewsSources.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEarthTiles.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSystemReading.cpp
    )
    target_include_directories(UltraDesktopWidgetFeedsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopWidgetFeedsTest PRIVATE cxx_std_20)
    # UltraClipboardHistory: the folding the countries are ordered by.
    target_link_libraries(UltraDesktopWidgetFeedsTest PRIVATE UltraClipboardHistory UltraCanvas)
    if(TARGET UltraNet)
        target_link_libraries(UltraDesktopWidgetFeedsTest PRIVATE UltraNet)
        target_compile_definitions(UltraDesktopWidgetFeedsTest PRIVATE ULTRADESKTOP_HAVE_NET=1)
    endif()
    set_target_properties(UltraDesktopWidgetFeedsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopWidgetFeedsTest COMMAND UltraDesktopWidgetFeedsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopWidgetFeedsTest")
else()
    message(STATUS "  UltraDesktopWidgetFeedsTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRADESKTOP EARTH MOVIE TEST =====
# The Earth card's kept pictures as a video file, made by VideoFX and read back
# by it. By hand, `UltraDesktopEarthMovieTest --movie <collection> <view> <file>`
# makes one of a real collection.
if(TARGET UltraCanvas AND TARGET VideoFXUltraCanvasFormats)
    message(STATUS "  Building UltraDesktopEarthMovieTest...")
    add_executable(UltraDesktopEarthMovieTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopEarthMovieTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopCurrencies.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEarthArchive.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEarthMovie.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopPanelTheme.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopEarthTiles.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopWidgetViews.cpp
    )
    target_include_directories(UltraDesktopEarthMovieTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopEarthMovieTest PRIVATE cxx_std_20)
    target_compile_definitions(UltraDesktopEarthMovieTest PRIVATE ULTRADESKTOP_HAVE_VIDEOFX=1)
    target_link_libraries(UltraDesktopEarthMovieTest PRIVATE VideoFXUltraCanvasFormats UltraCanvas VideoFX::VideoFX)
    # Beside VideoFX's DLL, so Windows finds it.
    set_target_properties(UltraDesktopEarthMovieTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${VIDEOFX_RUNTIME_DIR})
    add_test(NAME UltraDesktopEarthMovieTest COMMAND UltraDesktopEarthMovieTest
             WORKING_DIRECTORY ${VIDEOFX_RUNTIME_DIR})
    message(STATUS "    Test registered: UltraDesktopEarthMovieTest")
endif()

# ===== ULTRADESKTOP RADIO TEST =====
# The widget board's radio with no internet and no sound card: Radio Browser's
# answer, playlists, the titles between the sound, and the player against a
# station on this machine. By hand, `UltraDesktopRadioTest --check-radio DE`
# asks the directory for a country's stations and plays the first of them.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_AUDIO)
    message(STATUS "  Building UltraDesktopRadioTest...")
    add_executable(UltraDesktopRadioTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopRadioTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopRadio.cpp
    )
    target_include_directories(UltraDesktopRadioTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopRadioTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopRadioTest PRIVATE UltraCanvas)
    if(TARGET UltraNet)
        target_link_libraries(UltraDesktopRadioTest PRIVATE UltraNet)
        target_compile_definitions(UltraDesktopRadioTest PRIVATE ULTRADESKTOP_HAVE_NET=1)
    endif()
    set_target_properties(UltraDesktopRadioTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopRadioTest COMMAND UltraDesktopRadioTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopRadioTest")
endif()

# ===== ULTRA OS NEWS ADMIN CLIENT TEST =====
# ULTRA OS News Admin's client against the news service's answers, with no
# network, and the times its editor shows and sends.
if(TARGET UltraNewsAdminCore)
    message(STATUS "  Building UltraNewsAdminClientTest...")
    add_executable(UltraNewsAdminClientTest ${CMAKE_CURRENT_SOURCE_DIR}/UltraNewsAdminClientTest.cpp)
    target_include_directories(UltraNewsAdminClientTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraNewsAdminClientTest PRIVATE cxx_std_20)
    target_link_libraries(UltraNewsAdminClientTest PRIVATE UltraNewsAdminCore)
    set_target_properties(UltraNewsAdminClientTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME UltraNewsAdminClientTest COMMAND UltraNewsAdminClientTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraNewsAdminClientTest")
else()
    message(STATUS "  UltraNewsAdminClientTest skipped (UltraNewsAdminCore target not present)")
endif()

# ===== ULTRACLOUD ADMIN CLIENT TEST =====
# UltraCloud Admin's client against the store's answers, with no network: the
# figures of a range, the hosters' prices, the ranges and the numbers typed.
if(TARGET UltraCloudAdminCore)
    message(STATUS "  Building UltraCloudAdminClientTest...")
    add_executable(UltraCloudAdminClientTest ${CMAKE_CURRENT_SOURCE_DIR}/UltraCloudAdminClientTest.cpp)
    target_include_directories(UltraCloudAdminClientTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraCloudAdminClientTest PRIVATE cxx_std_20)
    target_link_libraries(UltraCloudAdminClientTest PRIVATE UltraCloudAdminCore)
    set_target_properties(UltraCloudAdminClientTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME UltraCloudAdminClientTest COMMAND UltraCloudAdminClientTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraCloudAdminClientTest")
else()
    message(STATUS "  UltraCloudAdminClientTest skipped (UltraCloudAdminCore target not present)")
endif()

# ===== ULTRADESKTOP APPS WINDOW TEST =====
# The Apps window keeps the user's place when its page is built again - on
# every keystroke in the filter box, every new list of applications, every
# application moved: the place scrolled to in the cards - and that it shows a
# card per category, opens centred and clear of the screen's edges, as high
# as its cards need. Opens a real window, so it
# runs under Xvfb and skips itself without a display (CI's virtual-display
# step sets ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where a skip fails instead).
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopAppStarterTest...")
    add_executable(UltraDesktopAppStarterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopAppStarterTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppProperties.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppStarter.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppCatalogue.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopAppCategories.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(UltraDesktopAppStarterTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopAppStarterTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopAppStarterTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopAppStarterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopAppStarterTest COMMAND UltraDesktopAppStarterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopAppStarterTest")
else()
    message(STATUS "  UltraDesktopAppStarterTest skipped (UltraCanvas target not present)")
endif()

# ===== UTF-8 FIND ALL TEST =====
# utf8_find_all returns the same matches as a utf8_find loop, in one pass: the
# loop was quadratic and hung UltraTexter's search bar on a large file.
if(TARGET UltraCanvas)
    message(STATUS "  Building Utf8FindAllTest...")
    add_executable(Utf8FindAllTest
        ${CMAKE_CURRENT_SOURCE_DIR}/Utf8FindAllTest.cpp
    )
    target_include_directories(Utf8FindAllTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(Utf8FindAllTest PRIVATE cxx_std_20)
    target_link_libraries(Utf8FindAllTest PRIVATE UltraCanvas)
    set_target_properties(Utf8FindAllTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME Utf8FindAllTest COMMAND Utf8FindAllTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: Utf8FindAllTest")
else()
    message(STATUS "  Utf8FindAllTest skipped (UltraCanvas target not present)")
endif()

# ===== LABEL SELECTION TEST =====
# Selectable labels and a selection shared by several labels: press, drag,
# release on text and on links, what is copied, and labels nobody made
# selectable left as they were. Needs the real framework (the text layout).
# Skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building LabelSelectionTest...")
    add_executable(LabelSelectionTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LabelSelectionTest.cpp
    )
    target_include_directories(LabelSelectionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(LabelSelectionTest PRIVATE cxx_std_20)
    target_link_libraries(LabelSelectionTest PRIVATE UltraCanvas)
    set_target_properties(LabelSelectionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME LabelSelectionTest COMMAND LabelSelectionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LabelSelectionTest")
else()
    message(STATUS "  LabelSelectionTest skipped (UltraCanvas target not present)")
endif()

# ===== ELEMENT IDENTIFIER TEST =====
# One string is an element's identifier: UltraCanvasLabel(id), CreateLabel(id)
# and LabelBuilder(id) name the label and leave its text empty (the label's
# one string was its text until 2026-11), and words handed to a one-string
# element are reported on debugOutput. Constructs elements only: no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building ElementIdentifierTest...")
    add_executable(ElementIdentifierTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ElementIdentifierTest.cpp
    )
    target_include_directories(ElementIdentifierTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ElementIdentifierTest PRIVATE cxx_std_20)
    target_link_libraries(ElementIdentifierTest PRIVATE UltraCanvas)
    set_target_properties(ElementIdentifierTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ElementIdentifierTest COMMAND ElementIdentifierTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ElementIdentifierTest")
else()
    message(STATUS "  ElementIdentifierTest skipped (UltraCanvas target not present)")
endif()

# ===== LABEL NATURAL TEXT WIDTH TEST =====
# UltraCanvasLabel::GetNaturalTextWidth: the text measured rather than its box,
# in step with the label's own hit test, unchanged by padding, 0 when empty or
# outside a window. Needs the real framework (the text layout). Skips itself
# without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building LabelNaturalTextWidthTest...")
    add_executable(LabelNaturalTextWidthTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LabelNaturalTextWidthTest.cpp
    )
    target_include_directories(LabelNaturalTextWidthTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(LabelNaturalTextWidthTest PRIVATE cxx_std_20)
    target_link_libraries(LabelNaturalTextWidthTest PRIVATE UltraCanvas)
    set_target_properties(LabelNaturalTextWidthTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME LabelNaturalTextWidthTest COMMAND LabelNaturalTextWidthTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LabelNaturalTextWidthTest")
else()
    message(STATUS "  LabelNaturalTextWidthTest skipped (UltraCanvas target not present)")
endif()

# ===== CARET STACKING ORDER TEST =====
# Where the shared caret lands in the window's compositing order: under a menu
# opened over it, back on top once the menu closes. Needs the real framework -
# it reads the composited window pixels back. Skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building CaretStackingTest...")
    add_executable(CaretStackingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CaretStackingTest.cpp
    )
    target_include_directories(CaretStackingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CaretStackingTest PRIVATE cxx_std_20)
    target_link_libraries(CaretStackingTest PRIVATE UltraCanvas)
    set_target_properties(CaretStackingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CaretStackingTest COMMAND CaretStackingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CaretStackingTest")
else()
    message(STATUS "  CaretStackingTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLTIP OWN WINDOW TEST =====
# The tooltip in a window of its own: above a window that covers the one it
# belongs to (as an application's window covers the desktop's bars), outside
# that window where there is room, the pointer passing through it, and closed
# with that window. Reads the X server's stacking order and the screen's
# pixels, so X11 only. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building TooltipOwnWindowTest...")
    add_executable(TooltipOwnWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TooltipOwnWindowTest.cpp
    )
    target_include_directories(TooltipOwnWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TooltipOwnWindowTest PRIVATE cxx_std_20)
    target_link_libraries(TooltipOwnWindowTest PRIVATE UltraCanvas)
    set_target_properties(TooltipOwnWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TooltipOwnWindowTest COMMAND TooltipOwnWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TooltipOwnWindowTest")
else()
    message(STATUS "  TooltipOwnWindowTest skipped (UltraCanvas target not present, or not X11)")
endif()

# A tooltip asked for by an element with no window yet (offscreen, in a test),
# in a program with no application: nothing shown, nothing crashes. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TooltipNoWindowTest...")
    add_executable(TooltipNoWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TooltipNoWindowTest.cpp
    )
    target_include_directories(TooltipNoWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TooltipNoWindowTest PRIVATE cxx_std_20)
    target_link_libraries(TooltipNoWindowTest PRIVATE UltraCanvas)
    set_target_properties(TooltipNoWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TooltipNoWindowTest COMMAND TooltipNoWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TooltipNoWindowTest")
else()
    message(STATUS "  TooltipNoWindowTest skipped (UltraCanvas target not present)")
endif()

# ===== POPUP OWN WINDOW TEST =====
# Popups in windows of their own: a menu above a window that covers the one it
# belongs to (as an application's window covers the desktop's bars), cut to its
# rounded outline, clicks in its window reaching its items, closed by a click
# outside it, by focus leaving the application and with its window; a popup
# past the window's edge takes clicks there. Reads the X server's stacking
# order, shapes and the screen's pixels, so X11 only. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building PopupOwnWindowTest...")
    add_executable(PopupOwnWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PopupOwnWindowTest.cpp
    )
    target_include_directories(PopupOwnWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PopupOwnWindowTest PRIVATE cxx_std_20)
    target_link_libraries(PopupOwnWindowTest PRIVATE UltraCanvas)
    set_target_properties(PopupOwnWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PopupOwnWindowTest COMMAND PopupOwnWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PopupOwnWindowTest")
else()
    message(STATUS "  PopupOwnWindowTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== WINDOW EXPOSE TEST =====
# What the screen shows of a window after something was in front of it: another
# program's window taken away or moved across, a menu, a tooltip, the window
# unmapped and mapped again, the last pixels of a scaled one - and what it draws
# while a screen saver window is up. Reads the X server's screen, so X11 only.
# Skips without DISPLAY. CMAKE_DL_LIBS: libXss is loaded where it is installed.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building WindowExposeTest...")
    add_executable(WindowExposeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WindowExposeTest.cpp
    )
    target_include_directories(WindowExposeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WindowExposeTest PRIVATE cxx_std_20)
    target_link_libraries(WindowExposeTest PRIVATE UltraCanvas ${CMAKE_DL_LIBS})
    set_target_properties(WindowExposeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WindowExposeTest COMMAND WindowExposeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WindowExposeTest")
else()
    message(STATUS "  WindowExposeTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== WINDOW SHUTDOWN TEST =====
# A window that is never closed, only destroyed: the application destroys its
# windows before its own platform half goes (DestroyWindows), and each platform
# window releases its native half in its own destructor. Asks the X server
# whether the windows it was told about are really gone, so X11 only; skips
# without DISPLAY, and fails there with ULTRACANVAS_TEST_DISPLAY_REQUIRED=1.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building WindowShutdownTest...")
    add_executable(WindowShutdownTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WindowShutdownTest.cpp
    )
    target_include_directories(WindowShutdownTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WindowShutdownTest PRIVATE cxx_std_20)
    target_link_libraries(WindowShutdownTest PRIVATE UltraCanvas)
    set_target_properties(WindowShutdownTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WindowShutdownTest COMMAND WindowShutdownTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WindowShutdownTest")
else()
    message(STATUS "  WindowShutdownTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== TOOL GROUP BUTTON TEST =====
# Several tools sharing one toolbar slot: the bar of the whole group folds out
# while the pointer rests on the slot, a click in it picks a tool, and it folds
# back once the pointer leaves the slot and the bar. Drives the window's real
# pointer dispatch, so it needs a display; skips itself without one.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolGroupButtonTest...")
    add_executable(ToolGroupButtonTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolGroupButtonTest.cpp
    )
    target_include_directories(ToolGroupButtonTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolGroupButtonTest PRIVATE cxx_std_20)
    target_link_libraries(ToolGroupButtonTest PRIVATE UltraCanvas)
    set_target_properties(ToolGroupButtonTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolGroupButtonTest COMMAND ToolGroupButtonTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolGroupButtonTest")
else()
    message(STATUS "  ToolGroupButtonTest skipped (UltraCanvas target not present)")
endif()

# ===== TAG INPUT GROW TEST =====
# A tag field grows to fit its chips inside a flex layout (the layout pass
# used to put its first height back, cutting off every row after the first),
# and what follows it moves down. Opens a window, so it skips itself without
# a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TagInputGrowTest...")
    add_executable(TagInputGrowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TagInputGrowTest.cpp
    )
    target_include_directories(TagInputGrowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TagInputGrowTest PRIVATE cxx_std_20)
    target_link_libraries(TagInputGrowTest PRIVATE UltraCanvas)
    set_target_properties(TagInputGrowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TagInputGrowTest COMMAND TagInputGrowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TagInputGrowTest")
else()
    message(STATUS "  TagInputGrowTest skipped (UltraCanvas target not present)")
endif()

# ===== ELEMENT PRESS TAKEN TEST =====
# An element takes the presses it acts on (a press it reported as untaken
# climbed to its parents, which could act on it again); the arc diagram
# hit-tests in local space; a movable toolbar drags by its own surface, in
# window coordinates, captured. Opens a window, so it skips itself without a
# DISPLAY.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building ElementPressTakenTest...")
    add_executable(ElementPressTakenTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ElementPressTakenTest.cpp
    )
    target_include_directories(ElementPressTakenTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ElementPressTakenTest PRIVATE cxx_std_20)
    target_link_libraries(ElementPressTakenTest PRIVATE UltraCanvas)
    set_target_properties(ElementPressTakenTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ElementPressTakenTest COMMAND ElementPressTakenTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ElementPressTakenTest")
else()
    message(STATUS "  ElementPressTakenTest skipped (UltraCanvas or charts not present)")
endif()

# ===== TOUCH SCROLL TEST =====
# A finger's drag scrolls a scroll view (the application's HandleTouchScroll):
# a tap still clicks, a drag scrolls and clicks nothing, a mouse never
# scrolls, a slider and a scrollbar keep their drags, nested views hand the
# drag on, a fast release flings. Opens a window, so it skips itself without a
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TouchScrollTest...")
    add_executable(TouchScrollTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TouchScrollTest.cpp
    )
    target_include_directories(TouchScrollTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TouchScrollTest PRIVATE cxx_std_20)
    target_link_libraries(TouchScrollTest PRIVATE UltraCanvas)
    set_target_properties(TouchScrollTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TouchScrollTest COMMAND TouchScrollTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TouchScrollTest")
else()
    message(STATUS "  TouchScrollTest skipped (UltraCanvas target not present)")
endif()

# ===== SLIDER KEYBOARD TEST =====
# A slider takes the keyboard focus, on a press and by Tab, and is moved by the
# keys its documentation names, in every style; with two handles Tab goes from
# the one to the other and then on; beside a canvas a drag leaves the canvas
# its keys (SetFocusOnClick). Opens a window, so it skips itself without a
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building SliderKeyboardTest...")
    add_executable(SliderKeyboardTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SliderKeyboardTest.cpp
    )
    target_include_directories(SliderKeyboardTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SliderKeyboardTest PRIVATE cxx_std_20)
    target_link_libraries(SliderKeyboardTest PRIVATE UltraCanvas)
    set_target_properties(SliderKeyboardTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SliderKeyboardTest COMMAND SliderKeyboardTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SliderKeyboardTest")
else()
    message(STATUS "  SliderKeyboardTest skipped (UltraCanvas target not present)")
endif()

# ===== TOUCH HOLD TEST =====
# A finger resting on one spot gets what a right click gets there (the
# application's TouchHoldFired): a context menu opens and the finger's release
# clicks nothing; with no menu the release clicks; a tap, a finger that moved
# and a mouse open none. Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TouchHoldTest...")
    add_executable(TouchHoldTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TouchHoldTest.cpp
    )
    target_include_directories(TouchHoldTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TouchHoldTest PRIVATE cxx_std_20)
    target_link_libraries(TouchHoldTest PRIVATE UltraCanvas)
    set_target_properties(TouchHoldTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TouchHoldTest COMMAND TouchHoldTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TouchHoldTest")
else()
    message(STATUS "  TouchHoldTest skipped (UltraCanvas target not present)")
endif()

# ===== EDIT MENU TEST =====
# Cut, Copy, Paste and Select All at a right-click on a text input or text
# area, or where a finger rests on one (UltraCanvasEditMenu.h): the selection
# stays, a field that moved under the finger is still reached, the platform's
# own menu comes first, and a list's text selection survives a resting finger.
# Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building EditMenuTest...")
    add_executable(EditMenuTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EditMenuTest.cpp
    )
    target_include_directories(EditMenuTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EditMenuTest PRIVATE cxx_std_20)
    target_link_libraries(EditMenuTest PRIVATE UltraCanvas)
    set_target_properties(EditMenuTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EditMenuTest COMMAND EditMenuTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EditMenuTest")
else()
    message(STATUS "  EditMenuTest skipped (UltraCanvas target not present)")
endif()

# ===== CHATCUBE LINKS TEST =====
# Which parts of a message's words ChatCube shows as links, and what each
# opens (Apps/ChatCube/ui/ChatCubeLinks.cpp): http, https and www. addresses,
# where they end, none inside a longer word and no other scheme; and which
# parts are not spell checked. Plain C++, no window.
message(STATUS "  Building ChatCubeLinksTest...")
add_executable(ChatCubeLinksTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeLinksTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui/ChatCubeLinks.cpp
)
target_include_directories(ChatCubeLinksTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
target_compile_features(ChatCubeLinksTest PRIVATE cxx_std_20)
set_target_properties(ChatCubeLinksTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ChatCubeLinksTest COMMAND ChatCubeLinksTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ChatCubeLinksTest")

# ===== CHATCUBE CLOUD TEST =====
# ChatCube's large files through the ULTRA OS Cloud
# (Apps/ChatCube/ui/ChatCubeCloud.cpp): signing in and out, what may go and
# why not, storing, fetching, deleting what is old - against a stand-in for
# the service. Opens no window, contacts nothing.
if(TARGET ChatCube AND TARGET UltraCloud)
    message(STATUS "  Building ChatCubeCloudTest...")
    set(_cc_ui ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
    add_executable(ChatCubeCloudTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeCloudTest.cpp
        ${_cc_ui}/ChatCubeCloud.cpp
    )
    target_include_directories(ChatCubeCloudTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_ui})
    target_compile_definitions(ChatCubeCloudTest PRIVATE CHATCUBE_HAVE_ULTRACLOUD=1 CHATCUBE_CLOUD_SIGN_IN=1)
    target_compile_features(ChatCubeCloudTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeCloudTest PRIVATE UltraCloud UltraCanvas UltraIM UltraNet)
    set_target_properties(ChatCubeCloudTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeCloudTest COMMAND ChatCubeCloudTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    unset(_cc_ui)
    message(STATUS "    Test registered: ChatCubeCloudTest")
else()
    message(STATUS "  Skipping ChatCubeCloudTest (ChatCube or UltraCloud not in this build)")
endif()

# ===== CHATCUBE MARKDOWN TEST =====
# A message written in Markdown as ChatCube shows it
# (Apps/ChatCube/ui/ChatCubeMarkdown.cpp): what reads as Markdown and what
# stays plain, the words without their marks, each style where its words
# are, and which links open. Plain C++, no window.
message(STATUS "  Building ChatCubeMarkdownTest...")
add_executable(ChatCubeMarkdownTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeMarkdownTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui/ChatCubeMarkdown.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui/ChatCubeLinks.cpp
)
target_include_directories(ChatCubeMarkdownTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
target_compile_features(ChatCubeMarkdownTest PRIVATE cxx_std_20)
set_target_properties(ChatCubeMarkdownTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ChatCubeMarkdownTest COMMAND ChatCubeMarkdownTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ChatCubeMarkdownTest")

# ===== CHATCUBE QUOTE TEST =====
# A reply's quote in ChatCube and the message it answers
# (Apps/ChatCube/ui/ChatCubeViews.cpp, MessageListModel): found among those
# shown, or kept for its quote when it is older; older history put before what
# is shown; what stands for a message without words; the date floating at the
# top of the messages. The sources beside the model are what its delegate
# paints with. Opens no window.
if(TARGET ChatCube)
    message(STATUS "  Building ChatCubeQuoteTest...")
    set(_cc_ui ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
    add_executable(ChatCubeQuoteTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeQuoteTest.cpp
        ${_cc_ui}/ChatCubeViews.cpp
        ${_cc_ui}/ChatCubeTheme.cpp
        ${_cc_ui}/ChatCubeControls.cpp
        ${_cc_ui}/ChatCubeLinks.cpp
        ${_cc_ui}/ChatCubeMarkdown.cpp
        ${_cc_ui}/ChatCubeLocationWindow.cpp
        ${_cc_ui}/ChatCubeLottie.cpp
    )
    target_include_directories(ChatCubeQuoteTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_ui})
    target_compile_features(ChatCubeQuoteTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeQuoteTest PRIVATE UltraCanvas UltraIM UltraNet)
    set_target_properties(ChatCubeQuoteTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeQuoteTest COMMAND ChatCubeQuoteTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    unset(_cc_ui)
    message(STATUS "    Test registered: ChatCubeQuoteTest")
else()
    message(STATUS "  Skipping ChatCubeQuoteTest (ChatCube not in this build)")
endif()

# ===== CHATCUBE RULES TEST =====
# What the owner of a ChatCube ID agrees to (Apps/ChatCube/ui/ChatCubeRules.cpp):
# every house rule can be reported, by the names the relay takes
# (Server/ChatCubeRelay/chatcube_relay/reports.py); the terms and the privacy
# declaration as the reader shows them; when newer ones are to be accepted.
# Opens no window.
if(TARGET ChatCube)
    message(STATUS "  Building ChatCubeRulesTest...")
    set(_cc_app ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube)
    include(${_cc_app}/cmake/ChatCubeLegalTexts.cmake)
    chatcube_legal_texts(_cc_legal_texts)
    add_executable(ChatCubeRulesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeRulesTest.cpp
        ${_cc_app}/ui/ChatCubeRules.cpp
        ${_cc_legal_texts}
    )
    target_include_directories(ChatCubeRulesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_app}/ui)
    target_compile_features(ChatCubeRulesTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeRulesTest PRIVATE UltraCanvas)
    set_target_properties(ChatCubeRulesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeRulesTest COMMAND ChatCubeRulesTest ${CMAKE_CURRENT_SOURCE_DIR}/..)
    unset(_cc_app)
    message(STATUS "    Test registered: ChatCubeRulesTest")
else()
    message(STATUS "  Skipping ChatCubeRulesTest (ChatCube not in this build)")
endif()

# ===== CHATCUBE TRANSLATION TEST =====
# Messages translated on this device (Apps/ChatCube/ui/ChatCubeTranslation.cpp):
# no language is fetched unasked; a message waits for one that is, and is
# given up when the download fails or is cancelled; broken models are an error;
# what of a message is translated. The download address is one where nobody
# listens; with ULTRAAI_TEST_MARIAN_MODELS set to a folder with models, a
# message is translated too. Opens no window.
if(TARGET ChatCube AND TARGET UltraAI_AdapterMarian)
    message(STATUS "  Building ChatCubeTranslationTest...")
    set(_cc_ui ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
    add_executable(ChatCubeTranslationTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeTranslationTest.cpp
        ${_cc_ui}/ChatCubeTranslation.cpp
        ${_cc_ui}/ChatCubeMarkdown.cpp
        ${_cc_ui}/ChatCubeLinks.cpp
    )
    target_include_directories(ChatCubeTranslationTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_ui})
    target_compile_definitions(ChatCubeTranslationTest PRIVATE CHATCUBE_HAS_TRANSLATION=1)
    target_compile_features(ChatCubeTranslationTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeTranslationTest PRIVATE UltraAI_AdapterMarian UltraCanvas UltraIM)
    set_target_properties(ChatCubeTranslationTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeTranslationTest COMMAND ChatCubeTranslationTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    unset(_cc_ui)
    message(STATUS "    Test registered: ChatCubeTranslationTest")
else()
    message(STATUS "  Skipping ChatCubeTranslationTest (ChatCube or UltraAI's translator not in this build)")
endif()

# ===== CHATCUBE SOUNDS TEST =====
# ChatCube's sounds and devices without a sound card
# (Apps/ChatCube/ui/ChatCubeSounds.cpp, ChatCubeCallDevices.cpp): each event's
# own sound is a WAV that is heard and neither clipped nor clicking, the ring
# and the calling tone end in their pause; a choice survives the settings
# file; a chosen device is found by id, then by name; the calls get the
# devices chosen; playing with no sound card returns at once. Opens no window.
if(TARGET ChatCube AND TARGET UltraRTC)
    message(STATUS "  Building ChatCubeSoundsTest...")
    set(_cc_ui ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
    add_executable(ChatCubeSoundsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeSoundsTest.cpp
        ${_cc_ui}/ChatCubeSounds.cpp
        ${_cc_ui}/ChatCubeCallDevices.cpp
    )
    target_include_directories(ChatCubeSoundsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_ui})
    target_compile_features(ChatCubeSoundsTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeSoundsTest PRIVATE UltraCanvas UltraRTC)
    set_target_properties(ChatCubeSoundsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeSoundsTest COMMAND ChatCubeSoundsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    unset(_cc_ui)
    message(STATUS "    Test registered: ChatCubeSoundsTest")
else()
    message(STATUS "  Skipping ChatCubeSoundsTest (ChatCube or UltraRTC not in this build)")
endif()

# ===== CHATCUBE SPELLING TEST =====
# The message field's spelling (Apps/ChatCube/ui/ChatCubeSpelling.cpp): marks,
# the language found or chosen and what the status line says of it, and the
# Auto-correct box. Has two dictionaries of its own; skips itself when there is
# no DISPLAY.
if(TARGET ChatCube)
    message(STATUS "  Building ChatCubeSpellingTest...")
    set(_cc_ui ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/ChatCube/ui)
    add_executable(ChatCubeSpellingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ChatCubeSpellingTest.cpp
        ${_cc_ui}/ChatCubeSpelling.cpp
        ${_cc_ui}/ChatCubeLinks.cpp
        ${_cc_ui}/ChatCubeControls.cpp
        ${_cc_ui}/ChatCubeTheme.cpp
    )
    target_include_directories(ChatCubeSpellingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${_cc_ui})
    target_compile_features(ChatCubeSpellingTest PRIVATE cxx_std_20)
    target_link_libraries(ChatCubeSpellingTest PRIVATE UltraCanvas)
    set_target_properties(ChatCubeSpellingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ChatCubeSpellingTest COMMAND ChatCubeSpellingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    unset(_cc_ui)
    message(STATUS "    Test registered: ChatCubeSpellingTest")
else()
    message(STATUS "  Skipping ChatCubeSpellingTest (ChatCube not in this build)")
endif()

# ===== OPEN URL TEST =====
# OpenURL hands an address to xdg-open as its own argument, never through a
# shell: a stand-in xdg-open on PATH writes down what it got. An address with
# quotes and "$(...)" arrives byte for byte and runs nothing; one starting
# with '-' or holding a line break starts no opener. Linux and the BSDs; opens
# no window.
if(TARGET UltraCanvas)
    message(STATUS "  Building OpenUrlTest...")
    add_executable(OpenUrlTest
        ${CMAKE_CURRENT_SOURCE_DIR}/OpenUrlTest.cpp
    )
    target_include_directories(OpenUrlTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OpenUrlTest PRIVATE cxx_std_20)
    target_link_libraries(OpenUrlTest PRIVATE UltraCanvas)
    set_target_properties(OpenUrlTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OpenUrlTest COMMAND OpenUrlTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OpenUrlTest")
else()
    message(STATUS "  OpenUrlTest skipped (UltraCanvas target not present)")
endif()

# ===== VIDEO PLAYER FULL SCREEN TEST =====
# A video player's full-screen button, double click and keys ask the host for
# the screen and back (UltraCanvasVideoPlayerElement::onFullScreenRequested).
# Loads no video, opens no window.
if(TARGET UltraCanvas)
    message(STATUS "  Building VideoPlayerFullScreenTest...")
    add_executable(VideoPlayerFullScreenTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VideoPlayerFullScreenTest.cpp
    )
    target_include_directories(VideoPlayerFullScreenTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(VideoPlayerFullScreenTest PRIVATE cxx_std_20)
    target_link_libraries(VideoPlayerFullScreenTest PRIVATE UltraCanvas)
    set_target_properties(VideoPlayerFullScreenTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VideoPlayerFullScreenTest COMMAND VideoPlayerFullScreenTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VideoPlayerFullScreenTest")
else()
    message(STATUS "  VideoPlayerFullScreenTest skipped (UltraCanvas target not present)")
endif()

# ===== VIDEO RECORDER CLOSE TEST =====
# A camera closed while it delivers a frame, or before its recording is
# finished, on threads of its own as Apple's does. The recorder's source with a
# camera of the test's: no library, no platform backend, no real camera.
message(STATUS "  Building VideoRecorderCloseTest...")
add_executable(VideoRecorderCloseTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VideoRecorderCloseTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../UltraCanvas/core/UltraCanvasVideoRecorder.cpp
)
target_include_directories(VideoRecorderCloseTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VideoRecorderCloseTest PRIVATE cxx_std_20)
target_link_libraries(VideoRecorderCloseTest PRIVATE Threads::Threads)
set_target_properties(VideoRecorderCloseTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VideoRecorderCloseTest COMMAND VideoRecorderCloseTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VideoRecorderCloseTest")

# ===== TEXT ACCESSIBILITY WINDOW TEST =====
# What a screen reader learns from a laid-out text field and text area: each
# character's box in window coordinates, the character under a point, a
# wrapped paragraph's drawn lines, and the text area's caret and selection
# moves, told once a frame. Opens a window, so it skips itself without a
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAccessibilityWindowTest...")
    add_executable(TextAccessibilityWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAccessibilityWindowTest.cpp
    )
    target_include_directories(TextAccessibilityWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAccessibilityWindowTest PRIVATE cxx_std_20)
    target_link_libraries(TextAccessibilityWindowTest PRIVATE UltraCanvas)
    set_target_properties(TextAccessibilityWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAccessibilityWindowTest COMMAND TextAccessibilityWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAccessibilityWindowTest")
else()
    message(STATUS "  TextAccessibilityWindowTest skipped (UltraCanvas target not present)")
endif()

# ===== MOUSE CLICK BUBBLING TEST =====
# A press the element under the pointer does not take climbs to the elements
# around it (a label inside a clickable card), stops at the one that takes it,
# never leaves a popup, and reaches the window once. Opens a window, so it
# skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building MouseClickBubblingTest...")
    add_executable(MouseClickBubblingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MouseClickBubblingTest.cpp
    )
    target_include_directories(MouseClickBubblingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MouseClickBubblingTest PRIVATE cxx_std_20)
    target_link_libraries(MouseClickBubblingTest PRIVATE UltraCanvas)
    set_target_properties(MouseClickBubblingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MouseClickBubblingTest COMMAND MouseClickBubblingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MouseClickBubblingTest")
else()
    message(STATUS "  MouseClickBubblingTest skipped (UltraCanvas target not present)")
endif()

# ===== COLOUR PICKER DRAG TEST =====
# The SV marker is grabbed where it overhangs the area, a press on it keeps
# the colour, and a drag (SV area or hue ring) keeps following the pointer -
# and ends on its release - outside the picker. Opens a window, so it skips
# itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerDragTest...")
    add_executable(ColorPickerDragTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerDragTest.cpp
    )
    target_include_directories(ColorPickerDragTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerDragTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerDragTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerDragTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerDragTest COMMAND ColorPickerDragTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerDragTest")
else()
    message(STATUS "  ColorPickerDragTest skipped (UltraCanvas target not present)")
endif()

# ===== COLOUR PICKER TRANSPARENT TILE TEST =====
# The tile in the bottom-left corner between the swatches: left click makes
# the foreground transparent, right click the background (alpha 0, colour
# kept). Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerTransparentTileTest...")
    add_executable(ColorPickerTransparentTileTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerTransparentTileTest.cpp
    )
    target_include_directories(ColorPickerTransparentTileTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerTransparentTileTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerTransparentTileTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerTransparentTileTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerTransparentTileTest COMMAND ColorPickerTransparentTileTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerTransparentTileTest")
else()
    message(STATUS "  ColorPickerTransparentTileTest skipped (UltraCanvas target not present)")
endif()

# ===== COLOUR PICKER SAVE-SPACE TEST =====
# SetSaveSpace on the Ring design: swatches beside the circle, the circle
# clear of them, the hex row under it. Opens a window, so it skips itself
# without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerSaveSpaceTest...")
    add_executable(ColorPickerSaveSpaceTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerSaveSpaceTest.cpp
    )
    target_include_directories(ColorPickerSaveSpaceTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerSaveSpaceTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerSaveSpaceTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerSaveSpaceTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerSaveSpaceTest COMMAND ColorPickerSaveSpaceTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerSaveSpaceTest")
else()
    message(STATUS "  ColorPickerSaveSpaceTest skipped (UltraCanvas target not present)")
endif()

# ===== PROFILE PICTURE TEST =====
# The profile picture without a display: initials and their colour, the
# frame's square, CropProfilePicture as JPEG and PNG, the cropper's drag,
# wheel and keys, the cropper and a preview drawn at 120% (the picture in the
# circle), the editor row's buttons, the two registry names.
# Uses the widget's typed API: only with it compiled into the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "ProfilePicture" IN_LIST uc_widgets_in)
    message(STATUS "  Building ProfilePictureTest...")
    add_executable(ProfilePictureTest ${CMAKE_CURRENT_SOURCE_DIR}/ProfilePictureTest.cpp)
    target_include_directories(ProfilePictureTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ProfilePictureTest PRIVATE cxx_std_20)
    target_link_libraries(ProfilePictureTest PRIVATE UltraCanvas)
    set_target_properties(ProfilePictureTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ProfilePictureTest COMMAND ProfilePictureTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ProfilePictureTest")
else()
    message(STATUS "  ProfilePictureTest skipped (UltraCanvas target not present, or its widget not compiled in)")
endif()

# ===== COLOUR PALETTE MANAGER TEST =====
# The palette rows under a colour picker: a wrapping swatch bar, the settings
# line, "+" on the last row and "-" on every row once there are several, the
# gallery adding a preset, and the foreground-only entry editor a right click
# opens. The window part skips itself without a DISPLAY.
# Uses the widget's typed API: only with it compiled into the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "ColorPaletteManager" IN_LIST uc_widgets_in)
    message(STATUS "  Building ColorPaletteManagerTest...")
    add_executable(ColorPaletteManagerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPaletteManagerTest.cpp
    )
    target_include_directories(ColorPaletteManagerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPaletteManagerTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPaletteManagerTest PRIVATE UltraCanvas)
    set_target_properties(ColorPaletteManagerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPaletteManagerTest COMMAND ColorPaletteManagerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPaletteManagerTest")
else()
    message(STATUS "  ColorPaletteManagerTest skipped (UltraCanvas target not present, or its widget not compiled in)")
endif()

# ===== COLOUR PICKER DESIGN SELECTOR TEST =====
# The optional dropdown in the picker's top-right corner: three designs with
# icons that load, the selection following SetWheelStyle, a choice switching
# the design and reported once, hidden during a drag on a rectangular
# design's colour area and shown again on release, kept beside the circle.
# Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerDesignSelectorTest...")
    add_executable(ColorPickerDesignSelectorTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerDesignSelectorTest.cpp
    )
    target_include_directories(ColorPickerDesignSelectorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerDesignSelectorTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerDesignSelectorTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerDesignSelectorTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerDesignSelectorTest COMMAND ColorPickerDesignSelectorTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerDesignSelectorTest")
else()
    message(STATUS "  ColorPickerDesignSelectorTest skipped (UltraCanvas target not present)")
endif()

# ===== COLOUR PICKER MODEL DROPDOWN TEST =====
# The HSV/HSL/RGB selector in Dropdown mode is a real UltraCanvasDropdown
# child (it was painted by hand): its entries and their tooltips, its place
# at the right of the preview row, a choice switching the model, and the tab
# bar hiding it. Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerModelDropdownTest...")
    add_executable(ColorPickerModelDropdownTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerModelDropdownTest.cpp
    )
    target_include_directories(ColorPickerModelDropdownTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerModelDropdownTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerModelDropdownTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerModelDropdownTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerModelDropdownTest COMMAND ColorPickerModelDropdownTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerModelDropdownTest")
else()
    message(STATUS "  ColorPickerModelDropdownTest skipped (UltraCanvas target not present)")
endif()

# ===== COLOUR PICKER AUTO HEIGHT TEST =====
# The HSV/HSL/RGB tabs fold away with the channel sliders under the disclosure
# row, and with SetAutoHeight the widget takes the height its content needs -
# in a flex column what is below it moves as the section opens and closes or
# another design is chosen. Opens a window, so it skips itself without a
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColorPickerAutoHeightTest...")
    add_executable(ColorPickerAutoHeightTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ColorPickerAutoHeightTest.cpp
    )
    target_include_directories(ColorPickerAutoHeightTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ColorPickerAutoHeightTest PRIVATE cxx_std_20)
    target_link_libraries(ColorPickerAutoHeightTest PRIVATE UltraCanvas)
    set_target_properties(ColorPickerAutoHeightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ColorPickerAutoHeightTest COMMAND ColorPickerAutoHeightTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColorPickerAutoHeightTest")
else()
    message(STATUS "  ColorPickerAutoHeightTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRAPAINT SETTINGS TEST =====
# UltraPaint's settings file remembers the colour picker's design and its
# open or folded channels; the picker's own save keeps the file's other keys.
# The settings are header-only (Apps/UltraPaint/UltraPaintSettings.h). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraPaintSettingsTest...")
    add_executable(UltraPaintSettingsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraPaintSettingsTest.cpp
    )
    target_include_directories(UltraPaintSettingsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint
    )
    target_compile_features(UltraPaintSettingsTest PRIVATE cxx_std_20)
    target_link_libraries(UltraPaintSettingsTest PRIVATE UltraCanvas)
    set_target_properties(UltraPaintSettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraPaintSettingsTest COMMAND UltraPaintSettingsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraPaintSettingsTest")
else()
    message(STATUS "  UltraPaintSettingsTest skipped (UltraCanvas target not present)")
endif()

# ===== SESSION END TESTS =====
# UltraPaintRecoveryTest and SessionEndTest, in a file of their own: the
# Windows and macOS rows build them without BUILD_TESTS
# (ULTRACANVAS_BUILD_SESSION_END_TESTS in the top-level CMakeLists.txt).
include(${CMAKE_CURRENT_SOURCE_DIR}/SessionEndTests.cmake)

# ===== COLLAPSIBLE PANEL TEST =====
# UltraCanvasCollapsiblePanel's switches take effect: SetResizable (which
# assigned its parameter to itself), SetExpanded, the header's parts. Headless.
if(TARGET UltraCanvas)
    add_executable(CollapsiblePanelTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CollapsiblePanelTest.cpp
    )
    target_include_directories(CollapsiblePanelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CollapsiblePanelTest PRIVATE cxx_std_20)
    target_link_libraries(CollapsiblePanelTest PRIVATE UltraCanvas)
    set_target_properties(CollapsiblePanelTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CollapsiblePanelTest COMMAND CollapsiblePanelTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CollapsiblePanelTest")
endif()

# ===== CONTAINER SCROLLBAR WRAP TEST =====
# A scrolling container whose scrollbar shows lays its children out again in
# the width the bar leaves, at the heights they have there (a wrapping row
# kept the height of one line fewer). Headless, real containers.
if(TARGET UltraCanvas)
    add_executable(ContainerScrollbarWrapTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ContainerScrollbarWrapTest.cpp
    )
    target_include_directories(ContainerScrollbarWrapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ContainerScrollbarWrapTest PRIVATE cxx_std_20)
    target_link_libraries(ContainerScrollbarWrapTest PRIVATE UltraCanvas)
    set_target_properties(ContainerScrollbarWrapTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ContainerScrollbarWrapTest COMMAND ContainerScrollbarWrapTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ContainerScrollbarWrapTest")
endif()

# ===== ULTRAPAINT ADJUST STACK TEST =====
# The stack of adjustments behind UltraPaint's Adjust panel: the order of its
# steps, what counts as a change, reset, and the steps composed into one
# operation. Built from the app's own sources (the stack, and the filter
# catalogue with the two files it leans on); no window.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraPaintAdjustStackTest...")
    add_executable(UltraPaintAdjustStackTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraPaintAdjustStackTest.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint/UltraPaintAdjustments.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint/UltraPaintFilters.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint/UltraPaintTools.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint/UltraPaintDialogs.cpp
    )
    target_include_directories(UltraPaintAdjustStackTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/UltraPaint
    )
    target_compile_features(UltraPaintAdjustStackTest PRIVATE cxx_std_20)
    target_link_libraries(UltraPaintAdjustStackTest PRIVATE UltraCanvas)
    set_target_properties(UltraPaintAdjustStackTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraPaintAdjustStackTest COMMAND UltraPaintAdjustStackTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraPaintAdjustStackTest")
else()
    message(STATUS "  UltraPaintAdjustStackTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRASCRIPT TEST =====
# The scripting language without an application: syntax, values, the standard
# library, an object's properties and commands, the limits that stop a script,
# and the dictionary (UltraCanvas/{include,core}/UltraScript). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraScriptTest...")
    add_executable(UltraScriptTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraScriptTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraScriptSyntaxTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraScriptExchangeTest.cpp
    )
    target_include_directories(UltraScriptTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraScriptTest PRIVATE cxx_std_20)
    target_link_libraries(UltraScriptTest PRIVATE UltraCanvas)
    set_target_properties(UltraScriptTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraScriptTest COMMAND UltraScriptTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraScriptTest")
else()
    message(STATUS "  UltraScriptTest skipped (UltraCanvas target not present)")
endif()

# Scripts that control another application, over a private message bus: the
# permission, a real window's elements and menus, and what an application adds
# (UltraCanvasScriptBridge.h, UltraScript/UltraScriptInterface.h). Runs under
# Xvfb, skips without a display or without UltraMessage.
if(TARGET UltraCanvas AND NOT EMSCRIPTEN)
    message(STATUS "  Building UltraScriptApplicationsTest...")
    add_executable(UltraScriptApplicationsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraScriptApplicationsTest.cpp
    )
    ultracanvas_single_instance(UltraScriptApplicationsTest)
    target_include_directories(UltraScriptApplicationsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraScriptApplicationsTest PRIVATE cxx_std_20)
    target_link_libraries(UltraScriptApplicationsTest PRIVATE UltraCanvas)
    set_target_properties(UltraScriptApplicationsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraScriptApplicationsTest COMMAND UltraScriptApplicationsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(UltraScriptApplicationsTest PROPERTIES TIMEOUT 180)
    message(STATUS "    Test registered: UltraScriptApplicationsTest")
else()
    message(STATUS "  UltraScriptApplicationsTest skipped (UltraCanvas target not present)")
endif()

# ===== ARTCREATOR SCRIPT TEST =====
# UltraScript on ArtCreator's real window: what a script draws and changes,
# its one undo step, a failed one's rollback, the commands it may run, and the
# Script menu's editor. Built from the app's own sources; runs under Xvfb,
# skips without a display.
if(TARGET UltraCanvas AND NOT EMSCRIPTEN)
    message(STATUS "  Building ArtCreatorScriptTest...")
    add_executable(ArtCreatorScriptTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorScriptTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorScriptRecorderTest.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorWindow.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorCommands.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorScript.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorScriptRecorder.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorPages.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorTools.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorDialogs.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorIcon.cpp
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator/ArtCreatorPictureEffects.cpp
    )
    target_include_directories(ArtCreatorScriptTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator
    )
    target_compile_features(ArtCreatorScriptTest PRIVATE cxx_std_20)
    target_compile_definitions(ArtCreatorScriptTest PRIVATE
        ARTCREATOR_VERSION="${ARTCREATOR_VERSION}"
        ARTCREATOR_SCRIPTING_DOC="${ULTRACANVAS_ROOT}/Docs/ArtCreator/Scripting.md")
    target_link_libraries(ArtCreatorScriptTest PRIVATE UltraCanvas)
    if(TARGET UltraCanvasVectorPlugin)
        target_link_libraries(ArtCreatorScriptTest PRIVATE UltraCanvasVectorPlugin)
    endif()
    set_target_properties(ArtCreatorScriptTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ArtCreatorScriptTest COMMAND ArtCreatorScriptTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    # Every script of the test once more, written in the other syntaxes.
    foreach(syntax Natural Classic)
        add_test(NAME ArtCreatorScriptTest${syntax} COMMAND ArtCreatorScriptTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        set_tests_properties(ArtCreatorScriptTest${syntax} PROPERTIES
            ENVIRONMENT "ULTRASCRIPT_TEST_SYNTAX=${syntax}")
    endforeach()
    message(STATUS "    Test registered: ArtCreatorScriptTest")
else()
    message(STATUS "  ArtCreatorScriptTest skipped (UltraCanvas target not present)")
endif()

# ===== ARTCREATOR SETTINGS TEST =====
# ArtCreator's settings file remembers the colour picker's design and its
# open or folded channels, under the framework's names for the designs
# (ColorPickerWheelStyleName). The settings are header-only
# (Apps/ArtCreator/ArtCreatorSettings.h). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ArtCreatorSettingsTest...")
    add_executable(ArtCreatorSettingsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorSettingsTest.cpp
    )
    target_include_directories(ArtCreatorSettingsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator
    )
    target_compile_features(ArtCreatorSettingsTest PRIVATE cxx_std_20)
    target_link_libraries(ArtCreatorSettingsTest PRIVATE UltraCanvas)
    set_target_properties(ArtCreatorSettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ArtCreatorSettingsTest COMMAND ArtCreatorSettingsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ArtCreatorSettingsTest")
else()
    message(STATUS "  ArtCreatorSettingsTest skipped (UltraCanvas target not present)")
endif()

# ===== ARTCREATOR CORNERS TEST =====
# Rounded rectangles, polygons and stars: a rounded polygon's path reads
# back as its corners and its radius, so it stays editable after a save.
# The geometry is header-only (Apps/ArtCreator/ArtCreatorCorners.h). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ArtCreatorCornersTest...")
    add_executable(ArtCreatorCornersTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorCornersTest.cpp
    )
    target_include_directories(ArtCreatorCornersTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator
    )
    target_compile_features(ArtCreatorCornersTest PRIVATE cxx_std_20)
    target_link_libraries(ArtCreatorCornersTest PRIVATE UltraCanvas)
    set_target_properties(ArtCreatorCornersTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ArtCreatorCornersTest COMMAND ArtCreatorCornersTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ArtCreatorCornersTest")
else()
    message(STATUS "  ArtCreatorCornersTest skipped (UltraCanvas target not present)")
endif()

# ===== ARTCREATOR LINE GALLERY TEST =====
# ArtCreator's line gallery (Apps/ArtCreator/ArtCreatorLineGallery.h): a
# line's style - arrowheads, a width profile, a brush, a style of dashes -
# put into a stroke reads back from the stroke alone as the same style; the
# dashes are in line widths and keep their proportions when the width
# changes; a dash pattern that is none of the gallery's is the line's own and
# is left alone. Header-only. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ArtCreatorLineGalleryTest...")
    add_executable(ArtCreatorLineGalleryTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorLineGalleryTest.cpp
    )
    target_include_directories(ArtCreatorLineGalleryTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator
    )
    target_compile_features(ArtCreatorLineGalleryTest PRIVATE cxx_std_20)
    target_link_libraries(ArtCreatorLineGalleryTest PRIVATE UltraCanvas)
    set_target_properties(ArtCreatorLineGalleryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ArtCreatorLineGalleryTest COMMAND ArtCreatorLineGalleryTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ArtCreatorLineGalleryTest")
else()
    message(STATUS "  ArtCreatorLineGalleryTest skipped (UltraCanvas target not present)")
endif()

# ===== ARTCREATOR SHAPES TEST =====
# ArtCreator's spiral and wave (Apps/ArtCreator/ArtCreatorShapes.h): a spiral
# runs from its centre out to its outer end through its turns; a wave starts
# on its axis at the box's left edge, ends at its right edge, stays inside the
# box, and its grip's length is the length of a full wave; an oscillating
# wave's crests fall to the lowest height and rise again; a speech bubble is
# one closed outline with its tail out to the tip from the side the tip lies
# beyond; a path is known as the spiral, wave or bubble it was made from, and
# an edited one is not. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ArtCreatorShapesTest...")
    add_executable(ArtCreatorShapesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ArtCreatorShapesTest.cpp
    )
    target_include_directories(ArtCreatorShapesTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/ArtCreator
    )
    target_compile_features(ArtCreatorShapesTest PRIVATE cxx_std_20)
    target_link_libraries(ArtCreatorShapesTest PRIVATE UltraCanvas)
    set_target_properties(ArtCreatorShapesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ArtCreatorShapesTest COMMAND ArtCreatorShapesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ArtCreatorShapesTest")
else()
    message(STATUS "  ArtCreatorShapesTest skipped (UltraCanvas target not present)")
endif()

# ===== DROPDOWN KEYBOARD TEST =====
# Down / Up / Return choose an item of an open dropdown; Escape keeps the
# choice. The dropdown takes the keyboard focus (Tab, a click, Down / Space to
# open), keeps it while its list is open, and SetAcceptsFocus(false) leaves it
# out of the Tab order.
# Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building DropdownKeyboardTest...")
    add_executable(DropdownKeyboardTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DropdownKeyboardTest.cpp
    )
    target_include_directories(DropdownKeyboardTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DropdownKeyboardTest PRIVATE cxx_std_20)
    target_link_libraries(DropdownKeyboardTest PRIVATE UltraCanvas)
    set_target_properties(DropdownKeyboardTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DropdownKeyboardTest COMMAND DropdownKeyboardTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DropdownKeyboardTest")
else()
    message(STATUS "  DropdownKeyboardTest skipped (UltraCanvas target not present)")
endif()

# ===== SPACE WITH A MODIFIER TEST =====
# Super+Space (the next keyboard layout), Ctrl+Space and Alt+Space leave the
# focused element alone; Space alone still ticks, opens and picks. Every
# element that acts on Space.
# Opens a window, so it skips itself without a DISPLAY.
# Uses these widgets' typed API: only with them compiled into the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "ProfilePicture" IN_LIST uc_widgets_in AND "VectorCanvas" IN_LIST uc_widgets_in AND
   "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building SpaceWithModifierTest...")
    add_executable(SpaceWithModifierTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpaceWithModifierTest.cpp
    )
    target_include_directories(SpaceWithModifierTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpaceWithModifierTest PRIVATE cxx_std_20)
    target_link_libraries(SpaceWithModifierTest PRIVATE UltraCanvas)
    set_target_properties(SpaceWithModifierTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpaceWithModifierTest COMMAND SpaceWithModifierTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpaceWithModifierTest")
else()
    message(STATUS "  SpaceWithModifierTest skipped (needs the core with ProfilePicture, VectorCanvas and MediaViewer in it)")
endif()

# ===== SPINNER DROPDOWN TEST =====
# The spinner as an editable combo box (SpinnerLayout::DropdownRight): its
# arrow and Alt+Down open the list of values given, the field takes any other
# and applies it as it is typed, Escape takes it back.
# Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building SpinnerDropdownTest...")
    add_executable(SpinnerDropdownTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpinnerDropdownTest.cpp
    )
    target_include_directories(SpinnerDropdownTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpinnerDropdownTest PRIVATE cxx_std_20)
    target_link_libraries(SpinnerDropdownTest PRIVATE UltraCanvas)
    set_target_properties(SpinnerDropdownTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpinnerDropdownTest COMMAND SpinnerDropdownTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpinnerDropdownTest")
else()
    message(STATUS "  SpinnerDropdownTest skipped (UltraCanvas target not present)")
endif()

# ===== SAVE SETTINGS PREVIEW TEST =====
# The save settings' preview shows the pixels the export writes, and a setting
# another one switches off (Quality while Lossless is on) is greyed out.
# Opens windows, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building SaveSettingsPreviewTest...")
    add_executable(SaveSettingsPreviewTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SaveSettingsPreviewTest.cpp
    )
    target_include_directories(SaveSettingsPreviewTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SaveSettingsPreviewTest PRIVATE cxx_std_20)
    target_link_libraries(SaveSettingsPreviewTest PRIVATE UltraCanvas)
    set_target_properties(SaveSettingsPreviewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SaveSettingsPreviewTest COMMAND SaveSettingsPreviewTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SaveSettingsPreviewTest")
else()
    message(STATUS "  SaveSettingsPreviewTest skipped (UltraCanvas target not present)")
endif()

# ===== FILE DIALOG TEST =====
# The name a Save hands back (the chosen type's extension, always run), and
# the dialog itself: the Up arrow and view glyphs centred in their buttons,
# the listing without the Filer's hover icon menu, Save's naming and its
# "Replace it?" question. That part reads the composited window pixels back
# and skips itself without a DISPLAY (CI's virtual-display step sets
# ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where a skip fails instead).
if(TARGET UltraCanvas)
    message(STATUS "  Building FileDialogTest...")
    add_executable(FileDialogTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileDialogTest.cpp
    )
    target_include_directories(FileDialogTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileDialogTest PRIVATE cxx_std_20)
    target_link_libraries(FileDialogTest PRIVATE UltraCanvas)
    set_target_properties(FileDialogTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileDialogTest COMMAND FileDialogTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileDialogTest")
else()
    message(STATUS "  FileDialogTest skipped (UltraCanvas target not present)")
endif()

# ===== INSTALLED FONTS TEST =====
# The installed fonts' catalogue (UltraCanvasInstalledFonts.h): families,
# styles, formats, symbol fonts, the hidden families left out. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building InstalledFontsTest...")
    add_executable(InstalledFontsTest ${CMAKE_CURRENT_SOURCE_DIR}/InstalledFontsTest.cpp)
    target_include_directories(InstalledFontsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(InstalledFontsTest PRIVATE cxx_std_20)
    target_link_libraries(InstalledFontsTest PRIVATE UltraCanvas)
    set_target_properties(InstalledFontsTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME InstalledFontsTest COMMAND InstalledFontsTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: InstalledFontsTest")
endif()

# ===== FONT PICKER ELEMENT TEST =====
# UltraCanvasFontPicker on a window, read back from the composited pixels:
# the sections, the names in their own fonts, the styles list, typing to
# jump. ULTRACANVAS_SCREENSHOT_DIR=<dir> writes PPM screenshots. Skips itself
# without a DISPLAY; CI runs it under Xvfb (the framework window tests).
if(TARGET UltraCanvas)
    message(STATUS "  Building FontPickerElementTest...")
    add_executable(FontPickerElementTest ${CMAKE_CURRENT_SOURCE_DIR}/FontPickerElementTest.cpp)
    target_include_directories(FontPickerElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(FontPickerElementTest PRIVATE cxx_std_20)
    target_link_libraries(FontPickerElementTest PRIVATE UltraCanvas)
    set_target_properties(FontPickerElementTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME FontPickerElementTest COMMAND FontPickerElementTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontPickerElementTest")
endif()

# ===== TOOL PANEL STACK ELEMENT TEST =====
# UltraCanvasToolPanelStack on a window, driven through the application: open
# and closed panels, the order (SetOrder, a dragged header, Ctrl+Up/Down),
# the saved state, context panels that do not move the panel under the
# pointer, the rail and its flyout (Escape one level), the keyboard and the
# tool rows' setters. ULTRACANVAS_SCREENSHOT_DIR=<dir> writes PPM screenshots.
# Skips itself without a DISPLAY; CI runs it under Xvfb (the framework window
# tests).
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolPanelStackElementTest...")
    add_executable(ToolPanelStackElementTest ${CMAKE_CURRENT_SOURCE_DIR}/ToolPanelStackElementTest.cpp)
    target_include_directories(ToolPanelStackElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(ToolPanelStackElementTest PRIVATE cxx_std_20)
    target_link_libraries(ToolPanelStackElementTest PRIVATE UltraCanvas)
    set_target_properties(ToolPanelStackElementTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ToolPanelStackElementTest COMMAND ToolPanelStackElementTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolPanelStackElementTest")
endif()

# ===== TEXT METRICS SCREENSHOT TEST =====
# Cap-height centring, level indicators, crisp 1px borders and a caret that
# spans the text's line box, read back from the composited pixels. It is also
# the screenshot fixture for that change: ULTRACANVAS_SCREENSHOT_DIR=<dir>
# makes it write the window as PPM files. Skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextMetricsScreenshotTest...")
    add_executable(TextMetricsScreenshotTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextMetricsScreenshotTest.cpp
    )
    target_include_directories(TextMetricsScreenshotTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextMetricsScreenshotTest PRIVATE cxx_std_20)
    target_link_libraries(TextMetricsScreenshotTest PRIVATE UltraCanvas)
    set_target_properties(TextMetricsScreenshotTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextMetricsScreenshotTest COMMAND TextMetricsScreenshotTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextMetricsScreenshotTest")
else()
    message(STATUS "  TextMetricsScreenshotTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRATEXTER MARKDOWN SPELL RANGE TEST =====
# The scanner that keeps fenced code, link targets and math out of UltraTexter's
# spell check has no framework or editor dependency, so the test builds from
# that one source file.
message(STATUS "  Building TexterMarkdownSpellRangesTest...")

add_executable(TexterMarkdownSpellRangesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TexterMarkdownSpellRangesTest.cpp
    ${ULTRACANVAS_ROOT}/Apps/Texter/UltraCanvasMarkdownSpellRanges.cpp
)
target_include_directories(TexterMarkdownSpellRangesTest PRIVATE
    ${ULTRACANVAS_ROOT}/Apps/Texter)
target_compile_features(TexterMarkdownSpellRangesTest PRIVATE cxx_std_20)
set_target_properties(TexterMarkdownSpellRangesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TexterMarkdownSpellRangesTest COMMAND TexterMarkdownSpellRangesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TexterMarkdownSpellRangesTest")

# ===== MARKDOWN LINE FORMAT TEST =====
# UltraCanvasMarkdownLineFormat.h: list, quote and heading markers switched on,
# off and for one another, as the buttons of UltraTexter's Markdown toolbar do.
# It has no framework dependency, so the test builds from that one source file.
message(STATUS "  Building MarkdownLineFormatTest...")

add_executable(MarkdownLineFormatTest
    ${CMAKE_CURRENT_SOURCE_DIR}/MarkdownLineFormatTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasMarkdownLineFormat.cpp
)
target_include_directories(MarkdownLineFormatTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(MarkdownLineFormatTest PRIVATE cxx_std_20)
set_target_properties(MarkdownLineFormatTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME MarkdownLineFormatTest COMMAND MarkdownLineFormatTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: MarkdownLineFormatTest")

# ===== MARKDOWN INLINE FORMAT TEST =====
# UltraCanvasMarkdownInlineFormat.h: what is read as bold, italic, ... in a
# Markdown line, and what switching one on and off does to it, over every
# selection of a set of lines. No window: it runs without a display.
if(TARGET UltraCanvas)
    message(STATUS "  Building MarkdownInlineFormatTest...")
    add_executable(MarkdownInlineFormatTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MarkdownInlineFormatTest.cpp
    )
    target_include_directories(MarkdownInlineFormatTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MarkdownInlineFormatTest PRIVATE cxx_std_20)
    target_link_libraries(MarkdownInlineFormatTest PRIVATE UltraCanvas)
    set_target_properties(MarkdownInlineFormatTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MarkdownInlineFormatTest COMMAND MarkdownInlineFormatTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MarkdownInlineFormatTest")
else()
    message(STATUS "  MarkdownInlineFormatTest skipped (UltraCanvas target not present)")
endif()

# ===== LANGUAGE DETECT TEST =====
# DetectLanguageFromContent (UltraCanvasLanguageDetect.h): the language of text
# with no file name, as UltraTexter uses for a paste into a new tab. It has no
# framework dependency, so the test builds from that one source file.
message(STATUS "  Building LanguageDetectTest...")

add_executable(LanguageDetectTest
    ${CMAKE_CURRENT_SOURCE_DIR}/LanguageDetectTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasLanguageDetect.cpp
)
target_include_directories(LanguageDetectTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(LanguageDetectTest PRIVATE cxx_std_20)
set_target_properties(LanguageDetectTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME LanguageDetectTest COMMAND LanguageDetectTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: LanguageDetectTest")

# ===== PATH UTF-8 TEST =====
# UltraCanvasPathUtf8.h: the UTF-8 <-> UTF-16 conversion every Windows file
# name goes through (PathToUtf8 / PathFromUtf8 / OpenFileUtf8). Header-only,
# so the test links nothing.
message(STATUS "  Building PathUtf8Test...")
add_executable(PathUtf8Test ${CMAKE_CURRENT_SOURCE_DIR}/PathUtf8Test.cpp)
target_include_directories(PathUtf8Test PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(PathUtf8Test PRIVATE cxx_std_17)
set_target_properties(PathUtf8Test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME PathUtf8Test COMMAND PathUtf8Test
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: PathUtf8Test")

# ===== PER-USER DATA FOLDER TEST =====
# UltraCanvasDataFolder.h: each platform's rule for the application data
# folder, the folders earlier versions used, and moving one into place once.
# Header-only, so the test links nothing.
message(STATUS "  Building DataFolderTest...")
add_executable(DataFolderTest ${CMAKE_CURRENT_SOURCE_DIR}/DataFolderTest.cpp)
target_include_directories(DataFolderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(DataFolderTest PRIVATE cxx_std_17)
set_target_properties(DataFolderTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME DataFolderTest COMMAND DataFolderTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: DataFolderTest")

# ===== VIDEO TIMELINE MODEL TEST =====
# The model behind UltraCanvasVideoTimeline (UltraCanvasVideoTimelineModel.h):
# derived starts on a magnetic track, splitting, trimming, moving, deleting,
# duplicating, the ruler's steps, timecode and snapping. The model has no
# framework dependency, so the test compiles its source directly and links
# nothing; it runs without a display.
message(STATUS "  Building VideoTimelineModelTest...")
add_executable(VideoTimelineModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VideoTimelineModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasVideoTimelineModel.cpp
)
target_include_directories(VideoTimelineModelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VideoTimelineModelTest PRIVATE cxx_std_20)
set_target_properties(VideoTimelineModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VideoTimelineModelTest COMMAND VideoTimelineModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VideoTimelineModelTest")

# ===== VIDEO FILE INFO TEST =====
# ReadVideoFileInfo (UltraCanvasVideoFileInfo.h): MP4, fragmented MP4, WebM and
# AVI headers built in memory, read back, and the formatting helpers. The
# reader has no framework dependency, so the test compiles its source directly
# and links nothing; it needs no media assets and no display.
message(STATUS "  Building VideoFileInfoTest...")
add_executable(VideoFileInfoTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VideoFileInfoTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasVideoFileInfo.cpp
)
target_include_directories(VideoFileInfoTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VideoFileInfoTest PRIVATE cxx_std_20)
set_target_properties(VideoFileInfoTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VideoFileInfoTest COMMAND VideoFileInfoTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VideoFileInfoTest")

# ===== THEME TEST =====
# UltraCanvasTheme without a display: the presets, element roles, the
# current theme, and the timeline's and the timecode field's FromTheme.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraCanvasThemeTest...")
    add_executable(UltraCanvasThemeTest ${CMAKE_CURRENT_SOURCE_DIR}/UltraCanvasThemeTest.cpp)
    target_include_directories(UltraCanvasThemeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(UltraCanvasThemeTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(UltraCanvasThemeTest PRIVATE cxx_std_20)
    get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    # The timeline's, the album's, the palette manager's and the slideshow's
    # FromTheme only with them compiled in (a lean core builds them as runtime modules).
    foreach(uc_pair IN ITEMS VideoTimeline:VIDEO_TIMELINE Album:ALBUM ColorPaletteManager:COLOR_PALETTE_MANAGER Slideshow:SLIDESHOW)
        string(REPLACE ":" ";" uc_pair "${uc_pair}")
        list(GET uc_pair 0 uc_key)
        list(GET uc_pair 1 uc_macro)
        if(uc_key IN_LIST uc_widgets_in)
            target_compile_definitions(UltraCanvasThemeTest PRIVATE UC_TEST_HAS_${uc_macro}=1)
        else()
            target_compile_definitions(UltraCanvasThemeTest PRIVATE UC_TEST_HAS_${uc_macro}=0)
        endif()
    endforeach()
    # The clipboard history's rows (ClipboardRowStyle) live in their own library.
    if(TARGET UltraClipboardHistory)
        target_link_libraries(UltraCanvasThemeTest PRIVATE UltraClipboardHistory)
        target_compile_definitions(UltraCanvasThemeTest PRIVATE UC_TEST_HAS_CLIPBOARD_VIEW=1)
    else()
        target_compile_definitions(UltraCanvasThemeTest PRIVATE UC_TEST_HAS_CLIPBOARD_VIEW=0)
    endif()
    set_target_properties(UltraCanvasThemeTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME UltraCanvasThemeTest COMMAND UltraCanvasThemeTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraCanvasThemeTest")
endif()

# ===== VAULT APPS THEME TEST =====
# UltraPassword's and UltraAuthenticator's colours (their Theme.h) under the
# four looks without a display: every text readable on its surface, an open
# window following a change.
if(TARGET UltraCanvas)
    message(STATUS "  Building VaultAppsThemeTest...")
    add_executable(VaultAppsThemeTest ${CMAKE_CURRENT_SOURCE_DIR}/VaultAppsThemeTest.cpp)
    target_include_directories(VaultAppsThemeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../Apps/UltraPassword)
    target_link_libraries(VaultAppsThemeTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(VaultAppsThemeTest PRIVATE cxx_std_20)
    set_target_properties(VaultAppsThemeTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME VaultAppsThemeTest COMMAND VaultAppsThemeTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VaultAppsThemeTest")
endif()

# ===== HOST APPEARANCE TEST =====
# UltraCanvasHostAppearance.h without a display: the default, the raw-value
# conversions of the Windows backend, the ULTRACANVAS_HOST_APPEARANCE
# override, the report line, equality.
if(TARGET UltraCanvas)
    message(STATUS "  Building HostAppearanceTest...")
    add_executable(HostAppearanceTest ${CMAKE_CURRENT_SOURCE_DIR}/HostAppearanceTest.cpp)
    target_include_directories(HostAppearanceTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(HostAppearanceTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(HostAppearanceTest PRIVATE cxx_std_20)
    set_target_properties(HostAppearanceTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME HostAppearanceTest COMMAND HostAppearanceTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: HostAppearanceTest")
endif()

if(TARGET UltraCanvas)
    message(STATUS "  Building SettingsWatcherTest...")
    add_executable(SettingsWatcherTest ${CMAKE_CURRENT_SOURCE_DIR}/SettingsWatcherTest.cpp)
    target_include_directories(SettingsWatcherTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(SettingsWatcherTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(SettingsWatcherTest PRIVATE cxx_std_20)
    set_target_properties(SettingsWatcherTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME SettingsWatcherTest COMMAND SettingsWatcherTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SettingsWatcherTest")
endif()

# ===== ULTRALOCALISATION TEST =====
# The localisation module over a temporary catalogue tree: the three
# layers, the override folder, the fallback walk, plurals, Language.conf,
# the language choice, the handlers. No display.
if(TARGET UltraLocalisation)
    message(STATUS "  Building UltraLocalisationTest...")
    add_executable(UltraLocalisationTest ${CMAKE_CURRENT_SOURCE_DIR}/UltraLocalisationTest.cpp)
    target_include_directories(UltraLocalisationTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(UltraLocalisationTest PRIVATE UltraLocalisation)
    target_compile_features(UltraLocalisationTest PRIVATE cxx_std_20)
    set_target_properties(UltraLocalisationTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME UltraLocalisationTest COMMAND UltraLocalisationTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraLocalisationTest")

    # The order of names: accents with their letter, each language's own letters,
    # numbers by value, and that it is an order at all.
    message(STATUS "  Building TextOrderTest...")
    add_executable(TextOrderTest ${CMAKE_CURRENT_SOURCE_DIR}/TextOrderTest.cpp)
    target_include_directories(TextOrderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(TextOrderTest PRIVATE UltraLocalisation)
    target_compile_features(TextOrderTest PRIVATE cxx_std_20)
    set_target_properties(TextOrderTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME TextOrderTest COMMAND TextOrderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextOrderTest")
endif()

# ===== GROUP BOX TITLE TEST =====
# A title too long for its box ends in an ellipsis before the frame or the
# first button at its right. Drawn without a window; no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building GroupBoxTitleTest...")
    add_executable(GroupBoxTitleTest ${CMAKE_CURRENT_SOURCE_DIR}/GroupBoxTitleTest.cpp)
    target_include_directories(GroupBoxTitleTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(GroupBoxTitleTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(GroupBoxTitleTest PRIVATE cxx_std_20)
    set_target_properties(GroupBoxTitleTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME GroupBoxTitleTest COMMAND GroupBoxTitleTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: GroupBoxTitleTest")
endif()

# ===== DATE PICKER LANGUAGE TEST =====
# The calendar view's weekday and month names follow the language: from
# the standard set at construction, again on a switch, never once the
# application set its own; the hints of the date, range and time pickers
# too. Nothing is shown; no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building DatePickerLanguageTest...")
    add_executable(DatePickerLanguageTest ${CMAKE_CURRENT_SOURCE_DIR}/DatePickerLanguageTest.cpp)
    target_include_directories(DatePickerLanguageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(DatePickerLanguageTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(DatePickerLanguageTest PRIVATE cxx_std_20)
    set_target_properties(DatePickerLanguageTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME DatePickerLanguageTest COMMAND DatePickerLanguageTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DatePickerLanguageTest")
endif()

# ===== SYSTEM LANGUAGE TEST =====
# UltraCanvasSystemLanguage.h without a desktop: the POSIX locale and
# LANGUAGE rules, the canonical spelling of a tag, and the live detector.
if(TARGET UltraCanvas)
    message(STATUS "  Building SystemLanguageTest...")
    add_executable(SystemLanguageTest ${CMAKE_CURRENT_SOURCE_DIR}/SystemLanguageTest.cpp)
    target_include_directories(SystemLanguageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(SystemLanguageTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(SystemLanguageTest PRIVATE cxx_std_20)
    set_target_properties(SystemLanguageTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME SystemLanguageTest COMMAND SystemLanguageTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SystemLanguageTest")
endif()

# ===== SYSTEM FONT TEST =====
# UltraCanvasSystemFont.h's parsers: the GTK / Pango font name, the
# kdeglobals entry and the .ini reader. Header-only; no display.
message(STATUS "  Building SystemFontTest...")
add_executable(SystemFontTest ${CMAKE_CURRENT_SOURCE_DIR}/SystemFontTest.cpp)
target_include_directories(SystemFontTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SystemFontTest PRIVATE cxx_std_20)
set_target_properties(SystemFontTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
add_test(NAME SystemFontTest COMMAND SystemFontTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SystemFontTest")

# ===== LINUX SYSTEM FONT TEST =====
# LinuxFonts::DetectSystemFontStyle against a made-up config home, without a
# display: no desktop session and no files gives the bundled Ubuntu 12 (the
# GNOME schema's compiled default must not reach a CI runner under Xvfb),
# settings.ini and kdeglobals are read, a KDE session reads kdeglobals first.
# Compiled from the backend's source with GIO, as the core links it.
if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LSF_GIO QUIET gio-2.0)
    endif()
    if(LSF_GIO_FOUND)
        message(STATUS "  Building LinuxSystemFontTest...")
        add_executable(LinuxSystemFontTest
            ${CMAKE_CURRENT_SOURCE_DIR}/LinuxSystemFontTest.cpp
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxSystemFont.cpp
        )
        target_include_directories(LinuxSystemFontTest PRIVATE
            ${ULTRACANVAS_INCLUDE_DIR}
            ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux
            ${LSF_GIO_INCLUDE_DIRS})
        target_link_directories(LinuxSystemFontTest PRIVATE ${LSF_GIO_LIBRARY_DIRS})
        target_link_libraries(LinuxSystemFontTest PRIVATE ${LSF_GIO_LIBRARIES})
        target_compile_features(LinuxSystemFontTest PRIVATE cxx_std_20)
        set_target_properties(LinuxSystemFontTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        add_test(NAME LinuxSystemFontTest COMMAND LinuxSystemFontTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
        message(STATUS "    Test registered: LinuxSystemFontTest")
    else()
        message(STATUS "  LinuxSystemFontTest skipped (gio-2.0 not found)")
    endif()
endif()

# ===== LINUX HOST APPEARANCE TEST =====
# LinuxHostAppearance::Detect against a made-up config home, without a
# display or a desktop session: the default where nothing answers (what a
# CI runner under Xvfb must see), settings.ini and kdeglobals read, a KDE
# session reading kdeglobals first, an XSETTINGS property from the fetcher
# decoded, the portal not asked. Compiled from the backend's sources with
# GIO, as the core links it; the file watcher is the core's and stays out.
if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN AND LSF_GIO_FOUND)
    message(STATUS "  Building LinuxHostAppearanceTest...")
    add_executable(LinuxHostAppearanceTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LinuxHostAppearanceTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxHostAppearance.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxSystemFont.cpp
    )
    target_include_directories(LinuxHostAppearanceTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux
        ${LSF_GIO_INCLUDE_DIRS})
    target_link_directories(LinuxHostAppearanceTest PRIVATE ${LSF_GIO_LIBRARY_DIRS})
    target_link_libraries(LinuxHostAppearanceTest PRIVATE ${LSF_GIO_LIBRARIES})
    target_compile_features(LinuxHostAppearanceTest PRIVATE cxx_std_20)
    set_target_properties(LinuxHostAppearanceTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME LinuxHostAppearanceTest COMMAND LinuxHostAppearanceTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LinuxHostAppearanceTest")
endif()

# ===== VIDEO TIMELINE ELEMENT TEST =====
# UltraCanvasVideoTimeline in a real window: geometry, hit testing and the
# edits that mouse and key events turn into reported changes (trim with
# ripple, reorder, free-track move, blade split, marker, delete, drop, the
# ruler, the wheel). ULTRACANVAS_SCREENSHOT_DIR=<dir> makes it write the
# window as a PPM. Needs the framework and a display; skips itself without one.
# Uses the element's typed API, so only when VideoTimeline is compiled into the
# core (ULTRACANVAS_WIDGETS); ElementModulesTest covers the module build.
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "VideoTimeline" IN_LIST uc_widgets_in)
    message(STATUS "  Building VideoTimelineElementTest...")
    add_executable(VideoTimelineElementTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VideoTimelineElementTest.cpp
    )
    target_include_directories(VideoTimelineElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(VideoTimelineElementTest PRIVATE cxx_std_20)
    target_link_libraries(VideoTimelineElementTest PRIVATE UltraCanvas)
    set_target_properties(VideoTimelineElementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VideoTimelineElementTest COMMAND VideoTimelineElementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VideoTimelineElementTest")
else()
    message(STATUS "  VideoTimelineElementTest skipped (UltraCanvas target not present, or VideoTimeline not compiled in)")
endif()

# ===== FILE PREVIEWS TEST =====
# The preview provider registry (UltraCanvasFilePreviews.h): extensions in any
# case or dot and paths by their last extension, replacement by name, the later
# of two providers winning, unavailable and throwing providers, queries from
# several threads while another registers; the built-in providers' extensions;
# and a Word document's and a PowerPoint deck's text preview through the Filer,
# which reaches them only through the registry. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilePreviewsTest...")
    add_executable(FilePreviewsTest ${CMAKE_CURRENT_SOURCE_DIR}/FilePreviewsTest.cpp)
    target_include_directories(FilePreviewsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FilePreviewsTest PRIVATE cxx_std_20)
    target_compile_definitions(FilePreviewsTest PRIVATE
        FILEPREVIEWS_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(FilePreviewsTest PRIVATE UltraCanvas)
    set_target_properties(FilePreviewsTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME FilePreviewsTest COMMAND FilePreviewsTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FilePreviewsTest")
endif()

# ===== TEXT RENDER THREADS TEST =====
# Text drawn on five threads at once must not crash. Defined in
# TextRenderThreadsTests.cmake, which the top level also includes on its own
# (ULTRACANVAS_BUILD_TEXT_RENDER_TESTS) where BUILD_TESTS is off - the Windows
# and macOS CI rows.
include(${CMAKE_CURRENT_SOURCE_DIR}/TextRenderThreadsTests.cmake)

# ===== PROGRESS TIME LEFT TEST =====
# The progress window's time left, from the whole run so far (items and bytes
# done, the time it took) - a copy of 44 000 small files no longer reads
# anything from seconds to hours. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ProgressTimeLeftTest...")
    add_executable(ProgressTimeLeftTest ${CMAKE_CURRENT_SOURCE_DIR}/ProgressTimeLeftTest.cpp)
    target_include_directories(ProgressTimeLeftTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ProgressTimeLeftTest PRIVATE cxx_std_20)
    target_link_libraries(ProgressTimeLeftTest PRIVATE UltraCanvas)
    set_target_properties(ProgressTimeLeftTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ProgressTimeLeftTest COMMAND ProgressTimeLeftTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ProgressTimeLeftTest")
endif()

# ===== ELEMENT MODULES TEST =====
# The selectable widgets (ULTRACANVAS_WIDGETS) and charts (ULTRACANVAS_CHARTS)
# through the element registry, by type name: registered at startup when
# compiled into the core, or loaded from their runtime modules
# (ultracanvas-widget-<name>, ultracanvas-chart-<name>) in a lean build
# (-DULTRACANVAS_WIDGETS= with the applications that use the widgets off;
# ULTRACANVAS_CHARTS is empty by default without DemoApp). Loading a module also
# proves it carries the framework headers id the loader insists on. No display
# needed: it creates the elements, it never shows them.
if(TARGET UltraCanvas)
    message(STATUS "  Building ElementModulesTest...")
    add_executable(ElementModulesTest ${CMAKE_CURRENT_SOURCE_DIR}/ElementModulesTest.cpp)
    target_include_directories(ElementModulesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ElementModulesTest PRIVATE cxx_std_20)
    target_link_libraries(ElementModulesTest PRIVATE UltraCanvas)
    # type:category:key:module-target - a type is expected when its key is
    # compiled in or its module target is built (not on a Windows static core).
    set(uc_elements
        video-timeline:Widget:VideoTimeline:ultracanvas-widget-video-timeline
        slideshow:Widget:Slideshow:ultracanvas-widget-slideshow
        album:Widget:Album:ultracanvas-widget-album
        color-palette-manager:Widget:ColorPaletteManager:ultracanvas-widget-color-palette-manager
        vector-canvas:Widget:VectorCanvas:ultracanvas-widget-vector-canvas
        media-viewer:Widget:MediaViewer:ultracanvas-widget-media-viewer
        profile-picture:Widget:ProfilePicture:ultracanvas-widget-profile-picture
        profile-picture-editor:Widget:ProfilePicture:ultracanvas-widget-profile-picture
        parallel-coordinate-chart:Chart:ParallelCoordinate:ultracanvas-chart-parallel-coordinate)
    get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    set(uc_compiled_in ${uc_widgets_in})
    if(ULTRACANVAS_ENABLE_CHARTS AND ULTRACANVAS_CHARTS STREQUAL "all")
        list(APPEND uc_compiled_in ParallelCoordinate)
    elseif(ULTRACANVAS_ENABLE_CHARTS)
        list(APPEND uc_compiled_in ${ULTRACANVAS_CHARTS})
    endif()
    set(uc_expected "")
    set(uc_built_modules "")
    foreach(uc_entry IN LISTS uc_elements)
        string(REPLACE ":" ";" uc_entry "${uc_entry}")
        list(GET uc_entry 0 uc_type)
        list(GET uc_entry 1 uc_category)
        list(GET uc_entry 2 uc_key)
        list(GET uc_entry 3 uc_target)
        if(TARGET ${uc_target})
            list(APPEND uc_built_modules ${uc_target})
            string(APPEND uc_expected "${uc_type}:${uc_category},")
        elseif(uc_key IN_LIST uc_compiled_in)
            string(APPEND uc_expected "${uc_type}:${uc_category},")
        endif()
    endforeach()
    if(uc_built_modules)
        target_compile_definitions(ElementModulesTest PRIVATE
            UC_ELEMENT_MODULE_DIR="${CMAKE_BINARY_DIR}/Plugins/Elements")
        add_dependencies(ElementModulesTest ${uc_built_modules})
    endif()
    target_compile_definitions(ElementModulesTest PRIVATE UC_EXPECTED_ELEMENTS="${uc_expected}")
    # The modules resolve the core's symbols against the executable that
    # dlopens them (static core), as every other module host does.
    set_target_properties(ElementModulesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        ENABLE_EXPORTS ON)
    add_test(NAME ElementModulesTest COMMAND ElementModulesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ElementModulesTest")
endif()

# ===== TIMECODE FIELD ELEMENT TEST =====
# UltraCanvasTimecodeField in a real window: typing digits that fill from
# the right, commit, an invalid entry, Esc, relative entries, stepping a
# segment, Tab between segments, the maximum, a click on a segment, the
# readout variant. Needs the framework and a display; skips itself without one.
if(TARGET UltraCanvas)
    message(STATUS "  Building TimecodeFieldElementTest...")
    add_executable(TimecodeFieldElementTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TimecodeFieldElementTest.cpp
    )
    target_include_directories(TimecodeFieldElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TimecodeFieldElementTest PRIVATE cxx_std_20)
    target_link_libraries(TimecodeFieldElementTest PRIVATE UltraCanvas)
    set_target_properties(TimecodeFieldElementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TimecodeFieldElementTest COMMAND TimecodeFieldElementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TimecodeFieldElementTest")
else()
    message(STATUS "  TimecodeFieldElementTest skipped (UltraCanvas target not present)")
endif()

# ===== CLIPBOARD DIB TEST =====
# UltraCanvasClipboardDib: the CF_DIB / CF_DIBV5 <-> PNG conversion the
# Windows clipboard backend puts every image through. Byte work plus cairo's
# PNG codec, so it is tested here on Linux without a display.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(CLIPBOARDDIB_CAIRO QUIET cairo)
endif()
if(CLIPBOARDDIB_CAIRO_FOUND)
    message(STATUS "  Building ClipboardDibTest...")
    add_executable(ClipboardDibTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ClipboardDibTest.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasClipboardDib.cpp
    )
    target_include_directories(ClipboardDibTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CLIPBOARDDIB_CAIRO_INCLUDE_DIRS}
    )
    target_link_libraries(ClipboardDibTest PRIVATE ${CLIPBOARDDIB_CAIRO_LINK_LIBRARIES})
    target_compile_features(ClipboardDibTest PRIVATE cxx_std_20)
    set_target_properties(ClipboardDibTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ClipboardDibTest COMMAND ClipboardDibTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ClipboardDibTest")
endif()

# ===== HTMLREADER CORE OBJECTS =====
# The HTMLReader parse/CSS/resolve layer is framework-independent: std C++
# plus Trim() from UltraCanvasTextUtils.cpp, which is platform-free too. The
# tests that need it (HTMLReaderTest, EBookEngineTest, HTMLRichImportTest, the
# ones that compile UCRichDocument, whose FromHTML reads through the importer,
# and the fuzz smoke runs) link these objects instead of each listing the
# sources again, so the files compile once; the list itself is in
# HTMLReaderCoreSources.cmake, shared with the fuzz targets.
include(${CMAKE_CURRENT_SOURCE_DIR}/HTMLReaderCoreSources.cmake)
add_library(HTMLReaderTestCore OBJECT ${HTMLREADER_CORE_SOURCES})
target_include_directories(HTMLReaderTestCore PUBLIC ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(HTMLReaderTestCore PUBLIC cxx_std_20)

# ===== HTMLREADER FUZZING =====
# The parser and the CSS on hostile input: deterministic smoke runs in ctest
# on every build, and libFuzzer targets with ULTRACANVAS_BUILD_FUZZERS (clang).
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/Fuzz ${CMAKE_CURRENT_BINARY_DIR}/Fuzz)

# ===== HTML PAGE LOADER TEST =====
# HTML::PageLoader against a fake web: charsets, <base>, style sheets,
# resources, the scheme rules, leaving a page; no network, no UI library.
add_executable(HTMLPageLoaderTest ${CMAKE_CURRENT_SOURCE_DIR}/HTMLPageLoaderTest.cpp)
target_link_libraries(HTMLPageLoaderTest PRIVATE HTMLReaderTestCore)
set_target_properties(HTMLPageLoaderTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
add_test(NAME HTMLPageLoaderTest COMMAND HTMLPageLoaderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: HTMLPageLoaderTest")

# ===== HTMLREADER TEST =====
# Parser, CSS, selector matcher and style resolver, without the UI library.
message(STATUS "  Building HTMLReaderTest...")

add_executable(HTMLReaderTest
    ${CMAKE_CURRENT_SOURCE_DIR}/HTMLReaderTest.cpp
)
find_package(Threads REQUIRED)
target_link_libraries(HTMLReaderTest PRIVATE HTMLReaderTestCore Threads::Threads)
set_target_properties(HTMLReaderTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME HTMLReaderTest COMMAND HTMLReaderTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: HTMLReaderTest")

# ===== EBOOK ARCHIVE TEST =====
message(STATUS "  Building EBookArchiveTest...")

# miniz is C; the top-level project only declares C++.
enable_language(C)
# glibc's and bionic's 64-bit file calls for miniz, as UltraCanvas/CMakeLists.txt
# explains: without them it warns (#pragma message) in every test that compiles it.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(SOURCE ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
                 APPEND PROPERTY COMPILE_DEFINITIONS _LARGEFILE64_SOURCE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
    set_property(SOURCE ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
                 APPEND PROPERTY COMPILE_DEFINITIONS __USE_LARGEFILE64)
endif()

add_executable(EBookArchiveTest
    ${CMAKE_CURRENT_SOURCE_DIR}/EBookArchiveTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/EBookArchive.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
)
target_include_directories(EBookArchiveTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
)
target_compile_features(EBookArchiveTest PRIVATE cxx_std_20)
set_target_properties(EBookArchiveTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME EBookArchiveTest COMMAND EBookArchiveTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: EBookArchiveTest")

# ===== ZIP PACKAGE TEST =====
# UCZipPackageReader / Writer on a Thai-and-emoji path. Needs only the module
# and miniz; Windows CI compiles the same three files by hand.
message(STATUS "  Building ZipPackageTest...")
add_executable(ZipPackageTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ZipPackageTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasZipPackage.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
)
target_include_directories(ZipPackageTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
)
target_compile_features(ZipPackageTest PRIVATE cxx_std_20)
set_target_properties(ZipPackageTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ZipPackageTest COMMAND ZipPackageTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ZipPackageTest")

# ===== EBOOK ENGINE TEST =====
message(STATUS "  Building EBookEngineTest...")

add_executable(EBookEngineTest
    ${CMAKE_CURRENT_SOURCE_DIR}/EBookEngineTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/EPUBEngine.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/FB2Engine.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/MOBIEngine.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/TXTEngine.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/IEBookEngine.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook/EBookArchive.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
)
target_link_libraries(EBookEngineTest PRIVATE HTMLReaderTestCore)
target_include_directories(EBookEngineTest PRIVATE
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/eBook
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
)
set_target_properties(EBookEngineTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME EBookEngineTest COMMAND EBookEngineTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: EBookEngineTest")

# ===== WORD FORMATS TEST =====
# Round-trip test for the ODT/DOCX document module. Needs only the module
# sources + vendored miniz + system tinyxml2 — not the full UltraCanvas lib.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(TINYXML2_TEST tinyxml2)
endif()

# The .docx reader opens password-protected documents through
# UltraCanvasOfficeEncryption.cpp, and the .odt reader through
# UltraCanvasOdfEncryption.cpp, which sit on UltraCrypt. These tests link
# the uc-crypt archive rather than the UltraCrypt home: on a shared core the
# home is libUltraCanvas, which carries its own copy of the Word readers these
# tests compile from source.
set(WORD_ENCRYPTION_SOURCES ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasOfficeEncryption.cpp
                            ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasOdfEncryption.cpp)
if(TINYXML2_TEST_FOUND AND NOT TARGET uc-crypt)
    message(STATUS "  uc-crypt not built - WordFormatsTest and LaTeXDocumentTest disabled")
endif()

if(TINYXML2_TEST_FOUND AND TARGET uc-crypt)
    message(STATUS "  Building WordFormatsTest...")

    set(ULTRACANVAS_SRC_DIR "${ULTRACANVAS_ROOT}/UltraCanvas")
    add_executable(WordFormatsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WordFormatsTest.cpp
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasZipPackage.cpp
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasRichDocument.cpp
        # The editing core is UI-free, so the edit-then-save round trip an
        # application performs can be covered here without the UI stack.
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasRichDocumentEditor.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasWordDocumentIO.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasOdtFormat.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasDocxFormat.cpp
        # an SVG picture's PNG copy without the image pipeline
        ${CMAKE_CURRENT_SOURCE_DIR}/OfficeSvgPngCopyStandIn.cpp
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasDrawingML.cpp
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasOdfChart.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasDocLegacyFormat.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasOfficeArt.cpp
        ${ULTRACANVAS_SRC_DIR}/core/UltraCanvasCompoundFile.cpp
        ${WORD_ENCRYPTION_SOURCES}
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasMathToLatex.cpp
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word/UltraCanvasSymbolFonts.cpp
        # UCWordDocumentIO dispatches .tex to the LaTeX document reader
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.cpp
        ${ULTRACANVAS_SRC_DIR}/third_party/miniz/miniz.c
        # UCRichDocument::FromHTML reads through the HTMLReader's importer;
        # HTMLReaderTestCore brings the parser, the cascade and Trim().
        ${ULTRACANVAS_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
    )
    target_link_libraries(WordFormatsTest PRIVATE HTMLReaderTestCore uc-crypt)
    target_include_directories(WordFormatsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        # the module's internal helpers (symbol-font mapping) are tested too
        ${ULTRACANVAS_SRC_DIR}/Plugins/Documents/Word
        ${ULTRACANVAS_SRC_DIR}/third_party/miniz
        ${TINYXML2_TEST_INCLUDE_DIRS}
    )
    target_link_libraries(WordFormatsTest PRIVATE ${TINYXML2_TEST_LIBRARIES})
    target_compile_definitions(WordFormatsTest PRIVATE
        WORDTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    target_compile_features(WordFormatsTest PRIVATE cxx_std_20)
    set_target_properties(WordFormatsTest PROPERTIES
        OUTPUT_NAME "WordFormatsTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME WordFormatsTest
        COMMAND WordFormatsTest ${CMAKE_BINARY_DIR}/wordformats-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: WordFormatsTest")
else()
    message(STATUS "  tinyxml2 not found - WordFormatsTest disabled")
endif()

# ===== PIXELFX METADATA DECODE TEST =====
# The IPTC-IIM and XMP decoders behind the media viewer's Details panel. Plain
# C++ and tinyxml2, no libvips, so it builds from the one source file.
if(TINYXML2_TEST_FOUND)
    message(STATUS "  Building PixelFXMetadataDecodeTest...")
    add_executable(PixelFXMetadataDecodeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PixelFXMetadataDecodeTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/PixelFX/PixelFXMetadataDecode.cpp
    )
    target_include_directories(PixelFXMetadataDecodeTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${TINYXML2_TEST_INCLUDE_DIRS}
    )
    target_link_directories(PixelFXMetadataDecodeTest PRIVATE ${TINYXML2_TEST_LIBRARY_DIRS})
    target_link_libraries(PixelFXMetadataDecodeTest PRIVATE ${TINYXML2_TEST_LIBRARIES})
    target_compile_features(PixelFXMetadataDecodeTest PRIVATE cxx_std_20)
    set_target_properties(PixelFXMetadataDecodeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PixelFXMetadataDecodeTest COMMAND PixelFXMetadataDecodeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PixelFXMetadataDecodeTest")
endif()

# ===== SCANNED PAGE TEST =====
# A scanned page as a picture (UltraCanvasIODeviceScannerImage), how far it is
# turned and where the sheet lies (PixelFX::Page), on pages drawn in the test.
if(TARGET UltraCanvas AND LIBVIPS_FOUND)
    message(STATUS "  Building ScannedPageTest...")
    add_executable(ScannedPageTest ${CMAKE_CURRENT_SOURCE_DIR}/ScannedPageTest.cpp)
    target_include_directories(ScannedPageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScannedPageTest PRIVATE cxx_std_20)
    target_link_libraries(ScannedPageTest PRIVATE UltraCanvas)
    set_target_properties(ScannedPageTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScannedPageTest COMMAND ScannedPageTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScannedPageTest")
endif()

# ===== PIXELFX OWNED PIXELS TEST =====
# A picture made from pixels somebody else holds - a protected PDF's page, a
# raster layer - has pixels of its own: read after that memory is used again.
if(TARGET UltraCanvas AND LIBVIPS_FOUND)
    message(STATUS "  Building PixelFXOwnedPixelsTest...")
    add_executable(PixelFXOwnedPixelsTest ${CMAKE_CURRENT_SOURCE_DIR}/PixelFXOwnedPixelsTest.cpp)
    target_include_directories(PixelFXOwnedPixelsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PixelFXOwnedPixelsTest PRIVATE cxx_std_20)
    target_link_libraries(PixelFXOwnedPixelsTest PRIVATE UltraCanvas)
    target_compile_definitions(PixelFXOwnedPixelsTest PRIVATE
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_target_properties(PixelFXOwnedPixelsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PixelFXOwnedPixelsTest COMMAND PixelFXOwnedPixelsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PixelFXOwnedPixelsTest")
endif()

# ===== RASTER DOCUMENT RESOLUTION TEST =====
# The dots per inch and the ICC profile of a picture through UCRasterDocument:
# opened, saved in each format that holds them, in a project, turned, undone.
if(TARGET UltraCanvas AND LIBVIPS_FOUND)
    message(STATUS "  Building RasterDocumentResolutionTest...")
    add_executable(RasterDocumentResolutionTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RasterDocumentResolutionTest.cpp)
    target_include_directories(RasterDocumentResolutionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RasterDocumentResolutionTest PRIVATE cxx_std_20)
    target_link_libraries(RasterDocumentResolutionTest PRIVATE UltraCanvas)
    set_target_properties(RasterDocumentResolutionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RasterDocumentResolutionTest COMMAND RasterDocumentResolutionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RasterDocumentResolutionTest")
endif()

# ===== RICH TEXT EDITOR TEST =====
# UCRichDocumentEditor — the editing core behind UltraCanvasRichTextEdit:
# positions, text editing, run splitting/coalescing, character and paragraph
# formatting, structure, clipboard ranges and undo/redo. The editing core is
# UI-free by design, so this needs neither a display nor the UI stack.
message(STATUS "  Building RichTextEditorTest...")
add_executable(RichTextEditorTest
    ${CMAKE_CURRENT_SOURCE_DIR}/RichTextEditorTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocumentEditor.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocument.cpp
    # A rich paste (UCRichDocument::FromHTML) reads through the HTMLReader's
    # importer, on the HTMLReaderTestCore objects.
    ${ULTRACANVAS_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
)
target_link_libraries(RichTextEditorTest PRIVATE HTMLReaderTestCore)
target_include_directories(RichTextEditorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(RichTextEditorTest PRIVATE cxx_std_20)
set_target_properties(RichTextEditorTest PROPERTIES
    OUTPUT_NAME "RichTextEditorTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME RichTextEditorTest COMMAND RichTextEditorTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: RichTextEditorTest")

# ===== RICH DOCUMENT OUTLINE TEST =====
# The model side of the document navigator: the outline read from a
# UCRichDocument (headings by level, tables, pictures, charts, comments,
# bookmarks, notes, tracked changes), the outline following edits, and the
# heading sections the editing core moves, promotes and demotes with undo.
# UI-free, like the editing core: no display, no UI stack.
message(STATUS "  Building RichDocumentOutlineTest...")
add_executable(RichDocumentOutlineTest
    ${CMAKE_CURRENT_SOURCE_DIR}/RichDocumentOutlineTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocumentOutline.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocumentEditor.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocument.cpp
    ${ULTRACANVAS_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
)
target_link_libraries(RichDocumentOutlineTest PRIVATE HTMLReaderTestCore)
target_include_directories(RichDocumentOutlineTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(RichDocumentOutlineTest PRIVATE cxx_std_20)
set_target_properties(RichDocumentOutlineTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME RichDocumentOutlineTest COMMAND RichDocumentOutlineTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: RichDocumentOutlineTest")

# ===== HTML RICH IMPORT TEST =====
# HTML → UCRichDocument (HTMLRichDocumentImporter), the blocks' quote level
# and how the serializers and the editing core treat it - replying to and
# forwarding an HTML mail. Parser, resolver, model and editor are UI-free.
message(STATUS "  Building HTMLRichImportTest...")
add_executable(HTMLRichImportTest
    ${CMAKE_CURRENT_SOURCE_DIR}/HTMLRichImportTest.cpp
    ${ULTRACANVAS_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocumentEditor.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocument.cpp
)
target_link_libraries(HTMLRichImportTest PRIVATE HTMLReaderTestCore)
set_target_properties(HTMLRichImportTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME HTMLRichImportTest COMMAND HTMLRichImportTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: HTMLRichImportTest")

# ===== MIND MAP IO TEST =====
# ===== LATEX DOCUMENT TEST =====
# The LaTeX document-subset importer (UltraCanvasLaTeXDocumentReader →
# UCRichDocument): structure, text commands, macros, tables, references,
# math runs/blocks, diagnostics, Markdown/ODT round trips of the math model
# parts, format detection, and the shipped media/LaTex corpus. Needs the Word
# module sources (for UCWordDocumentIO) like WordFormatsTest, not the UI stack.
if(TINYXML2_TEST_FOUND AND TARGET uc-crypt)
    message(STATUS "  Building LaTeXDocumentTest...")
    add_executable(LaTeXDocumentTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LaTeXDocumentTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasZipPackage.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasRichDocument.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasWordDocumentIO.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasOdtFormat.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasDocxFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/OfficeSvgPngCopyStandIn.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasDrawingML.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasOdfChart.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasDocLegacyFormat.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasOfficeArt.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasCompoundFile.cpp
        ${WORD_ENCRYPTION_SOURCES}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasMathToLatex.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Documents/Word/UltraCanvasSymbolFonts.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
        # UCRichDocument::FromHTML reads through the HTMLReader's importer.
        ${ULTRACANVAS_CORE_DIR}/HTMLReader/HTMLRichDocumentImporter.cpp
    )
    target_link_libraries(LaTeXDocumentTest PRIVATE HTMLReaderTestCore uc-crypt)
    target_include_directories(LaTeXDocumentTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${TINYXML2_TEST_INCLUDE_DIRS}
    )
    target_link_libraries(LaTeXDocumentTest PRIVATE ${TINYXML2_TEST_LIBRARIES})
    # The shipped corpus, so a run from any directory finds it (ctest also
    # passes it explicitly).
    target_compile_definitions(LaTeXDocumentTest PRIVATE
        LATEXTEST_CORPUS_DIR="${ULTRACANVAS_ROOT}/media/LaTex"
    )
    target_compile_features(LaTeXDocumentTest PRIVATE cxx_std_20)
    set_target_properties(LaTeXDocumentTest PROPERTIES
        OUTPUT_NAME "LaTeXDocumentTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME LaTeXDocumentTest
        COMMAND LaTeXDocumentTest ${CMAKE_BINARY_DIR}/latexdocument-test-out ${ULTRACANVAS_ROOT}/media/LaTex
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: LaTeXDocumentTest")
else()
    message(STATUS "  tinyxml2 not found - LaTeXDocumentTest disabled")
endif()

# Interchange: Mermaid, FreeMind/Freeplane .mm, OPML, indented text, CSV, XMind
# content.json, SVG export and format sniffing. Checks round-trip fidelity and
# that a failed import leaves the caller's model untouched. Needs the same
# system tinyxml2 + vendored miniz/yyjson as WordFormatsTest, not the UI stack.
if(TINYXML2_TEST_FOUND)
    message(STATUS "  Building MindMapIOTest...")
    add_executable(MindMapIOTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MindMapIOTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasMindMapLayout.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasMindMapIO.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasZipPackage.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson/yyjson.c
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(MindMapIOTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${TINYXML2_TEST_INCLUDE_DIRS}
    )
    target_link_libraries(MindMapIOTest PRIVATE ${TINYXML2_TEST_LIBRARIES})
    target_compile_features(MindMapIOTest PRIVATE cxx_std_20)
    set_target_properties(MindMapIOTest PROPERTIES
        OUTPUT_NAME "MindMapIOTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME MindMapIOTest
        COMMAND MindMapIOTest
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: MindMapIOTest")
else()
    message(STATUS "  tinyxml2 not found - MindMapIOTest disabled")
endif()


# ===== SPREADSHEET ODS FORMULA TEST =====
# Regression test for translating OpenDocument (ODS) formula references into the
# engine's native A1 syntax and tokenizing them. Header-only: exercises the real
# OdsFormulaToNative() and FormulaTokenizer with no UI stack and no link deps.
message(STATUS "  Building SpreadsheetOdsFormulaTest...")
add_executable(SpreadsheetOdsFormulaTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetOdsFormulaTest.cpp
)
target_link_libraries(SpreadsheetOdsFormulaTest PRIVATE UltraCanvas)
target_include_directories(SpreadsheetOdsFormulaTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetOdsFormulaTest PRIVATE cxx_std_20)
set_target_properties(SpreadsheetOdsFormulaTest PROPERTIES
    OUTPUT_NAME "SpreadsheetOdsFormulaTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetOdsFormulaTest
    COMMAND SpreadsheetOdsFormulaTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetOdsFormulaTest")

# ===== SPREADSHEET NUMBER FORMAT TEST =====
# Regression test for currency/percentage/date display formatting and the
# DateTimeValue date round-trip: the real SpreadsheetCell / NumberFormat /
# DateTimeValue. Linked against the library: a cell writes its value through
# UltraCanvasSpreadsheetNumberFormat.cpp.
message(STATUS "  Building SpreadsheetNumberFormatTest...")
add_executable(SpreadsheetNumberFormatTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetNumberFormatTest.cpp
)
target_include_directories(SpreadsheetNumberFormatTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetNumberFormatTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetNumberFormatTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetNumberFormatTest PROPERTIES
    OUTPUT_NAME "SpreadsheetNumberFormatTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetNumberFormatTest
    COMMAND SpreadsheetNumberFormatTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetNumberFormatTest")

# ===== SPREADSHEET COLUMN SIZING TEST =====
# Regression test for column widths taken from an imported document (ODF/OOXML
# length conversion) and for the auto-width pass that fits the columns a file
# did not size. Exercises the real SpreadsheetSheet with no UI stack.
message(STATUS "  Building SpreadsheetColumnSizingTest...")
add_executable(SpreadsheetColumnSizingTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetColumnSizingTest.cpp
)
target_include_directories(SpreadsheetColumnSizingTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetColumnSizingTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetColumnSizingTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetColumnSizingTest PROPERTIES
    OUTPUT_NAME "SpreadsheetColumnSizingTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetColumnSizingTest
    COMMAND SpreadsheetColumnSizingTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetColumnSizingTest")

# ===== SPREADSHEET RANGE SORT TEST =====
# Sorting a selected block by one of its columns (the header sort buttons):
# the block's other columns move with the key column, and nothing outside the
# block moves. Exercises the real SpreadsheetSheet with no UI stack.
message(STATUS "  Building SpreadsheetRangeSortTest...")
add_executable(SpreadsheetRangeSortTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetRangeSortTest.cpp
)
target_include_directories(SpreadsheetRangeSortTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetRangeSortTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetRangeSortTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetRangeSortTest PROPERTIES
    OUTPUT_NAME "SpreadsheetRangeSortTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetRangeSortTest
    COMMAND SpreadsheetRangeSortTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetRangeSortTest")

# ===== SPREADSHEET AUTO-FILL TEST =====
# What dragging the fill handle writes: number series, "Item 1" counting on,
# copied formulas with shifted relative references, repeated patterns.
# Exercises the real SpreadsheetSheet with no UI stack.
message(STATUS "  Building SpreadsheetAutoFillTest...")
add_executable(SpreadsheetAutoFillTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetAutoFillTest.cpp
)
target_include_directories(SpreadsheetAutoFillTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetAutoFillTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetAutoFillTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetAutoFillTest PROPERTIES
    OUTPUT_NAME "SpreadsheetAutoFillTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetAutoFillTest
    COMMAND SpreadsheetAutoFillTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetAutoFillTest")

# ===== SPREADSHEET SHEET NAME TEST =====
# The sheet tab menu's Rename: which names a sheet may have (CheckSheetName)
# and formulas following a renamed sheet (RenameSheetInFormula). No UI stack.
message(STATUS "  Building SpreadsheetSheetNameTest...")
add_executable(SpreadsheetSheetNameTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetSheetNameTest.cpp
)
target_include_directories(SpreadsheetSheetNameTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetSheetNameTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetSheetNameTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetSheetNameTest PROPERTIES
    OUTPUT_NAME "SpreadsheetSheetNameTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetSheetNameTest
    COMMAND SpreadsheetSheetNameTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetSheetNameTest")

# ===== SPREADSHEET VALIDATION TEST =====
# Data validation rules - whole numbers, decimals, dates, times, text length
# and lists, set on a cell or on a range - through CheckDataValidation. The
# cell's own ValidateValue accepted everything until 2026-11. No UI stack.
message(STATUS "  Building SpreadsheetValidationTest...")
add_executable(SpreadsheetValidationTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetValidationTest.cpp
)
target_include_directories(SpreadsheetValidationTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetValidationTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetValidationTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetValidationTest PROPERTIES
    OUTPUT_NAME "SpreadsheetValidationTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetValidationTest
    COMMAND SpreadsheetValidationTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetValidationTest")

# ===== SPREADSHEET MOVE REFERENCES TEST =====
# Inserting or deleting rows and columns moves the references in formulas:
# growing and shrinking ranges, #REF! for deleted cells, other sheets' names,
# text left alone. No UI stack.
message(STATUS "  Building SpreadsheetMoveReferencesTest...")
add_executable(SpreadsheetMoveReferencesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetMoveReferencesTest.cpp
)
target_include_directories(SpreadsheetMoveReferencesTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SpreadsheetMoveReferencesTest PRIVATE cxx_std_20)
# Linked against the library: UltraCanvasSpreadsheetSheet.cpp calls the chart
# and formula code, which needs the UI stack, so it no longer links on its own.
target_link_libraries(SpreadsheetMoveReferencesTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetMoveReferencesTest PROPERTIES
    OUTPUT_NAME "SpreadsheetMoveReferencesTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME SpreadsheetMoveReferencesTest
    COMMAND SpreadsheetMoveReferencesTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: SpreadsheetMoveReferencesTest")

# ===== LISTVIEW TOOLTIP TEST =====
# The tooltip text a ListView reads on hover: per-cell tooltips over the
# row-wide fallback, the header tooltip on ListColumnDef, and the ToolTipRole
# reads/writes behind both. Exercises the real list models with no UI stack.
message(STATUS "  Building ListViewTooltipTest...")
add_executable(ListViewTooltipTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ListViewTooltipTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasListModel.cpp
)
target_include_directories(ListViewTooltipTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(ListViewTooltipTest PRIVATE cxx_std_20)
set_target_properties(ListViewTooltipTest PROPERTIES
    OUTPUT_NAME "ListViewTooltipTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ListViewTooltipTest
    COMMAND ListViewTooltipTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ListViewTooltipTest")

# ===== LISTVIEW SCROLL TEST =====
# EnsureRowVisible before the view's first layout (the row is revealed once it
# has a size, instead of scrolling it below the top), the multi-column model's
# SetItems (one notification for every row), the selection following rows
# inserted or removed above it, columns wider than the view (the horizontal
# scrollbar, the sideways scroll and the Left / Right keys) and columns
# fitted to their text (SetColumnFitting). No window, no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building ListViewScrollTest...")
    add_executable(ListViewScrollTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ListViewScrollTest.cpp
    )
    target_include_directories(ListViewScrollTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ListViewScrollTest PRIVATE cxx_std_20)
    target_link_libraries(ListViewScrollTest PRIVATE UltraCanvas)
    set_target_properties(ListViewScrollTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ListViewScrollTest COMMAND ListViewScrollTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ListViewScrollTest")
else()
    message(STATUS "  ListViewScrollTest skipped (UltraCanvas target not present)")
endif()

# ===== LIST HEADER CLICKS TEST =====
# Quick clicks on a column heading (the second arrives as a double-click) in the
# list view and the file display, and the order of names in them and in a tree.
if(TARGET UltraCanvas)
    message(STATUS "  Building ListHeaderClicksTest...")
    add_executable(ListHeaderClicksTest ${CMAKE_CURRENT_SOURCE_DIR}/ListHeaderClicksTest.cpp)
    target_include_directories(ListHeaderClicksTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(ListHeaderClicksTest PRIVATE UltraCanvas)
    target_compile_features(ListHeaderClicksTest PRIVATE cxx_std_20)
    set_target_properties(ListHeaderClicksTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ListHeaderClicksTest COMMAND ListHeaderClicksTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ListHeaderClicksTest")
else()
    message(STATUS "  ListHeaderClicksTest skipped (UltraCanvas target not present)")
endif()

# ===== LIST SORT/FILTER PROXY TEST =====
# Sorting, filtering and - above all - the row mapping of
# UltraCanvasListSortFilterProxy, because a proxy row mistaken for a source row
# is how a sorted table edits the wrong record. Model-level only, no UI stack.
message(STATUS "  Building ListSortFilterProxyTests...")
add_executable(ListSortFilterProxyTests
    ${CMAKE_CURRENT_SOURCE_DIR}/ListSortFilterProxyTests.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasListModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasListSortFilterProxy.cpp
)
target_include_directories(ListSortFilterProxyTests PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_link_libraries(ListSortFilterProxyTests PRIVATE UltraLocalisation)
target_compile_features(ListSortFilterProxyTests PRIVATE cxx_std_20)
set_target_properties(ListSortFilterProxyTests PROPERTIES
    OUTPUT_NAME "ListSortFilterProxyTests"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ListSortFilterProxyTests
    COMMAND ListSortFilterProxyTests
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ListSortFilterProxyTests")

# ===== CONTOUR GEOMETRY TEST =====
# Marching-squares isolines (including saddle disambiguation), isoband cell
# clipping, level generation, NaN holes, point gridding and polyline
# post-processing. No UI stack - only the two contour algorithm sources.
message(STATUS "  Building ContourGeometryTest...")
add_executable(ContourGeometryTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ContourGeometryTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/UltraCanvasContourGrid.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/UltraCanvasMarchingSquares.cpp
)
target_include_directories(ContourGeometryTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ContourGeometryTest PRIVATE cxx_std_20)
set_target_properties(ContourGeometryTest PROPERTIES
    OUTPUT_NAME "ContourGeometryTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ContourGeometryTest
    COMMAND ContourGeometryTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ContourGeometryTest")

# ===== MODEL STORAGE TEST =====
# ModelStorage::ModelDocument, the universal 3D scene structure every 3D file
# format reads into and writes out of. Pure geometry and data - no UI stack and
# no GL - so it runs anywhere. Pass an .stl path as argv[1] to also exercise the
# Mesh3D bridge against a real file.
message(STATUS "  Building ModelStorageTest...")
add_executable(ModelStorageTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelStorageTest.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/UltraCanvasModelMesh3D.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STL/UltraCanvasSTLLoader.cpp
)
target_include_directories(ModelStorageTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelStorageTest PRIVATE cxx_std_20)
set_target_properties(ModelStorageTest PROPERTIES
    OUTPUT_NAME "ModelStorageTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelStorageTest
    COMMAND ModelStorageTest "${ULTRACANVAS_ROOT}/media/3D/STL/Toy airplane model for children B0011994 3d model file for 3d printer.stl"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelStorageTest")

# ===== PLY READER / WRITER TEST =====
# PLY has no fixed schema, so most of this suite is written against small
# headers constructed inline, where the awkward cases are: two spellings of
# every type, three of a texture coordinate, colours as bytes or floats, binary
# in either byte order, an element nothing understands that must still be
# stepped over by exactly its size, and a file that stops early. The sample is
# a fourth export of the E-45 aircraft - 32440 quads against the OBJ's 8110,
# and the mirror applied unlike the .dae, .blend and .abc.
message(STATUS "  Building ModelPLYTest...")
add_executable(ModelPLYTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelPLYTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/PLY/UltraCanvasPLYConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
)
target_include_directories(ModelPLYTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelPLYTest PRIVATE cxx_std_20)
set_target_properties(ModelPLYTest PROPERTIES
    OUTPUT_NAME "ModelPLYTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelPLYTest
    COMMAND ModelPLYTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelPLYTest")

# ===== ALEMBIC READER TEST =====
# The Ogawa container and AbcGeom, against the same E-45 aircraft the 3DS, OBJ,
# DXF and COLLADA suites read - exported from the same .blend, and like the
# .dae exported without applying the mirror modifier. The .abc it reads is the
# untouched export in Tests/data/3D, not the demo copy under media/3D, which
# was completed from the .blend; the suite pins that difference rather than
# letting a later change quietly "fix" it, and checks the face winding against
# the per-corner normals the file itself carries, which is the one decision in
# an Alembic reader that is invisible until a model renders inside out. The
# media root comes second so the same run can also assert that the demo copy
# is whole.
message(STATUS "  Building ModelAlembicTest...")
add_executable(ModelAlembicTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelAlembicTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Alembic/UltraCanvasOgawaFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Alembic/UltraCanvasAlembicConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/OBJ/UltraCanvasOBJConverter.cpp
    # The OBJ converter reads its numbers with TryParseFloat, which lives in
    # UltraCanvasTextUtils.cpp; see HTMLReaderTest above.
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
)
target_include_directories(ModelAlembicTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelAlembicTest PRIVATE cxx_std_20)
set_target_properties(ModelAlembicTest PROPERTIES
    OUTPUT_NAME "ModelAlembicTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelAlembicTest
    COMMAND ModelAlembicTest "${CMAKE_CURRENT_SOURCE_DIR}/data/3D"
                             "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelAlembicTest")

# ===== STEP READER / WRITER TEST =====
# The first B-rep reader: ISO 10303-21 syntax as unit tests, and AP203/214
# entity meanings against the hand-authored samples in media/3D/STEP. The
# samples are hand-authored on purpose - a reader tested only against files its
# own writer produced proves nothing - and the geometric assertions (a meshed
# block's signed volume, a pin's volume against pi*r^2*h, a rational patch's
# radius) cannot come out right by accident.
message(STATUS "  Building ModelStepTest...")
add_executable(ModelStepTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelStepTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
)
target_include_directories(ModelStepTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelStepTest PRIVATE cxx_std_20)
set_target_properties(ModelStepTest PROPERTIES
    OUTPUT_NAME "ModelStepTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelStepTest
    COMMAND ModelStepTest "${ULTRACANVAS_ROOT}/media/3D/STEP"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelStepTest")

# ===== IGES READER / WRITER TEST =====
# The second B-rep reader: the 80-column card syntax as unit tests, and the
# IGES 5.3 entity meanings against the samples in media/3D/IGES, which
# make_samples.py builds entity by entity - sharing no code with the writer -
# in other exporters' habits. The assertions are measurements again: the
# block's meshed volume, the plate's area with its hole, the boss's side.
message(STATUS "  Building ModelIgesTest...")
add_executable(ModelIgesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelIgesTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/IGES/UltraCanvasIgesFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/IGES/UltraCanvasIgesConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / FormatFloatClassic
)
target_include_directories(ModelIgesTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelIgesTest PRIVATE cxx_std_20)
set_target_properties(ModelIgesTest PROPERTIES
    OUTPUT_NAME "ModelIgesTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelIgesTest
    COMMAND ModelIgesTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelIgesTest")

# ===== B-REP STORAGE TEST =====
# ModelStorage::BrepData - exact trimmed surfaces and the topology that closes
# them into solids, plus the tessellator that approximates them. The assertions
# are geometric (a meshed box's signed volume, a meshed cylinder's radial
# error, a plate-with-hole's area) because a B-rep that holds the right numbers
# and meshes them wrongly produces a model that looks plausible and is not the
# part. No sample file: the bodies are built in the test, which is the point -
# the structure has to be constructible from a reader's point of view.
message(STATUS "  Building BrepStorageTest...")
add_executable(BrepStorageTest
    ${CMAKE_CURRENT_SOURCE_DIR}/BrepStorageTest.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
)
target_include_directories(BrepStorageTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(BrepStorageTest PRIVATE cxx_std_20)
set_target_properties(BrepStorageTest PROPERTIES
    OUTPUT_NAME "BrepStorageTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME BrepStorageTest
    COMMAND BrepStorageTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: BrepStorageTest")

# ===== 3DS MODEL READER TEST =====
# The 3DS chunk reader against the real E-45 aircraft in media/3D/3DS -
# the first scene format read into ModelDocument, so also the first end-to-end
# check that the structure holds meshes, object matrices, materials and texture
# maps together. Malformed-input cases run with or without the sample.
message(STATUS "  Building Model3DSTest...")
add_executable(Model3DSTest
    ${CMAKE_CURRENT_SOURCE_DIR}/Model3DSTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/3DS/UltraCanvas3DSConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/UltraCanvasModelMesh3D.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # FormatFloatClassic
)
target_include_directories(Model3DSTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(Model3DSTest PRIVATE cxx_std_20)
set_target_properties(Model3DSTest PROPERTIES
    OUTPUT_NAME "Model3DSTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME Model3DSTest
    COMMAND Model3DSTest ${ULTRACANVAS_ROOT}/media/3D/3DS/E-45-Aircraft.3ds
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: Model3DSTest")

# ===== OBJ MODEL READER/WRITER TEST =====
# OBJ is the first format on ModelDocument with both a reader and a writer, so
# this is where the round trip lives - and where the same aircraft, exported
# once as OBJ (Y-up, quads) and once as 3DS (Z-up, triangles), is checked to
# land on the same geometry through two independent readers.
message(STATUS "  Building ModelOBJTest...")
add_executable(ModelOBJTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelOBJTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/OBJ/UltraCanvasOBJConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/3DS/UltraCanvas3DSConverter.cpp
    # The OBJ converter reads its numbers with TryParseFloat, which lives in
    # UltraCanvasTextUtils.cpp; see HTMLReaderTest above.
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
)
target_include_directories(ModelOBJTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelOBJTest PRIVATE cxx_std_20)
set_target_properties(ModelOBJTest PROPERTIES
    OUTPUT_NAME "ModelOBJTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelOBJTest
    COMMAND ModelOBJTest
            "${ULTRACANVAS_ROOT}/media/3D/OBJ/E-45-Aircraft.obj"
            "${ULTRACANVAS_ROOT}/media/3D/3DS/E-45-Aircraft.3ds"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelOBJTest")

# ===== DXF 3D MODEL READER TEST =====
# DXF read as geometry rather than as a drawing: the 3D entities the Vector
# plugin's DXF reader has to flatten. Checks both kinds of DXF - the exported
# model in media/3D/DXF, and a drawing from media/vector/DXF that must be
# refused with an explanation instead of returned empty.
message(STATUS "  Building ModelDXFTest...")
add_executable(ModelDXFTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelDXFTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/DXF/UltraCanvasDXFModelConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/3DS/UltraCanvas3DSConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasCADPalette.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
)
target_include_directories(ModelDXFTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelDXFTest PRIVATE cxx_std_20)
set_target_properties(ModelDXFTest PROPERTIES
    OUTPUT_NAME "ModelDXFTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelDXFTest
    COMMAND ModelDXFTest
            "${ULTRACANVAS_ROOT}/media/3D/DXF/E-45-Aircraft.dxf"
            "${ULTRACANVAS_ROOT}/media/3D/3DS/E-45-Aircraft.3ds"
            "${ULTRACANVAS_ROOT}/media/vector/DXF/women-body.dxf"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelDXFTest")

# ===== COLLADA MODEL READER TEST =====
# COLLADA is the first format that states unit, up axis, a node hierarchy and
# animation, so this is where those paths meet a real file. Needs tinyxml2.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(TEST_TINYXML2 QUIET tinyxml2)
endif()
if(TEST_TINYXML2_FOUND)
    message(STATUS "  Building ModelColladaTest...")
    add_executable(ModelColladaTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ModelColladaTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/COLLADA/UltraCanvasColladaConverter.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat
    )
    target_include_directories(ModelColladaTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
        ${TEST_TINYXML2_INCLUDE_DIRS}
    )
    target_link_libraries(ModelColladaTest PRIVATE ${TEST_TINYXML2_LIBRARIES})
    target_link_directories(ModelColladaTest PRIVATE ${TEST_TINYXML2_LIBRARY_DIRS})
    target_compile_features(ModelColladaTest PRIVATE cxx_std_20)
    set_target_properties(ModelColladaTest PROPERTIES
        OUTPUT_NAME "ModelColladaTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME ModelColladaTest
        COMMAND ModelColladaTest "${CMAKE_CURRENT_SOURCE_DIR}/data/3D/COLLADA/E-45-Aircraft.dae"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: ModelColladaTest")
else()
    message(STATUS "  Skipping ModelColladaTest (tinyxml2 not found)")
endif()

# ===== X3D MODEL READER TEST =====
# X3D is the second XML scene format, and the one whose export of the E-45
# carries exactly the OBJ's 8110 quads - so this suite is a cross-format check
# as much as a reader check. Needs tinyxml2, the same library COLLADA needs.
if(TEST_TINYXML2_FOUND)
    message(STATUS "  Building ModelX3DTest...")
    add_executable(ModelX3DTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ModelX3DTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/X3D/UltraCanvasX3DConverter.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/X3D/UltraCanvasX3DScene.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    )
    target_include_directories(ModelX3DTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
        ${TEST_TINYXML2_INCLUDE_DIRS}
    )
    target_link_libraries(ModelX3DTest PRIVATE ${TEST_TINYXML2_LIBRARIES})
    target_link_directories(ModelX3DTest PRIVATE ${TEST_TINYXML2_LIBRARY_DIRS})
    target_compile_features(ModelX3DTest PRIVATE cxx_std_20)
    set_target_properties(ModelX3DTest PROPERTIES
        OUTPUT_NAME "ModelX3DTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME ModelX3DTest
        # Both samples, because the suite's central assertion is that the two
        # encodings agree - and that half is skipped when only the .x3d is
        # passed, which is exactly how a second encoding drifts unnoticed.
        COMMAND ModelX3DTest "${ULTRACANVAS_ROOT}/media/3D/X3D/E-45-Aircraft.x3d"
                             "${ULTRACANVAS_ROOT}/media/3D/VRML/E-45-Aircraft.wrl"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: ModelX3DTest")
else()
    message(STATUS "  Skipping ModelX3DTest (tinyxml2 not found)")
endif()
# ===== DIRECTX .X MODEL READER TEST =====
# The .x reader, and the only suite whose subject is a left-handed format: the
# winding cases below are what stop a model loading inside out. Needs nothing
# beyond the standard library, so it is always built. The untouched export in
# Tests/data/3D comes first; the demo copy under media/3D second, so the same
# run asserts that the copy the demo shows is whole and the right way up.
message(STATUS "  Building ModelXFileTest...")
add_executable(ModelXFileTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelXFileTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/XFile/UltraCanvasXFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/XFile/UltraCanvasXFileConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
)
target_include_directories(ModelXFileTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelXFileTest PRIVATE cxx_std_20)
set_target_properties(ModelXFileTest PROPERTIES
    OUTPUT_NAME "ModelXFileTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelXFileTest
    COMMAND ModelXFileTest "${CMAKE_CURRENT_SOURCE_DIR}/data/3D/XFile/E-45-Aircraft.x"
                           "${ULTRACANVAS_ROOT}/media/3D/XFile/E-45-Aircraft.x"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelXFileTest")

# ===== MILKSHAPE 3D MODEL READER TEST =====
# The simplest format in the matrix, and the suite that writes the most of its
# own input: an .ms3d is a fixed sequence of packed structs, so building one by
# hand costs about as much as reading one - and it is the only way to reach the
# joint hierarchy, the two skinning records, the smoothing-group bitmask and
# the versioned optional tail, none of which the sample export carries. Needs
# nothing beyond the standard library, so it is always built.
message(STATUS "  Building ModelMS3DTest...")
add_executable(ModelMS3DTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelMS3DTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/MS3D/UltraCanvasMS3DConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # FormatFloatClassic
)
target_include_directories(ModelMS3DTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(ModelMS3DTest PRIVATE cxx_std_20)
set_target_properties(ModelMS3DTest PROPERTIES
    OUTPUT_NAME "ModelMS3DTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelMS3DTest
    COMMAND ModelMS3DTest "${CMAKE_CURRENT_SOURCE_DIR}/data/3D/MS3D/E-45-Aircraft.ms3d"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelMS3DTest")

# ===== BLENDER FILE INSPECTOR TEST =====
# The .blend inspector and the converter that deliberately declines to import
# geometry. Needs zlib to inflate a compressed save file.
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
    message(STATUS "  Building ModelBlendTest...")
    add_executable(ModelBlendTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ModelBlendTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Blend/UltraCanvasBlendFile.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Blend/UltraCanvasBlendConverter.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    )
    target_include_directories(ModelBlendTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
        ${ZLIB_INCLUDE_DIRS}
    )
    target_link_libraries(ModelBlendTest PRIVATE ${ZLIB_LIBRARIES})
    target_compile_features(ModelBlendTest PRIVATE cxx_std_20)
    set_target_properties(ModelBlendTest PROPERTIES
        OUTPUT_NAME "ModelBlendTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME ModelBlendTest
        COMMAND ModelBlendTest "${ULTRACANVAS_ROOT}/media/3D/Blend/E-45-Aircraft.blend"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: ModelBlendTest")
else()
    message(STATUS "  Skipping ModelBlendTest (zlib not found)")
endif()

# ===== FBX MODEL READER TEST =====
# FBX is the one format whose scene is a connection graph rather than a tree,
# and the one with a real transform chain. Its container is deflate-compressed,
# so this needs zlib - and the suite builds binary FBX by hand, because nothing
# about the container is reachable from an exported sample alone. Two samples,
# because .fbx names two formats: a 7.4 binary and a 6.1 ASCII, which agree on
# neither their byte layout nor their object model.
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
    message(STATUS "  Building ModelFbxTest...")
    add_executable(ModelFbxTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ModelFbxTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/FBX/UltraCanvasFbxFile.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/FBX/UltraCanvasFbxConverter.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
        ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
    )
    target_include_directories(ModelFbxTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
        ${ZLIB_INCLUDE_DIRS}
    )
    target_link_libraries(ModelFbxTest PRIVATE ${ZLIB_LIBRARIES})
    target_compile_features(ModelFbxTest PRIVATE cxx_std_20)
    set_target_properties(ModelFbxTest PROPERTIES
        OUTPUT_NAME "ModelFbxTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME ModelFbxTest
        COMMAND ModelFbxTest "${CMAKE_CURRENT_SOURCE_DIR}/data/3D/FBX/E-45-Aircraft.fbx"
                             "${ULTRACANVAS_ROOT}/media/3D/FBX/E-45-Aircraft-6.1-ascii.fbx"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: ModelFbxTest")
else()
    message(STATUS "  Skipping ModelFbxTest (zlib not found)")
endif()

# ===== MODEL FORMATS DISPATCH TEST =====
# The seam that makes the converters a plugin matrix rather than five classes:
# extension dispatch, the claimed-extension lists, and loading every sample
# through one call. It compiles the dispatch TU rather than the IGraphicsPlugin
# facade, which is why it needs no UI *symbols* - but the facade's header still
# reaches UltraCanvasImage.h and so needs the core's include paths, Cairo's
# among them. The link edge below is how this repository carries those; without
# it the target builds only where Cairo happens to sit on the compiler's
# default search path, which is Linux and not macOS.
set(MODEL_DISPATCH_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelFormatsPluginTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/UltraCanvasModelFormatsDispatch.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/3DS/UltraCanvas3DSConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/OBJ/UltraCanvasOBJConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/DXF/UltraCanvasDXFModelConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STEP/UltraCanvasStepConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/IGES/UltraCanvasIgesFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/IGES/UltraCanvasIgesConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Alembic/UltraCanvasOgawaFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Alembic/UltraCanvasAlembicConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/PLY/UltraCanvasPLYConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/XFile/UltraCanvasXFile.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/XFile/UltraCanvasXFileConverter.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/MS3D/UltraCanvasMS3DConverter.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelMath.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasPolygonTriangulation.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasBrepStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasModelStorage.cpp
    ${ULTRACANVAS_CORE_DIR}/DataFormats/UltraCanvasCADPalette.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp   # TryParseFloat / ParseFloatClassic
)
set(MODEL_DISPATCH_DEFINES "")
set(MODEL_DISPATCH_INCLUDES "")
set(MODEL_DISPATCH_LIBS "")
if(TARGET UltraCanvas)
    list(APPEND MODEL_DISPATCH_LIBS UltraCanvas)
endif()

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(DISPATCH_TINYXML2 QUIET tinyxml2)
endif()
if(DISPATCH_TINYXML2_FOUND)
    list(APPEND MODEL_DISPATCH_SOURCES
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/COLLADA/UltraCanvasColladaConverter.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/X3D/UltraCanvasX3DConverter.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/X3D/UltraCanvasX3DScene.cpp)
    list(APPEND MODEL_DISPATCH_DEFINES ULTRACANVAS_HAS_COLLADA_CONVERTER=1
                                       ULTRACANVAS_HAS_X3D_CONVERTER=1)
    list(APPEND MODEL_DISPATCH_INCLUDES ${DISPATCH_TINYXML2_INCLUDE_DIRS})
    list(APPEND MODEL_DISPATCH_LIBS ${DISPATCH_TINYXML2_LIBRARIES})
endif()

find_package(ZLIB QUIET)
if(ZLIB_FOUND)
    list(APPEND MODEL_DISPATCH_SOURCES
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Blend/UltraCanvasBlendFile.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/Blend/UltraCanvasBlendConverter.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/FBX/UltraCanvasFbxFile.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/FBX/UltraCanvasFbxConverter.cpp)
    list(APPEND MODEL_DISPATCH_DEFINES ULTRACANVAS_HAS_BLEND_CONVERTER=1
                                       ULTRACANVAS_HAS_FBX_CONVERTER=1)
    list(APPEND MODEL_DISPATCH_INCLUDES ${ZLIB_INCLUDE_DIRS})
    list(APPEND MODEL_DISPATCH_LIBS ${ZLIB_LIBRARIES})
endif()

message(STATUS "  Building ModelFormatsPluginTest...")
add_executable(ModelFormatsPluginTest ${MODEL_DISPATCH_SOURCES})
target_include_directories(ModelFormatsPluginTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
    ${MODEL_DISPATCH_INCLUDES}
)
target_compile_definitions(ModelFormatsPluginTest PRIVATE ${MODEL_DISPATCH_DEFINES})
target_link_libraries(ModelFormatsPluginTest PRIVATE ${MODEL_DISPATCH_LIBS})
target_compile_features(ModelFormatsPluginTest PRIVATE cxx_std_20)
set_target_properties(ModelFormatsPluginTest PROPERTIES
    OUTPUT_NAME "ModelFormatsPluginTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelFormatsPluginTest
    COMMAND ModelFormatsPluginTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelFormatsPluginTest")

# ===== MODEL WRITER TEST =====
# The 3DS, COLLADA and X3D writers. Same source list as the dispatch test minus
# its main(): the writers live inside the converters, so nothing extra is
# needed to reach them, and the round trips read back through the very readers
# already compiled in here.
set(MODEL_WRITER_SOURCES ${MODEL_DISPATCH_SOURCES})
list(REMOVE_ITEM MODEL_WRITER_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelFormatsPluginTest.cpp)
list(APPEND MODEL_WRITER_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ModelWriterTest.cpp)

message(STATUS "  Building ModelWriterTest...")
add_executable(ModelWriterTest ${MODEL_WRITER_SOURCES})
target_include_directories(ModelWriterTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
    ${MODEL_DISPATCH_INCLUDES}
)
target_compile_definitions(ModelWriterTest PRIVATE ${MODEL_DISPATCH_DEFINES})
target_link_libraries(ModelWriterTest PRIVATE ${MODEL_DISPATCH_LIBS})
target_compile_features(ModelWriterTest PRIVATE cxx_std_20)
set_target_properties(ModelWriterTest PROPERTIES
    OUTPUT_NAME "ModelWriterTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelWriterTest
    COMMAND ModelWriterTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelWriterTest")

# ===== MODEL PREVIEW SEAM TEST =====
# The inversion that lets core's Filer thumbnails and media viewer display a
# format only the Models plugin can read: core declares what it wants in
# include/UltraCanvasModelPreview.h and RegisterModelFormatsPlugin() fills it
# in. This reuses the dispatch test's source list minus its main(), and adds
# core's seam, core's STL loader and the Mesh3D bridge - it builds the real
# provider itself rather than calling RegisterModelFormatsPlugin(), which
# lives behind the IGraphicsPlugin facade and would pull in the UI stack.
set(MODEL_PREVIEW_SOURCES ${MODEL_DISPATCH_SOURCES})
list(REMOVE_ITEM MODEL_PREVIEW_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelFormatsPluginTest.cpp)
list(APPEND MODEL_PREVIEW_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelPreviewSeamTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasModelPreview.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/STL/UltraCanvasSTLLoader.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Models/UltraCanvasModelMesh3D.cpp
)

message(STATUS "  Building ModelPreviewSeamTest...")
add_executable(ModelPreviewSeamTest ${MODEL_PREVIEW_SOURCES})
target_include_directories(ModelPreviewSeamTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
    ${MODEL_DISPATCH_INCLUDES}
)
target_compile_definitions(ModelPreviewSeamTest PRIVATE ${MODEL_DISPATCH_DEFINES})
target_link_libraries(ModelPreviewSeamTest PRIVATE ${MODEL_DISPATCH_LIBS})
target_compile_features(ModelPreviewSeamTest PRIVATE cxx_std_20)
set_target_properties(ModelPreviewSeamTest PROPERTIES
    OUTPUT_NAME "ModelPreviewSeamTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelPreviewSeamTest
    COMMAND ModelPreviewSeamTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelPreviewSeamTest")

# ===== MODEL LOCALE DECIMAL TEST =====
# Every text-based 3D sample reads vertex for vertex the same in a
# comma-decimal locale as in "C" - the defect that put German desktops' PLY,
# DXF, COLLADA, FBX, STEP and .x models on a whole-number grid. Same sources
# as the seam test above, its own main().
set(MODEL_LOCALE_SOURCES ${MODEL_PREVIEW_SOURCES})
list(REMOVE_ITEM MODEL_LOCALE_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelPreviewSeamTest.cpp)
list(APPEND MODEL_LOCALE_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ModelLocaleDecimalTest.cpp)
message(STATUS "  Building ModelLocaleDecimalTest...")
add_executable(ModelLocaleDecimalTest ${MODEL_LOCALE_SOURCES})
target_include_directories(ModelLocaleDecimalTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
    ${MODEL_DISPATCH_INCLUDES}
)
target_compile_definitions(ModelLocaleDecimalTest PRIVATE ${MODEL_DISPATCH_DEFINES})
target_link_libraries(ModelLocaleDecimalTest PRIVATE ${MODEL_DISPATCH_LIBS})
target_compile_features(ModelLocaleDecimalTest PRIVATE cxx_std_20)
set_target_properties(ModelLocaleDecimalTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ModelLocaleDecimalTest
    COMMAND ModelLocaleDecimalTest "${ULTRACANVAS_ROOT}/media/3D"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ModelLocaleDecimalTest")

# ===== CSS LAYOUT AUTO-EXPAND TEST =====
# The auto-expanding, centred card pattern (UltraMail's account tile) on the
# real CSSLayout engine: an auto-width flex column grows with an inner row of
# auto-sized counters, keeps every row centred, and honours its minimum width.
# Pure geometry - the layout engine has no UI-stack dependencies.
message(STATUS "  Building CSSLayoutAutoExpandTest...")
add_executable(CSSLayoutAutoExpandTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutAutoExpandTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutAutoExpandTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutAutoExpandTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutAutoExpandTest PROPERTIES
    OUTPUT_NAME "CSSLayoutAutoExpandTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutAutoExpandTest
    COMMAND CSSLayoutAutoExpandTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutAutoExpandTest")

# ===== CSS LAYOUT CROSS MARGIN TEST =====
# A flex item is measured at the cross extent it is arranged at: the
# container's less its own cross margins (a wrapping caption with side
# margins in a column was measured a line short). Pure geometry.
message(STATUS "  Building CSSLayoutCrossMarginTest...")
add_executable(CSSLayoutCrossMarginTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutCrossMarginTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutCrossMarginTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutCrossMarginTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutCrossMarginTest PROPERTIES
    OUTPUT_NAME "CSSLayoutCrossMarginTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutCrossMarginTest
    COMMAND CSSLayoutCrossMarginTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutCrossMarginTest")

# ===== CSS LAYOUT BOX KEY TEST =====
# A container's cached layout belongs to the padding and border it was
# computed with: arranged again at the same rectangle with a wider padding (a
# scrolling container keeping its scrollbar's strip free), a wrapping row gets
# the height of the lines it now has. Pure geometry.
message(STATUS "  Building CSSLayoutBoxKeyTest...")
add_executable(CSSLayoutBoxKeyTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutBoxKeyTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutBoxKeyTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutBoxKeyTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutBoxKeyTest PROPERTIES
    OUTPUT_NAME "CSSLayoutBoxKeyTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutBoxKeyTest
    COMMAND CSSLayoutBoxKeyTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutBoxKeyTest")

# ===== CSS LAYOUT FLEX BASE SIZE TEST =====
# A flex line's free space is shared out from the items' flex base sizes (CSS
# Flexbox 9.7): two buttons with flex: 1 1 0 are half the line each whatever
# their words, and one that needs more keeps its minimum. Pure geometry.
message(STATUS "  Building CSSLayoutFlexBaseSizeTest...")
add_executable(CSSLayoutFlexBaseSizeTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutFlexBaseSizeTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutFlexBaseSizeTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutFlexBaseSizeTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutFlexBaseSizeTest PROPERTIES
    OUTPUT_NAME "CSSLayoutFlexBaseSizeTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutFlexBaseSizeTest
    COMMAND CSSLayoutFlexBaseSizeTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutFlexBaseSizeTest")

# ===== CSS LAYOUT GROW FROM ZERO TEST =====
# A row measured "at most this wide" gives an item that grows from a zero
# basis the width it will be arranged at, so a wrapping text in it is not
# measured zero wide and the row many lines too tall (the demo's Text
# Rendering page). Pure geometry.
message(STATUS "  Building CSSLayoutGrowFromZeroTest...")
add_executable(CSSLayoutGrowFromZeroTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutGrowFromZeroTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutGrowFromZeroTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutGrowFromZeroTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutGrowFromZeroTest PROPERTIES
    OUTPUT_NAME "CSSLayoutGrowFromZeroTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutGrowFromZeroTest
    COMMAND CSSLayoutGrowFromZeroTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutGrowFromZeroTest")

# ===== CSS LAYOUT HIDDEN SETTER TEST =====
# A flex, grid or table setter on a hidden box keeps it hidden and sets the
# kind it is shown again as - UltraTexter's Markdown bar appeared on a
# plain-text tab when a theme change restyled it. Struct Layout only.
message(STATUS "  Building CSSLayoutHiddenSetterTest...")
add_executable(CSSLayoutHiddenSetterTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutHiddenSetterTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
)
target_include_directories(CSSLayoutHiddenSetterTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutHiddenSetterTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutHiddenSetterTest PROPERTIES
    OUTPUT_NAME "CSSLayoutHiddenSetterTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutHiddenSetterTest
    COMMAND CSSLayoutHiddenSetterTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutHiddenSetterTest")

# ===== CSS LAYOUT SAFE ALIGNMENT TEST =====
# Content that does not fit its flex line aligns to the START of it rather than
# to a negative offset, so a scrolling pane can reach all of it - the demo's
# LaTeX page, whose centred tall formulas lost their top half. Pure geometry.
message(STATUS "  Building CSSLayoutSafeAlignTest...")
add_executable(CSSLayoutSafeAlignTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutSafeAlignTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutSafeAlignTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutSafeAlignTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutSafeAlignTest PROPERTIES
    OUTPUT_NAME "CSSLayoutSafeAlignTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutSafeAlignTest
    COMMAND CSSLayoutSafeAlignTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutSafeAlignTest")

# ===== CSS LAYOUT BLOCK MARGIN TEST =====
# Block layout (the default display) offsets each in-flow child by its margin
# and adds the margin to the stack, so SetMargin() works inside an ordinary
# container or group box. Pure geometry.
message(STATUS "  Building CSSLayoutBlockMarginTest...")
add_executable(CSSLayoutBlockMarginTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutBlockMarginTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutBlockMarginTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutBlockMarginTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutBlockMarginTest PROPERTIES
    OUTPUT_NAME "CSSLayoutBlockMarginTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutBlockMarginTest
    COMMAND CSSLayoutBlockMarginTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutBlockMarginTest")

# ===== DIALOG ICON LAYOUT TEST =====
# The modal dialog's content row with and without the severity icon: hiding it
# must drop its column and the flex gap after it, so an element centred in the
# message column (the progress dialog's ring) lands on the window's centre.
# Pure geometry - the layout engine has no UI-stack dependencies.
message(STATUS "  Building DialogIconLayoutTest...")
add_executable(DialogIconLayoutTest
    ${CMAKE_CURRENT_SOURCE_DIR}/DialogIconLayoutTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(DialogIconLayoutTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(DialogIconLayoutTest PRIVATE cxx_std_20)
set_target_properties(DialogIconLayoutTest PROPERTIES
    OUTPUT_NAME "DialogIconLayoutTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME DialogIconLayoutTest
    COMMAND DialogIconLayoutTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: DialogIconLayoutTest")

# ===== PACKET LAYOUT TEST =====
# Packet structure model, layout engine (row splitting with continuation
# edges, proportional clamping, lanes), validators, and the RFC-pinning
# template tests. No UI stack - the layout engine is pure geometry.
message(STATUS "  Building PacketLayoutTest...")
add_executable(PacketLayoutTest
    ${CMAKE_CURRENT_SOURCE_DIR}/PacketLayoutTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasPacketLayout.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasPacketTemplates.cpp
)
target_include_directories(PacketLayoutTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(PacketLayoutTest PRIVATE cxx_std_20)
set_target_properties(PacketLayoutTest PROPERTIES
    OUTPUT_NAME "PacketLayoutTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME PacketLayoutTest
    COMMAND PacketLayoutTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: PacketLayoutTest")

# ===== GIT GRAPH LAYOUT TEST =====
# Commit ordering, lane assignment, merge/octopus handling, swimlane banding
# and edge routing. Pure geometry - no UI stack, no link dependencies beyond
# the layout source itself.
message(STATUS "  Building GitGraphLayoutTest...")
add_executable(GitGraphLayoutTest
    ${CMAKE_CURRENT_SOURCE_DIR}/GitGraphLayoutTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasGitGraphLayout.cpp
)
target_include_directories(GitGraphLayoutTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(GitGraphLayoutTest PRIVATE cxx_std_20)
set_target_properties(GitGraphLayoutTest PROPERTIES
    OUTPUT_NAME "GitGraphLayoutTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME GitGraphLayoutTest
    COMMAND GitGraphLayoutTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: GitGraphLayoutTest")

# ===== GIT GRAPH MERMAID TEST =====
# Mermaid gitGraph import/export: statements, attributes, the init header,
# error reporting and an import -> export -> import round trip.
message(STATUS "  Building GitGraphMermaidTest...")
add_executable(GitGraphMermaidTest
    ${CMAKE_CURRENT_SOURCE_DIR}/GitGraphMermaidTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasGitGraphMermaid.cpp
)
target_include_directories(GitGraphMermaidTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(GitGraphMermaidTest PRIVATE cxx_std_20)
set_target_properties(GitGraphMermaidTest PROPERTIES
    OUTPUT_NAME "GitGraphMermaidTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME GitGraphMermaidTest
    COMMAND GitGraphMermaidTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: GitGraphMermaidTest")

# ===== GIT REPOSITORY TEST =====
# Reads a real repository (this checkout by default): refs, loose and packed
# objects, delta chains and the newest-first walk. Needs the vendored miniz for
# zlib inflate; skips cleanly when no .git directory is present.
message(STATUS "  Building GitRepositoryTest...")
add_executable(GitRepositoryTest
    ${CMAKE_CURRENT_SOURCE_DIR}/GitRepositoryTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasGitRepository.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
)
target_include_directories(GitRepositoryTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
)
target_compile_definitions(GitRepositoryTest PRIVATE
    ULTRACANVAS_REPO_ROOT="${ULTRACANVAS_ROOT}"
)
target_compile_features(GitRepositoryTest PRIVATE cxx_std_20)
set_target_properties(GitRepositoryTest PROPERTIES
    OUTPUT_NAME "GitRepositoryTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME GitRepositoryTest
    COMMAND GitRepositoryTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: GitRepositoryTest")

# ===== MIND MAP LAYOUT TEST =====
# Topic tree model (add/remove/reparent/cycle rejection, outline build, outline
# numbering, relationships) and the layout engine (balanced, logic, org chart and
# radial structures, balance policies, collapse, floating topics, spacing) with a
# non-overlap stress case over a deep ragged tree. Pure geometry - no UI stack.
message(STATUS "  Building MindMapLayoutTest...")
add_executable(MindMapLayoutTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MindMapLayoutTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasMindMapLayout.cpp
)
target_include_directories(MindMapLayoutTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(MindMapLayoutTest PRIVATE cxx_std_20)
set_target_properties(MindMapLayoutTest PROPERTIES
        OUTPUT_NAME "MindMapLayoutTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
        NAME MindMapLayoutTest
        COMMAND MindMapLayoutTest
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: MindMapLayoutTest")

# ===== DIAGRAM ROUTING TEST =====
# Unit tests for the shared orthogonal router (cardinal L/Z paths, A* obstacle
# avoidance, label anchors, arrow angles). UI-free - links only the one source
# file under test.
message(STATUS "  Building DiagramRoutingTest...")
add_executable(DiagramRoutingTest
    ${CMAKE_CURRENT_SOURCE_DIR}/DiagramRoutingTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasDiagramRouting.cpp
)
target_include_directories(DiagramRoutingTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(DiagramRoutingTest PRIVATE cxx_std_20)
set_target_properties(DiagramRoutingTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME DiagramRoutingTest COMMAND DiagramRoutingTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: DiagramRoutingTest")

# ===== CLASS LAYOUT TEST =====
# Unit tests for the class-diagram layout engine (ranking, directions, tree
# centring, grid, pinned nodes, no-overlap property). UI-free.
message(STATUS "  Building ClassLayoutTest...")
add_executable(ClassLayoutTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ClassLayoutTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasClassLayout.cpp
)
target_include_directories(ClassLayoutTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(ClassLayoutTest PRIVATE cxx_std_20)
set_target_properties(ClassLayoutTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ClassLayoutTest COMMAND ClassLayoutTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ClassLayoutTest")

# ===== AUTOMATIC FORMAT REGISTRATION TEST =====
# Pins that linking UltraCanvasAllFormats is all an application does: the
# test calls no Register*Plugin() and still finds every built plugin in the
# registry. Guards the two things that would quietly break it - a static
# library letting the linker drop the registrar, and a registry constructed
# after the registration that filled it.
if(TARGET UltraCanvasAllFormats)
    message(STATUS "  Building AutoFormatRegistrationTest...")
    add_executable(AutoFormatRegistrationTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AutoFormatRegistrationTest.cpp
    )
    target_include_directories(AutoFormatRegistrationTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
    )
    target_compile_features(AutoFormatRegistrationTest PRIVATE cxx_std_20)
    target_link_libraries(AutoFormatRegistrationTest PRIVATE
        ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats UltraCanvas)
    set_target_properties(AutoFormatRegistrationTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AutoFormatRegistrationTest COMMAND AutoFormatRegistrationTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AutoFormatRegistrationTest")
else()
    message(STATUS "  AutoFormatRegistrationTest skipped (no format plugins built)")
endif()

# ===== DISABLED CONTROL CONTRAST TEST =====
# One rule for every control with a disabled state: the disabled face, border
# and label must be LIGHTER than the live ones. The defaults had it backwards
# (Colors::LightGray is darker than Colors::ButtonFace), which drew every
# greyed switch on a settings page heavier than the live ones around it.
# Header-only comparisons - no UI stack, no window.
message(STATUS "  Building DisabledControlContrastTest...")
add_executable(DisabledControlContrastTest
    ${CMAKE_CURRENT_SOURCE_DIR}/DisabledControlContrastTest.cpp
)
target_include_directories(DisabledControlContrastTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(DisabledControlContrastTest PRIVATE cxx_std_20)
target_link_libraries(DisabledControlContrastTest PRIVATE UltraCanvas)
set_target_properties(DisabledControlContrastTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME DisabledControlContrastTest COMMAND DisabledControlContrastTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: DisabledControlContrastTest")

# ===== UML MODEL TEST =====
# Unit tests for the UML static-structure model, the member-notation grammar,
# the heuristic C++ reverse engineer and PlantUML/Mermaid export. UI-free.
message(STATUS "  Building UMLModelTest...")
add_executable(UMLModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/UMLModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasUMLModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasUMLNotation.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasUMLTextExport.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasCppReverseEngineer.cpp
)
target_include_directories(UMLModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(UMLModelTest PRIVATE cxx_std_20)
set_target_properties(UMLModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME UMLModelTest COMMAND UMLModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: UMLModelTest")

# ===== SEQUENCE MODEL TEST =====
# Unit tests for the sequence diagram model: activation computation, message
# numbering, fragment/note bookkeeping, validation and PlantUML/Mermaid
# export. UI-free.
message(STATUS "  Building SequenceModelTest...")
add_executable(SequenceModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SequenceModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasSequenceModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasSequenceTextExport.cpp
)
target_include_directories(SequenceModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(SequenceModelTest PRIVATE cxx_std_20)
set_target_properties(SequenceModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SequenceModelTest COMMAND SequenceModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SequenceModelTest")

# ===== MATRIX MODEL TEST =====
# Unit tests for the matrix diagram model: scale presets and their weights,
# sparse cell storage, the weighted row/column roll-ups, stable column ranking,
# validation, the CSV codec in both directions and the shipped samples. UI-free.
message(STATUS "  Building MatrixModelTest...")
# The JSON interchange compiles the JSON wrapper and its vendored engine in
# directly, as MindMapIOTest does, so the model still needs no UI stack.
add_executable(MatrixModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/MatrixModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasMatrixModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson/yyjson.c
)
target_include_directories(MatrixModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson
)
target_compile_features(MatrixModelTest PRIVATE cxx_std_20)
# ImportMatrixTable and the importance column read numbers through the
# locale-independent parser, which lives in the UI-free text utilities.
target_link_libraries(MatrixModelTest PRIVATE UltraCanvasTextUtils)
set_target_properties(MatrixModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME MatrixModelTest COMMAND MatrixModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: MatrixModelTest")

# ===== PERFORMANCE MATRIX MODEL TEST =====
# The performance matrix model: sparse cells, the rank from the best corner,
# validation, the population, the JSON and CSV interchange and the shipped
# samples. UI-free: the JSON wrapper and its vendored engine are compiled in
# directly, as MatrixModelTest does.
message(STATUS "  Building PerformanceMatrixModelTest...")
add_executable(PerformanceMatrixModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/PerformanceMatrixModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasPerformanceMatrixModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson/yyjson.c
)
target_include_directories(PerformanceMatrixModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson
)
target_compile_features(PerformanceMatrixModelTest PRIVATE cxx_std_20)
# The CSV scores are read and written through the locale-independent number
# helpers in the UI-free text utilities.
target_link_libraries(PerformanceMatrixModelTest PRIVATE UltraCanvasTextUtils)
set_target_properties(PerformanceMatrixModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME PerformanceMatrixModelTest COMMAND PerformanceMatrixModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: PerformanceMatrixModelTest")

# ===== FISHBONE MODEL TEST =====
# Unit tests for the fishbone (Ishikawa) model: category presets, cause and
# sub-cause counting, depth, validation, the indented-outline codec and the
# Mermaid ishikawa-beta codec in both directions. UI-free.
message(STATUS "  Building FishboneModelTest...")
add_executable(FishboneModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FishboneModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasFishboneModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasFishboneText.cpp
)
target_include_directories(FishboneModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(FishboneModelTest PRIVATE cxx_std_20)
set_target_properties(FishboneModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FishboneModelTest COMMAND FishboneModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FishboneModelTest")

# ===== REQUIREMENT MODEL TEST =====
# Unit tests for the SysML requirement model: endpoint semantics, containment
# cycle detection, hierarchical id assignment, derived-element compartments,
# coverage analysis, trace chains and the Mermaid/CSV interchange. The model
# is deliberately free of UI dependencies, so only its own source is compiled.
message(STATUS "  Building RequirementModelTests...")
add_executable(RequirementModelTests
    ${CMAKE_CURRENT_SOURCE_DIR}/RequirementModelTests.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Diagrams/UltraCanvasRequirementModel.cpp
)
target_include_directories(RequirementModelTests PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
)
target_compile_features(RequirementModelTests PRIVATE cxx_std_20)
set_target_properties(RequirementModelTests PROPERTIES
    OUTPUT_NAME "RequirementModelTests"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME RequirementModelTests
    COMMAND RequirementModelTests
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: RequirementModelTests")

# ===== VIRTUALFS PATH TEST =====
# Regression test for VirtualFSPath archive-path resolution (Unix, relative
# and Windows drive-letter paths). Header-only - no link dependencies, so it
# runs on every platform regardless of libarchive availability.
message(STATUS "  Building VirtualFSPathTest...")
add_executable(VirtualFSPathTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSPathTest.cpp
)
target_include_directories(VirtualFSPathTest PRIVATE
    ${ULTRACANVAS_ROOT}/VirtualFS/include
)
target_compile_features(VirtualFSPathTest PRIVATE cxx_std_17)
set_target_properties(VirtualFSPathTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VirtualFSPathTest COMMAND VirtualFSPathTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VirtualFSPathTest")

# ===== VIDEOFX AND ULTRAVIDEO DOCUMENT TESTS =====
# VideoFXTest and UltraVideoDocumentTest are defined in VideoFXTests.cmake,
# which the top level also includes on its own (ULTRACANVAS_BUILD_VIDEOFX_TESTS)
# where BUILD_TESTS is off. The draft test below goes where they do
# (VIDEOFX_RUNTIME_DIR: bin/, the build root on Windows), so Windows finds the
# VideoFX DLL beside it.
include(${CMAKE_CURRENT_SOURCE_DIR}/VideoFXTests.cmake)

# ===== ULTRAVIDEO DRAFT TEST =====
# The draft the viewer plays with sound, without a display: rendered with
# the app's settings, its sound steps in at the document's cut (the decoded
# envelope against the cut time), and the framework's player reports a
# position that matches the frames it shows. Skips itself without the
# engine; the player part skips itself without GStreamer plugins.
if(TARGET VideoFX AND ULTRACANVAS_LIBRARY)
    message(STATUS "  Building UltraVideoDraftTest...")
    add_executable(UltraVideoDraftTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraVideoDraftTest.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo/UltraVideoDocument.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo/UltraVideoFormats.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo/UltraVideoMapping.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo/UltraVideoHistory.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo/UltraVideoProxies.cpp
    )
    target_include_directories(UltraVideoDraftTest PRIVATE
        ${ULTRACANVAS_ROOT}/Apps/UltraVideo
        ${ULTRACANVAS_INCLUDE_DIR}
    )
    target_link_libraries(UltraVideoDraftTest PRIVATE ${ULTRACANVAS_LIBRARY} VideoFX::VideoFX VideoFXUltraCanvasText)
    target_compile_features(UltraVideoDraftTest PRIVATE cxx_std_20)
    set_target_properties(UltraVideoDraftTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${VIDEOFX_RUNTIME_DIR}
    )
    add_test(NAME UltraVideoDraftTest COMMAND UltraVideoDraftTest
             WORKING_DIRECTORY ${VIDEOFX_RUNTIME_DIR})
    message(STATUS "    Test registered: UltraVideoDraftTest")
endif()

# ===== VIRTUALFS DELETE TEST =====
# Regression test for batched archive-entry deletion (single rewrite pass).
# Needs libarchive; the vendored miniz additionally enables the ZIP raw-copy
# fast path, matching the flags the VirtualFS module itself is built with.
if(PkgConfig_FOUND)
    pkg_check_modules(LIBARCHIVE_TEST libarchive)
endif()

if(LIBARCHIVE_TEST_FOUND)
    message(STATUS "  Building VirtualFSDeleteTest...")

    add_executable(VirtualFSDeleteTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSDeleteTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSDeleteTest PRIVATE
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSDeleteTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSDeleteTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSDeleteTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSDeleteTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSDeleteTest
        COMMAND VirtualFSDeleteTest ${CMAKE_BINARY_DIR}/vfsdelete-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSDeleteTest")

    # ===== VIRTUALFS ARCHIVE WRITE OPTIONS TEST =====
    # VirtualFSOpenOptions::archiveWrite (UltraFiler's Settings > Archives >
    # TAR): compressor level / threads / zstd long mode, the TAR header
    # format, kept times / permissions / owner, symbolic links, exclusions.
    message(STATUS "  Building VirtualFSArchiveWriteOptionsTest...")
    add_executable(VirtualFSArchiveWriteOptionsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSArchiveWriteOptionsTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSArchiveWriteOptionsTest PRIVATE
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSArchiveWriteOptionsTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSArchiveWriteOptionsTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSArchiveWriteOptionsTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSArchiveWriteOptionsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSArchiveWriteOptionsTest
        COMMAND VirtualFSArchiveWriteOptionsTest ${CMAKE_BINARY_DIR}/vfs-archive-write-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSArchiveWriteOptionsTest")

    # ===== VIRTUALFS BRIDGE ARCHIVE TEST =====
    # UCVFSBridge::CreateArchive: UCVFSCompressionOptions::type stays the
    # buffer compressors' choice; archive.method is what a ZIP / 7-Zip is
    # written with, and a method no archive takes fails without a file.
    message(STATUS "  Building VirtualFSBridgeArchiveTest...")
    add_executable(VirtualFSBridgeArchiveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSBridgeArchiveTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasVirtualFSBridge.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSBridgeArchiveTest PRIVATE
        ${ULTRACANVAS_ROOT}/UltraCanvas/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSBridgeArchiveTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSBridgeArchiveTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSBridgeArchiveTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSBridgeArchiveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSBridgeArchiveTest
        COMMAND VirtualFSBridgeArchiveTest ${CMAKE_BINARY_DIR}/vfs-bridge-archive-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSBridgeArchiveTest")

    # ===== VIRTUALFS NAME ENCODING TEST =====
    # ZIP entry names in the DOS code page (no UTF-8 flag, as Windows writes
    # "Namensänderung") list and extract as UTF-8; Thai / Russian / Chinese
    # UTF-8 names survive unchanged.
    message(STATUS "  Building VirtualFSNameEncodingTest...")
    add_executable(VirtualFSNameEncodingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSNameEncodingTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSNameEncodingTest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSNameEncodingTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSNameEncodingTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSNameEncodingTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSNameEncodingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSNameEncodingTest
        COMMAND VirtualFSNameEncodingTest ${CMAKE_BINARY_DIR}/vfs-name-encoding-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSNameEncodingTest")

    # ===== VIRTUALFS EXTRACT SAFETY TEST =====
    # ExtractAll writes nothing outside the destination ("zip slip"): "..",
    # absolute names, writes through a symbolic link and hard links that
    # climb out are refused; hard links land under the destination.
    message(STATUS "  Building VirtualFSExtractSafetyTest...")
    add_executable(VirtualFSExtractSafetyTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSExtractSafetyTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSExtractSafetyTest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSExtractSafetyTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSExtractSafetyTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSExtractSafetyTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSExtractSafetyTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSExtractSafetyTest
        COMMAND VirtualFSExtractSafetyTest ${CMAKE_BINARY_DIR}/vfs-extract-safety-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSExtractSafetyTest")

    # ===== VIRTUALFS TRUNCATED ARCHIVE TEST =====
    # An archive cut inside an entry: the walk ends at the entry that cannot
    # be passed over, and what lies behind it is a read error, not "no such
    # entry".
    message(STATUS "  Building VirtualFSTruncatedArchiveTest...")
    add_executable(VirtualFSTruncatedArchiveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSTruncatedArchiveTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSTruncatedArchiveTest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSTruncatedArchiveTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSTruncatedArchiveTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSTruncatedArchiveTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSTruncatedArchiveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSTruncatedArchiveTest
        COMMAND VirtualFSTruncatedArchiveTest ${CMAKE_BINARY_DIR}/vfs-truncated-archive-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSTruncatedArchiveTest")

    # A file taken out of an archive keeps its dates: ExtractFile and
    # ExtractAll give it the entry's modification date (and follow
    # preserveTimestamps), from a ZIP, a 7z and a tar; a packed file's date
    # survives the round trip.
    message(STATUS "  Building VirtualFSExtractDatesTest...")
    add_executable(VirtualFSExtractDatesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSExtractDatesTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz/miniz.c
    )
    target_include_directories(VirtualFSExtractDatesTest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/miniz
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSExtractDatesTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
        VIRTUALFS_HAS_MINIZ
    )
    target_link_libraries(VirtualFSExtractDatesTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSExtractDatesTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSExtractDatesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSExtractDatesTest
        COMMAND VirtualFSExtractDatesTest ${CMAKE_BINARY_DIR}/vfs-extract-dates-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSExtractDatesTest")
else()
    message(STATUS "  libarchive not found - VirtualFSDeleteTest disabled")
endif()

# ===== VIRTUALFS NESTED MEMORY TEST =====
# Regression test for memory-backed nested archive traversal: an archive
# inside an archive must be opened straight from its bytes, leaving nothing
# in the temp directory. Reuses the libarchive probe from the delete test.
if(LIBARCHIVE_TEST_FOUND)
    message(STATUS "  Building VirtualFSNestedMemoryTest...")

    add_executable(VirtualFSNestedMemoryTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSNestedMemoryTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
    )
    target_include_directories(VirtualFSNestedMemoryTest PRIVATE
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
        ${ULTRACANVAS_ROOT}/VirtualFS/providers
        ${LIBARCHIVE_TEST_INCLUDE_DIRS}
    )
    target_compile_definitions(VirtualFSNestedMemoryTest PRIVATE
        VIRTUALFS_HAS_LIBARCHIVE
    )
    target_link_libraries(VirtualFSNestedMemoryTest PRIVATE
        ${LIBARCHIVE_TEST_LIBRARIES}
        pthread
    )
    target_compile_features(VirtualFSNestedMemoryTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSNestedMemoryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSNestedMemoryTest
        COMMAND VirtualFSNestedMemoryTest ${CMAKE_BINARY_DIR}/vfsnested-test-out
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSNestedMemoryTest")
else()
    message(STATUS "  libarchive not found - VirtualFSNestedMemoryTest disabled")
endif()

# ===== VIRTUALFS RAM DISC TEST =====
# OS-visible RAM disc provisioning. Needs no libarchive - the disc is a
# platform mount, not an archive - but does need the platform back end, so
# the source is picked the same way VirtualFS/CMakeLists.txt picks it.
if(WIN32)
    set(VIRTUALFS_RAMDISK_BACKEND ${ULTRACANVAS_ROOT}/VirtualFS/OS/MSWindows/VirtualFSRamDiskPlatform.cpp)
elseif(APPLE)
    set(VIRTUALFS_RAMDISK_BACKEND ${ULTRACANVAS_ROOT}/VirtualFS/OS/MacOS/VirtualFSRamDiskPlatform.cpp)
elseif(UNIX)
    set(VIRTUALFS_RAMDISK_BACKEND ${ULTRACANVAS_ROOT}/VirtualFS/OS/Linux/VirtualFSRamDiskPlatform.cpp)
endif()

if(VIRTUALFS_RAMDISK_BACKEND)
    message(STATUS "  Building VirtualFSRamDiskTest...")

    add_executable(VirtualFSRamDiskTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VirtualFSRamDiskTest.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSRamDisk.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSManager.cpp
        ${ULTRACANVAS_ROOT}/VirtualFS/core/VirtualFSCompression.cpp
        ${VIRTUALFS_RAMDISK_BACKEND}
    )
    target_include_directories(VirtualFSRamDiskTest PRIVATE
        ${ULTRACANVAS_ROOT}/VirtualFS/include
        ${ULTRACANVAS_ROOT}/VirtualFS/include/VirtualFS
    )
    target_link_libraries(VirtualFSRamDiskTest PRIVATE pthread)
    target_compile_features(VirtualFSRamDiskTest PRIVATE cxx_std_17)
    set_target_properties(VirtualFSRamDiskTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME VirtualFSRamDiskTest
        COMMAND VirtualFSRamDiskTest
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: VirtualFSRamDiskTest")
else()
    message(STATUS "  No RAM disc back end for this platform - VirtualFSRamDiskTest disabled")
endif()

# ===== LABEL PLACEMENT TEST =====
# Session reuse across passes, the spatial index, rotated labels, polyline
# obstacles, priority, suppression, minimum separation, leader lines, point
# anchors and the 1-D axis tick declutter. Pure geometry - no UI stack, no link
# dependencies beyond the solver itself.
message(STATUS "  Building LabelPlacementTest...")
add_executable(LabelPlacementTest
    ${CMAKE_CURRENT_SOURCE_DIR}/LabelPlacementTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasLabelPlacement.cpp
)
target_include_directories(LabelPlacementTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(LabelPlacementTest PRIVATE cxx_std_20)
set_target_properties(LabelPlacementTest PROPERTIES
    OUTPUT_NAME "LabelPlacementTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME LabelPlacementTest
    COMMAND LabelPlacementTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: LabelPlacementTest")

# ===== TONE CURVE TEST =====
# The tone curve model behind the Curves dialog: point management, monotone
# interpolation, lookup tables and the four-curve set. Pure model code - no UI
# stack, no image library.
message(STATUS "  Building ToneCurveTest...")
add_executable(ToneCurveTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ToneCurveTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasToneCurve.cpp
    # Tone-curve presets are read with TryParseFloat, which lives in
    # UltraCanvasTextUtils.cpp; see HTMLReaderTest above.
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
)
target_include_directories(ToneCurveTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(ToneCurveTest PRIVATE cxx_std_20)
set_target_properties(ToneCurveTest PROPERTIES
    OUTPUT_NAME "ToneCurveTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ToneCurveTest
    COMMAND ToneCurveTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ToneCurveTest")

# ===== CHART ENGINE TEST =====
# The engine's model layer: axis ranges and scales, tick generation and
# formatting, layout negotiation, the vertical / horizontal / polar projections
# and the label policy and plan. Pure model code - no UI stack.
message(STATUS "  Building ChartEngineTest...")
add_executable(ChartEngineTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ChartEngineTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartAxis.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartProjection.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartLabels.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartSeries.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartTheme.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartHighlights.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartAnalysis.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartDistribution.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/UltraCanvasParallelAxisModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/UltraCanvasColormap.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasLabelPlacement.cpp
)
target_include_directories(ChartEngineTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(ChartEngineTest PRIVATE cxx_std_20)
# The numbers on the axes, in the person's regional format.
target_link_libraries(ChartEngineTest PRIVATE UltraLocalisation)
set_target_properties(ChartEngineTest PROPERTIES
    OUTPUT_NAME "ChartEngineTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ChartEngineTest
    COMMAND ChartEngineTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ChartEngineTest")

# ===== IMPORTANCE-PERFORMANCE MODEL TEST =====
# The importance-performance chart's model: open Chaikin smoothing, point in
# polygon, the pole of inaccessibility, zone order and classification, levels,
# validation and the Slack preset in both forms. UI-free.
message(STATUS "  Building ImportancePerformanceModelTest...")
add_executable(ImportancePerformanceModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ImportancePerformanceModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasImportancePerformanceModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasChartHighlights.cpp
)
target_include_directories(ImportancePerformanceModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
)
target_compile_features(ImportancePerformanceModelTest PRIVATE cxx_std_20)
set_target_properties(ImportancePerformanceModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ImportancePerformanceModelTest COMMAND ImportancePerformanceModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ImportancePerformanceModelTest")

# ===== TERNARY MODEL TEST =====
# The ternary chart model: shares from raw amounts, the reading direction,
# ticks, validation, the USDA outlines against the class rules, the JSON and
# CSV interchange and the samples. UI-free: the JSON wrapper and its vendored
# engine are compiled in directly, as MatrixModelTest does.
message(STATUS "  Building TernaryModelTest...")
add_executable(TernaryModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TernaryModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasTernaryModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson/yyjson.c
)
target_include_directories(TernaryModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson
)
target_compile_features(TernaryModelTest PRIVATE cxx_std_20)
# The CSV reads and writes numbers through the locale-independent helpers.
target_link_libraries(TernaryModelTest PRIVATE UltraCanvasTextUtils UltraLocalisation)
set_target_properties(TernaryModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TernaryModelTest COMMAND TernaryModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TernaryModelTest")

# ===== CONTROL LIMITS TEST =====
# Statistical process control, UI-free: the d2 / d3 / c4 constants and the
# factors derived from them against the published tables, X-bar-R and I-MR
# limits on hand-checked data, within-subgroup sigma against a shifted
# process, and every Western Electric rule firing on its minimal pattern and
# not on a near miss.
message(STATUS "  Building ControlLimitsTest...")
add_executable(ControlLimitsTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ControlLimitsTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/UltraCanvasControlLimits.cpp
)
target_include_directories(ControlLimitsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ControlLimitsTest PRIVATE cxx_std_20)
set_target_properties(ControlLimitsTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ControlLimitsTest COMMAND ControlLimitsTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ControlLimitsTest")

# ===== SPIRAL MODEL TEST =====
# The spiral plot model: where a time lands on the spiral, the value range,
# what each sample covers, validation and the samples. UI-free.
message(STATUS "  Building SpiralModelTest...")
add_executable(SpiralModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpiralModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasSpiralModel.cpp
)
target_include_directories(SpiralModelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpiralModelTest PRIVATE cxx_std_20)
set_target_properties(SpiralModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpiralModelTest COMMAND SpiralModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpiralModelTest")

# ===== RIDGELINE MODEL TEST =====
# The ridgeline model: quantiles, bandwidth rules, the kernel density (area,
# bounds, binning), the x range, the scales, statistics, sorting, validation
# the samples, several series, the wrapping axis, tail cut, binned curves and
# the JSON and CSV round trips. UI-free.
message(STATUS "  Building RidgelineModelTest...")
add_executable(RidgelineModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/RidgelineModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Charts/Engine/Charts/UltraCanvasRidgelineModel.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson/yyjson.c
)
target_include_directories(RidgelineModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/UltraCanvas/third_party/yyjson
)
target_compile_features(RidgelineModelTest PRIVATE cxx_std_20)
# The CSV reads and writes numbers through the locale-independent helpers.
target_link_libraries(RidgelineModelTest PRIVATE UltraCanvasTextUtils)
set_target_properties(RidgelineModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME RidgelineModelTest COMMAND RidgelineModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: RidgelineModelTest")

# ===== HISTOGRAM MODEL TEST =====
# The image histogram model: every pixel layout, premultiplied and
# transparent pixels, luminosity, statistics and percentiles. UI-free.
message(STATUS "  Building HistogramModelTest...")
add_executable(HistogramModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/HistogramModelTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasHistogramModel.cpp
)
target_include_directories(HistogramModelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(HistogramModelTest PRIVATE cxx_std_20)
set_target_properties(HistogramModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME HistogramModelTest COMMAND HistogramModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: HistogramModelTest")

# ===== ELEMENT PLUGIN TEST =====
# The element plugin registry, create-by-name, keyword text dispatch, the named
# property surface, the ABI handshake, and a real end-to-end DSO load: two test
# plugins are built as MODULE libraries and loaded through the host vtable.
# The test supplies its own minimal UltraCanvasUIElement stand-in (see
# ElementPluginTestSupport.h) so no UI stack is needed.
message(STATUS "  Building ElementPluginTest...")
add_library(TestElementPlugin MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/TestElementPlugin.cpp
)
add_library(TestRefusingPlugin MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/TestRefusingPlugin.cpp
)
# Built for a newer host table than this framework's: refused by the handshake.
add_library(TestNewerPlugin MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/TestNewerPlugin.cpp
)
# Compiled against other framework headers, and from before plugins said
# which: the loader calls neither.
add_library(TestOtherHeadersPlugin MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/TestOtherHeadersPlugin.cpp
)
target_compile_definitions(TestOtherHeadersPlugin PRIVATE ULTRACANVAS_TEST_OTHER_HEADERS)
add_library(TestNoHeadersIdPlugin MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/TestOtherHeadersPlugin.cpp
)
target_compile_definitions(TestNoHeadersIdPlugin PRIVATE ULTRACANVAS_TEST_NO_HEADERS_ID)
foreach(plugin TestElementPlugin TestRefusingPlugin TestNewerPlugin TestOtherHeadersPlugin TestNoHeadersIdPlugin)
    target_include_directories(${plugin} PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_GENERATED_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_compile_features(${plugin} PRIVATE cxx_std_20)
    set_target_properties(${plugin} PROPERTIES
        PREFIX ""
        POSITION_INDEPENDENT_CODE ON
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Plugins/TestElements
    )
endforeach()

add_executable(ElementPluginTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ElementPluginTest.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasElementPlugins.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasPluginLoader.cpp
)
target_include_directories(ElementPluginTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_GENERATED_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_features(ElementPluginTest PRIVATE cxx_std_20)
target_link_libraries(ElementPluginTest PRIVATE ${CMAKE_DL_LIBS})
add_dependencies(ElementPluginTest TestElementPlugin TestRefusingPlugin TestNewerPlugin
                 TestOtherHeadersPlugin TestNoHeadersIdPlugin)
set_target_properties(ElementPluginTest PROPERTIES
    OUTPUT_NAME "ElementPluginTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME ElementPluginTest
    COMMAND ElementPluginTest ${CMAKE_BINARY_DIR}/Plugins/TestElements
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: ElementPluginTest")

# ===== EPS PROBE TEST =====
# Parses the shipped media/vector/EPS samples through the EPS plugin and reports
# the interpreter's diagnostics; with cairo it also rasterizes to PNG for
# comparison against a ghostscript rendering of the same file.
if(TARGET UltraCanvasEPSPlugin)
    message(STATUS "  Building EPSProbeTest...")
    add_executable(EPSProbeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EPSProbeTest.cpp
    )
    target_include_directories(EPSProbeTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
    )
    target_compile_features(EPSProbeTest PRIVATE cxx_std_20)
    target_compile_definitions(EPSProbeTest PRIVATE
        EPS_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/media/vector/EPS"
    )
    target_link_libraries(EPSProbeTest PRIVATE UltraCanvasEPSPlugin UltraCanvas)
    if(NOT WIN32)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(EPSPROBE_CAIRO cairo)
            if(EPSPROBE_CAIRO_FOUND)
                target_compile_definitions(EPSProbeTest PRIVATE EPSPROBE_HAVE_CAIRO=1)
                target_include_directories(EPSProbeTest PRIVATE ${EPSPROBE_CAIRO_INCLUDE_DIRS})
                target_link_libraries(EPSProbeTest PRIVATE ${EPSPROBE_CAIRO_LIBRARIES})
            endif()
        endif()
    endif()
    set_target_properties(EPSProbeTest PROPERTIES
        OUTPUT_NAME "EPSProbeTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EPSProbeTest COMMAND EPSProbeTest)
    message(STATUS "    Test registered: EPSProbeTest")
endif()

# Small PostScript programs that ask for too much - memory, stack, work - or
# change what is being read: each has to end, with its warning.
if(TARGET UltraCanvasEPSPlugin)
    message(STATUS "  Building EPSLimitsTest...")
    add_executable(EPSLimitsTest ${CMAKE_CURRENT_SOURCE_DIR}/EPSLimitsTest.cpp)
    target_include_directories(EPSLimitsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EPSLimitsTest PRIVATE cxx_std_20)
    target_link_libraries(EPSLimitsTest PRIVATE UltraCanvasEPSPlugin UltraCanvas)
    set_target_properties(EPSLimitsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME EPSLimitsTest COMMAND EPSLimitsTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(EPSLimitsTest PROPERTIES TIMEOUT 300)
    message(STATUS "    Test registered: EPSLimitsTest")
endif()

# Round-trips a VectorDocument through the Vector plugin's EPS writer and the
# EPS plugin's PostScript interpreter: DSC header, every operator understood,
# no interpreter warnings, and (with cairo) pixel placement. Needs both
# plugins.
if(TARGET UltraCanvasEPSPlugin AND TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building EPSWriterTest...")
    add_executable(EPSWriterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EPSWriterTest.cpp
    )
    target_include_directories(EPSWriterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EPSWriterTest PRIVATE cxx_std_20)
    target_link_libraries(EPSWriterTest PRIVATE
        UltraCanvasVectorPlugin UltraCanvasEPSPlugin UltraCanvas)
    if(NOT WIN32)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(EPSWRITER_CAIRO cairo)
            if(EPSWRITER_CAIRO_FOUND)
                target_compile_definitions(EPSWriterTest PRIVATE EPSWRITER_HAVE_CAIRO=1)
                target_include_directories(EPSWriterTest PRIVATE ${EPSWRITER_CAIRO_INCLUDE_DIRS})
                target_link_libraries(EPSWriterTest PRIVATE ${EPSWRITER_CAIRO_LIBRARIES})
            endif()
        endif()
    endif()
    set_target_properties(EPSWriterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EPSWriterTest COMMAND EPSWriterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EPSWriterTest")
else()
    message(STATUS "  EPSWriterTest skipped (needs UltraCanvasEPSPlugin and UltraCanvasVectorPlugin)")
endif()

# CDRWriterTest: see VectorFormatsTests.cmake (shared with Windows CI).

# Round-trips a VectorDocument through the Vector plugin's SVG converter in
# both directions (export -> import, structural comparison), rasterizes the
# export through the framework's real SVG pipeline, and parses a hand-written
# snippet for importer robustness.
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building SVGConverterTest...")
    add_executable(SVGConverterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SVGConverterTest.cpp
    )
    target_include_directories(SVGConverterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SVGConverterTest PRIVATE cxx_std_20)
    target_link_libraries(SVGConverterTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(SVGConverterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SVGConverterTest COMMAND SVGConverterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SVGConverterTest")
else()
    message(STATUS "  SVGConverterTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# Pins that the SVG reader and writer treat numbers as dot-decimal, which is
# what the format specifies, rather than reading them through LC_NUMERIC - the
# defect that made `opacity="0.25"` render as 0 (invisible) on a comma-decimal
# desktop. Runs its checks under "C" and again under whichever comma-decimal
# locale the machine has; it reports a skip rather than failing where none is
# installed, so it is safe on a bare runner.
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building SVGLocaleTest...")
    add_executable(SVGLocaleTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SVGLocaleTest.cpp
    )
    target_include_directories(SVGLocaleTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SVGLocaleTest PRIVATE cxx_std_20)
    target_link_libraries(SVGLocaleTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(SVGLocaleTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SVGLocaleTest COMMAND SVGLocaleTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SVGLocaleTest")
else()
    message(STATUS "  SVGLocaleTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# The same rule for every other vector writer, and through the half
# check_locale_numbers.py cannot see: a stream renders its numbers through the
# C++ global locale, which a host sets to honour the desktop's language, and
# the checker reads one file at a time and never sees the locale of a stream a
# writer was handed. One drawing is written by all ten writers twice - once
# under "C", once under a comma-decimal locale - and the two files must be
# identical. PDF, EPS and DXF each failed it the first time it ran. Reports a
# skip rather than failing where no comma-decimal locale is installed, and for
# a writer that needs an external tool this machine lacks (DWG wants dxf2dwg).
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building VectorLocaleTest...")
    add_executable(VectorLocaleTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VectorLocaleTest.cpp
    )
    target_include_directories(VectorLocaleTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Vector
    )
    target_compile_features(VectorLocaleTest PRIVATE cxx_std_20)
    target_link_libraries(VectorLocaleTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(VectorLocaleTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VectorLocaleTest COMMAND VectorLocaleTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VectorLocaleTest")
else()
    message(STATUS "  VectorLocaleTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# A drawing with pages (ArtCreator's page manager) through UltraCanvasFileLoader:
# three pages of three sizes saved and read back as XAR and (MuPDF builds) PDF,
# more than one page refused by a format without pages. Files named on the
# command line are opened and their pages listed.
if(TARGET UltraCanvasVectorPlugin)
    add_executable(VectorPagesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VectorPagesTest.cpp
    )
    target_include_directories(VectorPagesTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/Vector
    )
    target_compile_features(VectorPagesTest PRIVATE cxx_std_20)
    target_link_libraries(VectorPagesTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(VectorPagesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VectorPagesTest COMMAND VectorPagesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VectorPagesTest")
endif()

# Validates the Vector plugin's PDF writer: structural checks (an xref table
# whose offsets really point at their objects, resources, operators) plus a
# ghostscript rasterization with pixel checks when gs is installed.
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building PDFVectorWriterTest...")
    add_executable(PDFVectorWriterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PDFVectorWriterTest.cpp
    )
    target_include_directories(PDFVectorWriterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PDFVectorWriterTest PRIVATE cxx_std_20)
    target_link_libraries(PDFVectorWriterTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(PDFVectorWriterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PDFVectorWriterTest COMMAND PDFVectorWriterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PDFVectorWriterTest")
else()
    message(STATUS "  PDFVectorWriterTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# Validates the Vector plugin's EMF, WMF and AI writers: structural record
# walks, plus rasterization through LibreOffice (EMF/WMF) and ghostscript
# (AI) with pixel checks when those tools are installed.
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building MetafileWriterTest...")
    add_executable(MetafileWriterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MetafileWriterTest.cpp
    )
    target_include_directories(MetafileWriterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MetafileWriterTest PRIVATE cxx_std_20)
    target_link_libraries(MetafileWriterTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(MetafileWriterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MetafileWriterTest COMMAND MetafileWriterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MetafileWriterTest")
else()
    message(STATUS "  MetafileWriterTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# Validates the Vector plugin's DXF and DWG writers: structural checks, then
# ezdxf (strict read + audit + structure), LibreOffice rasterization, and -
# when LibreDWG's dxf2dwg is available - the real DWG conversion round-trip.
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building CADWriterTest...")
    add_executable(CADWriterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CADWriterTest.cpp
    )
    target_include_directories(CADWriterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CADWriterTest PRIVATE cxx_std_20)
    target_link_libraries(CADWriterTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(CADWriterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CADWriterTest COMMAND CADWriterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CADWriterTest")
else()
    message(STATUS "  CADWriterTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# ===== VECTOR MODEL TEST =====
# The shared vector document model: Matrix3x3 at double precision, group
# and document bounds through nested transforms, and hit-testing that
# carries the point through ancestor transforms. The model is in the core
# library, so this test builds - and CI runs it - without the Vector
# format-converter plugin; the DXF round trip inside it runs only when the
# plugin is present.
message(STATUS "  Building VectorModelTest...")
add_executable(VectorModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VectorModelTest.cpp
)
target_include_directories(VectorModelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VectorModelTest PRIVATE cxx_std_20)
target_link_libraries(VectorModelTest PRIVATE UltraCanvas)
if(TARGET UltraCanvasVectorPlugin)
    target_link_libraries(VectorModelTest PRIVATE UltraCanvasVectorPlugin)
endif()
set_target_properties(VectorModelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VectorModelTest COMMAND VectorModelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VectorModelTest")

# ===== VECTOR EDIT TEST =====
# The vector editing layer: the Bezier node model (storage round trip,
# split, node types, hit test, polyline fitting), selection bounds and
# rebinding, history undo / redo / coalescing, geometric hit testing and
# the transform / z-order / group / align / distribute / convert operations.
message(STATUS "  Building VectorEditTest...")
add_executable(VectorEditTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VectorEditTest.cpp
)
target_include_directories(VectorEditTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VectorEditTest PRIVATE cxx_std_20)
target_link_libraries(VectorEditTest PRIVATE UltraCanvas)
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if("VectorCanvas" IN_LIST uc_widgets_in)
    target_compile_definitions(VectorEditTest PRIVATE UC_TEST_HAS_VECTOR_CANVAS=1)
else()
    # A lean core builds the canvas as a module: the editing layer is tested,
    # the canvas block is left out.
    target_compile_definitions(VectorEditTest PRIVATE UC_TEST_HAS_VECTOR_CANVAS=0)
endif()
set_target_properties(VectorEditTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VectorEditTest COMMAND VectorEditTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VectorEditTest")

# ===== REFERENCE POINT PICKER TEST =====
# UltraCanvasReferencePointPicker's nine points and SetPoint, and
# UltraCanvasSpinner::SetSnapToStep(false) - ArtCreator's transform bar.
message(STATUS "  Building ReferencePointPickerTest...")
add_executable(ReferencePointPickerTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ReferencePointPickerTest.cpp
)
target_include_directories(ReferencePointPickerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ReferencePointPickerTest PRIVATE cxx_std_20)
target_link_libraries(ReferencePointPickerTest PRIVATE UltraCanvas)
set_target_properties(ReferencePointPickerTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ReferencePointPickerTest COMMAND ReferencePointPickerTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ReferencePointPickerTest")

# ===== TABLE SIZE PICKER TEST =====
# UltraCanvasTableSizePicker: the grid a new table's size is picked on -
# without a window (the size lit, the growing grid, the keys) and as a popup
# under its button in a window (the pointer, a click, Escape, a click
# outside). The window half skips without a display (fails with
# ULTRACANVAS_TEST_DISPLAY_REQUIRED).
message(STATUS "  Building TableSizePickerTest...")
add_executable(TableSizePickerTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TableSizePickerTest.cpp
)
target_include_directories(TableSizePickerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(TableSizePickerTest PRIVATE cxx_std_20)
target_link_libraries(TableSizePickerTest PRIVATE UltraCanvas)
set_target_properties(TableSizePickerTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TableSizePickerTest COMMAND TableSizePickerTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TableSizePickerTest")

# ===== TABLE FORMAT BOX TEST =====
# UltraCanvasTableFormatBox: the box of table designs, cell borders and
# backgrounds - its buttons over a table in a window, and as a popup under a
# button. Skips without a display (fails with
# ULTRACANVAS_TEST_DISPLAY_REQUIRED).
message(STATUS "  Building TableFormatBoxTest...")
add_executable(TableFormatBoxTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TableFormatBoxTest.cpp
)
target_include_directories(TableFormatBoxTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(TableFormatBoxTest PRIVATE cxx_std_20)
target_link_libraries(TableFormatBoxTest PRIVATE UltraCanvas)
set_target_properties(TableFormatBoxTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TableFormatBoxTest COMMAND TableFormatBoxTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TableFormatBoxTest")

# VectorEdit::SnapToPixels: shapes onto the pixel grid of an icon's size -
# whole-pixel line widths, odd widths on pixel centres, even widths and
# fills on pixel edges, paths made absolute with their control points
# following their nodes, transforms that scale and move followed, rotated
# shapes and text left alone.
message(STATUS "  Building VectorPixelSnapTest...")
add_executable(VectorPixelSnapTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VectorPixelSnapTest.cpp
)
target_include_directories(VectorPixelSnapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VectorPixelSnapTest PRIVATE cxx_std_20)
target_link_libraries(VectorPixelSnapTest PRIVATE UltraCanvas)
set_target_properties(VectorPixelSnapTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VectorPixelSnapTest COMMAND VectorPixelSnapTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VectorPixelSnapTest")

# A picture in a drawing keeps its own pixels when the drawing is shown
# larger than a pixel a unit: placed smaller than its pixel size and zoomed
# in, enlarged by its own transform, turned, drawn smaller (a filtered
# reduction), and named by a file path (proportions kept in its box).
message(STATUS "  Building VectorPictureZoomTest...")
add_executable(VectorPictureZoomTest
    ${CMAKE_CURRENT_SOURCE_DIR}/VectorPictureZoomTest.cpp
)
target_include_directories(VectorPictureZoomTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(VectorPictureZoomTest PRIVATE cxx_std_20)
target_link_libraries(VectorPictureZoomTest PRIVATE UltraCanvas)
set_target_properties(VectorPictureZoomTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME VectorPictureZoomTest COMMAND VectorPictureZoomTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: VectorPictureZoomTest")

# ===== RENDER CONTEXT TEST =====
# The compositing and geometry API of IRenderContext on an offscreen
# surface: blend modes, groups, masks, hit testing, transform readback,
# conic / mesh / pixmap patterns, text outlines. Pixels are sampled back,
# so it needs no display.
message(STATUS "  Building RenderContextTest...")
add_executable(RenderContextTest
    ${CMAKE_CURRENT_SOURCE_DIR}/RenderContextTest.cpp
)
target_include_directories(RenderContextTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(RenderContextTest PRIVATE cxx_std_20)
target_link_libraries(RenderContextTest PRIVATE UltraCanvas)
set_target_properties(RenderContextTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME RenderContextTest COMMAND RenderContextTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: RenderContextTest")

# ===== BUTTON ICON PIXEL TEST =====
# A button's icon lands on whole pixels, wherever centring it puts it: a
# square icon centred at a half pixel is drawn offscreen and read back for
# blurred (grey) edges. Needs no display.
message(STATUS "  Building ButtonIconPixelTest...")
add_executable(ButtonIconPixelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ButtonIconPixelTest.cpp
)
target_include_directories(ButtonIconPixelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ButtonIconPixelTest PRIVATE cxx_std_20)
target_link_libraries(ButtonIconPixelTest PRIVATE UltraCanvas)
set_target_properties(ButtonIconPixelTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ButtonIconPixelTest COMMAND ButtonIconPixelTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ButtonIconPixelTest")

# ===== TEXT CENTRED ON CAPITALS TEST =====
# A segmented control's captions and a spreadsheet's cells centre their
# capitals on the segment's or row's middle, as a button does, rather than
# the text's line box, which sits high or low with the font. Offscreen; needs
# no display.
message(STATUS "  Building TextCentredOnCapsTest...")
add_executable(TextCentredOnCapsTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TextCentredOnCapsTest.cpp
)
target_include_directories(TextCentredOnCapsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(TextCentredOnCapsTest PRIVATE cxx_std_20)
target_link_libraries(TextCentredOnCapsTest PRIVATE UltraCanvas)
set_target_properties(TextCentredOnCapsTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TextCentredOnCapsTest COMMAND TextCentredOnCapsTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TextCentredOnCapsTest")

# ===== LIGHT TEXT BOOST TEST =====
# Light text on a dark ground is drawn a second time, so it keeps the weight
# cairo's blend in sRGB numbers takes from it: more light than without, the
# same pixels covered; dark and translucent ink as before. Offscreen; needs
# no display.
message(STATUS "  Building LightTextBoostTest...")
add_executable(LightTextBoostTest
    ${CMAKE_CURRENT_SOURCE_DIR}/LightTextBoostTest.cpp
)
target_include_directories(LightTextBoostTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(LightTextBoostTest PRIVATE cxx_std_20)
target_link_libraries(LightTextBoostTest PRIVATE UltraCanvas)
set_target_properties(LightTextBoostTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME LightTextBoostTest COMMAND LightTextBoostTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: LightTextBoostTest")

# ===== TEXT LAYOUT CACHE TEST =====
# The text layout an element draws with is built once and kept: ten draws
# of a label, or of a button shortened in the middle, make one layout on
# the render context (TextLayoutsCreated); a changed text, font or width
# makes one more, a changed colour none. Offscreen; needs no display.
message(STATUS "  Building TextLayoutCacheTest...")
add_executable(TextLayoutCacheTest
    ${CMAKE_CURRENT_SOURCE_DIR}/TextLayoutCacheTest.cpp
)
target_include_directories(TextLayoutCacheTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(TextLayoutCacheTest PRIVATE cxx_std_20)
target_link_libraries(TextLayoutCacheTest PRIVATE UltraCanvas)
set_target_properties(TextLayoutCacheTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME TextLayoutCacheTest COMMAND TextLayoutCacheTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: TextLayoutCacheTest")

message(STATUS "  Building ButtonGrowToFitTest...")
add_executable(ButtonGrowToFitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ButtonGrowToFitTest.cpp
)
target_include_directories(ButtonGrowToFitTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ButtonGrowToFitTest PRIVATE cxx_std_20)
target_link_libraries(ButtonGrowToFitTest PRIVATE UltraCanvas)
set_target_properties(ButtonGrowToFitTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ButtonGrowToFitTest COMMAND ButtonGrowToFitTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ButtonGrowToFitTest")

message(STATUS "  Building DropdownFitWidthTest...")
add_executable(DropdownFitWidthTest
    ${CMAKE_CURRENT_SOURCE_DIR}/DropdownFitWidthTest.cpp
)
target_include_directories(DropdownFitWidthTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(DropdownFitWidthTest PRIVATE cxx_std_20)
target_link_libraries(DropdownFitWidthTest PRIVATE UltraCanvas)
set_target_properties(DropdownFitWidthTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME DropdownFitWidthTest COMMAND DropdownFitWidthTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: DropdownFitWidthTest")

message(STATUS "  Building FieldNaturalHeightTest...")
add_executable(FieldNaturalHeightTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FieldNaturalHeightTest.cpp
)
target_include_directories(FieldNaturalHeightTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(FieldNaturalHeightTest PRIVATE cxx_std_20)
target_link_libraries(FieldNaturalHeightTest PRIVATE UltraCanvas)
set_target_properties(FieldNaturalHeightTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FieldNaturalHeightTest COMMAND FieldNaturalHeightTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FieldNaturalHeightTest")

message(STATUS "  Building SpreadsheetSortMenuTest...")
add_executable(SpreadsheetSortMenuTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetSortMenuTest.cpp
)
target_include_directories(SpreadsheetSortMenuTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetSortMenuTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetSortMenuTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetSortMenuTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetSortMenuTest COMMAND SpreadsheetSortMenuTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetSortMenuTest")

message(STATUS "  Building SpreadsheetFunctionMenuTest...")
add_executable(SpreadsheetFunctionMenuTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetFunctionMenuTest.cpp
)
target_include_directories(SpreadsheetFunctionMenuTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetFunctionMenuTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetFunctionMenuTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetFunctionMenuTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetFunctionMenuTest COMMAND SpreadsheetFunctionMenuTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetFunctionMenuTest")

# ===== SPREADSHEET ENTRY TEST =====
# Typed amounts, number format codes, Delete and cut, formulas completed, the
# range of a new SUM, rows and columns, the cell and header menus. No window.
message(STATUS "  Building SpreadsheetEntryTest...")
add_executable(SpreadsheetEntryTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetEntryTest.cpp
)
target_include_directories(SpreadsheetEntryTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetEntryTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetEntryTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetEntryTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetEntryTest COMMAND SpreadsheetEntryTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetEntryTest")

# The same in a real window, light and dark: texts over the empty cells beside
# them, cut cells pale, the range dragged into a formula, the function list,
# misspelled words underlined. Needs a display: build.yml runs it on Xvfb.
message(STATUS "  Building SpreadsheetEntryWindowTest...")
add_executable(SpreadsheetEntryWindowTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetEntryWindowTest.cpp
)
target_include_directories(SpreadsheetEntryWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetEntryWindowTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetEntryWindowTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetEntryWindowTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetEntryWindowTest COMMAND SpreadsheetEntryWindowTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetEntryWindowTest")

# ===== SPREADSHEET POINT MODE TEST =====
# The grid's editing gestures through its own event handling, no window:
# clicking / dragging cells into a formula being typed, Ctrl+D / Ctrl+R,
# the fill handle's copy mode, and renaming a sheet.
message(STATUS "  Building SpreadsheetPointModeTest...")
add_executable(SpreadsheetPointModeTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetPointModeTest.cpp
)
target_include_directories(SpreadsheetPointModeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetPointModeTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetPointModeTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetPointModeTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetPointModeTest COMMAND SpreadsheetPointModeTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetPointModeTest")

# ===== SPREADSHEET VALIDATION GRID TEST =====
# The grid enforcing data validation on a typed entry: Stop / Warning answers
# (Retry, Cancel, Accept, late answers), the list rule's items, and a typed
# value being an undo step. No window.
message(STATUS "  Building SpreadsheetValidationGridTest...")
add_executable(SpreadsheetValidationGridTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetValidationGridTest.cpp
)
target_include_directories(SpreadsheetValidationGridTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetValidationGridTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetValidationGridTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetValidationGridTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetValidationGridTest COMMAND SpreadsheetValidationGridTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetValidationGridTest")

# ===== SPREADSHEET CLIPBOARD TEST =====
# Copy and Paste through the system clipboard (a stand-in backend): text and
# an HTML table out, another program's table or text in, undo. No window.
message(STATUS "  Building SpreadsheetClipboardTest...")
add_executable(SpreadsheetClipboardTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetClipboardTest.cpp
)
target_include_directories(SpreadsheetClipboardTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetClipboardTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetClipboardTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetClipboardTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetClipboardTest COMMAND SpreadsheetClipboardTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetClipboardTest")

# ===== SPREADSHEET PRINT TEST =====
# A sheet cut into pages (paper, orientation, print area, breaks, fit, title
# rows) and written as a PDF. No window.
message(STATUS "  Building SpreadsheetPrintTest...")
add_executable(SpreadsheetPrintTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetPrintTest.cpp
)
target_include_directories(SpreadsheetPrintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetPrintTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetPrintTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetPrintTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetPrintTest COMMAND SpreadsheetPrintTest ${CMAKE_BINARY_DIR}/spreadsheet-print-test.pdf
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetPrintTest")

# ===== SPREADSHEET KEYBOARD MOVE TEST =====
# A keyboard move (arrows, Enter, Tab, Home, End, Ctrl+arrow) selects the
# cell it lands on; Shift+arrow still extends. No window.
message(STATUS "  Building SpreadsheetKeyboardMoveTest...")
add_executable(SpreadsheetKeyboardMoveTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetKeyboardMoveTest.cpp
)
target_include_directories(SpreadsheetKeyboardMoveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetKeyboardMoveTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetKeyboardMoveTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetKeyboardMoveTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetKeyboardMoveTest COMMAND SpreadsheetKeyboardMoveTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetKeyboardMoveTest")

# ===== SPREADSHEET RECALC TEST =====
# Formulas follow their inputs - through chains, ranges, other sheets and
# names - however a cell changes: typing, clearing, paste, undo, inserting a
# row, sorting, a write into the sheet itself. No window.
message(STATUS "  Building SpreadsheetRecalcTest...")
add_executable(SpreadsheetRecalcTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetRecalcTest.cpp
)
target_include_directories(SpreadsheetRecalcTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetRecalcTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetRecalcTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetRecalcTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetRecalcTest COMMAND SpreadsheetRecalcTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetRecalcTest")

# ROW, COLUMN, OFFSET and INDIRECT: the formula's own cell, the cells they end
# up reading followed, other sheets, .xlsx and .ods. No window.
message(STATUS "  Building SpreadsheetReferenceFunctionsTest...")
add_executable(SpreadsheetReferenceFunctionsTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetReferenceFunctionsTest.cpp
)
target_include_directories(SpreadsheetReferenceFunctionsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetReferenceFunctionsTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetReferenceFunctionsTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetReferenceFunctionsTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetReferenceFunctionsTest COMMAND SpreadsheetReferenceFunctionsTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetReferenceFunctionsTest")

# ===== SPREADSHEET ROW UNDO TEST =====
# Inserting and deleting rows and columns undo and redo exactly: cells, row
# heights, merges, the formulas on the sheet and on others naming it. No window.
message(STATUS "  Building SpreadsheetRowUndoTest...")
add_executable(SpreadsheetRowUndoTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetRowUndoTest.cpp
)
target_include_directories(SpreadsheetRowUndoTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetRowUndoTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetRowUndoTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetRowUndoTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetRowUndoTest COMMAND SpreadsheetRowUndoTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetRowUndoTest")

# ===== SPREADSHEET NAMED RANGE TEST =====
# Workbook names and their scope: a scoped name is seen only from its sheet
# and covers it, one name per scope, #NAME? for none, renames and inserted
# rows followed. No window.
message(STATUS "  Building SpreadsheetNamedRangeTest...")
add_executable(SpreadsheetNamedRangeTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetNamedRangeTest.cpp
)
target_include_directories(SpreadsheetNamedRangeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetNamedRangeTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetNamedRangeTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetNamedRangeTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetNamedRangeTest COMMAND SpreadsheetNamedRangeTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: SpreadsheetNamedRangeTest")

# ===== FILELOADER OFFICE KIND TEST =====
# What an office suite opens a file as (DetectOfficeDocumentKind), by
# extension and by package content, and the Open / Save dialog types for the
# three kinds. No window.
message(STATUS "  Building FileLoaderOfficeKindTest...")
add_executable(FileLoaderOfficeKindTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderOfficeKindTest.cpp
)
target_include_directories(FileLoaderOfficeKindTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(FileLoaderOfficeKindTest PRIVATE cxx_std_20)
target_link_libraries(FileLoaderOfficeKindTest PRIVATE UltraCanvas)
# The vector readers draw the sample .ppt's chart, a Windows metafile picture.
if(TARGET UltraCanvasVectorPlugin)
    target_link_libraries(FileLoaderOfficeKindTest PRIVATE UltraCanvasVectorPlugin)
    target_compile_definitions(FileLoaderOfficeKindTest PRIVATE OFFICETEST_HAS_VECTOR_PLUGIN=1)
endif()
target_compile_definitions(FileLoaderOfficeKindTest PRIVATE
    OFFICETEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    OFFICETEST_MEDIA_DOCS_DIR="${ULTRACANVAS_ROOT}/media/docs")
set_target_properties(FileLoaderOfficeKindTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FileLoaderOfficeKindTest COMMAND FileLoaderOfficeKindTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FileLoaderOfficeKindTest")

# ===== DECOMPRESS LIMIT TEST =====
# The in-memory limit: a small stream that inflates past it is refused
# (TooLarge) by VirtualFS's buffer codecs, its archive reads and the file
# loader's transparent decompression, and the loader and VirtualFS share one
# limit. No window.
if(TARGET VirtualFS)
    message(STATUS "  Building DecompressLimitTest...")
    add_executable(DecompressLimitTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DecompressLimitTest.cpp
    )
    target_include_directories(DecompressLimitTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DecompressLimitTest PRIVATE cxx_std_20)
    target_link_libraries(DecompressLimitTest PRIVATE UltraCanvas)
    set_target_properties(DecompressLimitTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DecompressLimitTest
             COMMAND DecompressLimitTest ${CMAKE_BINARY_DIR}/decompress-limit-out
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DecompressLimitTest")
endif()

# ===== OFFICE TEMPLATES TEST =====
# The templates UltraOffice ships (media/templates/office/) are made by this
# test's --write mode with the framework's writers; the test checks that each
# is there, is a template of its kind, loads, and holds what the test makes.
# No window.
message(STATUS "  Building OfficeTemplatesTest...")
add_executable(OfficeTemplatesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/OfficeTemplatesTest.cpp
)
target_include_directories(OfficeTemplatesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(OfficeTemplatesTest PRIVATE cxx_std_20)
target_link_libraries(OfficeTemplatesTest PRIVATE UltraCanvas)
target_compile_definitions(OfficeTemplatesTest PRIVATE
    OFFICETEMPLATES_DIR="${CMAKE_SOURCE_DIR}/media/templates/office")
set_target_properties(OfficeTemplatesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME OfficeTemplatesTest COMMAND OfficeTemplatesTest ${CMAKE_BINARY_DIR}/office-templates-test
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: OfficeTemplatesTest")

# ===== ULTRAOFFICE TEMPLATE WINDOW TEST =====
# UltraOffice's window, built from the application's own sources (all but
# main.cpp, so a file the app gains is compiled here too): the shipped
# templates are offered, and each opens as a new, untitled document of its
# kind, the template left unchanged. Opens a window (build.yml's framework
# window tests run it under Xvfb).
if(BUILD_ULTRAOFFICE AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    message(STATUS "  Building UltraOfficeTemplateWindowTest...")
    file(GLOB _ultraOfficeSources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/Apps/UltraOffice/*.cpp)
    list(FILTER _ultraOfficeSources EXCLUDE REGEX "/main\\.cpp$")
    # The window names its version when it starts UltraFeedback ("Report a
    # problem"); the application's own target defines it, these tests build
    # the same sources themselves.
    set_source_files_properties(${CMAKE_SOURCE_DIR}/Apps/UltraOffice/UltraOfficeWindow.cpp PROPERTIES
        COMPILE_DEFINITIONS "ULTRAOFFICE_VERSION=\"${ULTRAOFFICE_VERSION}\"")
    add_executable(UltraOfficeTemplateWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraOfficeTemplateWindowTest.cpp
        ${_ultraOfficeSources}
    )
    target_include_directories(UltraOfficeTemplateWindowTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Apps/UltraOffice ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(UltraOfficeTemplateWindowTest PRIVATE cxx_std_20)
    target_link_libraries(UltraOfficeTemplateWindowTest PRIVATE UltraCanvas)
    if(TARGET fmt::fmt)
        target_link_libraries(UltraOfficeTemplateWindowTest PRIVATE fmt::fmt)
    endif()
    set_target_properties(UltraOfficeTemplateWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOfficeTemplateWindowTest COMMAND UltraOfficeTemplateWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraOfficeTemplateWindowTest")
endif()

# ===== ULTRAOFFICE SETTINGS TESTS =====
# The settings' model (Apps/UltraOffice/UltraOfficeSettings.h) with no
# window: defaults, ranges, a save and a fresh load. And in the real window
# (build.yml's framework window tests run it under Xvfb): each kind's view
# group at the toolbar's right end, staying whole in a narrow window; the
# document's fits, the text width's share of the view; the Settings window's
# pages, a change saved, applied at once and read back.
if(BUILD_ULTRAOFFICE)
    message(STATUS "  Building UltraOfficeSettingsTest...")
    add_executable(UltraOfficeSettingsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraOfficeSettingsTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraOffice/UltraOfficeSettings.cpp
    )
    target_include_directories(UltraOfficeSettingsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Apps/UltraOffice)
    target_compile_features(UltraOfficeSettingsTest PRIVATE cxx_std_20)
    target_link_libraries(UltraOfficeSettingsTest PRIVATE UltraCanvas)
    set_target_properties(UltraOfficeSettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOfficeSettingsTest COMMAND UltraOfficeSettingsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraOfficeSettingsTest")
endif()
if(BUILD_ULTRAOFFICE AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    message(STATUS "  Building UltraOfficeSettingsWindowTest...")
    add_executable(UltraOfficeSettingsWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraOfficeSettingsWindowTest.cpp
        ${_ultraOfficeSources}
    )
    target_include_directories(UltraOfficeSettingsWindowTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Apps/UltraOffice ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(UltraOfficeSettingsWindowTest PRIVATE cxx_std_20)
    target_link_libraries(UltraOfficeSettingsWindowTest PRIVATE UltraCanvas)
    if(TARGET fmt::fmt)
        target_link_libraries(UltraOfficeSettingsWindowTest PRIVATE fmt::fmt)
    endif()
    set_target_properties(UltraOfficeSettingsWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOfficeSettingsWindowTest COMMAND UltraOfficeSettingsWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraOfficeSettingsWindowTest")

    # The tool tables (Apps/UltraOffice/UltraOfficeTools.h): every tool of
    # the command tabs' bars and the view group in the table, a panel for
    # each entry, unique ids, the value entries' getters and setters round-
    # tripping on a document, a sheet and a deck. Opens a window.
    message(STATUS "  Building UltraOfficeToolTableTest...")
    add_executable(UltraOfficeToolTableTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraOfficeToolTableTest.cpp
        ${_ultraOfficeSources}
    )
    target_include_directories(UltraOfficeToolTableTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Apps/UltraOffice ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(UltraOfficeToolTableTest PRIVATE cxx_std_20)
    target_link_libraries(UltraOfficeToolTableTest PRIVATE UltraCanvas)
    if(TARGET fmt::fmt)
        target_link_libraries(UltraOfficeToolTableTest PRIVATE fmt::fmt)
    endif()
    set_target_properties(UltraOfficeToolTableTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOfficeToolTableTest COMMAND UltraOfficeToolTableTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraOfficeToolTableTest")

    # The tool panels (Apps/UltraOffice/UltraOfficePanels.h) in the window:
    # the default layout, the top row, every tool in its panel, values edited
    # in place, the context panels, a reorder saved and restored after a
    # restart, the toolbar as a setting, the icon rail and its flyout, F6.
    # Opens a window.
    message(STATUS "  Building UltraOfficePanelsWindowTest...")
    add_executable(UltraOfficePanelsWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraOfficePanelsWindowTest.cpp
        ${_ultraOfficeSources}
    )
    target_include_directories(UltraOfficePanelsWindowTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/Apps/UltraOffice ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(UltraOfficePanelsWindowTest PRIVATE cxx_std_20)
    target_link_libraries(UltraOfficePanelsWindowTest PRIVATE UltraCanvas)
    if(TARGET fmt::fmt)
        target_link_libraries(UltraOfficePanelsWindowTest PRIVATE fmt::fmt)
    endif()
    set_target_properties(UltraOfficePanelsWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraOfficePanelsWindowTest COMMAND UltraOfficePanelsWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraOfficePanelsWindowTest")
endif()

# ===== SPREADSHEET WORKBOOK ROUND-TRIP TEST =====
# What a sheet holds besides its cells - frozen panes, hidden rows and columns,
# named ranges of the workbook and of a sheet, the auto-filter, the print area
# and print settings, merges - saved as .xlsx and .ods and loaded back; where
# soffice is installed, also through LibreOffice's conversion of each. No window.
message(STATUS "  Building SpreadsheetWorkbookRoundTripTest...")
add_executable(SpreadsheetWorkbookRoundTripTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetWorkbookRoundTripTest.cpp
)
target_include_directories(SpreadsheetWorkbookRoundTripTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetWorkbookRoundTripTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetWorkbookRoundTripTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetWorkbookRoundTripTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetWorkbookRoundTripTest COMMAND SpreadsheetWorkbookRoundTripTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_tests_properties(SpreadsheetWorkbookRoundTripTest PROPERTIES TIMEOUT 300)
message(STATUS "    Test registered: SpreadsheetWorkbookRoundTripTest")

# ===== SPREADSHEET CHART TESTS =====
# Charts on a sheet (UltraCanvasSpreadsheetChart.h): made from a block of
# cells, read again when the cells change, and kept by .xlsx (a drawing and
# chart parts with c:f references) and .ods (chart objects in table:shapes) -
# through LibreOffice's conversion too where soffice is installed. The draw
# test paints the grid on an off-screen raster: the chart where it stands,
# scrolled, selected, moved, resized, deleted and undone, and printed. No
# window.
message(STATUS "  Building SpreadsheetChartRoundTripTest...")
add_executable(SpreadsheetChartRoundTripTest ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetChartRoundTripTest.cpp)
target_include_directories(SpreadsheetChartRoundTripTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetChartRoundTripTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetChartRoundTripTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetChartRoundTripTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetChartRoundTripTest COMMAND SpreadsheetChartRoundTripTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_tests_properties(SpreadsheetChartRoundTripTest PROPERTIES TIMEOUT 300)
message(STATUS "    Test registered: SpreadsheetChartRoundTripTest")
# Draws charts and counts their pixels: nothing to draw in a core built
# without the chart engine (ULTRACANVAS_ENABLE_CHARTS=OFF).
if(ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building SpreadsheetChartDrawTest...")
    add_executable(SpreadsheetChartDrawTest ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetChartDrawTest.cpp)
    target_include_directories(SpreadsheetChartDrawTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetChartDrawTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetChartDrawTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetChartDrawTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetChartDrawTest COMMAND SpreadsheetChartDrawTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SpreadsheetChartDrawTest PROPERTIES TIMEOUT 300)
    message(STATUS "    Test registered: SpreadsheetChartDrawTest")
else()
    message(STATUS "  SpreadsheetChartDrawTest skipped (charts not present)")
endif()
# ===== SPREADSHEET PICTURE TEST =====
# Pictures on a sheet (UltraCanvasSpreadsheetPicture.h): placed at a cell,
# drawn on an off-screen raster where they stand, selected, moved, resized
# (a corner keeps the proportions), deleted and undone, printed, and kept by
# .xlsx (xdr:pic and xl/media) and .ods (draw:image and Pictures/) beside a
# chart - Excel's one-cell anchor and LibreOffice's frame in a cell too. No
# window.
message(STATUS "  Building SpreadsheetPictureTest...")
add_executable(SpreadsheetPictureTest ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetPictureTest.cpp)
target_include_directories(SpreadsheetPictureTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetPictureTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetPictureTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetPictureTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetPictureTest COMMAND SpreadsheetPictureTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_tests_properties(SpreadsheetPictureTest PROPERTIES TIMEOUT 300)
message(STATUS "    Test registered: SpreadsheetPictureTest")
# ===== SPREADSHEET PIVOT TEST =====
# Pivot tables (UltraCanvasSpreadsheetPivot.h) without a display: sums,
# counts, averages and the other summaries against hand-worked values;
# several row and column fields with subtotals and grand totals; filters,
# hidden items, order, dates grouped by years / quarters / months and
# numbers by a step; shares of the totals; the grid's read-only cells,
# refresh on a source change and drill-down; .xlsx and .ods round trips;
# LibreOffice's conversions of our files and pivots LibreOffice makes itself
# (both skipped without soffice).
message(STATUS "  Building SpreadsheetPivotTest...")
add_executable(SpreadsheetPivotTest ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetPivotTest.cpp)
target_include_directories(SpreadsheetPivotTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetPivotTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetPivotTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetPivotTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetPivotTest COMMAND SpreadsheetPivotTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_tests_properties(SpreadsheetPivotTest PROPERTIES TIMEOUT 300)
message(STATUS "    Test registered: SpreadsheetPivotTest")
# ===== SPREADSHEET RULES TEST =====
# Conditional formats (value, formula, text, top, duplicate rules, colour
# scales, data bars), validation (Custom formulas, lists taken from cells),
# comments and links: evaluated, drawn by PaintCell on an off-screen page, set
# through the grid's calls, and saved as .xlsx and .ods and loaded back -
# where soffice is installed, also through LibreOffice's conversion. No window.
message(STATUS "  Building SpreadsheetRulesTest...")
add_executable(SpreadsheetRulesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetRulesTest.cpp
)
target_include_directories(SpreadsheetRulesTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(SpreadsheetRulesTest PRIVATE cxx_std_20)
target_link_libraries(SpreadsheetRulesTest PRIVATE UltraCanvas)
set_target_properties(SpreadsheetRulesTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME SpreadsheetRulesTest COMMAND SpreadsheetRulesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_tests_properties(SpreadsheetRulesTest PROPERTIES TIMEOUT 300)
message(STATUS "    Test registered: SpreadsheetRulesTest")

# ===== VECTOR FORMATS PLUGIN TEST =====
# VectorFormatsPluginTest and CDRWriterTest are defined in
# VectorFormatsTests.cmake, which the top level also includes on its own
# (ULTRACANVAS_BUILD_VECTOR_FORMAT_TESTS) where BUILD_TESTS is off.
include(${CMAKE_CURRENT_SOURCE_DIR}/VectorFormatsTests.cmake)

# ===== DWG READER TEST =====
# The CAD import path: the DXF reader's block machinery (BLOCKS, nested/
# arrayed/mirrored INSERTs, DIMENSION blocks, visibility, geometry-derived
# extents) on a synthetic drawing, and the native DWG decoder on the R2000
# fixture in DataFormats. Extra DWG files on the command line are decoded
# and reported (DWG_TEST_SVG_DIR exports them as SVG).
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building DWGReaderTest...")
    add_executable(DWGReaderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DWGReaderTest.cpp
    )
    target_include_directories(DWGReaderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DWGReaderTest PRIVATE cxx_std_20)
    target_compile_definitions(DWGReaderTest PRIVATE
        DWG_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DataFormats"
        DWG_SAMPLES_DIR="${ULTRACANVAS_ROOT}/media/vector/DWG"
    )
    target_link_libraries(DWGReaderTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(DWGReaderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DWGReaderTest COMMAND DWGReaderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DWGReaderTest")
else()
    message(STATUS "  DWGReaderTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# ===== AI READER TEST =====
# The Adobe Illustrator import path: the two shipped samples in
# media/vector/AI (CorelDRAW exports whose PDF page is empty and whose
# artwork is entirely in the /AIPrivateData streams - the case that used to
# render as a blank page), plus the art language itself on a synthetic
# legacy file. Extra .ai files on the command line are imported and
# reported (AI_TEST_SVG_DIR exports them as SVG).
if(TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building AIReaderTest...")
    add_executable(AIReaderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AIReaderTest.cpp
    )
    target_include_directories(AIReaderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AIReaderTest PRIVATE cxx_std_20)
    target_compile_definitions(AIReaderTest PRIVATE
        AI_SAMPLES_DIR="${ULTRACANVAS_ROOT}/media/vector/AI"
    )
    target_link_libraries(AIReaderTest PRIVATE UltraCanvasVectorPlugin UltraCanvas)
    set_target_properties(AIReaderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AIReaderTest COMMAND AIReaderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AIReaderTest")
else()
    message(STATUS "  AIReaderTest skipped (UltraCanvasVectorPlugin target not present)")
endif()

# ===== FUTURE TESTS =====
# Add more test executables here as needed:
#
# ===== XAR PROBE TEST =====
# Parses the repo's XAR samples through the XAR plugin's XARDocument and
# reports node-tree statistics, unhandled record tags and parse warnings —
# the triage tool for XAR files that display wrong. Needs the plugin (and
# through it the framework), so it only builds when the plugin does.
if(TARGET UltraCanvasXARPlugin)
    message(STATUS "  Building XARProbeTest...")
    add_executable(XARProbeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/XARProbeTest.cpp
    )
    target_include_directories(XARProbeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(XARProbeTest PRIVATE cxx_std_20)
    target_link_libraries(XARProbeTest PRIVATE UltraCanvasXARPlugin UltraCanvas)
    target_compile_definitions(XARProbeTest PRIVATE
        XAR_SAMPLES_DIR="${ULTRACANVAS_ROOT}/media/vector/XAR"
    )
    # --render mode writes PNGs through cairo; probing works without it.
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(XARPROBE_CAIRO QUIET cairo)
    endif()
    if(XARPROBE_CAIRO_FOUND)
        target_compile_definitions(XARProbeTest PRIVATE XARPROBE_HAVE_CAIRO)
        target_include_directories(XARProbeTest PRIVATE ${XARPROBE_CAIRO_INCLUDE_DIRS})
        target_link_libraries(XARProbeTest PRIVATE ${XARPROBE_CAIRO_LIBRARIES})
    endif()
    # --render also draws the converter's VectorDocument (<stem>-model.png),
    # what the Filer's preview pane shows, when the Vector plugin is built.
    if(TARGET UltraCanvasVectorPlugin)
        target_compile_definitions(XARProbeTest PRIVATE XARPROBE_HAVE_VECTOR)
        target_link_libraries(XARProbeTest PRIVATE UltraCanvasVectorPlugin)
    endif()
    set_target_properties(XARProbeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME XARProbeTest COMMAND XARProbeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: XARProbeTest")
else()
    message(STATUS "  XARProbeTest skipped (UltraCanvasXARPlugin target not present)")
endif()

# ===== XAR FIDELITY TEST =====
# Checks that the XAR samples' attributes resolve to what Xara itself draws:
# complex colours (Shade colours over HSV and CMYK parents in particular),
# winding rules and text kerns. These are the defects no structural check
# catches - the file parses, every node is present, the geometry is in the
# right place, and the picture is still wrong.
if(TARGET UltraCanvasXARPlugin)
    message(STATUS "  Building XARFidelityTest...")
    add_executable(XARFidelityTest
        ${CMAKE_CURRENT_SOURCE_DIR}/XARFidelityTest.cpp
    )
    target_include_directories(XARFidelityTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(XARFidelityTest PRIVATE cxx_std_20)
    target_link_libraries(XARFidelityTest PRIVATE UltraCanvasXARPlugin UltraCanvas)
    target_compile_definitions(XARFidelityTest PRIVATE
        XAR_SAMPLES_DIR="${ULTRACANVAS_ROOT}/media/vector/XAR"
    )
    set_target_properties(XARFidelityTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME XARFidelityTest COMMAND XARFidelityTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: XARFidelityTest")
else()
    message(STATUS "  XARFidelityTest skipped (UltraCanvasXARPlugin target not present)")
endif()

# Round-trips a VectorDocument through the Vector plugin's XAR writer and the
# XAR plugin's spec-verified reader: page size, node counts, millipoint
# placement (Y flip), colour references, text spans. Needs both plugins.
if(TARGET UltraCanvasXARPlugin AND TARGET UltraCanvasVectorPlugin)
    message(STATUS "  Building XARWriterTest...")
    add_executable(XARWriterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/XARWriterTest.cpp
    )
    target_include_directories(XARWriterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(XARWriterTest PRIVATE cxx_std_20)
    target_link_libraries(XARWriterTest PRIVATE
        UltraCanvasVectorPlugin UltraCanvasXARPlugin UltraCanvas)
    set_target_properties(XARWriterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME XARWriterTest COMMAND XARWriterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: XARWriterTest")
else()
    message(STATUS "  XARWriterTest skipped (needs UltraCanvasXARPlugin and UltraCanvasVectorPlugin)")
endif()

# Example:
# add_executable(AnotherTest
#     ${CMAKE_CURRENT_SOURCE_DIR}/AnotherTest.cpp
#     ${ULTRACANVAS_CORE_DIR}/SomeSource.cpp
# )
# target_include_directories(AnotherTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
# target_compile_features(AnotherTest PRIVATE cxx_std_20)
# add_test(NAME AnotherTest COMMAND AnotherTest)

message(STATUS "")

# ===== EMBEDDED PREVIEW TEST =====
# The preview bitmap Xara and ZIP-based CorelDRAW documents carry inside
# themselves - what the filer thumbnails them from - plus the image
# pipeline's own "can this extension load" answer, whose collapse to "no"
# is what silently strips every thumbnail in a folder.
if(TARGET UltraCanvas)
    message(STATUS "  Building EmbeddedPreviewTest...")
    add_executable(EmbeddedPreviewTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EmbeddedPreviewTest.cpp
    )
    target_include_directories(EmbeddedPreviewTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EmbeddedPreviewTest PRIVATE cxx_std_20)
    target_compile_definitions(EmbeddedPreviewTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(EmbeddedPreviewTest PRIVATE UltraCanvas)
    set_target_properties(EmbeddedPreviewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EmbeddedPreviewTest COMMAND EmbeddedPreviewTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EmbeddedPreviewTest")
else()
    message(STATUS "  EmbeddedPreviewTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FILER REMOTE PATH TEST =====
# The path scheme of UltraFiler's remote drives and the timestamps their
# listings carry (Apps/UltraFiler/UltraFilerRemotePath.h). Header-only and
# free of UltraCloud, so the test runs on any build - including one without
# the module the drives themselves need.
message(STATUS "  Building FilerRemotePathTest...")
add_executable(FilerRemotePathTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FilerRemotePathTest.cpp
)
target_include_directories(FilerRemotePathTest PRIVATE
    ${ULTRACANVAS_ROOT}/Apps/UltraFiler
)
target_compile_features(FilerRemotePathTest PRIVATE cxx_std_20)
set_target_properties(FilerRemotePathTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FilerRemotePathTest COMMAND FilerRemotePathTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FilerRemotePathTest")

# ===== FILER REMOTE CACHE TEST =====
# The server-free half of UltraFiler's remote listing cache
# (Apps/UltraFiler/UltraFilerRemoteCache.h): which drives prefetch their
# subfolders, which are picked, and the file listings are kept in between
# runs. Header-only, like the path scheme it builds on.
message(STATUS "  Building FilerRemoteCacheTest...")
add_executable(FilerRemoteCacheTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FilerRemoteCacheTest.cpp
)
target_include_directories(FilerRemoteCacheTest PRIVATE
    ${ULTRACANVAS_ROOT}/Apps/UltraFiler
    ${ULTRACANVAS_ROOT}/UltraCanvas/include   # UltraCanvasPathUtf8.h, header-only
)
target_compile_features(FilerRemoteCacheTest PRIVATE cxx_std_20)
set_target_properties(FilerRemoteCacheTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FilerRemoteCacheTest COMMAND FilerRemoteCacheTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FilerRemoteCacheTest")

# ===== FILER CONNECTION LOG TEST =====
# UltraFiler's connection log (Apps/UltraFiler/UltraFilerConnectionLog.h): the
# sessions the drive worker records, their bounds, and the message log and
# Markdown error report the log window shows. Header-only and free of
# UltraCloud, like the cache above.
message(STATUS "  Building FilerConnectionLogTest...")
add_executable(FilerConnectionLogTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FilerConnectionLogTest.cpp
)
target_include_directories(FilerConnectionLogTest PRIVATE
    ${ULTRACANVAS_ROOT}/Apps/UltraFiler
)
target_compile_features(FilerConnectionLogTest PRIVATE cxx_std_20)
# The log's own words go through Tr; UltraLocalisation is UI-free. The test
# reads the shipped catalogues, for the log in every language.
target_link_libraries(FilerConnectionLogTest PRIVATE UltraLocalisation)
target_compile_definitions(FilerConnectionLogTest PRIVATE
    ULTRACANVAS_LOCALE_DIR="${ULTRACANVAS_ROOT}/media/locale")
set_target_properties(FilerConnectionLogTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FilerConnectionLogTest COMMAND FilerConnectionLogTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FilerConnectionLogTest")

# ===== ULTRANET FTP QUOTE TEST =====
# The commands UltraNet sends to rename, delete and create on an FTP or SFTP
# server (UltraCanvas/core/UltraNet/UltraNetFtpQuote.h): decoded names, paths
# from the login folder, SFTP's own dialect, no line breaks. Header-only and
# free of libcurl, so it runs on any build.
message(STATUS "  Building UltraNetFtpQuoteTest...")
add_executable(UltraNetFtpQuoteTest
    ${CMAKE_CURRENT_SOURCE_DIR}/UltraNetFtpQuoteTest.cpp
)
target_include_directories(UltraNetFtpQuoteTest PRIVATE
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraNet
)
target_compile_features(UltraNetFtpQuoteTest PRIVATE cxx_std_20)
set_target_properties(UltraNetFtpQuoteTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME UltraNetFtpQuoteTest COMMAND UltraNetFtpQuoteTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: UltraNetFtpQuoteTest")

message(STATUS "")

# ===== FILER VOLUME SPACE TEST =====
# The Computer page's drive cards: the used share the pie chart is cut by
# (Apps/UltraFiler/UltraFilerVolumeSpace.h).
# Header-only, so the test needs no library - it runs on any build.
message(STATUS "  Building FilerVolumeSpaceTest...")
add_executable(FilerVolumeSpaceTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FilerVolumeSpaceTest.cpp
)
target_include_directories(FilerVolumeSpaceTest PRIVATE
    ${ULTRACANVAS_ROOT}/Apps/UltraFiler
)
target_compile_features(FilerVolumeSpaceTest PRIVATE cxx_std_20)
set_target_properties(FilerVolumeSpaceTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FilerVolumeSpaceTest COMMAND FilerVolumeSpaceTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FilerVolumeSpaceTest")

# ===== FILER LOCATIONS TEST =====
# UltraFiler's Extras > Open location (Apps/UltraFiler/UltraFilerLocations.h):
# each platform's list of UltraCanvas and system folders, and a typed
# location's %VAR% / $VAR / ~ expansion. Header-only, so it links nothing.
message(STATUS "  Building FilerLocationsTest...")
add_executable(FilerLocationsTest
    ${CMAKE_CURRENT_SOURCE_DIR}/FilerLocationsTest.cpp
)
target_include_directories(FilerLocationsTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_ROOT}/Apps/UltraFiler
)
target_compile_features(FilerLocationsTest PRIVATE cxx_std_20)
set_target_properties(FilerLocationsTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME FilerLocationsTest COMMAND FilerLocationsTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: FilerLocationsTest")

message(STATUS "")

# ===== SPREADSHEET FORMULA ENGINE TEST =====
# References to formula cells (same and other sheets, missing sheets), number
# to text, error literals in the tokenizer, Excel's Sheet!A1 syntax through an
# .xlsx round trip, and the Excel-compatible function library. Needs the full
# library (the spreadsheet element and its formula engine).
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetFormulaEngineTest...")
    add_executable(SpreadsheetFormulaEngineTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetFormulaEngineTest.cpp
    )
    target_include_directories(SpreadsheetFormulaEngineTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetFormulaEngineTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetFormulaEngineTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetFormulaEngineTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetFormulaEngineTest COMMAND SpreadsheetFormulaEngineTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SpreadsheetFormulaEngineTest PROPERTIES TIMEOUT 120)
    message(STATUS "    Test registered: SpreadsheetFormulaEngineTest")
else()
    message(STATUS "  SpreadsheetFormulaEngineTest skipped (UltraCanvas target not present)")
endif()

# ===== SPREADSHEET FORMULA REFERENCE TEST =====
# Every function and operator against reference results: thousands of formulas
# in Tests/Spreadsheet/FormulaReference.tsv with what LibreOffice calculates,
# or Excel where the two differ (scripts/make_formula_reference.py makes the
# file; the test itself needs no other program). No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetFormulaReferenceTest...")
    add_executable(SpreadsheetFormulaReferenceTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetFormulaReferenceTest.cpp
    )
    target_include_directories(SpreadsheetFormulaReferenceTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetFormulaReferenceTest PRIVATE cxx_std_20)
    target_compile_definitions(SpreadsheetFormulaReferenceTest PRIVATE
        FORMULA_REFERENCE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/Spreadsheet/FormulaReference.tsv"
    )
    target_link_libraries(SpreadsheetFormulaReferenceTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetFormulaReferenceTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetFormulaReferenceTest COMMAND SpreadsheetFormulaReferenceTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SpreadsheetFormulaReferenceTest PROPERTIES TIMEOUT 120)
    message(STATUS "    Test registered: SpreadsheetFormulaReferenceTest")
else()
    message(STATUS "  SpreadsheetFormulaReferenceTest skipped (UltraCanvas target not present)")
endif()

# ===== SPREADSHEET CALCULATION TEST =====
# What the spreadsheet calculates outside its formulas: sorting, filters and
# SUBTOTAL over hidden rows, conditional formats, filled series, pivot tables,
# and the values of .xlsx / .ods files - shared formulas, dates counted from
# 1904, errors, times over 24 hours, whole columns. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetCalculationTest...")
    add_executable(SpreadsheetCalculationTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetCalculationTest.cpp
    )
    target_include_directories(SpreadsheetCalculationTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetCalculationTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetCalculationTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetCalculationTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetCalculationTest COMMAND SpreadsheetCalculationTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SpreadsheetCalculationTest PROPERTIES TIMEOUT 120)
    message(STATUS "    Test registered: SpreadsheetCalculationTest")
else()
    message(STATUS "  SpreadsheetCalculationTest skipped (UltraCanvas target not present)")
endif()

# ===== SPREADSHEET ARRAY FORMULA TEST =====
# Arrays and spills: array constants, element-wise arithmetic, LET / LAMBDA,
# FILTER / SORT / UNIQUE / SEQUENCE ..., dynamic spills (#SPILL!, A1#, a spill
# following its source), Ctrl+Shift+Enter arrays, the financial functions
# against Excel's results, and .xlsx / .ods round trips of array formulas -
# through LibreOffice too where soffice is installed. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetArrayFormulaTest...")
    add_executable(SpreadsheetArrayFormulaTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetArrayFormulaTest.cpp
    )
    target_include_directories(SpreadsheetArrayFormulaTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetArrayFormulaTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetArrayFormulaTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetArrayFormulaTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetArrayFormulaTest COMMAND SpreadsheetArrayFormulaTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SpreadsheetArrayFormulaTest PROPERTIES TIMEOUT 300)
    message(STATUS "    Test registered: SpreadsheetArrayFormulaTest")
else()
    message(STATUS "  SpreadsheetArrayFormulaTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER FORMAT LIST TEST =====
# The list of files behind Display > Thumbnails and Display > Detail view has
# to hold every format the FileLoader inventory reports for this build, filed
# under the preview kind of its media category - a format the file manager can
# ===== SPREADSHEET ODS FILE TEST =====
# SaveODS / LoadODS on a Thai-and-emoji path: the ODS reader opens the package
# by its UTF-8 name and lets go of it afterwards. Needs the full library (the
# spreadsheet element).
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetOdsFileTest...")
    add_executable(SpreadsheetOdsFileTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetOdsFileTest.cpp
    )
    target_include_directories(SpreadsheetOdsFileTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetOdsFileTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetOdsFileTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetOdsFileTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetOdsFileTest COMMAND SpreadsheetOdsFileTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpreadsheetOdsFileTest")
else()
    message(STATUS "  SpreadsheetOdsFileTest skipped (UltraCanvas target not present)")
endif()

# ===== SPREADSHEET XLS FILE TEST =====
# Legacy Excel workbooks (.xls): the OLE2 compound-file reader, the .xls
# reader's model for BIFF8, BIFF5, an HTML table and Excel 2003 XML under the
# name, LoadFromFile and the engine recalculating the translated formulas,
# what is refused, and UltraFiler's preview page and detail pane. Needs the
# full library (the spreadsheet element, the file display, the media viewer).
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetXlsFileTest...")
    add_executable(SpreadsheetXlsFileTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetXlsFileTest.cpp
    )
    get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    if("MediaViewer" IN_LIST uc_widgets_in)
        target_compile_definitions(SpreadsheetXlsFileTest PRIVATE UC_TEST_HAS_MEDIA_VIEWER=1)
    else()
        # A lean core builds the viewer as a module: its checks are left out.
        target_compile_definitions(SpreadsheetXlsFileTest PRIVATE UC_TEST_HAS_MEDIA_VIEWER=0)
    endif()
    target_include_directories(SpreadsheetXlsFileTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetXlsFileTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetXlsFileTest PRIVATE UltraCanvas)
    target_compile_definitions(SpreadsheetXlsFileTest PRIVATE
        XLSTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(SpreadsheetXlsFileTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetXlsFileTest COMMAND SpreadsheetXlsFileTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpreadsheetXlsFileTest")
else()
    message(STATUS "  SpreadsheetXlsFileTest skipped (UltraCanvas target not present)")
endif()

# ===== POWERPOINT LOOK TEST =====
# What the PowerPoint reader and the slide renderer make of a deck's look:
# fonts, spacing, bullets, outlines, gradients, connectors, tables, charts,
# SmartArt, cropped pictures - read from a python-pptx fixture and a deck
# rebuilt in memory, then each slide drawn and looked at.
if(TARGET UltraCanvas)
    message(STATUS "  Building PresentationPptxTest...")
    add_executable(PresentationPptxTest ${CMAKE_CURRENT_SOURCE_DIR}/PresentationPptxTest.cpp)
    target_include_directories(PresentationPptxTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PresentationPptxTest PRIVATE cxx_std_20)
    target_link_libraries(PresentationPptxTest PRIVATE UltraCanvas)
    target_compile_definitions(PresentationPptxTest PRIVATE
        PPTXTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(PresentationPptxTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PresentationPptxTest COMMAND PresentationPptxTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PresentationPptxTest")
else()
    message(STATUS "  PresentationPptxTest skipped (UltraCanvas target not present)")
endif()

# ===== POWERPOINT 97-2003 (.ppt) READER TEST =====
# LibreOffice's .ppt of a python-pptx deck (make-ppt-fixtures.py) read field
# by field, a deck built record by record (outline text, master styles, an
# incremental save, encryption refused), damaged files read without a crash,
# and FileLoader's handling of the format.
if(TARGET UltraCanvas)
    message(STATUS "  Building PresentationPptTest...")
    add_executable(PresentationPptTest ${CMAKE_CURRENT_SOURCE_DIR}/PresentationPptTest.cpp)
    target_include_directories(PresentationPptTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PresentationPptTest PRIVATE cxx_std_20)
    target_link_libraries(PresentationPptTest PRIVATE UltraCanvas)
    target_compile_definitions(PresentationPptTest PRIVATE
        PPTTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(PresentationPptTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PresentationPptTest COMMAND PresentationPptTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(PresentationPptTest PROPERTIES TIMEOUT 600)
    message(STATUS "    Test registered: PresentationPptTest")
else()
    message(STATUS "  PresentationPptTest skipped (UltraCanvas target not present)")
endif()

# ===== PRESENTATION PRINT TEST =====
# DrawPptxSlide into a rectangle (prompt text, nothing around it) and a
# deck's slides as pages and a PDF. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building PresentationPrintTest...")
    add_executable(PresentationPrintTest ${CMAKE_CURRENT_SOURCE_DIR}/PresentationPrintTest.cpp)
    target_include_directories(PresentationPrintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PresentationPrintTest PRIVATE cxx_std_20)
    target_link_libraries(PresentationPrintTest PRIVATE UltraCanvas)
    set_target_properties(PresentationPrintTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PresentationPrintTest COMMAND PresentationPrintTest ${CMAKE_BINARY_DIR}/presentation-print-test.pdf
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PresentationPrintTest")
endif()

# ===== SLIDE DECK EDITOR TEST =====
# The slide editor's core without a window: its commands with undo and redo,
# hit testing, handles and snapping.
if(TARGET UltraCanvas)
    message(STATUS "  Building SlideDeckEditorTest...")
    add_executable(SlideDeckEditorTest ${CMAKE_CURRENT_SOURCE_DIR}/SlideDeckEditorTest.cpp)
    target_include_directories(SlideDeckEditorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SlideDeckEditorTest PRIVATE cxx_std_20)
    target_link_libraries(SlideDeckEditorTest PRIVATE UltraCanvas)
    set_target_properties(SlideDeckEditorTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SlideDeckEditorTest COMMAND SlideDeckEditorTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SlideDeckEditorTest")
endif()

# ===== SLIDE EDIT ELEMENT TEST =====
# The slide editor element driven by pointer and key events: select, drag
# with snapping, handles, band, strip, keys, the text request. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building SlideEditElementTest...")
    add_executable(SlideEditElementTest ${CMAKE_CURRENT_SOURCE_DIR}/SlideEditElementTest.cpp)
    target_include_directories(SlideEditElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SlideEditElementTest PRIVATE cxx_std_20)
    target_link_libraries(SlideEditElementTest PRIVATE UltraCanvas)
    set_target_properties(SlideEditElementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SlideEditElementTest COMMAND SlideEditElementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SlideEditElementTest")
endif()

# ===== OFFICE CLIPBOARD TEST =====
# Copy and paste between cells, documents and slides (UltraCanvasOfficeClipboard.h)
# through a stand-in clipboard backend: the converters, cells into a document
# and onto a slide, the slide editor's own copy, text, pictures, and a chart
# from the grid on the office clipboard. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building OfficeClipboardTest...")
    add_executable(OfficeClipboardTest ${CMAKE_CURRENT_SOURCE_DIR}/OfficeClipboardTest.cpp)
    target_include_directories(OfficeClipboardTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OfficeClipboardTest PRIVATE cxx_std_20)
    target_link_libraries(OfficeClipboardTest PRIVATE UltraCanvas)
    target_compile_definitions(OfficeClipboardTest PRIVATE UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    set_target_properties(OfficeClipboardTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OfficeClipboardTest COMMAND OfficeClipboardTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OfficeClipboardTest")
endif()

# ===== OFFICE ACCESSIBILITY TEST =====
# What the spreadsheet grid (a table: rows and cells as parts, the active cell
# focused and announced) and the slide editor (a canvas: the strip and the
# shapes as parts) tell assistive technology. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building OfficeAccessibilityTest...")
    add_executable(OfficeAccessibilityTest ${CMAKE_CURRENT_SOURCE_DIR}/OfficeAccessibilityTest.cpp)
    target_include_directories(OfficeAccessibilityTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OfficeAccessibilityTest PRIVATE cxx_std_20)
    target_link_libraries(OfficeAccessibilityTest PRIVATE UltraCanvas)
    set_target_properties(OfficeAccessibilityTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OfficeAccessibilityTest COMMAND OfficeAccessibilityTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OfficeAccessibilityTest")
endif()

# ===== SLIDE SHOW PLAYER TEST =====
# The slide show player and the presenter view by events and a test clock:
# hidden slides, the end screen, transitions (mid-way, finished by a key, a
# mid-fade frame on an off-screen page), timings, a slide by number, black
# and white screens, Escape, and the presenter view following. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building SlideShowPlayerTest...")
    add_executable(SlideShowPlayerTest ${CMAKE_CURRENT_SOURCE_DIR}/SlideShowPlayerTest.cpp)
    target_include_directories(SlideShowPlayerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SlideShowPlayerTest PRIVATE cxx_std_20)
    target_link_libraries(SlideShowPlayerTest PRIVATE UltraCanvas)
    set_target_properties(SlideShowPlayerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SlideShowPlayerTest COMMAND SlideShowPlayerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SlideShowPlayerTest")
endif()

# ===== OFFICE ENCRYPTION TEST =====
# Password-protected .xlsx / .docx (ECMA-376 agile encryption): the decryptor
# against fixtures msoffcrypto-tool encrypted - right, wrong and missing
# passwords, a changed byte, unsupported headers - then LoadFromFile,
# UCWordDocumentIO::Load and UltraCanvasFileLoader::LoadTextDocument on them.
# Needs the full library (the spreadsheet element, the file loader).
if(TARGET UltraCanvas)
    message(STATUS "  Building OfficeEncryptionTest...")
    add_executable(OfficeEncryptionTest ${CMAKE_CURRENT_SOURCE_DIR}/OfficeEncryptionTest.cpp)
    target_include_directories(OfficeEncryptionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OfficeEncryptionTest PRIVATE cxx_std_20)
    target_link_libraries(OfficeEncryptionTest PRIVATE UltraCanvas)
    target_compile_definitions(OfficeEncryptionTest PRIVATE
        OFFICETEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(OfficeEncryptionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OfficeEncryptionTest COMMAND OfficeEncryptionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OfficeEncryptionTest")
else()
    message(STATUS "  OfficeEncryptionTest skipped (UltraCanvas target not present)")
endif()

# ===== OPENDOCUMENT ENCRYPTION TEST =====
# Password-protected .odt / .ods / .odp as LibreOffice saves them (AES-256-CBC,
# PBKDF2-HMAC-SHA-1, make-odf-encrypted-fixtures.py): the decryptor - no,
# wrong and right passwords, a changed byte, the refused ciphers - then
# UCWordDocumentIO::Load, UltraCanvasSpreadsheet::LoadFromFile,
# ReadOdpPresentation and UltraCanvasFileLoader with the password. Needs the
# full library.
if(TARGET UltraCanvas)
    message(STATUS "  Building OdfEncryptionTest...")
    add_executable(OdfEncryptionTest ${CMAKE_CURRENT_SOURCE_DIR}/OdfEncryptionTest.cpp)
    target_include_directories(OdfEncryptionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OdfEncryptionTest PRIVATE cxx_std_20)
    target_link_libraries(OdfEncryptionTest PRIVATE UltraCanvas)
    target_compile_definitions(OdfEncryptionTest PRIVATE
        ODFCRYPTTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(OdfEncryptionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OdfEncryptionTest COMMAND OdfEncryptionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OdfEncryptionTest")
else()
    message(STATUS "  OdfEncryptionTest skipped (UltraCanvas target not present)")
endif()

# ===== OPENDOCUMENT PRESENTATION TEST =====
# .odp / .otp / .fodp read into the PowerPoint reader's model: the PowerPoint
# fixture as LibreOffice converts it (compared with the .pptx reader's view of
# the original), a flat deck written by hand, the refusals, and the file
# loader, text extraction and UltraFiler preview taking the new types. Needs
# the full library (the file loader, the Filer widget).
if(TARGET UltraCanvas)
    message(STATUS "  Building PresentationOdpTest...")
    add_executable(PresentationOdpTest ${CMAKE_CURRENT_SOURCE_DIR}/PresentationOdpTest.cpp)
    target_include_directories(PresentationOdpTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PresentationOdpTest PRIVATE cxx_std_20)
    target_link_libraries(PresentationOdpTest PRIVATE UltraCanvas)
    target_compile_definitions(PresentationOdpTest PRIVATE
        ODPTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(PresentationOdpTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PresentationOdpTest COMMAND PresentationOdpTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PresentationOdpTest")
else()
    message(STATUS "  PresentationOdpTest skipped (UltraCanvas target not present)")
endif()

# ===== PRESENTATION LAYOUTS ROUND TRIP TEST =====
# Masters, layouts (PptxPresentation::masters / layouts, PptxSlide::layoutIndex)
# and slide transitions through the .pptx and .odp readers and writers: a deck
# with two layouts and transitions saved and read back in both formats, the
# standard set for a deck without layouts, PptxSlideFromLayout on a read deck,
# the LibreOffice-made fixtures, and (when soffice is installed) LibreOffice
# converting our .pptx to .odp and our .odp to .pptx. No window.
if(TARGET UltraCanvas)
    message(STATUS "  Building PresentationLayoutsRoundTripTest...")
    add_executable(PresentationLayoutsRoundTripTest ${CMAKE_CURRENT_SOURCE_DIR}/PresentationLayoutsRoundTripTest.cpp)
    target_include_directories(PresentationLayoutsRoundTripTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PresentationLayoutsRoundTripTest PRIVATE cxx_std_20)
    target_link_libraries(PresentationLayoutsRoundTripTest PRIVATE UltraCanvas)
    target_compile_definitions(PresentationLayoutsRoundTripTest PRIVATE
        LAYOUTTEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    set_target_properties(PresentationLayoutsRoundTripTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PresentationLayoutsRoundTripTest COMMAND PresentationLayoutsRoundTripTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PresentationLayoutsRoundTripTest")
else()
    message(STATUS "  PresentationLayoutsRoundTripTest skipped (UltraCanvas target not present)")
endif()

# open but cannot list is one whose thumbnail nobody can switch on.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFormatListTest...")
    add_executable(FilerFormatListTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FilerFormatListTest.cpp
    )
    target_include_directories(FilerFormatListTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FilerFormatListTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFormatListTest PRIVATE UltraCanvas)
    set_target_properties(FilerFormatListTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FilerFormatListTest COMMAND FilerFormatListTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FilerFormatListTest")
else()
    message(STATUS "  FilerFormatListTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FILER FORMAT COLOUR TEST =====
# The file-type palette: a family is a hue, brightness is efficiency, and the
# caption ink belongs to the family rather than to the file. A .dll drawn in
# the colour of a .exe is how a folder of libraries came to look like a folder
# of programs.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFormatColorTest...")
    add_executable(FilerFormatColorTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FilerFormatColorTest.cpp
    )
    target_include_directories(FilerFormatColorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FilerFormatColorTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFormatColorTest PRIVATE UltraCanvas)
    set_target_properties(FilerFormatColorTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FilerFormatColorTest COMMAND FilerFormatColorTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FilerFormatColorTest")
else()
    message(STATUS "  FilerFormatColorTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FILER FILE-EXTENSION DISPLAY TEST =====
# Display > File extensions: the name the file display draws for an entry and
# the type tag its thumbnail tiles carry. Hiding an extension must never
# invent a file type out of a version number or an architecture tag.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerExtensionDisplayTest...")
    add_executable(FilerExtensionDisplayTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FilerExtensionDisplayTest.cpp
    )
    target_include_directories(FilerExtensionDisplayTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FilerExtensionDisplayTest PRIVATE cxx_std_20)
    target_link_libraries(FilerExtensionDisplayTest PRIVATE UltraCanvas)
    set_target_properties(FilerExtensionDisplayTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FilerExtensionDisplayTest COMMAND FilerExtensionDisplayTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FilerExtensionDisplayTest")
else()
    message(STATUS "  FilerExtensionDisplayTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== CSS SYNTAX HIGHLIGHT TEST =====
# CSS highlighting in the text area (and the Filer preview): selectors,
# properties, values and at-rules each get their own token type, and a
# line's tokens always cover it byte for byte.
if(TARGET UltraCanvas)
    message(STATUS "  Building CssSyntaxHighlightTest...")
    add_executable(CssSyntaxHighlightTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CssSyntaxHighlightTest.cpp
    )
    target_include_directories(CssSyntaxHighlightTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CssSyntaxHighlightTest PRIVATE cxx_std_20)
    target_link_libraries(CssSyntaxHighlightTest PRIVATE UltraCanvas)
    set_target_properties(CssSyntaxHighlightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CssSyntaxHighlightTest COMMAND CssSyntaxHighlightTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CssSyntaxHighlightTest")
else()
    message(STATUS "  CssSyntaxHighlightTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== SYNTAX LINE STATE TEST =====
# Highlighting that carries state from line to line: block comments, strings
# and comments cut at a segment split, CSS rule context.
if(TARGET UltraCanvas)
    message(STATUS "  Building SyntaxLineStateTest...")
    add_executable(SyntaxLineStateTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SyntaxLineStateTest.cpp
    )
    target_include_directories(SyntaxLineStateTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SyntaxLineStateTest PRIVATE cxx_std_20)
    target_link_libraries(SyntaxLineStateTest PRIVATE UltraCanvas)
    set_target_properties(SyntaxLineStateTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SyntaxLineStateTest COMMAND SyntaxLineStateTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SyntaxLineStateTest")
else()
    message(STATUS "  SyntaxLineStateTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== TEXTAREA SYNTAX STATE TEST =====
# The same in a real text area, read back from the window: an edit that opens
# or closes a block comment recolours the lines below it. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaSyntaxStateTest...")
    add_executable(TextAreaSyntaxStateTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaSyntaxStateTest.cpp
    )
    target_include_directories(TextAreaSyntaxStateTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaSyntaxStateTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaSyntaxStateTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaSyntaxStateTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaSyntaxStateTest COMMAND TextAreaSyntaxStateTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaSyntaxStateTest")
else()
    message(STATUS "  TextAreaSyntaxStateTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA SEARCH HIGHLIGHT TEST =====
# HighlightMatches marks every match on screen, follows edits and clears.
# Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaSearchHighlightTest...")
    add_executable(TextAreaSearchHighlightTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaSearchHighlightTest.cpp
    )
    target_include_directories(TextAreaSearchHighlightTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaSearchHighlightTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaSearchHighlightTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaSearchHighlightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaSearchHighlightTest COMMAND TextAreaSearchHighlightTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaSearchHighlightTest")
else()
    message(STATUS "  TextAreaSearchHighlightTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKER TEST =====
# Error and warning markers are drawn, and their message is found and shown.
# Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkerTest...")
    add_executable(TextAreaMarkerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkerTest.cpp
    )
    target_include_directories(TextAreaMarkerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkerTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkerTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkerTest COMMAND TextAreaMarkerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkerTest")
else()
    message(STATUS "  TextAreaMarkerTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKDOWN SELECTION TEST =====
# A selection over rendered Markdown (table cells, a rule) and a search match in
# a table cell, read back from the window. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkdownSelectionTest...")
    add_executable(TextAreaMarkdownSelectionTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkdownSelectionTest.cpp
    )
    target_include_directories(TextAreaMarkdownSelectionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkdownSelectionTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkdownSelectionTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkdownSelectionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkdownSelectionTest COMMAND TextAreaMarkdownSelectionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkdownSelectionTest")
else()
    message(STATUS "  TextAreaMarkdownSelectionTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA RESIZE WRAP TEST =====
# A text area that changes its width breaks its lines anew: after a resize it
# looks, pixel for pixel, like an area made at that size. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaResizeWrapTest...")
    add_executable(TextAreaResizeWrapTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaResizeWrapTest.cpp
    )
    target_include_directories(TextAreaResizeWrapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaResizeWrapTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaResizeWrapTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaResizeWrapTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaResizeWrapTest COMMAND TextAreaResizeWrapTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaResizeWrapTest")
else()
    message(STATUS "  TextAreaResizeWrapTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKDOWN LIST TOGGLE TEST =====
# ToggleMarkdownLineFormat on the selected lines of a text area, and the first
# of two rows selected upwards showing its bullet. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkdownListToggleTest...")
    add_executable(TextAreaMarkdownListToggleTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkdownListToggleTest.cpp
    )
    target_include_directories(TextAreaMarkdownListToggleTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkdownListToggleTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkdownListToggleTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkdownListToggleTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkdownListToggleTest COMMAND TextAreaMarkdownListToggleTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkdownListToggleTest")
else()
    message(STATUS "  TextAreaMarkdownListToggleTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKDOWN INLINE FORMAT TEST =====
# Bold, italic, code blocks and links as UltraTexter's Markdown toolbar makes
# them in a text area: no sample text in a line that has text, the selection
# on its letters in any script, one undo. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkdownInlineFormatTest...")
    add_executable(TextAreaMarkdownInlineFormatTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkdownInlineFormatTest.cpp
    )
    target_include_directories(TextAreaMarkdownInlineFormatTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkdownInlineFormatTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkdownInlineFormatTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkdownInlineFormatTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkdownInlineFormatTest COMMAND TextAreaMarkdownInlineFormatTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkdownInlineFormatTest")
else()
    message(STATUS "  TextAreaMarkdownInlineFormatTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKDOWN CHECKBOX TEST =====
# The boxes of a task list in Markdown view: drawn, ticked by a click, left
# alone by a drag and in a read-only area. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkdownCheckboxTest...")
    add_executable(TextAreaMarkdownCheckboxTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkdownCheckboxTest.cpp
    )
    target_include_directories(TextAreaMarkdownCheckboxTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkdownCheckboxTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkdownCheckboxTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkdownCheckboxTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkdownCheckboxTest COMMAND TextAreaMarkdownCheckboxTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkdownCheckboxTest")
else()
    message(STATUS "  TextAreaMarkdownCheckboxTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA MARKDOWN CARET LINE TEST =====
# The caret's line in Markdown view formatted like the rendered lines (a
# heading's size, dimmed markup, a table row under its columns). Skips without
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaMarkdownCaretLineTest...")
    add_executable(TextAreaMarkdownCaretLineTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaMarkdownCaretLineTest.cpp
    )
    target_include_directories(TextAreaMarkdownCaretLineTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaMarkdownCaretLineTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaMarkdownCaretLineTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaMarkdownCaretLineTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaMarkdownCaretLineTest COMMAND TextAreaMarkdownCaretLineTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaMarkdownCaretLineTest")
else()
    message(STATUS "  TextAreaMarkdownCaretLineTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA AUTO-COMPLETE TEST =====
# ShowAutoComplete's list at the caret: keys move in it and take a
# suggestion in place of the word before the caret. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaAutoCompleteTest...")
    add_executable(TextAreaAutoCompleteTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaAutoCompleteTest.cpp
    )
    target_include_directories(TextAreaAutoCompleteTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaAutoCompleteTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaAutoCompleteTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaAutoCompleteTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaAutoCompleteTest COMMAND TextAreaAutoCompleteTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaAutoCompleteTest")
else()
    message(STATUS "  TextAreaAutoCompleteTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA UNDO STEPS TEST =====
# One action is one undo step, typing a step per word, and each step names
# its kind and text (GetUndoSteps / GetRedoSteps). Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaUndoStepsTest...")
    add_executable(TextAreaUndoStepsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaUndoStepsTest.cpp
    )
    target_include_directories(TextAreaUndoStepsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaUndoStepsTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaUndoStepsTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaUndoStepsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaUndoStepsTest COMMAND TextAreaUndoStepsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaUndoStepsTest")
else()
    message(STATUS "  TextAreaUndoStepsTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA DETACHED TEST =====
# A text area outside any window has no render context: SetText + ScrollTo on
# it (the media viewer's Details panel) must not build layouts. Skips without
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaDetachedTest...")
    add_executable(TextAreaDetachedTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaDetachedTest.cpp
    )
    target_include_directories(TextAreaDetachedTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaDetachedTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaDetachedTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaDetachedTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaDetachedTest COMMAND TextAreaDetachedTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaDetachedTest")
else()
    message(STATUS "  TextAreaDetachedTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXTAREA APPEND UNDO TEST =====
# AppendText (an output panel, a log) records no undo step: it saved a full
# copy of the text per line appended. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaAppendUndoTest...")
    add_executable(TextAreaAppendUndoTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaAppendUndoTest.cpp
    )
    target_include_directories(TextAreaAppendUndoTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaAppendUndoTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaAppendUndoTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaAppendUndoTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaAppendUndoTest COMMAND TextAreaAppendUndoTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaAppendUndoTest")
else()
    message(STATUS "  TextAreaAppendUndoTest skipped (UltraCanvas target not present)")
endif()

# ===== CLIPBOARD TARGETS TEST =====
# Every format another program offers is seen: the X11 backend read a
# TARGETS list (format 32, C longs) at 4 bytes an item and saw half of it.
# Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building ClipboardTargetsTest...")
    add_executable(ClipboardTargetsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ClipboardTargetsTest.cpp
    )
    target_include_directories(ClipboardTargetsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ClipboardTargetsTest PRIVATE cxx_std_20)
    target_link_libraries(ClipboardTargetsTest PRIVATE UltraCanvas)
    set_target_properties(ClipboardTargetsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ClipboardTargetsTest COMMAND ClipboardTargetsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ClipboardTargetsTest")
else()
    message(STATUS "  ClipboardTargetsTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== LAUNCH AT LOGIN TEST =====
# The startup entry a program writes on Linux and the BSDs, also after an
# update replaced the program's file while it runs. Needs no display.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    message(STATUS "  Building LaunchAtLoginTest...")
    add_executable(LaunchAtLoginTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LaunchAtLoginTest.cpp
    )
    target_include_directories(LaunchAtLoginTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(LaunchAtLoginTest PRIVATE cxx_std_20)
    target_link_libraries(LaunchAtLoginTest PRIVATE UltraCanvas)
    set_target_properties(LaunchAtLoginTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME LaunchAtLoginTest COMMAND LaunchAtLoginTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LaunchAtLoginTest")
else()
    message(STATUS "  LaunchAtLoginTest skipped (UltraCanvas target not present, or no XDG autostart)")
endif()

# ===== EXIT DURING WARM-UP TEST =====
# A program that starts the application and returns at once exits cleanly:
# no thread of the framework is still loading libraries into the exit. Run
# with ExitHoldAudit as LD_AUDIT (glibc), which holds the process right after
# libgomp's finaliser, so the ImageMagick warm-up left running would abort the
# exit in goacc_register every time instead of once in many runs, as it did
# ClipboardTargetsTest's. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building ExitDuringWarmUpTest...")
    add_library(ExitHoldAudit MODULE ${CMAKE_CURRENT_SOURCE_DIR}/ExitHoldAudit.cpp)
    set_target_properties(ExitHoldAudit PROPERTIES
        PREFIX "lib"
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_executable(ExitDuringWarmUpTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ExitDuringWarmUpTest.cpp
    )
    add_dependencies(ExitDuringWarmUpTest ExitHoldAudit)
    target_include_directories(ExitDuringWarmUpTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ExitDuringWarmUpTest PRIVATE cxx_std_20)
    target_link_libraries(ExitDuringWarmUpTest PRIVATE UltraCanvas)
    set_target_properties(ExitDuringWarmUpTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ExitDuringWarmUpTest COMMAND ExitDuringWarmUpTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(ExitDuringWarmUpTest PROPERTIES
        ENVIRONMENT "LD_AUDIT=$<TARGET_FILE:ExitHoldAudit>")
    message(STATUS "    Test registered: ExitDuringWarmUpTest")
else()
    message(STATUS "  ExitDuringWarmUpTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== EXIT FROM SIGNAL TEST =====
# SIGTERM ends a program through its main loop, whichever thread it arrives on,
# before Run() and with a native dialog open; a later second one ends a program
# that no longer reacts. Starts itself once per case; skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building ExitFromSignalTest...")
    add_executable(ExitFromSignalTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ExitFromSignalTest.cpp
    )
    target_include_directories(ExitFromSignalTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ExitFromSignalTest PRIVATE cxx_std_20)
    target_link_libraries(ExitFromSignalTest PRIVATE UltraCanvas)
    set_target_properties(ExitFromSignalTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ExitFromSignalTest COMMAND ExitFromSignalTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ExitFromSignalTest")
else()
    message(STATUS "  ExitFromSignalTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== CLIPBOARD INCR TEST =====
# A copy too large for one X request travels in pieces (ICCCM INCR), both
# ways; checked against xclip as well when it is installed. Skips without
# DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building ClipboardIncrTest...")
    add_executable(ClipboardIncrTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ClipboardIncrTest.cpp
    )
    target_include_directories(ClipboardIncrTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ClipboardIncrTest PRIVATE cxx_std_20)
    target_link_libraries(ClipboardIncrTest PRIVATE UltraCanvas)
    set_target_properties(ClipboardIncrTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ClipboardIncrTest COMMAND ClipboardIncrTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ClipboardIncrTest")
else()
    message(STATUS "  ClipboardIncrTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== DIALOG ESCAPE TEST =====
# Escape cancels a custom dialog from any field, the multi-line text area
# included (it used to swallow the key). Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building DialogEscapeTest...")
    add_executable(DialogEscapeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DialogEscapeTest.cpp
    )
    target_include_directories(DialogEscapeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DialogEscapeTest PRIVATE cxx_std_20)
    target_link_libraries(DialogEscapeTest PRIVATE UltraCanvas)
    set_target_properties(DialogEscapeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DialogEscapeTest COMMAND DialogEscapeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DialogEscapeTest")
else()
    message(STATUS "  DialogEscapeTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE SAVE STAGED TEST =====
# A failed image save (PixelFX::FileIO, the QR code's exports) leaves no file
# behind and the one it was saving over intact. No display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageSaveStagedTest...")
    add_executable(ImageSaveStagedTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageSaveStagedTest.cpp
    )
    target_include_directories(ImageSaveStagedTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageSaveStagedTest PRIVATE cxx_std_20)
    target_link_libraries(ImageSaveStagedTest PRIVATE UltraCanvas)
    set_target_properties(ImageSaveStagedTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageSaveStagedTest COMMAND ImageSaveStagedTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageSaveStagedTest")
else()
    message(STATUS "  ImageSaveStagedTest skipped (UltraCanvas target not present)")
endif()

# ===== DIALOG CLOSE-ALL TEST =====
# CloseAllDialogs() cancels every open dialog; it used to erase from the list
# it was walking and read past its end. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building DialogCloseAllTest...")
    add_executable(DialogCloseAllTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DialogCloseAllTest.cpp
    )
    target_include_directories(DialogCloseAllTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DialogCloseAllTest PRIVATE cxx_std_20)
    target_link_libraries(DialogCloseAllTest PRIVATE UltraCanvas)
    set_target_properties(DialogCloseAllTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DialogCloseAllTest COMMAND DialogCloseAllTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DialogCloseAllTest")
else()
    message(STATUS "  DialogCloseAllTest skipped (UltraCanvas target not present)")
endif()

# ===== INPUT DIALOG PROMPT TEST =====
# An input dialog shows its whole prompt: it wraps and the window grows to
# fit (it was one line with an ellipsis in a window of fixed height). Opens
# real dialogs; skips without DISPLAY. CI runs it on a virtual display with
# ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (build.yml), where a skip is a failure.
if(TARGET UltraCanvas)
    message(STATUS "  Building InputDialogPromptTest...")
    add_executable(InputDialogPromptTest
        ${CMAKE_CURRENT_SOURCE_DIR}/InputDialogPromptTest.cpp
    )
    target_include_directories(InputDialogPromptTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(InputDialogPromptTest PRIVATE cxx_std_20)
    target_link_libraries(InputDialogPromptTest PRIVATE UltraCanvas)
    target_compile_definitions(InputDialogPromptTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    set_target_properties(InputDialogPromptTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME InputDialogPromptTest COMMAND InputDialogPromptTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: InputDialogPromptTest")
else()
    message(STATUS "  InputDialogPromptTest skipped (UltraCanvas target not present)")
endif()

# ===== DIALOG STACKING TEST =====
# A dialog is kept above its own window (WM_TRANSIENT_FOR), not above every
# application's (_NET_WM_STATE_ABOVE, which DialogConfig used to ask for).
# The config checks run anywhere; the window checks skip without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building DialogStackingTest...")
    add_executable(DialogStackingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DialogStackingTest.cpp
    )
    target_include_directories(DialogStackingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DialogStackingTest PRIVATE cxx_std_20)
    target_link_libraries(DialogStackingTest PRIVATE UltraCanvas)
    set_target_properties(DialogStackingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DialogStackingTest COMMAND DialogStackingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DialogStackingTest")
else()
    message(STATUS "  DialogStackingTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== DIALOG FOOTER WIDTH TEST =====
# A dialog is as wide as its row of buttons needs: five buttons, or four in
# German or Finnish, widen a dialog configured narrower, and the width sticks
# through the height step and the next render. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building DialogFooterWidthTest...")
    add_executable(DialogFooterWidthTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DialogFooterWidthTest.cpp
    )
    target_include_directories(DialogFooterWidthTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DialogFooterWidthTest PRIVATE cxx_std_20)
    target_link_libraries(DialogFooterWidthTest PRIVATE UltraCanvas)
    set_target_properties(DialogFooterWidthTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DialogFooterWidthTest COMMAND DialogFooterWidthTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DialogFooterWidthTest")
else()
    message(STATUS "  DialogFooterWidthTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== WINDOW CURRENT DESKTOP TEST =====
# A window asked to come forward (RaiseAndFocus) asks first to be moved to
# the virtual desktop in view, with the window it belongs to, and says where
# it is (IsOnCurrentDesktop, MoveToCurrentDesktop); one hidden on another
# desktop is gone from it (Hide). The test plays the window manager on a
# display without one. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building WindowCurrentDesktopTest...")
    add_executable(WindowCurrentDesktopTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WindowCurrentDesktopTest.cpp
    )
    target_include_directories(WindowCurrentDesktopTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WindowCurrentDesktopTest PRIVATE cxx_std_20)
    target_link_libraries(WindowCurrentDesktopTest PRIVATE UltraCanvas)
    set_target_properties(WindowCurrentDesktopTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WindowCurrentDesktopTest COMMAND WindowCurrentDesktopTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WindowCurrentDesktopTest")
else()
    message(STATUS "  WindowCurrentDesktopTest skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== WINDOW POSITION (X11) TEST =====
# Where an X11 window says it is: GetWindowPosition is the corner of the window
# manager's frame and GetContentScreenOrigin the content's, a position read and
# set again leaves the window where it is, a move reaches onWindowMove and
# GetConfig(), a resize alone does not. With or without a window manager.
# On two monitors of different scales (Xvfb's screen split in two) a window
# has its size in the pixels of the one it is placed on. Skips without DISPLAY.
if(TARGET UltraCanvas AND UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT ULTRACANVAS_WAYLAND)
    message(STATUS "  Building WindowPositionX11Test...")
    add_executable(WindowPositionX11Test
        ${CMAKE_CURRENT_SOURCE_DIR}/WindowPositionX11Test.cpp
    )
    target_include_directories(WindowPositionX11Test PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WindowPositionX11Test PRIVATE cxx_std_20)
    target_link_libraries(WindowPositionX11Test PRIVATE UltraCanvas X11 Xrandr)
    set_target_properties(WindowPositionX11Test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WindowPositionX11Test COMMAND WindowPositionX11Test
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WindowPositionX11Test")
else()
    message(STATUS "  WindowPositionX11Test skipped (UltraCanvas target not present, or not X11)")
endif()

# ===== UNDECODABLE IMAGE TEST =====
# An image whose header reads but whose pixels do not (a truncated PNG, a HEIC
# without an HEVC decoder): asking for its pixmap must fail cleanly, not copy
# from the null pixel pointer libvips hands back.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageUndecodableTest...")
    add_executable(ImageUndecodableTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageUndecodableTest.cpp
    )
    target_include_directories(ImageUndecodableTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageUndecodableTest PRIVATE cxx_std_20)
    target_compile_definitions(ImageUndecodableTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(ImageUndecodableTest PRIVATE UltraCanvas)
    set_target_properties(ImageUndecodableTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageUndecodableTest COMMAND ImageUndecodableTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageUndecodableTest")
else()
    message(STATUS "  ImageUndecodableTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE UPRIGHT TEST =====
# Pictures read upright by their EXIF orientation, the file loader's default
# (UltraCanvasFileLoader::SetReadImagesUpright / OrientDecodedImage): UCImage,
# its pixmaps, a raster document, a picture opened for sequential access - and
# read as stored once that is turned off.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageUprightTest...")
    add_executable(ImageUprightTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageUprightTest.cpp
    )
    target_include_directories(ImageUprightTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageUprightTest PRIVATE cxx_std_20)
    target_link_libraries(ImageUprightTest PRIVATE UltraCanvas)
    set_target_properties(ImageUprightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageUprightTest COMMAND ImageUprightTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageUprightTest")
else()
    message(STATUS "  ImageUprightTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE CACHE FRESHNESS TEST =====
# A picture saved over is read again by UCImage::GetFresh - its new size and
# its new pixels - instead of being served from the path-keyed image cache or
# libvips' operation cache as it was. What UltraFiler's thumbnails depend on.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageCacheFreshnessTest...")
    add_executable(ImageCacheFreshnessTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageCacheFreshnessTest.cpp
    )
    target_include_directories(ImageCacheFreshnessTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageCacheFreshnessTest PRIVATE cxx_std_20)
    target_link_libraries(ImageCacheFreshnessTest PRIVATE UltraCanvas)
    set_target_properties(ImageCacheFreshnessTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageCacheFreshnessTest COMMAND ImageCacheFreshnessTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageCacheFreshnessTest")
else()
    message(STATUS "  ImageCacheFreshnessTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE EXPORT TRANSPARENCY TEST =====
# A picture exported without its transparency (preserveTransparency off, or a
# JPEG) is white where it was see-through, not the colour hidden under the
# transparency. No display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageExportTransparencyTest...")
    add_executable(ImageExportTransparencyTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageExportTransparencyTest.cpp
    )
    target_include_directories(ImageExportTransparencyTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageExportTransparencyTest PRIVATE cxx_std_20)
    target_link_libraries(ImageExportTransparencyTest PRIVATE UltraCanvas)
    set_target_properties(ImageExportTransparencyTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageExportTransparencyTest COMMAND ImageExportTransparencyTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageExportTransparencyTest")
else()
    message(STATUS "  ImageExportTransparencyTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE FILE WATCH DISPLAY TEST =====
# An album and a slideshow repaint a picture saved over by themselves
# (UltraCanvasImageFileWatch), read back from a real window. Skips without a
# DISPLAY; run it under xvfb-run.
# Uses the widget's typed API: only with it compiled into the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "Slideshow" IN_LIST uc_widgets_in AND "Album" IN_LIST uc_widgets_in)
    message(STATUS "  Building ImageFileWatchDisplayTest...")
    add_executable(ImageFileWatchDisplayTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageFileWatchDisplayTest.cpp
    )
    target_include_directories(ImageFileWatchDisplayTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageFileWatchDisplayTest PRIVATE cxx_std_20)
    target_link_libraries(ImageFileWatchDisplayTest PRIVATE UltraCanvas)
    set_target_properties(ImageFileWatchDisplayTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageFileWatchDisplayTest COMMAND ImageFileWatchDisplayTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageFileWatchDisplayTest")
else()
    message(STATUS "  ImageFileWatchDisplayTest skipped (UltraCanvas target not present, or its widget not compiled in)")
endif()

# ===== ALBUM TOUCH SCROLL TEST =====
# A finger's drag scrolls UltraCanvasAlbum and flings it on; a tap still
# clicks, a drag on its scrollbar or (edit modes) on a tile keeps its own
# meaning, and the Filmstrip scrolls across. Two fingers pinched change the
# items per row. Section headers stay at the top, the fast-scroll handle
# follows a finger, and a hold and its drag select. Opens a window, so it
# skips itself without a DISPLAY; run it under xvfb-run.
# Uses the widget's typed API: only with it compiled into the core (ULTRACANVAS_WIDGETS).
if(TARGET UltraCanvas AND "Album" IN_LIST uc_widgets_in)
    message(STATUS "  Building AlbumTouchScrollTest...")
    add_executable(AlbumTouchScrollTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AlbumTouchScrollTest.cpp
    )
    target_include_directories(AlbumTouchScrollTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AlbumTouchScrollTest PRIVATE cxx_std_20)
    target_link_libraries(AlbumTouchScrollTest PRIVATE UltraCanvas)
    set_target_properties(AlbumTouchScrollTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AlbumTouchScrollTest COMMAND AlbumTouchScrollTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AlbumTouchScrollTest")
else()
    message(STATUS "  AlbumTouchScrollTest skipped (UltraCanvas target not present, or its widget not compiled in)")
endif()

message(STATUS "")

# ===== WHEEL TRAVEL DISPATCH TEST =====
# A wheel event that measured its travel (UCEvent::wheelNotches) - a fraction
# of a notch from a touchpad - through the application's dispatch: an element
# that counts steps gets whole steps and never a fraction, one that takes
# travel (OnWheelTravel) gets every event, a scroll view scrolls by the share
# of a notch, and a step-counting element and the view around it do not both
# answer one swipe. Opens a window, so it skips itself without a DISPLAY; run
# it under xvfb-run.
if(TARGET UltraCanvas)
    message(STATUS "  Building WheelTravelDispatchTest...")
    add_executable(WheelTravelDispatchTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WheelTravelDispatchTest.cpp
    )
    target_include_directories(WheelTravelDispatchTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WheelTravelDispatchTest PRIVATE cxx_std_20)
    target_link_libraries(WheelTravelDispatchTest PRIVATE UltraCanvas)
    set_target_properties(WheelTravelDispatchTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WheelTravelDispatchTest COMMAND WheelTravelDispatchTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WheelTravelDispatchTest")
else()
    message(STATUS "  WheelTravelDispatchTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FILER FOLDER PREVIEW / NAME ENCODING / HOST ICONS / SHORTCUT TESTS =====
# Defined in FilerTests.cmake, which the top level also includes on its own
# (ULTRACANVAS_BUILD_FILER_TESTS) where BUILD_TESTS is off - the Windows row.
include(${CMAKE_CURRENT_SOURCE_DIR}/FilerTests.cmake)

message(STATUS "")

# ===== SHELL LINK TEST =====
# Reading a Windows shortcut (.lnk) on any platform: what it points at, the
# icon it names, and how its Windows path maps onto the host filesystem. The
# links are built byte by byte inside the test, so it needs no fixtures.
if(TARGET UltraCanvas)
    message(STATUS "  Building ShellLinkTest...")
    add_executable(ShellLinkTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ShellLinkTest.cpp
    )
    target_include_directories(ShellLinkTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(ShellLinkTest PRIVATE cxx_std_20)
    target_link_libraries(ShellLinkTest PRIVATE UltraCanvas)
    set_target_properties(ShellLinkTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ShellLinkTest COMMAND ShellLinkTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ShellLinkTest")
else()
    message(STATUS "  ShellLinkTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== DESKTOP ENTRY TEST =====
# The freedesktop desktop-entry reader: what a .desktop says, the icon its
# Icon= name resolves to in the installed themes, and the argument vector its
# Exec= expands into. Builds a throwaway icon theme and points XDG_DATA_HOME
# at it, so it never depends on what the machine has installed.
if(TARGET UltraCanvas)
    message(STATUS "  Building DesktopEntryTest...")
    add_executable(DesktopEntryTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DesktopEntryTest.cpp
    )
    target_include_directories(DesktopEntryTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DesktopEntryTest PRIVATE cxx_std_20)
    target_link_libraries(DesktopEntryTest PRIVATE UltraCanvas)
    # The launcher this repository ships, checked with the same reader.
    target_compile_definitions(DesktopEntryTest PRIVATE
        ULTRAPAINT_DESKTOP_FILE="${ULTRACANVAS_ROOT}/Apps/UltraPaint/UltraPaint.desktop"
        ULTRAFILER_DESKTOP_FILE="${ULTRACANVAS_ROOT}/Apps/UltraFiler/UltraFiler.desktop"
        ANCHORPOINT_CLI_DESKTOP_FILE="${ULTRACANVAS_ROOT}/Apps/AnchorPoint/anchorpoint-cli.desktop"
    )
    set_target_properties(DesktopEntryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DesktopEntryTest COMMAND DesktopEntryTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DesktopEntryTest")
else()
    message(STATUS "  DesktopEntryTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== IMAGE FROM PIXELS TEST =====
# UCImage::FromBgra / FromRgba (libspecific/Cairo/ImageCairo.cpp): a picture
# made from rows in memory draws, scales, saves and reports transparency.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageFromPixelsTest...")
    add_executable(ImageFromPixelsTest ${CMAKE_CURRENT_SOURCE_DIR}/ImageFromPixelsTest.cpp)
    target_include_directories(ImageFromPixelsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageFromPixelsTest PRIVATE cxx_std_20)
    target_link_libraries(ImageFromPixelsTest PRIVATE UltraCanvas)
    set_target_properties(ImageFromPixelsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageFromPixelsTest COMMAND ImageFromPixelsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageFromPixelsTest")
endif()

message(STATUS "")

# ===== SCREEN PICTURE TEST =====
# A screen as every chooser shows it (core/UltraCanvasScreenPicture.cpp):
# monitor, laptop or tablet, its name, its size in words, the picture. No
# display.
if(TARGET UltraCanvas)
    message(STATUS "  Building ScreenPictureTest...")
    add_executable(ScreenPictureTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ScreenPictureTest.cpp
    )
    target_include_directories(ScreenPictureTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScreenPictureTest PRIVATE cxx_std_20)
    target_link_libraries(ScreenPictureTest PRIVATE UltraCanvas)
    set_target_properties(ScreenPictureTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScreenPictureTest COMMAND ScreenPictureTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScreenPictureTest")
endif()

message(STATUS "")

# ===== UOS-SETTINGS PICTURES TEST =====
# The drawings UOS-Settings' choices are made by (Apps/UOSSettings/ui/
# UOSSettingsPictures.cpp): readable, of one size, no two of a setting alike;
# and UltraDesktop's shipped wallpapers by their names. No display.
if(TARGET UltraCanvas)
    message(STATUS "  Building UOSSettingsPicturesTest...")
    add_executable(UOSSettingsPicturesTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UOSSettingsPicturesTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UOSSettings/ui/UOSSettingsPictures.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(UOSSettingsPicturesTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UOSSettings/ui
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UOSSettingsPicturesTest PRIVATE cxx_std_20)
    target_link_libraries(UOSSettingsPicturesTest PRIVATE UltraCanvas)
    set_target_properties(UOSSettingsPicturesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UOSSettingsPicturesTest COMMAND UOSSettingsPicturesTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UOSSettingsPicturesTest")
endif()

message(STATUS "")

# ===== ULTRASNIP CAPTURE TEST =====
# UltraSnip's pure helpers (Apps/UltraSnip/ui/UltraSnipCapture.cpp and the
# framework's ScreenArea in core/UltraCanvasScreenAreaPicker.cpp): the
# rectangle from a drag, the crop of a BGRx capture into RGBA, the window
# under a point, the recording bar's place. No display.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraSnipCaptureTest...")
    add_executable(UltraSnipCaptureTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraSnipCaptureTest.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraSnip/ui/UltraSnipCapture.cpp
    )
    target_include_directories(UltraSnipCaptureTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/UltraSnip/ui)
    target_compile_features(UltraSnipCaptureTest PRIVATE cxx_std_20)
    target_link_libraries(UltraSnipCaptureTest PRIVATE UltraCanvas)
    set_target_properties(UltraSnipCaptureTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraSnipCaptureTest COMMAND UltraSnipCaptureTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraSnipCaptureTest")
endif()

message(STATUS "")

# ===== ULTRASNIP SOUND TEST =====
# How a recording's sound is laid along its clock (Apps/UltraSnip/ui/
# UltraSnipSound.cpp, SoundMixer): late chunks, pauses, drifting sound cards.
# No sound device.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraSnipSoundTest...")
    add_executable(UltraSnipSoundTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraSnipSoundTest.cpp
        ${ULTRACANVAS_ROOT}/Apps/UltraSnip/ui/UltraSnipSound.cpp
    )
    target_include_directories(UltraSnipSoundTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/UltraSnip/ui)
    target_compile_features(UltraSnipSoundTest PRIVATE cxx_std_20)
    target_link_libraries(UltraSnipSoundTest PRIVATE UltraCanvas)
    set_target_properties(UltraSnipSoundTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraSnipSoundTest COMMAND UltraSnipSoundTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraSnipSoundTest")
endif()

message(STATUS "")

# ===== MAP AND GEOLOCATION TEST =====
# UltraCanvasMapView's Web Mercator and map pixels, and UltraCanvasGeolocation's
# backend where a location service answers (skipped where none does). No display.
if(TARGET UltraCanvas)
    message(STATUS "  Building MapGeolocationTest...")
    add_executable(MapGeolocationTest ${CMAKE_CURRENT_SOURCE_DIR}/MapGeolocationTest.cpp)
    target_include_directories(MapGeolocationTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MapGeolocationTest PRIVATE cxx_std_20)
    target_link_libraries(MapGeolocationTest PRIVATE UltraCanvas)
    set_target_properties(MapGeolocationTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME MapGeolocationTest COMMAND MapGeolocationTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MapGeolocationTest")
endif()

message(STATUS "")

# ===== DESKTOP SHELL TEST =====
# Kept in its own file so the Windows CI row can build it without the full
# suite (ULTRACANVAS_BUILD_DESKTOPSHELL_TESTS in the top-level CMakeLists.txt).
include(${CMAKE_CURRENT_SOURCE_DIR}/DesktopShellTests.cmake)

message(STATUS "")

# ===== MAC BUNDLE TEST =====
# The property-list reader (both encodings) and the macOS application bundles
# and web locations built on it. Builds a bundle directory in a temp folder,
# so it runs — and has to pass — on every platform, not only on macOS.
if(TARGET UltraCanvas)
    message(STATUS "  Building MacBundleTest...")
    add_executable(MacBundleTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MacBundleTest.cpp
    )
    target_include_directories(MacBundleTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MacBundleTest PRIVATE cxx_std_20)
    target_link_libraries(MacBundleTest PRIVATE UltraCanvas)
    set_target_properties(MacBundleTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MacBundleTest COMMAND MacBundleTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MacBundleTest")
else()
    message(STATUS "  MacBundleTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FOLDER ACCESS TEST =====
# UltraCanvasFolderAccess: an iCloud placeholder (".<name>.icloud") read as
# the file it stands for, which answers on every platform, and the folder
# calls answering "nothing to keep, nothing to fetch" off iOS.
if(TARGET UltraCanvas)
    message(STATUS "  Building FolderAccessTest...")
    add_executable(FolderAccessTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FolderAccessTest.cpp
    )
    target_include_directories(FolderAccessTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FolderAccessTest PRIVATE cxx_std_20)
    target_link_libraries(FolderAccessTest PRIVATE UltraCanvas)
    set_target_properties(FolderAccessTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FolderAccessTest COMMAND FolderAccessTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FolderAccessTest")
else()
    message(STATUS "  FolderAccessTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== FILER SOURCE TEXT FORMATS TEST =====
# Every source-text extension the syntax highlighter knows is a Text format
# of the file display (miniature text on its tile, a switch under Display >
# Thumbnails > Text); binary formats in a language's list stay out.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerSourceTextFormatsTest...")
    add_executable(FilerSourceTextFormatsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FilerSourceTextFormatsTest.cpp
    )
    target_include_directories(FilerSourceTextFormatsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FilerSourceTextFormatsTest PRIVATE cxx_std_20)
    target_link_libraries(FilerSourceTextFormatsTest PRIVATE UltraCanvas)
    set_target_properties(FilerSourceTextFormatsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FilerSourceTextFormatsTest COMMAND FilerSourceTextFormatsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FilerSourceTextFormatsTest")
endif()

# ===== ICON RESOURCE TEST =====
# The portable icon reader: an .ico file and the RT_GROUP_ICON / RT_ICON
# resources of a PE binary, both assembled inside the test rather than
# checked in as binaries.
if(TARGET UltraCanvas)
    message(STATUS "  Building IconResourceTest...")
    add_executable(IconResourceTest
        ${CMAKE_CURRENT_SOURCE_DIR}/IconResourceTest.cpp
    )
    target_include_directories(IconResourceTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(IconResourceTest PRIVATE cxx_std_20)
    target_link_libraries(IconResourceTest PRIVATE UltraCanvas)
    set_target_properties(IconResourceTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME IconResourceTest COMMAND IconResourceTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: IconResourceTest")
else()
    message(STATUS "  IconResourceTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== MODEL RASTER TEST =====
# The software mesh rasterizer, which used to be a private function inside
# UltraCanvasFilerWidget.cpp and so could only be checked by looking at a
# folder. Extracting it for the media viewer's non-GL fallback made it
# directly callable; this is what that bought. Links UltraCanvas for UCPixmap.
if(TARGET UltraCanvas)
    message(STATUS "  Building ModelRasterTest...")
    add_executable(ModelRasterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ModelRasterTest.cpp
    )
    target_include_directories(ModelRasterTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins
    )
    target_compile_features(ModelRasterTest PRIVATE cxx_std_20)
    target_link_libraries(ModelRasterTest PRIVATE UltraCanvas)
    set_target_properties(ModelRasterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ModelRasterTest COMMAND ModelRasterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ModelRasterTest")
else()
    message(STATUS "  ModelRasterTest skipped (UltraCanvas target not present)")
endif()

# ===== FONT FILE TEST =====
# Reading a font definition file as a document: its name records, and the
# line of its own glyphs the filer thumbnails it with. Runs against the
# framework's own bundled Ubuntu faces, so it needs no installed font.
if(TARGET UltraCanvas)
    message(STATUS "  Building FontFileTest...")
    add_executable(FontFileTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FontFileTest.cpp
    )
    target_include_directories(FontFileTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FontFileTest PRIVATE cxx_std_20)
    target_compile_definitions(FontFileTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(FontFileTest PRIVATE UltraCanvas)
    set_target_properties(FontFileTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FontFileTest COMMAND FontFileTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontFileTest")
else()
    message(STATUS "  FontFileTest skipped (UltraCanvas target not present)")
endif()

# ===== MATH FONT TEST =====
# The OpenType math font reader behind the native LaTeX engine (Phase 0 of
# Docs/UltraCanvas/UltraCanvasLaTeXEngineProposal.md), checked against the
# .clm2 the vendored MicroTeX engine reads for the same font - so the test
# links microtex_core as its oracle and needs the LaTeX plugin enabled.
if(TARGET UltraCanvas AND TARGET microtex_core)
    message(STATUS "  Building MathFontTest...")
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(MATHFONT_FREETYPE QUIET freetype2)
    endif()
    add_executable(MathFontTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MathFontTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathFont.cpp
    )
    target_include_directories(MathFontTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${MATHFONT_FREETYPE_INCLUDE_DIRS})
    target_compile_features(MathFontTest PRIVATE cxx_std_20)
    target_compile_definitions(MathFontTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_directories(MathFontTest PRIVATE ${MATHFONT_FREETYPE_LIBRARY_DIRS})
    target_link_libraries(MathFontTest PRIVATE UltraCanvas microtex_core ${MATHFONT_FREETYPE_LIBRARIES})
    set_target_properties(MathFontTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MathFontTest COMMAND MathFontTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MathFontTest")
else()
    message(STATUS "  MathFontTest skipped (UltraCanvas or microtex_core target not present)")
endif()

# ===== MATH ENGINE TEST =====
# The native math engine (parser, layout, facade) with the vendored MicroTeX
# as its oracle - Phase 1 of Docs/UltraCanvas/UltraCanvasLaTeXEngineProposal.md.
if(TARGET UltraCanvas AND TARGET microtex_core)
    message(STATUS "  Building MathEngineTest...")
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(MATHENGINE_FREETYPE QUIET freetype2)
    endif()
    add_executable(MathEngineTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MathEngineTest.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathFont.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathSymbols.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathParser.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathLayout.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/Plugins/LaTeX/UltraCanvasMathEngine.cpp
    )
    target_include_directories(MathEngineTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${MATHENGINE_FREETYPE_INCLUDE_DIRS})
    target_compile_features(MathEngineTest PRIVATE cxx_std_20)
    target_compile_definitions(MathEngineTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_directories(MathEngineTest PRIVATE ${MATHENGINE_FREETYPE_LIBRARY_DIRS})
    target_link_libraries(MathEngineTest PRIVATE UltraCanvas microtex_core ${MATHENGINE_FREETYPE_LIBRARIES})
    set_target_properties(MathEngineTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MathEngineTest COMMAND MathEngineTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MathEngineTest")
else()
    message(STATUS "  MathEngineTest skipped (UltraCanvas or microtex_core target not present)")
endif()

# ===== INLINE MATH TEST =====
# The core's handle on the LaTeX module for formulas inside text (Phase 2 of
# Docs/UltraCanvas/UltraCanvasLaTeXEngineProposal.md): the module is loaded
# with dlopen from <build>/lib, so the module target must be built first.
if(TARGET UltraCanvas AND TARGET UltraCanvasLaTeX)
    message(STATUS "  Building InlineMathTest...")
    add_executable(InlineMathTest ${CMAKE_CURRENT_SOURCE_DIR}/InlineMathTest.cpp)
    target_include_directories(InlineMathTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(InlineMathTest PRIVATE cxx_std_20)
    target_compile_definitions(InlineMathTest PRIVATE UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(InlineMathTest PRIVATE UltraCanvas)
    add_dependencies(InlineMathTest UltraCanvasLaTeX)
    # The module resolves the core's symbols against the executable that
    # dlopens it, so the executable has to export them - the same
    # ENABLE_EXPORTS every other module host sets (DemoApp, EmailCleaner,
    # UltraCleaner, UltraMail, UltraNetTests). Without it the module loads with
    # "undefined symbol: typeinfo for UltraCanvas::UltraCanvasUIElement" and
    # the test reports the module as unavailable.
    set_target_properties(InlineMathTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
        ENABLE_EXPORTS ON)
    add_test(NAME InlineMathTest COMMAND InlineMathTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: InlineMathTest")
else()
    message(STATUS "  InlineMathTest skipped (UltraCanvas or UltraCanvasLaTeX target not present)")
endif()

# ===== FONT VIEWER TEST =====
# The glyph browser's geometry - columns, rows, scroll range, hit testing.
# The painting needs a window; the layout does not, and it is where the bugs
# that hide part of a font live.
if(TARGET UltraCanvas)
    message(STATUS "  Building FontViewerTest...")
    add_executable(FontViewerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FontViewerTest.cpp
    )
    get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    if("MediaViewer" IN_LIST uc_widgets_in)
        target_compile_definitions(FontViewerTest PRIVATE UC_TEST_HAS_MEDIA_VIEWER=1)
    else()
        # A lean core builds the viewer as a module: its checks are left out.
        target_compile_definitions(FontViewerTest PRIVATE UC_TEST_HAS_MEDIA_VIEWER=0)
    endif()
    target_include_directories(FontViewerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FontViewerTest PRIVATE cxx_std_20)
    target_compile_definitions(FontViewerTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(FontViewerTest PRIVATE UltraCanvas)
    set_target_properties(FontViewerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FontViewerTest COMMAND FontViewerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontViewerTest")
else()
    message(STATUS "  FontViewerTest skipped (UltraCanvas target not present)")
endif()

# ===== VECTOR ELEMENT VIEW TEST =====
# What UltraCanvasVectorElement has to get right for a drawing to appear on a
# page: it keeps the box it was built with through its parent's layout, a fit
# is not clamped to the interactive zoom limits, painting is element-local,
# a collapsed (non-invertible) transform never reaches the backend, and the
# host's own event callback is heard. Every one of these was a white tile on
# the DemoApp's DWG/DXF page.
if(TARGET UltraCanvas)
    message(STATUS "  Building VectorElementViewTest...")
    add_executable(VectorElementViewTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VectorElementViewTest.cpp
    )
    target_include_directories(VectorElementViewTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(VectorElementViewTest PRIVATE cxx_std_20)
    target_link_libraries(VectorElementViewTest PRIVATE UltraCanvas)
    set_target_properties(VectorElementViewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VectorElementViewTest COMMAND VectorElementViewTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VectorElementViewTest")
else()
    message(STATUS "  VectorElementViewTest skipped (UltraCanvas target not present)")
endif()

# ===== OFFSCREEN RENDER TEST =====
# Widgets drawn into a surface with no window behind it. Everything a widget
# needs at paint time has to come from the context it was handed, and a widget
# that cannot get it must draw less rather than crash.
if(TARGET UltraCanvas)
    message(STATUS "  Building OffscreenRenderTest...")
    add_executable(OffscreenRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/OffscreenRenderTest.cpp
    )
    target_include_directories(OffscreenRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OffscreenRenderTest PRIVATE cxx_std_20)
    target_link_libraries(OffscreenRenderTest PRIVATE UltraCanvas)
    set_target_properties(OffscreenRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OffscreenRenderTest COMMAND OffscreenRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OffscreenRenderTest")
else()
    message(STATUS "  OffscreenRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== MARKDOWN DISPLAY TEST =====
# UltraCanvasMarkdownDisplay drawn offscreen at its parent's corner and away
# from it: the same picture in both places, its blocks one under the other,
# wrapped again for another width, its scrollbar where it is pressed.
if(TARGET UltraCanvas)
    message(STATUS "  Building MarkdownDisplayTest...")
    add_executable(MarkdownDisplayTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MarkdownDisplayTest.cpp
    )
    target_include_directories(MarkdownDisplayTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MarkdownDisplayTest PRIVATE cxx_std_20)
    target_link_libraries(MarkdownDisplayTest PRIVATE UltraCanvas)
    set_target_properties(MarkdownDisplayTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MarkdownDisplayTest COMMAND MarkdownDisplayTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MarkdownDisplayTest")
else()
    message(STATUS "  MarkdownDisplayTest skipped (UltraCanvas target not present)")
endif()

# ===== SCROLLBAR SHAPE TEST =====
# Every element that scrolls, drawn offscreen in the light, dark and
# high-contrast looks at each of the three widths: its bar measured in the
# picture, then pressed and dragged; the painter on fractional scales; the
# settings from Appearance.conf to the theme.
if(TARGET UltraCanvas)
    message(STATUS "  Building ScrollbarShapeTest...")
    add_executable(ScrollbarShapeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ScrollbarShapeTest.cpp
    )
    target_include_directories(ScrollbarShapeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScrollbarShapeTest PRIVATE cxx_std_20)
    target_link_libraries(ScrollbarShapeTest PRIVATE UltraCanvas)
    # A lean core builds the album as a module: its bar is left out there.
    get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
    if("Album" IN_LIST uc_widgets_in)
        target_compile_definitions(ScrollbarShapeTest PRIVATE UC_TEST_HAS_ALBUM=1)
    else()
        target_compile_definitions(ScrollbarShapeTest PRIVATE UC_TEST_HAS_ALBUM=0)
    endif()
    set_target_properties(ScrollbarShapeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScrollbarShapeTest COMMAND ScrollbarShapeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScrollbarShapeTest")
else()
    message(STATUS "  ScrollbarShapeTest skipped (UltraCanvas target not present)")
endif()

# ===== CONTROL SHAPE TEST =====
# The controls of a form in a window, light and dark, under each choice of
# corners: their corners and the line around the one with the keyboard measured
# in the picture against a frame drawn by itself; the one row height of the
# lists they open. Opens a window, so it skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building ControlShapeTest...")
    add_executable(ControlShapeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ControlShapeTest.cpp
    )
    target_include_directories(ControlShapeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ControlShapeTest PRIVATE cxx_std_20)
    target_link_libraries(ControlShapeTest PRIVATE UltraCanvas)
    set_target_properties(ControlShapeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ControlShapeTest COMMAND ControlShapeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ControlShapeTest")
else()
    message(STATUS "  ControlShapeTest skipped (UltraCanvas target not present)")
endif()

# ===== SPREADSHEET THEME TEST =====
# UltraCanvasSpreadsheet drawn offscreen under the light, dark and high-contrast
# themes: its sheet, headers, bars and hints from the theme, the document's own
# colours fitted to a dark sheet and readable there, print and PDF on white paper.
if(TARGET UltraCanvas)
    message(STATUS "  Building SpreadsheetThemeTest...")
    add_executable(SpreadsheetThemeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpreadsheetThemeTest.cpp
    )
    target_include_directories(SpreadsheetThemeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpreadsheetThemeTest PRIVATE cxx_std_20)
    target_link_libraries(SpreadsheetThemeTest PRIVATE UltraCanvas)
    set_target_properties(SpreadsheetThemeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpreadsheetThemeTest COMMAND SpreadsheetThemeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpreadsheetThemeTest")
else()
    message(STATUS "  SpreadsheetThemeTest skipped (UltraCanvas target not present)")
endif()

# ===== MATRIX DIAGRAM RENDER TEST =====
# UltraCanvasMatrixDiagram drawn offscreen in the L, T, X and Y shapes, with its
# hit test swept over the whole element: every cell of every panel must be
# reachable over a comparable area, and an X panel named either way round must
# put its cells in the same place. ULTRACANVAS_SCREENSHOT_DIR=<dir> writes PNGs.
if(TARGET UltraCanvas)
    message(STATUS "  Building MatrixDiagramRenderTest...")
    add_executable(MatrixDiagramRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MatrixDiagramRenderTest.cpp
    )
    target_include_directories(MatrixDiagramRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MatrixDiagramRenderTest PRIVATE cxx_std_20)
    target_link_libraries(MatrixDiagramRenderTest PRIVATE UltraCanvas)
    set_target_properties(MatrixDiagramRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MatrixDiagramRenderTest COMMAND MatrixDiagramRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MatrixDiagramRenderTest")
else()
    message(STATUS "  MatrixDiagramRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXT MEASURED AT ONE ZOOM, DRAWN AT ANOTHER =====
# Text drawn under a scaled transform is as wide as the same text measured
# unscaled, times the scale, so an element that lays out at one zoom and draws
# at another can trust its measurements. Headless, offscreen Cairo.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextMeasureZoomTest...")
    add_executable(TextMeasureZoomTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextMeasureZoomTest.cpp
    )
    target_include_directories(TextMeasureZoomTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextMeasureZoomTest PRIVATE cxx_std_20)
    target_link_libraries(TextMeasureZoomTest PRIVATE UltraCanvas)
    set_target_properties(TextMeasureZoomTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextMeasureZoomTest COMMAND TextMeasureZoomTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextMeasureZoomTest")
else()
    message(STATUS "  TextMeasureZoomTest skipped (UltraCanvas target not present)")
endif()

# ===== PERFORMANCE MATRIX RENDER TEST =====
# The performance matrix drawn offscreen in each design: every cell is laid
# out and hit where it is drawn, the colouring paints each cell its rank or
# level colour, hover and click select, and a crowded matrix fits its text by
# dropping content that stays in the tooltip. With ULTRACANVAS_SCREENSHOT_DIR
# set, each design is written there as a PNG.
if(TARGET UltraCanvas)
    message(STATUS "  Building PerformanceMatrixRenderTest...")
    add_executable(PerformanceMatrixRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PerformanceMatrixRenderTest.cpp
    )
    target_include_directories(PerformanceMatrixRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PerformanceMatrixRenderTest PRIVATE cxx_std_20)
    target_link_libraries(PerformanceMatrixRenderTest PRIVATE UltraCanvas)
    set_target_properties(PerformanceMatrixRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PerformanceMatrixRenderTest COMMAND PerformanceMatrixRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PerformanceMatrixRenderTest")
else()
    message(STATUS "  PerformanceMatrixRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== IMPORTANCE-PERFORMANCE CHART RENDER TEST =====
# The importance-performance chart drawn offscreen in both Slack forms: the
# zones are painted in their colours where the model puts them, every factor
# is hit where it is drawn with its zone in the tooltip, and the band and
# zone titles are laid out. With ULTRACANVAS_SCREENSHOT_DIR set, each form is
# written there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building ImportancePerformanceChartRenderTest...")
    add_executable(ImportancePerformanceChartRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImportancePerformanceChartRenderTest.cpp
    )
    target_include_directories(ImportancePerformanceChartRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImportancePerformanceChartRenderTest PRIVATE cxx_std_20)
    target_link_libraries(ImportancePerformanceChartRenderTest PRIVATE UltraCanvas)
    set_target_properties(ImportancePerformanceChartRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImportancePerformanceChartRenderTest COMMAND ImportancePerformanceChartRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImportancePerformanceChartRenderTest")
else()
    message(STATUS "  ImportancePerformanceChartRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== AXIS DISTRIBUTION RENDER TEST =====
# The chart engine's axis distribution layer drawn offscreen: Outside bands
# beyond the plot's opposite edge with the legend kept clear, Near inside the
# plot, both sides of an in-plot rule clear of its neighbour, nothing under
# Polar. With ULTRACANVAS_SCREENSHOT_DIR set, each case is written there as a
# PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building AxisDistributionRenderTest...")
    add_executable(AxisDistributionRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AxisDistributionRenderTest.cpp
    )
    target_include_directories(AxisDistributionRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AxisDistributionRenderTest PRIVATE cxx_std_20)
    target_link_libraries(AxisDistributionRenderTest PRIVATE UltraCanvas)
    set_target_properties(AxisDistributionRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AxisDistributionRenderTest COMMAND AxisDistributionRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AxisDistributionRenderTest")
else()
    message(STATUS "  AxisDistributionRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== TERNARY CHART RENDER TEST =====
# The ternary chart drawn offscreen: the triangle, every point placed and hit
# where its shares say, the reading in both directions, clicks, hidden series,
# point labels. With ULTRACANVAS_SCREENSHOT_DIR set, each case is written
# there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building TernaryChartRenderTest...")
    add_executable(TernaryChartRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TernaryChartRenderTest.cpp
    )
    target_include_directories(TernaryChartRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TernaryChartRenderTest PRIVATE cxx_std_20)
    target_link_libraries(TernaryChartRenderTest PRIVATE UltraCanvas)
    set_target_properties(TernaryChartRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TernaryChartRenderTest COMMAND TernaryChartRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TernaryChartRenderTest")
else()
    message(STATUS "  TernaryChartRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== ENGINE LINE CHART TEST =====
# UltraCanvasEngineLineChart drawn offscreen: per-series line shape, markers,
# legend entries and interactivity; per-point styles and tooltip notes;
# stacked panes with their own value axes, grids and limiters; and
# ShowControlChart putting an X-bar-R and an I-MR result on a chart. With
# ULTRACANVAS_SCREENSHOT_DIR set, each case is written there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building EngineLineChartTest...")
    add_executable(EngineLineChartTest
        ${CMAKE_CURRENT_SOURCE_DIR}/EngineLineChartTest.cpp
    )
    target_include_directories(EngineLineChartTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(EngineLineChartTest PRIVATE cxx_std_20)
    target_link_libraries(EngineLineChartTest PRIVATE UltraCanvas)
    set_target_properties(EngineLineChartTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME EngineLineChartTest COMMAND EngineLineChartTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: EngineLineChartTest")
else()
    message(STATUS "  EngineLineChartTest skipped (UltraCanvas or charts not present)")
endif()

# ===== CURVE HISTOGRAM TEST =====
# The Curves dialog's histogram backdrop filled from UltraCanvasHistogramModel
# (UltraCanvasCurveEditor::SetHistograms) - what the image viewer and
# UltraPaint both do. Needs the library, not the charts.
if(TARGET UltraCanvas)
    message(STATUS "  Building CurveHistogramTest...")
    add_executable(CurveHistogramTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CurveHistogramTest.cpp
    )
    target_include_directories(CurveHistogramTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CurveHistogramTest PRIVATE cxx_std_20)
    target_link_libraries(CurveHistogramTest PRIVATE UltraCanvas)
    set_target_properties(CurveHistogramTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CurveHistogramTest COMMAND CurveHistogramTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CurveHistogramTest")
else()
    message(STATUS "  CurveHistogramTest skipped (UltraCanvas not present)")
endif()

# ===== SPIRAL CHART RENDER TEST =====
# UltraCanvasSpiralChart drawn offscreen: the ribbon's colours on the right
# rays, the band and the line, hit regions, the colour bar's room, a new
# period and hover. With ULTRACANVAS_SCREENSHOT_DIR set, each case is
# written there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building SpiralChartRenderTest...")
    add_executable(SpiralChartRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SpiralChartRenderTest.cpp
    )
    target_include_directories(SpiralChartRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SpiralChartRenderTest PRIVATE cxx_std_20)
    target_link_libraries(SpiralChartRenderTest PRIVATE UltraCanvas)
    set_target_properties(SpiralChartRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SpiralChartRenderTest COMMAND SpiralChartRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: SpiralChartRenderTest")
else()
    message(STATUS "  SpiralChartRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== MIND MAP RENDER TEST =====
# The mind map's radial cluster marks drawn offscreen: the Ring connector
# (an arc for a fan, a closed ring for a full ring), connector widths and
# node sizes by depth, the triangle shape, and the JSON round trip and SVG
# export of the new options. With ULTRACANVAS_SCREENSHOT_DIR set, each case
# is written there as a PNG.
if(TARGET UltraCanvas)
    message(STATUS "  Building MindMapRenderTest...")
    add_executable(MindMapRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MindMapRenderTest.cpp
    )
    target_include_directories(MindMapRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MindMapRenderTest PRIVATE cxx_std_20)
    target_link_libraries(MindMapRenderTest PRIVATE UltraCanvas)
    set_target_properties(MindMapRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MindMapRenderTest COMMAND MindMapRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MindMapRenderTest")
else()
    message(STATUS "  MindMapRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== HEATMAP HEXAGON RENDER TEST =====
# The Hexagon cell shape of both heatmaps drawn offscreen: regular hexagons
# whatever the plot's shape, odd rows shifted half a cell, empty corners, and
# the engine heatmap's hit regions. With ULTRACANVAS_SCREENSHOT_DIR set, each
# case is written there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building HeatmapHexagonRenderTest...")
    add_executable(HeatmapHexagonRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/HeatmapHexagonRenderTest.cpp
    )
    target_include_directories(HeatmapHexagonRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(HeatmapHexagonRenderTest PRIVATE cxx_std_20)
    target_link_libraries(HeatmapHexagonRenderTest PRIVATE UltraCanvas)
    set_target_properties(HeatmapHexagonRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HeatmapHexagonRenderTest COMMAND HeatmapHexagonRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: HeatmapHexagonRenderTest")
else()
    message(STATUS "  HeatmapHexagonRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== RIDGELINE CHART RENDER TEST =====
# UltraCanvasRidgelineChart drawn offscreen: rows on their baselines, the
# lower row in front where they overlap, hit strips, the value column, the
# colourings and hover. With ULTRACANVAS_SCREENSHOT_DIR set, each case is
# written there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building RidgelineChartRenderTest...")
    add_executable(RidgelineChartRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RidgelineChartRenderTest.cpp
    )
    target_include_directories(RidgelineChartRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RidgelineChartRenderTest PRIVATE cxx_std_20)
    target_link_libraries(RidgelineChartRenderTest PRIVATE UltraCanvas)
    set_target_properties(RidgelineChartRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RidgelineChartRenderTest COMMAND RidgelineChartRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RidgelineChartRenderTest")
else()
    message(STATUS "  RidgelineChartRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== HISTOGRAM CHART RENDER TEST =====
# UltraCanvasHistogramChart drawn offscreen: Combined and single channels,
# the logarithmic scale, the hover read-out, the legend and SetImage on a
# decoded picture. With ULTRACANVAS_SCREENSHOT_DIR set, each case is written
# there as a PNG.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building HistogramChartRenderTest...")
    add_executable(HistogramChartRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/HistogramChartRenderTest.cpp
    )
    target_include_directories(HistogramChartRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(HistogramChartRenderTest PRIVATE cxx_std_20)
    target_link_libraries(HistogramChartRenderTest PRIVATE UltraCanvas)
    set_target_properties(HistogramChartRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME HistogramChartRenderTest COMMAND HistogramChartRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: HistogramChartRenderTest")
else()
    message(STATUS "  HistogramChartRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== DONUT CENTRE RENDER TEST =====
# The number and the caption in a donut's hole, drawn offscreen: a caption too
# wide for the hole is left out and the number stays.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_CHARTS)
    message(STATUS "  Building DonutCenterRenderTest...")
    add_executable(DonutCenterRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DonutCenterRenderTest.cpp
    )
    target_include_directories(DonutCenterRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DonutCenterRenderTest PRIVATE cxx_std_20)
    target_link_libraries(DonutCenterRenderTest PRIVATE UltraCanvas)
    set_target_properties(DonutCenterRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DonutCenterRenderTest COMMAND DonutCenterRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DonutCenterRenderTest")
else()
    message(STATUS "  DonutCenterRenderTest skipped (UltraCanvas or charts not present)")
endif()

# ===== BUSY INDICATOR RENDER TEST =====
# UltraCanvasBusyIndicator drawn offscreen, at rest: the DualRing's inner arc
# in secondArcColor and the DotRing's NoFade / Fade / FadeRandomColor dots.
if(TARGET UltraCanvas)
    message(STATUS "  Building BusyIndicatorRenderTest...")
    add_executable(BusyIndicatorRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/BusyIndicatorRenderTest.cpp
    )
    target_include_directories(BusyIndicatorRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(BusyIndicatorRenderTest PRIVATE cxx_std_20)
    target_link_libraries(BusyIndicatorRenderTest PRIVATE UltraCanvas)
    set_target_properties(BusyIndicatorRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME BusyIndicatorRenderTest COMMAND BusyIndicatorRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: BusyIndicatorRenderTest")
else()
    message(STATUS "  BusyIndicatorRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== GAUGE CLOCK DESIGNS TEST =====
# The gauge element's clock designs drawn offscreen at a time that stands
# still: their ids, 12 and 24 hours, the seconds on and off.
if(TARGET UltraCanvas)
    message(STATUS "  Building GaugeClockDesignsTest...")
    add_executable(GaugeClockDesignsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/GaugeClockDesignsTest.cpp
    )
    target_include_directories(GaugeClockDesignsTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(GaugeClockDesignsTest PRIVATE cxx_std_20)
    target_link_libraries(GaugeClockDesignsTest PRIVATE UltraCanvas)
    set_target_properties(GaugeClockDesignsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME GaugeClockDesignsTest COMMAND GaugeClockDesignsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: GaugeClockDesignsTest")
else()
    message(STATUS "  GaugeClockDesignsTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRADESKTOP CLOCK TEST =====
# The toolbar's clock: its settings (and an older file's clockStyle), the date
# without its year in seventeen regions, its parts on each kind of bar.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraDesktopClockTest...")
    add_executable(UltraDesktopClockTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraDesktopClockTest.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopToolbarClock.cpp
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui/UltraDesktopSettings.cpp
    )
    target_include_directories(UltraDesktopClockTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Apps/UltraDesktop/ui)
    target_compile_features(UltraDesktopClockTest PRIVATE cxx_std_20)
    target_link_libraries(UltraDesktopClockTest PRIVATE UltraCanvas)
    set_target_properties(UltraDesktopClockTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraDesktopClockTest COMMAND UltraDesktopClockTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraDesktopClockTest")
else()
    message(STATUS "  UltraDesktopClockTest skipped (UltraCanvas target not present)")
endif()

# ===== WAVE SEPARATOR RENDER TEST =====
# UltraCanvasWaveSeparator drawn offscreen: its two colours on their sides of
# the curve, and the strip a negative margin lays over the group before it,
# which stays as that group painted it (a bar button's hover highlight).
if(TARGET UltraCanvas)
    message(STATUS "  Building WaveSeparatorRenderTest...")
    add_executable(WaveSeparatorRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/WaveSeparatorRenderTest.cpp
    )
    target_include_directories(WaveSeparatorRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(WaveSeparatorRenderTest PRIVATE cxx_std_20)
    target_link_libraries(WaveSeparatorRenderTest PRIVATE UltraCanvas)
    set_target_properties(WaveSeparatorRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME WaveSeparatorRenderTest COMMAND WaveSeparatorRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: WaveSeparatorRenderTest")
else()
    message(STATUS "  WaveSeparatorRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== TICKER BOARD RENDER TEST =====
# UltraCanvasTickerBoard drawn offscreen: MakeTickerQuote's formatting, the
# DotMatrix grid geometry and hit testing, the Text face's runs and the
# offset wrapping to the strip length.
if(TARGET UltraCanvas)
    message(STATUS "  Building TickerBoardRenderTest...")
    add_executable(TickerBoardRenderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TickerBoardRenderTest.cpp
    )
    target_include_directories(TickerBoardRenderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TickerBoardRenderTest PRIVATE cxx_std_20)
    target_link_libraries(TickerBoardRenderTest PRIVATE UltraCanvas)
    set_target_properties(TickerBoardRenderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TickerBoardRenderTest COMMAND TickerBoardRenderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TickerBoardRenderTest")
else()
    message(STATUS "  TickerBoardRenderTest skipped (UltraCanvas target not present)")
endif()

# ===== RENDER ALPHA TEST =====
# IRenderContext::SetAlpha fades fills, strokes, gradients and text, not only
# images. Offscreen, no display needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building RenderAlphaTest...")
    add_executable(RenderAlphaTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RenderAlphaTest.cpp
    )
    target_include_directories(RenderAlphaTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RenderAlphaTest PRIVATE cxx_std_20)
    target_link_libraries(RenderAlphaTest PRIVATE UltraCanvas)
    set_target_properties(RenderAlphaTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RenderAlphaTest COMMAND RenderAlphaTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RenderAlphaTest")
endif()

# ===== RICH TEXT PRINT TEST =====
# A word-processing document's pages for the printers that cannot take its
# PDF: drawn into a render context and placed as an image on a device with an
# unprintable margin - and a job carrying both, handed to each renderer.
if(TARGET UltraCanvas)
    message(STATUS "  Building RichTextPrintTest...")
    add_executable(RichTextPrintTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RichTextPrintTest.cpp
    )
    target_include_directories(RichTextPrintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RichTextPrintTest PRIVATE cxx_std_20)
    target_link_libraries(RichTextPrintTest PRIVATE UltraCanvas)
    set_target_properties(RichTextPrintTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RichTextPrintTest COMMAND RichTextPrintTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RichTextPrintTest")
else()
    message(STATUS "  RichTextPrintTest skipped (UltraCanvas target not present)")
endif()

# ===== MEDIA PRINT TEST =====
# Printing what the Media Viewer shows (UltraCanvasMediaPrint.h): where a
# picture lands on its page, the PDF made of it, the picture and a PDF's pages
# drawn for a printer that cannot read a PDF - all without a printer.
if(TARGET UltraCanvas)
    message(STATUS "  Building MediaPrintTest...")
    add_executable(MediaPrintTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaPrintTest.cpp
    )
    target_include_directories(MediaPrintTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaPrintTest PRIVATE cxx_std_20)
    target_link_libraries(MediaPrintTest PRIVATE UltraCanvas)
    # pdf-aes256-locked.pdf: a protected PDF printed with its password.
    target_compile_definitions(MediaPrintTest PRIVATE
        MEDIAPRINT_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_target_properties(MediaPrintTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaPrintTest COMMAND MediaPrintTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaPrintTest")
else()
    message(STATUS "  MediaPrintTest skipped (UltraCanvas target not present)")
endif()

# ===== RICH TEXT DIALOGS TEST =====
# What the document dialogs of UltraCanvasRichTextEdit apply (page setup,
# paragraph, styles, table, picture, contents, caption, cross-reference,
# footnote, comments) and that one undo takes each back. The element is made
# but never shown: no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building RichTextDialogsTest...")
    add_executable(RichTextDialogsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/RichTextDialogsTest.cpp
    )
    target_include_directories(RichTextDialogsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(RichTextDialogsTest PRIVATE cxx_std_20)
    target_link_libraries(RichTextDialogsTest PRIVATE UltraCanvas)
    set_target_properties(RichTextDialogsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME RichTextDialogsTest COMMAND RichTextDialogsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: RichTextDialogsTest")
else()
    message(STATUS "  RichTextDialogsTest skipped (UltraCanvas target not present)")
endif()

# ===== DOCUMENT NAVIGATOR ELEMENT TEST =====
# UltraCanvasDocumentNavigator beside an UltraCanvasRichTextEdit in a real
# window: rows from the document, a click going there, the current heading
# following the caret, the search, promote / move buttons, a dragged heading
# and the debounced refresh. Needs a display; skips without one (runs under
# Xvfb in the framework window tests of build.yml).
if(TARGET UltraCanvas)
    message(STATUS "  Building DocumentNavigatorElementTest...")
    add_executable(DocumentNavigatorElementTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DocumentNavigatorElementTest.cpp
    )
    target_include_directories(DocumentNavigatorElementTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DocumentNavigatorElementTest PRIVATE cxx_std_20)
    target_link_libraries(DocumentNavigatorElementTest PRIVATE UltraCanvas)
    set_target_properties(DocumentNavigatorElementTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DocumentNavigatorElementTest COMMAND DocumentNavigatorElementTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DocumentNavigatorElementTest")
else()
    message(STATUS "  DocumentNavigatorElementTest skipped (UltraCanvas target not present)")
endif()

# ===== PROCESS RUNNER TEST =====
# RunProcessCaptured: the pipe behaviour that only misbehaves at scale - a
# child that stops reading (SIGPIPE would kill us), a filter reading and
# writing at once (a blocking write would deadlock both sides), and arguments
# passed as a list so a shell never parses them.
#
# POSIX only: it runs real programs (/bin/true, /bin/cat) because the point is
# the kernel's pipe behaviour, which a mock would not reproduce.
if(UNIX)
    message(STATUS "  Building ProcessRunnerTest...")
    add_executable(ProcessRunnerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ProcessRunnerTest.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasUtils.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasLaunchScreen.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
    )
    target_include_directories(ProcessRunnerTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_CORE_DIR}
    )
    target_compile_features(ProcessRunnerTest PRIVATE cxx_std_20)
    set_target_properties(ProcessRunnerTest PROPERTIES
        OUTPUT_NAME "ProcessRunnerTest"
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ProcessRunnerTest COMMAND ProcessRunnerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ProcessRunnerTest")
else()
    message(STATUS "  ProcessRunnerTest skipped (POSIX only)")
endif()

# ===== LAUNCH SCREEN TEST =====
# The monitor a program is started from, handed on in its environment
# (UltraCanvasLaunchScreen). POSIX only: it starts real programs.
if(UNIX)
    message(STATUS "  Building LaunchScreenTest...")
    add_executable(LaunchScreenTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LaunchScreenTest.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasUtils.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasLaunchScreen.cpp
        ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
    )
    target_include_directories(LaunchScreenTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_CORE_DIR}
    )
    target_compile_features(LaunchScreenTest PRIVATE cxx_std_20)
    set_target_properties(LaunchScreenTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME LaunchScreenTest COMMAND LaunchScreenTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LaunchScreenTest")
endif()

# ===== mDNS NAME TEST =====
# The DNS-SD name arithmetic the Windows mDNS backend has to do for itself:
# Avahi and Bonjour hand back the instance, type and domain already separated,
# Win32 hands back one escaped wire name. Splitting that on '.' works until a
# device is named "Lab.Scanner", so the splitting, the unescaping and the TXT
# and address formatting live in their own translation unit and are tested on
# every platform, not only the one that needs them.
message(STATUS "  Building MdnsNamesTest...")
add_executable(MdnsNamesTest
    ${CMAKE_CURRENT_SOURCE_DIR}/MdnsNamesTest.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/UltraNet/mdns/MdnsNames.cpp
)
target_include_directories(MdnsNamesTest PRIVATE
    ${CMAKE_SOURCE_DIR}/UltraCanvas/Plugins/UltraNet/mdns
)
target_compile_features(MdnsNamesTest PRIVATE cxx_std_20)
set_target_properties(MdnsNamesTest PROPERTIES
    OUTPUT_NAME "MdnsNamesTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME MdnsNamesTest COMMAND MdnsNamesTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: MdnsNamesTest")

# ===== eSCL PROTOCOL TEST =====
# eSCL is driverless network scanning - plain HTTP and XML, so one backend
# serves every platform. The two things easiest to get wrong in it are pure
# data and need no scanner: the units (eSCL measures in three-hundredths of
# an inch, this module in hundredths of a millimetre) and the capability
# document, whose elements are namespace-prefixed with prefixes the vendor
# picks. Both live in their own translation unit so this links without
# UltraNet or the image stack.
message(STATUS "  Building IODeviceScannerESCLTest...")
add_executable(IODeviceScannerESCLTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceScannerESCLTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerESCLProtocol.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceDnsSd.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
)
target_include_directories(IODeviceScannerESCLTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
    ${TINYXML2_INCLUDE_DIRS}
)
target_link_libraries(IODeviceScannerESCLTest PRIVATE ${TINYXML2_LIBRARIES})
target_link_directories(IODeviceScannerESCLTest PRIVATE ${TINYXML2_LIBRARY_DIRS})
target_compile_features(IODeviceScannerESCLTest PRIVATE cxx_std_20)
set_target_properties(IODeviceScannerESCLTest PROPERTIES
    OUTPUT_NAME "IODeviceScannerESCLTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME IODeviceScannerESCLTest COMMAND IODeviceScannerESCLTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: IODeviceScannerESCLTest")

# ===== DEVICE CERTIFICATE TRUST TEST =====
# Trusting a network scanner's or printer's self-signed certificate on first
# use: the address a key is kept under, the file it is kept in, forgetting
# one. Built without UltraNet - the connection side needs a TLS server.
message(STATUS "  Building IODeviceTlsTrustTest...")
add_executable(IODeviceTlsTrustTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceTlsTrustTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceTlsTrust.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasSettingsFolder.cpp
)
target_include_directories(IODeviceTlsTrustTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODeviceTlsTrustTest PRIVATE cxx_std_20)
set_target_properties(IODeviceTlsTrustTest PROPERTIES
    OUTPUT_NAME "IODeviceTlsTrustTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME IODeviceTlsTrustTest COMMAND IODeviceTlsTrustTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: IODeviceTlsTrustTest")

# ===== IPP DRIVERLESS PRINTING TEST =====
# The IPP encoding, reading a printer's description, a job's attributes, the
# pass-through-or-draw decision and the PWG raster writer - everything the IPP
# printer backend decides without a network, so it runs on every platform in
# the matrix. Links no UltraCanvas: the two sources are pure.
message(STATUS "  Building IODevicePrinterIPPTest...")
add_executable(IODevicePrinterIPPTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODevicePrinterIPPTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterIPPProtocol.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceDnsSd.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterPwgRaster.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterTypes.cpp
)
target_include_directories(IODevicePrinterIPPTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODevicePrinterIPPTest PRIVATE cxx_std_20)
set_target_properties(IODevicePrinterIPPTest PROPERTIES
    OUTPUT_NAME "IODevicePrinterIPPTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME IODevicePrinterIPPTest COMMAND IODevicePrinterIPPTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: IODevicePrinterIPPTest")

# ===== IPP PRINTING, AGAINST A REAL PRINTER =====
# The IPP backend end to end, against CUPS's reference IPP Everywhere printer
# (ippeveprinter), which the test starts itself. Everything the unit test
# above cannot reach: discovery by address, describing the printer, drawing
# and sending PWG raster, passing a PDF through, jobs. Skipped - exit code 77
# - where ippeveprinter is not installed (cups-ipp-utils) or cannot start.
if(TARGET UltraCanvas AND UNIX)
    message(STATUS "  Building IODevicePrinterIPPLiveTest...")
    add_executable(IODevicePrinterIPPLiveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/IODevicePrinterIPPLiveTest.cpp
    )
    target_include_directories(IODevicePrinterIPPLiveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(IODevicePrinterIPPLiveTest PRIVATE cxx_std_20)
    target_link_libraries(IODevicePrinterIPPLiveTest PRIVATE UltraCanvas)
    set_target_properties(IODevicePrinterIPPLiveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME IODevicePrinterIPPLiveTest COMMAND IODevicePrinterIPPLiveTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(IODevicePrinterIPPLiveTest PROPERTIES SKIP_RETURN_CODE 77)
    message(STATUS "    Test registered: IODevicePrinterIPPLiveTest")
endif()

# ===== eSCL SCANNING OVER HTTPS, AGAINST A RUNNING SCANNER =====
# Defined in DeviceTlsTests.cmake, which the top level also includes on its
# own (ULTRACANVAS_BUILD_DEVICE_TLS_TESTS) where BUILD_TESTS is off - the
# macOS and Windows rows.
include(${CMAKE_CURRENT_SOURCE_DIR}/DeviceTlsTests.cmake)

# ===== VECTOR RASTERIZER TEST =====
# UltraCanvasVectorRaster: a vector file's natural size, and rasterizing it
# into a raster layer at a chosen pixel size (the path a bitmap editor takes
# when an SVG is dropped on it).
if(TARGET UltraCanvas)
    message(STATUS "  Building VectorRasterTest...")
    add_executable(VectorRasterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/VectorRasterTest.cpp
    )
    target_include_directories(VectorRasterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(VectorRasterTest PRIVATE cxx_std_20)
    target_link_libraries(VectorRasterTest PRIVATE UltraCanvas)
    target_compile_definitions(VectorRasterTest PRIVATE
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_target_properties(VectorRasterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME VectorRasterTest COMMAND VectorRasterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: VectorRasterTest")
else()
    message(STATUS "  VectorRasterTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR THICKNESS TEST =====
# A toolbar is as thick as the items in it: the height (width, when vertical)
# a host constructs it with is a floor, so buttons are never clipped by a
# number somebody guessed, and a host that wants a taller bar still gets one.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarThicknessTest...")
    add_executable(ToolbarThicknessTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarThicknessTest.cpp
    )
    target_include_directories(ToolbarThicknessTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarThicknessTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarThicknessTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarThicknessTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarThicknessTest COMMAND ToolbarThicknessTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarThicknessTest")
else()
    message(STATUS "  ToolbarThicknessTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR MAGNIFICATION TEST =====
# The items of a dock grow under the pointer (ItemMagnification,
# UltraCanvasToolbar::Magnify): the one pointed at in its place, the others
# pushed out, each standing on the bar's edge, and back at rest afterwards.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarMagnificationTest...")
    add_executable(ToolbarMagnificationTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarMagnificationTest.cpp
    )
    target_include_directories(ToolbarMagnificationTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarMagnificationTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarMagnificationTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarMagnificationTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarMagnificationTest COMMAND ToolbarMagnificationTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarMagnificationTest")
else()
    message(STATUS "  ToolbarMagnificationTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR THEME TEST =====
# A theme change reaches a toolbar's buttons whole: their faces, pressed fills
# and borders, which the toolbar's own styling of them used to leave behind.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarThemeTest...")
    add_executable(ToolbarThemeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarThemeTest.cpp
    )
    target_include_directories(ToolbarThemeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarThemeTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarThemeTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarThemeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarThemeTest COMMAND ToolbarThemeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarThemeTest")
else()
    message(STATUS "  ToolbarThemeTest skipped (UltraCanvas target not present)")
endif()

# ===== APP LOOK CHOICE TEST =====
# An application's own look: SetAppLook over the host (Appearance.<App>.conf,
# the theme and the handlers following at once) and the controls for it - the
# dropdown, the segmented control, the menu's radio items. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building AppLookChoiceTest...")
    add_executable(AppLookChoiceTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AppLookChoiceTest.cpp
    )
    target_include_directories(AppLookChoiceTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AppLookChoiceTest PRIVATE cxx_std_20)
    target_link_libraries(AppLookChoiceTest PRIVATE UltraCanvas)
    set_target_properties(AppLookChoiceTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AppLookChoiceTest COMMAND AppLookChoiceTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AppLookChoiceTest")
else()
    message(STATUS "  AppLookChoiceTest skipped (UltraCanvas target not present)")
endif()

# ===== TAB DESIGN TEST =====
# The looks of UltraCanvasTabDesign.h: the open tab stands out in each of them
# in the light, dark and high contrast themes, nothing of the design before
# stays on the strip, and the gallery of examples a settings page picks one
# from. Skips without DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TabDesignTest...")
    add_executable(TabDesignTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TabDesignTest.cpp
    )
    target_include_directories(TabDesignTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TabDesignTest PRIVATE cxx_std_20)
    target_link_libraries(TabDesignTest PRIVATE UltraCanvas)
    set_target_properties(TabDesignTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TabDesignTest COMMAND TabDesignTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TabDesignTest")
else()
    message(STATUS "  TabDesignTest skipped (UltraCanvas target not present)")
endif()

# ===== SCRIPT WINDOW TEST =====
# The Script Editor any application opens (UltraCanvasScriptWindow): a script
# that ends at once and one that goes on, Stop, files, the draft. Runs under
# Xvfb, skips without a display.
if(TARGET UltraCanvas AND NOT EMSCRIPTEN)
    message(STATUS "  Building ScriptWindowTest...")
    add_executable(ScriptWindowTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ScriptWindowTest.cpp
    )
    target_include_directories(ScriptWindowTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScriptWindowTest PRIVATE cxx_std_20)
    target_link_libraries(ScriptWindowTest PRIVATE UltraCanvas)
    set_target_properties(ScriptWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScriptWindowTest COMMAND ScriptWindowTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScriptWindowTest")
else()
    message(STATUS "  ScriptWindowTest skipped (UltraCanvas target not present)")
endif()

# ===== GO TO LINE DIALOG TEST =====
# What the Go to Line field reads: a line, or line:column.
if(TARGET UltraCanvas)
    message(STATUS "  Building GoToLineDialogTest...")
    add_executable(GoToLineDialogTest
        ${CMAKE_CURRENT_SOURCE_DIR}/GoToLineDialogTest.cpp
    )
    target_include_directories(GoToLineDialogTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(GoToLineDialogTest PRIVATE cxx_std_20)
    target_link_libraries(GoToLineDialogTest PRIVATE UltraCanvas)
    set_target_properties(GoToLineDialogTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME GoToLineDialogTest COMMAND GoToLineDialogTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: GoToLineDialogTest")
else()
    message(STATUS "  GoToLineDialogTest skipped (UltraCanvas target not present)")
endif()

# ===== TEXT AREA SYNTAX COLOURS TEST =====
# Every syntax colour of the text area's light and dark presets reads on its
# ground, also after a switch from one to the other.
if(TARGET UltraCanvas)
    message(STATUS "  Building TextAreaSyntaxColoursTest...")
    add_executable(TextAreaSyntaxColoursTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TextAreaSyntaxColoursTest.cpp
    )
    target_include_directories(TextAreaSyntaxColoursTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TextAreaSyntaxColoursTest PRIVATE cxx_std_20)
    target_link_libraries(TextAreaSyntaxColoursTest PRIVATE UltraCanvas)
    set_target_properties(TextAreaSyntaxColoursTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TextAreaSyntaxColoursTest COMMAND TextAreaSyntaxColoursTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TextAreaSyntaxColoursTest")
else()
    message(STATUS "  TextAreaSyntaxColoursTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR ITEM REORDER TEST =====
# EnableItemReordering: an item dragged past its neighbours takes their place
# and the drop says where it ended up - including when two drag steps fall
# inside one frame, where the move used to be undone by the hit test reading
# bounds the layout had not caught up with. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarItemReorderTest...")
    add_executable(ToolbarItemReorderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarItemReorderTest.cpp
    )
    target_include_directories(ToolbarItemReorderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarItemReorderTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarItemReorderTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarItemReorderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarItemReorderTest COMMAND ToolbarItemReorderTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarItemReorderTest")
else()
    message(STATUS "  ToolbarItemReorderTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR OVERFLOW MENU TEST =====
# groupSpacing is the gap across a separator, and ToolbarOverflowMode::Menu
# takes what does not fit off the end of the bar into a chevron's menu.
# Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarOverflowMenuTest...")
    add_executable(ToolbarOverflowMenuTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarOverflowMenuTest.cpp
    )
    target_include_directories(ToolbarOverflowMenuTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarOverflowMenuTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarOverflowMenuTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarOverflowMenuTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarOverflowMenuTest COMMAND ToolbarOverflowMenuTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarOverflowMenuTest")
else()
    message(STATUS "  ToolbarOverflowMenuTest skipped (UltraCanvas target not present)")
endif()

# ===== TOOLBAR LAYOUT TEST =====
# A toolbar built from groups of command ids (MaterializeToolbar), its state
# read from the commands, and the user's arrangement kept across releases.
# Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ToolbarLayoutTest...")
    add_executable(ToolbarLayoutTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ToolbarLayoutTest.cpp
    )
    target_include_directories(ToolbarLayoutTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ToolbarLayoutTest PRIVATE cxx_std_20)
    target_link_libraries(ToolbarLayoutTest PRIVATE UltraCanvas)
    set_target_properties(ToolbarLayoutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ToolbarLayoutTest COMMAND ToolbarLayoutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ToolbarLayoutTest")
else()
    message(STATUS "  ToolbarLayoutTest skipped (UltraCanvas target not present)")
endif()

# ===== COMMAND CONFIG WIDGET TEST =====
# One editor for a program's menus and toolbars: the tree, the toolbar and menu
# edits, the preview, Apply and Reset. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building CommandConfigWidgetTest...")
    add_executable(CommandConfigWidgetTest
        ${CMAKE_CURRENT_SOURCE_DIR}/CommandConfigWidgetTest.cpp
    )
    target_include_directories(CommandConfigWidgetTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(CommandConfigWidgetTest PRIVATE cxx_std_20)
    target_link_libraries(CommandConfigWidgetTest PRIVATE UltraCanvas)
    set_target_properties(CommandConfigWidgetTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME CommandConfigWidgetTest COMMAND CommandConfigWidgetTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: CommandConfigWidgetTest")
else()
    message(STATUS "  CommandConfigWidgetTest skipped (UltraCanvas target not present)")
endif()

# ===== LOCALISATION EDITOR TEST =====
# The localisation editor's workspace (rows, edits, the four merge
# operations, undo, the two save paths, export) and the element over it on
# a locale tree under the temp folder. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building LocalisationEditorTest...")
    add_executable(LocalisationEditorTest
        ${CMAKE_CURRENT_SOURCE_DIR}/LocalisationEditorTest.cpp
    )
    target_include_directories(LocalisationEditorTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(LocalisationEditorTest PRIVATE cxx_std_20)
    target_link_libraries(LocalisationEditorTest PRIVATE UltraCanvas)
    set_target_properties(LocalisationEditorTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME LocalisationEditorTest COMMAND LocalisationEditorTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: LocalisationEditorTest")
else()
    message(STATUS "  LocalisationEditorTest skipped (UltraCanvas target not present)")
endif()

# ===== MENU LAYOUT MERGE TEST =====
# A menu layout the user arranged, brought forward to a newer program's
# defaults: new commands at their place, removed ones still removed. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building MenuLayoutMergeTest...")
    add_executable(MenuLayoutMergeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MenuLayoutMergeTest.cpp
    )
    target_include_directories(MenuLayoutMergeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MenuLayoutMergeTest PRIVATE cxx_std_20)
    target_link_libraries(MenuLayoutMergeTest PRIVATE UltraCanvas)
    set_target_properties(MenuLayoutMergeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MenuLayoutMergeTest COMMAND MenuLayoutMergeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MenuLayoutMergeTest")
else()
    message(STATUS "  MenuLayoutMergeTest skipped (UltraCanvas target not present)")
endif()

# ===== CSS LAYOUT FORM GRID TEST =====
# The two-column [auto, 1fr] form grid every dialog is built from: captions
# share a column, controls line up under each other, a full-width row does not
# drag the caption column out with it, and a hidden row leaves the grid.
message(STATUS "  Building CSSLayoutFormGridTest...")
add_executable(CSSLayoutFormGridTest
    ${CMAKE_CURRENT_SOURCE_DIR}/CSSLayoutFormGridTest.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Element.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/FlexLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/GridLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/TableLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/AbsoluteLayout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Dimension.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/Layout.cpp
    ${ULTRACANVAS_CORE_DIR}/CSSLayout/LayoutUtils.cpp
)
target_include_directories(CSSLayoutFormGridTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(CSSLayoutFormGridTest PRIVATE cxx_std_20)
set_target_properties(CSSLayoutFormGridTest PROPERTIES
    OUTPUT_NAME "CSSLayoutFormGridTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME CSSLayoutFormGridTest
    COMMAND CSSLayoutFormGridTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: CSSLayoutFormGridTest")

# ===== IODEVICEMANAGER FOUNDATION TEST =====
# The device lifecycle and the registry's merge semantics, driven by a fake
# backend so the test needs no scanner, camera or printer attached. Links the
# IODeviceManager core sources directly rather than the UltraCanvas library:
# the foundation layer depends on nothing but the standard library, so this
# test builds and runs on a machine with none of the rendering dependencies
# installed.
message(STATUS "  Building IODeviceManagerTest...")
add_executable(IODeviceManagerTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceManagerTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceManager.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceBackends.cpp
    # Backends.cpp names every backend this build compiles in, so anything
    # linking it needs them too. The camera backend is __linux__-guarded and
    # so is an empty translation unit on the other platforms.
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceCamera.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCamera.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCameraTypes.cpp
    # The SANE backend is guarded on ULTRACANVAS_HAS_SANE as well as the
    # platform, and this test does not define it, so the file compiles to
    # nothing here and no scanner backend is registered.
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScanner.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
    # The test defines no ULTRACANVAS_HAS_UDEV, so this supplies the null
    # watcher and the test substitutes its own through SetDeviceWatcher().
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceWatcherFallback.cpp
)
target_include_directories(IODeviceManagerTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODeviceManagerTest PRIVATE cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(IODeviceManagerTest PRIVATE Threads::Threads)
set_target_properties(IODeviceManagerTest PROPERTIES
    OUTPUT_NAME "IODeviceManagerTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME IODeviceManagerTest
    COMMAND IODeviceManagerTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: IODeviceManagerTest")

# DeviceExplorer's model (Apps/DeviceExplorer/ui/DeviceExplorerModel.cpp):
# grouping, filter and property sections over fake devices registered with
# the manager. Needs no UI library, so it builds with the same sources as
# IODeviceManagerTest plus the model; the order of names is UltraLocalisation's.
message(STATUS "  Building DeviceExplorerModelTest...")
add_executable(DeviceExplorerModelTest
    ${CMAKE_CURRENT_SOURCE_DIR}/DeviceExplorerModelTest.cpp
    ${ULTRACANVAS_ROOT}/Apps/DeviceExplorer/ui/DeviceExplorerModel.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceManager.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceBackends.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceCamera.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCamera.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCameraTypes.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScanner.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceWatcherFallback.cpp
)
target_include_directories(DeviceExplorerModelTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
    ${ULTRACANVAS_ROOT}/Apps/DeviceExplorer/ui
)
target_compile_features(DeviceExplorerModelTest PRIVATE cxx_std_20)
target_link_libraries(DeviceExplorerModelTest PRIVATE Threads::Threads UltraLocalisation)
set_target_properties(DeviceExplorerModelTest PROPERTIES
    OUTPUT_NAME "DeviceExplorerModelTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME DeviceExplorerModelTest
    COMMAND DeviceExplorerModelTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: DeviceExplorerModelTest")

# ===== IODEVICEMANAGER PRINTER TEST =====
# Renderer selection and the option resolver, driven by a fake transport and a
# fake raw-emitting renderer. That fake stands in for GutenPrint, so the seam
# the renderer/transport split turns on is asserted here without libgutenprint
# or a printer being present. Links the platform-neutral printer sources only.
message(STATUS "  Building IODevicePrinterTest...")
add_executable(IODevicePrinterTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODevicePrinterTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinter.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterTypes.cpp
    # Page layout for the drawing-session path (the Windows GDI renderer).
    # Platform-neutral by construction - the device is reached only through
    # IPrintPageTarget - so the fitting, wrapping and pagination assertions
    # run on every platform in the matrix, not just the one that needs them.
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterPage.cpp
    # Matching a dialog's printer name to a device, and turning a dialog
    # answer into a job. Its submitting half lives in a separate file so this
    # one names no dialog and no registry, and links here without either.
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrintDialog.cpp
    # Finding GutenPrint's tools and matching a printer to one of its models.
    # The renderer that uses them rasterises pages and needs the imaging
    # stack; this half is string work and links here without it.
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterGutenPrintModels.cpp
    # The CUPS raster writer GutenPrint's filter reads: pure byte layout.
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevicePrinterRaster.cpp
    # Finding the tools asks the filesystem whether they are there, through
    # PathFromUtf8 - which exists so that a path a user's own files live under
    # opens on Windows too, whatever the active code page.
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasUtils.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasLaunchScreen.cpp
    ${ULTRACANVAS_CORE_DIR}/UltraCanvasTextUtils.cpp
)
target_include_directories(IODevicePrinterTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODevicePrinterTest PRIVATE cxx_std_20)
set_target_properties(IODevicePrinterTest PROPERTIES
    OUTPUT_NAME "IODevicePrinterTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME IODevicePrinterTest
    COMMAND IODevicePrinterTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: IODevicePrinterTest")

# ===== IODEVICEMANAGER CAMERA TEST =====
# Configuration validation, the streaming state machine and control clamping,
# driven by a fake camera so it needs no /dev/video*. The streaming assertions
# are the point: no frame may reach a callback after StopStream() returns.
message(STATUS "  Building IODeviceCameraTest...")
add_executable(IODeviceCameraTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceCameraTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCamera.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCameraTypes.cpp
)
target_include_directories(IODeviceCameraTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODeviceCameraTest PRIVATE cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(IODeviceCameraTest PRIVATE Threads::Threads)
set_target_properties(IODeviceCameraTest PROPERTIES
    OUTPUT_NAME "IODeviceCameraTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME IODeviceCameraTest
    COMMAND IODeviceCameraTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: IODeviceCameraTest")

# ===== IODEVICEMANAGER SCANNER TEST =====
# Configuration resolution and the page loop, driven by a fake scanner so it
# runs with no scanner attached. The page loop is the point: an empty feeder
# ends a run normally rather than discarding the pages already scanned.
message(STATUS "  Building IODeviceScannerTest...")
add_executable(IODeviceScannerTest
    ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceScannerTest.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScanner.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
    ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
)
target_include_directories(IODeviceScannerTest PRIVATE
    ${ULTRACANVAS_INCLUDE_DIR}
    ${ULTRACANVAS_CORE_DIR}
)
target_compile_features(IODeviceScannerTest PRIVATE cxx_std_20)
set_target_properties(IODeviceScannerTest PROPERTIES
    OUTPUT_NAME "IODeviceScannerTest"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(
    NAME IODeviceScannerTest
    COMMAND IODeviceScannerTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
message(STATUS "    Test registered: IODeviceScannerTest")

# The SANE backend against a libsane defined in the test itself: a duplex
# scanner whose driver has its own mode names, refuses others and drops the
# back of a sheet when it is cancelled. Needs SANE's headers, not its library,
# which it deliberately does not link.
find_path(UC_SANE_TEST_INCLUDE_DIR sane/sane.h)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND UC_SANE_TEST_INCLUDE_DIR)
    message(STATUS "  Building IODeviceScannerSaneTest...")
    add_executable(IODeviceScannerSaneTest
        ${CMAKE_CURRENT_SOURCE_DIR}/IODeviceScannerSaneTest.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODevice.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceManager.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceBackends.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceCamera.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCamera.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceCameraTypes.cpp
        ${ULTRACANVAS_ROOT}/UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScanner.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
        ${ULTRACANVAS_CORE_DIR}/IODeviceManager/UltraCanvasIODeviceWatcherFallback.cpp
    )
    target_include_directories(IODeviceScannerSaneTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_CORE_DIR}
        ${UC_SANE_TEST_INCLUDE_DIR}
    )
    target_compile_definitions(IODeviceScannerSaneTest PRIVATE ULTRACANVAS_HAS_SANE)
    target_compile_features(IODeviceScannerSaneTest PRIVATE cxx_std_20)
    target_link_libraries(IODeviceScannerSaneTest PRIVATE Threads::Threads)
    set_target_properties(IODeviceScannerSaneTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(
        NAME IODeviceScannerSaneTest
        COMMAND IODeviceScannerSaneTest
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    message(STATUS "    Test registered: IODeviceScannerSaneTest")
endif()
message(STATUS "")

# ===== IMAGE CACHE ACCOUNTING TEST =====
# UCCache's running byte total (UltraCanvasUtils.h). A total that drifts does
# not merely mis-report: it is unsigned, so subtracting more than was added
# wraps it, every later insert finds itself over budget, and the cache empties
# itself to make room for one entry. Header-only, so it links nothing.
message(STATUS "  Building ImageCacheAccountingTest...")
add_executable(ImageCacheAccountingTest
    ${CMAKE_CURRENT_SOURCE_DIR}/ImageCacheAccountingTest.cpp
)
target_include_directories(ImageCacheAccountingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(ImageCacheAccountingTest PRIVATE cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(ImageCacheAccountingTest PRIVATE Threads::Threads)
set_target_properties(ImageCacheAccountingTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME ImageCacheAccountingTest COMMAND ImageCacheAccountingTest
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
message(STATUS "    Test registered: ImageCacheAccountingTest")

message(STATUS "")

# ===== THUMBNAIL DISK CACHE TEST =====
# Thumbnails kept between runs, and the retention that keeps that directory
# from growing for the life of the account: a stored thumbnail comes back, one
# whose source changed does not, serving a file stamps it, and a file not
# served for two weeks is swept. Plain std::filesystem - the test points the
# cache at a temporary directory, never the user's own.
if(TARGET UltraCanvas)
    message(STATUS "  Building ThumbnailDiskCacheTest...")
    add_executable(ThumbnailDiskCacheTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ThumbnailDiskCacheTest.cpp
    )
    target_include_directories(ThumbnailDiskCacheTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ThumbnailDiskCacheTest PRIVATE cxx_std_20)
    target_link_libraries(ThumbnailDiskCacheTest PRIVATE UltraCanvas)
    set_target_properties(ThumbnailDiskCacheTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ThumbnailDiskCacheTest COMMAND ThumbnailDiskCacheTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ThumbnailDiskCacheTest")
else()
    message(STATUS "  ThumbnailDiskCacheTest skipped (UltraCanvas target not present)")
endif()

message(STATUS "")

# ===== DEMO SCROLLING TEXT TEST =====
# The demo's scrolling text block (Apps/DemoApp/UltraCanvasDemoScrollText.h),
# which the 3D Graphics pages fill with text of an unpredictable length: the
# label is measured against the whole text, the container shows its vertical
# scrollbar only when the text overflows, and either way the first line is at
# the top of the box rather than centred out of view.
if(TARGET UltraCanvas)
    message(STATUS "  Building DemoScrollTextTest...")
    add_executable(DemoScrollTextTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DemoScrollTextTest.cpp
    )
    target_include_directories(DemoScrollTextTest PRIVATE
        ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/DemoApp
    )
    target_compile_features(DemoScrollTextTest PRIVATE cxx_std_20)
    target_link_libraries(DemoScrollTextTest PRIVATE UltraCanvas)
    set_target_properties(DemoScrollTextTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DemoScrollTextTest COMMAND DemoScrollTextTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DemoScrollTextTest")
else()
    message(STATUS "  DemoScrollTextTest skipped (UltraCanvas target not present)")
endif()

# ===== ScrollContainerGutterTest =====
# A scrolling container lays its children out clear of its vertical
# scrollbar instead of under it. Headless.
if(TARGET UltraCanvas)
    add_executable(ScrollContainerGutterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ScrollContainerGutterTest.cpp
    )
    target_include_directories(ScrollContainerGutterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScrollContainerGutterTest PRIVATE cxx_std_20)
    target_link_libraries(ScrollContainerGutterTest PRIVATE UltraCanvas)
    set_target_properties(ScrollContainerGutterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScrollContainerGutterTest COMMAND ScrollContainerGutterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScrollContainerGutterTest")
endif()

# ===== ScrollKeepsPositionOnResizeTest =====
# A scroll view keeps its position across a resize inside a split pane and a
# tabbed container (they used to run a throwaway block layout first).
if(TARGET UltraCanvas)
    message(STATUS "  Building ScrollKeepsPositionOnResizeTest...")
    add_executable(ScrollKeepsPositionOnResizeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ScrollKeepsPositionOnResizeTest.cpp
    )
    target_include_directories(ScrollKeepsPositionOnResizeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ScrollKeepsPositionOnResizeTest PRIVATE cxx_std_20)
    target_link_libraries(ScrollKeepsPositionOnResizeTest PRIVATE UltraCanvas)
    set_target_properties(ScrollKeepsPositionOnResizeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ScrollKeepsPositionOnResizeTest COMMAND ScrollKeepsPositionOnResizeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ScrollKeepsPositionOnResizeTest")
else()
    message(STATUS "  ScrollKeepsPositionOnResizeTest skipped (UltraCanvas target not present)")
endif()

# ===== AUDIO STREAMING TEST =====
# The live-audio building blocks (frame ring, packetiser) are header-only and
# backend-free, so the test links nothing and needs no sound device.
message(STATUS "  Building AudioStreamingTest...")
add_executable(AudioStreamingTest
    ${CMAKE_CURRENT_SOURCE_DIR}/AudioStreamingTest.cpp
)
target_include_directories(AudioStreamingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(AudioStreamingTest PRIVATE cxx_std_20)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(AudioStreamingTest PRIVATE -Wall -Wextra -Wpedantic)
endif()
find_package(Threads REQUIRED)
target_link_libraries(AudioStreamingTest PRIVATE Threads::Threads)
set_target_properties(AudioStreamingTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME AudioStreamingTest COMMAND AudioStreamingTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# ===== AUDIO RECORDER START TEST =====
# The recorder against a device that delivers before its Start has returned.
# The recorder's own sources with the test's backend: no UltraCanvas library
# (whose backend they would find) and no sound device.
message(STATUS "  Building AudioRecorderStartTest...")
add_executable(AudioRecorderStartTest
    ${CMAKE_CURRENT_SOURCE_DIR}/AudioRecorderStartTest.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasAudioRecorder.cpp
    ${ULTRACANVAS_ROOT}/UltraCanvas/core/UltraCanvasAudioDevices.cpp
)
target_include_directories(AudioRecorderStartTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
target_compile_features(AudioRecorderStartTest PRIVATE cxx_std_20)
target_link_libraries(AudioRecorderStartTest PRIVATE Threads::Threads)
set_target_properties(AudioRecorderStartTest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
add_test(NAME AudioRecorderStartTest COMMAND AudioRecorderStartTest
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# ===== AUDIO STREAM DECODER TEST =====
# MP3 decoded as it comes in (UCAudioStreamDecoder), as an internet radio
# needs it. The audio backend is used, but no sound device is opened.
if(TARGET UltraCanvas)
    message(STATUS "  Building AudioStreamDecoderTest...")
    add_executable(AudioStreamDecoderTest
        ${CMAKE_CURRENT_SOURCE_DIR}/AudioStreamDecoderTest.cpp
    )
    target_link_libraries(AudioStreamDecoderTest PRIVATE UltraCanvas)
    target_compile_features(AudioStreamDecoderTest PRIVATE cxx_std_20)
    set_target_properties(AudioStreamDecoderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AudioStreamDecoderTest COMMAND AudioStreamDecoderTest
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
endif()

# ===== MEDIA VIEWER TOOLS TEST =====
# The viewer's second toolbar row offers only what the shown file takes: no
# colour sliders or Curves for a drawing, a document, a 3D model, video or
# audio, and a photo's adjustments never tint the drawing browsed to next.
# Headless - the viewer and its toolbars are built without a window.
# Uses UltraCanvasMediaViewer's classes: only with MediaViewer compiled into
# the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerToolsTest...")
    add_executable(MediaViewerToolsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerToolsTest.cpp
    )
    target_include_directories(MediaViewerToolsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerToolsTest PRIVATE cxx_std_20)
    target_compile_definitions(MediaViewerToolsTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media"
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(MediaViewerToolsTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerToolsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerToolsTest COMMAND MediaViewerToolsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerToolsTest")
else()
    message(STATUS "  MediaViewerToolsTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== PDF VIEW WHEEL ZOOM TEST =====
# The wheel over a PDF page: Ctrl+wheel zooms whatever the plain wheel does,
# Shift+wheel scrolls where the plain wheel zooms, a touchpad's stream of
# wheel events zooms by a third of a notch each (UltraCanvasWheelZoomStep),
# steps between two frames add up, and the media viewer's ZoomIn / ZoomOut /
# ZoomToFit reach the PDF view. Headless; without the PDF plug-in only the
# step weighting is checked.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building PDFViewWheelZoomTest...")
    add_executable(PDFViewWheelZoomTest
        ${CMAKE_CURRENT_SOURCE_DIR}/PDFViewWheelZoomTest.cpp
    )
    target_include_directories(PDFViewWheelZoomTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(PDFViewWheelZoomTest PRIVATE cxx_std_20)
    target_compile_definitions(PDFViewWheelZoomTest PRIVATE
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(PDFViewWheelZoomTest PRIVATE UltraCanvas)
    set_target_properties(PDFViewWheelZoomTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME PDFViewWheelZoomTest COMMAND PDFViewWheelZoomTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: PDFViewWheelZoomTest")
else()
    message(STATUS "  PDFViewWheelZoomTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== MEDIA VIEWER AUTO-REPLAY TEST =====
# Auto-replay: a finished entry moves the list on and the list starts again at
# the front; off, the slideshow stops on the last entry. Headless.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerAutoReplayTest...")
    add_executable(MediaViewerAutoReplayTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerAutoReplayTest.cpp
    )
    target_include_directories(MediaViewerAutoReplayTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerAutoReplayTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerAutoReplayTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerAutoReplayTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerAutoReplayTest COMMAND MediaViewerAutoReplayTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerAutoReplayTest")
else()
    message(STATUS "  MediaViewerAutoReplayTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== MEDIA VIEWER FULL SCREEN TEST =====
# Full screen (SetFullScreen, F11, Escape) puts the bars aside and back, the
# Escape's release is swallowed, and the slideshow button says pause while it
# plays.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerFullScreenTest...")
    add_executable(MediaViewerFullScreenTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerFullScreenTest.cpp
    )
    target_include_directories(MediaViewerFullScreenTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerFullScreenTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerFullScreenTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerFullScreenTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerFullScreenTest COMMAND MediaViewerFullScreenTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerFullScreenTest")
else()
    message(STATUS "  MediaViewerFullScreenTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== MEDIA VIEWER DETAILS FACTS TEST =====
# The Details panel says only what is true of the file: an SVG by its own size,
# view box and markup metadata (not the rendering's channels and 72 dpi), a GIF
# as indexed with its transparency, no Metadata section for a file without any.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerDetailsFactsTest...")
    add_executable(MediaViewerDetailsFactsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerDetailsFactsTest.cpp
    )
    target_include_directories(MediaViewerDetailsFactsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerDetailsFactsTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerDetailsFactsTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerDetailsFactsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerDetailsFactsTest COMMAND MediaViewerDetailsFactsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerDetailsFactsTest")
else()
    message(STATUS "  MediaViewerDetailsFactsTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== AUDIOFX BRIDGE TEST =====
# UltraCanvasAudioFXBridge: UCAudio to an AudioFX buffer and back in every
# sample type, a WAV written and read under a Thai-and-emoji name, and the
# envelope handed to the waveform element. (The effects themselves are
# AudioFXTests, in the top-level CMakeLists.txt.)
if(TARGET UltraCanvas)
    message(STATUS "  Building AudioFXBridgeTest...")
    add_executable(AudioFXBridgeTest ${CMAKE_CURRENT_SOURCE_DIR}/AudioFXBridgeTest.cpp)
    target_include_directories(AudioFXBridgeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AudioFXBridgeTest PRIVATE cxx_std_20)
    target_link_libraries(AudioFXBridgeTest PRIVATE UltraCanvas)
    set_target_properties(AudioFXBridgeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AudioFXBridgeTest COMMAND AudioFXBridgeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AudioFXBridgeTest")
else()
    message(STATUS "  AudioFXBridgeTest skipped (UltraCanvas target not present)")
endif()

# ===== AUDIO FILE INFO TEST =====
# ReadAudioFileInfo: a sound file's facts and tags from its headers - MP3
# (ID3v2 / v1, Xing / LAME), FLAC, Ogg Opus / Vorbis, WAVE, AIFF, M4A, ADTS -
# each written byte by byte, so no encoder is needed.
if(TARGET UltraCanvas)
    message(STATUS "  Building AudioFileInfoTest...")
    add_executable(AudioFileInfoTest ${CMAKE_CURRENT_SOURCE_DIR}/AudioFileInfoTest.cpp)
    target_include_directories(AudioFileInfoTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(AudioFileInfoTest PRIVATE cxx_std_20)
    target_link_libraries(AudioFileInfoTest PRIVATE UltraCanvas)
    set_target_properties(AudioFileInfoTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME AudioFileInfoTest COMMAND AudioFileInfoTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: AudioFileInfoTest")
else()
    message(STATUS "  AudioFileInfoTest skipped (UltraCanvas target not present)")
endif()

# MediaViewerDetailsPanelTest - the Details panel is a group box (the title as
# its caption, a close button), a GIF's colour table is shown as swatches, and
# a Markdown table's header fill meets its one-pixel grid. Headless.
# Uses UltraCanvasMediaViewer's classes: only with MediaViewer compiled into
# the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerDetailsPanelTest...")
    add_executable(MediaViewerDetailsPanelTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerDetailsPanelTest.cpp
    )
    target_include_directories(MediaViewerDetailsPanelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerDetailsPanelTest PRIVATE cxx_std_20)
    target_compile_definitions(MediaViewerDetailsPanelTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(MediaViewerDetailsPanelTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerDetailsPanelTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerDetailsPanelTest COMMAND MediaViewerDetailsPanelTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerDetailsPanelTest")
else()
    message(STATUS "  MediaViewerDetailsPanelTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# MediaViewerLoadingTest - OpenFileWhenShown: a loading ring and the file's
# name (never "No media") until a frame is drawn, then the file opens. Xvfb.
# Uses UltraCanvasMediaViewer's classes: only with MediaViewer compiled into
# the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerLoadingTest...")
    add_executable(MediaViewerLoadingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerLoadingTest.cpp
    )
    target_include_directories(MediaViewerLoadingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerLoadingTest PRIVATE cxx_std_20)
    target_compile_definitions(MediaViewerLoadingTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(MediaViewerLoadingTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerLoadingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerLoadingTest COMMAND MediaViewerLoadingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerLoadingTest")
else()
    message(STATUS "  MediaViewerLoadingTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# Swiping to the next photo, and a list whose files are fetched when reached.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerSwipeTest...")
    add_executable(MediaViewerSwipeTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerSwipeTest.cpp
    )
    target_include_directories(MediaViewerSwipeTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerSwipeTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerSwipeTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerSwipeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerSwipeTest COMMAND MediaViewerSwipeTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerSwipeTest")
else()
    message(STATUS "  MediaViewerSwipeTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# A video's end: the viewer moves on to the next clip on the UI thread.
if(TARGET UltraCanvas AND ULTRACANVAS_ENABLE_VIDEO AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerVideoEndTest...")
    add_executable(MediaViewerVideoEndTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerVideoEndTest.cpp
    )
    target_include_directories(MediaViewerVideoEndTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerVideoEndTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerVideoEndTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerVideoEndTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerVideoEndTest COMMAND MediaViewerVideoEndTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerVideoEndTest")
else()
    message(STATUS "  MediaViewerVideoEndTest skipped (UltraCanvas target not present, no video, or MediaViewer not compiled in)")
endif()

# The viewer's layout for a phone: Back, the caption, the menu, a tap that hides them.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerPhoneLayoutTest...")
    add_executable(MediaViewerPhoneLayoutTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerPhoneLayoutTest.cpp
    )
    target_include_directories(MediaViewerPhoneLayoutTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerPhoneLayoutTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerPhoneLayoutTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerPhoneLayoutTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerPhoneLayoutTest COMMAND MediaViewerPhoneLayoutTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerPhoneLayoutTest")
else()
    message(STATUS "  MediaViewerPhoneLayoutTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# The path bar's right-click menu: Open folder, in the file manager.
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerPathMenuTest...")
    add_executable(MediaViewerPathMenuTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerPathMenuTest.cpp
    )
    target_include_directories(MediaViewerPathMenuTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerPathMenuTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerPathMenuTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerPathMenuTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerPathMenuTest COMMAND MediaViewerPathMenuTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerPathMenuTest")
else()
    message(STATUS "  MediaViewerPathMenuTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# MediaViewerWordDocumentTest - a .odt / .docx / .doc opens in the document
# view as its pages; a password-protected .odt waits for Unlock. Xvfb. Uses
# UltraCanvasMediaViewer's classes: only with MediaViewer compiled into the
# core (ULTRACANVAS_WIDGETS).
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerWordDocumentTest...")
    add_executable(MediaViewerWordDocumentTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerWordDocumentTest.cpp
    )
    target_include_directories(MediaViewerWordDocumentTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerWordDocumentTest PRIVATE cxx_std_20)
    target_compile_definitions(MediaViewerWordDocumentTest PRIVATE
        WORDVIEW_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(MediaViewerWordDocumentTest PRIVATE UltraCanvas)
    set_target_properties(MediaViewerWordDocumentTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME MediaViewerWordDocumentTest COMMAND MediaViewerWordDocumentTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: MediaViewerWordDocumentTest")
else()
    message(STATUS "  MediaViewerWordDocumentTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# OutlookMessageTest - the Outlook .msg reader (UltraCanvasOutlookMessage.h):
# messages built with UCCompoundFileWriter as Outlook lays them out, the
# compressed RTF body and the HTML it encapsulates, attachments; the compound
# file's paths below the root; DecodeWindowsCodePage. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building OutlookMessageTest...")
    add_executable(OutlookMessageTest ${CMAKE_CURRENT_SOURCE_DIR}/OutlookMessageTest.cpp)
    target_include_directories(OutlookMessageTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OutlookMessageTest PRIVATE cxx_std_20)
    target_link_libraries(OutlookMessageTest PRIVATE UltraCanvas)
    set_target_properties(OutlookMessageTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME OutlookMessageTest COMMAND OutlookMessageTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: OutlookMessageTest")
endif()

# ===== ULTRAVIEWER SETTINGS TEST =====
# UltraViewer's settings file (Apps/UltraViewer/UltraViewerSettings.h,
# header-only): the minutes before Unlock's passwords are forgotten - the
# default, never, and hand-edited values. Works in a temporary folder.
if(TARGET UltraCanvas)
    message(STATUS "  Building UltraViewerSettingsTest...")
    add_executable(UltraViewerSettingsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraViewerSettingsTest.cpp
    )
    target_include_directories(UltraViewerSettingsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR}
        ${ULTRACANVAS_ROOT}/Apps/UltraViewer)
    target_compile_features(UltraViewerSettingsTest PRIVATE cxx_std_20)
    target_link_libraries(UltraViewerSettingsTest PRIVATE UltraCanvas)
    set_target_properties(UltraViewerSettingsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraViewerSettingsTest COMMAND UltraViewerSettingsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraViewerSettingsTest")
else()
    message(STATUS "  UltraViewerSettingsTest skipped (UltraCanvas target not present)")
endif()

# ===== SESSION LOCK TEST =====
# Session-lock listeners hear a lock and an unlock once each; on Linux the
# D-Bus backend turns a screensaver's ActiveChanged into those calls. That
# half needs a display and a session bus, so CTest gives it a bus of its own
# through dbus-run-session where one is installed; it skips without either.
if(TARGET UltraCanvas)
    message(STATUS "  Building SessionLockTest...")
    add_executable(SessionLockTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SessionLockTest.cpp
    )
    target_include_directories(SessionLockTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SessionLockTest PRIVATE cxx_std_20)
    target_link_libraries(SessionLockTest PRIVATE UltraCanvas)
    set_target_properties(SessionLockTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    find_program(ULTRACANVAS_DBUS_RUN_SESSION dbus-run-session)
    if(ULTRACANVAS_DBUS_RUN_SESSION AND UNIX AND NOT APPLE)
        add_test(NAME SessionLockTest
                 COMMAND ${ULTRACANVAS_DBUS_RUN_SESSION} -- $<TARGET_FILE:SessionLockTest>
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    else()
        add_test(NAME SessionLockTest COMMAND SessionLockTest
                 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endif()
    message(STATUS "    Test registered: SessionLockTest")
else()
    message(STATUS "  SessionLockTest skipped (UltraCanvas target not present)")
endif()

# ===== MEDIA VIEWER SAVE TEST =====
# Save image as at another size and with the type's save settings: a bitmap
# resized, an SVG drawn again at the size chosen (sharp), the stored JPEG
# quality applied; a recording in another audio type; a video in another
# type (ConvertVideoFile: a test converter, and VideoFX's where it is built).
# Headless; the settings go to a scratch folder.
# Uses UltraCanvasMediaViewer's classes: only with MediaViewer compiled into
# the core (ULTRACANVAS_WIDGETS).
get_property(uc_widgets_in GLOBAL PROPERTY ULTRACANVAS_WIDGETS_COMPILED_IN)
if(TARGET UltraCanvas AND "MediaViewer" IN_LIST uc_widgets_in)
    message(STATUS "  Building MediaViewerSaveTest...")
    add_executable(MediaViewerSaveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/MediaViewerSaveTest.cpp
    )
    target_include_directories(MediaViewerSaveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(MediaViewerSaveTest PRIVATE cxx_std_20)
    target_link_libraries(MediaViewerSaveTest PRIVATE UltraCanvas)
    # Where VideoFX is built, a video is saved by its converter too, as an
    # application registers it - and the test goes where VideoFX puts its DLL.
    set(_mv_save_dir ${CMAKE_BINARY_DIR}/bin)
    if(TARGET VideoFXUltraCanvasFormats)
        target_link_libraries(MediaViewerSaveTest PRIVATE VideoFXUltraCanvasFormats)
        target_compile_definitions(MediaViewerSaveTest PRIVATE MEDIAVIEWER_SAVE_TEST_WITH_VIDEOFX=1)
        set(_mv_save_dir ${VIDEOFX_RUNTIME_DIR})
    endif()
    set_target_properties(MediaViewerSaveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_mv_save_dir}
    )
    add_test(NAME MediaViewerSaveTest COMMAND MediaViewerSaveTest
             WORKING_DIRECTORY ${_mv_save_dir})
    message(STATUS "    Test registered: MediaViewerSaveTest")
else()
    message(STATUS "  MediaViewerSaveTest skipped (UltraCanvas target not present, or MediaViewer not compiled in)")
endif()

# ===== FILE LOADER: A FILE SAVED AS A SIMILAR TYPE =====
# AddConversionSaveTypes / ConvertFile: what each kind of file is offered in a
# Save dialog, and each type written and read back - documents, pages, text,
# decks, sheets, e-books, 3D models, layered images. With every format plugin
# this build has, as an application registers them. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileLoaderConvertTest...")
    add_executable(FileLoaderConvertTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderConvertTest.cpp
    )
    target_include_directories(FileLoaderConvertTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileLoaderConvertTest PRIVATE cxx_std_20)
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(FileLoaderConvertTest PRIVATE
            ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
    endif()
    target_link_libraries(FileLoaderConvertTest PRIVATE UltraCanvas)
    target_compile_definitions(FileLoaderConvertTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media"
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_target_properties(FileLoaderConvertTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileLoaderConvertTest COMMAND FileLoaderConvertTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileLoaderConvertTest")
else()
    message(STATUS "  FileLoaderConvertTest skipped (UltraCanvas target not present)")
endif()

# ===== ANY FILE AS A PICTURE FOR A PLACE =====
# UltraCanvasFileLoader::LoadPicture, a desktop's background from whatever the
# person picked: a photo, drawings, a PDF page, a layered image, 3D models, at
# exactly the size asked for; the Open dialog's types for it. Headless. By
# hand, `FileLoaderPictureTest <file> <width> <height> <out.png>` writes one.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileLoaderPictureTest...")
    add_executable(FileLoaderPictureTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderPictureTest.cpp
    )
    target_include_directories(FileLoaderPictureTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileLoaderPictureTest PRIVATE cxx_std_20)
    if(TARGET UltraCanvasAllFormats)
        target_link_libraries(FileLoaderPictureTest PRIVATE
            ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)
        # Its cases of the plugins' formats, where every plugin is built
        set(_uc_picture_plugins TRUE)
        foreach(_uc_plugin Vector Models CDR XAR EPS)
            if(NOT TARGET UltraCanvas${_uc_plugin}Plugin)
                set(_uc_picture_plugins FALSE)
            endif()
        endforeach()
        if(_uc_picture_plugins)
            target_compile_definitions(FileLoaderPictureTest PRIVATE UC_ALL_FORMATS=1)
        endif()
    endif()
    target_link_libraries(FileLoaderPictureTest PRIVATE UltraCanvas)
    target_compile_definitions(FileLoaderPictureTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media"
        UC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_target_properties(FileLoaderPictureTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileLoaderPictureTest COMMAND FileLoaderPictureTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileLoaderPictureTest")
else()
    message(STATUS "  FileLoaderPictureTest skipped (UltraCanvas target not present)")
endif()

# ===== NODE DIAGRAM: NO OVERLAPS, CARD NODES =====
# ResolveOverlaps and the force layout leave no two nodes overlapping, wide
# card nodes in a small element included; the card fields round-trip
# through JSON. Headless.
if(TARGET UltraCanvas)
    add_executable(NodeDiagramOverlapTest
        ${CMAKE_CURRENT_SOURCE_DIR}/NodeDiagramOverlapTest.cpp
    )
    target_include_directories(NodeDiagramOverlapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(NodeDiagramOverlapTest PRIVATE cxx_std_20)
    target_link_libraries(NodeDiagramOverlapTest PRIVATE UltraCanvas)
    set_target_properties(NodeDiagramOverlapTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME NodeDiagramOverlapTest COMMAND NodeDiagramOverlapTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: NodeDiagramOverlapTest")
endif()

# ===== NODE DIAGRAM: CONCEPT MAPS =====
# Free-placed regions keep their bounds and overlap through a layout, an
# ellipse grows for its label on both axes, an annotation has a wrapped box
# on the side asked for, HighlightPath marks the links of a path, a title
# outside its box takes no room from it, a link keeps its waypoints; all of it
# and strings with escapes round-trip through JSON; then drawn offscreen and
# the pixels read back - the link cut at its target's outline with its
# arrowhead, the cloud as one shape. Headless.
# ULTRACANVAS_SCREENSHOT_DIR=<dir> writes the picture as a PNG.
if(TARGET UltraCanvas)
    add_executable(NodeDiagramConceptMapTest
        ${CMAKE_CURRENT_SOURCE_DIR}/NodeDiagramConceptMapTest.cpp
    )
    target_include_directories(NodeDiagramConceptMapTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(NodeDiagramConceptMapTest PRIVATE cxx_std_20)
    target_link_libraries(NodeDiagramConceptMapTest PRIVATE UltraCanvas)
    set_target_properties(NodeDiagramConceptMapTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME NodeDiagramConceptMapTest COMMAND NodeDiagramConceptMapTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: NodeDiagramConceptMapTest")
endif()

# ===== DIAGRAM JSON UNDER A COMMA-DECIMAL LOCALE =====
# The node and compositor diagrams' JSON is the same text under a
# comma-decimal C++ global locale as under "C" (their streams are pinned to
# the classic locale). Headless; skips where no such locale is installed.
if(TARGET UltraCanvas)
    message(STATUS "  Building DiagramJsonLocaleTest...")
    add_executable(DiagramJsonLocaleTest
        ${CMAKE_CURRENT_SOURCE_DIR}/DiagramJsonLocaleTest.cpp
    )
    target_include_directories(DiagramJsonLocaleTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(DiagramJsonLocaleTest PRIVATE cxx_std_20)
    target_link_libraries(DiagramJsonLocaleTest PRIVATE UltraCanvas)
    set_target_properties(DiagramJsonLocaleTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME DiagramJsonLocaleTest COMMAND DiagramJsonLocaleTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: DiagramJsonLocaleTest")
else()
    message(STATUS "  DiagramJsonLocaleTest skipped (UltraCanvas target not present)")
endif()

# ===== UCD CONTAINER TEST =====
# The UCD v2 container (UltraCanvasUCDContainer.h) against its spec: the
# signature and header bytes, the thumbnail, INDX, zlib / gzip sections, the
# header-default code, unknown sections, and what it refuses. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building UCDContainerTest...")
    add_executable(UCDContainerTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UCDContainerTest.cpp
    )
    target_include_directories(UCDContainerTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UCDContainerTest PRIVATE cxx_std_20)
    target_link_libraries(UCDContainerTest PRIVATE UltraCanvas)
    set_target_properties(UCDContainerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UCDContainerTest COMMAND UCDContainerTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UCDContainerTest")
else()
    message(STATUS "  UCDContainerTest skipped (UltraCanvas target not present)")
endif()

# ===== ICO / QOI TEST =====
# The framework's own libvips loaders and savers for Windows icons and QOI:
# written without ImageMagick, read back pixel for pixel, bitmap icons made by
# hand, and UCRasterDocument saving both. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageIcoQoiTest...")
    add_executable(ImageIcoQoiTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageIcoQoiTest.cpp
    )
    target_include_directories(ImageIcoQoiTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageIcoQoiTest PRIVATE cxx_std_20)
    target_link_libraries(ImageIcoQoiTest PRIVATE UltraCanvas)
    set_target_properties(ImageIcoQoiTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageIcoQoiTest COMMAND ImageIcoQoiTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageIcoQoiTest")
else()
    message(STATUS "  ImageIcoQoiTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE FORMATS TEST =====
# Every modern picture format decodes in this build - JPEG, PNG, GIF, BMP,
# TIFF, WebP, AVIF, HEIC, JPEG XL, QOI and icons, the samples under
# media/images - and a picture without an alpha channel is an opaque RGB24
# pixmap that keeps its format through the QOI pixmap blob. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageFormatsTest...")
    add_executable(ImageFormatsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageFormatsTest.cpp
    )
    target_include_directories(ImageFormatsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageFormatsTest PRIVATE cxx_std_20)
    target_compile_definitions(ImageFormatsTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(ImageFormatsTest PRIVATE UltraCanvas)
    set_target_properties(ImageFormatsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageFormatsTest COMMAND ImageFormatsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageFormatsTest")
else()
    message(STATUS "  ImageFormatsTest skipped (UltraCanvas target not present)")
endif()

# ===== IMAGE JPEG XL TEST =====
# Defined in ImageJxlTests.cmake, which the top level also includes on its own
# (ULTRACANVAS_BUILD_JXL_TESTS) where BUILD_TESTS is off - the macOS and
# Windows rows.
include(${CMAKE_CURRENT_SOURCE_DIR}/ImageJxlTests.cmake)

# ===== IMAGE HEIF / AVIF TEST =====
# Defined in ImageHeifTests.cmake, which the top level also includes on its
# own (ULTRACANVAS_BUILD_HEIF_TESTS) where BUILD_TESTS is off - the macOS and
# Windows rows.
include(${CMAKE_CURRENT_SOURCE_DIR}/ImageHeifTests.cmake)

# ===== IMAGE GIF SAVER TEST =====
# The framework's GIF saver for libvips (VipsGifPlugin): registered, picked
# for a .gif only where libvips has no gifsave, pixels and transparency read
# back, its options, the buffer saver, and GIF saving through write_to_file,
# PixelFX and FileLoader's list on every build. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building ImageGifSaverTest...")
    add_executable(ImageGifSaverTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ImageGifSaverTest.cpp
    )
    target_include_directories(ImageGifSaverTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ImageGifSaverTest PRIVATE cxx_std_20)
    target_link_libraries(ImageGifSaverTest PRIVATE UltraCanvas)
    set_target_properties(ImageGifSaverTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ImageGifSaverTest COMMAND ImageGifSaverTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ImageGifSaverTest")
else()
    message(STATUS "  ImageGifSaverTest skipped (UltraCanvas target not present)")
endif()

# ===== FILELOADER DRAWING SAVE TEST =====
# UltraCanvasFileLoader saving a drawing as a bitmap: the page's pixel size,
# the bitmap types it writes, the page drawn at the size asked for (sharp),
# JPEG on white, an icon. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileLoaderDrawingSaveTest...")
    add_executable(FileLoaderDrawingSaveTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderDrawingSaveTest.cpp
    )
    target_include_directories(FileLoaderDrawingSaveTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileLoaderDrawingSaveTest PRIVATE cxx_std_20)
    target_link_libraries(FileLoaderDrawingSaveTest PRIVATE UltraCanvas)
    set_target_properties(FileLoaderDrawingSaveTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileLoaderDrawingSaveTest COMMAND FileLoaderDrawingSaveTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileLoaderDrawingSaveTest")
else()
    message(STATUS "  FileLoaderDrawingSaveTest skipped (UltraCanvas target not present)")
endif()

# ===== FILELOADER TYPE LISTS TEST =====
# The format inventory as an Open or Save dialog's file types (AddLoadTypes,
# AddSaveTypes), a registered codec joining them, the text document types
# LoadTextDocument reads and SaveTextDocument writes, and HEIC / AVIF offered
# where they decode (media/images/test_small.*). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileLoaderTypeListsTest...")
    add_executable(FileLoaderTypeListsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderTypeListsTest.cpp
    )
    target_include_directories(FileLoaderTypeListsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileLoaderTypeListsTest PRIVATE cxx_std_20)
    target_link_libraries(FileLoaderTypeListsTest PRIVATE UltraCanvas)
    # With libheif's headers the inventory knows which HEIF codecs decode, and
    # the test holds it to the very answer a decode gives
    target_compile_definitions(FileLoaderTypeListsTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media"
        $<$<BOOL:${ULTRACANVAS_HAS_LIBHEIF}>:UC_TEST_HAS_LIBHEIF=1>)
    set_target_properties(FileLoaderTypeListsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileLoaderTypeListsTest COMMAND FileLoaderTypeListsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileLoaderTypeListsTest")
else()
    message(STATUS "  FileLoaderTypeListsTest skipped (UltraCanvas target not present)")
endif()

# ===== OCR PAGE PREPARATION TEST =====
# OCRConfig::preprocess: media/images/OCR-demo.png turned, shaded and sprinkled
# with specks, read with it and without. Skips - exit code 77 - where no
# English data is installed.
if(TARGET UltraCanvasOCRPlugin AND TARGET UltraCanvas)
    message(STATUS "  Building OCRPreprocessTest...")
    add_executable(OCRPreprocessTest ${CMAKE_CURRENT_SOURCE_DIR}/OCRPreprocessTest.cpp)
    target_include_directories(OCRPreprocessTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(OCRPreprocessTest PRIVATE cxx_std_20)
    target_link_libraries(OCRPreprocessTest PRIVATE UltraCanvasOCRPlugin UltraCanvas)
    target_compile_definitions(OCRPreprocessTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    set_target_properties(OCRPreprocessTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME OCRPreprocessTest COMMAND OCRPreprocessTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(OCRPreprocessTest PROPERTIES SKIP_RETURN_CODE 77)
    message(STATUS "    Test registered: OCRPreprocessTest")
endif()

# ===== FILE LOADER: EXTRACT TEXT =====
# UltraCanvasFileLoader::ExtractText: text files, a DOCX, an XLSX, a PDF, a
# picture and a recording through the two recognition hooks - and Tesseract
# itself where the OCR plugin is built. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileLoaderExtractTextTest...")
    add_executable(FileLoaderExtractTextTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FileLoaderExtractTextTest.cpp
    )
    target_include_directories(FileLoaderExtractTextTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(FileLoaderExtractTextTest PRIVATE cxx_std_20)
    if(TARGET UltraCanvasOCRPlugin)
        target_link_libraries(FileLoaderExtractTextTest PRIVATE UltraCanvasOCRPlugin)
    endif()
    target_link_libraries(FileLoaderExtractTextTest PRIVATE UltraCanvas)
    target_compile_definitions(FileLoaderExtractTextTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    set_target_properties(FileLoaderExtractTextTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FileLoaderExtractTextTest COMMAND FileLoaderExtractTextTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FileLoaderExtractTextTest")
else()
    message(STATUS "  FileLoaderExtractTextTest skipped (UltraCanvas target not present)")
endif()

# ===== ULTRAAI TEXT RECOGNITION =====
# UltraAI in front of FileLoader's text recognizer (UltraAITextRecognition.h):
# a vision provider that reads text is used, the built-in OCR otherwise - with
# stand-in providers, so no model and no network. Headless.
if(TARGET UltraAI_UI)
    message(STATUS "  Building UltraAITextRecognitionTest...")
    add_executable(UltraAITextRecognitionTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraAITextRecognitionTest.cpp
    )
    target_include_directories(UltraAITextRecognitionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraAITextRecognitionTest PRIVATE cxx_std_20)
    target_link_libraries(UltraAITextRecognitionTest PRIVATE UltraAI_UI UltraAI_Core UltraCanvas)
    set_target_properties(UltraAITextRecognitionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAITextRecognitionTest COMMAND UltraAITextRecognitionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraAITextRecognitionTest")
else()
    message(STATUS "  UltraAITextRecognitionTest skipped (UltraAI_UI not in the build)")
endif()

# ===== ULTRAAI SPEECH TRANSCRIPTION =====
# UltraAI as FileLoader's speech transcriber (UltraAISpeechTranscription.h):
# a generated WAV, sent as it is or as an MP3 VideoFX makes, to stand-in
# providers. Headless.
if(TARGET UltraAI_UI)
    message(STATUS "  Building UltraAISpeechTranscriptionTest...")
    add_executable(UltraAISpeechTranscriptionTest
        ${CMAKE_CURRENT_SOURCE_DIR}/UltraAISpeechTranscriptionTest.cpp
    )
    target_include_directories(UltraAISpeechTranscriptionTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(UltraAISpeechTranscriptionTest PRIVATE cxx_std_20)
    target_link_libraries(UltraAISpeechTranscriptionTest PRIVATE UltraAI_UI UltraAI_Core UltraCanvas)
    if(TARGET VideoFX)
        target_compile_definitions(UltraAISpeechTranscriptionTest PRIVATE UC_TEST_HAS_VIDEOFX=1)
    endif()
    set_target_properties(UltraAISpeechTranscriptionTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME UltraAISpeechTranscriptionTest COMMAND UltraAISpeechTranscriptionTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: UltraAISpeechTranscriptionTest")
else()
    message(STATUS "  UltraAISpeechTranscriptionTest skipped (UltraAI_UI not in the build)")
endif()

# ===== TAB PILL STYLE SCREENSHOT TEST =====
# TabStyle::Pill read back from composited pixels: a one-pixel accent outline
# round the open capsule, none round an inactive tab. It is also the
# screenshot fixture for the style (ULTRACANVAS_SCREENSHOT_DIR=<dir> writes
# tab-pill-variants.ppm, five colourways). Skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building TabPillStyleScreenshotTest...")
    add_executable(TabPillStyleScreenshotTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TabPillStyleScreenshotTest.cpp
    )
    target_include_directories(TabPillStyleScreenshotTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TabPillStyleScreenshotTest PRIVATE cxx_std_20)
    target_compile_definitions(TabPillStyleScreenshotTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(TabPillStyleScreenshotTest PRIVATE UltraCanvas)
    set_target_properties(TabPillStyleScreenshotTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TabPillStyleScreenshotTest COMMAND TabPillStyleScreenshotTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TabPillStyleScreenshotTest")
else()
    message(STATUS "  TabPillStyleScreenshotTest skipped (UltraCanvas target not present)")
endif()

# ===== TREE VIEW KEYBOARD TEST =====
# The tree view takes the keyboard focus and the arrow keys move its
# selection: every key the doc lists, with a hidden root, under "jump to
# first entry", and before any row was focused. Headless: the keys are sent
# to the element as the application sends them to the focused element.
if(TARGET UltraCanvas)
    message(STATUS "  Building TreeViewKeyboardTest...")
    add_executable(TreeViewKeyboardTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TreeViewKeyboardTest.cpp
    )
    target_include_directories(TreeViewKeyboardTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TreeViewKeyboardTest PRIVATE cxx_std_20)
    target_link_libraries(TreeViewKeyboardTest PRIVATE UltraCanvas)
    set_target_properties(TreeViewKeyboardTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TreeViewKeyboardTest COMMAND TreeViewKeyboardTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TreeViewKeyboardTest")
else()
    message(STATUS "  TreeViewKeyboardTest skipped (UltraCanvas target not present)")
endif()

# ===== LIST VIEW FOCUS RING =====
# The list view's focused row carries a dashed ring while the list holds the
# keyboard focus, and none once it leaves; one ring across a multi-column row;
# SetFocusRingColor. Reads real pixels: skips without a DISPLAY, and fails
# instead under ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (CI's virtual display).
if(TARGET UltraCanvas)
    message(STATUS "  Building ListViewFocusRingTest...")
    add_executable(ListViewFocusRingTest
        ${CMAKE_CURRENT_SOURCE_DIR}/ListViewFocusRingTest.cpp
    )
    target_include_directories(ListViewFocusRingTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(ListViewFocusRingTest PRIVATE cxx_std_20)
    target_link_libraries(ListViewFocusRingTest PRIVATE UltraCanvas)
    set_target_properties(ListViewFocusRingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME ListViewFocusRingTest COMMAND ListViewFocusRingTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ListViewFocusRingTest")
else()
    message(STATUS "  ListViewFocusRingTest skipped (UltraCanvas target not present)")
endif()

# ===== FONT VIEWER FOCUS =====
# A click on the font viewer's glyph grid takes the keyboard focus, so the
# arrows reach the grid straight after it; a click on the info bar does not.
# Opens a real window: skips without a DISPLAY, and fails instead under
# ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (CI's virtual display).
if(TARGET UltraCanvas)
    message(STATUS "  Building FontViewerFocusTest...")
    add_executable(FontViewerFocusTest
        ${CMAKE_CURRENT_SOURCE_DIR}/FontViewerFocusTest.cpp
    )
    target_include_directories(FontViewerFocusTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(FontViewerFocusTest PRIVATE cxx_std_20)
    target_compile_definitions(FontViewerFocusTest PRIVATE
        UC_MEDIA_DIR="${ULTRACANVAS_ROOT}/media")
    target_link_libraries(FontViewerFocusTest PRIVATE UltraCanvas)
    set_target_properties(FontViewerFocusTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME FontViewerFocusTest COMMAND FontViewerFocusTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: FontViewerFocusTest")
else()
    message(STATUS "  FontViewerFocusTest skipped (UltraCanvas target not present)")
endif()

# ===== TREE VIEW NODE DRAG TEST =====
# Dragging a tree row onto another: the threshold, the targets accepted,
# onNodeDragDrop, Escape, scrolling past the edge. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TreeViewNodeDragTest...")
    add_executable(TreeViewNodeDragTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TreeViewNodeDragTest.cpp
    )
    target_include_directories(TreeViewNodeDragTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TreeViewNodeDragTest PRIVATE cxx_std_20)
    target_link_libraries(TreeViewNodeDragTest PRIVATE UltraCanvas)
    set_target_properties(TreeViewNodeDragTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TreeViewNodeDragTest COMMAND TreeViewNodeDragTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TreeViewNodeDragTest")
else()
    message(STATUS "  TreeViewNodeDragTest skipped (UltraCanvas target not present)")
endif()

# ===== TREE VIEW SCROLL BUTTONS TEST =====
# The tree view's floating "move to the top" and "go to the selected entry"
# buttons: when each shows, where it sits, and what a click on it does.
# Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TreeViewScrollButtonsTest...")
    add_executable(TreeViewScrollButtonsTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TreeViewScrollButtonsTest.cpp
    )
    target_include_directories(TreeViewScrollButtonsTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TreeViewScrollButtonsTest PRIVATE cxx_std_20)
    target_link_libraries(TreeViewScrollButtonsTest PRIVATE UltraCanvas)
    set_target_properties(TreeViewScrollButtonsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TreeViewScrollButtonsTest COMMAND TreeViewScrollButtonsTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TreeViewScrollButtonsTest")
else()
    message(STATUS "  TreeViewScrollButtonsTest skipped (UltraCanvas target not present)")
endif()

# ===== COLUMNS TREE ALIGNMENT TEST =====
# A column's title and cells of UltraCanvasColumnsTreeView are on the side the
# column is aligned to, also in Arabic and Hebrew. Read from the pixels, drawn
# without a window; no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColumnsTreeAlignmentTest...")
    add_executable(ColumnsTreeAlignmentTest ${CMAKE_CURRENT_SOURCE_DIR}/ColumnsTreeAlignmentTest.cpp)
    target_include_directories(ColumnsTreeAlignmentTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(ColumnsTreeAlignmentTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(ColumnsTreeAlignmentTest PRIVATE cxx_std_20)
    set_target_properties(ColumnsTreeAlignmentTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ColumnsTreeAlignmentTest COMMAND ColumnsTreeAlignmentTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColumnsTreeAlignmentTest")
endif()

# ===== COLUMNS TREE SORT HEADER TEST =====
# A click on a column's title of UltraCanvasColumnsTreeView, and the sort
# triangle beside it. Events and pixels, without a window; no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building ColumnsTreeSortHeaderTest...")
    add_executable(ColumnsTreeSortHeaderTest ${CMAKE_CURRENT_SOURCE_DIR}/ColumnsTreeSortHeaderTest.cpp)
    target_include_directories(ColumnsTreeSortHeaderTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(ColumnsTreeSortHeaderTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_features(ColumnsTreeSortHeaderTest PRIVATE cxx_std_20)
    set_target_properties(ColumnsTreeSortHeaderTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME ColumnsTreeSortHeaderTest COMMAND ColumnsTreeSortHeaderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: ColumnsTreeSortHeaderTest")
endif()

# ===== HARDWARE INFO PANEL TEST =====
# UltraCanvasHardwareInfoPanel follows a change of the language, with its
# column widths and opened rows as they were. No window; no display.
if(TARGET UltraCanvas)
    message(STATUS "  Building HardwareInfoPanelTest...")
    add_executable(HardwareInfoPanelTest ${CMAKE_CURRENT_SOURCE_DIR}/HardwareInfoPanelTest.cpp)
    target_include_directories(HardwareInfoPanelTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_link_libraries(HardwareInfoPanelTest PRIVATE ${ULTRACANVAS_LIBRARY})
    target_compile_definitions(HardwareInfoPanelTest PRIVATE
        HARDWAREINFO_LOCALE_DIR="${CMAKE_SOURCE_DIR}/media/locale")
    target_compile_features(HardwareInfoPanelTest PRIVATE cxx_std_20)
    set_target_properties(HardwareInfoPanelTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    add_test(NAME HardwareInfoPanelTest COMMAND HardwareInfoPanelTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: HardwareInfoPanelTest")
endif()

# ===== TREE VIEW REBUILD SCROLL TEST =====
# UltraCanvasTreeView::BeginRebuild / EndRebuild (TreeRebuildScope): a tree
# built again from its source keeps the scroll position and the selected row's
# place on screen, instead of falling back to the first row. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TreeViewRebuildScrollTest...")
    add_executable(TreeViewRebuildScrollTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TreeViewRebuildScrollTest.cpp
    )
    target_include_directories(TreeViewRebuildScrollTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TreeViewRebuildScrollTest PRIVATE cxx_std_20)
    target_link_libraries(TreeViewRebuildScrollTest PRIVATE UltraCanvas)
    set_target_properties(TreeViewRebuildScrollTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TreeViewRebuildScrollTest COMMAND TreeViewRebuildScrollTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TreeViewRebuildScrollTest")
else()
    message(STATUS "  TreeViewRebuildScrollTest skipped (UltraCanvas target not present)")
endif()

# UltraCanvasTreeView::SetFilterText: the rows matching a text, expanded to
# them, and the tree put back when the filter ends. Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building TreeViewFilterTest...")
    add_executable(TreeViewFilterTest
        ${CMAKE_CURRENT_SOURCE_DIR}/TreeViewFilterTest.cpp
    )
    target_include_directories(TreeViewFilterTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(TreeViewFilterTest PRIVATE cxx_std_20)
    target_link_libraries(TreeViewFilterTest PRIVATE UltraCanvas)
    set_target_properties(TreeViewFilterTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME TreeViewFilterTest COMMAND TreeViewFilterTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    message(STATUS "    Test registered: TreeViewFilterTest")
else()
    message(STATUS "  TreeViewFilterTest skipped (UltraCanvas target not present)")
endif()

# UltraCanvasSingleInstance::TakeOverOlderCopies: a newer build takes over
# from an older running copy (it gives way, or - built before there was a
# take-over - is ended), while a copy of the same or a newer version is
# brought forward. The running copies are the test program itself, started
# on a private bus and lock folder. Headless; the processes part on POSIX.
if(TARGET UltraCanvas)
    message(STATUS "  Building SingleInstanceTakeOverTest...")
    add_executable(SingleInstanceTakeOverTest
        ${CMAKE_CURRENT_SOURCE_DIR}/SingleInstanceTakeOverTest.cpp
    )
    ultracanvas_single_instance(SingleInstanceTakeOverTest)
    target_include_directories(SingleInstanceTakeOverTest PRIVATE ${ULTRACANVAS_INCLUDE_DIR})
    target_compile_features(SingleInstanceTakeOverTest PRIVATE cxx_std_20)
    target_link_libraries(SingleInstanceTakeOverTest PRIVATE UltraCanvas)
    set_target_properties(SingleInstanceTakeOverTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
    add_test(NAME SingleInstanceTakeOverTest COMMAND SingleInstanceTakeOverTest
             WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set_tests_properties(SingleInstanceTakeOverTest PROPERTIES TIMEOUT 120)
    message(STATUS "    Test registered: SingleInstanceTakeOverTest")
else()
    message(STATUS "  SingleInstanceTakeOverTest skipped (UltraCanvas target not present)")
endif()

# StartPageTest and AppSettingsTest: defined in StartPageTests.cmake, which
# the top level also includes on its own under
# ULTRACANVAS_BUILD_STARTPAGE_TESTS (the macOS and Windows CI rows).
include(${CMAKE_CURRENT_SOURCE_DIR}/StartPageTests.cmake)
