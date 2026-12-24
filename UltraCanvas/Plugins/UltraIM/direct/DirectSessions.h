// Plugins/UltraIM/direct/DirectSessions.h
// ChatCube Direct - which session a message goes out in, and what is kept of
// the sessions (DirectRatchet.h) in the device's record
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "DirectRatchet.h"
#include "DirectStore.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace UltraIMDirect {

// Two people can have several sessions with each other: both may write first
// at the same time, or one begins again after losing its record. All of them
// are read; messages go out in one of them, and both sides settle on the same.
class Sessions {
public:
    // New prekeys are made after a week; the ones they replace, and whatever
    // else waits for a message, go when the relay has nothing any more that was
    // sealed for them (it keeps a message for 30 days).
    static constexpr int64_t kRenewMs = 7ll * 24 * 3600 * 1000;
    static constexpr int64_t kKeepMs = 35ll * 24 * 3600 * 1000;
    // A group's members do not say that a message arrived: copies for them are
    // kept this long.
    static constexpr int64_t kKeepGroupCopyMs = 7ll * 24 * 3600 * 1000;

    explicit Sessions(Store& store) : store_(store) {}

    // The owner's prekeys to publish, made or renewed when it is time.
    bool OwnPrekeys(const Identity& me, int64_t nowMs, PrekeyBundle& out, std::string& error);
    // Someone's prekeys, from wherever: kept when they are theirs.
    bool TakePrekeys(const std::string& peer, const std::vector<uint8_t>& signPublic,
                     const UltraCanvas::JSONValue& bundle);

    bool HasSession(const std::string& peer);           // the next message has one to go out in
    bool HasPrekeys(const std::string& peer);           // or can begin one
    // They have sessions: nothing goes to them under the old key any more.
    bool KnowsSessions(const std::string& peer);

    bool Seal(const Identity& me, const std::vector<uint8_t>& theirSignPublic, const std::string& to,
              const std::string& conversation, const std::string& id, int64_t timestampMs, int64_t nowMs,
              const std::string& body, Envelope& out, std::string& error);

    enum class Opened {
        Yes,
        Before,     // this very envelope was read already
        No          // no key here opens it: made for a record that is gone, or altered
    };
    // The key stays until Done says the body was dealt with, so a crash in
    // between loses nothing: the relay sends the message once more.
    Opened Open(const Identity& me, const std::vector<uint8_t>& senderSignPublic, const Envelope& envelope,
                int64_t nowMs, std::string& body);
    void Done(const Envelope& envelope);

    // What they wrote could not be read, so they may not read us either: the
    // next message begins a new session. False when one was begun just now.
    bool BeginAnew(const std::string& peer, int64_t nowMs);
    // They cannot read us, and wrote so in this session: that one, then.
    void Use(const std::string& peer, const std::string& session, int64_t nowMs);

    void Purge(int64_t nowMs);
    void Forget();                                      // signed out

private:
    StoredPeer& Peer(const std::string& userId);        // under mutex_
    bool Load(const std::string& peer, const std::string& id, RatchetSession& out);

    Store&     store_;
    std::mutex mutex_;      // a session's key taken and the session written, as one step
    std::map<std::string, StoredPeer> peers_;
};

} // namespace UltraIMDirect
