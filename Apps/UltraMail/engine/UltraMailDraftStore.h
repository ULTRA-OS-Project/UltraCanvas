// Apps/UltraMail/engine/UltraMailDraftStore.h
// The messages being written that were kept instead of sent: closing a compose
// window asks whether to save them, and they are then listed in the account's
// Drafts folder until they are sent or deleted.
//
// They are kept on this computer only, in a database of their own (drafts.db,
// encrypted like the others - UltraMailStorage.h), and never uploaded: the
// sync does not know about them, so it can neither delete nor overwrite one.
// They are not in the outbox either, whose rows are messages to be sent.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailComposer.h"   // Draft
#include "UltraMailTypes.h"      // MessageEnvelope

#include <UltraDatabase/UltraDatabaseCore.h>

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

class UltraCryptSecureBuffer;

namespace UltraMail {

struct SavedDraft {
    int64_t     id = 0;            // 0 = not saved yet
    std::string accountId;
    int64_t     savedAt = 0;       // epoch seconds, set by Save
    Draft       draft;             // body / textBody / inlineParts, no richBody
    int         attachments = 0;   // how many `draft.attachments` holds, also in a listing
};

class DraftStore {
public:
    UltraDbResult Open(const std::string& connectionName, const std::string& databasePath,
                       std::shared_ptr<const UltraCryptSecureBuffer> encryptionKey = nullptr);
    bool IsOpen() const { return !connection_.empty(); }

    // Keeps `saved`: a new draft (id 0, or one deleted meanwhile) is added and
    // given its id, one that is kept already is replaced. Sets savedAt.
    UltraDbResult Save(SavedDraft& saved);
    // The whole draft, its attachments and pictures included. `found` false
    // (and Ok) when there is none with this id.
    UltraDbResult Load(int64_t id, SavedDraft& out, bool& found) const;
    // An account's drafts, the latest first, as a list shows them: the
    // addresses, the subject and how many attachments - no bodies, no parts.
    UltraDbResult List(const std::string& accountId, std::vector<SavedDraft>& out) const;
    UltraDbResult Count(const std::string& accountId, int& out) const;
    UltraDbResult Remove(int64_t id);
    // Every draft of an account that is removed from UltraMail.
    UltraDbResult RemoveAccount(const std::string& accountId);
    // Adds every account id a draft is filed under.
    UltraDbResult AddOwners(std::set<std::string>& accountIds) const;

private:
    std::string connection_;
};

// The folder a kept draft is listed in when the account's server has no Drafts
// folder. It exists in the folder tree only.
inline constexpr const char* kLocalDraftsFolder = "Drafts";

// A kept draft stands in the message list beside the server's own drafts, so
// it needs a UID there no server message has: IMAP's (and the JMAP plug-in's)
// are 32-bit numbers, a kept draft's are above them.
inline constexpr int64_t kLocalDraftUidBase = int64_t{1} << 32;
inline bool    IsLocalDraftUid(int64_t uid) { return uid > kLocalDraftUidBase; }
inline int64_t LocalDraftUid(int64_t draftId) { return kLocalDraftUidBase + draftId; }
inline int64_t LocalDraftId(int64_t uid) { return uid - kLocalDraftUidBase; }

// The draft as a row of `folder` in the message list: read, dated when it was
// saved.
MessageEnvelope DraftEnvelope(const SavedDraft& saved, const std::string& folder);
// The draft as a complete RFC 5322 message, for the reading pane. Never sent
// or uploaded: sending goes from the compose window.
std::string DraftMessageText(const SavedDraft& saved);

} // namespace UltraMail
