## UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbLoader.cpp
## UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbApi.h
On Linux and macOS DuckDB is closed as the main thread's thread-local objects go, before any exit handler: DuckDB 2 builds statics after the handler was registered, and a query still running used them once they were destroyed

## UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbDriver.cpp
CloseAll looks again until nothing is open: a cursor being opened as the program ends has a link of its own

## Tests/UltraDatabase/test_duckdb_exit.cpp
"working": threads that go on running statements and cursors as the program ends

## scripts/ci-fetch-duckdb.sh
DuckDB 2.0.1, whose archives are named and packed otherwise; --previous for 1.5.6
