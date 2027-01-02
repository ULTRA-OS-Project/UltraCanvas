# UltraCanvas/core/UltraNet/UltraNetHttpEasy.cpp

- **0.5.7** (2027-01-02) UltraNetResponse::transferCode, the code of transferError
- **0.5.6** (2026-12-27) a PUT, POST or PATCH without a body says "Content-Length: 0"
- **0.5.5** a proxy's answer to CONNECT is not taken for the server's (onHeaders fired for it)
- **0.5.4** Android: libcurl trusts the platform's roots (CAINFO_BLOB); ApplyCaTrust shared with the WebSocket; a failed transfer says curl's specific reason, not only its error class
- **0.5.3** iOS: no CA file, so libcurl verifies against the system's trust store (SecTrust)
- **0.5.2** the proxy through UltraNet_ResolveProxy (the system's by default; never libcurl's own reading of the environment)
- **0.5.1** the per-thread share is off unless UltraNetConfig:: reuseHttpConnections asks for it, and shares no TLS sessions: a device whose key changed was reached on the old session, and a server restarted between two calls on the old connection
- **0.5.0** ThreadHttpShare / CloseKeptHttpPools: a per-thread connection pool so the synchronous verbs reuse connections
- **0.4.0** OpenBodyFile / ApplyBodyFile: a request body read from a file as it is sent
- **0.3.2** a synchronous transfer ends when its thread's abort check says so (UltraNet_SetThreadAbortCheck)
