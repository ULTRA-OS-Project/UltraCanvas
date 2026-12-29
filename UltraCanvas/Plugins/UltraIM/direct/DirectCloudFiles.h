// Plugins/UltraIM/direct/DirectCloudFiles.h
// ChatCube Direct - files too large for the relay, by way of an online storage
//
// Up to 64 MiB a file goes as sealed parts, as every message goes
// (DirectProvider.cpp). A larger one is sealed on the disk under a key of its
// own (DirectFileSeal.h), stored in the sender's online storage - the
// application's to have (IUltraIMFileStore) - and only then its message
// leaves, with the key and the word the storage gives the file out for. The
// receiver asks the storage for it when they want it, needs no account there,
// and has the file once every segment of it has opened.
//
//   the message    {"type": "text", "text": "holiday.mp4 (1.2 GB) ...", ...,
//                   "cloud_file": {what a "file" body has, "cloud":
//                     {"store", "share", "key", "alg", "size"}}}
//
// It is a text to a ChatCube from before 0.9.0, which shows it as one, with
// what to do about it: a body of a kind it does not know it would drop
// without a word, and the sender would read "delivered".
//
// What the storage has is bytes under a name of chance: not the file's name,
// not its size to the byte, not whom it is for.
//
// CloudFiles does the work that takes long, on two threads of its own - one
// for what goes up, one for what comes down - and keeps where each file is in
// the record (StoredCloudFile), so a transfer goes on after a restart. What
// a network that does not answer stops is tried again, later each time; a
// storage that says no is not asked again.
//
// A file's key stays in the record - which is encrypted, and lies beside the
// file itself - for as long as its message does, so that a device of the
// owner's which gets the message with the history (DirectOwnHistory.cpp) can
// fetch the file too. With the message the key goes.
// Version: 0.2.0 - the key is kept with the message; WhereIs
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "DirectStore.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraIM/UltraIMTypes.h"

#include <array>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>

namespace UltraIMDirect {

// What an object of the storage may hold at most.
inline constexpr int64_t kMaxCloudFileBytes = 5LL * 1024 * 1024 * 1024;

// The "cloud" of a file body: out of a StoredCloudFile, and into one - false
// when it is not what this ChatCube can open (made otherwise, or not whole).
UltraCanvas::JSONValue CloudToJson(const StoredCloudFile& file);
bool CloudFromJson(const UltraCanvas::JSONValue& cloud, int64_t fileBytes, StoredCloudFile& file);

class CloudFiles {
public:
    // All called from the two threads.
    struct Hooks {
        // The file is stored: its message leaves now. A failure takes the
        // file out of the storage again.
        std::function<UltraIMResult(const StoredCloudFile& file)> onStored;
        std::function<void(const StoredCloudFile& file, const UltraIMResult& why)> onNotStored;
        // Where a file that comes in belongs ("": its message is gone).
        std::function<std::string(const StoredCloudFile& file)> placeFor;
        std::function<void(const StoredCloudFile& file, const std::string& path)> onFetched;
        std::function<void(const StoredCloudFile& file, const UltraIMResult& why)> onNotFetched;
        // At each percent; `done` and `total` of the file itself.
        std::function<void(const StoredCloudFile& file, int64_t done, int64_t total, bool upload)> onProgress;
    };

    explicit CloudFiles(Store& store) : store_(store) {}
    ~CloudFiles() { Stop(); }

    // Goes on with what the record has. `folder`: for the sealed files, made
    // when it is needed. `retryMs`: the first pause after a failure of the
    // network; each one more is twice as long, up to 128 times.
    void Start(const std::string& folder, Hooks hooks, int64_t retryMs);
    // Returns once nothing is under way any more; the record has where it was.
    void Stop();

    // A file of the owner's to send (state ToStore), and one that somebody
    // sent (ThereForUs). False: it is known already.
    bool Add(const StoredCloudFile& file);
    bool Knows(const std::string& sender, const std::string& fileId);
    // The owner wants it now. False: there is no such file, or it is not
    // known any more how to open it.
    bool Fetch(const std::string& sender, const std::string& fileId);
    // Where a file is stored, with its key, for another of the owner's
    // devices. False: not known, not stored yet, or on its way out.
    bool WhereIs(const std::string& sender, const std::string& fileId, StoredCloudFile& out);
    // Its message is gone from this device - and, with `everywhere`, from
    // everybody's: then the file goes from the storage.
    void MessageGone(const std::string& sender, const std::string& fileId, bool everywhere);

private:
    enum Way { Up = 0, Down = 1 };
    struct Tries {
        int     failures = 0;
        int64_t notBeforeMs = 0;
        int64_t bytes = 0;          // Down: how much was here when it last failed
    };

    void Run(Way way);
    bool Next(Way way, StoredCloudFile& out, int64_t& waitMs);
    void Send(StoredCloudFile file);
    void SendMessageOf(StoredCloudFile file);
    void Take(StoredCloudFile file);
    void RemoveFromStorage(const StoredCloudFile& file);
    void WakeUp();
    void RemoveStrays();
    // A failure worth another try later (false: it is not, or not again).
    bool TryLater(const StoredCloudFile& file, const UltraIMResult& why, int64_t bytesHere);
    void ForgetTries(const StoredCloudFile& file);
    bool IsStopped(const StoredCloudFile& file);
    std::string SealedPath(const StoredCloudFile& file) const;
    UltraIMTransferWatch WatchOf(const StoredCloudFile& file, int64_t fileBytes, bool upload);

    Store&       store_;
    std::string  folder_;
    Hooks        hooks_;
    int64_t      retryMs_ = 5000;
    std::array<std::thread, 2> threads_;
    std::mutex   mutex_;
    std::condition_variable wake_;
    bool         stopping_ = true;
    std::array<bool, 2> woken_{};
    std::array<std::string, 2> running_;        // the file each thread has in hand
    std::set<std::string> calledOff_;           // of those: its message was deleted
    std::map<std::string, Tries> tries_;
};

} // namespace UltraIMDirect
