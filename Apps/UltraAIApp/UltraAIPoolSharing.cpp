// Apps/UltraAIApp/UltraAIPoolSharing.cpp
// See the header.
// Version: 0.2.0 - in the background; the settings and the worker are in UltraAIPoolWorker
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIPoolSharing.h"

#include "UltraAIPoolBackground.h"

#include "UltraCanvasApplication.h"

#include <iostream>
#include <random>
#include <utility>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using Clock = std::chrono::steady_clock;

namespace {

constexpr int kFollowMs = 1000;
// A start of the background program that has shown nothing after this has
// failed. A cold disk takes its time.
constexpr auto kStartTime = std::chrono::seconds(20);
constexpr int  kMostStarts = 3;

void OnUiThread(std::function<void()> fn) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app) app->PostToUIThread(std::move(fn));
}

std::string NewComputerId() {
    std::random_device random;
    std::string id;
    for (int i = 0; i < 32; ++i) id += "0123456789abcdef"[random() % 16];
    return id;
}

bool Same(const PoolShareStatus& a, const PoolShareStatus& b) {
    return a.state == b.state && a.detail == b.detail && a.ownUse == b.ownUse && a.limitReached == b.limitReached &&
           a.final == b.final && a.pending == b.pending && a.model == b.model && a.answers == b.answers &&
           a.tokens == b.tokens && a.lastFailure == b.lastFailure;
}

} // namespace

UltraAIPoolSharing& UltraAIPoolSharing::Instance() {
    static UltraAIPoolSharing instance;
    return instance;
}

bool UltraAIPoolSharing::SetJoined(const std::string& donorName, const std::string& token) {
    if (!SetPoolToken(token)) return false;
    settings.donorName = donorName;
    if (settings.computerId.empty()) settings.computerId = NewComputerId();
    return Save();
}

void UltraAIPoolSharing::SetLeft() {
    Stop();
    ForgetPoolToken();
    settings.donorName.clear();
    settings.computerId.clear();        // the next pool, or the next donor, does not know this computer
    settings.backgroundAsked = false;
    Save();
    std::string error;
    if (background_ && !SetShareInBackground(false, error)) std::cerr << "Ultra AI Pool: " << error << "\n";
    Changed();
}

void UltraAIPoolSharing::ListSources(std::function<void(std::vector<PoolSource>)> done) {
    std::thread([endpoints = PoolEndpointSources(settings), done = std::move(done)]() mutable {
        std::vector<PoolSource> all = PoolModelSources();
        for (PoolSource& s : endpoints) all.push_back(std::move(s));
        OnUiThread([all = std::move(all), done = std::move(done)] { done(all); });
    }).detach();
}

int UltraAIPoolSharing::Listen(std::function<void()> changed) {
    listeners_[++lastListener_] = std::move(changed);
    return lastListener_;
}

void UltraAIPoolSharing::Unlisten(int id) { listeners_.erase(id); }

void UltraAIPoolSharing::Changed() {
    const auto copy = listeners_;       // a listener may take itself off
    for (const auto& [id, fn] : copy) fn();
}

void UltraAIPoolSharing::SetStatus(const PoolShareStatus& status) {
    if (Same(status_, status)) return;
    status_ = status;
    Changed();
}

// ===== WHO SHARES =====

void UltraAIPoolSharing::Begin() {
    End();
    if (!Joined()) return;
    status_.state = PoolShareStatus::State::Connecting;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (background_) {
        starts_  = 0;
        started_ = {};
        if (app) timer_ = app->StartTimer(kFollowMs, true, [this](TimerId) { Follow(); });
        Follow();
        Changed();
        return;
    }
    const int generation = generation_;
    worker_ = std::make_shared<PoolWorker>(settings, Token(), PoolEndpointSources(settings),
                                           [this, generation](const PoolShareStatus& status) {
        OnUiThread([this, generation, status] {
            if (generation == generation_) SetStatus(status);
        });
    });
    worker_->Observe();
    if (app) timer_ = app->StartTimer(PoolWorker::kObserveMs, true, [this](TimerId) { if (worker_) worker_->Observe(); });
    turn_ = std::thread([worker = worker_, before = std::move(turn_)]() mutable {
        if (before.joinable()) before.join();
        worker->Start();
    });
    Changed();
}

void UltraAIPoolSharing::End() {
    ++generation_;
    if (timer_ != InvalidTimerId) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(timer_);
        timer_ = InvalidTimerId;
    }
    status_ = PoolShareStatus{};
    if (!worker_) return;
    worker_->Stop();
    // It says goodbye to the pool; nobody here waits for that.
    turn_ = std::thread([worker = std::move(worker_), before = std::move(turn_)]() mutable {
        if (before.joinable()) before.join();
        worker.reset();
    });
}

void UltraAIPoolSharing::Follow() {
    const auto now = Clock::now();
    PoolBackgroundStatus says;
    const bool runs = PoolIsBeingShared();
    const bool said = runs && ReadPoolBackgroundStatus(says);
    if (said && says.version == ULTRAAI_APP_VERSION) {
        starts_ = 0;
        SetStatus(says.status);
        return;
    }
    // Nobody shares, or an older UltraAI does: started, and a new one takes
    // over by itself. One that has just been started is given its time.
    if (started_ != Clock::time_point{} && now - started_ < kStartTime) return;
    if (starts_ >= kMostStarts) {
        PoolShareStatus status;
        status.state  = PoolShareStatus::State::Trouble;
        status.detail = kNoStart;
        status.final  = true;
        SetStatus(status);
        return;
    }
    ++starts_;
    started_ = now;
    std::string error;
    if (!StartPoolBackground(error)) std::cerr << "Ultra AI Pool: " << error << "\n";
}

bool UltraAIPoolSharing::CanShareInBackground() const { return PoolBackgroundAvailable(); }

void UltraAIPoolSharing::LookAtStartup() {
    const bool on = PoolBackgroundOn();
    if (on == background_) return;
    background_ = on;
    if (settings.sharing) Begin();
    else Changed();
}

bool UltraAIPoolSharing::SetShareInBackground(bool on, std::string& error) {
    if (!SetPoolBackground(on, error)) return false;
    background_ = on;
    // The one that shared ends - this program's worker now, the background
    // program when it sees the startup list - and the other one waits for it.
    if (settings.sharing) Begin();
    else Changed();
    return true;
}

void UltraAIPoolSharing::Start() {
    settings.sharing = true;
    Save();
    Begin();
}

void UltraAIPoolSharing::Stop() {
    settings.sharing = false;
    Save();
    End();
    Changed();
}

void UltraAIPoolSharing::SettingsChanged(bool offersToo) {
    Save();
    if (background_ || !settings.sharing) return;       // the background program reads what was saved
    if (offersToo) Begin();
    else if (worker_) worker_->SetLimits(settings.onlyWhenAway, settings.onlyOnMains);
}

void UltraAIPoolSharing::Resume() {
    background_ = PoolBackgroundOn();
    // Written again: an update may have moved the program.
    std::string error;
    if (background_ && !SetPoolBackground(true, error)) std::cerr << "Ultra AI Pool: " << error << "\n";
    if (settings.sharing) Begin();
}

void UltraAIPoolSharing::Shutdown() {
    listeners_.clear();
    End();
    if (turn_.joinable()) turn_.join();
}

} // namespace UltraAIApp
