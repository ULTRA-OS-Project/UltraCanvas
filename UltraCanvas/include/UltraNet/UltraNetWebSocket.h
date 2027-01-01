// include/UltraNet/UltraNetWebSocket.h
// WebSocket client surface (ws:// and wss://). On libcurl's native curl_ws_*
// API where the libcurl in use has WebSockets, and on UltraNet's own client
// (RFC 6455 on UltraNet's sockets and TLS) where it has not - Apple's own
// libcurl lists no ws through macOS 15, and some distributions' builds leave
// it out. The surface is the same on both: a caller need not know which.
// What differs is where a wss:// certificate is verified: libcurl's client
// against libcurl's roots, the own client as UltraNet_TlsWrap does (the
// system's roots, UltraNet_TlsSetCABundle, UltraNet_TlsAddTrustedCert) - and
// a proxy reached over TLS (Https), which only libcurl's client goes through.
// ULTRANET_WEBSOCKET_CLIENT=own in the environment takes the own client where
// libcurl would do too.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraNetCore.h"
#include "UltraNetHttp.h"   // UltraNetHttpHeaders

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

enum class UltraNetWebSocketState {
    Connecting,
    Open,
    Closing,
    Closed,
    Error
};

struct UltraNetWebSocketOptions {
    UltraNetHttpHeaders headers;
    std::vector<std::string> subprotocols;
    int connectTimeoutMs = 10000;
    // The client PINGs every pingIntervalMs (0: never), and a peer that sends
    // nothing at all - not even the PONG - for two intervals is taken as gone:
    // onError once and the state Closed, so the owner can reconnect. The
    // server's PINGs are answered either way.
    int pingIntervalMs = 0;
    // The largest message accepted from the other side, in bytes (0: no
    // limit). A message is assembled from however many reads it takes; one
    // that grows past this ends the connection - close 1009, "message too
    // big", and onError once - before the memory is spent. Reconnecting is the
    // owner's: on onClose / onError it connects again (a handle is one
    // connection).
    std::size_t maxMessageBytes = 64 * 1024 * 1024;
    bool verifyTls = true;

    static UltraNetWebSocketOptions Default() { return {}; }
};

// ============================================================================
// Connection lifecycle
// ============================================================================
UltraNetHandle UltraNet_WebSocketConnect(
    const std::string& url,
    const UltraNetWebSocketOptions& options = UltraNetWebSocketOptions::Default());

UltraNetResult UltraNet_WebSocketSendText(
    UltraNetHandle handle,
    const std::string& message);

UltraNetResult UltraNet_WebSocketSendBinary(
    UltraNetHandle handle,
    const std::vector<uint8_t>& data);

UltraNetResult UltraNet_WebSocketPing(
    UltraNetHandle handle,
    const std::vector<uint8_t>& payload = {});

UltraNetResult UltraNet_WebSocketClose(
    UltraNetHandle handle,
    int code = 1000,
    const std::string& reason = "");

bool                   UltraNet_WebSocketIsOpen(UltraNetHandle handle);
UltraNetWebSocketState UltraNet_WebSocketGetState(UltraNetHandle handle);

// ============================================================================
// Global callback bag — assignable by the application, dispatched by the
// per-connection receiver thread. (Mirrors the master registry's "WebSocket
// Callbacks" section. Per-connection handlers can be implemented on top by
// dispatching on the UltraNetHandle argument.)
// ============================================================================
struct UltraNetWebSocketCallbacks {
    std::function<void(UltraNetHandle)>                                       onOpen;
    std::function<void(UltraNetHandle, const std::string&)>                   onText;
    std::function<void(UltraNetHandle, const std::vector<uint8_t>&)>          onBinary;
    std::function<void(UltraNetHandle, int, const std::string&)>              onClose;
    std::function<void(UltraNetHandle, const std::vector<uint8_t>&)>          onPing;
    std::function<void(UltraNetHandle, const std::vector<uint8_t>&)>          onPong;
    std::function<void(UltraNetHandle, const std::string&)>                   onError;
};

// Replace the global callback bag. Returns the previous bag.
UltraNetWebSocketCallbacks UltraNet_WebSocketSetCallbacks(
    const UltraNetWebSocketCallbacks& cb);
UltraNetWebSocketCallbacks UltraNet_WebSocketGetCallbacks();
