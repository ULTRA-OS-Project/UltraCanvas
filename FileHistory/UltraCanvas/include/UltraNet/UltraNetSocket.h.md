# UltraCanvas/include/UltraNet/UltraNetSocket.h

- **0.5.1** (2026-11-17) a connection tries every address of the name in turn
- **0.5.0** sends never raise SIGPIPE; a receive tells a timeout (Timeout) from a broken connection (ConnectionReset / ReceiveFailed) and a closed one (Ok, no bytes) - over TLS as well
- **0.4.0** a TCP connection through a proxy (UltraNetSocketOptions::proxy / useProxySetting: SOCKS 5, 4, 4a or an HTTP CONNECT tunnel), UltraNet_TcpOpen with the reason, UltraNet_SocketDetach
- **0.3.0** (Stage 3)
