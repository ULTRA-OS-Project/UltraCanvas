// Apps/UltraMail/engine/UltraMailDraftStore.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailDraftStore.h"
#include "UltraMailOutbox.h"   // BuildMessageCopy

#include <UltraDatabase/UltraDatabase.h>

#include <ctime>
#include <sstream>

namespace UltraMail {

namespace {

// Addresses one per line: a recipient ("Smith, Anna" <a@b>) may hold a comma.
std::string JoinLines(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) { if (!out.empty()) out += '\n'; out += s; }
    return out;
}

std::vector<std::string> SplitLines(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string line;
    while (std::getline(in, line)) if (!line.empty()) out.push_back(line);
    return out;
}

constexpr const char* kHeaderColumns =
    "id, account_id, saved_at, from_name, from_addr, to_addrs, cc_addrs, bcc_addrs, subject";

// The columns of kHeaderColumns.
void ReadHeader(const UltraDbRow& row, SavedDraft& out) {
    out.id        = row["id"].AsInt64();
    out.accountId = row["account_id"].AsString();
    out.savedAt   = row["saved_at"].AsInt64();
    out.draft.fromName = row["from_name"].AsString();
    out.draft.fromAddr = row["from_addr"].AsString();
    out.draft.to  = SplitLines(row["to_addrs"].AsString());
    out.draft.cc  = SplitLines(row["cc_addrs"].AsString());
    out.draft.bcc = SplitLines(row["bcc_addrs"].AsString());
    out.draft.subject = row["subject"].AsString();
}

} // namespace

UltraDbResult DraftStore::Open(const std::string& connectionName, const std::string& databasePath,
                               std::shared_ptr<const UltraCryptSecureBuffer> encryptionKey) {
    UltraDbConnectionConfig cfg;
    cfg.name = connectionName; cfg.driver = "sqlite"; cfg.database = databasePath;
    cfg.encryptionKey = std::move(encryptionKey);
    if (UltraDbResult reg = UltraDb_RegisterConnection(cfg); !reg) return reg;

    const std::vector<UltraDbMigration> steps = {
        { 1, "drafts schema",
          "CREATE TABLE drafts("
          "  id INTEGER PRIMARY KEY AUTOINCREMENT,"   // never given twice: a UID in the list
          "  account_id TEXT NOT NULL,"
          "  saved_at INTEGER NOT NULL,"
          "  from_name TEXT,"
          "  from_addr TEXT,"
          "  to_addrs TEXT,"
          "  cc_addrs TEXT,"
          "  bcc_addrs TEXT,"
          "  subject TEXT,"
          "  body TEXT,"
          "  body_is_html INTEGER DEFAULT 0,"
          "  text_body TEXT,"
          "  in_reply_to TEXT,"
          "  refs TEXT,"
          "  secure_method TEXT,"
          "  secure_sign INTEGER DEFAULT 0,"
          "  secure_encrypt INTEGER DEFAULT 0);"
          "CREATE INDEX idx_drafts_account ON drafts(account_id);"
          "CREATE TABLE draft_parts("
          "  id INTEGER PRIMARY KEY,"
          "  draft_id INTEGER NOT NULL,"
          "  filename TEXT,"
          "  media_type TEXT,"
          "  content_id TEXT,"
          "  is_inline INTEGER DEFAULT 0,"
          "  data BLOB);"
          "CREATE INDEX idx_draft_parts ON draft_parts(draft_id);" },
    };
    UltraDbResult migrated = UltraDb_Migrate(connectionName, steps);
    // Usable only with its tables: IsOpen says whether a draft can be kept.
    if (migrated) connection_ = connectionName;
    return migrated;
}

UltraDbResult DraftStore::Save(SavedDraft& saved) {
    if (!IsOpen())
        return UltraDbResult::Error(UltraDbResultCode::Internal, "The drafts database is not open.");
    const Draft& d = saved.draft;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    int64_t id = saved.id;

    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    auto fail = [&](UltraDbResult why) { UltraDb_Rollback(tx); return why; };

    const std::vector<UltraDbValue> values = {
        saved.accountId, now, d.fromName, d.fromAddr, JoinLines(d.to), JoinLines(d.cc),
        JoinLines(d.bcc), d.subject, d.body, d.bodyIsHtml ? 1 : 0, d.textBody, d.inReplyTo,
        d.references, d.secureMethod, d.sign ? 1 : 0, d.encrypt ? 1 : 0 };
    bool replaced = false;
    if (id > 0) {
        std::vector<UltraDbValue> withId = values;
        withId.push_back(id);
        UltraDbResult up = UltraDb_ExecInTx(tx,
            "UPDATE drafts SET account_id=?, saved_at=?, from_name=?, from_addr=?, to_addrs=?, "
            "cc_addrs=?, bcc_addrs=?, subject=?, body=?, body_is_html=?, text_body=?, "
            "in_reply_to=?, refs=?, secure_method=?, secure_sign=?, secure_encrypt=? WHERE id=?",
            withId);
        if (!up) return fail(up);
        replaced = up.affectedRows > 0;
        if (UltraDbResult del = UltraDb_ExecInTx(tx, "DELETE FROM draft_parts WHERE draft_id=?", { id }); !del)
            return fail(del);
    }
    if (!replaced) {
        UltraDbResult ins = UltraDb_ExecInTx(tx,
            "INSERT INTO drafts(account_id, saved_at, from_name, from_addr, to_addrs, cc_addrs, "
            "bcc_addrs, subject, body, body_is_html, text_body, in_reply_to, refs, secure_method, "
            "secure_sign, secure_encrypt) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
            values);
        if (!ins) return fail(ins);
        id = ins.lastInsertId;
    }
    for (const bool isInline : { false, true }) {
        for (const Attachment& a : isInline ? d.inlineParts : d.attachments) {
            UltraDbResult part = UltraDb_ExecInTx(tx,
                "INSERT INTO draft_parts(draft_id, filename, media_type, content_id, is_inline, data) "
                "VALUES(?, ?, ?, ?, ?, ?)",
                { id, a.filename, a.mediaType, a.contentId, isInline ? 1 : 0, a.data });
            if (!part) return fail(part);
        }
    }
    if (UltraDbResult done = UltraDb_Commit(tx); !done) return done;
    saved.id = id;
    saved.savedAt = now;
    saved.attachments = static_cast<int>(d.attachments.size());
    return UltraDbResult::Ok();
}

UltraDbResult DraftStore::Load(int64_t id, SavedDraft& out, bool& found) const {
    out = SavedDraft{};
    found = false;
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        std::string("SELECT ") + kHeaderColumns + ", body, body_is_html, text_body, in_reply_to, "
        "refs, secure_method, secure_sign, secure_encrypt FROM drafts WHERE id=?", { id }, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        ReadHeader(row, out);
        Draft& d = out.draft;
        d.body         = row["body"].AsString();
        d.bodyIsHtml   = row["body_is_html"].AsInt64() != 0;
        d.textBody     = row["text_body"].AsString();
        d.inReplyTo    = row["in_reply_to"].AsString();
        d.references   = row["refs"].AsString();
        d.secureMethod = row["secure_method"].AsString();
        d.sign         = row["secure_sign"].AsInt64() != 0;
        d.encrypt      = row["secure_encrypt"].AsInt64() != 0;
        found = true;
    }
    if (!found) return UltraDbResult::Ok();

    UltraDbResultSet parts;
    q = UltraDb_Query(connection_,
        "SELECT filename, media_type, content_id, is_inline, data FROM draft_parts "
        "WHERE draft_id=? ORDER BY id", { id }, parts);
    if (!q) return q;
    for (const auto& row : parts) {
        Attachment a;
        a.filename  = row["filename"].AsString();
        a.mediaType = row["media_type"].AsString();
        a.contentId = row["content_id"].AsString();
        a.isInline  = row["is_inline"].AsInt64() != 0;
        a.data      = row["data"].AsBlob();
        (a.isInline ? out.draft.inlineParts : out.draft.attachments).push_back(std::move(a));
    }
    out.attachments = static_cast<int>(out.draft.attachments.size());
    return UltraDbResult::Ok();
}

UltraDbResult DraftStore::List(const std::string& accountId, std::vector<SavedDraft>& out) const {
    out.clear();
    if (!IsOpen()) return UltraDbResult::Ok();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        std::string("SELECT ") + kHeaderColumns + ", "
        "(SELECT COUNT(*) FROM draft_parts p WHERE p.draft_id = drafts.id AND p.is_inline = 0) AS parts "
        "FROM drafts WHERE account_id=? ORDER BY saved_at DESC, id DESC", { accountId }, rs);
    if (!q) return q;
    for (const auto& row : rs) {
        SavedDraft s;
        ReadHeader(row, s);
        s.attachments = row["parts"].AsInt();
        out.push_back(std::move(s));
    }
    return UltraDbResult::Ok();
}

UltraDbResult DraftStore::Count(const std::string& accountId, int& out) const {
    out = 0;
    if (!IsOpen()) return UltraDbResult::Ok();
    UltraDbResultSet rs;
    UltraDbResult q = UltraDb_Query(connection_,
        "SELECT COUNT(*) AS n FROM drafts WHERE account_id=?", { accountId }, rs);
    if (!q) return q;
    for (const auto& row : rs) out = row["n"].AsInt();
    return UltraDbResult::Ok();
}

UltraDbResult DraftStore::Remove(int64_t id) {
    if (!IsOpen()) return UltraDbResult::Ok();
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    for (const char* sql : { "DELETE FROM draft_parts WHERE draft_id=?", "DELETE FROM drafts WHERE id=?" })
        if (UltraDbResult r = UltraDb_ExecInTx(tx, sql, { id }); !r) { UltraDb_Rollback(tx); return r; }
    return UltraDb_Commit(tx);
}

UltraDbResult DraftStore::RemoveAccount(const std::string& accountId) {
    if (!IsOpen()) return UltraDbResult::Ok();
    UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle)
        return UltraDbResult::Error(UltraDbResultCode::Internal, "begin failed");
    for (const char* sql : { "DELETE FROM draft_parts WHERE draft_id IN (SELECT id FROM drafts WHERE account_id=?)",
                             "DELETE FROM drafts WHERE account_id=?" })
        if (UltraDbResult r = UltraDb_ExecInTx(tx, sql, { accountId }); !r) { UltraDb_Rollback(tx); return r; }
    return UltraDb_Commit(tx);
}

UltraDbResult DraftStore::AddOwners(std::set<std::string>& accountIds) const {
    UltraDbResultSet rs;
    if (UltraDbResult q = UltraDb_Query(connection_, "SELECT DISTINCT account_id FROM drafts", {}, rs); !q) return q;
    for (const auto& row : rs) accountIds.insert(row["account_id"].AsString());
    return UltraDbResult::Ok();
}

MessageEnvelope DraftEnvelope(const SavedDraft& saved, const std::string& folder) {
    MessageEnvelope m;
    m.accountId = saved.accountId;
    m.folder    = folder;
    m.uid       = LocalDraftUid(saved.id);
    m.subject   = saved.draft.subject;
    m.fromName  = saved.draft.fromName;
    m.fromAddr  = saved.draft.fromAddr;
    m.to        = saved.draft.to;
    m.date      = saved.savedAt;
    m.flags     = Flag_Seen | Flag_Draft;
    return m;
}

std::string DraftMessageText(const SavedDraft& saved) {
    OutboxItem item;
    item.accountId = saved.accountId;
    item.draft     = saved.draft;
    return BuildMessageCopy(item, /*waiting=*/false);
}

} // namespace UltraMail
