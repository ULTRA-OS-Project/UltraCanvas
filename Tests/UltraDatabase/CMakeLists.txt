# Tests/UltraDatabase/CMakeLists.txt
# Builds the UltraDatabaseTests binary. Enabled by ULTRACANVAS_BUILD_DATABASE_TESTS.

cmake_minimum_required(VERSION 3.16)

set(ULTRADATABASE_TEST_SOURCES
    test_main.cpp
    test_ultradatabase.cpp
    test_numbers.cpp
    test_schema.cpp
    test_batch_cursor.cpp
    test_lifetime.cpp
    test_observer.cpp
    test_mysql.cpp
    test_server.cpp
    test_tunnel.cpp
    test_relay.cpp
    test_encryption.cpp
    test_mssql.cpp
    test_mongo.cpp
    test_async.cpp
    test_duckdb.cpp
)

add_executable(UltraDatabaseTests ${ULTRADATABASE_TEST_SOURCES})

target_compile_features(UltraDatabaseTests PRIVATE cxx_std_20)
# UltraVault: the SQL Server and MongoDB tests hand their password to a
# memory vault, as every server password is handed to the drivers.
target_link_libraries(UltraDatabaseTests PRIVATE UltraDatabase UltraCrypt UltraVault)
target_include_directories(UltraDatabaseTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# DuckDB's own header, where there is one: the driver's declarations of its C
# interface are checked against it (duckdb_abi_check.cpp). Beside the library
# the tests are to use (ULTRADATABASE_DUCKDB_LIBRARY), or installed.
set(_ultradb_duckdb_hints)
if(DEFINED ENV{ULTRADATABASE_DUCKDB_LIBRARY})
    file(TO_CMAKE_PATH "$ENV{ULTRADATABASE_DUCKDB_LIBRARY}" _ultradb_duckdb_library)
    get_filename_component(_ultradb_duckdb_folder "${_ultradb_duckdb_library}" DIRECTORY)
    set(_ultradb_duckdb_hints
        "${_ultradb_duckdb_library}" "${_ultradb_duckdb_folder}" "${_ultradb_duckdb_folder}/../include")
endif()
find_path(ULTRADB_TEST_DUCKDB_INCLUDE duckdb.h HINTS ${_ultradb_duckdb_hints})
if(ULTRADB_TEST_DUCKDB_INCLUDE)
    message(STATUS "  UltraDatabase tests: DuckDB's C interface checked against ${ULTRADB_TEST_DUCKDB_INCLUDE}/duckdb.h")
    target_sources(UltraDatabaseTests PRIVATE duckdb_abi_check.cpp)
    set_source_files_properties(duckdb_abi_check.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${ULTRADB_TEST_DUCKDB_INCLUDE}")
endif()

include(CTest)
add_test(NAME UltraDatabase COMMAND UltraDatabaseTests)

# A connection closed at exit, by a handler registered before the first close
# (test_exit_close.cpp): its own program, since the fault is in the exit.
# MALLOC_CHECK_ / MALLOC_PERTURB_ make glibc abort on a write into freed
# memory instead of exiting by luck; other C libraries ignore them.
add_executable(UltraDatabaseExitClose test_exit_close.cpp)
target_compile_features(UltraDatabaseExitClose PRIVATE cxx_std_20)
target_link_libraries(UltraDatabaseExitClose PRIVATE UltraDatabase)
add_test(NAME UltraDatabaseExitClose COMMAND UltraDatabaseExitClose)
set_tests_properties(UltraDatabaseExitClose PROPERTIES
    ENVIRONMENT "MALLOC_CHECK_=3;MALLOC_PERTURB_=165"
    PASS_REGULAR_EXPRESSION "closed at exit")

# A program that ends with DuckDB in full use, and one that closes its
# databases from an exit handler (test_duckdb_exit.cpp); 77 where there is no
# DuckDB.
add_executable(UltraDatabaseDuckdbExit test_duckdb_exit.cpp)
target_compile_features(UltraDatabaseDuckdbExit PRIVATE cxx_std_20)
target_link_libraries(UltraDatabaseDuckdbExit PRIVATE UltraDatabase)
add_test(NAME UltraDatabaseDuckdbExit COMMAND UltraDatabaseDuckdbExit)
add_test(NAME UltraDatabaseDuckdbExitHandler COMMAND UltraDatabaseDuckdbExit handler)
add_test(NAME UltraDatabaseDuckdbExitBeginning COMMAND UltraDatabaseDuckdbExit beginning)
add_test(NAME UltraDatabaseDuckdbExitWorking COMMAND UltraDatabaseDuckdbExit working)
set_tests_properties(UltraDatabaseDuckdbExit UltraDatabaseDuckdbExitHandler UltraDatabaseDuckdbExitBeginning
                     UltraDatabaseDuckdbExitWorking PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 120)
