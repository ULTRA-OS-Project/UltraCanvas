// Apps/UltraAIApp/UltraAIPoolSharing.h
// This computer's part in an Ultra AI Pool (UltraAIPool.h), for the whole
// application: which pool it joined, what it offers, when it may answer, and
// who shares it. The settings pages (UltraAIPoolPages.h) show and change it;
// sharing goes on when the settings window is closed, and starts again with
// UltraAI when it was on.
//
// Who shares: this program, while it is open - or, when the user chose to
// share also while UltraAI is closed, the program without a window
// (UltraAIPoolBackground.h). That one then shares all the time, and this
// one starts it, follows its status and starts it again when it died.
//
// Everything here is the UI thread's. Reading the models and stopping a
// worker happen on a thread of their own.
// Version: 0.2.0 - in the background; the settings and the worker are in UltraAIPoolWorker
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAIPool.h"
#include "UltraAIPoolWorker.h"

#include "UltraCanvasTimer.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace UltraAIApp {

class UltraAIPoolSharing {
public:
    static UltraAIPoolSharing& Instance();

    PoolSettings settings;
    bool Load() { return settings.Load(); }
    bool Save() const { return settings.Save(); }

    // PoolShareStatus::detail, beside PoolWorker's words: the background
    // program does not start.
    static constexpr const char* kNoStart = "no-start";

    // What could be offered. The models are read off the UI thread; `done`
    // is called on it.
    void ListSources(std::function<void(std::vector<PoolSource>)> done);

    bool Joined() const { return settings.Joined(); }
    // The token of the pool joined; "" when there is none.
    std::string Token() const { return Joined() ? PoolToken() : std::string(); }
    // After PoolClient::Join: false when the token could not be stored.
    bool SetJoined(const std::string& donorName, const std::string& token);
    // Stops, and forgets the pool's token (PoolClient::Leave is the caller's).
    void SetLeft();

    void Start();
    void Stop();
    // The limits and offers changed: whoever shares takes them over.
    void SettingsChanged(bool offersToo);
    // At the start of the application: on, when it was on.
    void Resume();
    // At its end: leaves the pool and waits for that, a few seconds at most.
    // What shares in the background goes on.
    void Shutdown();

    // Sharing also while UltraAI is closed.
    bool CanShareInBackground() const;
    bool SharesInBackground() const { return background_; }
    // The startup list may have been changed elsewhere: read again.
    void LookAtStartup();
    bool SetShareInBackground(bool on, std::string& error);

    bool Sharing() const { return settings.sharing; }
    const UltraAI::PoolShareStatus& GetStatus() const { return status_; }

    // The status changed. The number takes the listener off again - its own
    // only: a settings window opened anew listens before the one closed is
    // gone.
    int  Listen(std::function<void()> changed);
    void Unlisten(int id);

private:
    UltraAIPoolSharing() = default;

    void Begin();
    void End();
    void Follow();          // the background program
    void SetStatus(const UltraAI::PoolShareStatus& status);
    void Changed();

    bool                                background_ = false;
    std::shared_ptr<PoolWorker>         worker_;
    UltraAI::PoolShareStatus            status_;
    std::thread                         turn_;          // the last start or stop, each waits for the one before
    int                                 generation_ = 0;
    UltraCanvas::TimerId                timer_ = UltraCanvas::InvalidTimerId;
    std::map<int, std::function<void()>> listeners_;
    int                                 lastListener_ = 0;

    int                                   starts_ = 0;  // of the background program, without success
    std::chrono::steady_clock::time_point started_{};
};

} // namespace UltraAIApp
