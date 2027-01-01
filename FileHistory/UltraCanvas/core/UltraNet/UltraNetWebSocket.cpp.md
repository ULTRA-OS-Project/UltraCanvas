# UltraCanvas/core/UltraNet/UltraNetWebSocket.cpp

- **0.5.1** libcurl's handle trusts what the HTTP client trusts (ApplyCaTrust: the Android system roots, the Windows store with best-effort revocation); a failed connect says curl's specific reason
- **0.5.0** UltraNet's own client where libcurl has no WebSockets (macOS through 15, some distributions), and with ULTRANET_WEBSOCKET_CLIENT=own
- **0.4.2** through the proxy setting, as a CONNECT tunnel (UltraNetCurlProxy.h)
- **0.4.1** options.maxMessageBytes: a message past it ends the connection (1009) before it is assembled; the reconnect options, which nothing read, removed
- **0.4.0** PINGs answered; pingIntervalMs pings and notices a silent peer; reads and writes of the one easy handle under one mutex; a frame larger than a read is delivered whole, not as one message per read
- **0.3.0** (Stage 3)
