// Plugins/UltraIM/direct/DirectRoster.h
// ChatCube Direct - a group's member list, signed by the members themselves.
//
// The relay keeps who is in a group and tells the members, but its word does
// not make anyone a member: every change is an entry in the group's log,
// signed by whoever made it and chained to the entry before. It is signed
// with the ID's key - the main device's doing - or by the device that made
// it: such an entry names the device and carries its key and the ID's
// certificate for that key, so a linked device makes a group and changes it
// too, and whoever reads the log sees that the device was its actor's.
// (Whether it still was when the entry was posted is the relay's to ask -
// Server/ChatCubeRelay/README.md, "A group's signed member list".) A device follows the log from its first entry (or from where it
// last was) and seals what it sends for the members the log names - someone
// the relay adds on its own is not one of them.
//
//   create   the owner, with everyone it starts with; the group's id is the
//            hash of the owner and a nonce, so nobody else can write another
//            first entry for it
//   adopt    a group from before there were logs: a member writes down who
//            is in it (the note: the owner, and whether it is public)
//   add      any member adds someone
//   remove   the owner takes someone out
//   join     someone comes into a public group by themselves
//   leave    someone leaves
//   public, private   the owner opens or closes the group
//
// The relay checks the same rules before it takes an entry
// (chatcube_relay/roster.py); a device checks them again.
//
// Version: 0.2.0 - an entry signed by a device of its actor: "chatcube-group-v2", with the device's id, its
//                  key and the ID's certificate for it
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "DirectCrypto.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

struct RosterEntry {
    int64_t     seq = 0;        // from 1
    std::string prev;           // the hash of the entry before ("" for the first)
    std::string action;
    std::string actor;          // who did it, and signed it
    std::string subject;        // whom it is about; create, adopt: everyone, comma-separated
    int64_t     atMs = 0;
    std::string note;           // create: the nonce; adopt: "<owner>:public" or "<owner>:private"
    std::string key;            // the actor's identity key (base64), proven by the actor's id
    std::string signature;      // base64
    // Signed by a device of the actor ("": by the ID's key itself): the
    // device's id, its key and the ID's certificate for that key (base64).
    std::string device;
    std::string deviceKey;
    std::string cert;

    // What is signed, for the group `groupId`.
    std::string Statement(const std::string& groupId) const;
    // What the next entry names as `prev`.
    std::string Hash(const std::string& groupId) const;
    std::vector<std::string> Subjects() const;
    UltraCanvas::JSONValue ToJson() const;
    static RosterEntry FromJson(const UltraCanvas::JSONValue& json);
};

// Where the log stands after its last entry.
struct RosterState {
    int64_t     seq = 0;
    std::string head;
    std::string owner;
    bool        isPublic = false;
    std::vector<std::string> members;       // in the order they came

    bool Has(const std::string& userId) const;
};

// The id of a group `owner` makes with `nonce`: "s" and 39 hexadecimal digits
// (an older group's id is 32 digits, and proves nothing).
std::string SignedGroupId(const std::string& owner, const std::string& nonce);
bool IsSignedGroupId(const std::string& groupId);
// A fresh nonce: 32 hexadecimal digits.
std::string NewRosterNonce();

// An entry that follows `state`, signed by `me`. False with no key to sign with.
bool MakeRosterEntry(const Identity& me, const std::string& groupId, const RosterState& state,
                     const std::string& action, const std::string& subject, const std::string& note, int64_t nowMs,
                     RosterEntry& out);
// The same, signed by `device` - a device of the ID `userId`, whose key is
// `idKey` and whose certificate for the device is `cert`.
bool MakeRosterEntry(const std::string& userId, const std::vector<uint8_t>& idKey, const Identity& device,
                     const std::string& cert, const std::string& groupId, const RosterState& state,
                     const std::string& action, const std::string& subject, const std::string& note, int64_t nowMs,
                     RosterEntry& out);

// Checks `entry` against the state before it - the chain, the signature, and
// whether its actor may do that - and carries it out. The state stays as it
// was, and `error` says why, when it does not hold.
bool ApplyRosterEntry(const std::string& groupId, const RosterEntry& entry, RosterState& state, std::string& error);

} // namespace UltraIMDirect
