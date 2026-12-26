// UltraAI/pool/src/OllamaWatch.cpp
// See PoolInternal.h.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "PoolInternal.h"

#include "UltraCanvasPathUtf8.h"

#include <utility>

namespace UltraAI {
namespace pool_detail {

std::string OllamaWatch::Address() {
    // "0.0.0.0:11500", ":11500", "http://127.0.0.1:11500": where the server
    // listens. It is asked on this computer, whatever the host part says.
    std::string port;
    const std::string host = UltraCanvas::GetEnvUtf8("OLLAMA_HOST");
    const size_t colon = host.rfind(':');
    if (colon != std::string::npos) {
        for (size_t i = colon + 1; i < host.size() && host[i] >= '0' && host[i] <= '9'; ++i) port += host[i];
    }
    return "http://127.0.0.1:" + (port.empty() || port.size() > 5 ? std::string("11434") : port);
}

void OllamaWatch::Look(Clock::time_point now, bool ours) {
    if (!transport_ || now < next_) return;
    json said;
    const Error error = Exchange(*transport_, MakeRequest("GET", address_ + "/api/ps", "", nullptr, 1500), said);
    if (!error.IsOk()) {
        known_ = false;
        next_  = now + std::chrono::seconds(15);
        return;
    }
    next_ = now + std::chrono::seconds(2);
    std::map<std::string, std::string> until;
    for (const json& m : List(said, "models")) until[Str(m, "name")] = Str(m, "expires_at");
    if (known_ && !ours) {
        for (const auto& [model, when] : until) {
            const auto before = until_.find(model);
            if (before == until_.end() || before->second != when) used_ = now;
        }
    }
    until_ = std::move(until);
    known_ = true;
}

} // namespace pool_detail
} // namespace UltraAI
