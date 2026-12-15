// Plugins/UltraIM/direct/DirectStore.h
// ChatCube Direct - the device's own record: contacts and their keys,
// conversations, message history and the outbox (SQLite via UltraDatabase)
// Version: 0.1.6 - RewriteAttachmentPaths: the files of the messages kept, told where they were moved to
// Version: 0.1.5 - HasOutbox: whether a copy with such an id still waits for a recipient
// Version: 0.1.4 - EditText: a message changed by its sender, marked edited (schema 5)
// Version: 0.1.3 - RemoveMessage, IsReadReported; what was deleted while still on its way (NoteDeleted, IsDeleted)
// Version: 0.1.2 - Search; the messages with a link in them noted by id (the links table)
// Version: 0.1.1 - a message's attachment kept with it; the parts of a file on its way in
// Version: 0.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once

#include "UltraIM/UltraIMTypes.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace UltraIMDirect {

struct StoredContact {
    std::string     userId;
    std::string     displayName;
    std::string     publicKey;      // Ed25519, base64
    UltraIMPresence presence = UltraIMPresence::Unknown;
};

// A message not yet confirmed by any path (data channel ack or relay queue).
struct OutboxEntry {
    std::string clientId;
    std::string conversation;
    std::string recipient;          // one row per recipient (a group has several)
    std::string body;               // plaintext body JSON, sealed when sent
    int64_t     timestampMs = 0;
    int         attempts = 0;
};

class Store {
public:
    ~Store();

    // Opens (and migrates) the database file, UTF-8 path; ":memory:" works.
    bool Open(const std::string& path, const std::string& providerId, std::string& error);
    void Close();

    // ---- settings -----------------------------------------------------------
    std::string GetSetting(const std::string& key);
    void        SetSetting(const std::string& key, const std::string& value);

    // ---- contacts -----------------------------------------------------------
    void UpsertContact(const StoredContact& contact);
    bool GetContact(const std::string& userId, StoredContact& out);
    std::vector<StoredContact> ListContacts();

    // ---- conversations ------------------------------------------------------
    void UpsertConversation(const UltraIMConversation& conversation);
    bool GetConversation(const std::string& id, UltraIMConversation& out);
    std::vector<UltraIMConversation> ListConversations();
    bool RemoveConversation(const std::string& id);
    void ClearUnread(const std::string& conversationId);

    // ---- messages -----------------------------------------------------------
    // False when the conversation already holds this client id (a message
    // that arrived by two paths, or a resend).
    bool AddMessage(const UltraIMMessage& message);
    bool UpdateStatus(const std::string& conversationId, const std::string& clientId,
                      UltraIMDeliveryStatus status);
    bool FindMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& out);
    // A message's new text, changed by its sender (marked edited); its
    // links and, when it is the last, the conversation's line follow.
    bool EditText(const std::string& conversationId, const std::string& clientId, const std::string& text);
    // A message's attachment as it stands (the file arrived, say); the
    // message is found by the attachment's remoteUrl (the file's id).
    bool UpdateAttachment(const std::string& conversationId, const std::string& clientId,
                          const UltraIMAttachment& attachment);
    bool FindMessageByFile(const std::string& fileId, UltraIMMessage& out);
    // Takes one message out of the record - with its note in the links
    // table, the parts of its file still arriving and its copies still in
    // the outbox (a file's parts too) - and puts the conversation's last
    // line and unread count right. `removed` is the message as it was (its
    // attachment's paths, for the caller to clear away). A file's id is
    // noted as deleted (DeletedFileKey), so its parts that arrive later
    // are dropped.
    bool RemoveMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& removed);
    // Whether an incoming message was reported read (the conversation was
    // opened with it in it): UnreadIncoming has handed it out.
    bool IsReadReported(const std::string& conversationId, const std::string& clientId);
    // Things deleted before they were all here - a file whose parts are
    // still coming, a message a "delete" overtook on another path - by a key
    // the caller makes up, so they are dropped when they do arrive.
    void NoteDeleted(const std::string& key, int64_t timestampMs);
    bool IsDeleted(const std::string& key);
    static std::string DeletedFileKey(const std::string& fileId) { return "f/" + fileId; }
    // Oldest first; beforeClientId "" = the newest page.
    std::vector<UltraIMMessage> Messages(const std::string& conversationId,
                                         const std::string& beforeClientId, int limit);
    // What a search is for, newest first (UltraIMMessageSearch: one
    // conversation or, with conversationId "", all of them). The cursor is
    // the place in the history the page before stopped at.
    UltraIMSearchPage Search(const UltraIMMessageSearch& search);
    // Own messages in the conversation that the peer has not read yet, and
    // incoming ones not reported read.
    std::vector<std::string> UnreadIncoming(const std::string& conversationId);

    // ---- outbox -------------------------------------------------------------
    void AddOutbox(const OutboxEntry& entry);
    void RemoveOutbox(const std::string& clientId, const std::string& recipient);
    std::vector<OutboxEntry> Outbox(const std::string& recipient = std::string());
    // Whether a copy whose id starts with `idPrefix` still waits for `recipient`
    // (the bodies are not read: a picture's is tens of kilobytes).
    bool HasOutbox(const std::string& idPrefix, const std::string& recipient);

    // Every message's file and preview picture passed through `moved`, which
    // answers where a path is now ("" or the same path: where it was); the
    // rows that changed are written back. How many were.
    int RewriteAttachmentPaths(const std::function<std::string(const std::string& path)>& moved);

    // ---- parts of a file on its way in -------------------------------------------
    // A file arrives in numbered parts (base64 text), each in its own sealed
    // envelope, in any order; once all are here they are put together and
    // dropped.
    void AddPart(const std::string& fileId, int seq, const std::string& data);
    int  CountParts(const std::string& fileId);
    std::vector<std::string> Parts(const std::string& fileId);     // by seq
    void RemoveParts(const std::string& fileId);

private:
    std::string connection_;
    std::string providerId_ = "direct";
    std::mutex  mutex_;
};

} // namespace UltraIMDirect
