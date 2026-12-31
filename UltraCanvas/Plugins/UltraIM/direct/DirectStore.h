// Plugins/UltraIM/direct/DirectStore.h
// ChatCube Direct - the device's own record: contacts and their keys,
// conversations, message history and the outbox (SQLite via UltraDatabase)
// Version: 0.7.2 - LetIn, AddRequest: who somebody is to the owner, and what their chat is, in one step
// Version: 0.7.1 - HistoryRecord::cloud: where a message's large file is stored, for another of the owner's
//                  devices; the key to it stays for as long as its message does, and no longer
// Version: 0.7.0 - schema 11: by which state of its recipient's list of devices a copy was written
//                  (OutboxEntry::listSeq), and what that list had more of when it left (NoteLeft, LateCopies)
// Version: 0.6.1 - OutboxEntry::withheld: a copy held back until the relay has said whether its device is still
//                  logged out (WithheldUsers, AskedWithheld, Withheld, ReleaseWithheld, DropWithheld)
// Version: 0.6.0 - the files that go through a storage (cloud_files, schema 10)
// Version: 0.5.1 - FirstMissingPart: which part of a file is asked for next
// Version: 0.5.0 - a message's place in its conversation (schema 9): the order messages arrived in, kept as a
//                  number, so that older messages brought from another of the owner's devices stand where they
//                  belong (HistoryPage, ImportHistory, HistoryRecord); Messages and Search follow it
// Version: 0.4.4 - MarkReadElsewhere, NewestIncomingMs: a chat read on another of the owner's devices counts as
//                  read here, the messages still on their way to this device included
// Version: 0.4.3 - DropDevice, DropOutbox: a device that left its ID's list; a device that left its ID
// Version: 0.4.2 - CountKeptOutbox
// Version: 0.4.1 - an outbox row is for one device (its recipient an address); DropSessions
// Version: 0.4.0 - SetVerified, VerifiedMs: whose security code was compared (schema 8)
// Version: 0.3.0 - what sessions with forward secrecy keep (DirectSessions.h; schema 7): prekeys, sessions, the
//                  keys of messages passed over; what was erased overwritten in the file; the copies the
//                  relay took kept until their arrival is confirmed (SettleOutbox, SendAgain)
// Version: 0.2.0 - the database file is encrypted (Store::Open with a key, which the vault keeps); StartFile: the few
//                  settings needed before the vault is open; a contact's state (known, request, accepted,
//                  blocked); a file's parts kept by who sent them; an edit older than the last one refused;
//                  a deleted message does not come back; a group's verified member list (schema 6)
// Version: 0.1.6 - RewriteAttachmentPaths: the files of the messages kept, told where they were moved to
// Version: 0.1.5 - HasOutbox: whether a copy with such an id still waits for a recipient
// Version: 0.1.4 - EditText: a message changed by its sender, marked edited (schema 5)
// Version: 0.1.3 - RemoveMessage, IsReadReported; what was deleted while still on its way (NoteDeleted, IsDeleted)
// Version: 0.1.2 - Search; the messages with a link in them noted by id (the links table)
// Version: 0.1.1 - a message's attachment kept with it; the parts of a file on its way in
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCrypt/UltraCryptCore.h"
#include "UltraIM/UltraIMTypes.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraIMDirect {

// How far the owner let someone in. Only the owner raises it: nothing the
// relay or the other side says makes a stranger a contact.
enum class ContactState {
    Known = 0,      // their key is here (a group member, a sender), nothing more
    Request = 1,    // they wrote to us or added us; the owner has not answered
    Accepted = 2,   // the owner added them, or accepted their request
    Blocked = 3     // the owner wants nothing from them
};

struct StoredContact {
    std::string     userId;
    std::string     displayName;
    std::string     publicKey;      // Ed25519, base64
    UltraIMPresence presence = UltraIMPresence::Unknown;
    ContactState    state = ContactState::Known;    // read here; SetContactState changes it
    // Whether they have accepted us (the relay says; true until it says no).
    bool            theyAccepted = true;
};

// A group's member list as this device has verified it (DirectRoster.h): the
// signed log up to its entry `seq`, or - seq 0 - the list of a group without
// a log, as this device came to trust it.
struct StoredRoster {
    std::string conversationId;
    int64_t     seq = 0;
    std::string head;                       // the last entry's hash ("" at seq 0)
    std::string owner;
    bool        isPublic = false;
    std::vector<std::string> members;       // in the order they came
    // Listed by the relay, signed for by nobody: said once, sent nothing.
    std::vector<std::string> unconfirmed;
};

// A message not yet confirmed by any path (data channel ack or relay queue).
struct OutboxEntry {
    std::string clientId;
    std::string conversation;
    std::string recipient;          // one row per recipient (a group has several)
    std::string body;               // plaintext body JSON, sealed when sent
    int64_t     timestampMs = 0;
    int         attempts = 0;
    // For a device that is logged out as far as is known here: not sent, but
    // held until the relay has said whether it still is (Store::AskedWithheld).
    bool        withheld = false;
    // How far the list of the recipient's devices was that this message was
    // written by: there is a copy for each device of that list. -1: not of
    // interest, or no longer (Store::NoteLeft).
    int64_t     listSeq = -1;
    // Above 0 the row is no copy but a note, and its recipient a user id
    // alone: when the message left, their list was at this number, and the
    // devices that came on it after listSeq have no copy yet. Below 0: the
    // copy has arrived, before anyone said how far the list was (ConfirmOutbox).
    int64_t     listUpTo = 0;
};

// ---- what a session with forward secrecy keeps (DirectSessions.h) -----------------

// A prekey bundle of the owner's, and its private halves.
struct StoredPrekeys {
    std::string          id;
    int64_t              createdMs = 0;
    std::string          bundle;            // JSON, as published
    std::vector<uint8_t> secret;            // PrekeySecret::Pack
};

// Someone the owner has a session with, or may begin one with.
struct StoredPeer {
    std::string userId;
    std::string session;                    // the one messages go out in ("": the next begins one)
    int64_t     startedMs = 0;              // when it became that
    std::string bundle;                     // their prekeys, JSON ("": not known)
    bool        secrecy = false;            // they were seen to have sessions: nothing goes to them without
};

// The key of one message of theirs: kept while the message is missing (or being
// read), empty once it was read - the nonce then tells a copy of it from
// another message in its place.
struct StoredMessageKey {
    std::string          chain;
    uint32_t             number = 0;
    std::vector<uint8_t> key;
    std::string          nonce;
};

// A file too large for the relay, which goes through a storage
// (DirectCloudFiles.h): how far it is.
enum class CloudFileState {
    ToStore = 0,        // ours: to be sealed and stored
    ToSend = 1,         // it is stored: its message is to leave
    Sent = 2,           // done: the message left - or it was fetched, and is here
    ToRemove = 3,       // deleted for everyone: it is to go from the storage too
    ThereForUs = 4,     // theirs, or sent by the owner from another device: fetched when asked for
    ToFetch = 5         // asked for
};

struct StoredCloudFile {
    std::string    sender;
    std::string    fileId;              // its name in the storage too
    std::string    conversationId;
    std::string    clientId;            // the message's
    CloudFileState state = CloudFileState::ToStore;
    std::string    store;               // UltraIMStoredFile
    std::string    share;
    std::string    key;                 // base64; kept for as long as the message is here
    int64_t        sealedBytes = 0;     // 0: not sealed yet
    std::string    draft;               // ToStore: the message's body, but for where the file is
    int64_t        createdMs = 0;
};

// One message as a device of the owner's has it: what goes from device to
// device when the history comes along (DirectHistory.h).
struct HistoryRecord {
    UltraIMMessage message;
    // Its place among the conversation's messages on the device it comes
    // from. There it follows the order they arrived in; here it puts a
    // message from before where it belongs.
    int64_t     place = 0;
    bool        readReported = true;    // somebody else's: its reading was reported to them
    int64_t     editedMs = 0;           // when its last edit was made (0: none)
    std::string fileHash;               // its file's SHA-256, as its sender gave it
    StoredCloudFile cloud;              // where its large file is stored, and the key (share empty: not known)
};

// The settings needed before the vault - and with it the database - is open:
// the relay's address, whether a code is asked for, the pause after wrong
// codes. A small JSON file, readable by this user alone; nothing of a chat
// goes in it.
class StartFile {
public:
    // Reads the file (none: empty). UTF-8 path; "" keeps everything in memory.
    void Open(const std::string& path);
    bool Exists() const;
    std::string Get(const std::string& key) const;
    void        Set(const std::string& key, const std::string& value);

private:
    bool Write() const;
    std::string path_;
    std::map<std::string, std::string> values_;
    mutable std::mutex mutex_;
};

using StoreKey = std::shared_ptr<const UltraCryptSecureBuffer>;

// Makes a folder (or a file) this user's alone: 0700 (0600). On Windows the
// profile folder's own rights already say so.
void MakePrivate(const std::string& path);

class Store {
public:
    ~Store();

    // Opens (and migrates) the database file, UTF-8 path; ":memory:" works.
    // With a key the whole file is encrypted (UltraDatabaseEncryption.h): who
    // wrote to whom, when and what. A file from before there was a key is
    // encrypted now, in place; one encrypted with another key (the vault was
    // lost, so nobody can read it) is set aside - "<path>.unreadable" - and a
    // new one begun. Until it is open every read answers nothing and every
    // write is dropped.
    bool Open(const std::string& path, const std::string& providerId, std::string& error,
              const StoreKey& key = nullptr);
    void Close();
    bool IsOpen();
    // The settings of a database not encrypted yet (from before 0.2.0), for
    // StartFile; empty when there is none, or it is encrypted.
    static std::map<std::string, std::string> SettingsOfPlainFile(const std::string& path);

    // ---- settings -----------------------------------------------------------
    std::string GetSetting(const std::string& key);
    void        SetSetting(const std::string& key, const std::string& value);

    // ---- contacts -----------------------------------------------------------
    // The name, the key and the presence; the state is kept as it is (a new
    // contact's is Known).
    void UpsertContact(const StoredContact& contact);
    bool GetContact(const std::string& userId, StoredContact& out);
    std::vector<StoredContact> ListContacts();
    std::vector<StoredContact> ListContacts(ContactState state);
    ContactState GetContactState(const std::string& userId);
    void SetContactState(const std::string& userId, ContactState state);
    // When the owner compared the security code with them (0: not). It is of
    // the key they have: with another one it would be gone (UpsertContact).
    void    SetVerified(const std::string& userId, int64_t ms);
    int64_t VerifiedMs(const std::string& userId);
    void SetTheyAccepted(const std::string& userId, bool accepted);
    // Somebody is let in, or asks to be: who they are to the owner and what
    // their chat is, in one step. Both can happen at the same moment, on two
    // threads - the owner adds somebody who is just adding the owner - and
    // whoever was let in stays in, whichever comes first.
    //
    // Let in: a contact, and their request, if there is one, answered.
    void LetIn(const std::string& userId);
    // They ask: `chat`, the one with them, is added as a request - and as a
    // contact's, when they were let in meanwhile. A chat with them that is
    // there stays as it is, and so do they (outAdded false). false: blocked.
    bool AddRequest(const UltraIMConversation& chat, bool& outAdded);

    // ---- groups' member lists -------------------------------------------------
    bool GetRoster(const std::string& conversationId, StoredRoster& out);
    void PutRoster(const StoredRoster& roster);

    // ---- conversations ------------------------------------------------------
    void UpsertConversation(const UltraIMConversation& conversation);
    bool GetConversation(const std::string& id, UltraIMConversation& out);
    std::vector<UltraIMConversation> ListConversations();
    // Its messages with it; each of theirs is noted as deleted, so a copy the
    // relay sends once more does not bring it back.
    bool RemoveConversation(const std::string& id);
    // A conversation the owner has not accepted yet (UltraIMConversation::isRequest).
    void SetRequest(const std::string& conversationId, bool request);
    int  CountRequests();
    int  CountIncoming(const std::string& conversationId);
    void ClearUnread(const std::string& conversationId);
    // Read on another of the owner's devices, up to the message sent at
    // `upToMs`: every incoming message up to then counts as read here too,
    // and is not reported to its sender again - that device did. The mark is
    // kept: a message sent before it that gets here later comes in as read
    // (AddMessage). How many were unread until now.
    int  MarkReadElsewhere(const std::string& conversationId, int64_t upToMs);
    // When the newest message somebody else wrote in a conversation was sent (0: none).
    int64_t NewestIncomingMs(const std::string& conversationId);

    // ---- messages -----------------------------------------------------------
    // False when the conversation already holds this client id (a message
    // that arrived by two paths, or a resend).
    bool AddMessage(const UltraIMMessage& message);
    bool UpdateStatus(const std::string& conversationId, const std::string& clientId,
                      UltraIMDeliveryStatus status);
    bool FindMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& out);
    // A message's new text, changed by its sender at `editedMs` (marked
    // edited); its links and, when it is the last, the conversation's line
    // follow. False when an edit as new or newer was applied before: one
    // that comes late, or is sent once more, changes nothing.
    bool EditText(const std::string& conversationId, const std::string& clientId, const std::string& text,
                  int64_t editedMs);
    // When the last edit applied was made (0: none).
    int64_t EditedMs(const std::string& conversationId, const std::string& clientId);
    // A message's attachment as it stands (the file arrived, say); the
    // message is found by the attachment's remoteUrl (the file's id).
    bool UpdateAttachment(const std::string& conversationId, const std::string& clientId,
                          const UltraIMAttachment& attachment);
    // A file belongs to who sent it: the same id from someone else is another.
    bool FindMessageByFile(const std::string& sender, const std::string& fileId, UltraIMMessage& out);
    // The SHA-256 (hex) its sender gave for the whole file ("": none).
    void SetFileHash(const std::string& conversationId, const std::string& clientId, const std::string& sha256);
    std::string FileHash(const std::string& conversationId, const std::string& clientId);
    // Takes one message out of the record - with its note in the links
    // table, the parts of its file still arriving and its copies still in
    // the outbox (a file's parts too) - and puts the conversation's last
    // line and unread count right. `removed` is the message as it was (its
    // attachment's paths, for the caller to clear away). The message and its
    // file are noted as deleted (DeletedMessageKey, DeletedFileKey): a copy
    // of it, or parts, that arrive later are dropped.
    bool RemoveMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& removed);
    // Whether an incoming message was reported read (the conversation was
    // opened with it in it): UnreadIncoming has handed it out.
    bool IsReadReported(const std::string& conversationId, const std::string& clientId);
    // Things deleted before they were all here - a file whose parts are
    // still coming, a message a "delete" overtook on another path - by a key
    // the caller makes up, so they are dropped when they do arrive.
    void NoteDeleted(const std::string& key, int64_t timestampMs);
    bool IsDeleted(const std::string& key);
    static std::string DeletedFileKey(const std::string& sender, const std::string& fileId) {
        return "f/" + sender + "/" + fileId;
    }
    static std::string DeletedMessageKey(const std::string& conversationId, const std::string& sender,
                                         const std::string& clientId) {
        return "m/" + conversationId + "/" + sender + "/" + clientId;
    }
    // Oldest first; beforeClientId "" = the newest page. By their place:
    // the order they arrived in, and for messages brought from another of
    // the owner's devices, the place they had there.
    std::vector<UltraIMMessage> Messages(const std::string& conversationId,
                                         const std::string& beforeClientId, int limit);

    // ---- the history from another device (DirectHistory.h) ---------------------
    // A conversation's messages whose place is before `beforePlace`
    // (INT64_MAX: from the newest) and not before `sincePlace` (0: all of
    // them), newest first, about `limit` - a page never ends between two
    // messages of one place. `nextPlace`: where the next, older page begins
    // (0: these were the last).
    std::vector<HistoryRecord> HistoryPage(const std::string& conversationId, int64_t beforePlace,
                                           int64_t sincePlace, int limit, int64_t& nextPlace);
    // Messages another of the owner's devices had. Those this device has not
    // - and did not delete - are added where they belong; the conversation's
    // last line and unread count follow. How many were added.
    int ImportHistory(const std::string& conversationId, const std::vector<HistoryRecord>& records);
    // How many messages a conversation holds, and the place of its oldest (0: none).
    int     CountMessages(const std::string& conversationId);
    int64_t OldestPlace(const std::string& conversationId);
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
    // What is still to be sent.
    std::vector<OutboxEntry> Outbox(const std::string& recipient = std::string());
    // The relay has it: no longer sent, but kept until the recipient says it
    // arrived (RemoveOutbox) - with a new device, or a lost database, they
    // cannot read what waited for them, and ask for it again (SendAgain:
    // false when it is not kept, or was sent again too often).
    void SettleOutbox(const std::string& clientId, const std::string& recipient, int64_t nowMs);
    bool SendAgain(const std::string& clientId, const std::string& recipient);
    // Its device has it: gone - or, while nobody has said how far the list
    // of devices was when it left (NoteLeft), gone with that word. A device
    // can be quicker to confirm a message than the relay to answer.
    void ConfirmOutbox(const std::string& clientId, const std::string& recipient);
    // A row's recipient is a device's address, "<user>/<device>"
    // (DirectDevices.h) - or the user id alone while their devices are not
    // known. The two below take a person's rows, for any of their devices.
    // Everything for someone alone (not a group's), sent or not.
    void DropDirectOutbox(const std::string& userId);
    // Whether a copy whose id starts with `idPrefix` still waits for `userId`
    // (the bodies are not read: a picture's is tens of kilobytes).
    bool HasOutbox(const std::string& idPrefix, const std::string& userId);
    // How many copies for somebody's devices the relay took and that are
    // kept until their arrival is confirmed - all of them, or those whose
    // id starts with `idPrefix`.
    int CountKeptOutbox(const std::string& userId, const std::string& idPrefix = std::string());
    // A copy of a message for one of `userId`'s devices has left, or can not
    // any more, and their list was at `listSeq` then. True when that is
    // further than the list the message was written by: a note of it is here
    // now (OutboxEntry::listUpTo), held back like the copies below. The first
    // word that is `exact` settles it - what they link after a message has
    // left does not get that message -, one that is not may be behind, and
    // only counts for the devices it knows of. To be called while the copy's
    // row is still here.
    bool NoteLeft(const std::string& clientId, const std::string& userId, int64_t listSeq, bool exact);
    // The notes about `userId` whose devices are known when their list is at `listSeq`.
    std::vector<OutboxEntry> LateCopies(const std::string& userId, int64_t listSeq);
    // Copies held back (OutboxEntry::withheld), and those notes: about whose
    // devices there are any; those of one person marked as asked about -
    // whether there were any - and, with the answer, the marked ones, which
    // are then sent after all (each on its own) or, a device's together,
    // dropped.
    std::vector<std::string> WithheldUsers();
    bool AskedWithheld(const std::string& userId);
    std::vector<OutboxEntry> Withheld(const std::string& userId);
    void ReleaseWithheld(const std::string& clientId, const std::string& recipient);
    void DropWithheld(const std::string& address);

    // Every message's file and preview picture passed through `moved`, which
    // answers where a path is now ("" or the same path: where it was); the
    // rows that changed are written back. How many were.
    int RewriteAttachmentPaths(const std::function<std::string(const std::string& path)>& moved);

    // ---- parts of a file on its way in -------------------------------------------
    // A file arrives in numbered parts, each in its own sealed envelope, in
    // any order; once all are here they are put together and dropped. A part
    // belongs to who sent it: nobody else's parts go into their file.
    void AddPart(const std::string& sender, const std::string& fileId, int seq, const std::vector<uint8_t>& data,
                 int64_t nowMs);
    int  CountParts(const std::string& sender, const std::string& fileId);
    // The first part that is not here yet (0: none is; the count: all are).
    int  FirstMissingPart(const std::string& sender, const std::string& fileId);
    std::vector<std::vector<uint8_t>> Parts(const std::string& sender, const std::string& fileId);     // by seq
    void RemoveParts(const std::string& sender, const std::string& fileId);
    // The parts someone sent whose message is not here (yet).
    int  CountOrphanParts(const std::string& sender);
    // Those that have waited since before `beforeMs` go.
    void RemoveOrphanParts(int64_t beforeMs);

    // ---- files that go through a storage (DirectCloudFiles.h) --------------------
    bool AddCloudFile(const StoredCloudFile& file);     // false: it is there already
    bool GetCloudFile(const std::string& sender, const std::string& fileId, StoredCloudFile& out);
    std::vector<StoredCloudFile> CloudFiles(CloudFileState state);      // oldest first
    // `file` as it is now, if it was in the state `from` until now - false
    // when somebody changed it meanwhile (deleted the message, say).
    bool UpdateCloudFile(const StoredCloudFile& file, CloudFileState from);
    void RemoveCloudFile(const std::string& sender, const std::string& fileId);

    // ---- sessions with forward secrecy (DirectSessions.h) ------------------------
    // The prekeys published now; those of an id, published now or before.
    bool CurrentPrekeys(StoredPrekeys& out);
    bool GetPrekeys(const std::string& id, StoredPrekeys& out);
    void PutPrekeys(const StoredPrekeys& prekeys, int64_t nowMs);
    StoredPeer GetPeer(const std::string& userId);
    void PutPeer(const StoredPeer& peer);
    // False when there is no such session; an empty state: it is over.
    bool GetSession(const std::string& peer, const std::string& id, std::vector<uint8_t>& state);
    // The session's new state, the keys of messages that came with it and,
    // where it changed, the peer - all of it or, answering false, nothing.
    bool PutSession(const std::string& peer, const std::string& id, const std::vector<uint8_t>& state, int64_t nowMs,
                    const std::vector<StoredMessageKey>& keys, const StoredPeer* peerNow);
    bool GetMessageKey(const std::string& peer, const std::string& session, const std::string& chain, uint32_t number,
                       StoredMessageKey& out);
    // The message is read: its key goes, its nonce stays.
    void EraseMessageKey(const std::string& peer, const std::string& session, const std::string& chain,
                         uint32_t number, const std::string& nonce);
    // What nothing can need any more goes: replaced prekeys, unused sessions
    // and keys of messages that never came, older than `beforeMs`; sent
    // copies nobody confirmed, a group's older than `groupBeforeMs`.
    void PurgeSessions(int64_t beforeMs, int64_t groupBeforeMs);
    // Every session, every key of a message and this device's own prekeys:
    // those from before sessions were between devices open nothing any more.
    void DropSessions();
    // A device that is off its ID's list: the sessions with it, its keys,
    // and what waited to go to it.
    void DropDevice(const std::string& address);
    // Everything that waits to go out (this device left its ID).
    void DropOutbox();

private:
    // Up to when a conversation was read on another device (0: no mark); the caller holds the lock.
    int64_t ReadElsewhereLocked(const std::string& conversationId);
    void PutConversationLocked(const UltraIMConversation& conversation);

    std::string connection_;
    std::string providerId_ = "direct";
    std::mutex  mutex_;
};

} // namespace UltraIMDirect
