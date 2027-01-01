// Plugins/UltraIM/direct/DirectShared.h
// ChatCube Direct - the small helpers the provider's source files share
// (DirectProvider.cpp, DirectPeople.cpp, DirectGroups.cpp, DirectKeys.cpp)
// Version: 0.3.1 - kMaxFileInPartsBytes
// Version: 0.3.0 - a file's parts and ids for more than one source file: kFilePartBytes, FilePartCount, IsFileId
// Version: 0.1.5 - OlderRelayForGroups: what a linked device answers with a relay before 1.14 (in MainDeviceOnly's place)
// Version: 0.1.4 - ReadMarkWithin: how far a read mark from another device may reach
// Version: 0.1.3 - kOwnDevicesSetting
// Version: 0.1.2 - MainDeviceOnly
// Version: 0.1.1 - AttemptKey; RelayLacksIt knows a relay's plain 404
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "DirectRelayClient.h"

#include "UltraIM/UltraIMTypes.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

namespace UltraIMDirect {

inline constexpr const char* kDirectConversation = "dm";   // the envelope's conversation for 1:1
inline constexpr const char* kGroupPrefix = "group:";
// Where the record keeps the owner's own list of devices (its entries, as signed).
inline constexpr const char* kOwnDevicesSetting = "own_devices";

inline int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

// A chat read on another of the owner's devices "up to" the time a message
// was sent: no further than a little past this device's now - a mark far
// ahead would read what is yet to be written.
constexpr int64_t kReadMarkSlackMs = 5 * 60 * 1000;
inline int64_t ReadMarkWithin(int64_t saidMs, int64_t nowMs) {
    if (saidMs <= 0) return 0;
    return saidMs < nowMs + kReadMarkSlackMs ? saidMs : nowMs + kReadMarkSlackMs;
}

inline std::string Trimmed(const std::string& text) {
    size_t first = 0, last = text.size();
    while (first < last && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) --last;
    return text.substr(first, last - first);
}

inline bool IsGroupId(const std::string& id) {
    return id.rfind(kGroupPrefix, 0) == 0;
}

// The relay's id of a group conversation.
inline std::string RelayGroupId(const std::string& conversationId) {
    return conversationId.substr(std::string(kGroupPrefix).size());
}

// A copy on its way: which message (or part of a file), to whom.
inline std::string AttemptKey(const std::string& clientId, const std::string& recipient) {
    return clientId + "|" + recipient;
}

inline UltraIMPresence PresenceFrom(const std::string& text) {
    if (text == "online") return UltraIMPresence::Online;
    if (text == "offline") return UltraIMPresence::Offline;
    return UltraIMPresence::Unknown;
}

inline UltraIMResult RelayError(const RelayResponse& r, UltraIMResultCode fallback) {
    UltraIMResultCode code = fallback;
    if (r.status == 0) code = UltraIMResultCode::NetworkError;
    else if (r.status == 401) code = UltraIMResultCode::NotAuthenticated;
    else if (r.status == 404) code = UltraIMResultCode::NotFound;
    else if (r.status == 403) code = UltraIMResultCode::PermissionDenied;
    else if (r.status == 429) code = UltraIMResultCode::RateLimited;
    return UltraIMResult::Error(code, r.error.empty() ? "The relay refused the request" : r.error);
}

// What a linked device answers when its relay does not take a group's entry
// from a device yet (before 1.14): there the main device, which signs with
// the ID's key, makes groups and changes them.
inline UltraIMResult OlderRelayForGroups() {
    return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                "This relay takes a group's changes from your main device only - it needs "
                                "ChatCube relay 1.14.0 or later");
}

// A file travels in parts of this many raw bytes: base64 and sealed, one is
// under the relay's 64 KiB - and how many parts a file of a size has.
constexpr size_t kFilePartBytes = 32 * 1024;
inline int FilePartCount(int64_t size) {
    return size <= 0 ? 0
                     : static_cast<int>((size + static_cast<int64_t>(kFilePartBytes) - 1) /
                                        static_cast<int64_t>(kFilePartBytes));
}

// What comes in parts at most - from its sender, or from another of the
// owner's devices. They are put together in memory: a larger file goes
// through a storage (DirectCloudFiles.h).
constexpr int64_t kMaxFileInPartsBytes = 64 * 1024 * 1024;

// The id a sender gives a file: what UltraIM_NewClientMessageId makes, and
// nothing that could be a path - it names the file on this device.
inline bool IsFileId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    return std::all_of(id.begin(), id.end(),
                       [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-'; });
}

// A user id typed or pasted by a person: spaces and case do not matter.
inline std::string NormalizeUserId(const std::string& address) {
    std::string id;
    for (char c : address) {
        if (std::isspace(static_cast<unsigned char>(c)) || c == '-') continue;
        id += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (id.size() != 32) return std::string();
    for (char c : id) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return std::string();
    }
    return id;
}

// An address the relay does not have answers 404 with no "error" of its own
// (405 when it has the address for another method); its refusals name theirs.
inline bool RelayLacksIt(const RelayResponse& r) {
    if (r.status == 405) return true;
    const std::string error = r.body["error"].GetString();
    return r.status == 404 && (error.empty() || error == "error");
}

} // namespace UltraIMDirect
