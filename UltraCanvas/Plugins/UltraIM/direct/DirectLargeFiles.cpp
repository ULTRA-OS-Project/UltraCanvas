// Plugins/UltraIM/direct/DirectLargeFiles.cpp
// ChatCube Direct - DirectProvider's part in files that go through an online
// storage (DirectCloudFiles.h): whether one may go, the message that carries
// it, and the one that arrives
// Version: 0.1.2 - the message carries the words as they are when it leaves: they may have been changed while
//                  the file was being stored (LeavesLater)
// Version: 0.1.1 - a file whose message went while it was fetched does not stay on the disk
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "DirectShared.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraIM/UltraIMCore.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int64_t kMegabyte = 1024 * 1024;

std::string Megabytes(int64_t bytes) {
    return std::to_string((bytes + kMegabyte - 1) / kMegabyte) + " MB";
}

// What a ChatCube from before 0.9.0 shows in the file's place.
std::string TextForOlder(const std::string& name, int64_t bytes, const std::string& caption) {
    std::string text = name + " (" + Megabytes(bytes) + ")\n"
                       "This file is too large for your version of ChatCube: update ChatCube to receive one like it.";
    return caption.empty() ? text : caption + "\n\n" + text;
}

} // namespace

void DirectProvider::StartCloudFiles() {
    namespace fs = std::filesystem;
    CloudFiles::Hooks hooks;
    hooks.onStored = [this](const StoredCloudFile& file) { return SendStoredFile(file); };
    hooks.onNotStored = [this](const StoredCloudFile& file, const UltraIMResult& why) {
        MarkDelivered(file.conversationId, file.clientId, UltraIMDeliveryStatus::Failed, why.message);
        EmitTransfer(file, 0, 0, true);
    };
    hooks.placeFor = [this](const StoredCloudFile& file) {
        UltraIMMessage message;
        return store_.FindMessage(file.conversationId, file.clientId, message) ? ArrivedPath(message) : std::string();
    };
    hooks.onFetched = [this](const StoredCloudFile& file, const std::string& path) {
        UltraIMMessage message;
        if (!store_.FindMessage(file.conversationId, file.clientId, message)) {
            std::error_code ec;     // deleted at the last moment
            fs::remove(UltraCanvas::PathFromUtf8(path), ec);
            return;
        }
        EmitTransfer(file, message.attachment.fileSizeBytes, message.attachment.fileSizeBytes, false);
        FileArrived(message, path);
    };
    hooks.onNotFetched = [this](const StoredCloudFile& file, const UltraIMResult& why) {
        EmitTransfer(file, 0, 0, false);
        UltraIMMessage message;
        if (!store_.FindMessage(file.conversationId, file.clientId, message)) return;
        for (const auto& waiter : TakeMediaWaiters(message)) waiter(why, message.attachment);
    };
    hooks.onProgress = [this](const StoredCloudFile& file, int64_t done, int64_t total, bool upload) {
        EmitTransfer(file, done, total, upload);
    };
    const fs::path folder =
        UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_) / "cloud";
    cloudFiles_.Start(UltraCanvas::PathToUtf8(folder), std::move(hooks), timings_.storageRetryMs);
}

UltraIMResult DirectProvider::StorageTakes(int64_t fileBytes) {
    const std::shared_ptr<IUltraIMFileStore> storage = UltraIM_GetFileStore();
    const UltraIMFileStoreState state = storage ? storage->State() : UltraIMFileStoreState();
    if (!state.isReady || state.largestFileBytes <= 0)
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "ChatCube sends files up to 64 MB");
    if (fileBytes > std::min(state.largestFileBytes, kMaxCloudFileBytes))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "Your online storage takes files up to " + Megabytes(state.largestFileBytes) +
                                        " for ChatCube");
    return UltraIMResult::Ok();
}

void DirectProvider::StoreForSending(const UltraIMMessage& message, const JSONValue& body) {
    // Who sends it, to whom and the group's members are the message's to say
    // when it leaves, which may be an hour from now.
    JSONValue file = JSONValue::MakeObject();
    for (const char* name : {"kind", "file", "name", "mime", "size", "text", "w", "h", "preview", "ms", "reply_to"}) {
        if (body.Contains(name)) file.Set(name, body[name]);
    }
    StoredCloudFile stored;
    stored.sender = message.senderId;
    stored.fileId = message.attachment.remoteUrl;
    stored.conversationId = message.conversationId;
    stored.clientId = message.clientMessageId;
    stored.state = CloudFileState::ToStore;
    stored.draft = UltraCanvas::JSON::Serialize(file);
    stored.createdMs = NowMs();
    cloudFiles_.Add(stored);
}

bool DirectProvider::LeavesLater(const std::string& clientId) {
    if (leftStoredFiles_.count(clientId)) return false;
    for (const CloudFileState state : {CloudFileState::ToStore, CloudFileState::ToSend}) {
        for (const StoredCloudFile& file : store_.CloudFiles(state)) {
            if (file.clientId == clientId && file.sender == identity_.userId) return true;
        }
    }
    return false;
}

UltraIMResult DirectProvider::SendStoredFile(const StoredCloudFile& stored) {
    UltraIMConversation conversation;
    UltraIMMessage message;
    UltraCanvas::JSONParseResult parsed;
    JSONValue file = UltraCanvas::JSON::Parse(stored.draft, &parsed);
    if (!parsed.success || !store_.GetConversation(stored.conversationId, conversation) ||
        !store_.FindMessage(stored.conversationId, stored.clientId, message))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation");
    // It may have changed since: a contact blocked, a group left.
    const UltraIMResult allowed = MayWrite(conversation, true);
    if (!allowed) return allowed;
    std::vector<std::string> recipients;
    if (conversation.isGroup) {
        for (const auto& member : conversation.memberIds) {
            if (member != identity_.userId) recipients.push_back(member);
        }
    } else {
        recipients.push_back(stored.conversationId);
    }
    if (recipients.empty())
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "The group has no other members");

    // The words as they are now, and no edit between here and the outbox.
    std::unique_lock<std::mutex> lock(storedFileMutex_);
    if (!store_.FindMessage(stored.conversationId, stored.clientId, message))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "The message was deleted");
    if (!message.text.empty() || file.Contains("text")) file.Set("text", JSONValue(message.text));
    file.Set("sender_name", JSONValue(displayName_));
    file.Set("cloud", CloudToJson(stored));
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("text"));
    body.Set("text", JSONValue(TextForOlder(message.attachment.fileName, message.attachment.fileSizeBytes, message.text)));
    body.Set("sender_name", JSONValue(displayName_));
    const std::string pictureVersion = store_.GetSetting("picture_version");
    if (!pictureVersion.empty()) body.Set("pv", JSONValue(pictureVersion));
    if (!message.replyTo.messageId.empty()) body.Set("reply_to", JSONValue(message.replyTo.messageId));
    if (conversation.isGroup) {
        body.Set("group_title", JSONValue(conversation.title));
        SetRosterOf(stored.conversationId, body);
    }
    body.Set("cloud_file", file);

    // Of now, not of when it was chosen: to the others it arrives now.
    const int64_t now = NowMs();
    const std::string wire = conversation.isGroup ? stored.conversationId : std::string(kDirectConversation);
    const std::string text = UltraCanvas::JSON::Serialize(body);
    QueueBody(wire, recipients, stored.clientId, text, now);
    QueueOwnCopies(wire, conversation.isGroup ? std::string() : stored.conversationId, stored.clientId, text, now);
    leftStoredFiles_.insert(stored.clientId);
    lock.unlock();
    EmitTransfer(stored, message.attachment.fileSizeBytes, message.attachment.fileSizeBytes, true);
    return UltraIMResult::Ok();
}

void DirectProvider::EmitTransfer(const StoredCloudFile& file, int64_t done, int64_t total, bool upload) {
    UltraIMEvent event;
    event.type = UltraIMEventType::TransferProgress;
    event.providerId = providerId_;
    event.conversationId = file.conversationId;
    event.contactId = file.sender;
    event.message.providerId = providerId_;
    event.message.conversationId = file.conversationId;
    event.message.clientMessageId = file.clientId;
    event.message.messageId = file.clientId;
    event.transferredBytes = done;
    event.totalBytes = total;
    event.isUpload = upload;
    Emit(event);
}

bool DirectProvider::HandleStoredFileBody(const Envelope& envelope, const JSONValue& file) {
    StoredCloudFile stored;
    if (!CloudFromJson(file["cloud"], file["size"].GetInteger(-1), stored)) return false;
    HandleFileBody(envelope, file, &stored);
    return true;
}

} // namespace UltraIMDirect
