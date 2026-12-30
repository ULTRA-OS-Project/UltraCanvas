// Plugins/UltraIM/direct/DirectLinks.h
// ChatCube Direct - one WebRTC data channel per device of a contact, set up
// through signalling the provider carries (relay WebSocket or local network)
//
// A link is between two devices: `peerId` is a device's address
// ("<user>/<device>", DirectDevices.h) and so is the local id, which settles
// who keeps their offer when both offered at once.
//
// Signalling is not kept for a device that is not there: an offer made a
// moment before the other device connected is gone, and nobody says so. What
// says it is the other device's own offer: it made one, so it had none of
// ours when it did. See HandleSignal.
// Version: 0.2.2 - both offered at once: the one who keeps their offer makes it anew, for the first may have
//                  reached nobody; a link is replaced in one step, and an attempt that failed ends itself alone
// Version: 0.2.1 - GiveUp: a link that is being built and whose signalling reached nobody
// Version: 0.2.0 - a link is between two devices: keyed by the device's address
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraRTC/UltraRTCTypes.h"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraIMDirect {

class LinkManager {
public:
    // Signalling out: the provider signs `data` and delivers it to the device `to`.
    std::function<void(const std::string& to, const std::string& kind,
                       const std::string& session, const std::string& data)> sendSignal;
    std::function<void(const std::string& peerId)> onOpen;
    std::function<void(const std::string& peerId, const std::string& text)> onMessage;
    // The link closed or could not be built; queued messages go another way.
    std::function<void(const std::string& peerId)> onClosed;

    void SetLocalUserId(const std::string& userId);
    void SetIceServers(const std::vector<UltraRtcIceServer>& servers);

    // Starts a link to the peer unless one exists or is being built.
    void Ensure(const std::string& peerId);
    // A signalling message from `from` (already verified by the provider).
    void HandleSignal(const std::string& from, const std::string& kind,
                      const std::string& session, const std::string& data);
    bool IsOpen(const std::string& peerId);
    // Whether there is a link with the peer, open or still being built.
    bool Has(const std::string& peerId);
    bool Send(const std::string& peerId, const std::string& text);
    void Close(const std::string& peerId);
    // A link still being built whose signalling reached nobody: given up
    // now, not when its time is over (onClosed says so). `session` names it.
    void GiveUp(const std::string& session);
    // Ends every link. What the engine is just handing over from one - on
    // threads of its own - is done with when this returns, and nothing of
    // them comes after it: whoever hears them may be gone then. (Called from
    // there, it waits for the other threads.)
    void CloseAll();
    // Gives up on links that did not open within timeoutMs (call periodically).
    void ExpireStale(int64_t nowMs, int64_t timeoutMs);
    // For tests: called between a link's connection and its channel, where
    // the other device's offer may come in.
    std::function<void(const std::string& peerId)> beforeChannel;

private:
    struct Link {
        std::string    peerId;
        std::string    session;
        UltraRtcHandle peer = UltraRtcInvalidHandle;
        UltraRtcHandle channel = UltraRtcInvalidHandle;
        bool           open = false;
        bool           mine = false;        // this device offered it
        bool           offered = false;     // - and the offer has gone out
        int64_t        startedMs = 0;
    };

    // The engine's threads that are in OnPeerEvent. Kept by the handlers as
    // well: one the engine calls late finds it closed, and touches nothing else.
    struct Callers {
        std::mutex mutex;
        std::condition_variable left;
        std::vector<std::thread::id> inside;
        bool closed = false;                // nobody comes in any more
    };

    UltraRtcPeerEventCallback MakeHandler(const std::string& peerId, const std::string& session);
    void OnPeerEvent(const std::string& peerId, const std::string& session, const UltraRtcPeerEvent& event);
    // Puts a new link in the peer's place and names its session (lock held).
    std::string AddLink(const std::string& peerId, const std::string& session, bool mine);
    // Creates the engine peer of the link with this session, and keeps it
    // there (lock not held). False when that failed, or when another link
    // took its place meanwhile, which then stays.
    bool StartPeer(const std::string& peerId, const std::string& session, UltraRtcHandle& outPeer);
    // Builds the link this device offers.
    void Offer(const std::string& peerId, const std::string& session);
    // Ends the link with this session - and none that came in its place.
    void Drop(const std::string& peerId, const std::string& session, bool notify);

    std::mutex mutex_;
    std::string localUserId_;
    std::vector<UltraRtcIceServer> iceServers_;
    std::map<std::string, Link> links_;   // the peer device's address -> link
    std::shared_ptr<Callers> callers_ = std::make_shared<Callers>();    // of the links since the last CloseAll
};

} // namespace UltraIMDirect
