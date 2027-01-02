# Tests/UltraMail/CMakeLists.txt
# Builds the UltraMailEngineTests binary. Enabled by ULTRACANVAS_BUILD_ULTRAMAIL_TESTS.

cmake_minimum_required(VERSION 3.16)

set(ULTRAMAIL_TEST_SOURCES
    test_main.cpp
    test_localstore.cpp
    test_attachments.cpp
    test_contacts.cpp
    test_senderidentity.cpp
    test_threatscan.cpp
    test_unsubscribe.cpp
    test_recipientcomplete.cpp
    test_inlineimages.cpp
    test_messagefilter.cpp
    test_bodytext.cpp
    test_prefetch.cpp
    test_workers.cpp
    test_messagesort.cpp
    test_datetext.cpp
    test_foldernames.cpp
    test_syncengine.cpp
    test_discovery.cpp
    test_composer.cpp
    test_richcomposer.cpp
    test_signature.cpp
    test_outbox.cpp
    test_draftstore.cpp
    test_draftscopy.cpp
    test_scheduler.cpp
    test_oauth.cpp
    test_logincheck.cpp
    test_feedpublisher.cpp
    test_newmail.cpp
    test_preferences.cpp
    test_headertext.cpp
    test_trace.cpp
    test_onetimecode.cpp
    test_paths.cpp
    test_storage.cpp
    test_securemime.cpp
    test_accountremoval.cpp
    test_resulttext.cpp
    # The Settings window's preferences file: plain C++, no UI.
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailPreferences.cpp
)

add_executable(UltraMailEngineTests ${ULTRAMAIL_TEST_SOURCES})

target_compile_features(UltraMailEngineTests PRIVATE cxx_std_20)
target_link_libraries(UltraMailEngineTests PRIVATE UltraMailEngine)
target_include_directories(UltraMailEngineTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                           ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)

# UltraNet's MIME parser — which the composer and the sync engine build on —
# calls the UltraCanvas string and Base64 helpers (UltraCanvasUtils), so the
# core library has to follow UltraNet on the link line: GNU ld scans each
# archive once, in place, and libultranet.a comes first through UltraMailEngine.
# Naming the libraries explicitly fixes that order; CMake emits direct
# dependencies in declaration order. With a SHARED UltraCanvas, UltraNet is
# absorbed into the .so and the extra entries collapse to a no-op.
# The suite still runs headless — it never opens a window, so this is a
# link-time dependency only.
if(TARGET UltraNet)
    target_link_libraries(UltraMailEngineTests PRIVATE UltraNet)
endif()
if(ULTRACANVAS_LIBRARY)
    target_link_libraries(UltraMailEngineTests PRIVATE ${ULTRACANVAS_LIBRARY})
endif()

include(CTest)
add_test(NAME UltraMailEngine COMMAND UltraMailEngineTests)

# A click anywhere on an account tile selects its account: the account bar in a
# real window, clicked through the application's own dispatch. Opens a window,
# so it runs under Xvfb and skips itself without a DISPLAY. Linked like the
# UltraMail app: the engine (EmailDomain / EmailLocalPart) before the core.
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailAccountBarTest
        AccountBarClickTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailAccountBar.cpp
    )
    target_compile_features(UltraMailAccountBarTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailAccountBarTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailAccountBarTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailAccountBarTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailAccountBar COMMAND UltraMailAccountBarTest)
endif()

# Import's conversion of message files (.eml, .emlx, Outlook .msg) into the
# RFC 5322 message it uploads. Headless; linked like the app (the .msg reader
# is in the core library).
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailMessageImportTest
        MessageImportTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMessageImport.cpp
    )
    target_compile_features(UltraMailMessageImportTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailMessageImportTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailMessageImportTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailMessageImportTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailMessageImport COMMAND UltraMailMessageImportTest)
endif()

# The folder tree's right-click menu (Add folder, Delete folder) and its
# content setting (the current account or all): the mail view on an in-memory
# store in a real window, so it runs under Xvfb and skips itself without a
# DISPLAY. Linked like the UltraMail app: the engine before the core.
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailFolderTreeTest
        FolderTreeTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMailView.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMessagePreview.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailSenderBadge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailAttachmentStrip.cpp
    )
    target_compile_features(UltraMailFolderTreeTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailFolderTreeTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailFolderTreeTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailFolderTreeTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailFolderTree COMMAND UltraMailFolderTreeTest)
endif()

# The message list: a refresh leaves it scrolled where it was, several
# messages are selected and deleted together (the Delete key), and the filter
# panel narrows it. The mail view on an in-memory store in a real window, so
# it runs under Xvfb and skips itself without a DISPLAY.
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailMessageListTest
        MessageListTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMailView.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMessagePreview.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailSenderBadge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailAttachmentStrip.cpp
    )
    target_compile_features(UltraMailMessageListTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailMessageListTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailMessageListTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailMessageListTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailMessageList COMMAND UltraMailMessageListTest)
endif()

# The message pane's body reaches the pane's bottom: an attachment strip with
# nothing in it takes no room. Shows real .eml messages in a window, so it
# runs under Xvfb and skips itself without a DISPLAY. Linked like the UltraMail
# app: the engine (MIME, trace, inline images) before the core.
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailMessagePreviewTest
        MessagePreviewLayoutTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailMessagePreview.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailSenderBadge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailAttachmentStrip.cpp
    )
    target_compile_features(UltraMailMessagePreviewTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailMessagePreviewTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailMessagePreviewTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailMessagePreviewTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailMessagePreview COMMAND UltraMailMessagePreviewTest)
endif()

# The formatting bar: one row, Font and Size following the cursor, and the
# Text | Background colour switch, on a real rich text editor. Runs under
# Xvfb and skips itself without a DISPLAY.
if(ULTRACANVAS_LIBRARY)
    add_executable(UltraMailFormatBarTest
        FormatBarTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailFormatBar.cpp
    )
    target_compile_features(UltraMailFormatBarTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailFormatBarTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailFormatBarTest PRIVATE UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailFormatBarTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailFormatBar COMMAND UltraMailFormatBarTest)
endif()

# The compose window: "Save this email into the Draft folder?" when it is
# closed with something written, and spell checking in its two editors. In a
# real window as well.
if(ULTRACANVAS_LIBRARY AND TARGET UltraCloudUI)
    add_executable(UltraMailComposeWindowTest
        ComposeWindowTest.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailComposeWindow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailFormatBar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailSpellCheck.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui/UltraMailAttachmentStrip.cpp
    )
    target_compile_features(UltraMailComposeWindowTest PRIVATE cxx_std_20)
    target_include_directories(UltraMailComposeWindowTest PRIVATE
                               ${ULTRACANVAS_INCLUDE_DIRS}
                               ${CMAKE_CURRENT_SOURCE_DIR}/../../Apps/UltraMail/ui)
    target_link_libraries(UltraMailComposeWindowTest PRIVATE UltraCloudUI UltraMailEngine ${ULTRACANVAS_LIBRARY})
    if(TARGET fmt::fmt)
        target_link_libraries(UltraMailComposeWindowTest PRIVATE fmt::fmt)
    endif()
    add_test(NAME UltraMailComposeWindow COMMAND UltraMailComposeWindowTest)
endif()
