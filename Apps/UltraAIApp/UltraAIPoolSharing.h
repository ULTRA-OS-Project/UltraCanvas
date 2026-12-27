// Apps/UltraAIApp/UltraAIPoolSharing.h
// This computer's part in an Ultra AI Pool (UltraAIPool.h), for the whole
// application: which pool it joined, what it offers, when it may answer, and
// the worker that does. The settings pages (UltraAIPoolPages.h) show and
// change it; sharing goes on when the settings window is closed, and starts
// again with UltraAI when it was on.
//
// Kept in pool.json beside endpoints.json; what the AI services gave today
// in pool-usage.json; the donor's token in UltraVault, never in a file.
//
// Everything here is the UI thread's. Reading the models and stopping a
// worker happen on a thread of their own.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include "UltraAIEndpoints.h"
#include "UltraAIPool.h"

#include "UltraCanvasTimer.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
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
};

// Something this computer could offer: an installed chat model, or an
// endpoint of the Accounts page that serves chat.
struct PoolSource {
    std::string        id;              // "local:<model id>", "endpoint:<endpoint id>"
    std::string        title;           // for the user
    UltraAI::PoolOffer offer;
};

class UltraAIPoolSharing {
public:
    static UltraAIPoolSharing& Instance();

    PoolSettings settings;
    bool Load();
    bool Save() const;

    // Why an offer rests; PoolShareStatus::detail is one of these while the
    // worker rests.
    static constexpr const char* kInUse      = "in-use";
    static constexpr const char* kOnBattery  = "on-battery";
    static constexpr const char* kCannotTell = "cannot-tell";   // no idle time on this system

    // What could be offered. The models are read off the UI thread; `done`
    // is called on it.
    void ListSources(std::function<void(std::vector<PoolSource>)> done);

    bool Joined() const { return !settings.donorName.empty(); }
    // The token of the pool joined; "" when there is none.
    std::string Token() const;
    // After PoolClient::Join: false when the token could not be stored.
    bool SetJoined(const std::string& donorName, const std::string& token);
    // Stops, and forgets the pool's token (PoolClient::Leave is the caller's).
    void SetLeft();

    void Start();
    void Stop();
    // The limits and offers changed: a running worker takes them over.
    void SettingsChanged(bool offersToo);
    // At the start of the application: on, when it was on.
    void Resume();
    // At its end: leaves the pool and waits for that, a few seconds at most.
    void Shutdown();

    bool Sharing() const { return settings.sharing; }
    const UltraAI::PoolShareStatus& GetStatus() const { return status_; }

    // The status changed. One listener per id; removed with an empty one.
    void Listen(int id, std::function<void()> changed);

private:
    UltraAIPoolSharing() = default;

    // What the worker's thread reads and the UI thread's timer writes.
    struct Conditions {
        std::atomic<bool> onlyWhenAway{true};
        std::atomic<bool> onlyOnMains{true};
        std::atomic<bool> away{false};
        std::atomic<bool> canTell{true};
        std::atomic<bool> onBattery{false};
    };

    std::vector<PoolSource> EndpointSources() const;
    void Begin();
    void End();
    void Observe();
    void Changed();

    std::shared_ptr<Conditions>         conditions_ = std::make_shared<Conditions>();
    std::shared_ptr<UltraAI::PoolShare> share_;
    UltraAI::PoolShareStatus            status_;
    std::thread                         turn_;          // the last start or stop, each waits for the one before
    int                                 generation_ = 0;
    UltraCanvas::TimerId                timer_ = UltraCanvas::InvalidTimerId;
    std::map<int, std::function<void()>> listeners_;
};

} // namespace UltraAIApp
