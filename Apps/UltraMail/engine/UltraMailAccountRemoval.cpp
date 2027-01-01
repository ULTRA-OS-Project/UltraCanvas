// Apps/UltraMail/engine/UltraMailAccountRemoval.cpp
// See UltraMailAccountRemoval.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailAccountRemoval.h"

#include "UltraMailSecureKeys.h"

#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <system_error>

namespace UltraMail {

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
