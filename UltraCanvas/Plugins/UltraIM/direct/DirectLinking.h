// Plugins/UltraIM/direct/DirectLinking.h
// ChatCube Direct - linking a device: how a new device and an ID's main
// device come to trust each other before the new one can sign in
//
// A new device has no ID. It opens a pairing at the relay (POST /v1/link) and
// shows a pairing code and a QR code; the ID's main device joins the pairing -
// by the code, typed, or by reading the QR code - and the two then talk in
// frames the relay carries and cannot read. What they must settle is that
// they are talking to each other and to nobody in between, for at the end the
// main device signs the new device's key into the ID's list, and the new
// device takes the ID it is told for its owner's.
//
//   new device                                        main device
//   hello   {c: H(e_N, n_N)}                ------>
//                                           <------   key    {e_M, n_M, [m]}
//   reveal  {e_N, n_N}                      ------>
//   sealed  device {key, name, proof}       ------>
//                    (both: the number, or the QR code's proof)
//                                           <------   sealed grant {ID, list}
//
// The new device commits to its key before it sees the other's, and reveals
// it after: somebody in between has to choose both of its own keys before it
// knows either of theirs, and so cannot make the two screens show the same
// **number** - six digits of the hash of everything said (one chance in a
// million). After a typed code, the owner compares the number on both
// devices, and each asks.
//
// A **QR code** needs no number. It carries the beginning of the new device's
// commitment - so the main device, which read it off the new device's own
// screen, knows whose key it is - and a secret the main device proves it read
// (`m`, an HMAC over the two keys): only a device that saw the screen can be
// the other side.
//
// From the keys both now have (X25519, HKDF-SHA256 over everything said) come
// two keys, one for each direction; the rest is sealed (XChaCha20-Poly1305,
// each frame numbered). The new device says its device key, with a signature
// that proves it holds it; the main device answers with the grant: the ID's
// public key and name, the relay, and the ID's device list with the new
// device on it. Never the ID's key itself.
//
// These classes are the two sides as state machines over frames (strings):
// they do no I/O, so they are tested without a relay, and with somebody in
// the middle.
//
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#pragma once

#include "DirectCrypto.h"
#include "DirectDevices.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

// A pairing code as a person reads and types it: eight characters, none that
// look alike, shown as XXXX-XXXX. Typed with or without the dash, in any case.
std::string LinkCodeShown(const std::string& code);
std::string LinkCodeTyped(const std::string& typed);

// What the new device's QR code says.
struct LinkQr {
    std::string relay;      // the relay the pairing is at, as the new device was given it ("" : none named)
    std::string linkId;     // the pairing
    std::string secret;     // base64, 16 bytes: whoever read the code proves it with this
    std::string commit;     // base64, the first 16 bytes of the new device's commitment

    // "chatcube-link:1:<link id>:<secret>:<commit>:<relay>"
    std::string ToText() const;
    static bool FromText(const std::string& text, LinkQr& out);
};

// What the new device says of itself, once the two have a key.
struct LinkedDevice {
    std::vector<uint8_t> key;       // its device key (Ed25519, public)
    std::string          name;      // what its owner may call it ("Phone")
};

// What the main device gives a device it links: whose device it is now.
struct LinkGrant {
    std::string              userId;
    std::vector<uint8_t>     idKey;         // the ID's public key - never its secret one
    std::string              displayName;
    std::string              relay;
    std::vector<DeviceEntry> entries;       // the ID's device list, whole, the new device on it

    UltraCanvas::JSONValue ToJson() const;
    static LinkGrant FromJson(const UltraCanvas::JSONValue& json);
};

enum class LinkStep {
    Waiting,    // for the other side's next frame
    Compare,    // the keys are agreed: the owner compares the number on the two screens
    Agreed,     // nothing to compare (a QR code was read), or the number was confirmed
    Done,       // new device: the grant is here and holds; main device: the grant was sealed
    Failed
};

// ============================================================================
// THE NEW DEVICE
// ============================================================================
class NewDeviceLink {
public:
    // The pairing's key and its commitment are made. `device`: the new
    // device's own key, which the main device will sign into the ID's list.
    bool Begin(const Identity& device, const std::string& name, std::string& error);
    // The first frame, left at the relay before anybody joined.
    std::string Hello() const;
    // What the QR code says, for the pairing the relay opened.
    LinkQr Qr(const std::string& relay, const std::string& linkId) const;

    // A frame of the main device's; `out`: the frames to send back. False
    // when the pairing cannot go on (`error` says why): it is Failed then.
    bool Take(const std::string& frame, std::vector<std::string>& out, std::string& error);

    LinkStep GetStep() const { return step_; }
    // Six digits, once the keys are agreed ("" before).
    std::string Number() const { return number_; }
    // The other side proved it read this device's QR code: no number to compare.
    bool ProvenByQr() const { return provenByQr_; }
    // The owner says the main device shows the same number.
    void Confirm();
    // The grant - only once the other side is known to be the owner's main
    // device (the QR code's proof, or the number confirmed) and the grant
    // holds: the list is the ID's own and names this device.
    bool HasGrant() const { return step_ == LinkStep::Done; }
    const LinkGrant& Grant() const { return grant_; }

private:
    bool Fail(const std::string& why, std::string& error);
    bool TakeGrant(const UltraCanvas::JSONValue& said, std::string& error);

    LinkStep step_ = LinkStep::Failed;
    const Identity* device_ = nullptr;
    std::string name_;
    std::vector<uint8_t>   exchangePublic_, nonce_, commit_, secret_;
    UltraCryptSecureBuffer exchangeSecret_;
    UltraCryptSecureBuffer sendKey_, receiveKey_;
    uint64_t received_ = 0;
    std::string number_;
    bool provenByQr_ = false;
    bool confirmed_ = false;
    bool granted_ = false;      // a grant arrived and holds; shown once the other side is known
    LinkGrant grant_;
};

// ============================================================================
// THE MAIN DEVICE
// ============================================================================
class MainDeviceLink {
public:
    // `qr`: what was read from the new device's QR code (nullptr: its pairing
    // code was typed, and the number is to be compared).
    bool Begin(const LinkQr* qr, std::string& error);
    bool Take(const std::string& frame, std::vector<std::string>& out, std::string& error);

    LinkStep GetStep() const { return step_; }
    std::string Number() const { return number_; }
    bool ReadFromQr() const { return fromQr_; }
    // The owner says the new device shows the same number.
    void Confirm();
    // The device to be linked, once it has said who it is (HasDevice).
    bool HasDevice() const { return !device_.key.empty(); }
    const LinkedDevice& Device() const { return device_; }
    // The grant for the new device, sealed. Only once the new device is
    // known to be the one the owner holds (the QR code, or the number
    // confirmed) and has said its key.
    bool Seal(const LinkGrant& grant, std::string& frame, std::string& error);

private:
    bool Fail(const std::string& why, std::string& error);

    LinkStep step_ = LinkStep::Failed;
    bool fromQr_ = false;
    std::vector<uint8_t>   qrSecret_, qrCommit_;
    std::vector<uint8_t>   exchangePublic_, nonce_, commit_;
    UltraCryptSecureBuffer exchangeSecret_;
    UltraCryptSecureBuffer sendKey_, receiveKey_;
    std::vector<uint8_t>   transcript_;
    uint64_t received_ = 0;
    bool keySent_ = false;
    bool confirmed_ = false;
    std::string number_;
    LinkedDevice device_;
};

} // namespace UltraIMDirect
