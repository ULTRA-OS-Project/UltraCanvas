# Tests/UltraIM/CMakeLists.txt
# Builds UltraIMTests and the provider module it loads. In-tree only:
# enabled by ULTRACANVAS_BUILD_ULTRAIM_TESTS, links UltraIM (the module's
# home: the shared core, or the archive under a static core).

add_library(UltraIMTestProviderModule MODULE TestProviderModule.cpp)
set_target_properties(UltraIMTestProviderModule PROPERTIES
    OUTPUT_NAME "ultraim_moduletest"
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/modules)
target_compile_features(UltraIMTestProviderModule PRIVATE cxx_std_20)
target_link_libraries(UltraIMTestProviderModule PRIVATE UltraIM)
# Beside it, two the host must refuse: one from before the version check,
# one built for another version (StaleProviderModules.cpp).
foreach(_stale v1 other)
    string(TOUPPER "${_stale}" _stale_define)
    add_library(UltraIMStaleProviderModule_${_stale} MODULE StaleProviderModules.cpp)
    set_target_properties(UltraIMStaleProviderModule_${_stale} PROPERTIES
        OUTPUT_NAME "ultraim_stale_${_stale}"
        PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/modules)
    target_compile_features(UltraIMStaleProviderModule_${_stale} PRIVATE cxx_std_20)
    target_compile_definitions(UltraIMStaleProviderModule_${_stale} PRIVATE ULTRAIM_STALE_${_stale_define})
    target_link_libraries(UltraIMStaleProviderModule_${_stale} PRIVATE UltraIM)
endforeach()

add_executable(UltraIMTests UltraIMTests.cpp)
target_compile_features(UltraIMTests PRIVATE cxx_std_20)
target_link_libraries(UltraIMTests PRIVATE UltraIM)
target_compile_definitions(UltraIMTests PRIVATE
    ULTRAIM_TEST_MODULE_DIR="$<TARGET_FILE_DIR:UltraIMTestProviderModule>")
add_dependencies(UltraIMTests UltraIMTestProviderModule UltraIMStaleProviderModule_v1
                 UltraIMStaleProviderModule_other)
add_test(NAME UltraIMTests COMMAND UltraIMTests)

# ChatCube Direct: envelope and store units always; the end-to-end part
# starts the relay from Server/ChatCubeRelay with the python3 it finds and
# skips when that python has no fastapi / uvicorn / cryptography.
if(TARGET UltraIMDirectCore)
    # DirectSecurityTests: against a stranger, a member of a group, the relay's
    # operator and whoever reads the disk. DirectSessionTests: every message's
    # own key - what stays closed once a device or a key is taken.
    # DirectDeviceTests: the devices of an ID, in a list only the ID signs.
    # DirectLargeFileTests: files too large for the relay, by way of a storage.
    # DirectLinkTests: how a direct link between two devices comes about.
    foreach(_direct_test DirectProviderTests DirectSecurityTests DirectSessionTests DirectDeviceTests
                         DirectLargeFileTests DirectLinkTests)
        add_executable(${_direct_test} ${_direct_test}.cpp)
        target_compile_features(${_direct_test} PRIVATE cxx_std_20)
        target_link_libraries(${_direct_test} PRIVATE UltraIMDirectCore)
        target_compile_definitions(${_direct_test} PRIVATE
            ULTRAIM_RELAY_DIR="${CMAKE_SOURCE_DIR}/Server/ChatCubeRelay"
            ULTRAIM_NET_PLUGIN_DIR="${CMAKE_BINARY_DIR}/Plugins/UltraNet")
        if(NOT _direct_test STREQUAL "DirectDeviceTests")
            add_test(NAME ${_direct_test} COMMAND ${_direct_test})
            set_tests_properties(${_direct_test} PROPERTIES TIMEOUT 300)
        endif()
    endforeach()
    # DirectDeviceTests end to end takes longer than a test may (five minutes
    # on a build machine): it runs in seven goes, a test each. The program
    # says which parts a go holds, and refuses a part that is in none.
    # "DirectDeviceTests" itself is the first, with the units Windows runs.
    foreach(_go devices:DirectDeviceTests links:DirectDeviceLinkTests history:DirectDeviceHistoryTests
                files:DirectDeviceFileTests twin:DirectDeviceTwinTests end:DirectDeviceEndTests
                email:DirectDeviceEmailTests)
        string(REPLACE ":" ";" _go "${_go}")
        list(GET _go 0 _go_name)
        list(GET _go 1 _go_test)
        add_test(NAME ${_go_test} COMMAND DirectDeviceTests go:${_go_name})
        set_tests_properties(${_go_test} PROPERTIES TIMEOUT 300)
    endforeach()
    if(TARGET UltraNetMdnsPlugin)
        add_dependencies(DirectProviderTests UltraNetMdnsPlugin)
    endif()
endif()

# Matrix: against a real homeserver, Synapse, which matrix_test_server.py
# starts with the python in ULTRAIM_MATRIX_PYTHON (else python3); skips when
# that python has no matrix-synapse.
if(TARGET UltraIMMatrixCore)
    # The encryption on its own, no homeserver: canonical JSON, vodozemac
    # through the shim, the key store, room-key export files.
    add_executable(MatrixCryptoTests MatrixCryptoTests.cpp)
    target_compile_features(MatrixCryptoTests PRIVATE cxx_std_20)
    target_link_libraries(MatrixCryptoTests PRIVATE UltraIMMatrixCore)
    add_test(NAME MatrixCryptoTests COMMAND MatrixCryptoTests)

    add_executable(MatrixProviderTests MatrixProviderTests.cpp)
    target_compile_features(MatrixProviderTests PRIVATE cxx_std_20)
    target_link_libraries(MatrixProviderTests PRIVATE UltraIMMatrixCore)
    target_compile_definitions(MatrixProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MatrixProviderTests COMMAND MatrixProviderTests)
    set_tests_properties(MatrixProviderTests PROPERTIES TIMEOUT 300)
endif()

# Mastodon: against mastodon_fake_server.py, a small Mastodon in memory
# (standard-library python3); skips without python3.
if(TARGET UltraIMMastodonCore)
    add_executable(MastodonProviderTests MastodonProviderTests.cpp)
    target_compile_features(MastodonProviderTests PRIVATE cxx_std_20)
    target_link_libraries(MastodonProviderTests PRIVATE UltraIMMastodonCore)
    target_compile_definitions(MastodonProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MastodonProviderTests COMMAND MastodonProviderTests)
    set_tests_properties(MastodonProviderTests PROPERTIES TIMEOUT 300)
endif()

# Mattermost: against mattermost_fake_server.py, a small Mattermost in memory
# (standard-library python3); skips without python3.
if(TARGET UltraIMMattermostCore)
    add_executable(MattermostProviderTests MattermostProviderTests.cpp)
    target_compile_features(MattermostProviderTests PRIVATE cxx_std_20)
    target_link_libraries(MattermostProviderTests PRIVATE UltraIMMattermostCore)
    target_compile_definitions(MattermostProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MattermostProviderTests COMMAND MattermostProviderTests)
    set_tests_properties(MattermostProviderTests PROPERTIES TIMEOUT 300)
endif()

# Zulip: against zulip_fake_server.py, a small Zulip in memory
# (standard-library python3); skips without python3.
if(TARGET UltraIMZulipCore)
    add_executable(ZulipProviderTests ZulipProviderTests.cpp)
    target_compile_features(ZulipProviderTests PRIVATE cxx_std_20)
    target_link_libraries(ZulipProviderTests PRIVATE UltraIMZulipCore)
    target_compile_definitions(ZulipProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME ZulipProviderTests COMMAND ZulipProviderTests)
    set_tests_properties(ZulipProviderTests PROPERTIES TIMEOUT 300)
endif()

# Signal: against signal_fake_daemon.py, a stand-in for signal-cli's HTTP
# JSON-RPC daemon (standard-library python3); skips without python3.
if(TARGET UltraIMSignalCore)
    add_executable(SignalProviderTests SignalProviderTests.cpp)
    target_compile_features(SignalProviderTests PRIVATE cxx_std_20)
    target_link_libraries(SignalProviderTests PRIVATE UltraIMSignalCore)
    target_compile_definitions(SignalProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME SignalProviderTests COMMAND SignalProviderTests)
    set_tests_properties(SignalProviderTests PROPERTIES TIMEOUT 300)
endif()

# The Signal provider's daemon process on its own - started, given its
# environment and arguments, logged, stopped with what it started: the one
# part of the provider written per platform, and the only Signal test that
# runs on Windows (the test is its own child program; no python).
if(TARGET UltraIMSignalCore)
    add_executable(SignalDaemonTests SignalDaemonTests.cpp)
    target_compile_features(SignalDaemonTests PRIVATE cxx_std_20)
    target_link_libraries(SignalDaemonTests PRIVATE UltraIMSignalCore)
    if(WIN32)
        target_link_libraries(SignalDaemonTests PRIVATE shell32)   # CommandLineToArgvW
    endif()
    add_test(NAME SignalDaemonTests COMMAND SignalDaemonTests)
    set_tests_properties(SignalDaemonTests PROPERTIES TIMEOUT 120)
endif()

# XMPP: against xmpp_fake_server.py, a small XMPP server over WebSocket
# (standard-library python3); skips without python3.
if(TARGET UltraIMXmppCore)
    add_executable(XmppProviderTests XmppProviderTests.cpp)
    target_compile_features(XmppProviderTests PRIVATE cxx_std_20)
    target_link_libraries(XmppProviderTests PRIVATE UltraIMXmppCore)
    target_compile_definitions(XmppProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME XmppProviderTests COMMAND XmppProviderTests)
    set_tests_properties(XmppProviderTests PROPERTIES TIMEOUT 300)
endif()

# IRC: against irc_fake_server.py, a small IRCv3 server (standard-library
# python3, plain and TLS); skips without python3.
if(TARGET UltraIMIrcCore)
    add_executable(IrcProviderTests IrcProviderTests.cpp)
    target_compile_features(IrcProviderTests PRIVATE cxx_std_20)
    target_link_libraries(IrcProviderTests PRIVATE UltraIMIrcCore)
    target_compile_definitions(IrcProviderTests PRIVATE ULTRAIM_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME IrcProviderTests COMMAND IrcProviderTests)
    set_tests_properties(IrcProviderTests PROPERTIES TIMEOUT 300)
endif()

# Telegram: the provider against FakeTdJson (a libtdjson stand-in holding a
# small Telegram in memory, built here), and its requests against the real
# TDLib - the one the configure step fetched into Plugins/UltraIM/tdlib, or
# the one ULTRAIM_TDJSON_PATH names (TelegramTdlibTests skips with neither).
if(TARGET UltraIMTelegramCore)
    add_library(FakeTdJson SHARED FakeTdJson.cpp)
    target_compile_features(FakeTdJson PRIVATE cxx_std_20)
    target_link_libraries(FakeTdJson PRIVATE UltraIM)    # (the core: its JSON)
    set_target_properties(FakeTdJson PROPERTIES
        OUTPUT_NAME "faketdjson"
        # Not in modules/: UltraIMTests loads every library there as a provider.
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake-tdjson
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake-tdjson)

    add_executable(TelegramProviderTests TelegramProviderTests.cpp)
    target_compile_features(TelegramProviderTests PRIVATE cxx_std_20)
    target_link_libraries(TelegramProviderTests PRIVATE UltraIMTelegramCore)
    target_compile_definitions(TelegramProviderTests PRIVATE ULTRAIM_TEST_FAKE_TDJSON="$<TARGET_FILE:FakeTdJson>")
    add_dependencies(TelegramProviderTests FakeTdJson)
    # Under a static core (ULTRACANVAS_BUILD_SHARED=OFF) libfaketdjson holds no
    # copy of the core's JSON it is written with: it resolves those symbols
    # against the executable that loads it, so the executable exports them -
    # the ENABLE_EXPORTS every other module host sets. Without it the library
    # did not load ("undefined symbol: UltraCanvas::JSONValue::Set") and every
    # check of the suite failed. (macOS needs the undefined symbols allowed
    # at the library's own link too; a shared core is linked and needs
    # neither.)
    if(NOT ULTRACANVAS_BUILD_SHARED)
        set_target_properties(TelegramProviderTests PROPERTIES ENABLE_EXPORTS ON)
        if(APPLE)
            set_target_properties(FakeTdJson PROPERTIES LINK_FLAGS "-undefined dynamic_lookup")
        endif()
    endif()
    add_test(NAME TelegramProviderTests COMMAND TelegramProviderTests)
    # (300 as the other providers' suites: it runs on the macOS Intel row too,
    # whose runner is several times slower than the rest.)
    set_tests_properties(TelegramProviderTests PROPERTIES TIMEOUT 300)

    add_executable(TelegramTdlibTests TelegramTdlibTests.cpp)
    target_compile_features(TelegramTdlibTests PRIVATE cxx_std_20)
    target_link_libraries(TelegramTdlibTests PRIVATE UltraIMTelegramCore)
    target_compile_definitions(TelegramTdlibTests PRIVATE ULTRAIM_TEST_TDJSON_DEFAULT="${ULTRAIM_TDLIB_LIBRARY}")
    add_test(NAME TelegramTdlibTests COMMAND TelegramTdlibTests)
    set_tests_properties(TelegramTdlibTests PROPERTIES TIMEOUT 180)
endif()
