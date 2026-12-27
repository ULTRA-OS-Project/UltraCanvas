// Plugins/UltraIM/direct/DirectOwnFiles.cpp
// ChatCube Direct - a file fetched from another of the owner's devices
//
// A message brought from another device (DirectOwnHistory.cpp) comes with
// its preview, not its file. The file is fetched when it is asked for
// (DownloadAttachment), from whichever of the owner's devices has it:
//
//   this device                               a device that has the file
//   file-request {id, chat, message, from, count}    ->
//                                       <-   file-part {id, seq, data}, `count` of them
//                                       or   file-part {id, none: true}
//
// in the parts a file is sent in (32 KB), a few at a time, and asked for
// again from the first one that is missing. They are kept where the parts
// of a file from its sender are kept (the record's `parts`), and the file
// is put together and checked the same way (TryAssemble): its size, and
// its hash where the message names one - so a device cannot hand over
// another file than the one the message is about.
//
// Sealed like every body between two devices, and over the direct link
// between them alone, as the history is. A device the owner had logged out
// is given nothing, and asked for nothing.
//
// A file too large for parts (kMaxFileInPartsBytes) does not come this way:
// it went through a storage (DirectCloudFiles.h), and a device that has it
// keeps no key to what is stored there. It is opened where it is.
// Version: 0.1.1 - not a file that went through a storage
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "DirectShared.h"

#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int kFilePartsPerAsk = 8;         // 256 KB at a time: asked for, taken, asked for again

} // namespace

// ============================================================================
// THE DEVICE THAT WANTS IT
// ============================================================================

void DirectProvider::WantFile(const UltraIMMessage& message) {
    // (With no other device there is nobody to ask: the file comes from its
    // sender, or not at all - as before there were devices.)
    if (!IsFileId(message.attachment.remoteUrl) || GetOwnDevices().devices.size() < 2) return;
    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        for (const FileWant& want : fileWants_) {
            if (want.sender == message.senderId && want.fileId == message.attachment.remoteUrl) return;
        }
        FileWant want;
        want.sender = message.senderId;
        want.fileId = message.attachment.remoteUrl;
        want.conversationId = message.conversationId;
        want.clientId = message.clientMessageId;
        want.parts = FilePartCount(message.attachment.fileSizeBytes);
        want.wantedMs = now;
        // A message of just now may be on its way from its sender still:
        // that nobody else has its file is no news then.
        want.fresh = now - message.timestampMs < timings_.fileFreshMs;
        fileWants_.push_back(std::move(want));
    }
    Wake();
}

void DirectProvider::DropFileWant(const std::string& sender, const std::string& fileId, const UltraIMResult& why) {
    bool fresh = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        for (auto it = fileWants_.begin(); it != fileWants_.end(); ++it) {
            if (it->sender != sender || it->fileId != fileId) continue;
            fresh = it->fresh;
            fileWants_.erase(it);
            break;
        }
    }
    // Whoever waits for it is told why it does not come - unless it may
    // come from its sender still.
    if (why || fresh) return;
    std::vector<UltraIMAttachmentCallback> waiters;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = mediaWaiters_.find(sender + "/" + fileId);
        if (it != mediaWaiters_.end()) {
            waiters = std::move(it->second);
            mediaWaiters_.erase(it);
        }
    }
    for (const auto& waiter : waiters) waiter(why, UltraIMAttachment());
}

void DirectProvider::TendFiles(int64_t nowMs) {
    FileWant want;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (fileWants_.empty()) return;
        want = fileWants_.front();
    }
    UltraIMMessage message;
    if (!identity_.IsKnown() || !store_.IsOpen() || !store_.FindMessageByFile(want.sender, want.fileId, message) ||
        message.attachment.isDownloaded)
        return DropFileWant(want.sender, want.fileId, UltraIMResult::Ok());       // it is here, or its message is gone
    // From which device: any other of the owner's that was not asked in
    // vain, and never one the owner had logged out.
    std::vector<std::string> candidates;
    for (const ListedDevice& device : GetOwnDevices().devices) {
        if (device.id != GetDeviceId() && !IsSkipped(identity_.userId, device.id) && !want.without.count(device.id))
            candidates.push_back(device.id);
    }
    if (candidates.empty())
        return DropFileWant(want.sender, want.fileId,
                            UltraIMResult::Error(UltraIMResultCode::NotFound,
                                                 "None of this ChatCube ID's devices that are running has the file"));
    std::string source;
    for (const std::string& id : candidates) {
        if (links_.IsOpen(DeviceAddress(identity_.userId, id))) {
            source = id;
            break;
        }
    }
    if (source.empty()) {
        // The reader asked for it, and waits: a link is tried with each of
        // them, side by side - the first that opens gives the file - and
        // again every two seconds while they wait, not after the minute a
        // link that did not open is otherwise left alone (a device that was
        // just turned on is not connected at once).
        bool begun = false;
        for (const std::string& id : candidates)
            begun = LinkWithOwnDevice(DeviceAddress(identity_.userId, id), nowMs, timings_.fileLinkRetryMs) || begun;
        // Nobody is there: said after a while, not at once - a link takes its time.
        if (!begun && nowMs - want.wantedMs >= timings_.fileWaitMs)
            DropFileWant(want.sender, want.fileId,
                         UltraIMResult::Error(UltraIMResultCode::NotConnected,
                                              "The file is on another device of this ChatCube ID, and none of them "
                                              "can be reached right now"));
        return;
    }
    const std::string address = DeviceAddress(identity_.userId, source);
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (fileWants_.empty() || fileWants_.front().fileId != want.fileId || fileWants_.front().sender != want.sender)
            return;
        FileWant& now = fileWants_.front();
        if (!now.askId.empty() && now.address == address) {
            // Its parts are on their way - or were lost, and are asked for
            // again. A device that answers nothing, three times over, is
            // taken not to have it: nothing waits on it for ever.
            if (nowMs - now.askedMs < timings_.historyAskMs) return;
            if (++now.unanswered >= 3) {
                now.without.insert(source);
                now.unanswered = 0;
                now.askId.clear();
                Wake();
                return;
            }
        }
        now.askId.clear();
    }
    const int from = store_.FirstMissingPart(want.sender, want.fileId);
    if (from >= want.parts) {
        // All of them are here: put together - or it was not this file,
        // and that device has it no better than nobody.
        TryAssemble(want.sender, want.fileId);
        if (store_.FindMessageByFile(want.sender, want.fileId, message) && !message.attachment.isDownloaded) {
            std::lock_guard<std::mutex> lock(historyMutex_);
            if (!fileWants_.empty() && fileWants_.front().fileId == want.fileId) fileWants_.front().without.insert(source);
        }
        Wake();
        return;
    }
    const std::string id = UltraIM_NewClientMessageId();
    const int count = std::min(kFilePartsPerAsk, want.parts - from);
    JSONValue request = JSONValue::MakeObject();
    request.Set("type", JSONValue("file-request"));
    request.Set("id", JSONValue(id));
    request.Set("chat", JSONValue(want.conversationId));
    request.Set("message", JSONValue(want.clientId));
    request.Set("from", JSONValue(static_cast<int64_t>(from)));
    request.Set("count", JSONValue(static_cast<int64_t>(count)));
    if (!SendOverLinkOnly(address, "f-" + id, UltraCanvas::JSON::Serialize(request))) return;
    std::lock_guard<std::mutex> lock(historyMutex_);
    if (fileWants_.empty() || fileWants_.front().fileId != want.fileId || fileWants_.front().sender != want.sender) return;
    FileWant& now = fileWants_.front();
    now.askId = id;
    now.address = address;
    now.from = from;
    now.count = count;
    now.got = 0;
    now.askedMs = nowMs;
}

void DirectProvider::HandleFilePart(const Envelope& envelope, const JSONValue& body) {
    // A part of what this device asked that device for - and of nothing else.
    const std::string address = DeviceAddress(envelope.from, envelope.fromDevice);
    const std::string id = body["id"].GetString();
    const bool none = body["none"].GetBoolean(false);
    FileWant want;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (id.empty() || fileWants_.empty() || fileWants_.front().askId != id || fileWants_.front().address != address)
            return;
        FileWant& now = fileWants_.front();
        if (none) {
            // It does not have the file: the next device, or nobody.
            now.without.insert(envelope.fromDevice);
            now.askId.clear();
            now.unanswered = 0;
        }
        want = now;
    }
    if (none) {
        Wake();
        return;
    }
    const int64_t seq = body["seq"].GetInteger(-1);
    const std::vector<uint8_t> data = FromBase64(body["data"].GetString());
    if (seq < want.from || seq >= static_cast<int64_t>(want.from) + want.count || data.empty() ||
        data.size() > kFilePartBytes)
        return;
    store_.AddPart(want.sender, want.fileId, static_cast<int>(seq), data, NowMs());
    UltraIMMessage message;
    if (store_.FindMessageByFile(want.sender, want.fileId, message)) ReportDownload(message, want.sender, want.fileId);
    bool all = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (fileWants_.empty() || fileWants_.front().askId != id) return;
        FileWant& now = fileWants_.front();
        now.unanswered = 0;         // (a part that was asked for: that device does answer)
        all = ++now.got >= now.count;
        if (all) now.askId.clear();
    }
    if (all) Wake();        // the next parts - or, with the last one, the file (TendFiles)
}

// ============================================================================
// THE DEVICE THAT HAS IT
// ============================================================================

void DirectProvider::HandleFileRequest(const Envelope& envelope, const JSONValue& body) {
    // (As with the history: nothing for a device the owner had logged out.)
    if (IsSkipped(identity_.userId, envelope.fromDevice)) return;
    const std::string id = body["id"].GetString();
    if (id.empty() || id.size() > 64) return;
    const std::string address = DeviceAddress(envelope.from, envelope.fromDevice);
    const auto answer = [&](JSONValue part) {
        part.Set("type", JSONValue("file-part"));
        part.Set("id", JSONValue(id));
        {
            std::lock_guard<std::mutex> lock(historyMutex_);
            if (historyAnswerFilter_) historyAnswerFilter_(part);       // (tests: a device that answers wrongly)
        }
        return SendOverLinkOnly(address, "f-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(part));
    };
    // The file of that message, here and as the message says it is.
    UltraIMMessage message;
    const int64_t from = body["from"].GetInteger(-1);
    const int64_t count = std::clamp<int64_t>(body["count"].GetInteger(1), 1, kFilePartsPerAsk);
    const bool here = store_.FindMessage(body["chat"].GetString(), body["message"].GetString(), message) &&
                      message.attachment.isDownloaded && !message.attachment.localPath.empty() &&
                      IsFileId(message.attachment.remoteUrl) &&
                      message.attachment.fileSizeBytes <= kMaxFileInPartsBytes;
    const int parts = here ? FilePartCount(message.attachment.fileSizeBytes) : 0;
    std::vector<JSONValue> out;
    for (int64_t seq = from; here && seq >= 0 && seq < from + count && seq < parts; ++seq) {
        const std::string part = PartBody(message.attachment.localPath, message.attachment.fileSizeBytes,
                                          message.attachment.remoteUrl, static_cast<int>(seq));
        UltraCanvas::JSONParseResult parsed;
        JSONValue json = UltraCanvas::JSON::Parse(part, &parsed);
        if (part.empty() || !parsed.success) {
            out.clear();        // not there any more, or not as it was: this device does not have it
            break;
        }
        out.push_back(std::move(json));
    }
    if (out.empty()) {
        JSONValue none = JSONValue::MakeObject();
        none.Set("none", JSONValue(true));
        answer(std::move(none));
        return;
    }
    for (JSONValue& part : out) {
        if (!answer(std::move(part))) break;
    }
}

} // namespace UltraIMDirect
