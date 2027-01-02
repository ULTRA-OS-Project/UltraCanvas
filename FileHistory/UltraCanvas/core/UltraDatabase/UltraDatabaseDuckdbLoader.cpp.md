# UltraCanvas/core/UltraDatabase/UltraDatabaseDuckdbLoader.cpp

- **0.1.1** (2027-01-02) On Linux and macOS DuckDB is closed as the main thread's thread-local objects go, before any exit handler: DuckDB 2 builds statics after the handler was registered, and a query still running used them once they were destroyed
- **0.1.0**
