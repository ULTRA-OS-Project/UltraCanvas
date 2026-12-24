// Apps/ChatCube/ui/ChatCubeKeptChats.cpp
// The kept chats on disk, encrypted (see ChatCubeKeptChats.h).
// Version: 0.1.3 - what a line about a group's members says ("notice", "names")
// Version: 0.1.2 - which reactions are our own ("own")
// Version: 0.1.1 - the drafts ("drafts": the words, the reply, the files waiting), in the same file
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeKeptChats.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>

#ifdef CHATCUBE_HAS_ULTRACRYPT
#include "UltraCrypt/UltraCryptCore.h"
#endif

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

namespace fs = std::filesystem;

constexpr char kMagic[] = "CCKEPT1\n";          // 8 bytes, authenticated with the data
constexpr size_t kMagicSize = 8;
constexpr size_t kKeySize = 32;
constexpr int kFormat = 1;

fs::path DataPath(const std::string& folder) { return PathFromUtf8(folder) / "chats.bin"; }
fs::path KeyPath(const std::string& folder) { return PathFromUtf8(folder) / "chats.key"; }

bool ReadAll(const fs::path& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// Written whole beside the target, then renamed over it: a crash leaves the
// old file or the new one, never half of one.
bool WriteAll(const fs::path& path, const void* data, size_t size, bool ownerOnly) {
    fs::path temp = path;
    temp += ".new";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        if (ownerOnly) {
            std::error_code ec;
            fs::permissions(temp, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        }
        out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        if (!out) return false;
    }
    std::error_code ec;
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

JSONValue AttachmentToJson(const UltraIMAttachment& a) {
    JSONValue o = JSONValue::MakeObject();
    if (!a.localPath.empty()) o.Set("local", a.localPath);
    if (!a.thumbnailPath.empty()) o.Set("thumb", a.thumbnailPath);
    if (!a.remoteUrl.empty()) o.Set("remote", a.remoteUrl);
    if (!a.fileName.empty()) o.Set("name", a.fileName);
    if (!a.mimeType.empty()) o.Set("mime", a.mimeType);
    if (a.fileSizeBytes) o.Set("size", a.fileSizeBytes);
    if (a.width) o.Set("w", a.width);
    if (a.height) o.Set("h", a.height);
    if (a.durationSeconds > 0) o.Set("dur", a.durationSeconds);
    if (a.isDownloaded) o.Set("here", true);
    return o;
}

UltraIMAttachment AttachmentFromJson(const JSONValue& o) {
    UltraIMAttachment a;
    a.localPath = o["local"].GetString();
    a.thumbnailPath = o["thumb"].GetString();
    a.remoteUrl = o["remote"].GetString();
    a.fileName = o["name"].GetString();
    a.mimeType = o["mime"].GetString();
    a.fileSizeBytes = o["size"].GetInteger();
    a.width = static_cast<int>(o["w"].GetInteger());
    a.height = static_cast<int>(o["h"].GetInteger());
    a.durationSeconds = o["dur"].GetNumber();
    a.isDownloaded = o["here"].GetBoolean();
    // A file that has gone since (a cache cleared) is fetched again.
    std::error_code ec;
    if (!a.localPath.empty() && !fs::exists(PathFromUtf8(a.localPath), ec)) {
        a.localPath.clear();
        a.isDownloaded = false;
    }
    if (!a.thumbnailPath.empty() && !fs::exists(PathFromUtf8(a.thumbnailPath), ec)) a.thumbnailPath.clear();
    return a;
}

JSONValue MessageToJson(const UltraIMMessage& m) {
    JSONValue o = JSONValue::MakeObject();
    o.Set("id", m.messageId);
    o.Set("cid", m.clientMessageId);
    o.Set("provider", m.providerId);
    o.Set("conv", m.conversationId);
    o.Set("from", m.senderId);
    o.Set("fromName", m.senderName);
    if (!m.senderAvatarPath.empty()) o.Set("avatar", m.senderAvatarPath);
    o.Set("type", static_cast<int>(m.type));
    o.Set("text", m.text);
    if (m.type != UltraIMMessageType::Text && m.type != UltraIMMessageType::SystemEvent)
        o.Set("file", AttachmentToJson(m.attachment));
    if (m.notice != UltraIMNotice::Other) {
        o.Set("notice", static_cast<int>(m.notice));
        JSONValue names = JSONValue::MakeArray();
        for (const std::string& name : m.noticeNames) names.Append(JSONValue(name));
        o.Set("names", std::move(names));
    }
    if (!m.replyTo.messageId.empty()) {
        JSONValue r = JSONValue::MakeObject();
        r.Set("id", m.replyTo.messageId);
        r.Set("from", m.replyTo.senderId);
        r.Set("fromName", m.replyTo.senderName);
        r.Set("text", m.replyTo.textSnippet);
        o.Set("reply", std::move(r));
    }
    if (!m.forwardedFrom.empty()) o.Set("fwd", m.forwardedFrom);
    o.Set("ts", m.timestampMs);
    if (m.isEdited) o.Set("edited", true);
    if (m.isOwn) o.Set("own", true);
    o.Set("status", static_cast<int>(m.deliveryStatus));
    if (!m.reactions.empty()) {
        JSONValue list = JSONValue::MakeArray();
        for (const auto& [emoji, count] : m.reactions) {
            JSONValue r = JSONValue::MakeObject();
            r.Set("e", emoji);
            r.Set("n", count);
            if (std::find(m.ownReactions.begin(), m.ownReactions.end(), emoji) != m.ownReactions.end()) r.Set("own", true);
            list.Append(std::move(r));
        }
        o.Set("reactions", std::move(list));
    }
    return o;
}

UltraIMMessage MessageFromJson(const JSONValue& o) {
    UltraIMMessage m;
    m.messageId = o["id"].GetString();
    m.clientMessageId = o["cid"].GetString();
    m.providerId = o["provider"].GetString();
    m.conversationId = o["conv"].GetString();
    m.senderId = o["from"].GetString();
    m.senderName = o["fromName"].GetString();
    m.senderAvatarPath = o["avatar"].GetString();
    m.type = static_cast<UltraIMMessageType>(o["type"].GetInteger());
    m.text = o["text"].GetString();
    if (o["file"].IsObject()) m.attachment = AttachmentFromJson(o["file"]);
    m.notice = static_cast<UltraIMNotice>(o["notice"].GetInteger());
    for (const JSONValue& name : o["names"].GetElements()) m.noticeNames.push_back(name.GetString());
    if (o["reply"].IsObject()) {
        const JSONValue& r = o["reply"];
        m.replyTo.messageId = r["id"].GetString();
        m.replyTo.senderId = r["from"].GetString();
        m.replyTo.senderName = r["fromName"].GetString();
        m.replyTo.textSnippet = r["text"].GetString();
    }
    m.forwardedFrom = o["fwd"].GetString();
    m.timestampMs = o["ts"].GetInteger();
    m.isEdited = o["edited"].GetBoolean();
    m.isOwn = o["own"].GetBoolean();
    m.deliveryStatus = static_cast<UltraIMDeliveryStatus>(o["status"].GetInteger());
    // One still on its way when ChatCube closed went with it, or did not:
    // the history fetched when the chat opens says which.
    if (m.deliveryStatus == UltraIMDeliveryStatus::Sending) m.deliveryStatus = UltraIMDeliveryStatus::Failed;
    for (const JSONValue& r : o["reactions"].GetElements()) {
        m.reactions.emplace_back(r["e"].GetString(), static_cast<int>(r["n"].GetInteger()));
        if (r["own"].GetBoolean()) m.ownReactions.push_back(r["e"].GetString());
    }
    return m;
}

} // namespace

#ifndef CHATCUBE_HAS_ULTRACRYPT

bool KeptChatsFile::Available() { return false; }
bool KeptChatsFile::Save(const KeptMessages&, const KeptDrafts&) const { return false; }
bool KeptChatsFile::Load(KeptMessages&, KeptDrafts*) const { return false; }

#else

namespace {

bool LoadKey(const std::string& folder, bool create, UltraCryptSecureBuffer& key) {
    std::string bytes;
    if (ReadAll(KeyPath(folder), bytes) && bytes.size() == kKeySize) {
        key = UltraCryptSecureBuffer(bytes.data(), bytes.size());
        std::memset(bytes.data(), 0, bytes.size());
        return true;
    }
    if (!create) return false;
    if (!UltraCrypt_RandomSecureBuffer(kKeySize, key).success) return false;
    return WriteAll(KeyPath(folder), key.Data(), key.GetSize(), true);
}

} // namespace

bool KeptChatsFile::Available() {
    static const bool available = UltraCrypt_Initialize().success &&
                                  UltraCrypt_IsAeadAvailable(UltraCryptAeadAlgorithm::XChaCha20Poly1305);
    return available;
}

bool KeptChatsFile::Save(const KeptMessages& chats, const KeptDrafts& drafts) const {
    if (!Available() || folder_.empty()) return false;
    std::error_code ec;
    fs::create_directories(PathFromUtf8(folder_), ec);
    UltraCryptSecureBuffer key;
    if (!LoadKey(folder_, true, key)) return false;

    JSONValue root = JSONValue::MakeObject();
    root.Set("format", kFormat);
    JSONValue list = JSONValue::MakeArray();
    for (const auto& [conversationId, messages] : chats) {
        if (messages.empty()) continue;
        JSONValue chat = JSONValue::MakeObject();
        chat.Set("conv", conversationId);
        JSONValue rows = JSONValue::MakeArray();
        for (const UltraIMMessage& m : messages) rows.Append(MessageToJson(m));
        chat.Set("messages", std::move(rows));
        list.Append(std::move(chat));
    }
    root.Set("chats", std::move(list));
    // The drafts: a reader before them passes the key by.
    JSONValue unsent = JSONValue::MakeArray();
    for (const KeptDraft& d : drafts) {
        if (d.conversationId.empty() || (d.text.empty() && d.files.empty())) continue;
        JSONValue draft = JSONValue::MakeObject();
        draft.Set("conv", d.conversationId);
        draft.Set("text", d.text);
        if (!d.replyTo.messageId.empty()) draft.Set("reply", MessageToJson(d.replyTo));
        if (!d.files.empty()) {
            JSONValue files = JSONValue::MakeArray();
            for (const auto& [path, own] : d.files) {
                JSONValue f = JSONValue::MakeObject();
                f.Set("path", path);
                if (own) f.Set("own", true);
                files.Append(std::move(f));
            }
            draft.Set("files", std::move(files));
        }
        unsent.Append(std::move(draft));
    }
    if (!unsent.GetElements().empty()) root.Set("drafts", std::move(unsent));
    JSONSerializeOptions compact;
    compact.pretty = false;
    std::string text = JSON::Serialize(root, compact);

    UltraCryptAeadParams params;
    params.associatedData.assign(kMagic, kMagic + kMagicSize);
    std::vector<uint8_t> sealed;
    const bool ok = UltraCrypt_AeadSeal(key, params, text.data(), text.size(), sealed).success;
    std::memset(text.data(), 0, text.size());
    if (!ok) return false;
    std::vector<uint8_t> file(kMagic, kMagic + kMagicSize);
    file.insert(file.end(), params.nonce.begin(), params.nonce.end());
    file.insert(file.end(), sealed.begin(), sealed.end());
    return WriteAll(DataPath(folder_), file.data(), file.size(), true);
}

bool KeptChatsFile::Load(KeptMessages& chats, KeptDrafts* drafts) const {
    chats.clear();
    if (drafts) drafts->clear();
    if (!Available() || folder_.empty()) return false;
    std::string file;
    if (!ReadAll(DataPath(folder_), file)) return false;
    UltraCryptSecureBuffer key;
    if (!LoadKey(folder_, false, key)) return false;
    const size_t nonceSize = UltraCrypt_GetNonceSize(UltraCryptAeadAlgorithm::XChaCha20Poly1305);
    if (file.size() <= kMagicSize + nonceSize || file.compare(0, kMagicSize, kMagic) != 0) return false;
    UltraCryptAeadParams params;
    params.associatedData.assign(kMagic, kMagic + kMagicSize);
    params.nonce.assign(file.begin() + kMagicSize, file.begin() + static_cast<std::ptrdiff_t>(kMagicSize + nonceSize));
    UltraCryptSecureBuffer plain;
    if (!UltraCrypt_AeadOpen(key, params, file.data() + kMagicSize + nonceSize, file.size() - kMagicSize - nonceSize,
                             plain).success)
        return false;
    std::string text(reinterpret_cast<const char*>(plain.Data()), plain.GetSize());
    plain.Clear();
    const JSONValue root = JSON::Parse(text);
    std::memset(text.data(), 0, text.size());
    if (root["format"].GetInteger() != kFormat) return false;
    for (const JSONValue& chat : root["chats"].GetElements()) {
        const std::string conversationId = chat["conv"].GetString();
        if (conversationId.empty()) continue;
        std::vector<UltraIMMessage> messages;
        for (const JSONValue& m : chat["messages"].GetElements()) messages.push_back(MessageFromJson(m));
        if (!messages.empty()) chats.emplace_back(conversationId, std::move(messages));
    }
    if (!drafts) return true;
    for (const JSONValue& d : root["drafts"].GetElements()) {
        KeptDraft draft;
        draft.conversationId = d["conv"].GetString();
        draft.text = d["text"].GetString();
        if (d["reply"].IsObject()) draft.replyTo = MessageFromJson(d["reply"]);
        for (const JSONValue& f : d["files"].GetElements()) {
            const std::string path = f["path"].GetString();
            std::error_code ec;
            if (!path.empty() && fs::is_regular_file(PathFromUtf8(path), ec))
                draft.files.emplace_back(path, f["own"].GetBoolean());
        }
        if (draft.conversationId.empty() || (draft.text.empty() && draft.files.empty())) continue;
        drafts->push_back(std::move(draft));
    }
    return true;
}

#endif

void KeptChatsFile::Remove() const {
    if (folder_.empty()) return;
    std::error_code ec;
    fs::remove(DataPath(folder_), ec);
    fs::remove(KeyPath(folder_), ec);
}

} // namespace ChatCube
