# UltraCanvas/include/UltraNet/UltraNetCore.h

- **0.3.1** (2026-11-10) UltraNet_ResolveTunnelProxy: the proxy for a connection that is not the web's, the web's proxy taken where there is no other
- **0.3.0** proxies: the system's by default (UltraNetProxyType::System, the default of UltraNetConfig::proxy), Direct for one request, a PAC address, SOCKS name resolution at the proxy; UltraNet_ResolveProxy decides per URL for every protocol, UltraNet_HostMatchesNoProxy / UltraNet_ParseNoProxyList
- **0.2.3** UltraNetConfig::reuseHttpConnections: the synchronous verbs' per-thread connection pool, off unless an application asks
- **0.2.2** SshHostKeyUnknown, SshHostKeyChanged (UltraNetSsh.h)
- **0.2.1** the abort check is asked by every FTP call, and is the thread's only one (UltraNet_SetThreadFtpCancel is gone)
- **0.2.0** UltraNet_SetThreadAbortCheck: a running HTTP or FTP transfer can be called off from outside it
