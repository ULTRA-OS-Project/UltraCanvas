# Tests/FilerTests.cmake
# FilerFolderPreviewTest, FilerTextPreviewTest, FilerNameEncodingTest,
# FilerRetireTest, FilerLeavesWindowTest,
# FilerHostIconsTest, FilerShortcutEntryTest, FilerHistoryTest, FilerFavoriteHighlightTest,
# FilerPaneDragTest, FilerDeleteDialogTest, FilerRescanKeepsThumbnailsTest, FilerFollowsUploadsTest, FileRemovalTest, ElevatedFileOperationsTest and
# FilerVanishedFolderTest, FilerFolderActivatedTest. Included by
# Tests/CMakeLists.txt under BUILD_TESTS, and by the top-level CMakeLists.txt
# on its own under ULTRACANVAS_BUILD_FILER_TESTS - so the Windows CI row,
# which builds no full test suite, runs the file display against Thai, CJK and
# emoji names on the platform where a name goes through UTF-16 and a code page
# (the runner's is 1252), asks the Windows shell for its icons, reads
# .lnk shortcuts where they are native, and keeps UltraFiler's history under
# %APPDATA%. Paths are relative to this file, so either includer
# works.

set(_FT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(_FT_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../UltraCanvas/include")
# Where the test executables go. On Windows beside the core DLL
# (libUltraCanvas.dll, at the build root like the apps): an executable finds
# its DLLs in its own directory, and build/bin is on no search path - a test
# there fails to start with STATUS_DLL_NOT_FOUND (0xc0000135).
if(WIN32)
    set(_FT_BIN_DIR "$<TARGET_FILE_DIR:UltraCanvas>")
else()
    set(_FT_BIN_DIR "${CMAKE_BINARY_DIR}/bin")
endif()

# ===== FILER FOLDER PREVIEW TEST =====
# Display > Folder previews: the geometry of the cards that peek out of a
# folder icon (UltraCanvasFilerWidget::FolderPreviewCardRects) - at most two,
# inside the box, above the front flap, front card right of and lower than the
# back one, and a pure function of the box so the draw and the prefetch ask
# the thumbnail cache for the same size.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFolderPreviewTest...")
    add_executable(FilerFolderPreviewTest
        ${_FT_DIR}/FilerFolderPreviewTest.cpp
    )
    target_include_directories(FilerFolderPreviewTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerFolderPreviewTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFolderPreviewTest PRIVATE UltraCanvas)
    set_target_properties(FilerFolderPreviewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFolderPreviewTest COMMAND FilerFolderPreviewTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFolderPreviewTest")
else()
    message(STATUS "  FilerFolderPreviewTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER TEXT PREVIEW TEST =====
# The page a document's preview card shows (TextPreviewLines): an .html file
# as a browser lays it out (HTML::ExtractPlainText's Lines layout) - a line
# per paragraph, list item and table row, the head, scripts and hidden text
# left out - plain text line for line, CSV as rows of cells.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerTextPreviewTest...")
    add_executable(FilerTextPreviewTest
        ${_FT_DIR}/FilerTextPreviewTest.cpp
    )
    target_include_directories(FilerTextPreviewTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerTextPreviewTest PRIVATE cxx_std_20)
    target_link_libraries(FilerTextPreviewTest PRIVATE UltraCanvas)
    set_target_properties(FilerTextPreviewTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerTextPreviewTest COMMAND FilerTextPreviewTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerTextPreviewTest")
else()
    message(STATUS "  FilerTextPreviewTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER NAME ENCODING TEST =====
# The file display draws German umlauts, Thai, Russian and Chinese names
# intact, and a name in a legacy code page (Latin-1, or IBM437 out of a
# Windows ZIP) decoded instead of as U+FFFD ("Namens•nderung"). Its last part
# writes such names to a real folder and lists it through the widget - on
# Windows, through the UTF-16 file APIs a code-page conversion would break.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerNameEncodingTest...")
    add_executable(FilerNameEncodingTest
        ${_FT_DIR}/FilerNameEncodingTest.cpp
    )
    target_include_directories(FilerNameEncodingTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerNameEncodingTest PRIVATE cxx_std_20)
    target_link_libraries(FilerNameEncodingTest PRIVATE UltraCanvas)
    # Exported symbols, so the crash backtrace this test prints can name the
    # frames in the test itself, not just the ones in libUltraCanvas.
    set_target_properties(FilerNameEncodingTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
        ENABLE_EXPORTS ON
    )
    add_test(NAME FilerNameEncodingTest COMMAND FilerNameEncodingTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerNameEncodingTest")
else()
    message(STATUS "  FilerNameEncodingTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER RETIRE TEST =====
# A closed tab's folder display (RequestBackgroundStop / BackgroundStopped):
# its workers are told to stop and seen gone without being joined, so
# UltraFiler destroys the display only once that costs no wait - a worker busy
# with a slow file no longer freezes the window as the tab closes.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerRetireTest...")
    add_executable(FilerRetireTest
        ${_FT_DIR}/FilerRetireTest.cpp
    )
    target_include_directories(FilerRetireTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerRetireTest PRIVATE cxx_std_20)
    target_link_libraries(FilerRetireTest PRIVATE UltraCanvas)
    set_target_properties(FilerRetireTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerRetireTest COMMAND FilerRetireTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerRetireTest")
else()
    message(STATUS "  FilerRetireTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER HOST ICONS TEST =====
# Display > File icons: the setting, and the cache key the host icon service
# answers by - the key that decides whether a folder of four thousand ".txt"
# files costs one icon lookup or four thousand. The lookups themselves are the
# host's, so the test asserts that asking is harmless rather than what any one
# desktop answers; it therefore passes on a build machine with no icon theme -
# and on Windows it asks the real shell (SHGetFileInfo) the same questions.
# It also reads UltraFiler's saved choice back from a temporary config folder
# (Apps/UltraFiler/UltraFilerSettings.h, header-only), which defaults to the
# host's icons.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerHostIconsTest...")
    add_executable(FilerHostIconsTest
        ${_FT_DIR}/FilerHostIconsTest.cpp
    )
    target_include_directories(FilerHostIconsTest PRIVATE ${_FT_INCLUDE_DIR}
        ${_FT_DIR}/../Apps/UltraFiler)
    target_compile_features(FilerHostIconsTest PRIVATE cxx_std_20)
    target_link_libraries(FilerHostIconsTest PRIVATE UltraCanvas)
    set_target_properties(FilerHostIconsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerHostIconsTest COMMAND FilerHostIconsTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerHostIconsTest")
else()
    message(STATUS "  FilerHostIconsTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER DETAILS COLUMNS TEST =====
# How a Details column takes a new width: PushFollowing (the default) moves the
# columns after it, SplitWithNeighbour takes Name's gain from its neighbour.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerDetailsColumnsTest...")
    add_executable(FilerDetailsColumnsTest
        ${_FT_DIR}/FilerDetailsColumnsTest.cpp
    )
    target_include_directories(FilerDetailsColumnsTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerDetailsColumnsTest PRIVATE cxx_std_20)
    target_link_libraries(FilerDetailsColumnsTest PRIVATE UltraCanvas)
    set_target_properties(FilerDetailsColumnsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerDetailsColumnsTest COMMAND FilerDetailsColumnsTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerDetailsColumnsTest")
else()
    message(STATUS "  FilerDetailsColumnsTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER FILE NAME LINES TEST =====
# Display > File names: the full name or at most 2 / 3 / 4 rows under a
# thumbnail tile - the caption wrapping with no limit, the file display's
# SetCaptionMaxLines, and UltraFiler's saved choice read back from a temporary
# config folder (Apps/UltraFiler/UltraFilerSettings.h, header-only).
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFileNameLinesTest...")
    add_executable(FilerFileNameLinesTest
        ${_FT_DIR}/FilerFileNameLinesTest.cpp
    )
    target_include_directories(FilerFileNameLinesTest PRIVATE ${_FT_INCLUDE_DIR}
        ${_FT_DIR}/../Apps/UltraFiler)
    target_compile_features(FilerFileNameLinesTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFileNameLinesTest PRIVATE UltraCanvas)
    set_target_properties(FilerFileNameLinesTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFileNameLinesTest COMMAND FilerFileNameLinesTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFileNameLinesTest")
else()
    message(STATUS "  FilerFileNameLinesTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER FAVORITE HIGHLIGHT TEST =====
# Display > Favorite folders: the file display's SetFavoriteHighlight /
# SetFavoriteHeartShown, and UltraFiler's saved look, colour and heart read
# back from a temporary config folder, with the colour the highlight is drawn
# in (Apps/UltraFiler/UltraFilerSettings.h, header-only). Headless.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFavoriteHighlightTest...")
    add_executable(FilerFavoriteHighlightTest
        ${_FT_DIR}/FilerFavoriteHighlightTest.cpp
    )
    target_include_directories(FilerFavoriteHighlightTest PRIVATE ${_FT_INCLUDE_DIR}
        ${_FT_DIR}/../Apps/UltraFiler)
    target_compile_features(FilerFavoriteHighlightTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFavoriteHighlightTest PRIVATE UltraCanvas)
    set_target_properties(FilerFavoriteHighlightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFavoriteHighlightTest COMMAND FilerFavoriteHighlightTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFavoriteHighlightTest")
else()
    message(STATUS "  FilerFavoriteHighlightTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER SHORTCUT ENTRY TEST =====
# What the file display makes of a .lnk it lists: type, category, info column
# and the resolved target on the entry. Builds its own shortcuts (and, off
# Windows, its own Wine-prefix-shaped tree) inside the test; on Windows the
# links name real paths, which is the system the format comes from.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerShortcutEntryTest...")
    add_executable(FilerShortcutEntryTest
        ${_FT_DIR}/FilerShortcutEntryTest.cpp
    )
    target_include_directories(FilerShortcutEntryTest PRIVATE
        ${_FT_INCLUDE_DIR} ${_FT_DIR})
    target_compile_features(FilerShortcutEntryTest PRIVATE cxx_std_20)
    target_link_libraries(FilerShortcutEntryTest PRIVATE UltraCanvas)
    set_target_properties(FilerShortcutEntryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerShortcutEntryTest COMMAND FilerShortcutEntryTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerShortcutEntryTest")
else()
    message(STATUS "  FilerShortcutEntryTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER HISTORY TEST =====
# UltraFiler's recently-used lists (Apps/UltraFiler/UltraFilerHistory.h,
# header-only): the Files / Folders / Apps lists survive a restart, and each
# keeps the number of entries Settings > Extras > History & Favorites asks
# for - while recording, when the file is read back and the moment the limit
# is lowered - and History and Favorites keep a file named in Thai with an
# emoji (UltraFilerFavorites.h too). Writes its config into a temporary
# folder, never a real one.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerHistoryTest...")
    add_executable(FilerHistoryTest
        ${_FT_DIR}/FilerHistoryTest.cpp
    )
    target_include_directories(FilerHistoryTest PRIVATE ${_FT_INCLUDE_DIR}
        ${_FT_DIR}/../Apps/UltraFiler)
    target_compile_features(FilerHistoryTest PRIVATE cxx_std_20)
    target_link_libraries(FilerHistoryTest PRIVATE UltraCanvas)
    set_target_properties(FilerHistoryTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerHistoryTest COMMAND FilerHistoryTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerHistoryTest")
else()
    message(STATUS "  FilerHistoryTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER PANE DRAG TEST =====
# Files dragged from one file display to another of the same window (the split
# view's two panes) land in the folder under the pointer - or the folder that
# display shows, over its empty space - moved unless Ctrl asks for a copy, and
# after the question a move asks when the drop confirmation covers moves. The
# display shows the folder the drop would land in while the drag is over it,
# and any other element the drag passes is told it entered and left. Opens a
# window, so it runs under Xvfb (xvfb-run -a) and skips itself without a
# DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerPaneDragTest...")
    add_executable(FilerPaneDragTest
        ${_FT_DIR}/FilerPaneDragTest.cpp
    )
    target_include_directories(FilerPaneDragTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerPaneDragTest PRIVATE cxx_std_20)
    target_link_libraries(FilerPaneDragTest PRIVATE UltraCanvas)
    set_target_properties(FilerPaneDragTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerPaneDragTest COMMAND FilerPaneDragTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerPaneDragTest")
else()
    message(STATUS "  FilerPaneDragTest skipped (UltraCanvas target not present)")
endif()

# FilerLeavesWindowTest - a file display taken out of a window that stays open
# (a tab, or one half of a split view, closed) leaves neither the key filter of
# its Compress / Extract dialog there nor the badge of a file being dragged:
# both called the freed display. Opens windows, so it runs under Xvfb
# (xvfb-run -a) and skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerLeavesWindowTest...")
    add_executable(FilerLeavesWindowTest
        ${_FT_DIR}/FilerLeavesWindowTest.cpp
    )
    target_include_directories(FilerLeavesWindowTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerLeavesWindowTest PRIVATE cxx_std_20)
    target_link_libraries(FilerLeavesWindowTest PRIVATE UltraCanvas)
    set_target_properties(FilerLeavesWindowTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerLeavesWindowTest COMMAND FilerLeavesWindowTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerLeavesWindowTest")
else()
    message(STATUS "  FilerLeavesWindowTest skipped (UltraCanvas target not present)")
endif()

# FilerDeleteDialogTest - the question a delete asks, in the progress window's
# look: the entry's icon, the question and the folder it is in, a strip of
# figures (size, files and folders filled in from the background walk; type,
# size and date for a file), the note in a box of its own; Cancel keeps,
# Delete permanently deletes. Opens a real window, so it runs under Xvfb
# (xvfb-run -a) and skips itself without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerDeleteDialogTest...")
    add_executable(FilerDeleteDialogTest
        ${_FT_DIR}/FilerDeleteDialogTest.cpp
    )
    target_include_directories(FilerDeleteDialogTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerDeleteDialogTest PRIVATE cxx_std_20)
    target_link_libraries(FilerDeleteDialogTest PRIVATE UltraCanvas)
    set_target_properties(FilerDeleteDialogTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerDeleteDialogTest COMMAND FilerDeleteDialogTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerDeleteDialogTest")
else()
    message(STATUS "  FilerDeleteDialogTest skipped (UltraCanvas target not present)")
endif()

# FilerRescanKeepsThumbnailsTest - a rescan of the folder shown (a file
# deleted or changed) keeps the thumbnails of the files that did not change;
# a changed file is made again in the background; another folder lets them
# all go. Opens a window, so it runs under Xvfb and skips without a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerRescanKeepsThumbnailsTest...")
    add_executable(FilerRescanKeepsThumbnailsTest
        ${_FT_DIR}/FilerRescanKeepsThumbnailsTest.cpp
    )
    target_include_directories(FilerRescanKeepsThumbnailsTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerRescanKeepsThumbnailsTest PRIVATE cxx_std_20)
    target_compile_definitions(FilerRescanKeepsThumbnailsTest PRIVATE
        UC_MEDIA_DIR="${_FT_DIR}/../media")
    target_link_libraries(FilerRescanKeepsThumbnailsTest PRIVATE UltraCanvas)
    set_target_properties(FilerRescanKeepsThumbnailsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerRescanKeepsThumbnailsTest COMMAND FilerRescanKeepsThumbnailsTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerRescanKeepsThumbnailsTest")
endif()

# FilerFollowsUploadsTest - a display follows files a host adds one at a time
# (uploads to a drive landing: RevealWhenListed, IsEntryOnScreen) and stops
# once scrolled away. Opens a window, so it runs under Xvfb and skips without
# a DISPLAY.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFollowsUploadsTest...")
    add_executable(FilerFollowsUploadsTest
        ${_FT_DIR}/FilerFollowsUploadsTest.cpp
    )
    target_include_directories(FilerFollowsUploadsTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerFollowsUploadsTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFollowsUploadsTest PRIVATE UltraCanvas)
    set_target_properties(FilerFollowsUploadsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFollowsUploadsTest COMMAND FilerFollowsUploadsTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFollowsUploadsTest")
endif()

# FilerFtpServerTest - UltraFiler's remote drives against a real FTP server:
# the commands a batch of uploads puts on the wire (one listing of the folder
# after the last, not one per file), mayExist, a refused upload reaching
# onTransferFailed, DropQueuedTransfers. Skips unless ULTRAFILER_FTP_TEST_URL
# names a server (Tests/ftp_test_server.py starts one). Needs UltraCloud.
if(TARGET UltraCanvas AND TARGET UltraCloudUI)
    message(STATUS "  Building FilerFtpServerTest...")
    add_executable(FilerFtpServerTest
        ${_FT_DIR}/FilerFtpServerTest.cpp
        ${_FT_DIR}/../Apps/UltraFiler/UltraFilerRemoteDrives.cpp
        ${_FT_DIR}/../Apps/UltraFiler/UltraFilerDeviceProvider.cpp
    )
    target_include_directories(FilerFtpServerTest PRIVATE
        ${_FT_INCLUDE_DIR}
        ${_FT_DIR}/../Apps/UltraFiler
    )
    target_compile_features(FilerFtpServerTest PRIVATE cxx_std_20)
    target_compile_definitions(FilerFtpServerTest PRIVATE ULTRAFILER_HAS_ULTRACLOUD=1)
    # UltraCloudUI before the core library, as for UltraFiler itself.
    target_link_libraries(FilerFtpServerTest PRIVATE UltraCloudUI UltraCanvas)
    set_target_properties(FilerFtpServerTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFtpServerTest COMMAND FilerFtpServerTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFtpServerTest")
endif()

# ===== FILE REMOVAL TEST =====
# UltraCanvasFileRemoval, the delete under the Filer's: files, folders, trees
# with links (removed as links), and why a removal failed. On Windows the four
# things "access denied" means there, each made for real - read-only files and
# folders (removed), an entry deleted while another handle holds it (delete
# pending: counted as removed, its folder waited for), a memory-mapped file
# and one open without delete sharing (InUse, never NotPermitted, which sent
# UltraFiler's delete to an administrator who could do no better). Its scratch
# folder has a Thai name, so on Windows every call goes through UTF-16.
if(TARGET UltraCanvas)
    message(STATUS "  Building FileRemovalTest...")
    add_executable(FileRemovalTest
        ${_FT_DIR}/FileRemovalTest.cpp
    )
    target_include_directories(FileRemovalTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FileRemovalTest PRIVATE cxx_std_20)
    target_link_libraries(FileRemovalTest PRIVATE UltraCanvas)
    set_target_properties(FileRemovalTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FileRemovalTest COMMAND FileRemovalTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FileRemovalTest")
else()
    message(STATUS "  FileRemovalTest skipped (UltraCanvas target not present)")
endif()

# ===== ELEVATED FILE OPERATIONS TEST =====
# "Delete as administrator" minus the consent prompt: the command-line quoting
# and splitting, the report file, the helper's own delete (read-only entries,
# and on Windows read-only folders and a file in use named in the reason),
# and what a platform without a backend answers.
if(TARGET UltraCanvas)
    message(STATUS "  Building ElevatedFileOperationsTest...")
    add_executable(ElevatedFileOperationsTest
        ${_FT_DIR}/ElevatedFileOperationsTest.cpp
    )
    target_include_directories(ElevatedFileOperationsTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(ElevatedFileOperationsTest PRIVATE cxx_std_20)
    target_link_libraries(ElevatedFileOperationsTest PRIVATE UltraCanvas)
    set_target_properties(ElevatedFileOperationsTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME ElevatedFileOperationsTest COMMAND ElevatedFileOperationsTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: ElevatedFileOperationsTest")
else()
    message(STATUS "  ElevatedFileOperationsTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER VANISHED FOLDER TEST =====
# A display whose folder is deleted from under it - from the other pane, or by
# another program - moves up to the nearest folder still there on Refresh()
# (what its folder watch calls), and onPathChanged reports it; a folder still
# there, a path that never listed as a folder and a file list stay put. Its
# scratch folder has a Thai name, so on Windows every step goes through UTF-16.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerVanishedFolderTest...")
    add_executable(FilerVanishedFolderTest
        ${_FT_DIR}/FilerVanishedFolderTest.cpp
    )
    target_include_directories(FilerVanishedFolderTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerVanishedFolderTest PRIVATE cxx_std_20)
    target_link_libraries(FilerVanishedFolderTest PRIVATE UltraCanvas)
    set_target_properties(FilerVanishedFolderTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerVanishedFolderTest COMMAND FilerVanishedFolderTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerVanishedFolderTest")
else()
    message(STATUS "  FilerVanishedFolderTest skipped (UltraCanvas target not present)")
endif()

# ===== FILER FOLDER ACTIVATED TEST =====
# Enter (or a double-click) on a folder: the display enters it, unless the
# host's onFolderActivated answers that it took the step itself - then the
# display stays where it is, or where the host put it from inside the
# callback, which is what UltraFiler's folder preview does. A file never asks.
# Opens no window. Its scratch folder has a Thai name, so on Windows every
# step goes through UTF-16.
if(TARGET UltraCanvas)
    message(STATUS "  Building FilerFolderActivatedTest...")
    add_executable(FilerFolderActivatedTest
        ${_FT_DIR}/FilerFolderActivatedTest.cpp
    )
    target_include_directories(FilerFolderActivatedTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(FilerFolderActivatedTest PRIVATE cxx_std_20)
    target_link_libraries(FilerFolderActivatedTest PRIVATE UltraCanvas)
    set_target_properties(FilerFolderActivatedTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME FilerFolderActivatedTest COMMAND FilerFolderActivatedTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: FilerFolderActivatedTest")
else()
    message(STATUS "  FilerFolderActivatedTest skipped (UltraCanvas target not present)")
endif()

# ===== DRIVE HOLDERS TEST =====
# UltraCanvasRemovableDrives' steps after a refused removal - who holds a
# drive, which of them can be closed, closing one, the elevated helper that
# looks as administrator - against a temporary folder standing in for a
# mount point. Here rather than in Tests/CMakeLists.txt so the Windows row
# builds and runs it too: the handle-table scan, services seen elevated, a
# plain user's copy of the test. Needs no display and no drive. advapi32 for
# the plain user's token (SaferComputeTokenFromLevel).
if(TARGET UltraCanvas)
    message(STATUS "  Building DriveHoldersTest...")
    add_executable(DriveHoldersTest
        ${_FT_DIR}/DriveHoldersTest.cpp
    )
    target_include_directories(DriveHoldersTest PRIVATE ${_FT_INCLUDE_DIR})
    target_compile_features(DriveHoldersTest PRIVATE cxx_std_20)
    target_link_libraries(DriveHoldersTest PRIVATE UltraCanvas)
    if(WIN32)
        target_link_libraries(DriveHoldersTest PRIVATE advapi32)
    endif()
    set_target_properties(DriveHoldersTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${_FT_BIN_DIR}
    )
    add_test(NAME DriveHoldersTest COMMAND DriveHoldersTest
             WORKING_DIRECTORY ${_FT_BIN_DIR})
    message(STATUS "    Test registered: DriveHoldersTest")
else()
    message(STATUS "  DriveHoldersTest skipped (UltraCanvas target not present)")
endif()
