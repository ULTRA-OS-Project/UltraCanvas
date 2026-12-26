// Apps/UltraAIApp/UltraAIPoolSharing.cpp
// See the header.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "UltraAIPoolSharing.h"

#include "UltraAIRouting.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSystemPower.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
#include "UltraAILocalRuntime.h"
#endif
#ifdef ULTRAAI_HAS_ULTRAVAULT
#include <UltraVault/UltraVault.h>
#endif

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <utility>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using nlohmann::json;

namespace {

constexpr const char* kTokenRef = "ai.endpoint.ultra-ai-pool.donor_token";
// Away: nothing touched for this long, and no film or presentation.
constexpr int kAwaySeconds = 300;
constexpr int kObserveMs   = 3000;
// A slow computer with a long question; the pool has its own limits.
constexpr int kAnswerTimeoutMs = 900000;

std::string ConfigFile(const char* name) {
#if defined(_WIN32)
    return EndpointStore::ConfigDir() + "\\" + name;
#else
    return EndpointStore::ConfigDir() + "/" + name;
#endif
}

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

// The name the pool and its users see. A model that is a file here is named
// by the file alone: its folder may carry the user's name.
std::string PublicName(std::string name) {
    const bool file = name.find('\\') != std::string::npos || name.rfind("/", 0) == 0 || name.rfind("~", 0) == 0 ||
                      name.rfind("file:", 0) == 0 || name.rfind("hf:", 0) == 0 ||
                      (name.size() > 5 && name.compare(name.size() - 5, 5, ".gguf") == 0);
    if (!file) return name;
    if (const size_t at = name.find_last_of("/\\:"); at != std::string::npos) name = name.substr(at + 1);
    if (const size_t dot = name.rfind(".gguf"); dot != std::string::npos) name = name.substr(0, dot);
    return name;
}

std::vector<PoolSource> LocalSources() {
    std::vector<PoolSource> out;
#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
    for (const LocalModelInfo& m : LocalRuntime::Instance().ListModels("textllm")) {
        if (!m.installed || m.fit == ModelFit::TooLarge) continue;
        PoolSource s;
        s.id    = "local:" + m.id;
        s.title = m.displayName.empty() ? m.id : m.displayName;
        s.offer.id    = s.id;
        s.offer.model = PublicName(m.id);
        s.offer.provider.providerId   = "local";
        s.offer.provider.defaultModel = m.id;
        s.offer.provider.timeoutMs    = kAnswerTimeoutMs;
        s.offer.contextWindow         = m.contextWindow;
        // The engine is started with a smaller window than the model could have.
        for (size_t i = 0; i + 1 < m.engineArgs.size(); ++i) {
            if (m.engineArgs[i] == "--ctx-size") s.offer.contextWindow = std::atoi(m.engineArgs[i + 1].c_str());
        }
        s.offer.runsOn = m.fit == ModelFit::Recommended ? "gpu" : "cpu";
        out.push_back(std::move(s));
    }
#endif
    return out;
}

PoolHardware ThisHardware() {
    PoolHardware out;
#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
    const HardwareProfile& h = LocalRuntime::Instance().Hardware();
    out.platform    = h.platform;
    out.memoryBytes = h.memoryBytes;
    for (const HardwareProfile::Gpu& gpu : h.gpus) {
        if (gpu.UsableMemoryBytes() < out.gpuMemoryBytes || gpu.UsableMemoryBytes() == 0) continue;
        out.gpu            = gpu.model;
        out.gpuMemoryBytes = gpu.UsableMemoryBytes();
    }
    if (!h.npus.empty()) out.npu = h.npus.front();
#endif
    return out;
}

} // namespace

UltraAIPoolSharing& UltraAIPoolSharing::Instance() {
    static UltraAIPoolSharing instance;
    return instance;
}

// ===== SETTINGS =====

bool UltraAIPoolSharing::Load() {
    std::ifstream in(PathFromUtf8(ConfigFile("pool.json")), std::ios::binary);
    if (!in) return true;
    const json j = json::parse(in, nullptr, false);
    if (!j.is_object()) return false;
    auto read = [&j](const char* key, auto& into) {
        using T = std::decay_t<decltype(into)>;
        const auto it = j.find(key);
        if (it == j.end()) return;
        if constexpr (std::is_same_v<T, std::string>) { if (it->is_string()) into = it->get<T>(); }
        else if constexpr (std::is_same_v<T, bool>)   { if (it->is_boolean()) into = it->get<T>(); }
        else                                          { if (it->is_number()) into = it->get<T>(); }
    };
    PoolSettings& s = settings;
    read("address", s.address);
    read("computer_id", s.computerId);
    read("donor", s.donorName);
    read("on_map", s.onMap);
    read("has_position", s.hasPosition);
    read("latitude", s.latitude);
    read("longitude", s.longitude);
    read("terms_confirmed", s.termsConfirmed);
    read("daily_tokens", s.dailyTokens);
    read("only_when_away", s.onlyWhenAway);
    read("only_on_mains", s.onlyOnMains);
    read("sharing", s.sharing);
    s.offered.clear();
    if (const auto it = j.find("offered"); it != j.end() && it->is_array()) {
        for (const json& id : *it) {
            if (id.is_string()) s.offered.push_back(id.get<std::string>());
        }
    }
    s.dailyTokens = std::max<int64_t>(1000, s.dailyTokens);
    return true;
}

bool UltraAIPoolSharing::Save() const {
    std::error_code ec;
    std::filesystem::create_directories(PathFromUtf8(EndpointStore::ConfigDir()), ec);
    const PoolSettings& s = settings;
    const json j = {{"address", s.address}, {"computer_id", s.computerId}, {"donor", s.donorName}, {"on_map", s.onMap},
                    {"has_position", s.hasPosition}, {"latitude", s.latitude}, {"longitude", s.longitude},
                    {"offered", s.offered}, {"terms_confirmed", s.termsConfirmed}, {"daily_tokens", s.dailyTokens},
                    {"only_when_away", s.onlyWhenAway}, {"only_on_mains", s.onlyOnMains}, {"sharing", s.sharing}};
    std::ofstream out(PathFromUtf8(ConfigFile("pool.json")), std::ios::binary | std::ios::trunc);
    out << j.dump(2, ' ', false, json::error_handler_t::replace) << "\n";
    return out.good();
}

std::string UltraAIPoolSharing::Token() const {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (!Joined()) return {};
    if (!UltraVault::IsAvailable()) UltraVault::Initialize();
    UltraVault::SecretValue value;
    if (UltraVault::Get(kTokenRef, value).IsOk()) return value.AsString();
#endif
    return {};
}

bool UltraAIPoolSharing::SetJoined(const std::string& donorName, const std::string& token) {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (!UltraVault::IsAvailable()) UltraVault::Initialize();
    if (!UltraVault::Put(kTokenRef, UltraVault::SecretValue::FromString(token)).IsOk()) return false;
    settings.donorName = donorName;
    if (settings.computerId.empty()) settings.computerId = NewComputerId();
    return Save();
#else
    (void)donorName;
    (void)token;
    return false;
#endif
}

void UltraAIPoolSharing::SetLeft() {
    Stop();
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (UltraVault::IsAvailable()) UltraVault::Delete(kTokenRef);
#endif
    settings.donorName.clear();
    settings.computerId.clear();        // the next pool, or the next donor, does not know this computer
    Save();
    Changed();
}

// ===== WHAT COULD BE OFFERED =====

std::vector<PoolSource> UltraAIPoolSharing::EndpointSources() const {
    std::vector<PoolSource> out;
    for (const Endpoint& e : EndpointStore::Instance().ForCapability(AICapability::Chat)) {
        if (e.providerId == "mock" || e.providerId == "local") continue;    // "local" is among the models
        const std::string address = PoolAddress(e.baseUrl);
        // The pool itself, used from here: its questions would go in a circle.
        if (!address.empty() && address == settings.address) continue;
        PoolSource s;
        s.id = "endpoint:" + e.id;
        s.offer.id       = s.id;
        s.offer.model    = PublicName(e.defaultModel.empty() ? e.name : e.defaultModel);
        s.offer.provider = ToTextLLMConfig(e);
        s.offer.provider.timeoutMs = kAnswerTimeoutMs;
        // A server this computer runs itself (Ollama, vLLM) is its own
        // hardware; PoolAddress takes http for no other.
        const bool here = IsLocalProvider(e.providerId) || address.rfind("http://", 0) == 0;
        s.offer.kind        = here ? PoolOffer::Kind::Model : PoolOffer::Kind::Api;
        s.offer.dailyTokens = here ? 0 : settings.dailyTokens;
        s.offer.termsConfirmed = !here && settings.termsConfirmed;
        s.title = e.name.empty() ? e.id : e.name;
        if (!e.defaultModel.empty()) s.title += " (" + PublicName(e.defaultModel) + ")";
        out.push_back(std::move(s));
    }
    return out;
}

void UltraAIPoolSharing::ListSources(std::function<void(std::vector<PoolSource>)> done) {
    std::thread([endpoints = EndpointSources(), done = std::move(done)]() mutable {
        std::vector<PoolSource> all = LocalSources();
        for (PoolSource& s : endpoints) all.push_back(std::move(s));
        OnUiThread([all = std::move(all), done = std::move(done)] { done(all); });
    }).detach();
}

// ===== THE WORKER =====

void UltraAIPoolSharing::Listen(int id, std::function<void()> changed) {
    if (changed) listeners_[id] = std::move(changed);
    else listeners_.erase(id);
}

void UltraAIPoolSharing::Changed() {
    const auto copy = listeners_;       // a listener may take itself off
    for (const auto& [id, fn] : copy) fn();
}

void UltraAIPoolSharing::Observe() {
    std::string who;
    const int idle = UltraCanvasSystemPower::GetIdleSeconds();
    conditions_->canTell   = idle >= 0;
    conditions_->away      = idle >= kAwaySeconds && !UltraCanvasSystemPower::IsIdleInhibited(&who);
    conditions_->onBattery = UltraCanvasSystemPower::IsOnBattery();
}

void UltraAIPoolSharing::Begin() {
    End();
    if (!Joined()) return;
    conditions_->onlyWhenAway = settings.onlyWhenAway;
    conditions_->onlyOnMains  = settings.onlyOnMains;
    Observe();
    if (auto* app = UltraCanvasApplicationBase::GetCurrent(); app && timer_ == InvalidTimerId) {
        timer_ = app->StartTimer(kObserveMs, true, [this](TimerId) { Observe(); });
    }
    status_ = PoolShareStatus{};
    status_.state = PoolShareStatus::State::Connecting;

    PoolShareOptions options;
    options.address    = settings.address;
    options.token      = Token();
    options.computerId = settings.computerId;
    options.usageFile  = ConfigFile("pool-usage.json");
    options.mayWork = [c = conditions_](const PoolOffer& offer) -> std::string {
        if (c->onlyOnMains && c->onBattery) return kOnBattery;
        if (offer.kind == PoolOffer::Kind::Model && c->onlyWhenAway) {      // an API asks nothing of the computer
            if (!c->canTell) return kCannotTell;
            if (!c->away) return kInUse;
        }
        return {};
    };
    const int generation = generation_;
    options.onStatus = [this, generation](const PoolShareStatus& status) {
        OnUiThread([this, generation, status] {
            if (generation != generation_) return;
            status_ = status;
            Changed();
        });
    };
    turn_ = std::thread([this, generation, options = std::move(options), offered = settings.offered,
                         endpoints = EndpointSources(), before = std::move(turn_)]() mutable {
        if (before.joinable()) before.join();
        std::vector<PoolSource> all = LocalSources();
        for (PoolSource& s : endpoints) all.push_back(std::move(s));
        for (PoolSource& s : all) {
            if (std::find(offered.begin(), offered.end(), s.id) != offered.end()) options.offers.push_back(std::move(s.offer));
        }
        options.hardware = ThisHardware();
        OnUiThread([this, generation, options = std::move(options)]() mutable {
            if (generation != generation_) return;
            share_ = std::make_shared<PoolShare>(std::move(options));
            share_->Start();
        });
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
    if (!share_) return;
    share_->Stop();
    // It says goodbye to the pool; nobody here waits for that.
    turn_ = std::thread([share = std::move(share_), before = std::move(turn_)]() mutable {
        if (before.joinable()) before.join();
        share.reset();
    });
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
    conditions_->onlyWhenAway = settings.onlyWhenAway;
    conditions_->onlyOnMains  = settings.onlyOnMains;
    if (offersToo && settings.sharing) Begin();
}

void UltraAIPoolSharing::Resume() {
    if (settings.sharing) Begin();
}

void UltraAIPoolSharing::Shutdown() {
    listeners_.clear();
    End();
    if (turn_.joinable()) turn_.join();
}

} // namespace UltraAIApp
