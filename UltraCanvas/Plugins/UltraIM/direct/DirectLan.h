// Plugins/UltraIM/direct/DirectLan.h
// ChatCube Direct - the local network without a relay: ChatCubes announce
// themselves over mDNS (_chatcube._tcp, TXT id=, dev= and name=), find each
// other, and talk over a TCP connection both ends authenticate. It carries
// what the relay's socket carries - signed signalling - so chat links and
// calls are set up the same way.
//
// A connection is between two devices. Each proves its device's key and
// shows that key's certificate - the ID's signature over it - so the other
// end knows whose device it is without any server: the ID is the hash of
// its key, the certificate is that key's word for the device, the handshake
// is the device's. A linked device, which holds no ID key, takes part like
// the main one; two devices of one owner connect to each other too. A peer
// is named by its device's address ("<user>/<device>", DirectDevices.h).
// Version: 0.2.0 - a connection is between two devices: the device's key and certificate in the handshake,
//                  peers by address, the owner's own devices among them (hello v 2, "chatcube-lan-v2")
// Version: 0.1.0
// Last Modified: 2026-10-21
// Author: UltraCanvas Framework
#pragma once

#include "DirectCrypto.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraIMDirect {

// A ChatCube seen on the local network (from its mDNS announcement, not yet
// proven: only a connection's handshake proves who is at the other end).
struct LanPeer {
    std::string userId;
    std::string deviceId;
    std::string displayName;
    std::string host;
    int         port = 0;
};

// Who this device is on the local network.
struct LanSelf {
    std::string          userId;
    std::vector<uint8_t> idKey;             // the ID's public key
    const Identity*      device = nullptr;  // this device's own key pair; must outlive Stop()
    std::string          cert;              // the ID's word for the device's key (DirectDevices.h)
    std::string          displayName;
};

// Connection protocol, one JSON object per frame, each frame a 4-byte
// big-endian length and the bytes:
//   both:  {"t":"hello","v":2,"id":..,"pk":..,"dk":..,"cert":..,"name":..,"nonce":..}
//   both:  {"t":"auth","sig": Sign(device, LanAuthMessage(their nonce, my address, their address))}
//   then:  {"t":"ping"} / {"t":"pong"}, and the caller's frames ("signal")
// A hello whose id is not the hash of its key, whose certificate is not that
// key's for the device's, or that comes from this very device; an auth that
// does not verify with the device's key; a peer the caller does not accept
// (acceptPeer): each closes the connection.
class LanTransport {
public:
    LanTransport();
    ~LanTransport();
    LanTransport(const LanTransport&) = delete;
    LanTransport& operator=(const LanTransport&) = delete;

    // Run on the transport's threads, never after Stop() returns. A
    // handler may call Send / IsConnected, not Start or Stop. `address` is
    // the peer device's.
    std::function<void(const std::string& address, const std::vector<uint8_t>& idKey,
                       const std::vector<uint8_t>& deviceKey, const std::string& displayName)> onPeerUp;
    std::function<void(const std::string& address)> onPeerDown;
    std::function<void(const std::string& address, const UltraCanvas::JSONValue& frame)> onFrame;
    std::function<void()> onNearbyChanged;
    // Asked when a connection has proved whose device it is, before it
    // counts: false closes it. A certificate says the ID once signed for the
    // device - whether that device is still its owner's, the caller knows.
    std::function<bool(const std::string& userId, const std::vector<uint8_t>& idKey,
                       const std::vector<uint8_t>& deviceKey)> acceptPeer;

    // Listens on a free port, announces us over mDNS when `advertise`, and
    // browses for others every `discoveryIntervalMs` (0: no browsing).
    bool Start(const LanSelf& self, bool advertise, int discoveryIntervalMs, std::string& error);
    void Stop();
    bool IsRunning() const;
    int  GetPort() const;
    // Whether mDNS is there at all (the plug-in and the system's responder).
    bool HasDiscovery() const;

    // By the peer device's address.
    bool IsConnected(const std::string& address) const;
    bool Send(const std::string& address, const UltraCanvas::JSONValue& frame);
    // The devices of a person that are connected, by address.
    std::vector<std::string> ConnectedOf(const std::string& userId) const;
    bool IsUserConnected(const std::string& userId) const { return !ConnectedOf(userId).empty(); }

    // Users to stay connected to whenever a device of theirs is seen nearby
    // (contacts - and the owner, for their other devices).
    void SetWanted(const std::set<std::string>& userIds);
    void AddWanted(const std::string& userId);
    // An address to connect to without discovery (typed in by a person, or a
    // test), tried until a connection there is up.
    void AddAddress(const std::string& host, int port);

    std::vector<LanPeer> Nearby();

    struct Core;        // shared with the transport's threads (defined in the .cpp)

private:
    std::shared_ptr<Core> core_;
};

} // namespace UltraIMDirect
