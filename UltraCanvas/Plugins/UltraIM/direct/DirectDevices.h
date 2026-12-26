// Plugins/UltraIM/direct/DirectDevices.h
// ChatCube Direct - the devices of a ChatCube ID, in a list the ID signs.
//
// One ID can be used on several devices (Docs/Research/
// ChatCubeMultiDeviceDesignProposal.md). Every device has a key of its own -
// an Identity (DirectCrypto.h) that belongs to the device, not to the person -
// and which devices belong to an ID is a log, as a group's member list is
// (DirectRoster.h): every entry signed and chained to the entry before. The
// relay keeps the log and hands it out, but its word does not make a device
// one of the ID's.
//
//   main    this device is the main one: the installation that holds the
//           ID's key. The first entry of every list; a later one replaces
//           the main device, and the one it replaces is out
//   add     this device belongs to the ID
//   remove  the device is out (the note "erase": it is asked to delete its
//           history)
//   leave   a device signs itself out
//
// main, add and remove are signed with the ID's key, leave with the key of
// the device that leaves. main and add carry a certificate too: the ID's
// signature over the device's key alone, which the device shows where no
// list is in reach. A device that was taken out stays out: its key is never
// listed again.
//
// The relay checks the same rules before it takes an entry
// (chatcube_relay/devices.py); a device checks them again.
//
// Version: 0.2.1 - ListedDevice::sinceSeq: by which entry a device came on the list
// Version: 0.2.0 - a device's address (DeviceAddress, UserOfAddress, DeviceOfAddress)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "DirectCrypto.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

// More than anyone has: what a relay allows is its own setting.
inline constexpr size_t kMaxListedDevices = 64;

// A device's id: the first 16 hexadecimal digits of the SHA-256 of its key
// ("" for what is no key).
std::string DeviceIdFor(const std::vector<uint8_t>& signPublic);

// One device of one person: "<user id>/<device id>". What is sealed is sealed
// for a device, so the sessions, the outbox and what is on its way are kept
// by this address. A user id alone is an address whose device is not chosen
// yet (DeviceOfAddress: "").
std::string DeviceAddress(const std::string& userId, const std::string& deviceId);
std::string UserOfAddress(const std::string& address);
std::string DeviceOfAddress(const std::string& address);

// What the ID signs of a device's key, and the signature: the certificate.
std::string DeviceCertMessage(const std::string& userId, const std::string& keyBase64);
std::string MakeDeviceCert(const Identity& id, const std::vector<uint8_t>& deviceSignPublic);
bool VerifyDeviceCert(const std::vector<uint8_t>& idSignPublic, const std::string& userId,
                      const std::vector<uint8_t>& deviceSignPublic, const std::string& certBase64);

struct DeviceEntry {
    int64_t     seq = 0;        // from 1
    std::string prev;           // the hash of the entry before ("" for the first)
    std::string action;
    std::string device;         // whom it is about: a device id
    std::string key;            // main, add: the device's key (base64); else ""
    int64_t     atMs = 0;
    std::string note;           // remove: "" or "erase"; else ""
    std::string cert;           // main, add: the device's certificate (base64); else ""
    std::string signature;      // base64

    // What is signed, in the list of the ID `userId`.
    std::string Statement(const std::string& userId) const;
    // What the next entry names as `prev`.
    std::string Hash(const std::string& userId) const;
    UltraCanvas::JSONValue ToJson() const;
    static DeviceEntry FromJson(const UltraCanvas::JSONValue& json);
};

struct ListedDevice {
    std::string id;
    std::string key;            // Ed25519, base64
    // The number of the entry it came on the list with. 0: not known, or
    // known here before the list was (by its certificate).
    int64_t     sinceSeq = 0;
};

// Where a list stands after its last entry.
struct DeviceListState {
    int64_t     seq = 0;
    std::string head;
    std::string mainDevice;                 // its id
    std::vector<ListedDevice> devices;      // in the order they came, the main one among them
    std::vector<std::string>  removed;      // the ids taken out, or replaced as the main device

    bool Has(const std::string& deviceId) const;
    bool WasRemoved(const std::string& deviceId) const;
    // The device's key, empty when it is not on the list.
    std::vector<uint8_t> KeyOf(const std::string& deviceId) const;
    // The devices beside the main one.
    std::vector<std::string> Linked() const;

    // For the device's own record.
    UltraCanvas::JSONValue ToJson() const;
    static DeviceListState FromJson(const UltraCanvas::JSONValue& json);
};

// An entry that follows `state` and names the device with the key
// `deviceSignPublic` - `action` is "main" or "add" - signed by the ID. False
// with no key to sign with.
bool MakeDeviceEntry(const Identity& id, const DeviceListState& state, const std::string& action,
                     const std::vector<uint8_t>& deviceSignPublic, int64_t nowMs, DeviceEntry& out);
// The ID takes a device out; `erase` asks it to delete its history.
bool MakeDeviceRemoval(const Identity& id, const DeviceListState& state, const std::string& deviceId, bool erase,
                       int64_t nowMs, DeviceEntry& out);
// A device signs itself out of the list of the ID `userId`, with its own key.
bool MakeDeviceLeave(const Identity& device, const std::string& userId, const DeviceListState& state, int64_t nowMs,
                     DeviceEntry& out);

// Checks `entry` against the state before it - the chain, the key, the
// certificate, the signature and whether its signer may do that - and carries
// it out. `idSignPublic` is the key of the ID the list belongs to. The state
// stays as it was, and `error` says why, when the entry does not hold.
bool ApplyDeviceEntry(const std::string& userId, const std::vector<uint8_t>& idSignPublic, const DeviceEntry& entry,
                      DeviceListState& state, std::string& error);

enum class DeviceListStep {
    Same,       // nothing new
    Followed,   // the state moved on
    Forked,     // what was shown does not continue the list held: somebody rewrote it
    Refused     // an entry does not hold
};
// Brings `state` forward with the entries a relay (or a device) shows: those
// after the state's last one, in order. The ones the state has already are
// passed over. Forked when the first new entry does not name the state's head
// - a list is only ever continued - and Refused when an entry does not hold
// or one is missing in between; the state then stays as far as it got.
DeviceListStep FollowDeviceList(const std::string& userId, const std::vector<uint8_t>& idSignPublic,
                                const std::vector<DeviceEntry>& entries, DeviceListState& state, std::string& error);

} // namespace UltraIMDirect
