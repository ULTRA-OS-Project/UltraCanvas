// Apps/UltraVerify/core/ShownCode.h
// The check of a code somebody shows: one statement about them ("18 or older"),
// their first name and an initial, and the time, signed by UltraVerify and good
// for five minutes. It needs the service's public keys and nothing else - no
// account, and no network once the keys are here.
//
//     <key id>.<payload>.<signature>       each base64url without padding, the key id as it is
//
// The payload is a JSON object, the signature Ed25519 over "ultraverify show
// v1\n" and the code up to its last point; the service's side of it is
// Server/UltraStorePortal/ultrastore_portal/verify/show.py. As a QR code it is
// the address of a page, <root>/check/<code>/; the address says nothing that
// counts - the signature does.
//
// What it cannot do is stop somebody from handing a friend their telephone.
// The name is there to be asked for.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_SHOWNCODE_H
#define ULTRAVERIFY_SHOWNCODE_H

#include <cstdint>
#include <string>
#include <vector>

namespace UltraVerify {

inline constexpr int64_t kShownSeconds = 300;   // how long a code is good
inline constexpr int64_t kClockAhead = 60;      // a clock may be this far off, the other way
inline constexpr size_t kLongestCode = 2000;

struct SigningKey {
    std::string id;
    std::vector<uint8_t> key;      // Ed25519, 32 bytes
};

enum class Verdict {
    Good,
    NoKeys,        // the keys were never fetched, or this build checks no signatures
    NoCode,        // not a code of UltraVerify's
    UnknownKey,    // signed by a key that is none of ours
    Changed,       // ours, and not as it was signed
    TooOld,
    TooEarly       // from the future: one of the two clocks is wrong
};

struct CheckedCode {
    Verdict verdict = Verdict::NoCode;
    // Of a good one, and of one that is only too old or too early:
    std::string what;              // "age_16", "age_18", "identity", "acts"
    std::string name;              // "Dana B."
    std::string strength;          // "met", "seen"
    std::string organisation;      // for "acts"
    int64_t at = 0, until = 0;     // seconds since 1970
};

// What was scanned or pasted: an address with /check/ in it, or the code alone.
CheckedCode CheckCode(const std::string& scanned, const std::vector<SigningKey>& keys, int64_t now);
// The id of an organisation in the address of its public page (.../o/<id>/);
// empty when it is none.
std::string OrganisationIn(const std::string& scanned);

// Strict: false for anything that is not base64url.
bool DecodeBase64Url(const std::string& text, std::vector<uint8_t>& out);

// The keys as this machine keeps them, in UltraVerify's data folder.
std::string KeysPath();
std::vector<SigningKey> LoadKeys(const std::string& path = KeysPath());
bool SaveKeys(const std::vector<SigningKey>& keys, const std::string& path = KeysPath());

} // namespace UltraVerify

#endif // ULTRAVERIFY_SHOWNCODE_H
