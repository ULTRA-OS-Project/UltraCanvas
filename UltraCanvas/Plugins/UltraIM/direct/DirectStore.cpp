// Plugins/UltraIM/direct/DirectStore.cpp
// ChatCube Direct - the device's own record (SQLite via UltraDatabase)
// Version: 0.7.2 - LetIn, AddRequest
// Version: 0.7.1 - ImportHistory: where a message's large file is stored; UpdateCloudFile: none is kept without its
//                  message
// Version: 0.7.0 - schema 11: outbox.list_seq, outbox.list_upto (NoteLeft, LateCopies); a chat that is deleted
//                  takes along what was kept of it for each of the person's devices (RemoveConversation)
// Version: 0.6.1 - copies held back for a device that is logged out as far as is known (WithheldUsers ...)
// Version: 0.6.0 - schema 10: cloud_files
// Version: 0.5.1 - FirstMissingPart
// Version: 0.5.0 - a message's place in its conversation (schema 9, FillPlaces); HistoryPage, ImportHistory
// Version: 0.4.4 - MarkReadElsewhere, NewestIncomingMs; a message that was read elsewhere before it got here is
//                  added as read (AddMessage)
// Version: 0.4.3 - DropDevice, DropOutbox
// Version: 0.4.2 - CountKeptOutbox
// Version: 0.4.1 - an outbox row's recipient is a device's address ("<user>/<device>"): DropDirectOutbox and
//                  HasOutbox take a person's rows by any of their devices; DropSessions
// Version: 0.4.0 - schema 8: contacts.verified_ms; a conversation says whether its person was verified
// Version: 0.3.0 - schema 7: prekeys, sessions, message keys, sent copies; PRAGMA secure_delete
// Version: 0.2.0 - the file encrypted; StartFile; schema 6: contacts' states, requests, the parts by sender,
//                  when a message was edited, a file's hash, the groups' verified member lists
// Version: 0.1.4 - RewriteAttachmentPaths
// Version: 0.1.3 - HasOutbox
// Version: 0.1.2 - RemoveMessage, IsReadReported, NoteDeleted / IsDeleted; schema 4: the deleted table
// Version: 0.1.1 - Search; schema 3: the links table (message ids only) and messages by type
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DirectStore.h"

#include "DirectShared.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"

#include "UltraDatabase/UltraDatabase.h"
#include "UltraDatabase/UltraDatabaseEncryption.h"
#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <system_error>

namespace UltraIMDirect {

namespace {

const std::vector<UltraDbMigration>& Migrations() {
    static const std::vector<UltraDbMigration> steps = {
        {1, "chatcube direct schema",
         "CREATE TABLE settings(key TEXT PRIMARY KEY, value TEXT NOT NULL);"
         "CREATE TABLE contacts("
         "  user_id TEXT PRIMARY KEY, display_name TEXT NOT NULL, public_key TEXT NOT NULL,"
         "  presence INTEGER NOT NULL DEFAULT 0);"
         "CREATE TABLE conversations("
         "  id TEXT PRIMARY KEY, title TEXT NOT NULL, is_group INTEGER NOT NULL,"
         "  direct_contact TEXT NOT NULL DEFAULT '', members TEXT NOT NULL DEFAULT '',"
         "  last_ts INTEGER NOT NULL DEFAULT 0, snippet TEXT NOT NULL DEFAULT '',"
         "  unread INTEGER NOT NULL DEFAULT 0);"
         "CREATE TABLE messages("
         "  seq INTEGER PRIMARY KEY AUTOINCREMENT, conv TEXT NOT NULL, client_id TEXT NOT NULL,"
         "  sender TEXT NOT NULL, sender_name TEXT NOT NULL DEFAULT '', ts INTEGER NOT NULL,"
         "  type INTEGER NOT NULL, text TEXT NOT NULL DEFAULT '', reply_to TEXT NOT NULL DEFAULT '',"
         "  status INTEGER NOT NULL, own INTEGER NOT NULL, read_reported INTEGER NOT NULL DEFAULT 0,"
         "  UNIQUE(conv, client_id));"
         "CREATE INDEX messages_by_conv ON messages(conv, seq);"
         "CREATE TABLE outbox("
         "  client_id TEXT NOT NULL, recipient TEXT NOT NULL, conv TEXT NOT NULL,"
         "  body TEXT NOT NULL, ts INTEGER NOT NULL, attempts INTEGER NOT NULL DEFAULT 0,"
         "  PRIMARY KEY(client_id, recipient));"},
        {2, "attachments and the parts of files on their way in",
         "ALTER TABLE messages ADD COLUMN attachment TEXT NOT NULL DEFAULT '';"
         "ALTER TABLE messages ADD COLUMN file_id TEXT NOT NULL DEFAULT '';"
         "CREATE INDEX messages_by_file ON messages(file_id);"
         "CREATE TABLE parts("
         "  file_id TEXT NOT NULL, seq INTEGER NOT NULL, data TEXT NOT NULL,"
         "  PRIMARY KEY(file_id, seq));"},
        // Which messages have a link in them: the message's seq and nothing
        // else - the link itself is read out of the text when it is shown
        // (UltraIM_ExtractLinks), so no address is stored twice. Filled here
        // for the history already there, generously (any "www."): a search
        // checks each candidate's text anyway.
        {3, "the messages with a link, and messages by type",
         "CREATE TABLE links(msg_seq INTEGER PRIMARY KEY);"
         "INSERT INTO links(msg_seq) SELECT seq FROM messages"
         "  WHERE text LIKE '%http://%' OR text LIKE '%https://%' OR text LIKE '%www.%';"
         "CREATE INDEX messages_by_type ON messages(conv, type, seq);"},
        // What was deleted before it was all here - a file with parts still
        // on their way, a message its "delete" overtook: dropped when it
        // does arrive instead of appearing after all, or waiting for ever.
        {4, "what was deleted while it was arriving",
         "CREATE TABLE deleted(key TEXT PRIMARY KEY, ts INTEGER NOT NULL);"},
        // A message changed by its sender after it was sent (EditText).
        {5, "edited messages",
         "ALTER TABLE messages ADD COLUMN edited INTEGER NOT NULL DEFAULT 0;"},
        // Contacts by what the owner decided (ContactState): whoever has a
        // chat of their own here was talked to, and stays accepted; the
        // others are only known by their key. What was deleted is noted with
        // its sender, a file's parts are kept with theirs (those already
        // here take it from the file's message; parts without one go).
        {6, "requests, blocked contacts, parts by sender, signed member lists",
         "ALTER TABLE contacts ADD COLUMN state INTEGER NOT NULL DEFAULT 0;"
         "ALTER TABLE contacts ADD COLUMN they_accepted INTEGER NOT NULL DEFAULT 1;"
         "UPDATE contacts SET state=2 WHERE user_id IN "
         "  (SELECT direct_contact FROM conversations WHERE is_group=0);"
         "ALTER TABLE conversations ADD COLUMN request INTEGER NOT NULL DEFAULT 0;"
         "ALTER TABLE messages ADD COLUMN edited_ms INTEGER NOT NULL DEFAULT 0;"
         "ALTER TABLE messages ADD COLUMN file_hash TEXT NOT NULL DEFAULT '';"
         "ALTER TABLE parts RENAME TO parts_before;"
         "CREATE TABLE parts("
         "  sender TEXT NOT NULL, file_id TEXT NOT NULL, seq INTEGER NOT NULL, data BLOB NOT NULL,"
         "  ts INTEGER NOT NULL, PRIMARY KEY(sender, file_id, seq));"
         "CREATE TABLE rosters("
         "  conv TEXT PRIMARY KEY, seq INTEGER NOT NULL, head TEXT NOT NULL, owner TEXT NOT NULL,"
         "  public INTEGER NOT NULL, members TEXT NOT NULL, unconfirmed TEXT NOT NULL DEFAULT '');"},
        // Sessions in which every message has its own key (DirectSessions.h).
        // An outbox row with sent_ms was taken by the relay and waits to be
        // confirmed; a session with an empty state, a key with an empty key,
        // only say that it was there.
        {7, "sessions with forward secrecy, sent copies kept until they arrived",
         "CREATE TABLE prekeys("
         "  id TEXT PRIMARY KEY, created INTEGER NOT NULL, replaced INTEGER NOT NULL DEFAULT 0,"
         "  bundle TEXT NOT NULL, secret BLOB NOT NULL);"
         "CREATE TABLE peers("
         "  user_id TEXT PRIMARY KEY, session TEXT NOT NULL DEFAULT '', started INTEGER NOT NULL DEFAULT 0,"
         "  bundle TEXT NOT NULL DEFAULT '', secrecy INTEGER NOT NULL DEFAULT 0);"
         "CREATE TABLE sessions("
         "  peer TEXT NOT NULL, id TEXT NOT NULL, state BLOB NOT NULL, used INTEGER NOT NULL,"
         "  PRIMARY KEY(peer, id));"
         "CREATE TABLE message_keys("
         "  peer TEXT NOT NULL, session TEXT NOT NULL, chain TEXT NOT NULL, number INTEGER NOT NULL,"
         "  key BLOB NOT NULL, nonce TEXT NOT NULL DEFAULT '', ts INTEGER NOT NULL,"
         "  PRIMARY KEY(peer, session, chain, number));"
         "CREATE INDEX message_keys_by_time ON message_keys(ts);"
         "ALTER TABLE outbox ADD COLUMN sent_ms INTEGER NOT NULL DEFAULT 0;"},
        // Whose security code the owner compared, and when.
        {8, "security codes compared",
         "ALTER TABLE contacts ADD COLUMN verified_ms INTEGER NOT NULL DEFAULT 0;"},
        // A message's place in its conversation. Until now that was the order
        // of the rows (seq): right while every message is added as it
        // arrives, wrong once older ones come from another of the owner's
        // devices. The place is a number that follows the arrivals (never
        // going back) and is close to the message's time, so that a message
        // from before can stand between two that are here. Filled for what is
        // here already when the database is opened (FillPlaces).
        {9, "a message's place in its conversation",
         "ALTER TABLE messages ADD COLUMN ord INTEGER NOT NULL DEFAULT 0;"
         "CREATE INDEX messages_by_place ON messages(conv, ord, seq);"
         "CREATE INDEX messages_by_place_all ON messages(ord, seq);"},
        // Files too large for the relay (DirectCloudFiles.h).
        {10, "files that go through a storage",
         "CREATE TABLE cloud_files("
         "  sender TEXT NOT NULL, file_id TEXT NOT NULL, conv TEXT NOT NULL, client_id TEXT NOT NULL,"
         "  state INTEGER NOT NULL, store TEXT NOT NULL DEFAULT '', share TEXT NOT NULL DEFAULT '',"
         "  key TEXT NOT NULL DEFAULT '', sealed_bytes INTEGER NOT NULL DEFAULT 0,"
         "  draft TEXT NOT NULL DEFAULT '', created INTEGER NOT NULL, PRIMARY KEY(sender, file_id));"},
        // By which state of the recipient's list of devices a message was
        // written, so that a device that was on it when the message left, but
        // not known here yet, gets it too (NoteLeft).
        {11, "messages for devices linked a moment ago",
         "ALTER TABLE outbox ADD COLUMN list_seq INTEGER NOT NULL DEFAULT -1;"
         "ALTER TABLE outbox ADD COLUMN list_upto INTEGER NOT NULL DEFAULT 0;"},
    };
    return steps;
}

// Where an outbox row stands (sent_ms): to be sent; held back for a device
// that is logged out as far as is known here, and then also asked about; or,
// above 0, when the relay took it.
constexpr int64_t kToBeSent = 0;
constexpr int64_t kWithheld = -1;
constexpr int64_t kWithheldAsked = -2;

template <typename Row>
OutboxEntry OutboxRow(const Row& r) {
    OutboxEntry e;
    e.clientId = r["client_id"].AsString();
    e.recipient = r["recipient"].AsString();
    e.conversation = r["conv"].AsString();
    e.body = r["body"].AsString();
    e.timestampMs = r["ts"].AsInt64();
    e.attempts = r["attempts"].AsInt();
    e.listSeq = r["list_seq"].AsInt64();
    e.listUpTo = r["list_upto"].AsInt64();
    return e;
}

// The attachment as one JSON text in the message's row.
std::string AttachmentToJson(const UltraIMAttachment& a) {
    if (a.remoteUrl.empty() && a.localPath.empty() && a.fileName.empty()) return std::string();
    UltraCanvas::JSONValue o = UltraCanvas::JSONValue::MakeObject();
    o.Set("local", UltraCanvas::JSONValue(a.localPath));
    o.Set("thumb", UltraCanvas::JSONValue(a.thumbnailPath));
    o.Set("file", UltraCanvas::JSONValue(a.remoteUrl));
    o.Set("name", UltraCanvas::JSONValue(a.fileName));
    o.Set("mime", UltraCanvas::JSONValue(a.mimeType));
    o.Set("size", UltraCanvas::JSONValue(a.fileSizeBytes));
    o.Set("w", UltraCanvas::JSONValue(a.width));
    o.Set("h", UltraCanvas::JSONValue(a.height));
    o.Set("ms", UltraCanvas::JSONValue(static_cast<int64_t>(a.durationSeconds * 1000.0)));
    o.Set("here", UltraCanvas::JSONValue(a.isDownloaded));
    return UltraCanvas::JSON::Serialize(o);
}

UltraIMAttachment AttachmentFromJson(const std::string& text) {
    UltraIMAttachment a;
    if (text.empty()) return a;
    UltraCanvas::JSONParseResult parsed;
    const UltraCanvas::JSONValue o = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success || !o.IsObject()) return a;
    a.localPath = o["local"].GetString();
    a.thumbnailPath = o["thumb"].GetString();
    a.remoteUrl = o["file"].GetString();
    a.fileName = o["name"].GetString();
    a.mimeType = o["mime"].GetString();
    a.fileSizeBytes = o["size"].GetInteger(0);
    a.width = static_cast<int>(o["w"].GetInteger(0));
    a.height = static_cast<int>(o["h"].GetInteger(0));
    a.durationSeconds = static_cast<double>(o["ms"].GetInteger(0)) / 1000.0;
    a.isDownloaded = o["here"].GetBoolean(false);
    return a;
}

// What a notice in the chat says (SystemEvent), in the same column: its kind
// and the names in it, so the application can say it in its own language.
std::string NoticeToJson(const UltraIMMessage& m) {
    UltraCanvas::JSONValue o = UltraCanvas::JSONValue::MakeObject();
    o.Set("event", UltraCanvas::JSONValue(static_cast<int64_t>(m.notice)));
    UltraCanvas::JSONValue names = UltraCanvas::JSONValue::MakeArray();
    for (const std::string& name : m.noticeNames) names.Append(UltraCanvas::JSONValue(name));
    o.Set("names", names);
    return UltraCanvas::JSON::Serialize(o);
}

void NoticeFromJson(const std::string& text, UltraIMMessage& m) {
    UltraCanvas::JSONParseResult parsed;
    const UltraCanvas::JSONValue o = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success || !o.IsObject()) return;
    m.notice = static_cast<UltraIMNotice>(o["event"].GetInteger(0));
    for (const auto& name : o["names"].GetElements()) m.noticeNames.push_back(name.GetString());
}

std::string JoinIds(const std::vector<std::string>& ids) {
    std::string out;
    for (const auto& id : ids) {
        if (!out.empty()) out += ',';
        out += id;
    }
    return out;
}

std::vector<std::string> SplitIds(const std::string& text) {
    std::vector<std::string> out;
    std::stringstream stream(text);
    std::string item;
    while (std::getline(stream, item, ',')) {
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

UltraIMConversation ConversationFromRow(const UltraDbRow& r, const std::string& providerId) {
    UltraIMConversation c;
    c.conversationId = r["id"].AsString();
    c.providerId = providerId;
    c.title = r["title"].AsString();
    c.isGroup = r["is_group"].AsInt() != 0;
    c.directContactId = r["direct_contact"].AsString();
    c.memberIds = SplitIds(r["members"].AsString());
    c.lastMessageTimeMs = r["last_ts"].AsInt64();
    c.lastMessageSnippet = r["snippet"].AsString();
    c.unreadCount = r["unread"].AsInt();
    c.isRequest = r["request"].AsInt() != 0;
    c.isVerified = r["verified"].AsInt() != 0;
    return c;
}

// A conversation's row, and whether the code was compared with its person.
const std::string kSelectConversations =
    "SELECT *, (is_group=0 AND EXISTS(SELECT 1 FROM contacts WHERE contacts.user_id=conversations.direct_contact "
    "AND contacts.verified_ms>0)) AS verified FROM conversations ";

StoredContact ContactFromRow(const UltraDbRow& r) {
    StoredContact c;
    c.userId = r["user_id"].AsString();
    c.displayName = r["display_name"].AsString();
    c.publicKey = r["public_key"].AsString();
    c.presence = static_cast<UltraIMPresence>(r["presence"].AsInt());
    c.state = static_cast<ContactState>(r["state"].AsInt());
    c.theyAccepted = r["they_accepted"].AsInt() != 0;
    return c;
}

UltraIMMessage MessageFromRow(const UltraDbRow& r, const std::string& providerId) {
    UltraIMMessage m;
    m.providerId = providerId;
    m.conversationId = r["conv"].AsString();
    m.clientMessageId = r["client_id"].AsString();
    m.messageId = m.clientMessageId;
    m.senderId = r["sender"].AsString();
    m.senderName = r["sender_name"].AsString();
    m.timestampMs = r["ts"].AsInt64();
    m.type = static_cast<UltraIMMessageType>(r["type"].AsInt());
    m.text = r["text"].AsString();
    m.replyTo.messageId = r["reply_to"].AsString();
    m.deliveryStatus = static_cast<UltraIMDeliveryStatus>(r["status"].AsInt());
    m.isOwn = r["own"].AsInt() != 0;
    m.isEdited = r["edited"].AsInt() != 0;
    if (m.type == UltraIMMessageType::SystemEvent) NoticeFromJson(r["attachment"].AsString(), m);
    else m.attachment = AttachmentFromJson(r["attachment"].AsString());
    return m;
}

// The last message of a conversation; the notices in it are none.
const char* const kLastMessage =
    "SELECT * FROM messages WHERE conv=? AND type<>? ORDER BY ord DESC, seq DESC LIMIT 1";
std::vector<UltraDbValue> LastMessageOf(const std::string& conversationId) {
    return {conversationId, static_cast<int>(UltraIMMessageType::SystemEvent)};
}

// Schema 9: the place of every message from before it - the order they
// arrived in, which is the order they were shown in, as a number that never
// goes back within a conversation and is the message's time where it can be.
void FillPlaces(const std::string& connection) {
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection, "SELECT seq, conv, ts FROM messages WHERE ord=0 ORDER BY conv, seq", rows) ||
        rows.Empty())
        return;
    const UltraDbHandle tx = UltraDb_Begin(connection);
    if (tx == UltraDbInvalidHandle) return;
    std::string conversation;
    int64_t place = 0;
    for (const auto& r : rows) {
        const std::string of = r["conv"].AsString();
        if (of != conversation) {
            conversation = of;
            place = 0;
        }
        place = std::max(r["ts"].AsInt64(), place + 1);
        UltraDb_ExecInTx(tx, "UPDATE messages SET ord=? WHERE seq=?", {place, r["seq"].AsInt64()});
    }
    UltraDb_Commit(tx);
}

std::string Snippet(const UltraIMMessage& m) {
    std::string text = m.text;
    const std::string named = m.text.empty() ? m.attachment.fileName : m.text;
    switch (m.type) {
        case UltraIMMessageType::Image: text = "[photo] " + m.text; break;
        case UltraIMMessageType::Video: text = "[video] " + named; break;
        case UltraIMMessageType::File:  text = "[file] " + named; break;
        case UltraIMMessageType::Audio: text = "[audio] " + named; break;
        case UltraIMMessageType::Sticker: text = "[sticker]"; break;
        default: break;
    }
    std::string s = text.substr(0, 80);
    std::replace(s.begin(), s.end(), '\n', ' ');
    return s;
}

} // namespace

// ============================================================================
// THE SETTINGS OF THE START
// ============================================================================

void MakePrivate(const std::string& path) {
#if defined(_WIN32)
    (void)path;
#else
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path p = UltraCanvas::PathFromUtf8(path);
    const bool folder = fs::is_directory(p, ec);
    if (ec || !fs::exists(p, ec)) return;
    fs::permissions(p, folder ? fs::perms::owner_all : (fs::perms::owner_read | fs::perms::owner_write),
                    fs::perm_options::replace, ec);
#endif
}

void StartFile::Open(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    path_ = path;
    values_.clear();
    if (path_.empty()) return;
    std::FILE* f = UltraCanvas::OpenFileUtf8(path_, "rb");
    if (!f) return;
    std::string text;
    char buffer[4096];
    size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) text.append(buffer, n);
    std::fclose(f);
    UltraCanvas::JSONParseResult parsed;
    const UltraCanvas::JSONValue o = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success || !o.IsObject()) return;
    for (const auto& member : o.GetMembers()) values_[member.first] = member.second.GetString();
}

bool StartFile::Exists() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::error_code ec;
    return !path_.empty() && std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(path_), ec);
}

std::string StartFile::Get(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
}

void StartFile::Set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = values_.find(key);
    if (it != values_.end() && it->second == value) return;
    values_[key] = value;
    Write();
}

// Beside it first, then moved over it: a crash leaves the old one or the new.
bool StartFile::Write() const {
    if (path_.empty()) return true;
    namespace fs = std::filesystem;
    UltraCanvas::JSONValue o = UltraCanvas::JSONValue::MakeObject();
    for (const auto& entry : values_) o.Set(entry.first, UltraCanvas::JSONValue(entry.second));
    const std::string text = UltraCanvas::JSON::Serialize(o);
    const std::string next = path_ + ".new";
    std::FILE* f = UltraCanvas::OpenFileUtf8(next, "wb");
    if (!f) return false;
    MakePrivate(next);
    bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = std::fclose(f) == 0 && ok;
    std::error_code ec;
    if (ok) fs::rename(UltraCanvas::PathFromUtf8(next), UltraCanvas::PathFromUtf8(path_), ec);
    if (!ok || ec) {
        fs::remove(UltraCanvas::PathFromUtf8(next), ec);
        return false;
    }
    return true;
}

// ============================================================================
// THE DATABASE
// ============================================================================

Store::~Store() {
    Close();
}

std::map<std::string, std::string> Store::SettingsOfPlainFile(const std::string& path) {
    std::map<std::string, std::string> out;
    if (UltraDb_InspectSqliteFile(path) != UltraDbSqliteFileKind::Plain) return out;
    UltraDbConnectionConfig config;
    config.name = "chatcube-direct-settings-" + UltraIM_NewClientMessageId();
    config.driver = "sqlite";
    config.database = path;
    if (!UltraDb_RegisterConnection(config)) return out;
    UltraDbResultSet rows;
    if (UltraDb_Query(config.name, "SELECT key, value FROM settings", rows)) {
        for (const auto& r : rows) out[r["key"].AsString()] = r["value"].AsString();
    }
    UltraDb_CloseConnection(config.name);
    return out;
}

bool Store::IsOpen() {
    std::lock_guard<std::mutex> lock(mutex_);
    return !connection_.empty();
}

bool Store::Open(const std::string& path, const std::string& providerId, std::string& error, const StoreKey& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!connection_.empty()) return true;
    namespace fs = std::filesystem;
    providerId_ = providerId;
    const bool onDisk = path != ":memory:";
    if (onDisk && key) {
        const UltraDbSqliteFileKind kind = UltraDb_InspectSqliteFile(path);
        if (kind == UltraDbSqliteFileKind::Plain) {
            const UltraDbResult sealed = UltraDb_SetSqliteFileEncryption(path, nullptr, key.get());
            if (!sealed) {
                error = sealed.message;
                return false;
            }
        } else if (kind == UltraDbSqliteFileKind::Encrypted && !UltraDb_SqliteKeyOpens(path, *key)) {
            std::error_code ec;
            const fs::path file = UltraCanvas::PathFromUtf8(path);
            fs::path aside = file;
            aside += ".unreadable";
            fs::rename(file, aside, ec);
            if (ec) {
                error = "the file is encrypted with another key";
                return false;
            }
            for (const char* beside : {"-wal", "-shm", "-journal"}) {
                fs::path rest = file;
                rest += beside;
                fs::remove(rest, ec);
            }
        }
    }
    connection_ = "chatcube-direct-" + UltraIM_NewClientMessageId();
    UltraDbConnectionConfig config;
    config.name = connection_;
    config.driver = "sqlite";
    config.database = path;
    if (onDisk) config.encryptionKey = key;
    if (onDisk) {
        // The file made this user's alone before anything is in it: SQLite
        // gives the files it keeps beside it the same rights.
        std::error_code ec;
        if (!fs::exists(UltraCanvas::PathFromUtf8(path), ec)) {
            if (std::FILE* f = UltraCanvas::OpenFileUtf8(path, "ab")) std::fclose(f);
        }
        for (const char* beside : {"", "-wal", "-shm"}) MakePrivate(path + beside);
    }
    UltraDbResult registered = UltraDb_RegisterConnection(config);
    if (!registered) {
        error = registered.message;
        connection_.clear();
        return false;
    }
    if (onDisk) {
        UltraDb_Exec(connection_, "PRAGMA journal_mode=WAL");
        UltraDb_Exec(connection_, "PRAGMA synchronous=NORMAL");
    }
    // A deleted row's bytes are overwritten, not left in the file: the keys of
    // messages read are gone when they are deleted, and so are the messages.
    UltraDb_Exec(connection_, "PRAGMA secure_delete=ON");
    UltraDbResult migrated = UltraDb_Migrate(connection_, Migrations());
    if (!migrated) {
        error = migrated.message;
        UltraDb_CloseConnection(connection_);
        connection_.clear();
        return false;
    }
    // Schema 6's parts of files on their way in: theirs who sent the file's
    // message, the bytes instead of their base64.
    UltraDbResultSet before;
    if (UltraDb_Query(connection_, "SELECT p.file_id, p.seq, p.data, m.sender, m.ts FROM parts_before p "
                                   "JOIN messages m ON m.file_id = p.file_id AND m.own = 0", before)) {
        for (const auto& r : before) {
            UltraDb_Exec(connection_, "INSERT OR IGNORE INTO parts(sender, file_id, seq, data, ts) VALUES(?,?,?,?,?)",
                         {r["sender"].AsString(), r["file_id"].AsString(), r["seq"].AsInt(),
                          UltraDbValue(UltraCanvas::Base64Decode(r["data"].AsString())), r["ts"].AsInt64()});
        }
        UltraDb_Exec(connection_, "DROP TABLE parts_before");
    }
    FillPlaces(connection_);
    // Arrived, and closed before anyone said how far the list of devices was
    // (ConfirmOutbox): nobody will any more, and it is not to be sent again.
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE list_upto<0");
    return true;
}

void Store::Close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (connection_.empty()) return;
    UltraDb_CloseConnection(connection_);
    connection_.clear();
}

// ---- settings ----------------------------------------------------------------

std::string Store::GetSetting(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT value FROM settings WHERE key=?", {key}, rows) || rows.Empty())
        return std::string();
    return rows.Row(0)["value"].AsString();
}

void Store::SetSetting(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "INSERT INTO settings(key, value) VALUES(?,?) "
                              "ON CONFLICT(key) DO UPDATE SET value=excluded.value", {key, value});
}

// ---- contacts ----------------------------------------------------------------

void Store::UpsertContact(const StoredContact& c) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_,
                 "INSERT INTO contacts(user_id, display_name, public_key, presence) VALUES(?,?,?,?) "
                 "ON CONFLICT(user_id) DO UPDATE SET display_name=excluded.display_name, "
                 "verified_ms=CASE WHEN public_key=excluded.public_key THEN verified_ms ELSE 0 END, "
                 "public_key=excluded.public_key, presence=excluded.presence",
                 {c.userId, c.displayName, c.publicKey, static_cast<int>(c.presence)});
}

bool Store::GetContact(const std::string& userId, StoredContact& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM contacts WHERE user_id=?", {userId}, rows) || rows.Empty())
        return false;
    out = ContactFromRow(rows.Row(0));
    return true;
}

std::vector<StoredContact> Store::ListContacts() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StoredContact> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM contacts ORDER BY display_name", rows)) return out;
    for (const auto& r : rows) out.push_back(ContactFromRow(r));
    return out;
}

std::vector<StoredContact> Store::ListContacts(ContactState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StoredContact> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM contacts WHERE state=? ORDER BY display_name",
                       {static_cast<int>(state)}, rows))
        return out;
    for (const auto& r : rows) out.push_back(ContactFromRow(r));
    return out;
}

ContactState Store::GetContactState(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT state FROM contacts WHERE user_id=?", {userId}, rows) || rows.Empty())
        return ContactState::Known;
    return static_cast<ContactState>(rows.Row(0)["state"].AsInt());
}

void Store::SetVerified(const std::string& userId, int64_t ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE contacts SET verified_ms=? WHERE user_id=?", {ms, userId});
}

int64_t Store::VerifiedMs(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT verified_ms FROM contacts WHERE user_id=?", {userId}, rows) || rows.Empty())
        return 0;
    return rows.Row(0)["verified_ms"].AsInt64();
}

void Store::SetContactState(const std::string& userId, ContactState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE contacts SET state=? WHERE user_id=?", {static_cast<int>(state), userId});
}

void Store::SetTheyAccepted(const std::string& userId, bool accepted) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE contacts SET they_accepted=? WHERE user_id=?", {accepted ? 1 : 0, userId});
}

void Store::LetIn(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE contacts SET state=? WHERE user_id=?",
                 {static_cast<int>(ContactState::Accepted), userId});
    UltraDb_Exec(connection_, "UPDATE conversations SET request=0 WHERE id=? AND request<>0", {userId});
}

bool Store::AddRequest(const UltraIMConversation& chat, bool& outAdded) {
    outAdded = false;
    const std::string& userId = chat.conversationId;
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    ContactState state = ContactState::Known;
    if (UltraDb_Query(connection_, "SELECT state FROM contacts WHERE user_id=?", {userId}, rows) && !rows.Empty())
        state = static_cast<ContactState>(rows.Row(0)["state"].AsInt());
    if (state == ContactState::Blocked) return false;
    UltraDbResultSet there;
    if (UltraDb_Query(connection_, "SELECT id FROM conversations WHERE id=?", {userId}, there) && !there.Empty())
        return true;
    if (state != ContactState::Accepted) {
        UltraDb_Exec(connection_, "UPDATE contacts SET state=? WHERE user_id=?",
                     {static_cast<int>(ContactState::Request), userId});
    }
    UltraIMConversation added = chat;
    added.isRequest = state != ContactState::Accepted;
    PutConversationLocked(added);
    outAdded = true;
    return true;
}

// ---- groups' member lists ------------------------------------------------------

bool Store::GetRoster(const std::string& conversationId, StoredRoster& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM rosters WHERE conv=?", {conversationId}, rows) || rows.Empty())
        return false;
    const auto& r = rows.Row(0);
    out.conversationId = conversationId;
    out.seq = r["seq"].AsInt64();
    out.head = r["head"].AsString();
    out.owner = r["owner"].AsString();
    out.isPublic = r["public"].AsInt() != 0;
    out.members = SplitIds(r["members"].AsString());
    out.unconfirmed = SplitIds(r["unconfirmed"].AsString());
    return true;
}

void Store::PutRoster(const StoredRoster& x) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_,
                 "INSERT OR REPLACE INTO rosters(conv, seq, head, owner, public, members, unconfirmed) "
                 "VALUES(?,?,?,?,?,?,?)",
                 {x.conversationId, x.seq, x.head, x.owner, x.isPublic ? 1 : 0, JoinIds(x.members),
                  JoinIds(x.unconfirmed)});
}

// ---- conversations -----------------------------------------------------------

void Store::UpsertConversation(const UltraIMConversation& c) {
    std::lock_guard<std::mutex> lock(mutex_);
    PutConversationLocked(c);
}

void Store::PutConversationLocked(const UltraIMConversation& c) {
    UltraDb_Exec(connection_,
                 "INSERT INTO conversations(id, title, is_group, direct_contact, members, last_ts, snippet, unread, "
                 "request) VALUES(?,?,?,?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET title=excluded.title, "
                 "is_group=excluded.is_group, direct_contact=excluded.direct_contact, members=excluded.members",
                 {c.conversationId, c.title, c.isGroup ? 1 : 0, c.directContactId, JoinIds(c.memberIds),
                  c.lastMessageTimeMs, c.lastMessageSnippet, c.unreadCount, c.isRequest ? 1 : 0});
}

bool Store::GetConversation(const std::string& id, UltraIMConversation& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, kSelectConversations + "WHERE id=?", {id}, rows) || rows.Empty())
        return false;
    out = ConversationFromRow(rows.Row(0), providerId_);
    return true;
}

std::vector<UltraIMConversation> Store::ListConversations() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<UltraIMConversation> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, kSelectConversations + "ORDER BY last_ts DESC", rows)) return out;
    for (const auto& r : rows) out.push_back(ConversationFromRow(r, providerId_));
    return out;
}

bool Store::RemoveConversation(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResult r = UltraDb_Exec(connection_, "DELETE FROM conversations WHERE id=?", {id});
    UltraDb_Exec(connection_, "INSERT OR IGNORE INTO deleted(key, ts) "
                              "SELECT 'm/' || conv || '/' || sender || '/' || client_id, ts FROM messages "
                              "WHERE conv=? AND own=0 AND type<>?",
                 {id, static_cast<int>(UltraIMMessageType::SystemEvent)});
    UltraDb_Exec(connection_, "INSERT OR IGNORE INTO deleted(key, ts) "
                              "SELECT 'f/' || sender || '/' || file_id, ts FROM messages "
                              "WHERE conv=? AND own=0 AND file_id<>''", {id});
    UltraDb_Exec(connection_, "DELETE FROM links WHERE msg_seq IN (SELECT seq FROM messages WHERE conv=?)", {id});
    UltraDb_Exec(connection_, "DELETE FROM messages WHERE conv=?", {id});
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE conv=? OR "
                              "((recipient=? OR substr(recipient, 1, ?)=?) AND conv=? AND sent_ms>0)",
                 {id, id, static_cast<int64_t>(id.size() + 1), id + "/", kDirectConversation});
    // What is on its way (to be stored, or fetched) finds its message gone,
    // and tidies up after itself (CloudFiles).
    UltraDb_Exec(connection_, "DELETE FROM cloud_files WHERE conv=? AND state IN (?, ?)",
                 {id, static_cast<int>(CloudFileState::Sent), static_cast<int>(CloudFileState::ThereForUs)});
    return r && r.affectedRows > 0;
}

void Store::SetRequest(const std::string& conversationId, bool request) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE conversations SET request=? WHERE id=?", {request ? 1 : 0, conversationId});
}

int Store::CountRequests() {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT COUNT(*) AS n FROM conversations WHERE request<>0", rows) || rows.Empty())
        return 0;
    return rows.Row(0)["n"].AsInt();
}

int Store::CountIncoming(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT COUNT(*) AS n FROM messages WHERE conv=? AND own=0 AND type<>?",
                       {conversationId, static_cast<int>(UltraIMMessageType::SystemEvent)}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["n"].AsInt();
}

void Store::ClearUnread(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE conversations SET unread=0 WHERE id=?", {conversationId});
}

namespace {
std::string ReadElsewhereKey(const std::string& conversationId) {
    return "read-elsewhere/" + conversationId;
}
} // namespace

int64_t Store::ReadElsewhereLocked(const std::string& conversationId) {
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT value FROM settings WHERE key=?", {ReadElsewhereKey(conversationId)},
                       rows) ||
        rows.Empty())
        return 0;
    return std::strtoll(rows.Row(0)["value"].AsString().c_str(), nullptr, 10);
}

int Store::MarkReadElsewhere(const std::string& conversationId, int64_t upToMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (upToMs <= 0) return 0;
    // The mark only moves on: one that comes late changes nothing.
    if (upToMs > ReadElsewhereLocked(conversationId)) {
        UltraDb_Exec(connection_, "INSERT INTO settings(key, value) VALUES(?,?) "
                                  "ON CONFLICT(key) DO UPDATE SET value=excluded.value",
                     {ReadElsewhereKey(conversationId), std::to_string(upToMs)});
    }
    UltraDbResult r = UltraDb_Exec(
        connection_,
        "UPDATE messages SET read_reported=1 WHERE conv=? AND own=0 AND read_reported=0 AND type<>? AND ts<=?",
        {conversationId, static_cast<int>(UltraIMMessageType::SystemEvent), upToMs});
    const int changed = r ? static_cast<int>(r.affectedRows) : 0;
    if (changed > 0) {
        UltraDb_Exec(connection_, "UPDATE conversations SET unread=MAX(0, unread-?) WHERE id=?",
                     {changed, conversationId});
    }
    return changed;
}

int64_t Store::NewestIncomingMs(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT MAX(ts) AS newest FROM messages WHERE conv=? AND own=0 AND type<>?",
                       {conversationId, static_cast<int>(UltraIMMessageType::SystemEvent)}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["newest"].AsInt64();
}

// ---- messages ----------------------------------------------------------------

bool Store::AddMessage(const UltraIMMessage& m) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResult r = UltraDb_Exec(
        connection_,
        // Its place: after everything that is here, and at its own time
        // where that is later (a message that comes late stands last, as it
        // always did).
        "INSERT OR IGNORE INTO messages(conv, client_id, sender, sender_name, ts, type, text, reply_to, status, own, "
        "attachment, file_id, ord) VALUES(?,?,?,?,?,?,?,?,?,?,?,?, "
        "MAX(?, COALESCE((SELECT MAX(ord) FROM messages WHERE conv=?), 0) + 1))",
        {m.conversationId, m.clientMessageId, m.senderId, m.senderName, m.timestampMs, static_cast<int>(m.type),
         m.text, m.replyTo.messageId, static_cast<int>(m.deliveryStatus), m.isOwn ? 1 : 0,
         m.type == UltraIMMessageType::SystemEvent ? NoticeToJson(m) : AttachmentToJson(m.attachment),
         m.attachment.remoteUrl, m.timestampMs, m.conversationId});
    if (!r || r.affectedRows == 0) return false;
    // A notice (who came, who left) stands in the chat; it is no message to
    // read, and the chat's last line stays the last message.
    if (m.type == UltraIMMessageType::SystemEvent) return true;
    if (!UltraIM_ExtractLinks(m.text).empty()) {
        UltraDb_Exec(connection_,
                     "INSERT OR IGNORE INTO links(msg_seq) SELECT seq FROM messages WHERE conv=? AND client_id=?",
                     {m.conversationId, m.clientMessageId});
    }
    // Read already, on another of the owner's devices, before it got here.
    const bool readElsewhere = !m.isOwn && m.timestampMs <= ReadElsewhereLocked(m.conversationId);
    if (readElsewhere) {
        UltraDb_Exec(connection_, "UPDATE messages SET read_reported=1 WHERE conv=? AND client_id=?",
                     {m.conversationId, m.clientMessageId});
    }
    UltraDb_Exec(connection_,
                 "UPDATE conversations SET last_ts=MAX(last_ts, ?), snippet=?, unread=unread+? WHERE id=?",
                 {m.timestampMs, Snippet(m), (m.isOwn || readElsewhere) ? 0 : 1, m.conversationId});
    return true;
}

bool Store::UpdateStatus(const std::string& conversationId, const std::string& clientId,
                         UltraIMDeliveryStatus status) {
    std::lock_guard<std::mutex> lock(mutex_);
    // Never downgrade: a late "sent" must not undo "read", and only a message
    // still sending can fail; a failed one may still go through later.
    const int failed = static_cast<int>(UltraIMDeliveryStatus::Failed);
    const int sending = static_cast<int>(UltraIMDeliveryStatus::Sending);
    const int value = static_cast<int>(status);
    UltraDbResult r = UltraDb_Exec(
        connection_,
        "UPDATE messages SET status=? WHERE conv=? AND client_id=? AND "
        "((? <> ? AND (status < ? OR status = ?)) OR (? = ? AND status = ?))",
        {value, conversationId, clientId, value, failed, value, failed, value, failed, sending});
    return r && r.affectedRows > 0;
}

int64_t Store::EditedMs(const std::string& conversationId, const std::string& clientId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT edited_ms FROM messages WHERE conv=? AND client_id=?",
                       {conversationId, clientId}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["edited_ms"].AsInt64();
}

bool Store::EditText(const std::string& conversationId, const std::string& clientId, const std::string& text,
                     int64_t editedMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT seq FROM messages WHERE conv=? AND client_id=?", {conversationId, clientId},
                       rows) ||
        rows.Empty())
        return false;
    const int64_t seq = (*rows.begin())["seq"].AsInt64();
    UltraDbResult r = UltraDb_Exec(connection_, "UPDATE messages SET text=?, edited=1, edited_ms=? "
                                                "WHERE seq=? AND edited_ms<?", {text, editedMs, seq, editedMs});
    if (!r || r.affectedRows == 0) return false;
    // The links it holds now, for a search by links.
    UltraDb_Exec(connection_, "DELETE FROM links WHERE msg_seq=?", {seq});
    if (!UltraIM_ExtractLinks(text).empty())
        UltraDb_Exec(connection_, "INSERT OR IGNORE INTO links(msg_seq) VALUES(?)", {seq});
    // The conversation's last line, when it is the last message.
    UltraDbResultSet last;
    if (UltraDb_Query(connection_, kLastMessage, LastMessageOf(conversationId), last) &&
        !last.Empty() && (*last.begin())["seq"].AsInt64() == seq)
        UltraDb_Exec(connection_, "UPDATE conversations SET snippet=? WHERE id=?",
                     {Snippet(MessageFromRow(*last.begin(), providerId_)), conversationId});
    return true;
}

bool Store::UpdateAttachment(const std::string& conversationId, const std::string& clientId,
                             const UltraIMAttachment& attachment) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResult r = UltraDb_Exec(connection_, "UPDATE messages SET attachment=?, file_id=? WHERE conv=? AND client_id=?",
                                   {AttachmentToJson(attachment), attachment.remoteUrl, conversationId, clientId});
    return r && r.affectedRows > 0;
}

bool Store::RemoveMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& removed) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM messages WHERE conv=? AND client_id=?", {conversationId, clientId},
                       rows) ||
        rows.Empty())
        return false;
    const UltraDbRow& row = *rows.begin();
    removed = MessageFromRow(row, providerId_);
    const int64_t seq = row["seq"].AsInt64();
    const bool own = row["own"].AsInt() != 0;
    const bool unread = !own && row["read_reported"].AsInt() == 0 && removed.type != UltraIMMessageType::SystemEvent;
    const std::string fileId = row["file_id"].AsString();

    UltraDb_Exec(connection_, "DELETE FROM links WHERE msg_seq=?", {seq});
    UltraDb_Exec(connection_, "DELETE FROM messages WHERE seq=?", {seq});
    // What of it has not left yet stays here.
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE client_id=?", {clientId});
    if (!fileId.empty()) {
        const std::string partIds = "c-" + fileId + "-";
        UltraDb_Exec(connection_, "DELETE FROM outbox WHERE substr(client_id, 1, ?)=?",
                     {static_cast<int64_t>(partIds.size()), partIds});
        UltraDb_Exec(connection_, "DELETE FROM parts WHERE sender=? AND file_id=?", {removed.senderId, fileId});
        UltraDb_Exec(connection_, "INSERT OR IGNORE INTO deleted(key, ts) VALUES(?, ?)",
                     {DeletedFileKey(removed.senderId, fileId), removed.timestampMs});
    }
    // A copy of it that comes once more - the relay may keep what it was told
    // is delivered - does not bring it back.
    if (!own)
        UltraDb_Exec(connection_, "INSERT OR IGNORE INTO deleted(key, ts) VALUES(?, ?)",
                     {DeletedMessageKey(conversationId, removed.senderId, clientId), removed.timestampMs});
    // The conversation's last line is the message before it now.
    UltraDbResultSet last;
    std::string snippet;
    if (UltraDb_Query(connection_, kLastMessage, LastMessageOf(conversationId), last) &&
        !last.Empty())
        snippet = Snippet(MessageFromRow(*last.begin(), providerId_));
    UltraDb_Exec(connection_, "UPDATE conversations SET snippet=?, unread=MAX(0, unread-?) WHERE id=?",
                 {snippet, unread ? 1 : 0, conversationId});
    return true;
}

bool Store::IsReadReported(const std::string& conversationId, const std::string& clientId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT read_reported FROM messages WHERE conv=? AND client_id=?",
                       {conversationId, clientId}, rows) ||
        rows.Empty())
        return false;
    return (*rows.begin())["read_reported"].AsInt() != 0;
}

void Store::NoteDeleted(const std::string& key, int64_t timestampMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "INSERT OR IGNORE INTO deleted(key, ts) VALUES(?, ?)", {key, timestampMs});
}

bool Store::IsDeleted(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    return UltraDb_Query(connection_, "SELECT 1 FROM deleted WHERE key=?", {key}, rows) && !rows.Empty();
}

bool Store::FindMessageByFile(const std::string& sender, const std::string& fileId, UltraIMMessage& out) {
    if (fileId.empty()) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM messages WHERE file_id=? AND sender=? ORDER BY seq LIMIT 1",
                       {fileId, sender}, rows) ||
        rows.Empty())
        return false;
    out = MessageFromRow(rows.Row(0), providerId_);
    return true;
}

void Store::SetFileHash(const std::string& conversationId, const std::string& clientId, const std::string& sha256) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE messages SET file_hash=? WHERE conv=? AND client_id=?",
                 {sha256, conversationId, clientId});
}

std::string Store::FileHash(const std::string& conversationId, const std::string& clientId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT file_hash FROM messages WHERE conv=? AND client_id=?",
                       {conversationId, clientId}, rows) ||
        rows.Empty())
        return std::string();
    return rows.Row(0)["file_hash"].AsString();
}

// ---- files that go through a storage -------------------------------------------

namespace {
StoredCloudFile CloudFileFromRow(const UltraDbRow& r) {
    StoredCloudFile f;
    f.sender = r["sender"].AsString();
    f.fileId = r["file_id"].AsString();
    f.conversationId = r["conv"].AsString();
    f.clientId = r["client_id"].AsString();
    f.state = static_cast<CloudFileState>(r["state"].AsInt());
    f.store = r["store"].AsString();
    f.share = r["share"].AsString();
    f.key = r["key"].AsString();
    f.sealedBytes = r["sealed_bytes"].AsInt64();
    f.draft = r["draft"].AsString();
    f.createdMs = r["created"].AsInt64();
    return f;
}
} // namespace

bool Store::AddCloudFile(const StoredCloudFile& f) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResult r = UltraDb_Exec(
        connection_,
        "INSERT OR IGNORE INTO cloud_files(sender, file_id, conv, client_id, state, store, share, key, sealed_bytes, "
        "draft, created) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
        {f.sender, f.fileId, f.conversationId, f.clientId, static_cast<int>(f.state), f.store, f.share, f.key,
         f.sealedBytes, f.draft, f.createdMs});
    return r && r.affectedRows > 0;
}

bool Store::GetCloudFile(const std::string& sender, const std::string& fileId, StoredCloudFile& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM cloud_files WHERE sender=? AND file_id=?", {sender, fileId}, rows) ||
        rows.Empty())
        return false;
    out = CloudFileFromRow(rows.Row(0));
    return true;
}

std::vector<StoredCloudFile> Store::CloudFiles(CloudFileState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StoredCloudFile> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM cloud_files WHERE state=? ORDER BY created, file_id",
                       {static_cast<int>(state)}, rows))
        return out;
    for (const auto& row : rows) out.push_back(CloudFileFromRow(row));
    return out;
}

bool Store::UpdateCloudFile(const StoredCloudFile& f, CloudFileState from) {
    std::lock_guard<std::mutex> lock(mutex_);
    // At rest it is there for its message, key and all. When that went with
    // its chat while the file was on its way, it goes now.
    if (f.state == CloudFileState::Sent || f.state == CloudFileState::ThereForUs) {
        const UltraDbResult gone = UltraDb_Exec(
            connection_,
            "DELETE FROM cloud_files WHERE sender=? AND file_id=? AND state=? AND NOT EXISTS(SELECT 1 FROM messages "
            "WHERE messages.conv=cloud_files.conv AND messages.client_id=cloud_files.client_id)",
            {f.sender, f.fileId, static_cast<int>(from)});
        if (gone && gone.affectedRows > 0) return false;
    }
    UltraDbResult r = UltraDb_Exec(
        connection_,
        "UPDATE cloud_files SET state=?, store=?, share=?, key=?, sealed_bytes=?, draft=? "
        "WHERE sender=? AND file_id=? AND state=?",
        {static_cast<int>(f.state), f.store, f.share, f.key, f.sealedBytes, f.draft, f.sender, f.fileId,
         static_cast<int>(from)});
    return r && r.affectedRows > 0;
}

void Store::RemoveCloudFile(const std::string& sender, const std::string& fileId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM cloud_files WHERE sender=? AND file_id=?", {sender, fileId});
}

void Store::AddPart(const std::string& sender, const std::string& fileId, int seq, const std::vector<uint8_t>& data,
                    int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "INSERT OR IGNORE INTO parts(sender, file_id, seq, data, ts) VALUES(?,?,?,?,?)",
                 {sender, fileId, seq, UltraDbValue(data), nowMs});
}

int Store::CountParts(const std::string& sender, const std::string& fileId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT COUNT(*) AS n FROM parts WHERE sender=? AND file_id=?", {sender, fileId},
                       rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["n"].AsInt();
}

int Store::FirstMissingPart(const std::string& sender, const std::string& fileId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    int next = 0;
    if (!UltraDb_Query(connection_, "SELECT seq FROM parts WHERE sender=? AND file_id=? ORDER BY seq", {sender, fileId},
                       rows))
        return 0;
    for (const auto& r : rows) {
        if (r["seq"].AsInt() != next) break;
        ++next;
    }
    return next;
}

std::vector<std::vector<uint8_t>> Store::Parts(const std::string& sender, const std::string& fileId) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::vector<uint8_t>> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT data FROM parts WHERE sender=? AND file_id=? ORDER BY seq",
                       {sender, fileId}, rows))
        return out;
    for (const auto& r : rows) out.push_back(r["data"].AsBlob());
    return out;
}

void Store::RemoveParts(const std::string& sender, const std::string& fileId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM parts WHERE sender=? AND file_id=?", {sender, fileId});
}

int Store::CountOrphanParts(const std::string& sender) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT COUNT(*) AS n FROM parts p WHERE p.sender=? AND NOT EXISTS "
                                    "(SELECT 1 FROM messages m WHERE m.file_id=p.file_id AND m.sender=p.sender)",
                       {sender}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["n"].AsInt();
}

void Store::RemoveOrphanParts(int64_t beforeMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM parts WHERE ts<? AND NOT EXISTS "
                              "(SELECT 1 FROM messages m WHERE m.file_id=parts.file_id AND m.sender=parts.sender)",
                 {beforeMs});
}

bool Store::FindMessage(const std::string& conversationId, const std::string& clientId, UltraIMMessage& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM messages WHERE conv=? AND client_id=?",
                       {conversationId, clientId}, rows) || rows.Empty())
        return false;
    out = MessageFromRow(rows.Row(0), providerId_);
    return true;
}

std::vector<UltraIMMessage> Store::Messages(const std::string& conversationId,
                                            const std::string& beforeClientId, int limit) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<UltraIMMessage> out;
    if (limit <= 0) limit = 50;
    UltraDbResultSet rows;
    bool ok;
    if (beforeClientId.empty()) {
        ok = static_cast<bool>(UltraDb_Query(
            connection_, "SELECT * FROM messages WHERE conv=? ORDER BY ord DESC, seq DESC LIMIT ?",
            {conversationId, limit}, rows));
    } else {
        // Before a message: of an earlier place, or of its place and added before it.
        UltraDbResultSet at;
        if (!UltraDb_Query(connection_, "SELECT ord, seq FROM messages WHERE conv=? AND client_id=?",
                           {conversationId, beforeClientId}, at) ||
            at.Empty())
            return out;
        const int64_t place = at.Row(0)["ord"].AsInt64(), seq = at.Row(0)["seq"].AsInt64();
        ok = static_cast<bool>(UltraDb_Query(
            connection_,
            "SELECT * FROM messages WHERE conv=? AND (ord < ? OR (ord = ? AND seq < ?)) "
            "ORDER BY ord DESC, seq DESC LIMIT ?",
            {conversationId, place, place, seq, limit}, rows));
    }
    if (!ok) return out;
    for (const auto& r : rows) out.push_back(MessageFromRow(r, providerId_));
    std::reverse(out.begin(), out.end());
    return out;
}

UltraIMSearchPage Store::Search(const UltraIMMessageSearch& search) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraIMSearchPage page;
    const int limit = search.limit > 0 ? search.limit : 50;
    // The database narrows by conversation and kind (an index each); the
    // words are matched here, where upper and lower case are known for more
    // than ASCII, which is all SQLite's LIKE folds.
    std::string from = "messages m";
    std::string where;
    using T = UltraIMMessageType;
    const auto type = [](T t) { return std::to_string(static_cast<int>(t)); };
    switch (search.kind) {
        case UltraIMSearchKind::AnyKind: where = "m.type <> " + type(T::SystemEvent); break;
        case UltraIMSearchKind::Images:  where = "m.type = " + type(T::Image); break;
        case UltraIMSearchKind::Videos:  where = "m.type = " + type(T::Video); break;
        case UltraIMSearchKind::Media:   where = "m.type IN (" + type(T::Image) + "," + type(T::Video) + ")"; break;
        // A song sent as a file (its type audio/...) is sound, not a document.
        case UltraIMSearchKind::Files:
            where = "m.type = " + type(T::File) + " AND instr(m.attachment, '\"mime\":\"audio/') = 0";
            break;
        case UltraIMSearchKind::Audio:
            where = "(m.type = " + type(T::Audio) + " OR (m.type = " + type(T::File) +
                    " AND instr(m.attachment, '\"mime\":\"audio/') > 0))";
            break;
        case UltraIMSearchKind::Links:
            from = "links l JOIN messages m ON m.seq = l.msg_seq";
            where = "m.type <> " + type(T::SystemEvent);
            break;
    }
    if (!search.conversationId.empty()) where += " AND m.conv = ?";
    // Newest first by place (and, within one place, by the order they were
    // added in). The cursor is the place and the row the page before ended at.
    const std::string sql = "SELECT m.* FROM " + from + " WHERE " + where +
                            " AND (m.ord < ? OR (m.ord = ? AND m.seq < ?)) ORDER BY m.ord DESC, m.seq DESC LIMIT ?";

    int64_t beforePlace = INT64_MAX, beforeSeq = INT64_MAX;
    if (!search.cursor.empty()) {
        // "<place>.<seq>"; anything else is not one of ours, and finds nothing.
        int64_t parts[2] = {0, 0};
        int at = 0, digits = 0;
        for (char c : search.cursor) {
            if (c == '.' && at == 0 && digits > 0) {
                at = 1;
                digits = 0;
                continue;
            }
            if (c < '0' || c > '9' || parts[at] > (INT64_MAX - 9) / 10) return page;
            parts[at] = parts[at] * 10 + (c - '0');
            ++digits;
        }
        if (at != 1 || digits == 0) return page;
        beforePlace = parts[0];
        beforeSeq = parts[1];
    }
    const int batch = 200;
    for (;;) {
        UltraDbResultSet rows;
        std::vector<UltraDbValue> values;
        if (!search.conversationId.empty()) values.emplace_back(search.conversationId);
        values.emplace_back(beforePlace);
        values.emplace_back(beforePlace);
        values.emplace_back(beforeSeq);
        values.emplace_back(batch);
        if (!UltraDb_Query(connection_, sql, values, rows)) return page;
        int read = 0;
        for (const auto& r : rows) {
            ++read;
            beforePlace = r["ord"].AsInt64();
            beforeSeq = r["seq"].AsInt64();
            UltraIMMessage m = MessageFromRow(r, providerId_);
            if (!UltraIM_MessageMatchesSearch(m, search)) continue;
            page.messages.push_back(std::move(m));
            if (static_cast<int>(page.messages.size()) >= limit) {
                page.nextCursor = std::to_string(beforePlace) + "." + std::to_string(beforeSeq);
                return page;
            }
        }
        if (read < batch) return page;      // the beginning of the history
    }
}

// ---- the history from another device --------------------------------------------

std::vector<HistoryRecord> Store::HistoryPage(const std::string& conversationId, int64_t beforePlace,
                                              int64_t sincePlace, int limit, int64_t& nextPlace) {
    std::lock_guard<std::mutex> lock(mutex_);
    nextPlace = 0;
    std::vector<HistoryRecord> out;
    if (limit <= 0) limit = 50;
    const auto take = [&](const UltraDbResultSet& rows) {
        for (const auto& r : rows) {
            HistoryRecord record;
            record.message = MessageFromRow(r, providerId_);
            // Still on its way out there: it is written, and that device sees to the rest.
            if (record.message.deliveryStatus == UltraIMDeliveryStatus::Sending)
                record.message.deliveryStatus = UltraIMDeliveryStatus::Sent;
            record.place = r["ord"].AsInt64();
            record.readReported = r["read_reported"].AsInt() != 0;
            record.editedMs = r["edited_ms"].AsInt64();
            record.fileHash = r["file_hash"].AsString();
            out.push_back(std::move(record));
        }
    };
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_,
                       "SELECT * FROM messages WHERE conv=? AND ord < ? AND ord >= ? ORDER BY ord DESC, seq DESC LIMIT ?",
                       {conversationId, beforePlace, sincePlace, limit}, rows))
        return out;
    take(rows);
    if (static_cast<int>(out.size()) < limit) return out;       // the beginning of what is asked for
    // The next page begins before the last place: whatever else stands at
    // that place belongs to this one.
    const int64_t last = out.back().place;
    const int64_t lastSeq = rows.Row(rows.Size() - 1)["seq"].AsInt64();
    UltraDbResultSet same;
    if (UltraDb_Query(connection_, "SELECT * FROM messages WHERE conv=? AND ord = ? AND seq < ? ORDER BY seq DESC",
                      {conversationId, last, lastSeq}, same))
        take(same);
    nextPlace = last;
    return out;
}

int Store::ImportHistory(const std::string& conversationId, const std::vector<HistoryRecord>& records) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (connection_.empty() || records.empty()) return 0;
    const int64_t readUpTo = ReadElsewhereLocked(conversationId);
    // What was deleted here stays deleted: it does not come back from another device.
    std::vector<const HistoryRecord*> wanted;
    for (const HistoryRecord& record : records) {
        const UltraIMMessage& m = record.message;
        if (m.clientMessageId.empty() || record.place <= 0) continue;
        UltraDbResultSet gone;
        if (UltraDb_Query(connection_, "SELECT 1 FROM deleted WHERE key=?",
                          {DeletedMessageKey(conversationId, m.senderId, m.clientMessageId)}, gone) &&
            !gone.Empty())
            continue;
        wanted.push_back(&record);
    }
    const UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle) return 0;
    int added = 0, unread = 0;
    int64_t newest = 0;
    for (const HistoryRecord* record : wanted) {
        const UltraIMMessage& m = record->message;
        const bool notice = m.type == UltraIMMessageType::SystemEvent;
        // Read already when it was read there - or on any device, up to the mark this one keeps.
        const bool read = m.isOwn || record->readReported || m.timestampMs <= readUpTo;
        UltraDbResult r = UltraDb_ExecInTx(
            tx,
            "INSERT OR IGNORE INTO messages(conv, client_id, sender, sender_name, ts, type, text, reply_to, status, "
            "own, read_reported, attachment, file_id, edited, edited_ms, file_hash, ord) "
            "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
            {conversationId, m.clientMessageId, m.senderId, m.senderName, m.timestampMs, static_cast<int>(m.type),
             m.text, m.replyTo.messageId, static_cast<int>(m.deliveryStatus), m.isOwn ? 1 : 0, read ? 1 : 0,
             notice ? NoticeToJson(m) : AttachmentToJson(m.attachment), m.attachment.remoteUrl, m.isEdited ? 1 : 0,
             record->editedMs, record->fileHash, record->place});
        // Where its large file is stored comes with it - also for a message
        // that was here without (from a ChatCube that did not say).
        if (r && !record->cloud.share.empty()) {
            const StoredCloudFile& f = record->cloud;
            UltraDb_ExecInTx(
                tx,
                "INSERT OR IGNORE INTO cloud_files(sender, file_id, conv, client_id, state, store, share, key, "
                "sealed_bytes, draft, created) SELECT sender, file_id, conv, client_id, ?, ?, ?, ?, ?, '', ? "
                "FROM messages WHERE conv=? AND client_id=? AND sender=? AND file_id=?",
                {static_cast<int>(CloudFileState::ThereForUs), f.store, f.share, f.key, f.sealedBytes, f.createdMs,
                 conversationId, m.clientMessageId, m.senderId, m.attachment.remoteUrl});
        }
        if (!r || r.affectedRows == 0) continue;
        ++added;
        if (notice) continue;
        if (!read) ++unread;
        newest = std::max(newest, m.timestampMs);
        if (!UltraIM_ExtractLinks(m.text).empty()) {
            UltraDb_ExecInTx(tx, "INSERT OR IGNORE INTO links(msg_seq) SELECT seq FROM messages WHERE conv=? AND client_id=?",
                             {conversationId, m.clientMessageId});
        }
    }
    if (!UltraDb_Commit(tx)) return 0;
    if (added == 0) return 0;
    // The conversation's last line is its last message, wherever that came from.
    UltraDbResultSet last;
    std::string snippet;
    if (UltraDb_Query(connection_, kLastMessage, LastMessageOf(conversationId), last) && !last.Empty())
        snippet = Snippet(MessageFromRow(*last.begin(), providerId_));
    UltraDb_Exec(connection_, "UPDATE conversations SET last_ts=MAX(last_ts, ?), snippet=?, unread=unread+? WHERE id=?",
                 {newest, snippet, unread, conversationId});
    return added;
}

int Store::CountMessages(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT COUNT(*) AS n FROM messages WHERE conv=?", {conversationId}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["n"].AsInt();
}

int64_t Store::OldestPlace(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT MIN(ord) AS first FROM messages WHERE conv=?", {conversationId}, rows) ||
        rows.Empty())
        return 0;
    return rows.Row(0)["first"].AsInt64();
}

std::vector<std::string> Store::UnreadIncoming(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT client_id FROM messages WHERE conv=? AND own=0 AND read_reported=0 "
                                    "AND type<>?",
                       {conversationId, static_cast<int>(UltraIMMessageType::SystemEvent)}, rows))
        return out;
    for (const auto& r : rows) out.push_back(r["client_id"].AsString());
    UltraDb_Exec(connection_, "UPDATE messages SET read_reported=1 WHERE conv=? AND own=0", {conversationId});
    return out;
}

int Store::RewriteAttachmentPaths(const std::function<std::string(const std::string& path)>& moved) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!moved || !UltraDb_Query(connection_, "SELECT seq, attachment FROM messages WHERE attachment <> '' "
                                               "AND type <> ?",
                                  {static_cast<int>(UltraIMMessageType::SystemEvent)}, rows))
        return 0;
    int changed = 0;
    for (const auto& r : rows) {
        UltraIMAttachment a = AttachmentFromJson(r["attachment"].AsString());
        bool differs = false;
        for (std::string* path : {&a.localPath, &a.thumbnailPath}) {
            if (path->empty()) continue;
            const std::string now = moved(*path);
            if (now.empty() || now == *path) continue;
            *path = now;
            differs = true;
        }
        if (!differs) continue;
        if (UltraDb_Exec(connection_, "UPDATE messages SET attachment=? WHERE seq=?",
                         {AttachmentToJson(a), r["seq"].AsInt64()}))
            ++changed;
    }
    return changed;
}

// ---- outbox ------------------------------------------------------------------

void Store::AddOutbox(const OutboxEntry& e) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_,
                 "INSERT OR REPLACE INTO outbox(client_id, recipient, conv, body, ts, attempts, sent_ms, list_seq, "
                 "list_upto) VALUES(?,?,?,?,?,?,?,?,?)",
                 {e.clientId, e.recipient, e.conversation, e.body, e.timestampMs, e.attempts,
                  e.withheld ? kWithheld : kToBeSent, e.listSeq, e.listUpTo});
}

void Store::RemoveOutbox(const std::string& clientId, const std::string& recipient) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE client_id=? AND recipient=?", {clientId, recipient});
}

void Store::ConfirmOutbox(const std::string& clientId, const std::string& recipient) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE client_id=? AND recipient=? AND (list_seq<0 OR sent_ms>0)",
                 {clientId, recipient});
    UltraDb_Exec(connection_, "UPDATE outbox SET list_upto=-1 WHERE client_id=? AND recipient=? AND sent_ms=0",
                 {clientId, recipient});
}

void Store::SettleOutbox(const std::string& clientId, const std::string& recipient, int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE client_id=? AND recipient=? AND list_upto<0", {clientId, recipient});
    UltraDb_Exec(connection_, "UPDATE outbox SET sent_ms=? WHERE client_id=? AND recipient=?",
                 {nowMs, clientId, recipient});
}

bool Store::SendAgain(const std::string& clientId, const std::string& recipient) {
    constexpr int kMostTimes = 5;
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT 1 FROM outbox WHERE client_id=? AND recipient=? AND sent_ms>0 AND attempts<?",
                       {clientId, recipient, kMostTimes}, rows) ||
        rows.Empty())
        return false;
    return static_cast<bool>(UltraDb_Exec(
        connection_, "UPDATE outbox SET sent_ms=0, attempts=attempts+1 WHERE client_id=? AND recipient=?",
        {clientId, recipient}));
}

void Store::DropDirectOutbox(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE (recipient=? OR substr(recipient, 1, ?)=?) AND conv=?",
                 {userId, static_cast<int64_t>(userId.size() + 1), userId + "/", kDirectConversation});
}

bool Store::HasOutbox(const std::string& idPrefix, const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    return UltraDb_Query(connection_,
                         "SELECT 1 FROM outbox WHERE sent_ms=0 AND (recipient=? OR substr(recipient, 1, ?)=?) AND "
                         "substr(client_id, 1, ?)=? LIMIT 1",
                         {userId, static_cast<int64_t>(userId.size() + 1), userId + "/",
                          static_cast<int64_t>(idPrefix.size()), idPrefix}, rows) &&
           !rows.Empty();
}

int Store::CountKeptOutbox(const std::string& userId, const std::string& idPrefix) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_,
                       "SELECT COUNT(*) AS n FROM outbox WHERE sent_ms>0 AND (recipient=? OR substr(recipient, 1, ?)=?) "
                       "AND substr(client_id, 1, ?)=?",
                       {userId, static_cast<int64_t>(userId.size() + 1), userId + "/",
                        static_cast<int64_t>(idPrefix.size()), idPrefix}, rows))
        return 0;
    for (const auto& row : rows) return static_cast<int>(row["n"].AsInt64());
    return 0;
}

// ---- for devices that were linked when the message left, but not known here ------

bool Store::NoteLeft(const std::string& clientId, const std::string& userId, int64_t listSeq, bool exact) {
    if (listSeq < 0) return false;          // a relay, or a ChatCube, that does not say
    const int64_t prefix = static_cast<int64_t>(userId.size() + 1);
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_,
                       "SELECT * FROM outbox WHERE client_id=? AND substr(recipient, 1, ?)=? AND list_seq>=0 "
                       "ORDER BY list_seq DESC LIMIT 1",
                       {clientId, prefix, userId + "/"}, rows) ||
        rows.Empty())
        return false;
    const OutboxEntry copy = OutboxRow(*rows.begin());
    UltraDb_Exec(connection_, "UPDATE outbox SET list_seq=? WHERE client_id=? AND substr(recipient, 1, ?)=? AND list_seq>=0",
                 {exact ? static_cast<int64_t>(-1) : std::max(copy.listSeq, listSeq), clientId, prefix, userId + "/"});
    // (A list's first entry names one device: the one there is a copy for.)
    if (listSeq <= copy.listSeq || listSeq < 2) return false;
    return static_cast<bool>(UltraDb_Exec(
        connection_,
        "INSERT INTO outbox(client_id, recipient, conv, body, ts, attempts, sent_ms, list_seq, list_upto) "
        "VALUES(?,?,?,?,?,0,?,?,?) ON CONFLICT(client_id, recipient) DO UPDATE SET "
        "sent_ms=excluded.sent_ms, list_upto=MAX(list_upto, excluded.list_upto)",
        {clientId, userId, copy.conversation, copy.body, copy.timestampMs, kWithheld, copy.listSeq, listSeq}));
}

std::vector<OutboxEntry> Store::LateCopies(const std::string& userId, int64_t listSeq) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<OutboxEntry> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM outbox WHERE sent_ms<0 AND recipient=? AND list_upto<=? ORDER BY ts",
                       {userId, listSeq}, rows))
        return out;
    for (const auto& r : rows) {
        out.push_back(OutboxRow(r));
        out.back().withheld = true;
    }
    return out;
}

// ---- held back: for a device that is logged out as far as is known here ----------

std::vector<std::string> Store::WithheldUsers() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_,
                       "SELECT DISTINCT substr(recipient, 1, instr(recipient || '/', '/') - 1) AS u FROM outbox "
                       "WHERE sent_ms<0",
                       rows))
        return out;
    for (const auto& row : rows) out.push_back(row["u"].AsString());
    return out;
}

bool Store::AskedWithheld(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResult r = UltraDb_Exec(connection_,
                                   "UPDATE outbox SET sent_ms=? WHERE sent_ms<0 AND (recipient=? OR substr(recipient, 1, ?)=?)",
                                   {kWithheldAsked, userId, static_cast<int64_t>(userId.size() + 1), userId + "/"});
    return r && r.affectedRows > 0;
}

std::vector<OutboxEntry> Store::Withheld(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<OutboxEntry> out;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM outbox WHERE sent_ms=? AND (recipient=? OR substr(recipient, 1, ?)=?) ORDER BY ts",
                       {kWithheldAsked, userId, static_cast<int64_t>(userId.size() + 1), userId + "/"}, rows))
        return out;
    for (const auto& r : rows) {
        out.push_back(OutboxRow(r));
        out.back().withheld = true;
    }
    return out;
}

void Store::ReleaseWithheld(const std::string& clientId, const std::string& recipient) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "UPDATE outbox SET sent_ms=? WHERE sent_ms=? AND client_id=? AND recipient=?",
                 {kToBeSent, kWithheldAsked, clientId, recipient});
}

void Store::DropWithheld(const std::string& address) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE sent_ms=? AND recipient=?", {kWithheldAsked, address});
}

std::vector<OutboxEntry> Store::Outbox(const std::string& recipient) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<OutboxEntry> out;
    UltraDbResultSet rows;
    bool ok = recipient.empty()
                  ? static_cast<bool>(UltraDb_Query(connection_, "SELECT * FROM outbox WHERE sent_ms=0 ORDER BY ts", rows))
                  : static_cast<bool>(UltraDb_Query(
                        connection_, "SELECT * FROM outbox WHERE sent_ms=0 AND recipient=? ORDER BY ts", {recipient},
                        rows));
    if (!ok) return out;
    for (const auto& r : rows) out.push_back(OutboxRow(r));
    return out;
}

// ---- sessions with forward secrecy ----------------------------------------------

namespace {

StoredPrekeys PrekeysFromRow(const UltraDbRow& r) {
    StoredPrekeys p;
    p.id = r["id"].AsString();
    p.createdMs = r["created"].AsInt64();
    p.bundle = r["bundle"].AsString();
    p.secret = r["secret"].AsBlob();
    return p;
}

const char* const kPutPeer =
    "INSERT INTO peers(user_id, session, started, bundle, secrecy) VALUES(?,?,?,?,?) "
    "ON CONFLICT(user_id) DO UPDATE SET session=excluded.session, started=excluded.started, "
    "bundle=excluded.bundle, secrecy=excluded.secrecy";

std::vector<UltraDbValue> PeerValues(const StoredPeer& p) {
    return {p.userId, p.session, p.startedMs, p.bundle, p.secrecy ? 1 : 0};
}

} // namespace

bool Store::CurrentPrekeys(StoredPrekeys& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM prekeys WHERE replaced=0 ORDER BY created DESC LIMIT 1", rows) ||
        rows.Empty())
        return false;
    out = PrekeysFromRow(rows.Row(0));
    return true;
}

bool Store::GetPrekeys(const std::string& id, StoredPrekeys& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM prekeys WHERE id=?", {id}, rows) || rows.Empty()) return false;
    out = PrekeysFromRow(rows.Row(0));
    return true;
}

void Store::PutPrekeys(const StoredPrekeys& p, int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (UltraDb_Exec(connection_, "INSERT INTO prekeys(id, created, bundle, secret) VALUES(?,?,?,?)",
                     {p.id, p.createdMs, p.bundle, UltraDbValue(p.secret)}))
        UltraDb_Exec(connection_, "UPDATE prekeys SET replaced=? WHERE id<>? AND replaced=0", {nowMs, p.id});
}

StoredPeer Store::GetPeer(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPeer p;
    p.userId = userId;
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT * FROM peers WHERE user_id=?", {userId}, rows) || rows.Empty()) return p;
    const UltraDbRow& r = rows.Row(0);
    p.session = r["session"].AsString();
    p.startedMs = r["started"].AsInt64();
    p.bundle = r["bundle"].AsString();
    p.secrecy = r["secrecy"].AsInt() != 0;
    return p;
}

void Store::PutPeer(const StoredPeer& peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, kPutPeer, PeerValues(peer));
}

bool Store::GetSession(const std::string& peer, const std::string& id, std::vector<uint8_t>& state) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_, "SELECT state FROM sessions WHERE peer=? AND id=?", {peer, id}, rows) ||
        rows.Empty())
        return false;
    state = rows.Row(0)["state"].AsBlob();
    return true;
}

bool Store::PutSession(const std::string& peer, const std::string& id, const std::vector<uint8_t>& state,
                       int64_t nowMs, const std::vector<StoredMessageKey>& keys, const StoredPeer* peerNow) {
    std::lock_guard<std::mutex> lock(mutex_);
    const UltraDbHandle tx = UltraDb_Begin(connection_);
    if (tx == UltraDbInvalidHandle) return false;
    bool ok = static_cast<bool>(UltraDb_ExecInTx(
        tx, "INSERT INTO sessions(peer, id, state, used) VALUES(?,?,?,?) "
            "ON CONFLICT(peer, id) DO UPDATE SET state=excluded.state, used=excluded.used",
        {peer, id, UltraDbValue(state), nowMs}));
    for (const StoredMessageKey& key : keys) {
        if (!ok) break;
        ok = static_cast<bool>(UltraDb_ExecInTx(
            tx, "INSERT OR REPLACE INTO message_keys(peer, session, chain, number, key, nonce, ts) VALUES(?,?,?,?,?,?,?)",
            {peer, id, key.chain, static_cast<int64_t>(key.number), UltraDbValue(key.key), key.nonce, nowMs}));
    }
    if (ok && peerNow) ok = static_cast<bool>(UltraDb_ExecInTx(tx, kPutPeer, PeerValues(*peerNow)));
    if (!ok) {
        UltraDb_Rollback(tx);
        return false;
    }
    return static_cast<bool>(UltraDb_Commit(tx));
}

bool Store::GetMessageKey(const std::string& peer, const std::string& session, const std::string& chain,
                          uint32_t number, StoredMessageKey& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDbResultSet rows;
    if (!UltraDb_Query(connection_,
                       "SELECT key, nonce FROM message_keys WHERE peer=? AND session=? AND chain=? AND number=?",
                       {peer, session, chain, static_cast<int64_t>(number)}, rows) ||
        rows.Empty())
        return false;
    out.chain = chain;
    out.number = number;
    out.key = rows.Row(0)["key"].AsBlob();
    out.nonce = rows.Row(0)["nonce"].AsString();
    return true;
}

void Store::EraseMessageKey(const std::string& peer, const std::string& session, const std::string& chain,
                            uint32_t number, const std::string& nonce) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_,
                 "UPDATE message_keys SET key=?, nonce=? WHERE peer=? AND session=? AND chain=? AND number=?",
                 {UltraDbValue(std::vector<uint8_t>()), nonce, peer, session, chain, static_cast<int64_t>(number)});
}

void Store::DropSessions() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const char* table : {"prekeys", "peers", "sessions", "message_keys"})
        UltraDb_Exec(connection_, std::string("DELETE FROM ") + table);
    UltraDb_Exec(connection_, "PRAGMA wal_checkpoint(TRUNCATE)");
}

void Store::DropDevice(const std::string& address) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM peers WHERE user_id=?", {address});
    UltraDb_Exec(connection_, "DELETE FROM sessions WHERE peer=?", {address});
    UltraDb_Exec(connection_, "DELETE FROM message_keys WHERE peer=?", {address});
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE recipient=?", {address});
}

void Store::DropOutbox() {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM outbox");
}

void Store::PurgeSessions(int64_t beforeMs, int64_t groupBeforeMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraDb_Exec(connection_, "DELETE FROM prekeys WHERE replaced<>0 AND replaced<?", {beforeMs});
    UltraDb_Exec(connection_, "DELETE FROM message_keys WHERE ts<?", {beforeMs});
    // A session nobody writes in: over, and later forgotten - when no first
    // message of it could begin it again, for its prekeys are gone.
    UltraDb_Exec(connection_, "DELETE FROM sessions WHERE length(state)=0 AND used<?", {beforeMs});
    UltraDb_Exec(connection_, "UPDATE sessions SET state=?, used=? WHERE length(state)<>0 AND used<? AND "
                              "id NOT IN (SELECT session FROM peers)",
                 {UltraDbValue(std::vector<uint8_t>()), groupBeforeMs, beforeMs});
    // Nobody says that an edit or a deletion arrived, nor a group's message.
    UltraDb_Exec(connection_,
                 "DELETE FROM outbox WHERE sent_ms>0 AND (sent_ms<? OR (sent_ms<? AND "
                 "(conv<>? OR NOT EXISTS(SELECT 1 FROM messages WHERE messages.client_id=outbox.client_id))))",
                 {beforeMs, groupBeforeMs, kDirectConversation});
    // Held back, and no relay in all that time to say whether to send it.
    UltraDb_Exec(connection_, "DELETE FROM outbox WHERE sent_ms<0 AND ts<?", {beforeMs});
    // The write-ahead log still holds what was erased until it is begun anew.
    UltraDb_Exec(connection_, "PRAGMA wal_checkpoint(TRUNCATE)");
}

} // namespace UltraIMDirect
