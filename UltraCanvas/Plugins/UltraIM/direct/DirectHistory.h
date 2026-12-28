// Plugins/UltraIM/direct/DirectHistory.h
// ChatCube Direct - the history from one of the owner's devices to another:
// how a conversation and a message are written for the way
//
// The relay never held the history, and this keeps it so: a device that has
// the chats gives them to another of the same owner's over a direct link
// between the two (DirectProvider's history bodies), never through the
// relay's queue. This file is the form they travel in - a conversation, and a
// message as the record keeps it (DirectStore.h: HistoryRecord), with its
// small preview picture and without its file, which is fetched when it is
// opened: from that device, or - a large one (DirectCloudFiles.h) - from the
// storage it is in, for which the message brings the address and the key.
//
// What comes this way is the word of one of the owner's own devices: it was
// let in by the owner, holds the chats, and could show them any text it
// likes. So nothing here proves who wrote a message. What is checked is that
// it is a message at all - of a known kind, of a size the record takes, in
// the conversation it was asked for - so that a faulty device cannot spoil
// the record of another.
// Version: 0.3.0 - where a large file is stored (HistoryRecord::cloud)
// Version: 0.2.0 - a page of the history: HistoryCut, HistoryGoesOn, HistoryListGoesOn, HistoryLimit
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "DirectStore.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraIM/UltraIMTypes.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

// A preview picture heavier than this stays behind: the message comes
// without one, and the picture with the file when that is opened. (A
// preview is made no heavier than this when a file is sent.)
constexpr size_t kHistoryPreviewLimit = 24 * 1024;
// A message's text is at most this long here (what is sent is far shorter).
constexpr size_t kHistoryTextLimit = 64 * 1024;
// How many messages one answer holds at most, and about how many bytes: an
// answer is one sealed envelope on the link, and stays the size the parts
// of a file have there.
constexpr int    kHistoryPageLimit = 100;
constexpr size_t kHistoryPageBytes = 40 * 1024;

// How many messages a device is given at once, whatever it asked for.
inline int HistoryLimit(int64_t asked) {
    return static_cast<int>(std::clamp<int64_t>(asked, 1, kHistoryPageLimit));
}

// How many of a page's messages (newest first; `places` and the `sizes` they
// have written out) one answer holds: as many as fit in `budget` bytes, and
// never ending between two messages of one place - so that "before the last
// place" is where the next answer begins. When the messages of the first
// place do not fit - one that is too heavy, or more at one place than an
// answer holds - they all go, this once: an answer is never empty.
inline size_t HistoryCut(const std::vector<int64_t>& places, const std::vector<size_t>& sizes, size_t budget) {
    size_t taken = 0, bytes = 0;
    while (taken < places.size() && bytes + sizes[taken] <= budget) bytes += sizes[taken++];
    if (taken == places.size()) return taken;
    while (taken > 0 && places[taken] == places[taken - 1]) --taken;
    if (taken == 0) {
        while (taken < places.size() && places[taken] == places[0]) ++taken;
    }
    return taken;
}

// Where a chat goes on after an answer that says `next`, asked for before
// `asked` (0: from its newest message): before `next` - or nowhere (0), when
// that was the last page or the answer would not get on. A device that
// answered the same place for ever would be asked for ever.
inline int64_t HistoryGoesOn(int64_t asked, int64_t next) {
    return next > 0 && (asked == 0 || next < asked) ? next : 0;
}

// The same for the list of chats, which is asked for from an index on.
inline int64_t HistoryListGoesOn(int64_t from, int64_t next) { return next > from ? next : 0; }

// A message for the way: what the record keeps of it, but not where its file
// and preview are on this device. `preview`: the preview picture's bytes
// ("" none, or too heavy).
UltraCanvas::JSONValue HistoryRecordToJson(const HistoryRecord& record, const std::string& preview);

// A message from the way, for `conversationId`, read by the device of
// `ownerId`. False for what is no message (see above). The attachment has no
// paths - nothing of it is here yet; `preview` is its picture's bytes.
// Whether it is the owner's own follows from who sent it, not from what the
// other device says. Where its large file is stored is left out when that is
// nothing this ChatCube can open: the message comes all the same.
bool HistoryRecordFromJson(const UltraCanvas::JSONValue& json, const std::string& conversationId,
                           const std::string& ownerId, HistoryRecord& out, std::string& preview);

// A conversation, in the list that goes before the messages: what it is and
// how many messages the device that has it holds.
UltraCanvas::JSONValue HistoryChatToJson(const UltraIMConversation& chat, int messages);
bool HistoryChatFromJson(const UltraCanvas::JSONValue& json, UltraIMConversation& out, int& messages);

} // namespace UltraIMDirect
