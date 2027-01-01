// Apps/UltraMail/engine/UltraMailAccountRemoval.cpp
// See UltraMailAccountRemoval.h.
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailAccountRemoval.h"

#include "UltraMailSecureKeys.h"

#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <system_error>

namespace UltraMail {

namespace {

// An id as UltraMail makes them from the address. What is found in a store is
// only taken for an account's when it looks like one: it names a folder that
// is deleted with everything in it.
bool IsAccountId(const std::string& id) {
    return !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
    });
}

// Who an earlier version removed: the accounts something is kept for that are
// not there any more. What cannot be looked into now is the next time.
void FindUnknownRemovals(const AccountHoldings& holdings) {
    std::vector<Account> accounts;
    if (!holdings.store.ListAccounts(accounts)) return;   // or every account would count as removed

    std::set<std::string> owners;
    bool complete = true;
    if (!holdings.store.AddMailOwners(owners)) complete = false;
    if (!holdings.outbox.IsOpen() || !holdings.outbox.AddOwners(owners)) complete = false;
    if (!holdings.drafts.IsOpen() || !holdings.drafts.AddOwners(owners)) complete = false;
    if (!AddSecretOwners(holdings.vault, owners)) complete = false;

    for (const Account& account : accounts) owners.erase(account.accountId);
    std::erase_if(owners, [](const std::string& id) { return !IsAccountId(id); });
    holdings.store.NoteUnknownRemovals(owners, complete);
}

} // namespace

AccountRemoval RemoveAccountData(const AccountHoldings& holdings, const std::string& accountId) {
    AccountRemoval removal;
    // An empty id would name the folder of every account's message files.
    if (accountId.empty()) {
        removal.result = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "account id must not be empty");
        return removal;
    }
    // First, and remembered with it: from here on the rest goes, now or later.
    removal.result = holdings.store.RemoveAccount(accountId);
    if (!removal.result) return removal;

    if (!RemoveAccountSecrets(holdings.vault, accountId))
        removal.left.push_back(holdings.vault.IsUnlocked() ? "its credentials" : "its credentials (the vault is locked)");

    if (!holdings.outbox.IsOpen())
        removal.left.push_back("its messages in the outbox (the outbox is not open)");
    else if (UltraDbResult r = holdings.outbox.RemoveAccount(accountId); !r)
        removal.left.push_back("its messages in the outbox: " + r.message);

    if (!holdings.drafts.IsOpen())
        removal.left.push_back("its drafts (drafts.db is not open)");
    else if (UltraDbResult r = holdings.drafts.RemoveAccount(accountId); !r)
        removal.left.push_back("its drafts: " + r.message);

    if (!holdings.mailDir.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(UltraCanvas::PathFromUtf8(holdings.mailDir) / UltraCanvas::PathFromUtf8(accountId),
                                    ec);
        if (ec) removal.left.push_back("its message files (error " + std::to_string(ec.value()) + ")");
    }
    return removal;
}

std::vector<std::string> FinishAccountRemovals(const AccountHoldings& holdings) {
    std::vector<std::string> removed, left;
    if (holdings.store.HasUnknownRemovals()) FindUnknownRemovals(holdings);
    if (!holdings.store.ListRemovedAccounts(removed)) return left;
    for (const std::string& accountId : removed) {
        const AccountRemoval removal = RemoveAccountData(holdings, accountId);
        if (!removal.result) left.push_back(accountId + ": " + removal.result.message);
        for (const std::string& what : removal.left) left.push_back(accountId + ": " + what);
        if (removal.result && removal.left.empty()) holdings.store.ForgetRemovedAccount(accountId);
    }
    return left;
}

} // namespace UltraMail
