// Apps/UltraAIApp/UltraAIPoolWorker.cpp
// See the header.
// Version: 0.1.0 - taken out of UltraAIPoolSharing
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIPoolWorker.h"

#include "UltraAIRouting.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSystemPower.h"

#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
#include "UltraAILocalRuntime.h"
#endif
#ifdef ULTRAAI_HAS_ULTRAVAULT
#include <UltraVault/UltraVault.h>
#include <UltraVault/UltraVaultDeviceKeyVault.h>
#endif

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using nlohmann::json;

namespace {

constexpr const char* kTokenRef = "ai.endpoint.ultra-ai-pool.donor_token";
// Away: nothing touched for this long, and no film or presentation.
constexpr int kAwaySeconds = 300;
// A slow computer with a long question; the pool has its own limits.
constexpr int kAnswerTimeoutMs = 900000;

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

std::string PoolFile(const char* name) {
    return PathToUtf8(PathFromUtf8(EndpointStore::ConfigDir()) / name);
}

bool WritePoolFile(const char* name, const std::string& text) {
    std::error_code ec;
    const std::filesystem::path file = PathFromUtf8(PoolFile(name));
    std::filesystem::create_directories(file.parent_path(), ec);
    std::filesystem::path fresh = file;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        if (!out) return false;
    }
    // Windows does not replace a file in the moment another program reads it.
    for (int i = 0; i < 10; ++i) {
        std::filesystem::rename(fresh, file, ec);
        if (!ec) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::filesystem::remove(fresh, ec);
    return false;
}

// ===== SETTINGS =====

bool PoolSettings::Load() {
    std::ifstream in(PathFromUtf8(PoolFile("pool.json")), std::ios::binary);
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
    read("address", address);
    read("computer_id", computerId);
    read("donor", donorName);
    read("on_map", onMap);
    read("has_position", hasPosition);
    read("latitude", latitude);
    read("longitude", longitude);
    read("terms_confirmed", termsConfirmed);
    read("daily_tokens", dailyTokens);
    read("only_when_away", onlyWhenAway);
    read("only_on_mains", onlyOnMains);
    read("sharing", sharing);
    read("background_asked", backgroundAsked);
    offered.clear();
    if (const auto it = j.find("offered"); it != j.end() && it->is_array()) {
        for (const json& id : *it) {
            if (id.is_string()) offered.push_back(id.get<std::string>());
        }
    }
    dailyTokens = std::max<int64_t>(1000, dailyTokens);
    return true;
}

bool PoolSettings::Save() const {
    const json j = {{"address", address}, {"computer_id", computerId}, {"donor", donorName}, {"on_map", onMap},
                    {"has_position", hasPosition}, {"latitude", latitude}, {"longitude", longitude},
                    {"offered", offered}, {"terms_confirmed", termsConfirmed}, {"daily_tokens", dailyTokens},
                    {"only_when_away", onlyWhenAway}, {"only_on_mains", onlyOnMains}, {"sharing", sharing},
                    {"background_asked", backgroundAsked}};
    return WritePoolFile("pool.json", j.dump(2, ' ', false, json::error_handler_t::replace) + "\n");
}

// ===== CREDENTIALS =====

#ifdef ULTRAAI_HAS_ULTRAVAULT
namespace {
// Closes the store with the program, not before.
std::unique_ptr<UltraVault::DeviceKeyVault>& OwnVault() {
    static std::unique_ptr<UltraVault::DeviceKeyVault> vault;
    return vault;
}
} // namespace
#endif

bool OpenCredentials() {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    // ULTRAVAULT_FILE / ULTRAVAULT_PASSPHRASE win when both are set; otherwise
    // an encrypted vault file in the app config dir, unlocked without a
    // prompt by a random device key beside it - so API keys entered in the
    // Settings dialog survive a restart. A bare Initialize() with no env
    // config falls back to an in-memory store that is wiped on exit, which
    // is why a key set one session failed with "no api key passed in" the
    // next. DeviceKeyVault::TryAutoUnlock opens the same global UltraVault
    // the Settings dialog and the adapters Put/Get against.
    const char* vaultFile = std::getenv("ULTRAVAULT_FILE");
    const char* vaultPass = std::getenv("ULTRAVAULT_PASSPHRASE");
    if (vaultFile && *vaultFile && vaultPass && *vaultPass) return UltraVault::Initialize().IsOk();
    OwnVault() = std::make_unique<UltraVault::DeviceKeyVault>(
        EndpointStore::ConfigDir(), UltraVault::DeviceKeyVaultProfile{"credentials.vault", "ai.endpoint."});
    if (OwnVault()->TryAutoUnlock()) return true;
    std::cerr << "UltraVault: could not open the persistent credential vault ("
              << UltraVault::DeviceKeyVault::DescribeUnlockStatus(OwnVault()->GetLastUnlockStatus())
              << "); API keys will not persist this session\n";
    UltraVault::Initialize();   // session-only in-memory fallback
#endif
    return false;
}

bool ReopenCredentials() {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    OwnVault().reset();
    if (UltraVault::IsAvailable()) UltraVault::Shutdown();
#endif
    return OpenCredentials();
}

std::string PoolToken() {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (!UltraVault::IsAvailable()) UltraVault::Initialize();
    UltraVault::SecretValue value;
    if (UltraVault::Get(kTokenRef, value).IsOk()) return value.AsString();
#endif
    return {};
}

bool SetPoolToken(const std::string& token) {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (!UltraVault::IsAvailable()) UltraVault::Initialize();
    return UltraVault::Put(kTokenRef, UltraVault::SecretValue::FromString(token)).IsOk();
#else
    (void)token;
    return false;
#endif
}

void ForgetPoolToken() {
#ifdef ULTRAAI_HAS_ULTRAVAULT
    if (UltraVault::IsAvailable()) UltraVault::Delete(kTokenRef);
#endif
}

// ===== WHAT COULD BE OFFERED =====

std::vector<PoolSource> PoolModelSources() {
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

std::vector<PoolSource> PoolEndpointSources(const PoolSettings& settings) {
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

// ===== THE WORKER =====

PoolWorker::PoolWorker(const PoolSettings& settings, std::string token, std::vector<PoolSource> endpoints, OnStatus onStatus)
    : offered_(settings.offered), endpoints_(std::move(endpoints)) {
    SetLimits(settings.onlyWhenAway, settings.onlyOnMains);
    options_.address    = settings.address;
    options_.token      = std::move(token);
    options_.computerId = settings.computerId;
    options_.usageFile  = PoolFile("pool-usage.json");
    options_.onStatus   = std::move(onStatus);
    options_.mayWork = [c = conditions_](const PoolOffer& offer) -> std::string {
        if (c->onlyOnMains && c->onBattery) return kOnBattery;
        if (offer.kind == PoolOffer::Kind::Model && c->onlyWhenAway) {      // an API asks nothing of the computer
            if (!c->canTell) return kCannotTell;
            if (!c->away) return kInUse;
        }
        return {};
    };
#ifdef ULTRAAI_HAS_LOCAL_RUNTIME
    // The memory is the user's again as soon as the computer is.
    options_.onRest = [] { LocalRuntime::Instance().StopLent(); };
#endif
}

PoolWorker::~PoolWorker() {
    Stop();
    share_.reset();
}

void PoolWorker::SetLimits(bool onlyWhenAway, bool onlyOnMains) {
    conditions_->onlyWhenAway = onlyWhenAway;
    conditions_->onlyOnMains  = onlyOnMains;
}

void PoolWorker::Observe() {
    std::string who;
    const int idle = UltraCanvasSystemPower::GetIdleSeconds();
    conditions_->canTell   = idle >= 0;
    conditions_->away      = idle >= kAwaySeconds && !UltraCanvasSystemPower::IsIdleInhibited(&who);
    conditions_->onBattery = UltraCanvasSystemPower::IsOnBattery();
}

void PoolWorker::Start(InstanceLock* lock) {
    std::vector<PoolSource> all = PoolModelSources();
    for (PoolSource& s : endpoints_) all.push_back(std::move(s));
    for (PoolSource& s : all) {
        if (std::find(offered_.begin(), offered_.end(), s.id) != offered_.end()) options_.offers.push_back(std::move(s.offer));
    }
    options_.hardware = ThisHardware();
    // The other one ends within seconds when it was told to; said when not.
    for (int i = 0; !lock && !stopping_ && lock_.Acquire(PoolFile(kPoolShareLock)) == InstanceLockResult::HeldElsewhere; ++i) {
        if (i == 40 && options_.onStatus) {
            PoolShareStatus status;
            status.state  = PoolShareStatus::State::Trouble;
            status.detail = kElsewhere;
            options_.onStatus(status);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    std::lock_guard<std::mutex> own(mutex_);
    if (stopping_) return;
    share_ = std::make_unique<PoolShare>(std::move(options_));
    share_->Start();
}

void PoolWorker::Stop() {
    stopping_ = true;
    std::lock_guard<std::mutex> own(mutex_);
    if (share_) share_->Stop();
}

} // namespace UltraAIApp
