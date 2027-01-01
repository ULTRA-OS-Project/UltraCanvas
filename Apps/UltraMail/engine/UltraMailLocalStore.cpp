// Apps/UltraMail/engine/UltraMailLocalStore.cpp
// LocalStore implementation on top of UltraDatabase.
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailLocalStore.h"

#include <ctime>

#include <UltraDatabase/UltraDatabase.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <mutex>
#include <set>
#include <sstream>
#include <string>

namespace UltraMail {

namespace {

std::string Lower(const std::string& s) {
    std::string r = s;
    std::transform(r.begin(), r.end(), r.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return r;
}

std::string Trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string Join(const std::vector<std::string>& parts, char sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out.push_back(sep);
        out += parts[i];
    }
    return out;
}

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    if (s.empty()) return out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, sep)) out.push_back(item);
    return out;
}

// Read one message row (columns in the fixed order used by the SELECTs below).
MessageEnvelope RowToEnvelope(const UltraDbRow& row) {
    MessageEnvelope m;
    m.accountId = row["account_id"].AsString();
    m.folder    = row["folder"].AsString();
    m.uid       = row["uid"].AsInt64();
    m.messageId = row["message_id"].AsString();
    m.inReplyTo = row["in_reply_to"].AsString();
    m.subject   = row["subject"].AsString();
    m.fromName  = row["from_name"].AsString();
    m.fromAddr  = row["from_addr"].AsString();
    m.to        = Split(row["to_addrs"].AsString(), '\n');
    m.date      = row["date"].AsInt64();
    m.flags     = row["flags"].AsU32();
    return m;
}

// Whether a message is on the "needs an answer" list: the user's own choice
// (answer_mark) when there is one, else the automatic rule.
bool NeedsAnswerFor(bool eligible, uint32_t flags, int64_t answerMark) {
    if (answerMark > 0) return true;
    if (answerMark < 0) return false;
    return eligible && (flags & Flag_Answered) == 0;
}

// Whether a message can wait for a reply at all: sent to the account's own
// address (`ownLower`, lower case), not by the account itself, not bulk mail,
// and in the inbox.
bool EligibleFor(const std::string& ownLower, bool inInbox,
                 const std::vector<std::string>& to, const std::string& fromAddr,
                 bool automated) {
    if (ownLower.empty() || !inInbox || automated) return false;
    if (Lower(fromAddr) == ownLower) return false;
    for (const auto& addr : to)
        if (Lower(addr) == ownLower) return true;
    return false;
}

const char* kMsgColumns =
    "account_id, folder, uid, message_id, in_reply_to, subject, "
    "from_name, from_addr, to_addrs, date, flags";

} // namespace

struct LocalStore::WrittenToCache {
    struct Entry {
        std::string                       stamp;
        std::shared_ptr<const AddressSet> addresses;
    };
    std::mutex                    mutex;
    std::map<std::string, Entry>  byAccount;
};

// ---- Open / schema ---------------------------------------------------------

UltraDbResult LocalStore::Open(const std::string& connectionName,
                               const std::string& databasePath,
                               std::shared_ptr<const UltraCryptSecureBuffer> encryptionKey) {
    UltraDbConnectionConfig cfg;
    cfg.name     = connectionName;
    cfg.driver   = "sqlite";
    cfg.database = databasePath;
    cfg.encryptionKey = std::move(encryptionKey);
    UltraDbResult reg = UltraDb_RegisterConnection(cfg);
    if (!reg) return reg;
    writtenTo_ = std::make_shared<WrittenToCache>();

    connection_ = connectionName;

    // Write-ahead logging: a reader never waits for a writer, and a commit no
    // longer forces the disk (synchronous=NORMAL is crash-safe under WAL; only
    // the last commits before a power cut can be lost, and the next sync
    // fetches them again). The background sync writes a row per message, and
    // in the default rollback journal every one of those was its own fsync -
    // with the UI reading the same file, switching accounts while a sync ran
    // took 10-20 seconds. journal_mode is stored in the file; synchronous is
    // per connection, so both are set on every open. Not for ":memory:",
    // which has no journal file.
    if (databasePath != ":memory:") {
        UltraDb_Exec(connection_, "PRAGMA journal_mode=WAL");
        UltraDb_Exec(connection_, "PRAGMA synchronous=NORMAL");
    }

    // 0: a new file.
    int version = 0;
    if (UltraDbResult v = UltraDb_GetSchemaVersion(connection_, version); !v) return v;

    std::vector<UltraDbMigration> steps = {
        { 1, "initial schema",
          "CREATE TABLE accounts("
          "  account_id TEXT PRIMARY KEY,"
          "  display_name TEXT,"
          "  email TEXT,"
          "  short_name TEXT);"
          "CREATE TABLE folders("
          "  account_id TEXT NOT NULL,"
          "  name TEXT NOT NULL,"
          "  role TEXT,"
          "  uidvalidity INTEGER DEFAULT 0,"
          "  uidnext INTEGER DEFAULT 0,"
          "  PRIMARY KEY(account_id, name));"
          "CREATE TABLE messages("
          "  account_id TEXT NOT NULL,"
          "  folder TEXT NOT NULL,"
          "  uid INTEGER NOT NULL,"
          "  message_id TEXT,"
          "  in_reply_to TEXT,"
          "  subject TEXT,"
          "  from_name TEXT,"
          "  from_addr TEXT,"
          "  to_addrs TEXT,"
          "  date INTEGER DEFAULT 0,"
          "  flags INTEGER DEFAULT 0,"
          "  eligible INTEGER DEFAULT 0,"
          "  needs_answer INTEGER DEFAULT 0,"
          "  PRIMARY KEY(account_id, folder, uid));"
          "CREATE INDEX idx_messages_folder ON messages(account_id, folder, date DESC);"
          "CREATE INDEX idx_messages_needs ON messages(account_id, needs_answer);" },
        { 2, "account server settings",
          "ALTER TABLE accounts ADD COLUMN imap_host TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN imap_port INTEGER DEFAULT 0;"
          "ALTER TABLE accounts ADD COLUMN imap_security TEXT DEFAULT 'ssl';"
          "ALTER TABLE accounts ADD COLUMN imap_username TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN imap_oauth INTEGER DEFAULT 0;"
          "ALTER TABLE accounts ADD COLUMN smtp_host TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN smtp_port INTEGER DEFAULT 0;"
          "ALTER TABLE accounts ADD COLUMN smtp_security TEXT DEFAULT 'starttls';"
          "ALTER TABLE accounts ADD COLUMN smtp_username TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN smtp_oauth INTEGER DEFAULT 0;"
          "ALTER TABLE accounts ADD COLUMN provider_name TEXT DEFAULT '';" },
        { 3, "folder selectable flag",
          // \Noselect container folders (e.g. Gmail's "[Gmail]"). Existing rows
          // default to selectable; the next folder sync fills in the real value.
          "ALTER TABLE folders ADD COLUMN selectable INTEGER DEFAULT 1;" },
        { 4, "sender security verdicts",
          // The content scan's verdict per message. Its own table (rather than
          // columns on `messages`) because an envelope upsert runs on every
          // header sync, long before a body exists to scan — a column would be
          // reset to "unscanned" on every one of them.
          "CREATE TABLE message_security("
          "  account_id TEXT NOT NULL,"
          "  folder TEXT NOT NULL,"
          "  uid INTEGER NOT NULL,"
          "  level TEXT DEFAULT 'unscanned',"
          "  score INTEGER DEFAULT 0,"
          "  bulk INTEGER DEFAULT 0,"
          "  reason TEXT DEFAULT '',"
          "  scanned_at INTEGER DEFAULT 0,"
          "  PRIMARY KEY(account_id, folder, uid));" },
        { 5, "authentication method per server",
          // 'auto' keeps what existing accounts did: whatever the server offers.
          "ALTER TABLE accounts ADD COLUMN imap_auth TEXT DEFAULT 'auto';"
          "ALTER TABLE accounts ADD COLUMN smtp_auth TEXT DEFAULT 'auto';" },
        { 6, "manual needs-answer mark",
          // 0 = the automatic rule, 1 = the user said it needs an answer,
          // -1 = the user said it does not (LocalStore::SetNeedsAnswer).
          "ALTER TABLE messages ADD COLUMN answer_mark INTEGER DEFAULT 0;" },
        { 7, "attachment count per message",
          // -1 = not counted yet; filled when a body is downloaded or read.
          "ALTER TABLE message_security ADD COLUMN attachments INTEGER DEFAULT -1;" },
        { 8, "account signature",
          // 'none' keeps what existing accounts did: no signature.
          "ALTER TABLE accounts ADD COLUMN signature_kind TEXT DEFAULT 'none';"
          "ALTER TABLE accounts ADD COLUMN signature_text TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN signature_html TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN signature_replies INTEGER DEFAULT 1;" },
        { 9, "folder hierarchy separator",
          // '' until the next folder list fills it in; the names are read
          // with a separator worked out from them meanwhile.
          "ALTER TABLE folders ADD COLUMN delimiter TEXT DEFAULT '';" },
        { 10, "verified sender domain",
          // '' = nothing proved the From domain (or scanned before this).
          "ALTER TABLE message_security ADD COLUMN verified_domain TEXT DEFAULT '';"
          "ALTER TABLE message_security ADD COLUMN verified_by TEXT DEFAULT '';" },
        { 11, "finding codes",
          // '' = no findings (or scanned before this; kThreatRulesRevision
          // has every older verdict scanned again).
          "ALTER TABLE message_security ADD COLUMN findings TEXT DEFAULT '';" },
        { 12, "incoming server protocol",
          // 'imap' keeps what existing accounts did; 'jmap' reads the same
          // imap_* columns as a JMAP server (host, port, username, auth).
          "ALTER TABLE accounts ADD COLUMN incoming_protocol TEXT DEFAULT 'imap';" },
        { 13, "account mail security defaults",
          // '' keeps what existing accounts did: new messages start unsigned
          // and unencrypted. pgp_key '' = the key for the account's address.
          "ALTER TABLE accounts ADD COLUMN security_method TEXT DEFAULT '';"
          "ALTER TABLE accounts ADD COLUMN security_sign INTEGER DEFAULT 1;"
          "ALTER TABLE accounts ADD COLUMN security_encrypt INTEGER DEFAULT 0;"
          "ALTER TABLE accounts ADD COLUMN pgp_key TEXT DEFAULT '';" },
        { 14, "folders downloaded without being opened",
          // 'inbox' keeps what existing accounts did.
          "ALTER TABLE accounts ADD COLUMN folder_download TEXT DEFAULT 'inbox';" },
        { 15, "removed accounts",
          // Until nothing of them is left (UltraMailAccountRemoval.h). The
          // row without an id: HasUnknownRemovals.
          std::string("CREATE TABLE removed_accounts(account_id TEXT PRIMARY KEY);")
              + (version > 0 ? "INSERT INTO removed_accounts(account_id) VALUES('');" : "") },
    };
    UltraDbResult migrated = UltraDb_Migrate(connection_, steps);
    if (!migrated) return migrated;
    RepairInboxRole();
    return migrated;
}

void LocalStore::RepairInboxRole() {
    // The accounts whose inbox mail has no INBOX folder row with the inbox
    // role: a row re-created without one by SetFolderUidState after
    // ClearAccountMail, or the role lost to a server that lists its inbox as
    // "Inbox". Their account bar counted nothing and none of their inbox
    // mail could wait for a reply.
    UltraDbResultSet broken;
    if (!UltraDb_Query(connection_,
            "SELECT DISTINCT m.account_id AS a, COALESCE(acc.email, '') AS e "
            "FROM messages m LEFT JOIN accounts acc ON acc.account_id = m.account_id "
            "WHERE m.folder = 'INBOX' AND NOT EXISTS (SELECT 1 FROM folders f "
            "  WHERE f.account_id = m.account_id AND f.name = 'INBOX' AND f.role = 'inbox')",
            {}, broken) || broken.Empty())
        return;
    for (const auto& row : broken) {
        const std::string account = row["a"].AsString();
        const std::string ownLower = Lower(row["e"].AsString());
        UltraDbResultSet rs;
        if (!UltraDb_Query(connection_,
                "SELECT uid, from_addr, to_addrs, flags, answer_mark FROM messages "
                "WHERE account_id = ? AND folder = 'INBOX'", { account }, rs))
            continue;
        UltraDbHandle tx = UltraDb_Begin(connection_);
        if (tx == UltraDbInvalidHandle) continue;
        UltraDb_ExecInTx(tx,
            "INSERT INTO folders(account_id, name, role) VALUES(?, 'INBOX', 'inbox') "
            "ON CONFLICT(account_id, name) DO UPDATE SET role = 'inbox'", { account });
        // Each message's eligibility as UpsertMessage works it out in the
        // inbox; the user's own needs-answer mark stays as it was.
        for (const auto& m : rs) {
            const bool eligible = EligibleFor(ownLower, true, Split(m["to_addrs"].AsString(), '\n'),
                                              m["from_addr"].AsString(), false);
            const bool needs = NeedsAnswerFor(eligible, m["flags"].AsU32(),
                                              m["answer_mark"].AsInt64());
            UltraDb_ExecInTx(tx,
                "UPDATE messages SET eligible = ?, needs_answer = ? "
                "WHERE account_id = ? AND folder = 'INBOX' AND uid = ?",
                { eligible ? 1 : 0, needs ? 1 : 0, account, m["uid"].AsInt64() });
        }
        UltraDb_Commit(tx);
    }
}

// ---- Accounts --------------------------------------------------------------

UltraDbResult LocalStore::UpsertAccount(const Account& a) {
    if (a.accountId.empty())
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "account id must not be empty");
    UltraDbResult saved = UltraDb_Exec(connection_,
        "INSERT INTO accounts(account_id, display_name, email, short_name, "
        "  imap_host, imap_port, imap_security, imap_username, imap_oauth, "
        "  smtp_host, smtp_port, smtp_security, smtp_username, smtp_oauth, "
        "  provider_name, imap_auth, smtp_auth, incoming_protocol) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(account_id) DO UPDATE SET "
        "display_name=excluded.display_name, email=excluded.email, "
        "short_name=excluded.short_name, "
        "imap_host=excluded.imap_host, imap_port=excluded.imap_port, "
        "imap_security=excluded.imap_security, imap_username=excluded.imap_username, "
        "imap_oauth=excluded.imap_oauth, "
        "smtp_host=excluded.smtp_host, smtp_port=excluded.smtp_port, "
        "smtp_security=excluded.smtp_security, smtp_username=excluded.smtp_username, "
        "smtp_oauth=excluded.smtp_oauth, provider_name=excluded.provider_name, "
        "imap_auth=excluded.imap_auth, smtp_auth=excluded.smtp_auth, "
        "incoming_protocol=excluded.incoming_protocol",
        { a.accountId, a.displayName, a.email, a.shortName,
          a.imap.host, static_cast<int64_t>(a.imap.port), ToString(a.imap.security),
          a.imap.username, static_cast<int64_t>(a.imap.oauth ? 1 : 0),
          a.smtp.host, static_cast<int64_t>(a.smtp.port), ToString(a.smtp.security),
          a.smtp.username, static_cast<int64_t>(a.smtp.oauth ? 1 : 0),
          a.providerName, ToString(a.imap.auth), ToString(a.smtp.auth),
          ToString(a.imap.protocol) });
    if (!saved) return saved;
    ForgetRemovedAccount(a.accountId);   // added again
    return saved;
}

UltraDbResult LocalStore::ListAccounts(std::vector<Account>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT account_id, display_name, email, short_name, "
        "  imap_host, imap_port, imap_security, imap_username, imap_oauth, "
        "  smtp_host, smtp_port, smtp_security, smtp_username, smtp_oauth, "
        "  provider_name, imap_auth, smtp_auth, incoming_protocol, "
        "  signature_kind, signature_text, signature_html, signature_replies, "
        "  security_method, security_sign, security_encrypt, pgp_key, folder_download "
        "FROM accounts "
        "ORDER BY short_name", rs);
    if (!q) return q;
    for (const auto& row : rs) {
        Account a;
        a.accountId   = row["account_id"].AsString();
        a.displayName = row["display_name"].AsString();
        a.email       = row["email"].AsString();
        a.shortName   = row["short_name"].AsString();
        a.imap.host     = row["imap_host"].AsString();
        a.imap.port     = row["imap_port"].AsInt();
        a.imap.security = MailSecurityFromString(row["imap_security"].AsString());
        a.imap.username = row["imap_username"].AsString();
        a.imap.oauth    = row["imap_oauth"].AsInt() != 0;
        a.smtp.host     = row["smtp_host"].AsString();
        a.smtp.port     = row["smtp_port"].AsInt();
        a.smtp.security = MailSecurityFromString(row["smtp_security"].AsString());
        a.smtp.username = row["smtp_username"].AsString();
        a.smtp.oauth    = row["smtp_oauth"].AsInt() != 0;
        a.providerName  = row["provider_name"].AsString();
        a.imap.auth     = MailAuthFromString(row["imap_auth"].AsString());
        a.smtp.auth     = MailAuthFromString(row["smtp_auth"].AsString());
        a.imap.protocol = MailProtocolFromString(row["incoming_protocol"].AsString());
        a.signature.kind      = SignatureKindFromString(row["signature_kind"].AsString());
        a.signature.text      = row["signature_text"].AsString();
        a.signature.html      = row["signature_html"].AsString();
        a.signature.onReplies = row["signature_replies"].AsInt() != 0;
        a.security.method     = row["security_method"].AsString();
        a.security.sign       = row["security_sign"].AsInt() != 0;
        a.security.encrypt    = row["security_encrypt"].AsInt() != 0;
        a.security.openPgpKey = row["pgp_key"].AsString();
        a.folderDownload      = FolderDownloadFromString(row["folder_download"].AsString());
        out.push_back(std::move(a));
    }
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::SetAccountSignature(const std::string& accountId,
                                              const Signature& signature) {
    if (accountId.empty())
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "account id must not be empty");
    return UltraDb_Exec(connection_,
        "UPDATE accounts SET signature_kind=?, signature_text=?, signature_html=?, "
        "signature_replies=? WHERE account_id=?",
        { ToString(signature.kind), signature.text, signature.html,
          static_cast<int64_t>(signature.onReplies ? 1 : 0), accountId });
}

UltraDbResult LocalStore::SetAccountSecurity(const std::string& accountId,
                                             const AccountSecurity& security) {
    if (accountId.empty())
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "account id must not be empty");
    return UltraDb_Exec(connection_,
        "UPDATE accounts SET security_method=?, security_sign=?, security_encrypt=?, "
        "pgp_key=? WHERE account_id=?",
        { security.method, static_cast<int64_t>(security.sign ? 1 : 0),
          static_cast<int64_t>(security.encrypt ? 1 : 0), security.openPgpKey, accountId });
}

UltraDbResult LocalStore::SetAccountFolderDownload(const std::string& accountId,
                                                   FolderDownload choice) {
    if (accountId.empty())
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "account id must not be empty");
    return UltraDb_Exec(connection_, "UPDATE accounts SET folder_download=? WHERE account_id=?",
                        { ToString(choice), accountId });
}

UltraDbResult LocalStore::RemoveAccount(const std::string& accountId) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    for (const char* sql : { "DELETE FROM messages WHERE account_id=?",
                             "DELETE FROM message_security WHERE account_id=?",
                             "DELETE FROM folders WHERE account_id=?",
                             "DELETE FROM accounts WHERE account_id=?",
                             "INSERT INTO removed_accounts(account_id) VALUES(?) ON CONFLICT(account_id) DO NOTHING" })
        if (UltraDbResult r = UltraDb_ExecInTx(tx, sql, { accountId }); !r) { UltraDb_Rollback(tx); return r; }
    return UltraDb_Commit(tx);
}

UltraDbResult LocalStore::ListRemovedAccounts(std::vector<std::string>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT account_id FROM removed_accounts WHERE account_id<>'' "
        "AND account_id NOT IN (SELECT account_id FROM accounts)", {}, rs);
    if (!q) return q;
    for (const auto& row : rs) out.push_back(row["account_id"].AsString());
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::ForgetRemovedAccount(const std::string& accountId) {
    return UltraDb_Exec(connection_, "DELETE FROM removed_accounts WHERE account_id=?", { accountId });
}

bool LocalStore::HasUnknownRemovals() const {
    UltraDbResultSet rs;
    return UltraDb_Query(connection_, "SELECT account_id FROM removed_accounts WHERE account_id=''", {}, rs)
           && !rs.Empty();
}

UltraDbResult LocalStore::NoteUnknownRemovals(const std::set<std::string>& accountIds, bool complete) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    for (const std::string& id : accountIds)
        if (UltraDbResult r = UltraDb_ExecInTx(tx,
                "INSERT INTO removed_accounts(account_id) VALUES(?) ON CONFLICT(account_id) DO NOTHING", { id }); !r) {
            UltraDb_Rollback(tx);
            return r;
        }
    if (complete)
        if (UltraDbResult r = UltraDb_ExecInTx(tx, "DELETE FROM removed_accounts WHERE account_id=''"); !r) {
            UltraDb_Rollback(tx);
            return r;
        }
    return UltraDb_Commit(tx);
}

UltraDbResult LocalStore::AddMailOwners(std::set<std::string>& accountIds) const {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT account_id FROM folders UNION SELECT account_id FROM messages "
        "UNION SELECT account_id FROM message_security", {}, rs);
    if (!q) return q;
    for (const auto& row : rs) accountIds.insert(row["account_id"].AsString());
    return UltraDbResult::Ok();
}

// ---- Folders ---------------------------------------------------------------

UltraDbResult LocalStore::UpsertFolder(const Folder& f) {
    return UltraDb_Exec(connection_,
        "INSERT INTO folders(account_id, name, role, uidvalidity, uidnext, selectable, delimiter) "
        "VALUES(?, ?, ?, ?, ?, ?, ?) "
        // The numbering is SetFolderUidState's alone: a folder list knows
        // none, and writing its zeros here wiped the stored UIDVALIDITY before
        // every inbox sync - which then never saw a renumbering.
        "ON CONFLICT(account_id, name) DO UPDATE SET "
        "role=excluded.role, selectable=excluded.selectable, "
        "delimiter=excluded.delimiter",
        { f.accountId, f.name, ToString(f.role), f.uidValidity, f.uidNext,
          static_cast<int64_t>(f.selectable ? 1 : 0), f.delimiter });
}

UltraDbResult LocalStore::RemoveFolder(const std::string& accountId, const std::string& folder) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    UltraDb_ExecInTx(tx, "DELETE FROM messages WHERE account_id=? AND folder=?",
                     { accountId, folder });
    UltraDb_ExecInTx(tx, "DELETE FROM message_security WHERE account_id=? AND folder=?",
                     { accountId, folder });
    UltraDb_ExecInTx(tx, "DELETE FROM folders WHERE account_id=? AND name=?",
                     { accountId, folder });
    return UltraDb_Commit(tx);
}

UltraDbResult LocalStore::ListFolders(const std::string& accountId,
                                      std::vector<Folder>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT account_id, name, role, uidvalidity, uidnext, selectable, delimiter "
        "FROM folders WHERE account_id=? ORDER BY name", { accountId }, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        Folder f;
        f.accountId   = row["account_id"].AsString();
        f.name        = row["name"].AsString();
        f.role        = FolderRoleFromString(row["role"].AsString());
        f.uidValidity = row["uidvalidity"].AsInt64();
        f.uidNext     = row["uidnext"].AsInt64();
        f.selectable  = row["selectable"].AsInt64() != 0;
        f.delimiter   = row["delimiter"].AsString();
        out.push_back(std::move(f));
    }
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::GetFolderUidValidity(const std::string& accountId,
                                               const std::string& folder,
                                               int64_t& out) const {
    out = 0;
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT uidvalidity FROM folders WHERE account_id=? AND name=?",
        { accountId, folder }, rs);
    if (!q) return q;
    if (!rs.Empty()) out = rs.Row(0)["uidvalidity"].AsInt64();
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::SetFolderUidState(const std::string& accountId,
                                            const std::string& folder,
                                            int64_t uidValidity, int64_t uidNext) {
    // Upsert so a folder that was never LIST-ed still records its UID state.
    // A row made here for INBOX - after ClearAccountMail dropped the folders,
    // before a folder list ran - carries the inbox role: the account bar's
    // counts and the waiting-for-reply rule find the inbox by it.
    return UltraDb_Exec(connection_,
        "INSERT INTO folders(account_id, name, role, uidvalidity, uidnext) "
        "VALUES(?, ?, CASE WHEN ? = 'INBOX' THEN 'inbox' ELSE NULL END, ?, ?) "
        "ON CONFLICT(account_id, name) DO UPDATE SET "
        "uidvalidity=excluded.uidvalidity, uidnext=excluded.uidnext",
        { accountId, folder, folder, uidValidity, uidNext });
}

// ---- Messages --------------------------------------------------------------

UltraDbResult LocalStore::UpsertMessage(const MessageEnvelope& m) {
    // Resolve the owning account's address and the folder role to decide
    // eligibility for "needs answer".
    std::string accountEmail;
    {
        UltraDbResultSet rs;
        UltraDbResult q = UltraDb_Query(connection_,
            "SELECT email FROM accounts WHERE account_id=?", { m.accountId }, rs);
        if (!q) return q;
        if (!rs.Empty()) accountEmail = rs.Row(0)["email"].AsString();
    }
    FolderRole role = FolderRole::Normal;
    {
        UltraDbResultSet rs;
        UltraDbResult q = UltraDb_Query(connection_,
            "SELECT role FROM folders WHERE account_id=? AND name=?",
            { m.accountId, m.folder }, rs);
        if (!q) return q;
        if (!rs.Empty()) role = FolderRoleFromString(rs.Row(0)["role"].AsString());
    }

    const bool eligible = EligibleFor(Lower(accountEmail), role == FolderRole::Inbox,
                                      m.to, m.fromAddr, m.automated);
    const bool needsAnswer = eligible && (m.flags & Flag_Answered) == 0;

    return UltraDb_Exec(connection_,
        "INSERT INTO messages(account_id, folder, uid, message_id, in_reply_to, "
        "subject, from_name, from_addr, to_addrs, date, flags, eligible, needs_answer) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(account_id, folder, uid) DO UPDATE SET "
        "message_id=excluded.message_id, in_reply_to=excluded.in_reply_to, "
        "subject=excluded.subject, from_name=excluded.from_name, "
        "from_addr=excluded.from_addr, to_addrs=excluded.to_addrs, "
        "date=excluded.date, flags=excluded.flags, eligible=excluded.eligible, "
        // A header re-sync must not undo the user's own needs-answer choice.
        "needs_answer=CASE WHEN messages.answer_mark > 0 THEN 1 "
        "                  WHEN messages.answer_mark < 0 THEN 0 "
        "                  ELSE excluded.needs_answer END",
        { m.accountId, m.folder, m.uid, m.messageId, m.inReplyTo, m.subject,
          m.fromName, m.fromAddr, Join(m.to, '\n'), m.date, m.flags,
          eligible ? 1 : 0, needsAnswer ? 1 : 0 });
}

UltraDbResult LocalStore::ListMessages(const std::string& accountId,
                                       const std::string& folder, int limit,
                                       std::vector<MessageEnvelope>& out) const {
    out.clear();
    std::string sql = std::string("SELECT ") + kMsgColumns +
        " FROM messages WHERE account_id=? AND folder=? ORDER BY date DESC";
    UltraDbParams params = { accountId, folder };
    if (limit > 0) { sql += " LIMIT ?"; params.push_back(limit); }

    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_, sql, params, rs);
    if (!q) return q;
    for (const auto& row : rs) out.push_back(RowToEnvelope(row));
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::GetMaxUid(const std::string& accountId,
                                    const std::string& folder, int64_t& out) const {
    out = 0;
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT COALESCE(MAX(uid), 0) AS m FROM messages "
        "WHERE account_id=? AND folder=?", { accountId, folder }, rs);
    if (!q) return q;
    if (!rs.Empty()) out = rs.Row(0)["m"].AsInt64();
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::ListUids(const std::string& accountId, const std::string& folder,
                                   std::vector<int64_t>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT uid FROM messages WHERE account_id=? AND folder=? ORDER BY uid",
        { accountId, folder }, rs);
    if (!q) return q;
    out.reserve(rs.Size());
    for (const auto& row : rs) out.push_back(row["uid"].AsInt64());
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::ListBlankUids(const std::string& accountId, const std::string& folder,
                                        std::vector<int64_t>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT uid FROM messages WHERE account_id=? AND folder=? AND COALESCE(date, 0)=0 "
        "AND COALESCE(from_addr, '')='' AND COALESCE(subject, '')='' "
        "AND COALESCE(message_id, '')='' ORDER BY uid",
        { accountId, folder }, rs);
    if (!q) return q;
    for (const auto& row : rs) out.push_back(row["uid"].AsInt64());
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::WeighSentRecipients(std::map<std::string, double>& out,
                                              int64_t now, double halfLifeDays) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT s.to_addrs AS t, s.date AS d FROM messages s JOIN folders sf "
        "ON sf.account_id = s.account_id AND sf.name = s.folder "
        "WHERE sf.role = 'sent' AND (s.flags & " + std::to_string(Flag_Deleted) + ")=0",
        {}, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        // A message dated in the future (a wrong clock) weighs as one sent now.
        const double ageDays =
            std::max<double>(0.0, static_cast<double>(now - row["d"].AsInt64()) / 86400.0);
        const double weight = halfLifeDays > 0.0 ? std::exp2(-ageDays / halfLifeDays) : 1.0;
        std::set<std::string> once;   // an address listed twice counts once
        for (std::string addr : Split(row["t"].AsString(), '\n')) {
            // "Name <addr>" or a bare address.
            const std::size_t lt = addr.rfind('<'), gt = addr.rfind('>');
            if (lt != std::string::npos && gt != std::string::npos && gt > lt)
                addr = addr.substr(lt + 1, gt - lt - 1);
            std::size_t b = 0, e = addr.size();
            while (b < e && std::isspace(static_cast<unsigned char>(addr[b]))) ++b;
            while (e > b && std::isspace(static_cast<unsigned char>(addr[e - 1]))) --e;
            addr = addr.substr(b, e - b);
            for (char& c : addr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!addr.empty() && once.insert(addr).second) out[addr] += weight;
        }
    }
    return UltraDbResult::Ok();
}

std::string LocalStore::NeedsAnswerRulesSql(int64_t now) const {
    if (needsAnswerRules_.maxAgeDays <= 0) return "1";
    const int64_t cutoff = now - static_cast<int64_t>(needsAnswerRules_.maxAgeDays) * 86400;
    // The user's own "needs an answer" mark counts whatever its age.
    return "(m.answer_mark > 0 OR m.date >= " + std::to_string(cutoff) + ")";
}

std::map<std::string, std::shared_ptr<const LocalStore::AddressSet>>
LocalStore::WrittenToSets() const {
    std::map<std::string, std::shared_ptr<const AddressSet>> out;
    if (!writtenTo_) return out;
    // One cheap pass says whose Sent mail changed since it was read.
    UltraDbResultSet stamps;
    if (!UltraDb_Query(connection_,
            "SELECT s.account_id AS a, COUNT(*) AS n, COALESCE(MAX(s.rowid), 0) AS r, "
            "COALESCE(SUM(s.uid), 0) AS u, COALESCE(SUM(length(s.to_addrs)), 0) AS l "
            "FROM messages s JOIN folders sf "
            "ON sf.account_id = s.account_id AND sf.name = s.folder "
            "WHERE sf.role = 'sent' GROUP BY s.account_id", {}, stamps))
        return out;
    std::lock_guard<std::mutex> lock(writtenTo_->mutex);
    std::map<std::string, WrittenToCache::Entry> kept;
    for (const auto& row : stamps) {
        const std::string account = row["a"].AsString();
        const std::string stamp = std::to_string(row["n"].AsInt64()) + ":" +
                                  std::to_string(row["r"].AsInt64()) + ":" +
                                  std::to_string(row["u"].AsInt64()) + ":" +
                                  std::to_string(row["l"].AsInt64());
        auto it = writtenTo_->byAccount.find(account);
        if (it != writtenTo_->byAccount.end() && it->second.stamp == stamp) {
            kept[account] = it->second;
            continue;
        }
        auto addresses = std::make_shared<AddressSet>();
        UltraDbResultSet rs;
        UltraDb_Query(connection_,
            "SELECT s.to_addrs AS t FROM messages s JOIN folders sf "
            "ON sf.account_id = s.account_id AND sf.name = s.folder "
            "WHERE s.account_id = ? AND sf.role = 'sent'", { account }, rs);
        for (const auto& r : rs) {
            for (std::string addr : Split(r["t"].AsString(), '\n')) {
                // "Name <addr>" or a bare address.
                const std::size_t lt = addr.rfind('<'), gt = addr.rfind('>');
                if (lt != std::string::npos && gt != std::string::npos && gt > lt)
                    addr = addr.substr(lt + 1, gt - lt - 1);
                addr = Lower(Trim(addr));
                if (!addr.empty()) addresses->insert(std::move(addr));
            }
        }
        kept[account] = WrittenToCache::Entry{stamp, std::move(addresses)};
    }
    writtenTo_->byAccount = std::move(kept);   // accounts without Sent mail drop out
    for (const auto& [account, entry] : writtenTo_->byAccount) out[account] = entry.addresses;
    return out;
}

bool LocalStore::PassesWrittenTo(
        const std::map<std::string, std::shared_ptr<const AddressSet>>& sets,
        const std::string& accountId, const std::string& fromAddr, int64_t answerMark) {
    if (answerMark > 0) return true;               // the user's own mark
    const auto it = sets.find(accountId);
    if (it == sets.end() || !it->second) return true;   // no Sent mail: the rule cannot tell
    return it->second->count(Lower(Trim(fromAddr))) > 0;
}

UltraDbResult LocalStore::ListNeedsAnswer(const std::string& accountId,
                                          std::vector<MessageEnvelope>& out) const {
    out.clear();
    std::string sql = std::string("SELECT ") + kMsgColumns +
        ", answer_mark FROM messages m WHERE m.account_id=? AND m.needs_answer=1 AND (m.flags & " +
        std::to_string(Flag_Deleted) + ")=0 AND " +
        NeedsAnswerRulesSql(static_cast<int64_t>(std::time(nullptr))) +
        " ORDER BY m.date DESC";
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_, sql, { accountId }, rs);
    if (!q) return q;
    const bool writtenTo = needsAnswerRules_.onlyWrittenTo;
    const auto sets = writtenTo ? WrittenToSets()
                                : std::map<std::string, std::shared_ptr<const AddressSet>>{};
    for (const auto& row : rs) {
        if (writtenTo && !PassesWrittenTo(sets, accountId, row["from_addr"].AsString(),
                                          row["answer_mark"].AsInt64()))
            continue;
        out.push_back(RowToEnvelope(row));
    }
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::SetFlags(const std::string& accountId,
                                   const std::string& folder, int64_t uid,
                                   uint32_t flags, bool set) {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT flags, eligible, answer_mark FROM messages "
        "WHERE account_id=? AND folder=? AND uid=?",
        { accountId, folder, uid }, rs);
    if (!q) return q;
    if (rs.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, "message not found");

    uint32_t current = rs.Row(0)["flags"].AsU32();
    bool eligible = rs.Row(0)["eligible"].AsInt64() != 0;
    int64_t mark = rs.Row(0)["answer_mark"].AsInt64();
    uint32_t updated = set ? (current | flags) : (current & ~flags);
    // Answering a message the user marked "needs an answer" settles it.
    if (set && (flags & Flag_Answered) && mark > 0) mark = 0;
    bool needsAnswer = NeedsAnswerFor(eligible, updated, mark);

    return UltraDb_Exec(connection_,
        "UPDATE messages SET flags=?, needs_answer=?, answer_mark=? "
        "WHERE account_id=? AND folder=? AND uid=?",
        { updated, needsAnswer ? 1 : 0, mark, accountId, folder, uid });
}

UltraDbResult LocalStore::ReplaceFlags(const std::string& accountId,
                                       const std::string& folder, int64_t uid,
                                       uint32_t flags) {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT flags, eligible, answer_mark FROM messages "
        "WHERE account_id=? AND folder=? AND uid=?",
        { accountId, folder, uid }, rs);
    if (!q) return q;
    if (rs.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, "message not found");

    const uint32_t before = rs.Row(0)["flags"].AsU32();
    bool eligible = rs.Row(0)["eligible"].AsInt64() != 0;
    int64_t mark = rs.Row(0)["answer_mark"].AsInt64();
    // \Answered newly reported by the server (answered on another client)
    // settles a "needs an answer" choice, as answering here does.
    if (mark > 0 && (flags & Flag_Answered) && !(before & Flag_Answered)) mark = 0;
    bool needsAnswer = NeedsAnswerFor(eligible, flags, mark);

    return UltraDb_Exec(connection_,
        "UPDATE messages SET flags=?, needs_answer=?, answer_mark=? "
        "WHERE account_id=? AND folder=? AND uid=?",
        { flags, needsAnswer ? 1 : 0, mark, accountId, folder, uid });
}

UltraDbResult LocalStore::SetNeedsAnswer(const std::string& accountId,
                                         const std::string& folder, int64_t uid,
                                         bool needsAnswer) {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT 1 FROM messages WHERE account_id=? AND folder=? AND uid=?",
        { accountId, folder, uid }, rs);
    if (!q) return q;
    if (rs.Empty())
        return UltraDbResult::Error(UltraDbResultCode::NotFound, "message not found");
    return UltraDb_Exec(connection_,
        "UPDATE messages SET answer_mark=?, needs_answer=? "
        "WHERE account_id=? AND folder=? AND uid=?",
        { static_cast<int64_t>(needsAnswer ? 1 : -1), needsAnswer ? 1 : 0,
          accountId, folder, uid });
}

UltraDbResult LocalStore::RemoveMessage(const std::string& accountId,
                                        const std::string& folder, int64_t uid) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    UltraDb_ExecInTx(tx, "DELETE FROM messages "
                         "WHERE account_id=? AND folder=? AND uid=?",
                     { accountId, folder, uid });
    UltraDb_ExecInTx(tx, "DELETE FROM message_security "
                         "WHERE account_id=? AND folder=? AND uid=?",
                     { accountId, folder, uid });
    return UltraDb_Commit(tx);
}

UltraDbResult LocalStore::ClearFolderMessages(const std::string& accountId,
                                              const std::string& folder) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    UltraDb_ExecInTx(tx, "DELETE FROM messages WHERE account_id=? AND folder=?",
                     { accountId, folder });
    UltraDb_ExecInTx(tx, "DELETE FROM message_security WHERE account_id=? AND folder=?",
                     { accountId, folder });
    return UltraDb_Commit(tx);
}

UltraDbResult LocalStore::ClearAccountMail(const std::string& accountId) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    UltraDb_ExecInTx(tx, "DELETE FROM messages WHERE account_id=?", { accountId });
    UltraDb_ExecInTx(tx, "DELETE FROM message_security WHERE account_id=?", { accountId });
    UltraDb_ExecInTx(tx, "DELETE FROM folders WHERE account_id=?", { accountId });
    return UltraDb_Commit(tx);
}

// ---- Sender security verdicts ----------------------------------------------

UltraDbResult LocalStore::SetSecurity(const std::string& accountId,
                                      const std::string& folder, int64_t uid,
                                      const MessageSecurity& sec) {
    const int64_t when = sec.scannedAt > 0 ? sec.scannedAt
                                           : static_cast<int64_t>(std::time(nullptr));
    return UltraDb_Exec(connection_,
        "INSERT INTO message_security(account_id, folder, uid, level, score, bulk, "
        "  reason, scanned_at, attachments, verified_domain, verified_by, findings) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(account_id, folder, uid) DO UPDATE SET "
        "level=excluded.level, score=excluded.score, bulk=excluded.bulk, "
        "reason=excluded.reason, scanned_at=excluded.scanned_at, "
        "verified_domain=excluded.verified_domain, verified_by=excluded.verified_by, "
        "findings=excluded.findings, "
        // A verdict without a count keeps the count already stored.
        "attachments=CASE WHEN excluded.attachments >= 0 THEN excluded.attachments "
        "                 ELSE message_security.attachments END",
        { accountId, folder, uid, ToString(sec.level),
          static_cast<int64_t>(sec.score), static_cast<int64_t>(sec.bulk ? 1 : 0),
          sec.reason, when, static_cast<int64_t>(sec.attachments),
          sec.verifiedDomain, sec.verifiedBy, sec.findings });
}

UltraDbResult LocalStore::SetAttachmentCount(const std::string& accountId,
                                             const std::string& folder, int64_t uid,
                                             int count) {
    return UltraDb_Exec(connection_,
        "INSERT INTO message_security(account_id, folder, uid, attachments) "
        "VALUES(?, ?, ?, ?) "
        "ON CONFLICT(account_id, folder, uid) DO UPDATE SET attachments=excluded.attachments",
        { accountId, folder, uid, static_cast<int64_t>(count) });
}

UltraDbResult LocalStore::ListUncountedAttachments(const std::string& accountId,
                                                   const std::string& folder, int limit,
                                                   std::vector<int64_t>& uids) const {
    uids.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT m.uid AS uid FROM messages m "
        "LEFT JOIN message_security s ON s.account_id = m.account_id "
        "  AND s.folder = m.folder AND s.uid = m.uid "
        "WHERE m.account_id=? AND m.folder=? AND (s.uid IS NULL OR s.attachments < 0) "
        "ORDER BY m.date DESC LIMIT ?",
        { accountId, folder, static_cast<int64_t>(limit) }, rs);
    if (!q) return q;
    for (const auto& row : rs) uids.push_back(row["uid"].AsInt64());
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::MarkVerdictsStale() {
    return UltraDb_Exec(connection_,
        "UPDATE message_security SET scanned_at=0 WHERE level <> 'unscanned'", {});
}

UltraDbResult LocalStore::MarkSenderVerdictsStale(const std::string& entry) {
    std::string e = entry;
    std::transform(e.begin(), e.end(), e.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (e.empty()) return UltraDbResult::Ok();
    const std::string stale =
        "UPDATE message_security SET scanned_at=0 WHERE level <> 'unscanned' AND EXISTS ("
        "  SELECT 1 FROM messages m WHERE m.account_id = message_security.account_id"
        "  AND m.folder = message_security.folder AND m.uid = message_security.uid AND ";
    if (e.front() != '@')
        return UltraDb_Exec(connection_, stale + "lower(m.from_addr) = ?)", { e });
    // Every address at the domain, or at a domain below it.
    return UltraDb_Exec(connection_,
        stale + "(lower(m.from_addr) LIKE ? OR lower(m.from_addr) LIKE ?))",
        { "%" + e, "%." + e.substr(1) });
}

UltraDbResult LocalStore::ListStaleVerdicts(const std::string& accountId,
                                            const std::string& folder, int64_t rulesRevision,
                                            int limit, std::vector<int64_t>& uids) const {
    uids.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT s.uid AS uid FROM message_security s "
        "JOIN messages m ON m.account_id = s.account_id AND m.folder = s.folder "
        "  AND m.uid = s.uid "
        "WHERE s.account_id=? AND s.folder=? AND s.level <> 'unscanned' AND s.scanned_at < ? "
        "ORDER BY m.date DESC LIMIT ?",
        { accountId, folder, rulesRevision, static_cast<int64_t>(limit) }, rs);
    if (!q) return q;
    for (const auto& row : rs) uids.push_back(row["uid"].AsInt64());
    return UltraDbResult::Ok();
}

namespace {

MessageSecurity RowToSecurity(const UltraDbRow& row) {
    MessageSecurity sec;
    sec.level     = ThreatLevelFromString(row["level"].AsString());
    sec.score     = static_cast<int>(row["score"].AsInt64());
    sec.bulk      = row["bulk"].AsInt64() != 0;
    sec.reason    = row["reason"].AsString();
    sec.scannedAt = row["scanned_at"].AsInt64();
    sec.attachments = static_cast<int>(row["attachments"].AsInt64());
    sec.verifiedDomain = row["verified_domain"].AsString();
    sec.verifiedBy     = row["verified_by"].AsString();
    sec.findings       = row["findings"].AsString();
    return sec;
}

const char* kSecurityColumns = "uid, level, score, bulk, reason, scanned_at, attachments, "
                               "verified_domain, verified_by, findings";

} // namespace

UltraDbResult LocalStore::GetSecurity(const std::string& accountId,
                                      const std::string& folder, int64_t uid,
                                      MessageSecurity& out) const {
    out = MessageSecurity{};
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        std::string("SELECT ") + kSecurityColumns +
        " FROM message_security WHERE account_id=? AND folder=? AND uid=?",
        { accountId, folder, uid }, rs);
    if (!q) return q;
    if (!rs.Empty()) out = RowToSecurity(rs.Row(0));
    return UltraDbResult::Ok();
}

UltraDbResult LocalStore::ListSecurity(const std::string& accountId,
                                       const std::string& folder,
                                       std::map<int64_t, MessageSecurity>& out) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        std::string("SELECT ") + kSecurityColumns +
        " FROM message_security WHERE account_id=? AND folder=?",
        { accountId, folder }, rs);
    if (!q) return q;
    for (const auto& row : rs) out[row["uid"].AsInt64()] = RowToSecurity(row);
    return UltraDbResult::Ok();
}

// ---- Rollups ---------------------------------------------------------------

int64_t LocalStore::StartOfToday() {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    tm.tm_hour = 0; tm.tm_min = 0; tm.tm_sec = 0;
    tm.tm_isdst = -1;
    return static_cast<int64_t>(std::mktime(&tm));
}

UltraDbResult LocalStore::GetAccountStatus(std::vector<AccountStatus>& out,
                                           int64_t todayStart) const {
    out.clear();
    if (todayStart < 0) todayStart = StartOfToday();
    // Flag constants and the midnight epoch are internal integers (safe to
    // inline into the SQL).
    const std::string seen  = std::to_string(Flag_Seen);
    const std::string del   = std::to_string(Flag_Deleted);
    const std::string today = std::to_string(todayStart);
    const std::string unreadInbox =
        "f.role='inbox' AND (m.flags & " + seen + ")=0 AND (m.flags & " + del + ")=0";

    std::string sql =
        "SELECT a.account_id AS account_id, a.short_name AS short_name, a.email AS email, "
        "COALESCE(SUM(CASE WHEN " + unreadInbox + " THEN 1 ELSE 0 END), 0) AS unread, "
        "COALESCE(SUM(CASE WHEN " + unreadInbox + " AND m.date >= " + today +
        "  THEN 1 ELSE 0 END), 0) AS unread_today, "
        "COALESCE(SUM(CASE WHEN " + unreadInbox + " AND m.date < " + today +
        "  THEN 1 ELSE 0 END), 0) AS unread_older, "
        "COALESCE(SUM(CASE WHEN m.needs_answer=1 AND (m.flags & " + del + ")=0 AND " +
        NeedsAnswerRulesSql(static_cast<int64_t>(std::time(nullptr))) +
        "  THEN 1 ELSE 0 END), 0) AS needs "
        "FROM accounts a "
        "LEFT JOIN messages m ON m.account_id = a.account_id "
        "LEFT JOIN folders f ON f.account_id = m.account_id AND f.name = m.folder "
        "GROUP BY a.account_id, a.short_name, a.email "
        "ORDER BY a.short_name";

    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_, sql, rs);
    if (!q) return q;

    // The written-to rule, in code: the waiting candidates (the stored bit,
    // the age rule) checked against each account's set of addresses written
    // to. The index on (account_id, needs_answer) keeps the candidates cheap.
    std::map<std::string, int> writtenToNeeds;
    const bool writtenTo = needsAnswerRules_.onlyWrittenTo;
    if (writtenTo) {
        const auto sets = WrittenToSets();
        UltraDbResultSet cand;
        UltraDbResult cq = UltraDb_Query(connection_,
            "SELECT m.account_id AS a, m.from_addr AS f, m.answer_mark AS k FROM messages m "
            "WHERE m.needs_answer=1 AND (m.flags & " + del + ")=0 AND " +
            NeedsAnswerRulesSql(static_cast<int64_t>(std::time(nullptr))), {}, cand);
        if (!cq) return cq;
        for (const auto& row : cand) {
            const std::string account = row["a"].AsString();
            if (PassesWrittenTo(sets, account, row["f"].AsString(), row["k"].AsInt64()))
                ++writtenToNeeds[account];
        }
    }
    for (const auto& row : rs) {
        AccountStatus s;
        s.accountId   = row["account_id"].AsString();
        s.shortName   = row["short_name"].AsString();
        s.email       = row["email"].AsString();
        s.unread      = row["unread"].AsInt();
        s.unreadToday = row["unread_today"].AsInt();
        s.unreadOlder = row["unread_older"].AsInt();
        s.needsAnswer = writtenTo ? writtenToNeeds[s.accountId] : row["needs"].AsInt();
        out.push_back(std::move(s));
    }
    return UltraDbResult::Ok();
}

} // namespace UltraMail
