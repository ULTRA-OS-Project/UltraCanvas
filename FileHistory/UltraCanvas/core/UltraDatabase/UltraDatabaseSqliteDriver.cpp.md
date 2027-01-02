# UltraCanvas/core/UltraDatabase/UltraDatabaseSqliteDriver.cpp

- **0.5.0** a Cancel ends a wait for another connection's lock too, answering Cancelled (sqlite3_interrupt reaches only a statement that runs)
- **0.4.0** a connection with an encryptionKey opens through the encrypting VFS
- **0.3.2** a statement that changes no rows reports none, not the last INSERT's
- **0.3.0**
