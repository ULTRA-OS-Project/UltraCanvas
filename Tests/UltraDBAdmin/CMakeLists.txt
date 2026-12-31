# Tests/UltraDBAdmin/CMakeLists.txt
# UltraDBAdmin's engine - the connection store and its vault, cell
# formatting, the Browse pager, the SQL runner - without a window. Compiles
# the engine sources directly, as Tests/UltraFIBU does, so it runs where the
# UI library cannot be built. Enabled by ULTRACANVAS_BUILD_ULTRADBADMIN_TESTS.
# Version: 0.8.2 - DbAdminSequence.cpp
# Version: 0.8.1 - on Windows the suites are beside the core's DLL, or none of them starts
# Version: 0.8.0 - the DuckDB suite (UltraDBAdminDuckdbTests)
# Version: 0.7.0 - UltraLocalisation: the engine's messages go through Tr
# Version: 0.6.0 - the relay's sign-in in UltraDBAdminRelayTests
# Version: 0.5.0 - the relay program (its listener, UltraNet's WebSocket, the engine through it)
# Version: 0.4.0 - the SSH tunnel program (UltraNet's SSH plug-in, a bastion, both servers)
# Version: 0.3.0 - the schema suite (relations, routines, server), a third
# Version: 0.2.0 - the operations suite, a second program
# Version: 0.1.0
# Author: UltraCanvas Framework / ULTRA OS

cmake_minimum_required(VERSION 3.16)
enable_language(C)

set(_dbadmin ${CMAKE_SOURCE_DIR}/Apps/UltraDBAdmin)
set(_dbadmin_engine
    ${_dbadmin}/engine/DbAdminBlob.cpp
    ${_dbadmin}/engine/DbAdminCompletion.cpp
    ${_dbadmin}/engine/DbAdminCompare.cpp
    ${_dbadmin}/engine/DbAdminConnections.cpp
    ${_dbadmin}/engine/DbAdminDocuments.cpp
    ${_dbadmin}/engine/DbAdminDuckdb.cpp
    ${_dbadmin}/engine/DbAdminDump.cpp
    ${_dbadmin}/engine/DbAdminEditBuffer.cpp
    ${_dbadmin}/engine/DbAdminExport.cpp
    ${_dbadmin}/engine/DbAdminFormat.cpp
    ${_dbadmin}/engine/DbAdminImport.cpp
    ${_dbadmin}/engine/DbAdminJobQueue.cpp
    ${_dbadmin}/engine/DbAdminMonitor.cpp
    ${_dbadmin}/engine/DbAdminOperations.cpp
    ${_dbadmin}/engine/DbAdminPaths.cpp
    ${_dbadmin}/engine/DbAdminRelations.cpp
    ${_dbadmin}/engine/DbAdminRoutines.cpp
    ${_dbadmin}/engine/DbAdminSearch.cpp
    ${_dbadmin}/engine/DbAdminSequence.cpp
    ${_dbadmin}/engine/DbAdminServer.cpp
    ${_dbadmin}/engine/DbAdminSnippets.cpp
    ${_dbadmin}/engine/DbAdminSqlLog.cpp
    ${_dbadmin}/engine/DbAdminSqlRunner.cpp
    ${_dbadmin}/engine/DbAdminSqlScript.cpp
    ${_dbadmin}/engine/DbAdminSqliteTable.cpp
    ${_dbadmin}/engine/DbAdminStructureEdit.cpp
    ${_dbadmin}/engine/DbAdminTablePager.cpp
    ${_dbadmin}/engine/DbAdminValueTypes.cpp
    # The connection list is JSON; the wrapper and the parser it wraps.
    ${CMAKE_SOURCE_DIR}/UltraCanvas/core/DataFormats/UltraCanvasJSON.cpp
    ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson/yyjson.c
)
find_package(Threads REQUIRED)
include(CTest)

# On Windows where the project's DLLs land, as Tests/UltraFIBU does: a program
# finds libUltraCanvas.dll in its own directory, and in build/bin a suite died
# at start with STATUS_DLL_NOT_FOUND (0xc0000135). Elsewhere build/bin.
if(WIN32 AND CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(_dbadmin_bin "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
else()
    set(_dbadmin_bin "${CMAKE_BINARY_DIR}/bin")
endif()

# The engine suite, and the operations suite (the SQL log, operations,
# search, the schema dump, snippets, the console's helpers, the row form's
# types), and the schema suite (relations, routines, the server views):
# four programs over the same sources.
foreach(_suite UltraDBAdminEngineTests UltraDBAdminOperationsTests UltraDBAdminSchemaTests
               UltraDBAdminServersTests UltraDBAdminDuckdbTests)
    add_executable(${_suite} ${_suite}.cpp ${_dbadmin_engine})
    target_compile_features(${_suite} PRIVATE cxx_std_20)
    target_include_directories(${_suite} PRIVATE
        ${_dbadmin}/engine
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
    target_link_libraries(${_suite} PRIVATE UltraDatabase UltraVault UltraLocalisation Threads::Threads)
    set_target_properties(${_suite} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_dbadmin_bin})
endforeach()

add_test(NAME UltraDBAdminEngine COMMAND UltraDBAdminEngineTests
         WORKING_DIRECTORY ${_dbadmin_bin})
add_test(NAME UltraDBAdminOperations COMMAND UltraDBAdminOperationsTests
         WORKING_DIRECTORY ${_dbadmin_bin})
add_test(NAME UltraDBAdminSchema COMMAND UltraDBAdminSchemaTests
         WORKING_DIRECTORY ${_dbadmin_bin})
# SQL Server and MongoDB: the dialect and the JSON helpers always, the live
# parts against ULTRADB_TEST_MSSQL_* / ULTRADB_TEST_MONGO_* servers.
add_test(NAME UltraDBAdminServers COMMAND UltraDBAdminServersTests
         WORKING_DIRECTORY ${_dbadmin_bin})
# DuckDB: the plans and definitions always, the live parts where its library
# is found (ULTRADATABASE_DUCKDB_LIBRARY; ULTRADB_TEST_DUCKDB_REQUIRED).
add_test(NAME UltraDBAdminDuckdb COMMAND UltraDBAdminDuckdbTests
         WORKING_DIRECTORY ${_dbadmin_bin})

# Connections through a real SSH tunnel: the store, UltraDatabase's tunnel
# and UltraNet's SSH plug-in together, so it links UltraNet and runs where the
# plug-in is built. Against a bastion and two servers named by the
# environment (UltraDBAdminTunnelTests.cpp); without them it skips.
if(TARGET UltraNet AND TARGET UltraNetSshPlugin)
    add_executable(UltraDBAdminTunnelTests UltraDBAdminTunnelTests.cpp ${_dbadmin_engine})
    target_compile_features(UltraDBAdminTunnelTests PRIVATE cxx_std_20)
    target_include_directories(UltraDBAdminTunnelTests PRIVATE
        ${_dbadmin}/engine
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
    target_link_libraries(UltraDBAdminTunnelTests PRIVATE UltraDatabase UltraVault UltraNet UltraLocalisation Threads::Threads)
    add_dependencies(UltraDBAdminTunnelTests UltraNetSshPlugin)
    target_compile_definitions(UltraDBAdminTunnelTests PRIVATE
        ULTRADBADMIN_TEST_SSH_PLUGIN_DIR="$<TARGET_FILE_DIR:UltraNetSshPlugin>")
    set_target_properties(UltraDBAdminTunnelTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_dbadmin_bin})
    add_test(NAME UltraDBAdminTunnel COMMAND UltraDBAdminTunnelTests
             WORKING_DIRECTORY ${_dbadmin_bin})
endif()

# Through the relay end to end (UltraDBAdminRelayTests.cpp): the relay's
# configuration and WebSocket listener (Apps/UltraDBAdmin/relay) on a free
# port, a WebSocket client of the test's own as the transport (UltraNet's
# needs a libcurl with WebSockets, which not every runner has), the engine on
# a relay connection; PostgreSQL where the environment names one.
if(TARGET UltraNet AND UNIX AND NOT EMSCRIPTEN)
    add_executable(UltraDBAdminRelayTests UltraDBAdminRelayTests.cpp
        ${_dbadmin}/relay/RelayConfig.cpp
        ${_dbadmin}/relay/RelayWebSocket.cpp
        ${_dbadmin_engine})
    target_compile_features(UltraDBAdminRelayTests PRIVATE cxx_std_20)
    target_include_directories(UltraDBAdminRelayTests PRIVATE
        ${_dbadmin}/engine
        ${CMAKE_SOURCE_DIR}/UltraCanvas/include
        ${CMAKE_SOURCE_DIR}/UltraCanvas/third_party/yyjson)
    target_link_libraries(UltraDBAdminRelayTests PRIVATE UltraDatabase UltraVault UltraNet UltraLocalisation Threads::Threads)
    set_target_properties(UltraDBAdminRelayTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${_dbadmin_bin})
    # The OpenID Connect sign-in, where the relay itself has it. The relay
    # checks signatures through UltraCrypt; the test makes its tokens with
    # OpenSSL directly - a signer independent of the code it checks.
    find_package(OpenSSL 3 QUIET COMPONENTS Crypto)
    if(OpenSSL_FOUND AND ULTRACANVAS_CRYPT_HAS_OPENSSL AND TARGET uc-yyjson)
        target_sources(UltraDBAdminRelayTests PRIVATE ${_dbadmin}/relay/RelaySignIn.cpp)
        target_link_libraries(UltraDBAdminRelayTests PRIVATE UltraCrypt OpenSSL::Crypto uc-yyjson)
        target_compile_definitions(UltraDBAdminRelayTests PRIVATE ULTRADBADMIN_RELAY_SIGNIN=1)
    endif()
    add_test(NAME UltraDBAdminRelay COMMAND UltraDBAdminRelayTests
             WORKING_DIRECTORY ${_dbadmin_bin})
endif()
