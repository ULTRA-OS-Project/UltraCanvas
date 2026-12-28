// Apps/UltraAIApp/UltraAIPoolWorker.h
// Sharing this computer with an Ultra AI Pool (UltraAIPool.h), without a
// window: what is kept about it, what this computer could offer, and the
// worker with its conditions - nobody at the computer, plugged in. Two use
// it: the application while it is open (UltraAIPoolSharing.h), and the
// program without a window that shares while UltraAI is closed
// (UltraAIPoolBackground.h).
//
// Kept in pool.json beside endpoints.json; what the AI services gave today
// in pool-usage.json; the donor's token in UltraVault, never in a file.
// Version: 0.1.0 - taken out of UltraAIPoolSharing
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAIEndpoints.h"
#include "UltraAIPool.h"

#include "UltraCanvasInstanceLock.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraAIApp {

struct PoolSettings {
    std::string address;                // "https://pool.example.org"; "" = none yet
    std::string computerId;             // random, the same on every start
    std::string donorName;              // as joined; "" = not joined
    bool        onMap = true;
    bool        hasPosition = false;
    double      latitude = 0.0;
    double      longitude = 0.0;

    std::vector<std::string> offered;   // PoolSource ids
    bool        termsConfirmed = false; // the AI services offered may be used for others
    int64_t     dailyTokens = 200000;   // the most one AI service gives a day
    bool        onlyWhenAway = true;
    bool        onlyOnMains = true;
    bool        sharing = false;        // on: starts again with UltraAI
    bool        backgroundAsked = false;// whether to share while UltraAI is closed

    bool Joined() const { return !donorName.empty(); }
    // pool.json. Load: false when it is there and cannot be read (being
    // written, damaged); the settings are then as they were. A missing file
    // is fine.
    bool Load();
    bool Save() const;
};

// Something this computer could offer: an installed chat model, or an
// endpoint of the Accounts page that serves chat.
struct PoolSource {
    std::string        id;              // "local:<model id>", "endpoint:<endpoint id>"
    std::string        title;           // for the user
    UltraAI::PoolOffer offer;
};

// The chat models installed here. Reads the runtime's folders: not on the UI
// thread.
std::vector<PoolSource> PoolModelSources();
// The endpoints of EndpointStore, on the thread that owns that.
std::vector<PoolSource> PoolEndpointSources(const PoolSettings& settings);

// The credential store, opened for this program: ULTRAVAULT_FILE and
// ULTRAVAULT_PASSPHRASE when both are set, else the application's own file.
// False: it could not be opened, and nothing is remembered past the end.
bool OpenCredentials();
// The same again, after another program changed it.
bool ReopenCredentials();

// The donor's token.
std::string PoolToken();
bool SetPoolToken(const std::string& token);
void ForgetPoolToken();

// A file of UltraAI's in its settings folder, UTF-8.
std::string PoolFile(const char* name);
// Replaces it whole: UltraAI and its background program read what the other
// writes at any moment, and see the old text or the new.
bool WritePoolFile(const char* name, const std::string& text);
// Held by whoever shares this computer, so that only one does.
inline constexpr const char* kPoolShareLock = "pool-share.lock";

class PoolWorker {
public:
    // Why an offer rests; PoolShareStatus::detail is one of these while the
    // worker rests - or, in Trouble, the last.
    static constexpr const char* kInUse      = "in-use";
    static constexpr const char* kOnBattery  = "on-battery";
    static constexpr const char* kCannotTell = "cannot-tell";       // no idle time on this system
    static constexpr const char* kElsewhere  = "elsewhere";         // another program shares this computer

    using OnStatus = std::function<void(const UltraAI::PoolShareStatus&)>;

    // `onStatus` is called on a thread of the worker's.
    PoolWorker(const PoolSettings& settings, std::string token, std::vector<PoolSource> endpoints, OnStatus onStatus);
    // Leaves the pool and waits for that, a few seconds at most.
    ~PoolWorker();
    PoolWorker(const PoolWorker&) = delete;
    PoolWorker& operator=(const PoolWorker&) = delete;

    // Reads the models, waits until nobody else shares this computer, and
    // starts. Takes as long as that does: not on the UI thread. `lock` is
    // the caller's when it holds it already.
    void Start(UltraCanvas::InstanceLock* lock = nullptr);
    // Returns at once, also out of Start().
    void Stop();

    void SetLimits(bool onlyWhenAway, bool onlyOnMains);
    // Looks whether somebody uses the computer and what it runs on. Every
    // few seconds, always on the same thread.
    void Observe();
    static constexpr int kObserveMs = 3000;

private:
    struct Conditions {
        std::atomic<bool> onlyWhenAway{true};
        std::atomic<bool> onlyOnMains{true};
        std::atomic<bool> away{false};
        std::atomic<bool> canTell{true};
        std::atomic<bool> onBattery{false};
    };
    std::shared_ptr<Conditions>         conditions_ = std::make_shared<Conditions>();
    UltraAI::PoolShareOptions           options_;
    std::vector<std::string>            offered_;
    std::vector<PoolSource>             endpoints_;
    std::atomic<bool>                   stopping_{false};
    UltraCanvas::InstanceLock           lock_;
    std::mutex                          mutex_;         // share_
    std::unique_ptr<UltraAI::PoolShare> share_;
};

} // namespace UltraAIApp
