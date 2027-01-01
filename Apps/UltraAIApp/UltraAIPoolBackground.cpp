// Apps/UltraAIApp/UltraAIPoolBackground.cpp
// See the header.
// Version: 0.1.1 - a changed draft setting of an endpoint makes a new worker
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIPoolBackground.h"

#include "UltraAIAppSettings.h"
#include "UltraAIEndpoints.h"
#include "UltraAIPoolWorker.h"

#include "UltraCanvasLaunchAtLogin.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"           // LaunchDetachedProcess

#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
#include "UltraAILocalRuntime.h"
#endif

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <random>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#ifndef ULTRAAI_APP_VERSION
#error "ULTRAAI_APP_VERSION is not defined: build through CMake, which reads it from Docs/UltraAI/CHANGELOG.md"
#endif

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

constexpr const char* kStatusFile = "pool-status.json";
constexpr const char* kNewestFile = "pool-background";     // the newest copy's own word

LaunchAtLoginEntry StartupEntry() {
    LaunchAtLoginEntry entry;
    entry.id          = "org.ultraos.UltraAI.pool";
    entry.displayName = "Ultra AI Pool";
    entry.comment     = "Shares this computer's AI with universities and schools";
    entry.iconName    = "UltraAI";
    entry.arguments   = {kPoolBackgroundOption};
    entry.background  = true;
    return entry;
}

std::string ReadAll(const std::string& file) {
    std::ifstream in(PathFromUtf8(file), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// ----- The status, from one program to the other -----

const std::array<std::pair<PoolShareStatus::State, const char*>, 6> kStates = {{
    {PoolShareStatus::State::Stopped, "stopped"},       {PoolShareStatus::State::Resting, "resting"},
    {PoolShareStatus::State::Connecting, "connecting"}, {PoolShareStatus::State::Waiting, "waiting"},
    {PoolShareStatus::State::Answering, "answering"},   {PoolShareStatus::State::Trouble, "trouble"},
}};

std::string ToText(const PoolShareStatus& s) {
    const char* state = "";
    for (const auto& [value, name] : kStates) {
        if (value == s.state) state = name;
    }
    const json j = {{"version", ULTRAAI_APP_VERSION}, {"state", state}, {"detail", s.detail}, {"own_use", s.ownUse},
                    {"limit_reached", s.limitReached}, {"final", s.final}, {"pending", s.pending}, {"model", s.model},
                    {"answers", s.answers}, {"tokens", s.tokens}, {"last_failure", s.lastFailure}};
    return j.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

template <typename T>
T Field(const json& j, const char* key) {
    const auto it = j.find(key);
    if (it == j.end()) return T{};
    if constexpr (std::is_same_v<T, std::string>) return it->is_string() ? it->get<T>() : T{};
    else if constexpr (std::is_same_v<T, bool>)   return it->is_boolean() && it->get<bool>();
    else                                          return it->is_number_integer() ? it->get<T>() : T{};
}

// ----- The program -----

volatile std::sig_atomic_t endAsked = 0;
extern "C" void OnEndSignal(int) { endAsked = 1; }

// Whether the user has signed out of the session this was started in. A
// desktop ends the programs it started itself; one started by UltraAI would
// stay, and could no longer tell whether anybody is at the computer.
class Session {
public:
    Session() {
#if defined(__linux__) && !defined(__ANDROID__)
        const char* id = std::getenv("XDG_SESSION_ID");
        if (!id || !*id || std::string(id).find('/') != std::string::npos) return;
        file_ = std::string("/run/systemd/sessions/") + id;
        if (ReadAll(file_).empty()) file_.clear();          // no logind here: it cannot be told
#endif
    }
    bool Ended() const {
        if (file_.empty()) return false;
        const std::string says = ReadAll(file_);
        return says.empty() || says.find("STATE=closing") != std::string::npos;
    }

private:
    std::string file_;
};

// Whether a file is another one than at the last look.
class Watched {
public:
    explicit Watched(std::string file) : file_(std::move(file)) {}
    bool Changed() {
        std::error_code ec;
        const fs::path path = PathFromUtf8(file_);
        const auto when = fs::last_write_time(path, ec);
        const auto size = ec ? 0 : fs::file_size(path, ec);
        const bool changed = when != when_ || size != size_;
        when_ = when;
        size_ = size;
        return changed;
    }

private:
    std::string        file_;
    fs::file_time_type when_{};
    std::uintmax_t     size_ = 0;
};

// How far the endpoint's Ollama server drafts ahead, "" when it is not set.
json DraftOf(const PoolSource& e) {
    const auto& options = e.offer.provider.providerOptions;
    const auto it = options.find("draft_num_predict");
    const int64_t* value = it != options.end() ? std::get_if<int64_t>(&it->second) : nullptr;
    return value ? json(*value) : json("");
}

// What the worker was made of: another worker is needed when it changes. The
// key of an AI service is read when it is asked, so it is not in here.
std::string MadeOf(const PoolSettings& s, const std::string& token, const std::vector<PoolSource>& endpoints) {
    json j = {s.address, s.computerId, token, s.offered};
    for (const PoolSource& e : endpoints) {
        if (std::find(s.offered.begin(), s.offered.end(), e.id) == s.offered.end()) continue;
        j.push_back({e.id, e.offer.provider.providerId, e.offer.provider.baseUrl, e.offer.provider.defaultModel,
                     DraftOf(e), e.offer.termsConfirmed, e.offer.dailyTokens, UltraAIAppSettings::Instance().colibriAutostart});
    }
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

class Background {
public:
    int Run() {
        std::signal(SIGINT, OnEndSignal);
        std::signal(SIGTERM, OnEndSignal);
#ifdef SIGHUP
        std::signal(SIGHUP, OnEndSignal);
#endif
        if (const char* why = Unwanted()) return Refuse(why);
        // From here on an older copy knows that it is one.
        std::random_device random;
        for (int i = 0; i < 4; ++i) word_ += std::to_string(random()) + ".";
        if (!WritePoolFile(kNewestFile, word_)) return Refuse("its settings folder cannot be written");
        while (lock_.Acquire(PoolFile(kPoolShareLock)) == InstanceLockResult::HeldElsewhere) {
            if (Ends()) return EXIT_SUCCESS;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        OpenCredentials();
        (void)vault_.Changed();
        Follow(true);

        using Clock = std::chrono::steady_clock;
        auto looked = Clock::now(), observed = looked, swept = looked;
        while (!Ends()) {
            Tell();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            const auto now = Clock::now();
            if (now - looked >= std::chrono::milliseconds(1500)) {
                looked = now;
                if (settingsFile_.Changed() && !settings_.Load()) settingsFile_ = Watched(PoolFile("pool.json"));   // read again
                if (Unwanted()) break;
                Follow(false);
            }
            if (worker_ && now - observed >= std::chrono::milliseconds(PoolWorker::kObserveMs)) {
                observed = now;
                worker_->Observe();
            }
            if (now - swept >= std::chrono::minutes(1)) {
                swept = now;
#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
                LocalRuntime::Instance().StopIdle();    // what nobody used for a while, the owner's too
#endif
            }
        }
        worker_.reset();                                // leaves the pool
        std::error_code ec;
        if (ReadAll(PoolFile(kNewestFile)) == word_) fs::remove(PathFromUtf8(PoolFile(kStatusFile)), ec);
        return EXIT_SUCCESS;
    }

private:
    static int Refuse(const char* why) {
        std::cerr << "UltraAI " << kPoolBackgroundOption << ": " << why << "\n";
        return EXIT_FAILURE;
    }
    // Why it has nothing to do; null when it does.
    const char* Unwanted() {
        if (!loaded_) {
            (void)settingsFile_.Changed();
            settings_.Load();
            loaded_ = true;
        }
        if (!settings_.Joined()) return "this computer has not joined an Ultra AI Pool";
        if (!settings_.sharing) return "sharing is switched off";
        if (!PoolBackgroundOn()) return "sharing while UltraAI is closed is switched off";
        // Not at the first look: an update may just be replacing it.
        missing_ = ProgramIsThere() ? 0 : missing_ + 1;
        if (missing_ >= 5) return "UltraAI was removed";
        return nullptr;
    }
    // The file this was started from. Without it UltraAI is no longer
    // installed, whatever still runs of it.
    static bool ProgramIsThere() {
        const std::vector<std::string> argv = LaunchAtLoginArguments(StartupEntry());
        if (argv.size() < 2) return true;               // it cannot be told
        std::error_code ec;
        return fs::exists(PathFromUtf8(argv[argv.size() - 2]), ec) || ec;       // the last one is the option
    }
    bool Ends() const {
        return endAsked || session_.Ended() || ReadAll(PoolFile(kNewestFile)) != word_;
    }

    // The worker as the files say. A new one takes over from the old one.
    void Follow(bool first) {
        const bool keys = vault_.Changed();
        const bool ends = endpoints_.Changed();
        const bool app  = appFile_.Changed();
        if (keys && !first) {
            worker_.reset();            // it would ask an AI service without its key
            ReopenCredentials();
        }
        if ((ends || first) && !EndpointStore::Instance().Load()) {
            endpoints_ = Watched(EndpointStore::ConfigPath());      // being written: read again
            if (!first) return;
        }
        if (app || first) {
            UltraAIAppSettings::Instance().Load();
            UltraAIAppSettings::Instance().Apply();
        }
        std::vector<PoolSource> sources = PoolEndpointSources(settings_);
        const std::string token = PoolToken();
        const std::string of = MadeOf(settings_, token, sources);
        if (worker_ && of == madeOf_) {
            worker_->SetLimits(settings_.onlyWhenAway, settings_.onlyOnMains);
            return;
        }
        worker_.reset();
        madeOf_ = of;
        {
            std::lock_guard<std::mutex> own(mutex_);
            status_ = PoolShareStatus{};
            status_.state = PoolShareStatus::State::Connecting;
            told_ = false;
        }
        worker_ = std::make_unique<PoolWorker>(settings_, token, std::move(sources), [this](const PoolShareStatus& status) {
            std::lock_guard<std::mutex> own(mutex_);
            status_ = status;
            told_   = false;
        });
        worker_->Observe();
        Tell();
        worker_->Start(&lock_);
    }

    void Tell() {
        std::string text;
        {
            std::lock_guard<std::mutex> own(mutex_);
            if (told_) return;
            told_ = true;
            text  = ToText(status_);
        }
        if (WritePoolFile(kStatusFile, text)) return;
        std::lock_guard<std::mutex> own(mutex_);
        told_ = false;
    }

    Session         session_;
    std::string     word_;
    InstanceLock    lock_;
    bool            loaded_ = false;
    int             missing_ = 0;
    PoolSettings    settings_;
    Watched         settingsFile_{PoolFile("pool.json")};
    Watched         endpoints_{EndpointStore::ConfigPath()};
    Watched         appFile_{UltraAIAppSettings::ConfigPath()};
    Watched         vault_{PoolFile("credentials.vault")};
    std::string     madeOf_;
    std::mutex      mutex_;             // the two below
    PoolShareStatus status_;
    bool            told_ = false;
    std::unique_ptr<PoolWorker> worker_;        // last: its thread reports to the ones above
};

} // namespace

int RunPoolBackground() { return Background().Run(); }

bool PoolBackgroundAvailable() { return InstanceLockAvailable() && LaunchAtLoginAvailable(StartupEntry()); }

bool PoolBackgroundOn() { return PoolBackgroundAvailable() && IsLaunchAtLoginEnabled(StartupEntry().id); }

bool SetPoolBackground(bool on, std::string& error) { return SetLaunchAtLogin(StartupEntry(), on, error); }

bool StartPoolBackground(std::string& error) {
    return LaunchDetachedProcess(LaunchAtLoginArguments(StartupEntry()), "", error);
}

bool PoolIsBeingShared() {
    InstanceLock probe;
    return probe.Acquire(PoolFile(kPoolShareLock)) == InstanceLockResult::HeldElsewhere;
}

bool ReadPoolBackgroundStatus(PoolBackgroundStatus& out) {
    const json j = json::parse(ReadAll(PoolFile(kStatusFile)), nullptr, false);
    if (!j.is_object()) return false;
    PoolShareStatus s;
    const std::string state = Field<std::string>(j, "state");
    for (const auto& [value, name] : kStates) {
        if (state == name) s.state = value;
    }
    s.detail       = Field<std::string>(j, "detail");
    s.ownUse       = Field<bool>(j, "own_use");
    s.limitReached = Field<bool>(j, "limit_reached");
    s.final        = Field<bool>(j, "final");
    s.pending      = Field<bool>(j, "pending");
    s.model        = Field<std::string>(j, "model");
    s.answers      = Field<int64_t>(j, "answers");
    s.tokens       = Field<int64_t>(j, "tokens");
    s.lastFailure  = Field<std::string>(j, "last_failure");
    out.status  = std::move(s);
    out.version = Field<std::string>(j, "version");
    return true;
}

} // namespace UltraAIApp
