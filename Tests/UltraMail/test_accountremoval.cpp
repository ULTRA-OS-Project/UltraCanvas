// Tests/UltraMail/test_accountremoval.cpp
// An account deleted from UltraMail leaves nothing on this computer
// (UltraMailAccountRemoval.h): not in any table of the three databases, not in
// the vault, not among the message files - and the other account loses
// nothing. What cannot go at once (a locked vault, a mail check that was still
// running) goes at the next start; an account added again keeps its data.
// UltraMail's privacy declaration promises it (Docs/Legal/Privacy/UltraMail.md,
// section 3.2).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraMailAccountRemoval.h"
#include "UltraMailSecureKeys.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/UltraCryptCore.h"

#include <UltraDatabase/UltraDatabase.h>
#include <UltraVault/UltraVault.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraMail;
namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

namespace {

int64_t Number(const std::string& connection, const std::string& sql, const std::vector<UltraDbValue>& values = {}) {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection, sql, values, rs);
    REQUIRE(q.success);
    return rs.Empty() ? 0 : rs.Row(0)["n"].AsInt64();
}

// A mailbox of two accounts, on disk as UltraMail keeps it.
struct Mailbox {
    fs::path        dir;
    std::string     mail, outboxDb, draftsDb;   // connection names
    LocalStore      store;
    DraftStore      drafts;
    OutboxStore     outbox;
    CredentialVault vault;

    explicit Mailbox(const std::string& tag)
        : dir(fs::temp_directory_path() / PathFromUtf8("ultramail-removal-" + tag)),
          mail("removal-mail-" + tag), outboxDb("removal-outbox-" + tag), draftsDb("removal-drafts-" + tag) {
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
        REQUIRE(store.Open(mail, ":memory:").success);
        REQUIRE(drafts.Open(draftsDb, ":memory:").success);
        REQUIRE(outbox.Open(outboxDb, ":memory:").success);
        vault = CredentialVault(PathToUtf8(dir / "vault"));
        REQUIRE(vault.TryAutoUnlock());
    }
    ~Mailbox() {
        vault.Lock();
        std::error_code ec;
        fs::remove_all(dir, ec);
    }

    AccountHoldings Holdings() { return { store, drafts, outbox, vault, PathToUtf8(dir / "mail") }; }
    fs::path Files(const std::string& id) const { return dir / "mail" / PathFromUtf8(id); }

    // What a mail check writes: a message, its verdict, its file.
    void Receive(const std::string& id, int64_t uid) {
        Folder inbox;
        inbox.accountId = id; inbox.name = "INBOX"; inbox.role = FolderRole::Inbox;
        REQUIRE(store.UpsertFolder(inbox).success);
        MessageEnvelope m;
        m.accountId = id; m.folder = "INBOX"; m.uid = uid;
        m.subject = "Hello"; m.fromAddr = "max@example.org"; m.to = { id + "@example.com" }; m.date = 1700000000;
        REQUIRE(store.UpsertMessage(m).success);
        REQUIRE(store.SetSecurity(id, "INBOX", uid, MessageSecurity{}).success);
        fs::create_directories(Files(id) / "INBOX");
        std::ofstream(Files(id) / "INBOX" / (std::to_string(uid) + ".eml")) << "Subject: Hello\r\n\r\nHi";
    }

    // Everything UltraMail can keep for an account.
    void Fill(const std::string& id, bool withTokens) {
        Account a;
        a.accountId = id; a.email = id + "@example.com";
        REQUIRE(store.UpsertAccount(a).success);
        Receive(id, 1);

        Draft d;
        d.fromAddr = a.email; d.to = { "max@example.org" }; d.subject = "Unsent"; d.body = "Hi";
        Attachment file;
        file.filename = "n.txt"; file.data = { 'h', 'i' };
        d.attachments.push_back(file);
        SavedDraft saved;
        saved.accountId = id; saved.draft = d;
        REQUIRE(drafts.Save(saved).success);
        int64_t waiting = 0, withdrawn = 0;
        REQUIRE(outbox.Enqueue(id, "smtps://smtp.example.com/", d, waiting).success);
        REQUIRE(outbox.Enqueue(id, "smtps://smtp.example.com/", d, withdrawn).success);
        REQUIRE(outbox.MarkWithdrawn(withdrawn).success);

        if (withTokens) REQUIRE(vault.StoreOAuthTokens(id, { "access-" + id, "refresh-" + id, 4000000000 }));
        else            REQUIRE(vault.Store(id, "password-" + id));
        SmimeIdentity identity;
        identity.certificatePem = "CERTIFICATE " + id;
        identity.privateKeyPem = "PRIVATE KEY " + id;
        REQUIRE(StoreSmimeIdentity(vault, id, identity));
    }

    // Rows naming the account, over every table that names accounts - a table
    // added later is asked as well. `removed_accounts` is the reminder itself.
    int64_t RowsOf(const std::string& id) const {
        int64_t rows = 0;
        for (const std::string& connection : { mail, outboxDb, draftsDb }) {
            UltraDbResultSet tables;
            REQUIRE(UltraDb_Query(connection,
                "SELECT m.name AS t FROM sqlite_master m JOIN pragma_table_info(m.name) c "
                "WHERE m.type='table' AND c.name='account_id' AND m.name<>'removed_accounts'", {}, tables).success);
            REQUIRE(!tables.Empty());
            for (const auto& row : tables)
                rows += Number(connection, "SELECT COUNT(*) AS n FROM " + row["t"].AsString() + " WHERE account_id=?",
                               { id });
        }
        return rows;
    }
    // Attachments whose message is gone: they name no account.
    int64_t LostParts() const {
        return Number(outboxDb, "SELECT COUNT(*) AS n FROM outbox_attachments WHERE outbox_id NOT IN "
                                "(SELECT id FROM outbox)")
             + Number(draftsDb, "SELECT COUNT(*) AS n FROM draft_parts WHERE draft_id NOT IN (SELECT id FROM drafts)");
    }
    // The vault's entries of the account, whatever they are for.
    int SecretsOf(const std::string& id) const {
        const std::string prefix = kVaultProfile.keyPrefix + id;
        int count = 0;
        for (const std::string& key : UltraVault::List(prefix))
            if (key == prefix || key[prefix.size()] == '.') ++count;
        return count;
    }
    std::vector<std::string> Remembered() const {
        std::vector<std::string> ids;
        REQUIRE(store.ListRemovedAccounts(ids).success);
        return ids;
    }
};

} // namespace

TEST(accountremoval_leaves_nothing_of_the_account_and_all_of_the_other) {
    UltraCrypt_Initialize();
    if (!UltraCrypt_IsAvailable()) return;   // a build without libsodium has no vault
    for (const bool tokens : { false, true }) {
        Mailbox box(tokens ? "tokens" : "password");
        box.Fill("erika", tokens);
        box.Fill("erika-work", !tokens);   // the other id starts like it
        const int64_t others = box.RowsOf("erika-work");
        const int othersSecrets = box.SecretsOf("erika-work");
        // Account, folder, message, verdict, draft and two in the outbox.
        REQUIRE_EQ(box.RowsOf("erika"), int64_t(7));
        REQUIRE_EQ(box.SecretsOf("erika"), tokens ? 5 : 3);
        int waiting = 0;
        REQUIRE(box.outbox.PendingCount("erika", waiting).success);
        REQUIRE_EQ(waiting, 1);   // the withdrawn one is not sent anyway

        const AccountRemoval removal = RemoveAccountData(box.Holdings(), "erika");
        REQUIRE(removal.result.success);
        REQUIRE(removal.left.empty());
        REQUIRE_EQ(box.RowsOf("erika"), int64_t(0));
        REQUIRE_EQ(box.SecretsOf("erika"), 0);
        REQUIRE_EQ(box.LostParts(), int64_t(0));
        REQUIRE(!fs::exists(box.Files("erika")));

        REQUIRE_EQ(box.RowsOf("erika-work"), others);
        REQUIRE_EQ(box.SecretsOf("erika-work"), othersSecrets);
        REQUIRE(fs::exists(box.Files("erika-work") / "INBOX" / "1.eml"));
        SmimeIdentity identity;
        REQUIRE(LoadSmimeIdentity(box.vault, "erika-work", identity));
        std::vector<OutboxItem> pending;
        REQUIRE(box.outbox.ListPending(pending).success);
        REQUIRE_EQ(pending.size(), std::size_t(1));
        REQUIRE_EQ(pending[0].accountId, std::string("erika-work"));
        REQUIRE_EQ(pending[0].draft.attachments.size(), std::size_t(1));
    }
}

TEST(accountremoval_deletes_later_what_a_running_check_wrote_back) {
    UltraCrypt_Initialize();
    if (!UltraCrypt_IsAvailable()) return;
    Mailbox box("late");
    box.Fill("erika", /*withTokens=*/true);
    box.Fill("work", /*withTokens=*/false);
    REQUIRE(RemoveAccountData(box.Holdings(), "erika").left.empty());
    // The check that was running: one more message, and a refreshed sign-in.
    box.Receive("erika", 2);
    REQUIRE(box.vault.StoreOAuthTokens("erika", { "new", "new", 4000000000 }));
    REQUIRE(box.RowsOf("erika") > 0);

    REQUIRE(box.Remembered() == std::vector<std::string>{ "erika" });
    const int64_t others = box.RowsOf("work");
    REQUIRE(FinishAccountRemovals(box.Holdings()).empty());   // the next start
    REQUIRE_EQ(box.RowsOf("erika"), int64_t(0));
    REQUIRE_EQ(box.SecretsOf("erika"), 0);
    REQUIRE(!fs::exists(box.Files("erika")));
    REQUIRE(box.Remembered().empty());                        // and its name goes too
    REQUIRE_EQ(box.RowsOf("work"), others);
    REQUIRE_EQ(box.SecretsOf("work"), 3);
}

TEST(accountremoval_with_a_locked_vault_deletes_the_secrets_when_it_opens) {
    UltraCrypt_Initialize();
    if (!UltraCrypt_IsAvailable()) return;
    Mailbox box("locked");
    box.Fill("erika", /*withTokens=*/false);
    box.vault.Lock();
    const AccountRemoval removal = RemoveAccountData(box.Holdings(), "erika");
    REQUIRE(removal.result.success);
    REQUIRE_EQ(removal.left.size(), std::size_t(1));   // said, not passed over
    REQUIRE_EQ(box.RowsOf("erika"), int64_t(0));
    // Still locked at the next start: not forgotten.
    REQUIRE_EQ(FinishAccountRemovals(box.Holdings()).size(), std::size_t(1));
    REQUIRE(box.Remembered() == std::vector<std::string>{ "erika" });

    REQUIRE(box.vault.TryAutoUnlock());
    REQUIRE_EQ(box.SecretsOf("erika"), 3);
    REQUIRE(FinishAccountRemovals(box.Holdings()).empty());
    REQUIRE_EQ(box.SecretsOf("erika"), 0);
    REQUIRE(box.Remembered().empty());
}

TEST(accountremoval_keeps_an_account_added_again) {
    UltraCrypt_Initialize();
    if (!UltraCrypt_IsAvailable()) return;
    Mailbox box("again");
    box.Fill("erika", /*withTokens=*/false);
    REQUIRE(RemoveAccountData(box.Holdings(), "erika").result.success);
    box.Fill("erika", /*withTokens=*/false);
    REQUIRE(box.Remembered().empty());
    REQUIRE(FinishAccountRemovals(box.Holdings()).empty());
    REQUIRE_EQ(box.RowsOf("erika"), int64_t(7));
    REQUIRE_EQ(box.SecretsOf("erika"), 3);
    REQUIRE(fs::exists(box.Files("erika") / "INBOX" / "1.eml"));
}

TEST(accountremoval_without_an_id_deletes_nothing) {
    UltraCrypt_Initialize();
    if (!UltraCrypt_IsAvailable()) return;
    Mailbox box("noid");
    box.Fill("erika", /*withTokens=*/false);
    REQUIRE(!RemoveAccountData(box.Holdings(), "").result.success);
    REQUIRE_EQ(box.RowsOf("erika"), int64_t(7));
    REQUIRE(fs::exists(box.Files("erika") / "INBOX" / "1.eml"));
}
