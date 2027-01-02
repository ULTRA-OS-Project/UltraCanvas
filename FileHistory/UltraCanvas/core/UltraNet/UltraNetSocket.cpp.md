# UltraCanvas/core/UltraNet/UltraNetSocket.cpp

- **0.5.1** (2026-11-17) a TCP connection tries every address the name resolves to, in order ("localhost" as ::1 then 127.0.0.1; a server's IPv6 address unreachable)
- **0.5.0** no SIGPIPE on a write to a closed connection (MSG_NOSIGNAL, SO_NOSIGPIPE); a receive that waited out its time answers Timeout, a broken connection ConnectionReset / ReceiveFailed, a closed one Ok with no bytes
- **0.4.0** a TCP connection through a proxy: SOCKS 5, SOCKS 4 / 4a and an HTTP CONNECT tunnel (UltraNet_TcpOpen); UltraNet_SocketDetach
- **0.3.0** (Stage 3)
