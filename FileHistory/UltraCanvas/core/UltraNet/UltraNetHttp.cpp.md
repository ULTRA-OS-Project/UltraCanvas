# UltraCanvas/core/UltraNet/UltraNetHttp.cpp

- **0.5.1** not for a request that pins a key or reads the server's certificate (PoolFor): a TLS session resumed from the pool shows no certificate, so trust on first use could not learn it
- **0.5.0** every synchronous transfer attaches this thread's connection pool (ThreadHttpShare), so a run of calls reuses the connection instead of a handshake each
- **0.4.0** a body sent from a file as it goes (bodyFilePath)
- **0.3.0** (Stage 2)
