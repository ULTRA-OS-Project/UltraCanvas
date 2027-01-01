# UltraCanvas/include/UltraNet/UltraNetWebSocket.h

- **0.5.0** UltraNet's own client where libcurl has no WebSockets: UltraNet_WebSocketConnect connects on every system
- **0.4.1** maxMessageBytes (the incoming message's limit, 64 MB) in place of maxFrameSize, which nothing read; autoReconnect, maxReconnectAttempts and reconnectDelayMs removed (nothing read them either - an owner reconnects on onClose / onError)
- **0.4.0** pingIntervalMs pings and notices a silent peer; the server's PINGs are answered
- **0.3.0** (Stage 3)
