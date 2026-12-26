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
// opened.
//
// What comes this way is the word of one of the owner's own devices: it was
// let in by the owner, holds the chats, and could show them any text it
// likes. So nothing here proves who wrote a message. What is checked is that
// it is a message at all - of a known kind, of a size the record takes, in
// the conversation it was asked for - so that a faulty device cannot spoil
// the record of another.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "DirectStore.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraIM/UltraIMTypes.h"

#include <cstddef>
#include <string>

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

// A message for the way: what the record keeps of it, but not where its file
// and preview are on this device. `preview`: the preview picture's bytes
// ("" none, or too heavy).
UltraCanvas::JSONValue HistoryRecordToJson(const HistoryRecord& record, const std::string& preview);

// A message from the way, for `conversationId`, read by the device of
// `ownerId`. False for what is no message (see above). The attachment has no
// paths - nothing of it is here yet; `preview` is its picture's bytes.
// Whether it is the owner's own follows from who sent it, not from what the
// other device says.
bool HistoryRecordFromJson(const UltraCanvas::JSONValue& json, const std::string& conversationId,
                           const std::string& ownerId, HistoryRecord& out, std::string& preview);

// A conversation, in the list that goes before the messages: what it is and
// how many messages the device that has it holds.
UltraCanvas::JSONValue HistoryChatToJson(const UltraIMConversation& chat, int messages);
bool HistoryChatFromJson(const UltraCanvas::JSONValue& json, UltraIMConversation& out, int& messages);

} // namespace UltraIMDirect
