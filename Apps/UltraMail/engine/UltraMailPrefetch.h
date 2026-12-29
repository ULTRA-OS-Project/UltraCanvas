// Apps/UltraMail/engine/UltraMailPrefetch.h
// Messages made ready before they are opened. While one message is read, the
// ones the reader is most likely to open next - the five below it in the
// list and the two above - are fetched from the server when they are not
// downloaded yet, and read, decrypted and parsed off the UI thread, so that
// opening one of them shows it at once.
//
// What prefetching never does: it does not mark a message read (here or on
// the server - bodies are fetched with BODY.PEEK), it does not load remote
// pictures (that would tell the sender the mail was opened), and it does not
// open encrypted mail (that may ask for a passphrase).
//
// Headless: the reading pane keeps the prepared messages, the application
// does the downloading.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailInlineImages.h"
#include "UltraMailMimeCodec.h"
#include "UltraMailTypes.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace UltraMail {

// How many messages around the one being read are made ready.
struct PrefetchWindow {
    int below = 5;
    int above = 2;
};

// The rows to make ready while row `selected` of `rowCount` is read, the
// likeliest next one first: 1 below, 1 above, 2 below, 2 above, then the
// rest below. Rows outside the list are left out; empty for no selection.
std::vector<int> PrefetchRows(int selected, int rowCount, const PrefetchWindow& window = {});

// One message, whatever list it is in: its account, folder and UID.
std::string MessageKey(const MessageEnvelope& message);

// Which version of a message file was read: a file written anew since (a
// folder renumbered by its server) is another message.
struct BodyStamp {
    std::uintmax_t size = 0;
    std::int64_t   modified = 0;
    bool operator==(const BodyStamp&) const = default;
};
// False when there is no such file.
bool StampOf(const std::string& path, BodyStamp& out);

// A stored message, read as far as it can be without the UI.
struct PreparedMessage {
    enum class Problem {
        Nothing,       // ready to show
        Unreadable,    // the file could not be read (`error` says why)
        Undecryptable  // sealed with a key this mailbox does not have
    };
    Problem       problem = Problem::Nothing;
    std::string   error;
    BodyStamp     stamp;
    std::string   raw;         // the message as it came, decrypted from its file
    // Signed or encrypted (S/MIME, OpenPGP): only `raw` is filled in - what it
    // reads as is known once it has been opened, with the reader's keys.
    bool          secureForm = false;
    ParsedMessage parsed;      // body and attachments
    std::string   plainText;   // the body as text, for a plain reply
    InlineImages  images;      // the pictures the message carries itself

    std::size_t Bytes() const;   // about what it takes in memory
};
using PreparedMessagePtr = std::shared_ptr<const PreparedMessage>;

// `raw` read into its parts (`parsed`, `plainText`, `images`).
PreparedMessage PrepareText(std::string raw);
// The message file at `path`, read, decrypted and parsed. Null when there is
// no such file. Any thread.
PreparedMessagePtr PrepareMessageFile(const std::string& path);

// The prepared messages kept for the reading pane, the last used ones.
// Bounded in number and in bytes, so a message with large attachments does
// not hold them in memory for long. One thread only (the UI's).
class PreparedMessages {
public:
    static constexpr std::size_t kMaxCount = 16;
    static constexpr std::size_t kMaxBytes = 48u * 1024 * 1024;
    // A message file larger than this is not prepared ahead: read into its
    // parts it would be too large to keep, or push out the others.
    static constexpr std::size_t kMaxFileBytes = 8u * 1024 * 1024;

    explicit PreparedMessages(std::size_t maxCount = kMaxCount, std::size_t maxBytes = kMaxBytes)
        : maxCount_(maxCount), maxBytes_(maxBytes) {}

    // Kept under `key`, replacing an earlier one. One that is larger than
    // half of what may be kept is not: it would push out all the others.
    void Keep(const std::string& key, PreparedMessagePtr message);
    // The message kept under `key` when it was made from the file as it is
    // `now`; null otherwise, and an outdated one is dropped.
    PreparedMessagePtr Find(const std::string& key, const BodyStamp& now);
    // Whether Find would give one; does not count as a use of it.
    bool Has(const std::string& key, const BodyStamp& now) const {
        const auto it = index_.find(key);
        return it != index_.end() && it->second->message->stamp == now;
    }
    void Clear();

    std::size_t Count() const { return entries_.size(); }
    std::size_t Bytes() const { return bytes_; }

private:
    struct Entry { std::string key; PreparedMessagePtr message; std::size_t bytes = 0; };
    void Drop(std::list<Entry>::iterator it);

    std::size_t maxCount_;
    std::size_t maxBytes_;
    std::size_t bytes_ = 0;
    std::list<Entry> entries_;   // the last used one first
    std::unordered_map<std::string, std::list<Entry>::iterator> index_;
};

// Prepares message files one after another on a thread of its own, which
// runs only while there is something to do.
class MessagePreparer {
public:
    struct Job { std::string key; std::string path; };
    // Called on the worker thread for every file prepared.
    using ReadyFn = std::function<void(const std::string& key, PreparedMessagePtr message)>;

    MessagePreparer();
    ~MessagePreparer();   // nothing more is begun; `ready` may still run once
    MessagePreparer(const MessagePreparer&) = delete;
    MessagePreparer& operator=(const MessagePreparer&) = delete;

    // The files wanted now, in this order. Those asked for before and not
    // begun yet are dropped: the reader has moved on.
    void Want(std::vector<Job> jobs, ReadyFn ready);

private:
    struct State;
    std::shared_ptr<State> state_;
};

// Which messages to download ahead, one at a time: a reader moving down the
// list changes what is wanted, and only the message on its way is then
// still fetched. One thread only (the UI's). Times are seconds of any clock
// that only runs forward.
class PrefetchQueue {
public:
    // A message the server did not deliver is left alone this long.
    static constexpr std::int64_t kRetrySec = 120;

    // The messages wanted now, in this order, replacing the ones wanted
    // before that have not begun.
    void Want(std::vector<MessageEnvelope> messages, std::int64_t now);
    // The next message to download, taken from the queue; false when one is
    // on its way already or none is left. End() when it has come or failed.
    bool Begin(MessageEnvelope& next);
    // `ok` false: the server did not deliver it. What is left is dropped -
    // most often the server cannot be reached, and the others would wait for
    // it one by one. The next message opened asks for them again.
    void End(bool ok, std::int64_t now);

    std::size_t Waiting() const { return waiting_.size(); }

private:
    std::deque<MessageEnvelope> waiting_;
    std::string running_;                                  // MessageKey, or empty
    std::unordered_map<std::string, std::int64_t> failed_;  // MessageKey -> when
};

} // namespace UltraMail
