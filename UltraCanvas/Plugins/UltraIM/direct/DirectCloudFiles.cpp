// Plugins/UltraIM/direct/DirectCloudFiles.cpp
// ChatCube Direct - files too large for the relay, by way of an online storage
// Version: 0.2.0 - the key is kept with the message; WhereIs
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "DirectCloudFiles.h"

#include "DirectCrypto.h"
#include "DirectFileSeal.h"
#include "DirectShared.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <system_error>
#include <utility>
#include <vector>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

namespace fs = std::filesystem;

constexpr int64_t kIdleMs = 60 * 1000;
constexpr int     kMostDoublings = 7;
constexpr int     kMostEmptyTries = 4;      // a download that brought nothing this often in a row is given up

std::string KeyOfFile(const StoredCloudFile& file) {
    return file.sender + "/" + file.fileId;
}

int64_t BytesOf(const std::string& path) {
    std::error_code ec;
    const auto size = fs::file_size(UltraCanvas::PathFromUtf8(path), ec);
    return ec ? -1 : static_cast<int64_t>(size);
}

void RemoveOne(const std::string& path) {
    std::error_code ec;
    fs::remove(UltraCanvas::PathFromUtf8(path), ec);
}

// Whether the disk of `path` has this much room (one that does not say: yes).
bool HasRoom(const std::string& path, int64_t bytes) {
    std::error_code ec;
    const fs::space_info space = fs::space(UltraCanvas::PathFromUtf8(path).parent_path(), ec);
    return ec || bytes <= 0 || space.available >= static_cast<uintmax_t>(bytes);
}

UltraIMResult NoRoom() {
    return UltraIMResult::Error(UltraIMResultCode::InvalidState, "There is not enough room on this computer's disk");
}

bool IsWorthAnotherTry(const UltraIMResult& why) {
    return why.code == UltraIMResultCode::NetworkError || why.code == UltraIMResultCode::Timeout ||
           why.code == UltraIMResultCode::RateLimited;
}

} // namespace

// ============================================================================
// WHAT THE MESSAGE SAYS
// ============================================================================

JSONValue CloudToJson(const StoredCloudFile& file) {
    JSONValue cloud = JSONValue::MakeObject();
    cloud.Set("store", JSONValue(file.store));
    cloud.Set("share", JSONValue(file.share));
    cloud.Set("key", JSONValue(file.key));
    cloud.Set("alg", JSONValue(kFileSealName));
    cloud.Set("size", JSONValue(file.sealedBytes));
    return cloud;
}

bool CloudFromJson(const JSONValue& cloud, int64_t fileBytes, StoredCloudFile& file) {
    if (!cloud.IsObject() || cloud["alg"].GetString() != kFileSealName) return false;
    file.store = cloud["store"].GetString();
    file.share = cloud["share"].GetString();
    file.key = cloud["key"].GetString();
    file.sealedBytes = cloud["size"].GetInteger(0);
    return !file.store.empty() && file.store.size() <= 64 && !file.share.empty() && file.share.size() <= 512 &&
           FromBase64(file.key).size() == kFileKeyBytes && fileBytes >= 0 && fileBytes <= kMaxCloudFileBytes &&
           file.sealedBytes == SealedFileSize(fileBytes);
}

// ============================================================================
// THE TWO THREADS
// ============================================================================

void CloudFiles::Start(const std::string& folder, Hooks hooks, int64_t retryMs) {
    Stop();
    folder_ = folder;
    hooks_ = std::move(hooks);
    retryMs_ = std::max<int64_t>(1, retryMs);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = false;
        tries_.clear();
        calledOff_.clear();
    }
    RemoveStrays();
    threads_[Up] = std::thread([this]() { Run(Up); });
    threads_[Down] = std::thread([this]() { Run(Down); });
}

// Sealed files of a chat that was deleted while nothing of it was under way.
void CloudFiles::RemoveStrays() {
    std::error_code ec;
    if (!fs::is_directory(UltraCanvas::PathFromUtf8(folder_), ec)) return;
    std::set<fs::path> wanted;
    for (const CloudFileState state : {CloudFileState::ToStore, CloudFileState::ThereForUs, CloudFileState::ToFetch}) {
        for (const StoredCloudFile& file : store_.CloudFiles(state))
            wanted.insert(UltraCanvas::PathFromUtf8(SealedPath(file)).filename());
    }
    std::vector<fs::path> strays;
    for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(folder_), ec), end; !ec && it != end; it.increment(ec)) {
        if (!wanted.count(it->path().filename())) strays.push_back(it->path());
    }
    for (const fs::path& stray : strays) fs::remove(stray, ec);
}

void CloudFiles::Stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        wake_.notify_all();
    }
    for (std::thread& thread : threads_) {
        if (thread.joinable()) thread.join();
    }
}

void CloudFiles::WakeUp() {
    std::lock_guard<std::mutex> lock(mutex_);
    woken_.fill(true);
    wake_.notify_all();
}

void CloudFiles::Run(Way way) {
    for (;;) {
        StoredCloudFile file;
        int64_t waitMs = kIdleMs;
        const bool found = Next(way, file, waitMs);
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (!found) {
                wake_.wait_for(lock, std::chrono::milliseconds(waitMs),
                               [this, way]() { return stopping_ || woken_[way]; });
            }
            woken_[way] = false;
            if (stopping_) return;
            if (!found) continue;
            running_[way] = KeyOfFile(file);
        }
        // As it is now that it is in hand: what was deleted until here is in
        // the record, what is deleted from here on is called off.
        StoredCloudFile now;
        if (store_.GetCloudFile(file.sender, file.fileId, now) && now.state == file.state) {
            switch (now.state) {
                case CloudFileState::ToStore:  Send(now); break;
                case CloudFileState::ToSend:   SendMessageOf(now); break;
                case CloudFileState::ToRemove: RemoveFromStorage(now); break;
                case CloudFileState::ToFetch:  Take(now); break;
                default: break;
            }
        }
        bool calledOff = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            calledOff = calledOff_.erase(running_[way]) != 0;
            running_[way].clear();
        }
        // What came of it until then, if it was only to be forgotten.
        if (calledOff && !store_.GetCloudFile(file.sender, file.fileId, now)) RemoveOne(SealedPath(file));
    }
}

// The first whose turn it is; else how long until the next one's.
bool CloudFiles::Next(Way way, StoredCloudFile& out, int64_t& waitMs) {
    const std::vector<CloudFileState> states =
        way == Up ? std::vector<CloudFileState>{CloudFileState::ToSend, CloudFileState::ToRemove, CloudFileState::ToStore}
                  : std::vector<CloudFileState>{CloudFileState::ToFetch};
    const int64_t now = NowMs();
    for (const CloudFileState state : states) {
        for (StoredCloudFile& file : store_.CloudFiles(state)) {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto it = tries_.find(KeyOfFile(file));
            if (it == tries_.end() || it->second.notBeforeMs <= now) {
                out = std::move(file);
                return true;
            }
            waitMs = std::min(waitMs, it->second.notBeforeMs - now);
        }
    }
    return false;
}

bool CloudFiles::IsStopped(const StoredCloudFile& file) {
    std::lock_guard<std::mutex> lock(mutex_);
    return stopping_ || calledOff_.count(KeyOfFile(file)) != 0;
}

bool CloudFiles::TryLater(const StoredCloudFile& file, const UltraIMResult& why, int64_t bytesHere) {
    if (!IsWorthAnotherTry(why)) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    Tries& tries = tries_[KeyOfFile(file)];
    if (bytesHere > tries.bytes) tries.failures = 0;    // it got further: the pauses begin again
    tries.bytes = std::max(tries.bytes, bytesHere);
    if (file.state == CloudFileState::ToFetch && tries.failures + 1 >= kMostEmptyTries) return false;
    tries.notBeforeMs = NowMs() + (retryMs_ << std::min(tries.failures, kMostDoublings));
    ++tries.failures;
    return true;
}

void CloudFiles::ForgetTries(const StoredCloudFile& file) {
    std::lock_guard<std::mutex> lock(mutex_);
    tries_.erase(KeyOfFile(file));
}

std::string CloudFiles::SealedPath(const StoredCloudFile& file) const {
    const fs::path folder = UltraCanvas::PathFromUtf8(folder_);
    std::error_code ec;
    fs::create_directories(folder, ec);
    // Both names are checked (IsFileId, a user id): letters, digits and "-".
    return UltraCanvas::PathToUtf8(folder / UltraCanvas::PathFromUtf8(file.sender + "-" + file.fileId + ".sealed"));
}

// The sealed bytes are the storage's; what is shown is the file's own size.
UltraIMTransferWatch CloudFiles::WatchOf(const StoredCloudFile& file, int64_t fileBytes, bool upload) {
    UltraIMTransferWatch watch;
    watch.isStopped = [this, file]() { return IsStopped(file); };
    auto last = std::make_shared<int64_t>(-1);
    watch.onProgress = [this, file, fileBytes, upload, last](int64_t done, int64_t) {
        if (fileBytes <= 0 || file.sealedBytes <= 0 || !hooks_.onProgress) return;
        const int64_t percent = std::clamp<int64_t>(done * 100 / file.sealedBytes, 0, 100);
        if (percent <= *last) return;
        *last = percent;
        // (All of it is said once it is stored, or has opened.)
        if (percent < 100) hooks_.onProgress(file, fileBytes / 100 * percent, fileBytes, upload);
    };
    return watch;
}

// ============================================================================
// SENDING
// ============================================================================

bool CloudFiles::Add(const StoredCloudFile& file) {
    if (!store_.AddCloudFile(file)) return false;
    WakeUp();
    return true;
}

void CloudFiles::Send(StoredCloudFile file) {
    const std::string sealed = SealedPath(file);
    const auto giveUp = [&](const UltraIMResult& why) {
        RemoveOne(sealed);
        ForgetTries(file);
        // (Not when its message was deleted meanwhile: that says itself.)
        StoredCloudFile now;
        if (!store_.GetCloudFile(file.sender, file.fileId, now) || now.state != CloudFileState::ToStore) return;
        store_.RemoveCloudFile(file.sender, file.fileId);
        if (hooks_.onNotStored) hooks_.onNotStored(file, why);
    };
    UltraIMMessage message;
    if (!store_.FindMessage(file.conversationId, file.clientId, message)) {
        // The chat was deleted, and the message with it: nobody has heard of the file.
        RemoveOne(sealed);
        store_.RemoveCloudFile(file.sender, file.fileId);
        return;
    }
    const std::shared_ptr<IUltraIMFileStore> storage = UltraIM_GetFileStore();
    if (!storage || !storage->State().isReady)
        return giveUp(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated,
                                           "ChatCube is not signed in to an online storage"));
    const int64_t fileBytes = message.attachment.fileSizeBytes;

    // Sealed once, and kept until it is stored: a second try, also after a
    // restart, sends the same bytes.
    if (file.sealedBytes <= 0 || BytesOf(sealed) != file.sealedBytes) {
        if (!HasRoom(sealed, SealedFileSize(fileBytes))) return giveUp(NoRoom());
        UltraCryptSecureBuffer key;
        int64_t read = 0;
        const FileSealOutcome outcome =
            SealFile(message.attachment.localPath, sealed, key, read, [&](int64_t) { return !IsStopped(file); });
        if (outcome == FileSealOutcome::Stopped) return;
        if (outcome == FileSealOutcome::CannotWrite) return giveUp(NoRoom());
        if (outcome != FileSealOutcome::Done)
            return giveUp(UltraIMResult::Error(UltraIMResultCode::NotFound,
                                               "There is no file " + message.attachment.localPath));
        if (read != fileBytes)
            return giveUp(UltraIMResult::Error(UltraIMResultCode::InvalidState,
                                               "The file was changed while it was being sent"));
        file.key = Base64(std::vector<uint8_t>(key.Data(), key.Data() + key.GetSize()));
        file.sealedBytes = SealedFileSize(read);
        if (!store_.UpdateCloudFile(file, CloudFileState::ToStore)) return;
    }

    UltraIMStoredFile stored;
    const UltraIMResult put = storage->Put(sealed, file.fileId, WatchOf(file, fileBytes, true), stored);
    if (IsStopped(file)) return;
    if (!put || stored.share.empty()) {
        if (!put && TryLater(file, put, 0)) return;
        return giveUp(put ? UltraIMResult::Error(UltraIMResultCode::Unknown, "The storage did not say how to fetch it")
                          : put);
    }
    RemoveOne(sealed);
    ForgetTries(file);
    file.store = stored.store;
    file.share = stored.share;
    file.state = CloudFileState::ToSend;
    if (store_.UpdateCloudFile(file, CloudFileState::ToStore)) SendMessageOf(file);
}

// A step of its own in the record: should the program end between the file
// being stored and its message leaving, the message still leaves.
void CloudFiles::SendMessageOf(StoredCloudFile file) {
    const UltraIMResult left = hooks_.onStored ? hooks_.onStored(file) : UltraIMResult::Ok();
    // What only the message needed goes from here with it.
    file.draft.clear();
    if (!left) file.key.clear();
    file.state = left ? CloudFileState::Sent : CloudFileState::ToRemove;
    store_.UpdateCloudFile(file, CloudFileState::ToSend);
    if (!left && hooks_.onNotStored) hooks_.onNotStored(file, left);
}

void CloudFiles::RemoveFromStorage(const StoredCloudFile& file) {
    RemoveOne(SealedPath(file));
    const std::shared_ptr<IUltraIMFileStore> storage = UltraIM_GetFileStore();
    const UltraIMResult removed =
        storage ? storage->Remove(file.fileId)      // (also when it takes no new ones)
                : UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "There is no storage");
    if (IsStopped(file)) return;
    if (!removed && removed.code != UltraIMResultCode::NotFound) {
        // Whatever the storage says, the owner wants it gone: asked again.
        TryLater(file, UltraIMResult::Error(UltraIMResultCode::NetworkError, removed.message), 0);
        return;
    }
    ForgetTries(file);
    store_.RemoveCloudFile(file.sender, file.fileId);
}

// ============================================================================
// FETCHING
// ============================================================================

bool CloudFiles::Knows(const std::string& sender, const std::string& fileId) {
    StoredCloudFile file;
    return store_.GetCloudFile(sender, fileId, file);
}

bool CloudFiles::Fetch(const std::string& sender, const std::string& fileId) {
    StoredCloudFile file;
    if (!store_.GetCloudFile(sender, fileId, file)) return false;
    // (Sent, and asked for: it was fetched, but the program ended before the
    // message had it.)
    const CloudFileState was = file.state;
    if (was == CloudFileState::ThereForUs || was == CloudFileState::Sent) {
        if (file.key.empty()) return false;
        file.state = CloudFileState::ToFetch;
        store_.UpdateCloudFile(file, was);
    }
    ForgetTries(file);      // asked for by a person: now, not after a pause
    WakeUp();
    return true;
}

bool CloudFiles::WhereIs(const std::string& sender, const std::string& fileId, StoredCloudFile& out) {
    return store_.GetCloudFile(sender, fileId, out) && !out.key.empty() && !out.share.empty() &&
           (out.state == CloudFileState::Sent || out.state == CloudFileState::ThereForUs ||
            out.state == CloudFileState::ToFetch);
}

void CloudFiles::Take(StoredCloudFile file) {
    const std::string sealed = SealedPath(file);
    const auto giveUp = [&](const UltraIMResult& why) {
        ForgetTries(file);
        StoredCloudFile back = file;
        back.state = CloudFileState::ThereForUs;    // to be asked for again
        if (store_.UpdateCloudFile(back, CloudFileState::ToFetch) && hooks_.onNotFetched) hooks_.onNotFetched(back, why);
    };
    const std::string path = hooks_.placeFor ? hooks_.placeFor(file) : std::string();
    if (path.empty()) {
        RemoveOne(sealed);
        store_.RemoveCloudFile(file.sender, file.fileId);
        return;
    }
    const std::shared_ptr<IUltraIMFileStore> storage = UltraIM_GetFileStore();
    if (!storage)
        return giveUp(UltraIMResult::Error(UltraIMResultCode::Unsupported,
                                           "This ChatCube cannot fetch files from an online storage"));
    UltraIMMessage message;
    store_.FindMessage(file.conversationId, file.clientId, message);
    const int64_t fileBytes = message.attachment.fileSizeBytes;

    if (BytesOf(sealed) != file.sealedBytes) {
        const int64_t here = std::max<int64_t>(0, BytesOf(sealed));
        if (!HasRoom(sealed, file.sealedBytes - here + fileBytes)) return giveUp(NoRoom());
        const UltraIMResult fetched =
            storage->Fetch({file.store, file.share}, sealed, file.sealedBytes, WatchOf(file, fileBytes, false));
        if (IsStopped(file)) return;
        if (!fetched) {
            if (TryLater(file, fetched, BytesOf(sealed))) return;
            return giveUp(fetched);
        }
    }

    const std::vector<uint8_t> bytes = FromBase64(file.key);
    const UltraCryptSecureBuffer key(bytes.data(), bytes.size());
    int64_t opened = 0;
    const FileSealOutcome outcome =
        OpenSealedFile(sealed, path, key, opened, [&](int64_t) { return !IsStopped(file); });
    if (outcome == FileSealOutcome::Stopped) return;
    if (outcome == FileSealOutcome::CannotWrite) return giveUp(NoRoom());
    RemoveOne(sealed);
    if (outcome != FileSealOutcome::Done || opened != fileBytes) {
        RemoveOne(path);
        return giveUp(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                           "What the storage has is not the file as it was sent"));
    }
    ForgetTries(file);
    // Where it is stays in the record: another of the owner's devices may
    // want it, and one of the owner's own files can be deleted for everyone
    // from this device too.
    StoredCloudFile done = file;
    done.state = CloudFileState::Sent;
    if (!store_.UpdateCloudFile(done, CloudFileState::ToFetch)) {
        RemoveOne(path);        // deleted at the last moment
        return;
    }
    if (hooks_.onFetched) hooks_.onFetched(file, path);
}

// ============================================================================
// DELETED
// ============================================================================

void CloudFiles::MessageGone(const std::string& sender, const std::string& fileId, bool everywhere) {
    StoredCloudFile file;
    for (int tries = 0; tries < 8; ++tries) {
        if (!store_.GetCloudFile(sender, fileId, file) || file.state == CloudFileState::ToRemove) return;
        const CloudFileState was = file.state;
        // A file that was only on its way out goes too: nobody heard of it.
        const bool remove = everywhere || was == CloudFileState::ToStore || was == CloudFileState::ToSend;
        if (remove) {
            file.state = CloudFileState::ToRemove;
            file.key.clear();
            file.draft.clear();
            if (!store_.UpdateCloudFile(file, was)) continue;       // it came a step further just now
        } else {
            store_.RemoveCloudFile(sender, fileId);     // out of the record is out of the threads' hands
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const std::string key = KeyOfFile(file);
            tries_.erase(key);
            if (std::find(running_.begin(), running_.end(), key) != running_.end()) calledOff_.insert(key);
        }
        if (!remove) RemoveOne(SealedPath(file));
        WakeUp();
        return;
    }
}

} // namespace UltraIMDirect
