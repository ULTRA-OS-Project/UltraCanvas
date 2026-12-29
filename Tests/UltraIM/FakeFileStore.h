// Tests/UltraIM/FakeFileStore.h
// The storage for large files (IUltraIMFileStore) as a folder on this
// computer, everybody's at once, for the tests of ChatCube Direct; and the
// attachment of a message asked for as the window asks for it. Include it
// after DirectTestSupport.h.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "DirectTestSupport.h"

#include <memory>

inline constexpr int64_t kMiB = 1024 * 1024;

#if !defined(_WIN32)

// A folder, as everybody's storage; what it does wrong can be ordered.
class FakeStorage : public IUltraIMFileStore {
public:
    explicit FakeStorage(const fs::path& folder) : folder_(folder) { fs::create_directories(folder); }

    std::atomic<bool>    ready{true};                // its owner uses it
    std::atomic<bool>    signedIn{true};
    std::atomic<int64_t> largest{200 * kMiB};
    std::atomic<int>     puts{0}, fetches{0}, removes{0};
    std::atomic<int>     putFailures{0};            // of the network, before one gets through
    std::atomic<int>     fetchFailures{0};          // each after another 10 MiB
    std::atomic<bool>    hold{false};               // a transfer waits until this ends, or it is stopped
    std::atomic<bool>    held{false};               // one does
    std::atomic<int64_t> bytesOut{0};               // of all the fetches

    void Refuse(const UltraIMResult& with) {
        std::lock_guard<std::mutex> lock(mutex_);
        refusal_ = with;
    }

    UltraIMFileStoreState State() override { return {ready && signedIn, largest}; }

    UltraIMResult Put(const std::string& localPath, const std::string& name, const UltraIMTransferWatch& watch,
                      UltraIMStoredFile& stored) override {
        ++puts;
        const UltraIMResult refused = Refused();
        if (!refused) return refused;
        if (!Wait(watch)) return Stopped();
        if (putFailures > 0) {
            --putFailures;
            return UltraIMResult::Error(UltraIMResultCode::NetworkError, "the line broke");
        }
        const int64_t size = static_cast<int64_t>(fs::file_size(UltraCanvas::PathFromUtf8(localPath)));
        for (int i = 1; i <= 10; ++i) watch.onProgress(size / 10 * i, size);
        fs::copy_file(UltraCanvas::PathFromUtf8(localPath), folder_ / name, fs::copy_options::overwrite_existing);
        stored = {"folder", "word-for-" + name};
        return UltraIMResult::Ok();
    }

    UltraIMResult Fetch(const UltraIMStoredFile& stored, const std::string& localPath, int64_t expectedBytes,
                        const UltraIMTransferWatch& watch) override {
        ++fetches;
        const UltraIMResult refused = Refused();
        if (!refused) return refused;
        if (stored.store != "folder") return UltraIMResult::Error(UltraIMResultCode::Unsupported, "which storage?");
        const fs::path from = folder_ / stored.share.substr(9);
        if (!fs::exists(from)) return UltraIMResult::Error(UltraIMResultCode::NotFound, "it was deleted");
        std::ifstream in(from, std::ios::binary);
        const fs::path to = UltraCanvas::PathFromUtf8(localPath);
        std::error_code ec;
        int64_t here = fs::exists(to, ec) ? static_cast<int64_t>(fs::file_size(to)) : 0;
        in.seekg(here);
        std::ofstream out(to, std::ios::binary | std::ios::app);
        std::vector<char> buffer(static_cast<size_t>(kMiB));
        int64_t now = 0;
        while (here < expectedBytes) {
            if (now >= 20 * kMiB && !Wait(watch)) return Stopped();
            if (fetchFailures > 0 && now >= 10 * kMiB) {
                --fetchFailures;
                return UltraIMResult::Error(UltraIMResultCode::Timeout, "the line broke");
            }
            in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const int64_t got = in.gcount();
            if (got <= 0) break;
            out.write(buffer.data(), got);
            here += got;
            now += got;
            bytesOut += got;
            watch.onProgress(here, expectedBytes);
        }
        return UltraIMResult::Ok();
    }

    UltraIMResult Remove(const std::string& name) override {
        ++removes;
        if (!signedIn) return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "sign in first");
        std::error_code ec;
        fs::remove(folder_ / name, ec);
        return UltraIMResult::Ok();
    }

    std::vector<fs::path> Files() const {
        std::vector<fs::path> out;
        for (const auto& entry : fs::directory_iterator(folder_)) out.push_back(entry.path());
        return out;
    }

private:
    UltraIMResult Refused() {
        std::lock_guard<std::mutex> lock(mutex_);
        return refusal_;
    }
    static UltraIMResult Stopped() { return UltraIMResult::Error(UltraIMResultCode::InvalidState, "stopped"); }
    bool Wait(const UltraIMTransferWatch& watch) {
        while (hold) {
            held = true;
            if (watch.isStopped()) {
                held = false;
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        held = false;
        return true;
    }

    fs::path      folder_;
    std::mutex    mutex_;
    UltraIMResult refusal_ = UltraIMResult::Ok();
};

// How it ended, and the attachment as it is then.
inline UltraIMResult Open(Person& p, const std::string& chat, const std::string& id, UltraIMAttachment& out,
                          int seconds = 30) {
    // Kept by the callback too: an answer after this gave up still has its place.
    struct Answer {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        UltraIMResult result = UltraIMResult::Error(UltraIMResultCode::Timeout, "nobody answered");
        UltraIMAttachment attachment;
    };
    const auto answer = std::make_shared<Answer>();
    p.provider->DownloadAttachment(chat, id, [answer](const UltraIMResult& r, const UltraIMAttachment& a) {
        std::lock_guard<std::mutex> lock(answer->mutex);
        answer->result = r;
        answer->attachment = a;
        answer->done = true;
        answer->cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(answer->mutex);
    if (answer->cv.wait_for(lock, std::chrono::seconds(seconds), [&]() { return answer->done; }))
        out = answer->attachment;
    return answer->result;
}

#endif
