// UltraAI/adapters/_shared/include/UltraAIUltraNetTransport.h
// ITransport backed by UltraNet (UltraNet_HttpRequest /
// UltraNet_SseStreamAsync). Only available when the UltraAI module is
// built with ULTRAAI_USE_ULTRANET=ON and the UltraNet target is visible;
// the header guards itself so including it unconditionally is safe.
//
// What an adapter sends through it is the user's own use of AI and is marked
// as such (UltraAIOwnUse.h) for as long as the exchange runs.
// Version: 0.4.0 - OwnUse is marked; UltraNetTransport(false) for exchanges that ask no AI
// Version: 0.3.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#ifdef ULTRAAI_HAS_ULTRANET

#include "UltraAITransport.h"

namespace UltraAI {

class UltraNetTransport : public ITransport {
public:
    // `asksAI` false: what goes through here is no question to an AI (a
    // download, a health check, the pool's own protocol) and does not count
    // as use. One made inside an OwnUse::LentScope does not count either.
    explicit UltraNetTransport(bool asksAI = true);

    TransportResponse Request(const TransportRequest& request,
                              Error* outError) override;

    // Callbacks fire on the UltraNet curl_multi worker thread — see
    // Docs/UltraNetIntegration.md §5 for the rules. When the server answers
    // an SSE request with an HTTP error status, no events fire and
    // onComplete receives MapHttpStatus(status).
    CancelFn SseStream(const TransportRequest& request,
                       SseEventCallback onEvent,
                       SseCompleteCallback onComplete) override;

    // Backed by UltraNet_HttpRequestAsync with an onDataChunk sink, so
    // chunks fire on the curl_multi worker thread as libcurl receives them.
    CancelFn ByteStream(const TransportRequest& request,
                        ByteChunkCallback onChunk,
                        SseCompleteCallback onComplete) override;

    // Backed by UltraNet_WebSocketConnect. http(s) URLs are upgraded to
    // ws(s) automatically. UltraNet dispatches WebSocket events through one
    // process-wide callback bag, so the transport installs a dispatcher
    // that routes by handle and chains anything it does not own to the bag
    // that was installed before it — an application keeping its own
    // WebSocket callbacks keeps receiving its connections' events.
    CancelFn WebSocketStream(const TransportRequest& request,
                             WsMessageCallback onMessage,
                             WsCompleteCallback onComplete) override;

private:
    // The mark of an exchange: held by it, null when it does not count. A GET
    // lists models or looks after a job, so only the others do.
    std::shared_ptr<void> Mark(const std::string& method) const;

    bool asksAI_;
};

} // namespace UltraAI

#endif // ULTRAAI_HAS_ULTRANET
