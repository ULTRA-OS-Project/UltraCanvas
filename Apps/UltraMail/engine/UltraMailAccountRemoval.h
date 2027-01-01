// Apps/UltraMail/engine/UltraMailAccountRemoval.h
// Deleting an account from UltraMail: everything kept for it on this computer
// goes - its mail, folders and verdicts (mail.db), its drafts (drafts.db), the
// messages waiting in its outbox (outbox.db), its message files, and its
// password, sign-in tokens and S/MIME identity in the vault. One list, here,
// so nothing an account gains later is forgotten when it goes: a store that
// keeps something per account is added to AccountHoldings.
//
// What cannot go at once - the vault is locked, a mail check that was running
// writes a message back after it, a file is open in another program - goes at
// the next start: the mail store remembers the removed account until
// FinishAccountRemovals has found nothing of it left.
//
// Earlier versions left the S/MIME identity and the outbox messages of a
// removed account behind, and did not remember it. Once, after the update from
// one, FinishAccountRemovals looks for what belongs to no account any more and
// deletes it as well (LocalStore::HasUnknownRemovals).
//
// Mail on the server is not touched.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailCredentialVault.h"
#include "UltraMailDraftStore.h"
#include "UltraMailLocalStore.h"
#include "UltraMailOutbox.h"

#include <string>
#include <vector>

namespace UltraMail {

// Where an account's data is kept.
struct AccountHoldings {
    LocalStore&      store;
    DraftStore&      drafts;
    OutboxStore&     outbox;
    CredentialVault& vault;
    std::string      mailDir;   // UTF-8; the message files are in <mailDir>/<account id>
};

struct AccountRemoval {
    // Of the account itself and its mail. An error: nothing was deleted.
    UltraDbResult result;
    // What is still there, each with the reason - English, for the trace.
    std::vector<std::string> left;
};

AccountRemoval RemoveAccountData(const AccountHoldings& holdings, const std::string& accountId);

// Deletes what is left of the accounts removed before, and forgets those of
// which nothing is. For the moment the vault opens and before the mail checks
// start: a worker of the time of the removal must not be running any more.
// An account added again since is left alone. Returns what is still there.
std::vector<std::string> FinishAccountRemovals(const AccountHoldings& holdings);

} // namespace UltraMail
