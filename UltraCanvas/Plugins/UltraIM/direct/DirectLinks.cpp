// Plugins/UltraIM/direct/DirectLinks.cpp
// ChatCube Direct - one WebRTC data channel per device of a contact
// Version: 0.2.3 - CloseAll waits for a message that is just being handled
// Version: 0.2.2 - an offer that reached nobody is made anew when the other device offers; no link ends another
// Version: 0.2.1 - GiveUp
// Version: 0.2.0 - a link is between two devices (see DirectLinks.h)
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DirectLinks.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraRTC/UltraRTCCore.h"

#include <algorithm>
#include <chrono>

namespace UltraIMDirect {

namespace {

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

const char* SdpTypeName(UltraRtcSdpType type) {
    return type == UltraRtcSdpType::Answer ? "answer" : "offer";
}

} // namespace

void LinkManager::SetLocalUserId(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    localUserId_ = userId;
}

void LinkManager::SetIceServers(const std::vector<UltraRtcIceServer>& servers) {
    std::lock_guard<std::mutex> lock(mutex_);
    iceServers_ = servers;
}

UltraRtcPeerEventCallback LinkManager::MakeHandler(const std::string& peerId, const std::string& session) {
    std::shared_ptr<Callers> callers;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callers = callers_;
    }
    return [this, callers, peerId, session](const UltraRtcPeerEvent& event) {
        {
            std::lock_guard<std::mutex> lock(callers->mutex);
            if (callers->closed) return;
            callers->inside.push_back(std::this_thread::get_id());
        }
        struct Leave {
            Callers& callers;
            ~Leave() {
                std::lock_guard<std::mutex> lock(callers.mutex);
                callers.inside.erase(std::find(callers.inside.begin(), callers.inside.end(), std::this_thread::get_id()));
                callers.left.notify_all();
            }
        } leave{*callers};
        OnPeerEvent(peerId, session, event);
    };
}

std::string LinkManager::AddLink(const std::string& peerId, const std::string& session, bool mine) {
    Link link;
    link.peerId = peerId;
    link.session = session;
    link.mine = mine;
    link.startedMs = NowMs();
    links_[peerId] = link;
    return session;
}

bool LinkManager::StartPeer(const std::string& peerId, const std::string& session, UltraRtcHandle& outPeer) {
    outPeer = UltraRtcInvalidHandle;
    UltraRtcPeerConfig config;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config.iceServers = iceServers_;
    }
    if (!UltraRtc_CreatePeer(config, MakeHandler(peerId, session), outPeer)) {
        Drop(peerId, session, true);
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(peerId);
        if (it != links_.end() && it->second.session == session) {
            it->second.peer = outPeer;
            return true;
        }
    }
    UltraRtc_ClosePeer(outPeer);
    outPeer = UltraRtcInvalidHandle;
    return false;
}

void LinkManager::Ensure(const std::string& peerId) {
    std::string session;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (links_.count(peerId) || localUserId_.empty() || peerId == localUserId_) return;
        session = AddLink(peerId, UltraIM_NewClientMessageId(), true);
    }
    Offer(peerId, session);
}

void LinkManager::Offer(const std::string& peerId, const std::string& session) {
    UltraRtcHandle peer = UltraRtcInvalidHandle;
    if (!StartPeer(peerId, session, peer)) return;
    if (beforeChannel) beforeChannel(peerId);
    // Opening the channel produces the offer (auto-negotiation).
    UltraRtcHandle channel = UltraRtcInvalidHandle;
    if (!UltraRtc_CreateDataChannel(peer, "chatcube", UltraRtcDataChannelInit(), channel)) {
        Drop(peerId, session, true);
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = links_.find(peerId);
    if (it != links_.end() && it->second.session == session) it->second.channel = channel;
}

void LinkManager::HandleSignal(const std::string& from, const std::string& kind,
                               const std::string& session, const std::string& data) {
    UltraCanvas::JSONParseResult parsed;
    UltraCanvas::JSONValue payload = UltraCanvas::JSON::Parse(data.empty() ? "{}" : data, &parsed);

    if (kind == "offer") {
        UltraRtcHandle peer = UltraRtcInvalidHandle, replaced = UltraRtcInvalidHandle;
        std::string again;
        bool start = true;
        {
            // Whatever takes the place of the link that was here takes it
            // under the one lock: a link begun in between would get this
            // offer for its own.
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = links_.find(from);
            if (it != links_.end() && it->second.session == session) {
                peer = it->second.peer;
                start = false;
            } else if (it != links_.end() && it->second.mine && !it->second.open && localUserId_ < from) {
                // Both sides offered at once: the smaller address keeps its
                // own. The other one had not got it when it made this: it is
                // on its way, or it went out before that device was there to
                // hear it, and then nobody will ever answer it. So it is made
                // anew: the device is there now, takes the later of the two
                // (its own address is the larger one), and answers that. One
                // that has not gone out yet needs none of this.
                if (!it->second.offered) return;
                replaced = it->second.peer;
                again = AddLink(from, UltraIM_NewClientMessageId(), true);
            } else {
                if (it != links_.end()) replaced = it->second.peer;
                AddLink(from, session, false);
            }
        }
        if (replaced != UltraRtcInvalidHandle) UltraRtc_ClosePeer(replaced);
        if (!again.empty()) {
            Offer(from, again);
            return;
        }
        if (start && !StartPeer(from, session, peer)) return;
        if (peer == UltraRtcInvalidHandle) return;
        // A remote offer produces our answer (auto-negotiation).
        if (!UltraRtc_SetRemoteDescription(peer, UltraRtcSdpType::Offer, payload["sdp"].GetString()))
            Drop(from, session, true);
        return;
    }

    UltraRtcHandle peer = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(from);
        if (it == links_.end() || it->second.session != session) return;   // a stale link
        peer = it->second.peer;
    }
    if (peer == UltraRtcInvalidHandle) return;
    if (kind == "answer") {
        if (!UltraRtc_SetRemoteDescription(peer, UltraRtcSdpType::Answer, payload["sdp"].GetString()))
            Drop(from, session, true);
    } else if (kind == "ice") {
        UltraRtc_AddIceCandidate(peer, payload["candidate"].GetString(), payload["mid"].GetString());
    } else if (kind == "hangup") {
        Drop(from, session, true);
    }
}

void LinkManager::OnPeerEvent(const std::string& peerId, const std::string& session, const UltraRtcPeerEvent& event) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(peerId);
        if (it == links_.end() || it->second.session != session) return;
        if (event.type == UltraRtcPeerEventType::DataChannel && it->second.channel == UltraRtcInvalidHandle)
            it->second.channel = event.channel;
    }
    switch (event.type) {
        case UltraRtcPeerEventType::LocalDescription: {
            UltraCanvas::JSONValue p = UltraCanvas::JSONValue::MakeObject();
            p.Set("sdp", UltraCanvas::JSONValue(event.sdp));
            if (sendSignal) sendSignal(peerId, SdpTypeName(event.sdpType), session, UltraCanvas::JSON::Serialize(p));
            // Said once it has gone: an offer that comes in before that was
            // made by a device that is there, and will hear ours.
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = links_.find(peerId);
            if (it != links_.end() && it->second.session == session) it->second.offered = it->second.mine;
            break;
        }
        case UltraRtcPeerEventType::IceCandidate: {
            UltraCanvas::JSONValue p = UltraCanvas::JSONValue::MakeObject();
            p.Set("candidate", UltraCanvas::JSONValue(event.candidate));
            p.Set("mid", UltraCanvas::JSONValue(event.sdpMid));
            if (sendSignal) sendSignal(peerId, "ice", session, UltraCanvas::JSON::Serialize(p));
            break;
        }
        case UltraRtcPeerEventType::DataChannelOpen: {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = links_.find(peerId);
                if (it == links_.end() || it->second.session != session) return;
                it->second.open = true;
            }
            if (onOpen) onOpen(peerId);
            break;
        }
        case UltraRtcPeerEventType::DataChannelMessage:
            if (!event.isBinary && onMessage) onMessage(peerId, event.text);
            break;
        case UltraRtcPeerEventType::DataChannelClose:
            Drop(peerId, session, true);
            break;
        case UltraRtcPeerEventType::ConnectionStateChange:
            if (event.connectionState == UltraRtcConnectionState::Failed ||
                event.connectionState == UltraRtcConnectionState::Closed ||
                event.connectionState == UltraRtcConnectionState::Disconnected)
                Drop(peerId, session, true);
            break;
        default:
            break;
    }
}

bool LinkManager::Has(const std::string& peerId) {
    std::lock_guard<std::mutex> lock(mutex_);
    return links_.count(peerId) != 0;
}

bool LinkManager::IsOpen(const std::string& peerId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = links_.find(peerId);
    return it != links_.end() && it->second.open;
}

bool LinkManager::Send(const std::string& peerId, const std::string& text) {
    UltraRtcHandle channel = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(peerId);
        if (it == links_.end() || !it->second.open) return false;
        channel = it->second.channel;
    }
    return static_cast<bool>(UltraRtc_DataChannelSendText(channel, text));
}

void LinkManager::Drop(const std::string& peerId, const std::string& session, bool notify) {
    UltraRtcHandle peer = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(peerId);
        if (it == links_.end() || it->second.session != session) return;
        peer = it->second.peer;
        links_.erase(it);
    }
    if (peer != UltraRtcInvalidHandle) UltraRtc_ClosePeer(peer);
    if (notify && onClosed) onClosed(peerId);
}

void LinkManager::Close(const std::string& peerId) {
    std::string session;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = links_.find(peerId);
        if (it == links_.end()) return;
        session = it->second.session;
    }
    if (sendSignal) sendSignal(peerId, "hangup", session, std::string());
    Drop(peerId, session, false);
}

void LinkManager::GiveUp(const std::string& session) {
    std::string peer;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : links_) {
            if (entry.second.session == session && !entry.second.open) peer = entry.first;
        }
    }
    if (!peer.empty()) Drop(peer, session, true);
}

void LinkManager::CloseAll() {
    std::vector<std::pair<std::string, std::string>> all;       // whom with, session
    std::shared_ptr<Callers> callers = std::make_shared<Callers>();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : links_) all.emplace_back(entry.first, entry.second.session);
        callers.swap(callers_);
    }
    for (const auto& link : all) Drop(link.first, link.second, false);
    // Closing a connection does not wait for a message of its that is just
    // being handled (UltraRtc_ClosePeer).
    std::unique_lock<std::mutex> lock(callers->mutex);
    callers->closed = true;
    callers->left.wait(lock, [&callers]() {
        const std::thread::id self = std::this_thread::get_id();
        return std::all_of(callers->inside.begin(), callers->inside.end(),
                           [&self](const std::thread::id& id) { return id == self; });
    });
}

void LinkManager::ExpireStale(int64_t nowMs, int64_t timeoutMs) {
    std::vector<std::pair<std::string, std::string>> stale;     // whom with, session
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : links_) {
            if (!entry.second.open && nowMs - entry.second.startedMs > timeoutMs)
                stale.emplace_back(entry.first, entry.second.session);
        }
    }
    for (const auto& link : stale) Drop(link.first, link.second, true);
}

} // namespace UltraIMDirect
