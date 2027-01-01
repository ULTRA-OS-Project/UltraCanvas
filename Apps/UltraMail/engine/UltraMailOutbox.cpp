// Apps/UltraMail/engine/UltraMailOutbox.cpp
// Version: 0.10.0 - RemoveAccount; Flush asks again before each message whether
//                  it still waits
// Version: 0.9.0 - every text goes through Tr
// Version: 0.8.0 - signed and encrypted mail (migration 5): made once per send, the
//                  same bytes to Drafts, out and to Sent
// Version: 0.7.0 - withdrawn messages (migration 4): a deleted or replaced
//                  message whose Drafts copy is not deleted yet; the copy
//                  is expunged (UID EXPUNGE) once flagged \Deleted
// Version: 0.6.0 - the Sent copy, DeleteMessage, ServerFilesSentMail, held
//                  messages; a message is sent with the Message-ID its
//                  copies carry
// Version: 0.5.0 - OutboxRetryClock
// Version: 0.4.0 - a Drafts copy until the message is sent (migration 3: the
//                  Message-ID, reply headers and Drafts folder of each message)
// Version: 0.3.0 - keeps an HTML draft's text version and inline pictures
//                  (migration 2)
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailOutbox.h"
#include "UltraMailSecureMime.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <UltraDatabase/UltraDatabase.h>
#include <UltraNet/UltraNetMime.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <random>

#include <sstream>
#include <string>

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraMail {

namespace {

std::string Join(const std::vector<std::string>& v, char sep) {
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) { if (i) out.push_back(sep); out += v[i]; }
    return out;
}

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    if (s.empty()) return out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, sep)) if (!item.empty()) out.push_back(item);
    return out;
}

// "<abc@host>" and "abc@host" are the same Message-ID.
std::string BareMessageId(const std::string& id) {
    size_t b = 0, e = id.size();
    while (b < e && (id[b] == ' ' || id[b] == '<' || id[b] == '\t')) ++b;
    while (e > b && (id[e - 1] == ' ' || id[e - 1] == '>' || id[e - 1] == '\t'
                     || id[e - 1] == '\r' || id[e - 1] == '\n')) --e;
    return id.substr(b, e - b);
}

} // namespace

std::string NewMessageId(const std::string& fromAddr) {
    std::string domain = "ultramail.local";
    if (auto at = fromAddr.rfind('@'); at != std::string::npos && at + 1 < fromAddr.size())
        domain = fromAddr.substr(at + 1);
    static std::mt19937_64 random{std::random_device{}()
                                  ^ static_cast<uint64_t>(std::chrono::steady_clock::now()
                                                              .time_since_epoch().count())};
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%llx.%016llx",
                  static_cast<unsigned long long>(now),
                  static_cast<unsigned long long>(random()));
    return "<" + std::string(buffer) + "@" + domain + ">";
}

bool IsSecureDraft(const Draft& d) {
    return !d.secureMethod.empty() && (d.sign || d.encrypt);
}

bool BuildSecureMessage(const OutboxItem& item, const SecureKeys& keys, std::string& out, std::string& error) {
    const Draft& d = item.draft;
    SecureSendOptions options;
    options.method = d.secureMethod == "OpenPGP" ? SecureMethod::OpenPgp
                   : d.secureMethod == "S/MIME"  ? SecureMethod::Smime
                                                 : SecureMethod::Plain;
    options.sign = d.sign;
    options.encrypt = d.encrypt;
    options.from = d.fromAddr;
    for (const auto* list : { &d.to, &d.cc, &d.bcc })
        options.recipients.insert(options.recipients.end(), list->begin(), list->end());
    if (options.method == SecureMethod::Plain) {
        error = TrF("\"{0}\" is not a way to sign or encrypt mail", d.secureMethod);
        return false;
    }
    return SecureOutgoingMessage(BuildMessageCopy(item, /*waiting=*/false), options, keys, out, error);
}

std::string WaitingCopyOf(const std::string& sent) {
    return "X-UltraMail-Outbox: waiting to be sent\r\n" + sent;
}

std::string BuildMessageCopy(const OutboxItem& item, bool waiting) {
    const Draft& d = item.draft;
    UltraNetMimeBuildInput in;
    in.from = d.fromName.empty() ? d.fromAddr : (d.fromName + " <" + d.fromAddr + ">");
    in.to = d.to;
    in.cc = d.cc;
    // Bcc is never written into a message's headers (the builder keeps it for
    // delivery only); the outbox keeps it for the send.
    in.subject = d.subject;
    in.body = d.body;
    in.bodyMediaType = d.bodyIsHtml ? "text/html" : "text/plain";
    if (d.bodyIsHtml) in.alternativeText = d.textBody;
    for (const auto& p : d.inlineParts) {
        UltraNetMimeBuildAttachment a;
        a.filename = p.filename;
        if (!p.mediaType.empty()) a.mediaType = p.mediaType;
        a.data = p.data;
        a.isInline = true;
        a.contentId = p.contentId;
        in.attachments.push_back(std::move(a));
    }
    for (const auto& att : d.attachments) {
        UltraNetMimeBuildAttachment a;
        a.filename = att.filename;
        if (!att.mediaType.empty()) a.mediaType = att.mediaType;
        a.data = att.data;
        in.attachments.push_back(std::move(a));
    }
    in.messageId = item.messageId;
    if (!d.inReplyTo.empty())  in.extraHeaders["In-Reply-To"] = d.inReplyTo;
    if (!d.references.empty()) in.extraHeaders["References"] = d.references;
    if (waiting) in.extraHeaders["X-UltraMail-Outbox"] = "waiting to be sent";
    return UltraNet_MimeBuild(in);
}

bool ServerFilesSentMail(const std::string& imapHost) {
    std::string host;
    for (char c : imapHost) host += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    auto endsWith = [&host](const std::string& tail) {
        return host.size() >= tail.size()
            && host.compare(host.size() - tail.size(), tail.size(), tail) == 0;
    };
    // Gmail files everything its SMTP server sends; Exchange Online
    // (Outlook.com, Hotmail, Microsoft 365) files what an SMTP AUTH client sends.
    return endsWith("gmail.com") || endsWith("googlemail.com")
        || endsWith("outlook.com") || endsWith("office365.com") || endsWith("hotmail.com")
        || endsWith("live.com");
}

UltraDbResult OutboxStore::Open(const std::string& connectionName,
                                const std::string& databasePath,
                                std::shared_ptr<const UltraCryptSecureBuffer> encryptionKey) {
    UltraDbConnectionConfig cfg;
    cfg.name = connectionName; cfg.driver = "sqlite"; cfg.database = databasePath;
    cfg.encryptionKey = std::move(encryptionKey);
    UltraDbResult reg = UltraDb_RegisterConnection(cfg);
    if (!reg) return reg;
    connection_ = connectionName;

    std::vector<UltraDbMigration> steps = {
        { 1, "outbox schema",
          "CREATE TABLE outbox("
          "  id INTEGER PRIMARY KEY,"
          "  account_id TEXT,"
          "  server_url TEXT,"
          "  from_name TEXT,"
          "  from_addr TEXT,"
          "  to_addrs TEXT,"
          "  cc_addrs TEXT,"
          "  bcc_addrs TEXT,"
          "  subject TEXT,"
          "  body TEXT,"
          "  body_is_html INTEGER DEFAULT 0,"
          "  attempts INTEGER DEFAULT 0,"
          "  last_error TEXT,"
          "  created_at TEXT);"
          "CREATE TABLE outbox_attachments("
          "  id INTEGER PRIMARY KEY,"
          "  outbox_id INTEGER NOT NULL,"
          "  filename TEXT,"
          "  media_type TEXT,"
          "  data BLOB);"
          "CREATE INDEX idx_outbox_att ON outbox_attachments(outbox_id);" },
        // An HTML message's plain-text version, and the pictures its cid:
        // links show (stored with the attachments, marked inline).
        { 2, "html alternative and inline parts",
          "ALTER TABLE outbox ADD COLUMN text_body TEXT;"
          "ALTER TABLE outbox_attachments ADD COLUMN content_id TEXT;"
          "ALTER TABLE outbox_attachments ADD COLUMN is_inline INTEGER DEFAULT 0;" },
        // The copy kept in the Drafts folder until the message is sent - its
        // Message-ID and folder - and the reply headers of an answer.
        { 3, "drafts copy and reply headers",
          "ALTER TABLE outbox ADD COLUMN message_id TEXT DEFAULT '';"
          "ALTER TABLE outbox ADD COLUMN drafts_folder TEXT DEFAULT '';"
          "ALTER TABLE outbox ADD COLUMN in_reply_to TEXT DEFAULT '';"
          "ALTER TABLE outbox ADD COLUMN refs TEXT DEFAULT '';" },
        // A message deleted from the outbox (or replaced by a corrected one)
        // whose Drafts copy could not be deleted yet: never sent, kept only
        // until a later pass reaches the server and deletes the copy.
        { 4, "withdrawn messages",
          "ALTER TABLE outbox ADD COLUMN withdrawn INTEGER DEFAULT 0;" },
        // Signed and/or encrypted when sent (UltraMailSecureMime.h).
        { 5, "signed and encrypted mail",
          "ALTER TABLE outbox ADD COLUMN secure_method TEXT DEFAULT '';"
          "ALTER TABLE outbox ADD COLUMN secure_sign INTEGER DEFAULT 0;"
          "ALTER TABLE outbox ADD COLUMN secure_encrypt INTEGER DEFAULT 0;" },
    };
    return UltraDb_Migrate(connection_, steps);
}

UltraDbResult OutboxStore::Enqueue(const std::string& accountId, const std::string& serverUrl,
                                   const Draft& d, int64_t& outId) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");

    // SQLite gives the highest id again once its row is gone. After
    // RemoveAccount a running pass may still work on that id, and would delete
    // this message as the one it has just sent.
    int64_t lastRemoved = 0;
    { std::lock_guard<std::mutex> lock(held_->mutex); lastRemoved = held_->lastRemoved; }
    UltraDbResult ins = UltraDb_ExecInTx(tx,
        "INSERT INTO outbox(id, account_id, server_url, from_name, from_addr, to_addrs, "
        "cc_addrs, bcc_addrs, subject, body, body_is_html, text_body, message_id, "
        "in_reply_to, refs, secure_method, secure_sign, secure_encrypt, attempts, created_at) "
        "VALUES((SELECT MAX(COALESCE(MAX(id), 0), ?) + 1 FROM outbox), "
        "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, datetime('now'))",
        { lastRemoved, accountId, serverUrl, d.fromName, d.fromAddr, Join(d.to, '\n'),
          Join(d.cc, '\n'), Join(d.bcc, '\n'), d.subject, d.body, d.bodyIsHtml ? 1 : 0,
          d.textBody, NewMessageId(d.fromAddr), d.inReplyTo, d.references,
          d.secureMethod, d.sign ? 1 : 0, d.encrypt ? 1 : 0 });
    if (!ins) { UltraDb_Rollback(tx); return ins; }
    outId = ins.lastInsertId;

    auto insertPart = [&](const Attachment& a, bool isInline) {
        return UltraDb_ExecInTx(tx,
            "INSERT INTO outbox_attachments(outbox_id, filename, media_type, data, content_id, is_inline) "
            "VALUES(?, ?, ?, ?, ?, ?)",
            { outId, a.filename, a.mediaType, a.data, a.contentId, isInline ? 1 : 0 });
    };
    for (const auto& a : d.attachments) {
        UltraDbResult ar = insertPart(a, false);
        if (!ar) { UltraDb_Rollback(tx); return ar; }
    }
    for (const auto& p : d.inlineParts) {
        UltraDbResult ar = insertPart(p, true);
        if (!ar) { UltraDb_Rollback(tx); return ar; }
    }
    return UltraDb_Commit(tx);
}

UltraDbResult OutboxStore::LoadAttachments(OutboxItem& item) const {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT filename, media_type, data, content_id, is_inline FROM outbox_attachments "
        "WHERE outbox_id=? ORDER BY id",
        { item.id }, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        Attachment a;
        a.filename = row["filename"].AsString();
        a.mediaType = row["media_type"].AsString();
        a.data = row["data"].AsBlob();
        a.contentId = row["content_id"].AsString();
        a.isInline = row["is_inline"].AsInt64() != 0;
        (a.isInline ? item.draft.inlineParts : item.draft.attachments).push_back(std::move(a));
    }
    return UltraDbResult::Ok();
}

UltraDbResult OutboxStore::ListPending(std::vector<OutboxItem>& out) const {
    return List(out, /*withdrawn=*/false);
}

UltraDbResult OutboxStore::ListWithdrawn(std::vector<OutboxItem>& out) const {
    return List(out, /*withdrawn=*/true);
}

UltraDbResult OutboxStore::List(std::vector<OutboxItem>& out, bool withdrawn) const {
    out.clear();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT id, account_id, server_url, from_name, from_addr, to_addrs, cc_addrs, "
        "bcc_addrs, subject, body, body_is_html, text_body, attempts, last_error, "
        "message_id, drafts_folder, in_reply_to, refs, secure_method, secure_sign, secure_encrypt "
        "FROM outbox WHERE withdrawn = ? ORDER BY id", { withdrawn ? 1 : 0 }, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        OutboxItem it;
        it.id        = row["id"].AsInt64();
        it.accountId = row["account_id"].AsString();
        it.serverUrl = row["server_url"].AsString();
        it.attempts  = row["attempts"].AsInt();
        it.lastError = row["last_error"].AsString();
        it.draft.fromName = row["from_name"].AsString();
        it.draft.fromAddr = row["from_addr"].AsString();
        it.draft.to  = Split(row["to_addrs"].AsString(), '\n');
        it.draft.cc  = Split(row["cc_addrs"].AsString(), '\n');
        it.draft.bcc = Split(row["bcc_addrs"].AsString(), '\n');
        it.draft.subject = row["subject"].AsString();
        it.draft.body = row["body"].AsString();
        it.draft.bodyIsHtml = row["body_is_html"].AsInt64() != 0;
        it.draft.textBody = row["text_body"].AsString();
        it.draft.inReplyTo  = row["in_reply_to"].AsString();
        it.draft.references = row["refs"].AsString();
        it.draft.secureMethod = row["secure_method"].AsString();
        it.draft.sign    = row["secure_sign"].AsInt64() != 0;
        it.draft.encrypt = row["secure_encrypt"].AsInt64() != 0;
        it.messageId    = row["message_id"].AsString();
        it.draft.messageId = it.messageId;   // sent with the ID its copies carry
        it.draftsFolder = row["drafts_folder"].AsString();
        it.withdrawn    = withdrawn;
        if (!withdrawn) {   // a withdrawn message is never sent: no parts needed
            UltraDbResult ar = LoadAttachments(it);
            if (!ar) return ar;
        }
        out.push_back(std::move(it));
    }
    return UltraDbResult::Ok();
}

UltraDbResult OutboxStore::Remove(int64_t id) {
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    UltraDb_ExecInTx(tx, "DELETE FROM outbox_attachments WHERE outbox_id=?", { id });
    UltraDb_ExecInTx(tx, "DELETE FROM outbox WHERE id=?", { id });
    return UltraDb_Commit(tx);
}

UltraDbResult OutboxStore::RemoveAccount(const std::string& accountId) {
    UltraDbResultSet rs;
    if (UltraDbResult q = UltraDb_Query(connection_, "SELECT COALESCE(MAX(id), 0) AS n FROM outbox", {}, rs); !q)
        return q;
    {
        std::lock_guard<std::mutex> lock(held_->mutex);
        held_->lastRemoved = std::max(held_->lastRemoved, rs.Empty() ? 0 : rs.Row(0)["n"].AsInt64());
    }
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    for (const char* sql : { "DELETE FROM outbox_attachments WHERE outbox_id IN "
                             "(SELECT id FROM outbox WHERE account_id=?)",
                             "DELETE FROM outbox WHERE account_id=?" })
        if (UltraDbResult r = UltraDb_ExecInTx(tx, sql, { accountId }); !r) { UltraDb_Rollback(tx); return r; }
    if (UltraDbResult r = UltraDb_Commit(tx); !r) return r;
    // One that was open for correcting is held no more: HeldCount is compared
    // with the number of messages waiting.
    std::set<int64_t> held;
    { std::lock_guard<std::mutex> lock(held_->mutex); held = held_->ids; }
    for (int64_t id : held) if (!IsWaiting(id)) SetHeld(id, false);
    return UltraDbResult::Ok();
}

bool OutboxStore::IsWaiting(int64_t id) const {
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_, "SELECT id FROM outbox WHERE id=? AND withdrawn=0", { id }, rs);
    return !q || !rs.Empty();   // not an answer: as it was when it was listed
}

UltraDbResult OutboxStore::MarkFailed(int64_t id, const std::string& error) {
    return UltraDb_Exec(connection_,
        "UPDATE outbox SET attempts = attempts + 1, last_error = ? WHERE id = ?",
        { error, id });
}

UltraDbResult OutboxStore::SetMessageId(int64_t id, const std::string& messageId) {
    return UltraDb_Exec(connection_, "UPDATE outbox SET message_id = ? WHERE id = ?",
                        { messageId, id });
}

UltraDbResult OutboxStore::MarkDraftSaved(int64_t id, const std::string& folder) {
    return UltraDb_Exec(connection_, "UPDATE outbox SET drafts_folder = ? WHERE id = ?",
                        { folder, id });
}

UltraDbResult OutboxStore::MarkWithdrawn(int64_t id) {
    return UltraDb_Exec(connection_, "UPDATE outbox SET withdrawn = 1 WHERE id = ?", { id });
}

UltraDbResult OutboxStore::PendingCount(int& out) const {
    return Count(out, /*withdrawn=*/false);
}

UltraDbResult OutboxStore::PendingCount(const std::string& accountId, int& out) const {
    out = 0;
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT COUNT(*) AS n FROM outbox WHERE withdrawn = 0 AND account_id = ?", { accountId }, rs);
    if (!q) return q;
    if (!rs.Empty()) out = rs.Row(0)["n"].AsInt();
    return UltraDbResult::Ok();
}

UltraDbResult OutboxStore::WithdrawnCount(int& out) const {
    return Count(out, /*withdrawn=*/true);
}

UltraDbResult OutboxStore::Count(int& out, bool withdrawn) const {
    out = 0;
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT COUNT(*) AS n FROM outbox WHERE withdrawn = ?", { withdrawn ? 1 : 0 }, rs);
    if (!q) return q;
    if (!rs.Empty()) out = rs.Row(0)["n"].AsInt();
    return UltraDbResult::Ok();
}

void OutboxStore::SetHeld(int64_t id, bool held) {
    std::lock_guard<std::mutex> lock(held_->mutex);
    if (held) held_->ids.insert(id); else held_->ids.erase(id);
}

bool OutboxStore::IsHeld(int64_t id) const {
    std::lock_guard<std::mutex> lock(held_->mutex);
    return held_->ids.count(id) != 0;
}

int OutboxStore::HeldCount() const {
    std::lock_guard<std::mutex> lock(held_->mutex);
    return static_cast<int>(held_->ids.size());
}

Outbox::FlushStats Outbox::Flush(IMailProtocolPlugin& smtp,
                                 const std::function<std::string(const std::string&)>& credentialFor) {
    return Flush(smtp, [&credentialFor](const std::string& accountId, UltraNetMailOptions& o) {
        o.credentials.type     = UltraNetAuthType::Basic;
        o.credentials.password = credentialFor ? credentialFor(accountId) : std::string();
        return UltraNetResult::Ok();
    });
}

bool Outbox::SaveDraftCopy(OutboxItem& item, const ServerCopies& copies, FlushStats& stats,
                           const std::string* secured) {
    if (item.HasDraftCopy()) return true;
    if (!copies.imap || !copies.prepare) return false;
    // A signed or encrypted message is kept on the server only as it will be
    // sent: never its plain text. Until it has been made, it has no copy.
    if (IsSecureDraft(item.draft) && !secured) return false;
    // A message queued before migration 3 has no Message-ID yet: give it one,
    // or its copy could never be found again to delete.
    if (item.messageId.empty()) {
        item.messageId = NewMessageId(item.draft.fromAddr);
        item.draft.messageId = item.messageId;
        store_.SetMessageId(item.id, item.messageId);
    }
    ServerFolders where;
    UltraNetResult r = copies.prepare(item.accountId, where);
    if (r && where.draftsFolder.empty())
        r = UltraNetResult::Error(UltraNetResultCode::InvalidState, Tr("no Drafts folder is known"));
    if (r) r = copies.MailboxFor(where).AppendMessage(where.serverUrl, where.draftsFolder,
                                          secured ? WaitingCopyOf(*secured) : BuildDraftCopy(item),
                                          UltraNetMailFlags::Draft | UltraNetMailFlags::Seen,
                                          where.options);
    if (r) r = store_.MarkDraftSaved(item.id, where.draftsFolder)
                   ? UltraNetResult::Ok()
                   : UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                           Tr("the outbox could not record the Drafts copy"));
    if (!r) {
        stats.draftFailures++;
        stats.lastDraftFailure = r;
        return false;
    }
    item.draftsFolder = where.draftsFolder;
    stats.draftsSaved++;
    return true;
}

bool Outbox::RemoveDraftCopy(const OutboxItem& item, const ServerCopies& copies, FlushStats& stats) {
    if (!item.HasDraftCopy()) return true;
    if (!copies.imap || !copies.prepare) return false;
    ServerFolders where;
    UltraNetResult r = copies.prepare(item.accountId, where);
    std::vector<UltraNetMailEnvelope> envelopes;
    if (r) r = copies.MailboxFor(where).FetchEnvelopes(where.serverUrl, item.draftsFolder, 0, envelopes,
                                           where.options);
    if (!r) {
        stats.draftFailures++;
        stats.lastDraftFailure = r;
        return false;
    }
    // No copy there any more (deleted by hand, or on another device) is fine.
    bool removed = true;
    const std::string wanted = BareMessageId(item.messageId);
    for (const auto& e : envelopes) {
        if (BareMessageId(e.messageId) != wanted) continue;
        UltraNetResult del = copies.MailboxFor(where).StoreFlags(where.serverUrl, item.draftsFolder, e.uid,
                                                     UltraNetMailFlags::Deleted, true, where.options);
        if (!del) {
            stats.draftFailures++;
            stats.lastDraftFailure = del;
            removed = false;
            continue;
        }
        // Gone for good, not left flagged for a client that shows deleted
        // messages. Just this one: a server without UIDPLUS refuses, and the
        // copy stays flagged \Deleted - which is still deleted.
        copies.MailboxFor(where).ExpungeMessage(where.serverUrl, item.draftsFolder, e.uid, where.options);
    }
    return removed;
}

int Outbox::RemoveWithdrawnCopies(const ServerCopies& copies, FlushStats& stats) {
    std::vector<OutboxItem> withdrawn;
    if (!store_.ListWithdrawn(withdrawn)) return 0;
    int done = 0;
    for (const auto& item : withdrawn) {
        if (!RemoveDraftCopy(item, copies, stats)) continue;   // next pass
        store_.Remove(item.id);
        ++done;
    }
    return done;
}

void Outbox::SaveSentCopy(const OutboxItem& item, const ServerCopies& copies, FlushStats& stats,
                          const std::string* secured) {
    if (!copies.imap || !copies.prepare) return;
    ServerFolders where;
    UltraNetResult r = copies.prepare(item.accountId, where);
    if (r && where.sentFolder.empty()) return;   // none wanted: the server files it
    if (r) r = copies.MailboxFor(where).AppendMessage(where.serverUrl, where.sentFolder,
                                          secured ? *secured : BuildMessageCopy(item, /*waiting=*/false),
                                          UltraNetMailFlags::Seen, where.options);
    if (r) {
        stats.sentCopies++;
    } else {
        stats.sentCopyFailures++;
        stats.lastSentCopyFailure = r;
    }
}

Outbox::FlushStats Outbox::SaveDraftCopies(const ServerCopies& copies) {
    FlushStats stats;
    RemoveWithdrawnCopies(copies, stats);
    std::vector<OutboxItem> pending;
    if (!store_.ListPending(pending)) return stats;
    for (auto& item : pending) {
        if (!IsSecureDraft(item.draft)) {
            SaveDraftCopy(item, copies, stats);
            continue;
        }
        // Its copy as it will be sent; made now when it can be, else at the send.
        std::string secured, error;
        if (BuildSecureMessage(item, secureKeys_, secured, error)) SaveDraftCopy(item, copies, stats, &secured);
    }
    return stats;
}

UltraDbResult Outbox::DeleteMessage(int64_t id, const ServerCopies* copies,
                                    DeleteOutcome* outcome) {
    if (outcome) *outcome = DeleteOutcome::AlreadyGone;
    std::vector<OutboxItem> pending;
    if (UltraDbResult r = store_.ListPending(pending); !r) return r;
    for (const auto& item : pending) {
        if (item.id != id) continue;
        // Withdrawn first: from here on it is never sent, whatever happens
        // to its copy.
        if (UltraDbResult w = store_.MarkWithdrawn(id); !w) return w;
        FlushStats ignored;
        if (copies && RemoveDraftCopy(item, *copies, ignored)) {
            if (outcome) *outcome = DeleteOutcome::Deleted;
            return store_.Remove(id);
        }
        if (!item.HasDraftCopy()) {   // nothing on the server to wait for
            if (outcome) *outcome = DeleteOutcome::Deleted;
            return store_.Remove(id);
        }
        // The server cannot be reached now: a later pass deletes the copy.
        if (outcome) *outcome = DeleteOutcome::CopyLeftForLater;
        return UltraDbResult::Ok();
    }
    return UltraDbResult::Ok();   // already gone (sent meanwhile)
}

Outbox::FlushStats Outbox::Flush(IMailProtocolPlugin& smtp, const OptionsResolver& prepare,
                                 const ServerCopies* copies) {
    return Flush([&smtp](const std::string&) { return &smtp; }, prepare, copies);
}

Outbox::FlushStats Outbox::Flush(const PluginResolver& pluginFor, const OptionsResolver& prepare,
                                 const ServerCopies* copies) {
    FlushStats stats;
    if (copies) RemoveWithdrawnCopies(*copies, stats);
    std::vector<OutboxItem> pending;
    if (!store_.ListPending(pending)) return stats;
    for (auto& item : pending) {
        // Being corrected in a compose window: the new version replaces it.
        if (store_.IsHeld(item.id)) continue;
        // Its account was removed while the messages before it went out.
        if (!store_.IsWaiting(item.id)) continue;
        // Signed and/or encrypted: made once, here - one passphrase prompt at
        // most - and that is what goes to Drafts, out, and to Sent. When it
        // cannot be made (a recipient without a key, no passphrase), nothing
        // is sent: never the plain text in its place.
        std::string secured;
        if (IsSecureDraft(item.draft)) {
            std::string error;
            if (!BuildSecureMessage(item, secureKeys_, secured, error)) {
                const UltraNetResult r = UltraNetResult::Error(UltraNetResultCode::InvalidState,
                    !item.draft.encrypt ? TrF("the message could not be signed: {0}", error)
                    : item.draft.sign   ? TrF("the message could not be signed and encrypted: {0}", error)
                                        : TrF("the message could not be encrypted: {0}", error));
                store_.MarkFailed(item.id, r.message);
                stats.failed++;
                stats.lastFailure = r;
                continue;
            }
        }
        const std::string* securedPtr = secured.empty() ? nullptr : &secured;
        // The Drafts copy first: if the send fails, the message is in Drafts.
        if (copies) SaveDraftCopy(item, *copies, stats, securedPtr);
        UltraNetMailOptions opts;
        opts.useTls = true;   // the resolver may relax this for a plaintext server
        UltraNetResult r = prepare ? prepare(item.accountId, opts) : UltraNetResult::Ok();
        if (opts.credentials.username.empty()) opts.credentials.username = item.draft.fromAddr;
        // The resolver may name the account's server as it is now; the URL
        // stored with the message is what was known when it was queued.
        const std::string serverUrl = opts.serverUrl.empty() ? item.serverUrl : opts.serverUrl;
        IMailProtocolPlugin* plugin = pluginFor ? pluginFor(item.accountId) : nullptr;
        if (r && !plugin)
            r = UltraNetResult::Error(UltraNetResultCode::PluginNotFound,
                                      Tr("no plug-in is loaded that can send for this account"));
        if (r) {
            MailSender sender(*plugin);
            r = sender.Send(item.draft, serverUrl, opts, secured);
        }
        if (r) {
            if (copies) {
                SaveSentCopy(item, *copies, stats, securedPtr);
                RemoveDraftCopy(item, *copies, stats);
            }
            store_.Remove(item.id);
            stats.sent++;
        } else {
            store_.MarkFailed(item.id, r.message);
            stats.failed++;
            stats.lastFailure = r;   // carried out so the UI can say why
        }
    }
    return stats;
}

int64_t OutboxRetryClock::DelayAfter(int failures) {
    static const int64_t kLadder[] = { 60, 120, 300, 600 };
    constexpr int64_t kSteady = 1800;
    if (failures < 1) failures = 1;
    const size_t step = static_cast<size_t>(failures - 1);
    return step < sizeof(kLadder) / sizeof(kLadder[0]) ? kLadder[step] : kSteady;
}

void OutboxRetryClock::Failed(int64_t now) {
    ++failures_;
    nextAt_ = now + DelayAfter(failures_);
}

void OutboxRetryClock::Succeeded() {
    failures_ = 0;
    nextAt_ = 0;
}

void OutboxRetryClock::RetryAt(int64_t when) {
    if (nextAt_ == 0 || when < nextAt_) nextAt_ = when;
}

} // namespace UltraMail
