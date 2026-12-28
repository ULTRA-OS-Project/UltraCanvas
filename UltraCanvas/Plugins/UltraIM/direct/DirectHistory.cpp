// Plugins/UltraIM/direct/DirectHistory.cpp
// ChatCube Direct - the history from one of the owner's devices to another:
// how a conversation and a message are written for the way (DirectHistory.h)
// Version: 0.3.0 - where a large file is stored
// Version: 0.2.0 - a sender is a person's ID, a file's id what a sender makes: or the message is not taken
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "DirectHistory.h"

#include "DirectCloudFiles.h"
#include "DirectCrypto.h"
#include "DirectShared.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <vector>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr size_t kIdLimit = 128;        // a message's id, a person's, a file's
constexpr size_t kNameLimit = 512;      // a name, a file's name, a kind of file
constexpr int    kMembersLimit = 2000;

bool IsId(const std::string& text) { return !text.empty() && text.size() <= kIdLimit; }

// A person's ID, as ChatCube writes it: nothing else is a sender.
bool IsPerson(const std::string& text) { return !text.empty() && NormalizeUserId(text) == text; }

std::string Text(const JSONValue& value, size_t limit, bool& ok) {
    const std::string text = value.GetString();
    if (text.size() > limit) ok = false;
    return text;
}

} // namespace

JSONValue HistoryRecordToJson(const HistoryRecord& record, const std::string& preview) {
    const UltraIMMessage& m = record.message;
    JSONValue o = JSONValue::MakeObject();
    o.Set("id", JSONValue(m.clientMessageId));
    o.Set("from", JSONValue(m.senderId));
    if (!m.senderName.empty()) o.Set("name", JSONValue(m.senderName));
    o.Set("ts", JSONValue(m.timestampMs));
    o.Set("at", JSONValue(record.place));
    o.Set("type", JSONValue(static_cast<int64_t>(m.type)));
    if (!m.text.empty()) o.Set("text", JSONValue(m.text));
    if (!m.replyTo.messageId.empty()) o.Set("re", JSONValue(m.replyTo.messageId));
    o.Set("st", JSONValue(static_cast<int64_t>(m.deliveryStatus)));
    if (!record.readReported) o.Set("unread", JSONValue(true));
    if (m.isEdited) o.Set("edited", JSONValue(record.editedMs));
    if (m.type == UltraIMMessageType::SystemEvent) {
        JSONValue notice = JSONValue::MakeObject();
        notice.Set("event", JSONValue(static_cast<int64_t>(m.notice)));
        JSONValue names = JSONValue::MakeArray();
        for (const std::string& name : m.noticeNames) names.Append(JSONValue(name));
        notice.Set("names", names);
        o.Set("notice", notice);
        return o;
    }
    const UltraIMAttachment& a = m.attachment;
    if (a.remoteUrl.empty() && a.fileName.empty()) return o;
    JSONValue file = JSONValue::MakeObject();
    file.Set("id", JSONValue(a.remoteUrl));
    file.Set("name", JSONValue(a.fileName));
    file.Set("mime", JSONValue(a.mimeType));
    file.Set("size", JSONValue(a.fileSizeBytes));
    if (a.width > 0) file.Set("w", JSONValue(static_cast<int64_t>(a.width)));
    if (a.height > 0) file.Set("h", JSONValue(static_cast<int64_t>(a.height)));
    if (a.durationSeconds > 0) file.Set("ms", JSONValue(static_cast<int64_t>(a.durationSeconds * 1000.0)));
    if (!record.fileHash.empty()) file.Set("sha", JSONValue(record.fileHash));
    if (!preview.empty() && preview.size() <= kHistoryPreviewLimit)
        file.Set("preview", JSONValue(Base64(std::vector<uint8_t>(preview.begin(), preview.end()))));
    if (!record.cloud.share.empty()) file.Set("cloud", CloudToJson(record.cloud));
    o.Set("file", file);
    return o;
}

bool HistoryRecordFromJson(const JSONValue& json, const std::string& conversationId, const std::string& ownerId,
                           HistoryRecord& out, std::string& preview) {
    preview.clear();
    if (!json.IsObject() || conversationId.empty()) return false;
    bool ok = true;
    HistoryRecord record;
    UltraIMMessage& m = record.message;
    m.conversationId = conversationId;
    m.clientMessageId = Text(json["id"], kIdLimit, ok);
    m.messageId = m.clientMessageId;
    m.senderId = Text(json["from"], kIdLimit, ok);
    m.senderName = Text(json["name"], kNameLimit, ok);
    m.timestampMs = json["ts"].GetInteger(-1);
    record.place = json["at"].GetInteger(0);
    const int64_t type = json["type"].GetInteger(-1);
    const int64_t status = json["st"].GetInteger(-1);
    m.text = Text(json["text"], kHistoryTextLimit, ok);
    m.replyTo.messageId = Text(json["re"], kIdLimit, ok);
    if (!ok || !IsId(m.clientMessageId) || m.timestampMs < 0 || record.place <= 0 ||
        type < 0 || type > static_cast<int64_t>(UltraIMMessageType::SystemEvent) || status < 0 ||
        status > static_cast<int64_t>(UltraIMDeliveryStatus::Failed))
        return false;
    m.type = static_cast<UltraIMMessageType>(type);
    // Somebody sent it - a notice in the chat may be nobody's.
    if (!IsPerson(m.senderId) && !(m.type == UltraIMMessageType::SystemEvent && m.senderId.empty())) return false;
    m.deliveryStatus = static_cast<UltraIMDeliveryStatus>(status);
    // The owner's own is what the owner sent: by its sender, whatever is said beside it.
    m.isOwn = m.senderId == ownerId;
    record.readReported = !json["unread"].GetBoolean(false);
    if (json.Contains("edited")) {
        m.isEdited = true;
        record.editedMs = json["edited"].GetInteger(0);
        if (record.editedMs < 0) return false;
    }
    if (m.type == UltraIMMessageType::SystemEvent) {
        const JSONValue& notice = json["notice"];
        if (notice.IsObject()) {
            const int64_t event = notice["event"].GetInteger(0);
            if (event < 0 || event > 1000) return false;
            m.notice = static_cast<UltraIMNotice>(event);
            for (const auto& name : notice["names"].GetElements()) {
                if (m.noticeNames.size() >= 16) return false;
                m.noticeNames.push_back(Text(name, kNameLimit, ok));
            }
        }
        if (!ok) return false;
        out = std::move(record);
        return true;
    }
    const JSONValue& file = json["file"];
    if (file.IsObject()) {
        UltraIMAttachment& a = m.attachment;
        a.remoteUrl = Text(file["id"], kIdLimit, ok);
        a.fileName = Text(file["name"], kNameLimit, ok);
        a.mimeType = Text(file["mime"], kNameLimit, ok);
        a.fileSizeBytes = file["size"].GetInteger(0);
        a.width = static_cast<int>(file["w"].GetInteger(0));
        a.height = static_cast<int>(file["h"].GetInteger(0));
        a.durationSeconds = static_cast<double>(file["ms"].GetInteger(0)) / 1000.0;
        a.isDownloaded = false;                 // the file itself is where it was
        record.fileHash = Text(file["sha"], kIdLimit, ok);
        if (!ok || a.fileSizeBytes < 0 || a.width < 0 || a.height < 0 || a.durationSeconds < 0) return false;
        // (A file's id names the file its preview is kept in: what a sender makes, or nothing.)
        if (!a.remoteUrl.empty() && !IsFileId(a.remoteUrl)) return false;
        const std::string packed = file["preview"].GetString();
        if (!packed.empty()) {
            // (Base64 is a third longer than what it holds.)
            if (packed.size() > kHistoryPreviewLimit * 4 / 3 + 8) return false;
            const std::vector<uint8_t> bytes = FromBase64(packed);
            if (bytes.empty() || bytes.size() > kHistoryPreviewLimit) return false;
            preview.assign(bytes.begin(), bytes.end());
        }
        StoredCloudFile cloud;
        if (!a.remoteUrl.empty() && CloudFromJson(file["cloud"], a.fileSizeBytes, cloud)) record.cloud = cloud;
    } else if (m.type != UltraIMMessageType::Text) {
        return false;                           // a picture, a file ... of nothing
    }
    out = std::move(record);
    return true;
}

JSONValue HistoryChatToJson(const UltraIMConversation& chat, int messages) {
    JSONValue o = JSONValue::MakeObject();
    o.Set("id", JSONValue(chat.conversationId));
    o.Set("title", JSONValue(chat.title));
    o.Set("group", JSONValue(chat.isGroup));
    if (!chat.isGroup) o.Set("with", JSONValue(chat.directContactId));
    JSONValue members = JSONValue::MakeArray();
    for (const std::string& member : chat.memberIds) members.Append(JSONValue(member));
    if (chat.isGroup) o.Set("members", members);
    o.Set("last", JSONValue(chat.lastMessageTimeMs));
    o.Set("n", JSONValue(static_cast<int64_t>(messages)));
    return o;
}

bool HistoryChatFromJson(const JSONValue& json, UltraIMConversation& out, int& messages) {
    if (!json.IsObject()) return false;
    bool ok = true;
    UltraIMConversation chat;
    chat.conversationId = Text(json["id"], kIdLimit, ok);
    chat.title = Text(json["title"], kNameLimit, ok);
    chat.isGroup = json["group"].GetBoolean(false);
    chat.directContactId = Text(json["with"], kIdLimit, ok);
    for (const auto& member : json["members"].GetElements()) {
        if (static_cast<int>(chat.memberIds.size()) >= kMembersLimit) return false;
        chat.memberIds.push_back(Text(member, kIdLimit, ok));
        if (chat.memberIds.back().empty()) return false;
    }
    chat.lastMessageTimeMs = json["last"].GetInteger(0);
    const int64_t count = json["n"].GetInteger(0);
    // A conversation is a group's - by its id - or one person's, and says which.
    if (!ok || !IsId(chat.conversationId) || chat.lastMessageTimeMs < 0 || count < 0 || count > 100000000 ||
        chat.isGroup != IsGroupId(chat.conversationId) || (!chat.isGroup && !IsId(chat.directContactId)))
        return false;
    messages = static_cast<int>(count);
    out = std::move(chat);
    return true;
}

} // namespace UltraIMDirect
