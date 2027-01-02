// UltraAI/runtime/src/LocalRuntime.cpp
// The facade: inventory, install jobs, engine supervision and the shared
// record of running engines (runtime.json), composed from the parts in
// LocalRuntimeInternal.h.
// Author: UltraAI Module

#include "UltraAILocalRuntime.h"
#include "LocalRuntimeInternal.h"

#include "UltraAIOwnUse.h"
#include "UltraAITransport.h"
#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#include <UltraNet/UltraNetCore.h>   // UltraNet_SetThreadAbortCheck
#include <UltraNet/UltraNetHttp.h>
#include <UltraNet/UltraNetResultText.h>
#endif
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace UltraAI {

namespace fs = std::filesystem;
using nlohmann::json;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::Tr;
using UltraCanvas::TrF;
using namespace local_detail;

namespace {

// The engine that serves a user-added model of a capability.
std::string EngineForCapability(const std::string& capability) {
    return capability == "speechtotext" ? "whisper-server" : "llama-server";
}

// How long a start may take before it is given up, scaled with the model:
// a cold disk reads about 100 MB/s, so 8 GB is 80 s; never under 30 s.
int StartTimeoutSeconds(const LocalModelInfo& model, const LocalRuntimeSettings& settings) {
    if (settings.startTimeoutSeconds > 0) return settings.startTimeoutSeconds;
    const int fromSize = static_cast<int>(model.sizeBytes / (100ull * 1024 * 1024));
    return std::max(30, fromSize + 20);
}

std::string UpperId(const std::string& id) {
    std::string out;
    for (unsigned char c : id) {
        out += c == '-' ? '_' : static_cast<char>(std::toupper(c));
    }
    return out;
}

Error MakeError(ErrorCode code, const std::string& message, const std::string& providerCode = {}) {
    Error e;
    e.code         = code;
    e.message      = message;
    e.providerCode = providerCode;
    return e;
}

// Asked for others, while the owner of this computer uses AI: the owner's
// request is waiting for the lock and the memory this one would take.
bool GivesWay() { return OwnUse::Lent() && OwnUse::Blocks(); }
Error GaveWay() {
    return MakeError(ErrorCode::Cancelled, "the owner of this computer is using AI", "own-use");
}

// What is missing: the model, the engine or both ("" for what is here).
std::string NeedsInstallText(const std::string& model, const std::string& engine, bool inSettings) {
    if (engine.empty())
        return inSettings ? TrF("{0} must be installed on the Local models page of the settings", model)
                          : TrF("{0} must be downloaded first", model);
    if (model.empty())
        return inSettings ? TrF("The {0} engine must be installed on the Local models page of the settings", engine)
                          : TrF("The {0} engine must be downloaded first", engine);
    return inSettings ? TrF("{0} and the {1} engine must be installed on the Local models page of the settings",
                            model, engine)
                      : TrF("{0} and the {1} engine must be downloaded first", model, engine);
}

// Today as "2026-11-15" (UTC).
std::string TodayText() {
    const std::time_t now = static_cast<std::time_t>(NowUnix());
    std::tm parts {};
#if defined(_WIN32)
    gmtime_s(&parts, &now);
#else
    gmtime_r(&now, &parts);
#endif
    char buffer[16];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &parts);
    return buffer;
}

// What a host said about one file, kept so it is asked once.
struct FileFacts {
    uint64_t    sizeBytes = 0;
    std::string sha256;
};

// The copy of one catalogue source in use.
struct SourceCopy {
    std::string fetched;
    int         skipped = 0;
    std::vector<LocalModelInfo> models;
};

// The sources as the runtime keeps them: ids made usable, no address the
// runtime would not fetch, no id twice.
std::vector<CatalogueSource> NormalizeSources(const std::vector<CatalogueSource>& sources) {
    std::vector<CatalogueSource> out;
    for (CatalogueSource source : sources) {
        source.id = NormalizeSourceId(source.id);
        if (source.id.empty() || ResolveSourceUrl(source.url).empty()) continue;
        if (std::any_of(out.begin(), out.end(), [&](const CatalogueSource& o) { return o.id == source.id; })) continue;
        if (source.name.empty()) source.name = source.id;
        out.push_back(std::move(source));
    }
    return out;
}

// One entry of runtime.json.
struct RunningRecord {
    std::string engineId;
    std::string modelId;
    std::string baseUrl;
    std::string apiKeyFile;
    std::string program;            // the executable; "" in a record of an older framework
    uint64_t    pid = 0;
    uint64_t    ownerPid = 0;
    int64_t     startedUnix = 0;
    int64_t     lastUsedUnix = 0;
    int         failures = 0;       // consecutive failed starts of this model
    bool        lent = false;       // started for others (an Ultra AI Pool), not used by the owner since
};

std::vector<RunningRecord> ParseRecords(const std::string& text) {
    std::vector<RunningRecord> out;
    json doc = json::parse(text, nullptr, false);
    if (!doc.is_object()) return out;
    auto list = doc.find("engines");
    if (list == doc.end() || !list->is_array()) return out;
    for (const auto& e : *list) {
        if (!e.is_object()) continue;
        RunningRecord r;
        r.engineId     = e.value("engineId", "");
        r.modelId      = e.value("modelId", "");
        r.baseUrl      = e.value("baseUrl", "");
        r.apiKeyFile   = e.value("apiKeyFile", "");
        r.program      = e.value("program", "");
        r.pid          = e.value("pid", 0ull);
        r.ownerPid     = e.value("ownerPid", 0ull);
        r.startedUnix  = e.value("startedUnix", 0ll);
        r.lastUsedUnix = e.value("lastUsedUnix", 0ll);
        r.failures     = e.value("failures", 0);
        r.lent         = e.value("lent", false);
        out.push_back(std::move(r));
    }
    return out;
}

std::string SerializeRecords(const std::vector<RunningRecord>& records) {
    json list = json::array();
    for (const auto& r : records) {
        json e;
        e["engineId"]     = r.engineId;
        e["modelId"]      = r.modelId;
        e["baseUrl"]      = r.baseUrl;
        e["apiKeyFile"]   = r.apiKeyFile;
        e["program"]      = r.program;
        e["pid"]          = r.pid;
        e["ownerPid"]     = r.ownerPid;
        e["startedUnix"]  = r.startedUnix;
        e["lastUsedUnix"] = r.lastUsedUnix;
        e["failures"]     = r.failures;
        if (r.lent) e["lent"] = true;
        list.push_back(std::move(e));
    }
    json doc;
    doc["formatVersion"] = 1;
    doc["engines"]       = std::move(list);
    return doc.dump(2);
}

// What an engine bundle's bundle.json says; empty when there is none, or when
// its folder is not named for it (not one this runtime made).
json BundleManifest(const fs::path& folder, EngineBundleInfo& outBundle) {
    std::string text;
    if (!ReadWholeFile(folder / "bundle.json", text)) return json::object();
    json manifest = json::parse(text, nullptr, false);
    if (!manifest.is_object()) return json::object();
    const auto str = [&](const char* key) {
        const auto it = manifest.find(key);
        return it != manifest.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    outBundle.version     = str("version");
    outBundle.platform    = str("platform");
    outBundle.accelerator = str("accelerator");
    return BundleFolderName(outBundle) == PathToUtf8(folder.filename()) ? manifest : json::object();
}

// The host of an address; the address itself when it names none.
std::string HostOf(const std::string& url) {
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos) return url;
    return url.substr(scheme + 3, url.find('/', scheme + 3) - scheme - 3);
}

#ifdef ULTRAAI_HAS_ULTRANET
// What a download is called in a message: "model.gguf (huggingface.co)". The
// address is too long for one, and the host is what a firewall is about.
std::string FileAndHostOf(const std::string& url) {
    const std::string path = url.substr(0, url.find_first_of("?#"));
    const std::string file = path.substr(path.rfind('/') + 1), host = HostOf(path);
    return file.empty() || file == host ? host : file + " (" + host + ")";
}

Error UltraNetFetch(const std::string& url, const std::string& destPathUtf8, bool resume,
                    const std::function<bool(uint64_t, uint64_t)>& onProgress) {
    // A file transfer: streamed to disk, no whole-transfer timeout (a stall
    // timeout instead), resumed from the file's size when asked.
    UltraNetHttpRequest request;
    request.url    = url;
    request.method = UltraNetHttpMethod::Get;
    request.options.outputFilePath     = destPathUtf8;
    request.options.resumeOutputFile   = resume;
    request.options.httpsOnlyRedirects = true;
    // The transfer runs on this thread. What it is asked as the bytes go by,
    // and about once a second while the server is silent, ends it at once: the
    // progress callback alone is only told, and the file would come down whole.
    uint64_t arrived = 0, whole = 0;
    bool cancelled = false;
    request.onDownloadProgress = [&](int64_t now, int64_t total) {
        arrived = static_cast<uint64_t>(std::max<int64_t>(now, 0));
        whole   = static_cast<uint64_t>(std::max<int64_t>(total, 0));
    };
    const std::function<bool()> before = UltraNet_SetThreadAbortCheck([&] {
        if (!cancelled && onProgress && !onProgress(arrived, whole)) cancelled = true;
        return cancelled;
    });
    UltraNetResponse response;
    const UltraNetResult r = UltraNet_HttpRequest(request, response);
    UltraNet_SetThreadAbortCheck(before);
    if (cancelled) return MakeError(ErrorCode::Cancelled, Tr("Cancelled"));
    const int status = response.statusCode >= 400 ? response.statusCode : r.httpStatus;
    if (!r.success || status >= 400) {
        return MakeError(ErrorCode::NetworkError,
                         TrF("\"{0}\" could not be downloaded: {1}", FileAndHostOf(url),
                             status >= 400 ? TrF("the server answered with HTTP {0}", status)
                                           : UltraNet_FailureText(r)),
                         status >= 400 ? std::to_string(status) : "");
    }
    return {};
}
#endif

// How often a file is asked for before its download counts as failed, and
// how long the wait after the first failure is (twice that after the second).
constexpr int kDownloadAttempts = 3;
constexpr int kDownloadRetryMs  = 1000;

struct Job {
    InstallProgress progress;
    InstallProgressCallback onProgress;
    std::atomic<bool> cancel{false};
    enum class Kind { Model, Engine } kind = Kind::Model;
    std::string targetId;
    std::string accelerator;
};

} // namespace

// ===== Impl =====

class LocalRuntime::Impl {
public:
    explicit Impl(LocalRuntimeOptions options);
    ~Impl();

    LocalRuntimeOptions options_;
    Paths paths_;
    HardwareProfile hardware_;
    std::shared_ptr<ITransport> transport_;
    FetchFileFn fetch_;
    std::string storageError_;

    mutable std::mutex mutex_;          // guards everything below
    Gallery gallery_;
    Catalogue catalogue_;
    Topics topics_;
    TopicPreferences topicPreferences_;
    std::vector<LocalModelInfo> userModels_;
    std::map<std::string, SourceCopy> sourceCopies_;    // by source id; the enabled sources only
    std::map<std::string, FileFacts> fileFacts_;        // by file URL
    // Installed models no catalogue lists, by folder name, read from their
    // model.json once.
    mutable std::map<std::string, LocalModelInfo> orphans_;
    LocalRuntimeSettings settings_;
    std::map<std::string, std::string> engineOverrides_;
    std::map<std::string, int64_t> lastTouchWritten_;   // baseUrl -> when runtime.json last took a touch

    // Jobs.
    std::deque<std::shared_ptr<Job>> queue_;
    std::map<std::string, std::shared_ptr<Job>> jobs_;
    std::condition_variable jobsCv_;
    std::thread worker_;
    bool stopping_ = false;
    int nextJobId_ = 1;
    std::mutex installMutex_;           // one install at a time, whoever runs it

    // ----- inventory -----
    std::vector<LocalModelInfo> AllModelsLocked() const;
    bool FindModelLocked(const std::string& modelId, LocalModelInfo& out) const;
    // `installedFolders`: the model folders that hold a model.json, when the
    // caller has listed them (a whole inventory); null asks the disk.
    void DecorateModelLocked(LocalModelInfo& model,
                             const std::set<std::string>* installedFolders = nullptr) const;
    // The names of the model folders that hold a model.json.
    std::set<std::string> InstalledFoldersLocked() const;
    // The record of an installed model's folder (its model.json), read
    // once; null when the folder holds no readable record.
    const LocalModelInfo* OrphanLocked(const std::string& folder) const;
    // The accelerator the settings name for an engine ("" = Auto).
    std::string PreferredAcceleratorLocked(const std::string& engineId) const;
    // Read the copies of the enabled sources back from catalogues/.
    void LoadSourceCopiesLocked();
    void SaveFileFactsLocked();
    bool FindEngineLocked(const std::string& engineId, EngineInfo& out) const;
    void DecorateEngineLocked(EngineInfo& engine) const;
    // Where an installed engine's executable is: an override, or an
    // installed bundle (the chosen one, else any for this platform).
    bool InstalledEngineExecutableLocked(const EngineInfo& engine, std::string& outExe,
                                         std::string& outAccelerator) const;
    // Whether an engine can run here: a developer's override, an installed
    // bundle or a gallery build for this platform. True for an engine the
    // gallery does not name (starting it says what is wrong).
    bool EngineRunsHereLocked(const std::string& engineId) const;
    // Whether the gallery has a GPU build of an engine for this platform
    // (true for an engine it does not name).
    bool EngineHasGpuBuildLocked(const std::string& engineId) const;
    fs::path ModelFolder(const std::string& modelId) const;
    fs::path BundleFolder(const EngineBundleInfo& bundle) const;
    bool IsModelInstalled(const LocalModelInfo& model, std::string& outPrimary) const;

    // ----- installs -----
    Error DownloadVerified(const std::string& url, const fs::path& dest, const std::string& sha256,
                           uint64_t expectedSize, const std::shared_ptr<Job>& job,
                           uint64_t doneBefore, uint64_t totalAll);
    Error DoInstallModel(const std::string& modelId, const std::shared_ptr<Job>& job);
    // Where installed models keep a file of this content (by its SHA-256):
    // models whose lists name it, `exceptModelId` left out.
    std::vector<fs::path> InstalledCopiesLocked(const LocalModelFile& file, const std::string& exceptModelId) const;
    // Put an installed model's copy at `dest`: linked, so it takes the room
    // once and stays when either model is removed, or copied on a disk
    // without links. Hashed first; false when it is not that content.
    bool TakeInstalledCopy(const std::vector<fs::path>& copies, const LocalModelFile& file, const fs::path& dest,
                           const std::shared_ptr<Job>& job);
    Error DoInstallEngine(const std::string& engineId, const std::string& accelerator,
                          const std::shared_ptr<Job>& job);
    // After an install: the engine's older versions, which the gallery names
    // no more, are marked as replaced in their bundle.json and removed.
    void RetireOlderBundles(const EngineBundleInfo& installed);
    // Remove what is marked and runs no more. Called with the runtime's file
    // lock held, after an install and whenever a recorded engine has ended.
    void RemoveReplacedLocked(const std::vector<RunningRecord>& records);
    bool GalleryNamesBundle(const std::string& engineId, const std::string& folderName);
    // Ask the file's host for its size and hash (Hugging Face's tree API);
    // ok and unchanged for a host that has no such answer.
    Error QueryHostFile(LocalModelFile& file);
    // The same, best effort: an unreachable host is no error.
    Error ResolveHostHash(LocalModelFile& file);
    Error GetText(const std::string& url, int timeoutMs, std::string& out);
    void Report(const std::shared_ptr<Job>& job);
    void WorkerLoop();
    std::string Enqueue(std::shared_ptr<Job> job);

    // ----- supervision -----
    std::vector<RunningRecord> ReadRecords() const;
    bool WriteRecords(const std::vector<RunningRecord>& records) const;
    bool Healthy(const RunningRecord& record, int timeoutMs) const;
    std::string ApiKey() const;      // read or create runtime.key
    Error StartEngineLocked(const EngineInfo& engine, const std::string& exe,
                            const std::string& accelerator, const LocalModelInfo& model,
                            RunningRecord& outRecord);
    void SweepRecords(std::vector<RunningRecord>& records, bool stopIdle);
    void StopRecord(const RunningRecord& record);
    // Ends the engines nobody but others used. With the lock held.
    static void StopLentLocked(std::vector<RunningRecord>& records, const std::string& exceptModelId);

    void LoadState();
    void SaveUserModels();
    void SaveSettings();
    void SaveTopicPreferences();
};

LocalRuntime::Impl::Impl(LocalRuntimeOptions options) : options_(std::move(options)) {
    paths_ = Paths::For(options_.rootFolder.empty() ? Paths::DefaultRoot()
                                                    : PathFromUtf8(options_.rootFolder));
    paths_.EnsureFolders(storageError_);
    hardware_ = options_.hardware ? *options_.hardware : HardwareProfile::Detect();
    if (hardware_.accelerators.empty()) hardware_.DeriveAccelerators();
    transport_ = options_.transport;
#ifdef ULTRAAI_HAS_ULTRANET
    if (!transport_) transport_ = std::make_shared<UltraNetTransport>(false);     // health, downloads: no use of AI
    fetch_ = options_.fetch ? options_.fetch : FetchFileFn(&UltraNetFetch);
#else
    fetch_ = options_.fetch;
#endif
    engineOverrides_ = options_.engineOverrides;
    LoadState();
    worker_ = std::thread([this] { WorkerLoop(); });
}

LocalRuntime::Impl::~Impl() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        for (auto& job : queue_) job->cancel = true;
        for (auto& kv : jobs_) kv.second->cancel = true;
    }
    jobsCv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void LocalRuntime::Impl::LoadState() {
    std::string error;
    // The gallery: the refreshed copy when it parses, else the built-in.
    std::string text;
    bool haveGallery = false;
    if (!options_.galleryJson.empty()) {
        haveGallery = ParseGallery(options_.galleryJson, gallery_, error);
    } else if (ReadWholeFile(paths_.galleryJson, text)) {
        haveGallery = ParseGallery(text, gallery_, error);
    }
    if (!haveGallery) ParseGallery(BuiltinGalleryJson(), gallery_, error);

    bool haveCatalogue = false;
    if (!options_.catalogueJson.empty()) {
        haveCatalogue = ParseCatalogue(options_.catalogueJson, catalogue_, error);
    } else if (ReadWholeFile(paths_.catalogueJson, text)) {
        haveCatalogue = ParseCatalogue(text, catalogue_, error);
    }
    if (!haveCatalogue) ParseCatalogue(BuiltinCatalogueJson(), catalogue_, error);

    bool haveTopics = false;
    if (!options_.topicsJson.empty()) {
        haveTopics = ParseTopics(options_.topicsJson, topics_, error);
    } else if (ReadWholeFile(paths_.topicsJson, text)) {
        haveTopics = ParseTopics(text, topics_, error);
    }
    if (!haveTopics) ParseTopics(BuiltinTopicsJson(), topics_, error);

    if (ReadWholeFile(paths_.userModelsJson, text)) ParseModels(text, userModels_, error);
    if (ReadWholeFile(paths_.settingsJson, text)) ParseSettings(text, settings_);
    settings_.catalogueSources = NormalizeSources(settings_.catalogueSources);
    LoadSourceCopiesLocked();
    if (ReadWholeFile(paths_.fileFactsJson, text)) {
        const json doc = json::parse(text, nullptr, false);
        if (doc.is_object() && doc.contains("files") && doc["files"].is_object()) {
            for (auto it = doc["files"].begin(); it != doc["files"].end(); ++it) {
                if (!it.value().is_object()) continue;
                FileFacts facts;
                facts.sizeBytes = it.value().value("size", 0ull);
                facts.sha256    = it.value().value("sha256", "");
                fileFacts_[it.key()] = std::move(facts);
            }
        }
    }

    // The topic preferences. The first time, every model already in the
    // catalogue counts as seen: "new" means published after this machine
    // first looked.
    bool hadSeenList = false;
    if (ReadWholeFile(paths_.topicPreferencesJson, text)) {
        ParseTopicPreferences(text, topicPreferences_, hadSeenList);
    }
    if (!hadSeenList) {
        topicPreferences_.seenModels.clear();
        for (const auto& m : catalogue_.models) topicPreferences_.seenModels.push_back(m.id);
        SaveTopicPreferences();
    }

    // Engines the environment points at: ULTRAAI_LOCAL_ENGINE_LLAMA_SERVER.
    for (const EngineInfo& e : gallery_.engines) {
        if (engineOverrides_.count(e.id)) continue;
        const std::string value = UltraCanvas::GetEnvUtf8(("ULTRAAI_LOCAL_ENGINE_" + UpperId(e.id)).c_str());
        if (!value.empty()) engineOverrides_[e.id] = value;
    }
}

void LocalRuntime::Impl::LoadSourceCopiesLocked() {
    sourceCopies_.clear();
    for (const CatalogueSource& source : settings_.catalogueSources) {
        if (!source.enabled) continue;
        std::string text, id;
        SourceCopy copy;
        if (!ReadWholeFile(paths_.catalogues / PathFromUtf8(source.id + ".json"), text)) continue;
        if (!ParseSourceCache(text, id, copy.fetched, copy.skipped, copy.models) || id != source.id) continue;
        sourceCopies_[source.id] = std::move(copy);
    }
}

void LocalRuntime::Impl::SaveFileFactsLocked() {
    json files = json::object();
    for (const auto& kv : fileFacts_) {
        json e;
        e["size"] = kv.second.sizeBytes;
        if (!kv.second.sha256.empty()) e["sha256"] = kv.second.sha256;
        files[kv.first] = std::move(e);
    }
    json doc;
    doc["formatVersion"] = 1;
    doc["files"]         = std::move(files);
    std::string error;
    WriteFileAtomic(paths_.fileFactsJson, doc.dump(1, ' ', false, json::error_handler_t::replace), error);
}

std::string LocalRuntime::Impl::PreferredAcceleratorLocked(const std::string& engineId) const {
    auto it = settings_.engineAccelerators.find(engineId);
    return it != settings_.engineAccelerators.end() ? it->second : settings_.preferredAccelerator;
}

void LocalRuntime::Impl::SaveUserModels() {
    std::string error;
    WriteFileAtomic(paths_.userModelsJson, SerializeModels(userModels_), error);
}

void LocalRuntime::Impl::SaveSettings() {
    std::string error;
    WriteFileAtomic(paths_.settingsJson, SerializeSettings(settings_), error);
}

void LocalRuntime::Impl::SaveTopicPreferences() {
    std::string error;
    WriteFileAtomic(paths_.topicPreferencesJson, SerializeTopicPreferences(topicPreferences_), error);
}

// ===== Inventory =====

fs::path LocalRuntime::Impl::ModelFolder(const std::string& modelId) const {
    return paths_.models / PathFromUtf8(ModelFolderName(modelId));
}

fs::path LocalRuntime::Impl::BundleFolder(const EngineBundleInfo& bundle) const {
    return paths_.engines / PathFromUtf8(bundle.engineId) / PathFromUtf8(BundleFolderName(bundle));
}

bool LocalRuntime::Impl::IsModelInstalled(const LocalModelInfo& model, std::string& outPrimary) const {
    std::error_code ec;
    if (model.source == LocalModelSource::File) {
        // In place: the file the user named.
        if (model.files.empty()) return false;
        const fs::path p = PathFromUtf8(model.files.front().name);
        if (!fs::is_regular_file(p, ec)) return false;
        outPrimary = PathToUtf8(p);
        return true;
    }
    const fs::path folder = ModelFolder(model.id);
    if (!fs::is_regular_file(folder / "model.json", ec)) return false;
    outPrimary.clear();
    for (const auto& f : model.files) {
        if (!fs::is_regular_file(folder / PathFromUtf8(f.name), ec)) return false;
        if (outPrimary.empty() && !IsPartFile(f)) {
            outPrimary = PathToUtf8(folder / PathFromUtf8(f.name));
        }
    }
    return !outPrimary.empty();
}

void LocalRuntime::Impl::DecorateModelLocked(LocalModelInfo& model,
                                             const std::set<std::string>* installedFolders) const {
    // What a host told us about a file the catalogue gives no size for.
    bool sized = false;
    for (LocalModelFile& f : model.files) {
        if (f.sizeBytes && !f.sha256.empty()) continue;
        auto fact = fileFacts_.find(f.url);
        if (fact == fileFacts_.end() || f.url.empty()) continue;
        if (!f.sizeBytes && fact->second.sizeBytes) { f.sizeBytes = fact->second.sizeBytes; sized = true; }
        if (f.sha256.empty()) f.sha256 = fact->second.sha256;
    }
    if (sized) {
        model.sizeBytes = 0;
        for (const LocalModelFile& f : model.files) model.sizeBytes += f.sizeBytes;
    }
    model.fit = ComputeFit(model, hardware_);
    // An engine whose builds here are CPU builds only (llama-server and
    // whisper-server on an Intel Mac) runs the model on the CPU whatever the
    // GPU; a developer's own build (an override) may use it.
    if (model.fit == ModelFit::Recommended && !engineOverrides_.count(model.engineId) &&
        !EngineHasGpuBuildLocked(model.engineId)) {
        model.fit = ModelFit::RunsOnCpu;
    }
    std::string primary;
    // With the folders listed, a model without one is not installed and
    // the disk is not asked again (a gallery holds a few thousand).
    const bool mayBeInstalled = !installedFolders || model.source == LocalModelSource::File ||
                                installedFolders->count(ModelFolderName(model.id)) > 0;
    model.installed = mayBeInstalled && IsModelInstalled(model, primary);
    model.running   = false;
    if (model.installed) {
        model.primaryFile   = primary;
        model.installedPath = model.source == LocalModelSource::File
                                  ? PathToUtf8(PathFromUtf8(primary).parent_path())
                                  : PathToUtf8(ModelFolder(model.id));
    } else {
        model.primaryFile.clear();
        model.installedPath.clear();
    }
}

std::set<std::string> LocalRuntime::Impl::InstalledFoldersLocked() const {
    std::set<std::string> out;
    std::error_code ec;
    for (fs::directory_iterator it(paths_.models, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fileEc;
        if (fs::is_regular_file(it->path() / "model.json", fileEc)) out.insert(PathToUtf8(it->path().filename()));
    }
    return out;
}

const LocalModelInfo* LocalRuntime::Impl::OrphanLocked(const std::string& folder) const {
    auto cached = orphans_.find(folder);
    if (cached != orphans_.end()) return &cached->second;
    // The record an install leaves: {"model": {...}}.
    std::string text, error;
    std::vector<LocalModelInfo> one;
    if (!ReadWholeFile(paths_.models / PathFromUtf8(folder) / "model.json", text)) return nullptr;
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("model")) return nullptr;
    json wrapped;
    wrapped["models"] = json::array({doc["model"]});
    if (!ParseModels(wrapped.dump(-1, ' ', false, json::error_handler_t::replace), one, error) ||
        one.empty() || ModelFolderName(one.front().id) != folder) {
        return nullptr;
    }
    return &orphans_.emplace(folder, one.front()).first->second;
}

std::vector<LocalModelInfo> LocalRuntime::Impl::AllModelsLocked() const {
    std::vector<LocalModelInfo> out = catalogue_.models;
    std::set<std::string> ids;
    for (const auto& m : out) ids.insert(m.id);
    for (const CatalogueSource& source : settings_.catalogueSources) {
        auto copy = sourceCopies_.find(source.id);
        if (!source.enabled || copy == sourceCopies_.end()) continue;
        for (const auto& m : copy->second.models) {
            if (ids.insert(m.id).second) out.push_back(m);
        }
    }
    for (const auto& m : userModels_) {
        if (ids.insert(m.id).second) out.push_back(m);
    }
    // Installed models nothing above lists: their catalogue dropped them,
    // or their source was turned off. They are still on the disk.
    const std::set<std::string> installed = InstalledFoldersLocked();
    std::set<std::string> known;
    for (const auto& m : out) known.insert(ModelFolderName(m.id));
    for (auto it = orphans_.begin(); it != orphans_.end();) {
        if (!installed.count(it->first) || known.count(it->first)) it = orphans_.erase(it);
        else ++it;
    }
    for (const std::string& folder : installed) {
        if (known.count(folder)) continue;
        if (const LocalModelInfo* orphan = OrphanLocked(folder)) out.push_back(*orphan);
    }

    // A catalogue or source model whose engine has no build for this
    // platform is not offered (a gallery that leaves a platform out): it
    // could not be started.
    for (auto& m : out) DecorateModelLocked(m, &installed);
    std::map<std::string, bool> runsHere;
    out.erase(std::remove_if(out.begin(), out.end(), [&](const LocalModelInfo& m) {
        if (m.installed || (m.source != LocalModelSource::Catalogue && m.source != LocalModelSource::Gallery)) return false;
        auto it = runsHere.find(m.engineId);
        if (it == runsHere.end()) it = runsHere.emplace(m.engineId, EngineRunsHereLocked(m.engineId)).first;
        return !it->second;
    }), out.end());

    // What of a model is here already, in an installed one.
    std::map<std::string, std::string> here;        // hash -> a model that has it
    for (const auto& m : out) {
        if (!m.installed || m.source == LocalModelSource::File) continue;
        for (const auto& f : m.files) {
            if (!f.sha256.empty()) here.emplace(f.sha256, m.id);
        }
    }
    for (auto& m : out) {
        m.sharedBytes = 0;
        if (m.installed || m.source == LocalModelSource::File) continue;
        for (const auto& f : m.files) {
            if (!f.sha256.empty() && here.count(f.sha256)) m.sharedBytes += f.sizeBytes;
        }
    }
    return out;
}

std::vector<fs::path> LocalRuntime::Impl::InstalledCopiesLocked(const LocalModelFile& file,
                                                                const std::string& exceptModelId) const {
    std::vector<fs::path> out;
    if (file.sha256.empty()) return out;
    for (const auto& m : AllModelsLocked()) {
        if (!m.installed || m.source == LocalModelSource::File || m.id == exceptModelId) continue;
        for (const auto& f : m.files) {
            if (f.sha256 == file.sha256) out.push_back(ModelFolder(m.id) / PathFromUtf8(f.name));
        }
    }
    return out;
}

bool LocalRuntime::Impl::EngineRunsHereLocked(const std::string& engineId) const {
    const EngineInfo* engine = gallery_.Find(engineId);
    if (!engine || engineOverrides_.count(engineId)) return true;
    EngineBundleInfo bundle;
    if (ChooseBundleFor(*engine, hardware_, PreferredAcceleratorLocked(engineId), bundle)) return true;
    std::string exe, accelerator;
    return InstalledEngineExecutableLocked(*engine, exe, accelerator);
}

bool LocalRuntime::Impl::EngineHasGpuBuildLocked(const std::string& engineId) const {
    const EngineInfo* engine = gallery_.Find(engineId);
    if (!engine) return true;   // unknown: the memory figures decide
    return std::any_of(engine->bundles.begin(), engine->bundles.end(), [&](const EngineBundleInfo& b) {
        return b.platform == hardware_.platform && b.accelerator != "cpu";
    });
}

bool LocalRuntime::Impl::FindModelLocked(const std::string& modelId, LocalModelInfo& out) const {
    auto byId = [&](const LocalModelInfo& m) { return m.id == modelId; };
    const LocalModelInfo* found = catalogue_.Find(modelId);
    if (!found) {
        // "<source id>:<name>": the source's copy.
        const size_t colon = modelId.find(':');
        auto copy = colon == std::string::npos ? sourceCopies_.end() : sourceCopies_.find(modelId.substr(0, colon));
        if (copy != sourceCopies_.end()) {
            auto it = std::find_if(copy->second.models.begin(), copy->second.models.end(), byId);
            if (it != copy->second.models.end()) found = &*it;
        }
    }
    if (!found) {
        auto it = std::find_if(userModels_.begin(), userModels_.end(), byId);
        if (it != userModels_.end()) found = &*it;
    }
    if (found) {
        out = *found;
    } else {
        // An installed model no catalogue lists any more.
        const std::string folder = ModelFolderName(modelId);
        std::error_code ec;
        if (!fs::is_regular_file(paths_.models / PathFromUtf8(folder) / "model.json", ec)) return false;
        const LocalModelInfo* orphan = OrphanLocked(folder);
        if (!orphan || orphan->id != modelId) return false;
        out = *orphan;
    }
    DecorateModelLocked(out);
    return true;
}

bool LocalRuntime::Impl::FindEngineLocked(const std::string& engineId, EngineInfo& out) const {
    const EngineInfo* e = gallery_.Find(engineId);
    if (!e) return false;
    out = *e;
    DecorateEngineLocked(out);
    return true;
}

void LocalRuntime::Impl::DecorateEngineLocked(EngineInfo& engine) const {
    EngineBundleInfo chosen;
    const bool haveChoice = ChooseBundleFor(engine, hardware_, PreferredAcceleratorLocked(engine.id), chosen);
    std::error_code ec;
    for (auto& b : engine.bundles) {
        const fs::path folder = BundleFolder(b);
        b.installed = fs::is_regular_file(folder / "bundle.json", ec) &&
                      !FindExecutableIn(folder, engine.executable).empty();
        b.installedPath = b.installed ? PathToUtf8(folder) : std::string();
        b.recommended = haveChoice && b.platform == chosen.platform &&
                        b.accelerator == chosen.accelerator && b.version == chosen.version;
    }
}

bool LocalRuntime::Impl::InstalledEngineExecutableLocked(const EngineInfo& engine, std::string& outExe,
                                                         std::string& outAccelerator) const {
    auto ov = engineOverrides_.find(engine.id);
    if (ov != engineOverrides_.end()) {
        // A file is the executable whatever its name (a developer's own
        // build); a folder is searched for the engine's executable.
        std::error_code ec;
        const std::string exe = fs::is_regular_file(PathFromUtf8(ov->second), ec)
            ? ov->second
            : FindExecutableIn(PathFromUtf8(ov->second), engine.executable);
        if (!exe.empty()) {
            outExe = exe;
            const std::string preferred = PreferredAcceleratorLocked(engine.id);
            outAccelerator = preferred.empty() ? std::string("cpu") : preferred;
            return true;
        }
    }
    EngineInfo decorated = engine;
    DecorateEngineLocked(decorated);
    // The recommended bundle when installed, else any installed bundle for
    // this platform in the gallery's order.
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& b : decorated.bundles) {
            if (!b.installed || b.platform != hardware_.platform) continue;
            if (pass == 0 && !b.recommended) continue;
            outExe = FindExecutableIn(PathFromUtf8(b.installedPath), engine.executable);
            if (outExe.empty()) continue;
            outAccelerator = b.accelerator;
            return true;
        }
    }
    return false;
}

// ===== Installs =====

void LocalRuntime::Impl::Report(const std::shared_ptr<Job>& job) {
    if (job && job->onProgress) job->onProgress(job->progress);
}

std::string LocalRuntime::Impl::Enqueue(std::shared_ptr<Job> job) {
    std::string id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = "job-" + std::to_string(nextJobId_++);
        job->progress.jobId = id;
        jobs_[id] = job;
        queue_.push_back(job);
    }
    Report(job);
    jobsCv_.notify_all();
    return id;
}

void LocalRuntime::Impl::WorkerLoop() {
    while (true) {
        std::shared_ptr<Job> job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            jobsCv_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_ && queue_.empty()) return;
            job = queue_.front();
            queue_.pop_front();
        }
        Error error;
        if (job->cancel) {
            job->progress.state = InstallProgress::State::Cancelled;
        } else {
            error = job->kind == Job::Kind::Model
                        ? DoInstallModel(job->targetId, job)
                        : DoInstallEngine(job->targetId, job->accelerator, job);
            if (error.IsOk()) {
                job->progress.state = InstallProgress::State::Done;
            } else if (error.code == ErrorCode::Cancelled) {
                job->progress.state = InstallProgress::State::Cancelled;
            } else {
                job->progress.state = InstallProgress::State::Failed;
                job->progress.error = error.message;
            }
        }
        Report(job);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            jobs_.erase(job->progress.jobId);
        }
        jobsCv_.notify_all();
    }
}

Error LocalRuntime::Impl::DownloadVerified(const std::string& url, const fs::path& dest,
                                           const std::string& sha256, uint64_t expectedSize,
                                           const std::shared_ptr<Job>& job,
                                           uint64_t doneBefore, uint64_t totalAll) {
    if (!fetch_) {
        return MakeError(ErrorCode::NetworkError,
                         "this build has no network transport for downloads (UltraNet is not in it)");
    }
    std::error_code ec;
    // The in-flight file is named by the hash when known, else by the URL's
    // last part, so a second run resumes what the first left.
    std::string partName = sha256.empty() ? PathToUtf8(dest.filename()) : sha256.substr(0, 32);
    const fs::path part = paths_.downloads / PathFromUtf8(partName + ".part");

    if (job) {
        job->progress.state = InstallProgress::State::Downloading;
        Report(job);
    }
    Error error;
    for (int attempt = 1;; ++attempt) {
        const bool resume = fs::is_regular_file(part, ec) && fs::file_size(part, ec) > 0;
        uint64_t lastReported = 0;
        error = fetch_(url, PathToUtf8(part), resume,
                       [&](uint64_t now, uint64_t total) {
                           if (job) {
                               if (job->cancel) return false;
                               if (now == 0) return true;      // nothing has arrived yet
                               const uint64_t fileTotal = total ? total : expectedSize;
                               job->progress.bytesDone  = doneBefore + now;
                               job->progress.bytesTotal = totalAll ? totalAll : fileTotal;
                               if (now - lastReported >= 4u * 1024 * 1024 || now == fileTotal) {
                                   lastReported = now;
                                   Report(job);
                               }
                           }
                           return true;
                       });
        if (error.IsOk()) break;
        if (error.code == ErrorCode::Cancelled) return error;
        // A failed transfer keeps its .part for a resume; a refused
        // one (4xx) does not.
        const bool refused = error.providerCode.size() == 3 && error.providerCode[0] == '4';
        if (refused) fs::remove(part, ec);
        // A download of gigabytes outlives a lost connection or a server
        // that is busy for a moment: it goes on where it stopped.
        const bool busy = error.providerCode == "408" || error.providerCode == "429";
        if (error.code != ErrorCode::NetworkError || (refused && !busy) ||
            attempt >= kDownloadAttempts) {
            return error;
        }
        for (int waited = 0; waited < attempt * kDownloadRetryMs; waited += 50) {
            if (job && job->cancel) return MakeError(ErrorCode::Cancelled, Tr("Cancelled"));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    if (job && job->cancel) return MakeError(ErrorCode::Cancelled, Tr("Cancelled"));

    if (job) {
        job->progress.state = InstallProgress::State::Verifying;
        Report(job);
    }
    if (expectedSize && fs::file_size(part, ec) != expectedSize && !sha256.empty()) {
        // Size is advisory (the catalogue's are approximate); the hash decides.
    }
    if (!sha256.empty()) {
        std::string actual, hashError;
        if (!Sha256File(part, actual, hashError)) {
            return MakeError(ErrorCode::ProviderError, TrF("The download could not be checked: {0}", hashError));
        }
        if (actual != sha256) {
            fs::remove(part, ec);
            return MakeError(ErrorCode::ProviderError,
                             Tr("The downloaded file is not the one expected: its checksum differs. It was deleted."));
        }
    }
    fs::create_directories(dest.parent_path(), ec);
    fs::remove(dest, ec);
    fs::rename(part, dest, ec);
    if (ec) {
        fs::copy_file(part, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            return MakeError(ErrorCode::ProviderError,
                             TrF("The download could not be put in its place: {0}", ec.message()));
        }
        fs::remove(part, ec);
    }
    return {};
}

Error LocalRuntime::Impl::GetText(const std::string& url, int timeoutMs, std::string& out) {
    if (!transport_) return MakeError(ErrorCode::NetworkError, "this build has no network transport");
    TransportRequest req;
    req.method    = "GET";
    req.url       = url;
    req.timeoutMs = timeoutMs;
    Error error;
    const TransportResponse resp = transport_->Request(req, &error);
    if (!error.IsOk()) return error;
    if (resp.statusCode != 200) {
        // The host only: an address may be long, and the status says the rest.
        return MakeError(resp.statusCode == 404 ? ErrorCode::ModelNotFound : ErrorCode::NetworkError,
                         TrF("{0} answered with HTTP {1}", HostOf(url), resp.statusCode),
                         std::to_string(resp.statusCode));
    }
    out = resp.body;
    return {};
}

Error LocalRuntime::Impl::QueryHostFile(LocalModelFile& file) {
    // Hugging Face reports each LFS file's sha256 and size through its tree
    // API, one folder at a time.
    const std::string prefix = "https://huggingface.co/";
    if (file.url.rfind(prefix, 0) != 0) return {};
    const std::string rest = file.url.substr(prefix.size());
    const size_t resolve = rest.find("/resolve/");
    if (resolve == std::string::npos) return {};
    const std::string repo = rest.substr(0, resolve);
    const std::string after = rest.substr(resolve + 9);
    const size_t slash = after.find('/');
    if (slash == std::string::npos) return {};
    const std::string revision = after.substr(0, slash);
    std::string path = after.substr(slash + 1);
    const size_t query = path.find('?');
    if (query != std::string::npos) path.resize(query);
    const size_t lastSlash = path.rfind('/');
    const std::string folder = lastSlash == std::string::npos ? std::string() : path.substr(0, lastSlash);

    std::string body;
    Error error = GetText(HuggingFaceTreeUrl(repo, revision, folder), 20000, body);
    if (!error.IsOk()) return error;
    uint64_t size = 0;
    std::string sha;
    if (ParseHuggingFaceTree(body, path, size, sha)) {
        if (size) file.sizeBytes = size;
        if (!sha.empty() && file.sha256.empty()) file.sha256 = sha;
    }
    return {};
}

Error LocalRuntime::Impl::ResolveHostHash(LocalModelFile& file) {
    QueryHostFile(file);        // offline, the lookup is best effort
    return {};
}

Error LocalRuntime::Impl::DoInstallEngine(const std::string& engineId, const std::string& accelerator,
                                          const std::shared_ptr<Job>& job) {
    std::lock_guard<std::mutex> one(installMutex_);
    EngineInfo engine;
    EngineBundleInfo bundle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!FindEngineLocked(engineId, engine)) {
            return MakeError(ErrorCode::ModelNotFound, TrF("The engine {0} is not known", engineId));
        }
        if (!ChooseBundleFor(engine, hardware_, accelerator.empty() ? PreferredAcceleratorLocked(engineId)
                                                                    : accelerator, bundle)) {
            return MakeError(ErrorCode::UnsupportedFormat,
                             accelerator.empty()
                                 ? TrF("The {0} engine is not available for {1}", engineId, hardware_.platform)
                                 : TrF("The {0} engine is not available for {1} with {2}", engineId,
                                       hardware_.platform, accelerator));
        }
        if (!accelerator.empty() && bundle.accelerator != accelerator) {
            return MakeError(ErrorCode::UnsupportedFormat,
                             TrF("The {0} engine is not available for {1} with {2}", engineId, hardware_.platform,
                                 accelerator));
        }
    }
    if (job) {
        job->progress.what = engineId + " (" + bundle.accelerator + ")";
        job->progress.bytesTotal = bundle.sizeBytes;
    }
    const fs::path folder = BundleFolder(bundle);
    std::error_code ec;
    if (fs::is_regular_file(folder / "bundle.json", ec)) return {};

    // The archive keeps the URL's extension, which is how VirtualFS picks
    // its reader; ".tar.gz" is two of them.
    std::string extension = ".zip";
    for (const char* known : {".tar.gz", ".tgz", ".tar.xz", ".tar.bz2", ".tar", ".zip", ".7z"}) {
        const std::string suffix = known;
        const size_t query = bundle.url.find('?');
        const std::string path = query == std::string::npos ? bundle.url : bundle.url.substr(0, query);
        if (path.size() >= suffix.size() &&
            path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0) {
            extension = suffix;
            break;
        }
    }
    const fs::path archivePath = paths_.downloads / PathFromUtf8(
        bundle.engineId + "-" + BundleFolderName(bundle) + extension);
    Error error = DownloadVerified(bundle.url, archivePath, bundle.sha256, bundle.sizeBytes, job, 0,
                                   bundle.sizeBytes);
    if (!error.IsOk()) return error;

    if (job) {
        job->progress.state = InstallProgress::State::Unpacking;
        Report(job);
    }
    const fs::path tmp = folder.parent_path() / PathFromUtf8(BundleFolderName(bundle) + ".tmp");
    fs::remove_all(tmp, ec);
    error = UnpackArchive(archivePath, tmp);
    fs::remove(archivePath, ec);
    if (!error.IsOk()) {
        fs::remove_all(tmp, ec);
        return error;
    }
    MarkExecutables(tmp);
    if (FindExecutableIn(tmp, engine.executable).empty()) {
        fs::remove_all(tmp, ec);
        return MakeError(ErrorCode::ProviderError,
                         TrF("Cannot find \"{0}\" in its archive", engine.executable));
    }
    json manifest;
    manifest["engineId"]    = bundle.engineId;
    manifest["version"]     = bundle.version;
    manifest["platform"]    = bundle.platform;
    manifest["accelerator"] = bundle.accelerator;
    manifest["url"]         = bundle.url;
    manifest["sha256"]      = bundle.sha256;
    manifest["installed"]   = NowUnix();
    std::string writeError;
    if (!WriteFileAtomic(tmp / "bundle.json", manifest.dump(2), writeError)) {
        fs::remove_all(tmp, ec);
        return MakeError(ErrorCode::ProviderError, writeError);
    }
    fs::remove_all(folder, ec);
    fs::rename(tmp, folder, ec);
    if (ec) {
        return MakeError(ErrorCode::ProviderError,
                         TrF("The engine could not be put in its place: {0}", ec.message()));
    }
    RetireOlderBundles(bundle);
    return {};
}

bool LocalRuntime::Impl::GalleryNamesBundle(const std::string& engineId, const std::string& folderName) {
    std::lock_guard<std::mutex> lock(mutex_);
    const EngineInfo* engine = gallery_.Find(engineId);
    return engine && std::any_of(engine->bundles.begin(), engine->bundles.end(), [&](const EngineBundleInfo& b) {
        return BundleFolderName(b) == folderName;
    });
}

void LocalRuntime::Impl::RetireOlderBundles(const EngineBundleInfo& installed) {
    // Older ones only: a program with an older gallery that shares the folder
    // must not take the newer version from the others.
    bool any = false;
    std::error_code ec;
    for (fs::directory_iterator it(paths_.engines / PathFromUtf8(installed.engineId), ec), end;
         !ec && it != end; it.increment(ec)) {
        EngineBundleInfo found;
        json manifest = BundleManifest(it->path(), found);
        if (manifest.empty() || found.platform != installed.platform ||
            !EngineVersionOlder(found.version, installed.version) ||
            GalleryNamesBundle(installed.engineId, BundleFolderName(found))) {
            continue;
        }
        manifest["replaced"] = true;
        std::string error;
        any = WriteFileAtomic(it->path() / "bundle.json", manifest.dump(2), error) || any;
    }
    if (!any) return;
    ScopedFileLock lock(paths_.runtimeLock, 5000);
    if (lock.Held()) RemoveReplacedLocked(ReadRecords());       // else when the next engine ends
}

void LocalRuntime::Impl::RemoveReplacedLocked(const std::vector<RunningRecord>& records) {
    const std::string aside = ".old";
    std::vector<fs::path> gone;
    std::error_code ec;
    for (fs::directory_iterator engine(paths_.engines, ec), end; !ec && engine != end; engine.increment(ec)) {
        const std::string engineId = PathToUtf8(engine->path().filename());
        std::error_code inner;
        for (fs::directory_iterator it(engine->path(), inner); !inner && it != end; it.increment(inner)) {
            const fs::path folder = it->path();
            const std::string name = PathToUtf8(folder.filename());
            if (name.size() > aside.size() && name.compare(name.size() - aside.size(), aside.size(), aside) == 0) {
                gone.push_back(folder);         // what an earlier removal could not finish
                continue;
            }
            EngineBundleInfo found;
            const json manifest = BundleManifest(folder, found);
            const auto replaced = manifest.find("replaced");
            if (replaced == manifest.end() || *replaced != true) continue;
            if (GalleryNamesBundle(engineId, name)) continue;       // wanted again
            const bool runs = std::any_of(records.begin(), records.end(), [&](const RunningRecord& r) {
                if (r.engineId != engineId || !r.pid || !IsEngineProcessAlive(r.pid)) return false;
                const fs::path program = PathFromUtf8(r.program);
                return program.empty() || std::find(program.begin(), program.end(), folder.filename()) != program.end();
            });
            if (!runs) gone.push_back(folder);
        }
    }
    for (const fs::path& folder : gone) {
        fs::path target = folder;
        if (folder.extension() != aside) {
            // Aside first, in one step: where Windows still holds a file of it
            // that fails, and the folder stays whole until the next time.
            target += aside;
            fs::remove_all(target, ec);
            fs::rename(folder, target, ec);
            if (ec) continue;
        }
        fs::remove_all(target, ec);
    }
}

bool LocalRuntime::Impl::TakeInstalledCopy(const std::vector<fs::path>& copies, const LocalModelFile& file,
                                           const fs::path& dest, const std::shared_ptr<Job>& job) {
    for (const fs::path& from : copies) {
        std::error_code ec;
        const uintmax_t size = fs::file_size(from, ec);
        if (ec || (file.sizeBytes && size != file.sizeBytes)) continue;
        if (job) {
            job->progress.state = InstallProgress::State::Verifying;
            Report(job);
        }
        std::string actual, hashError;
        if (!Sha256File(from, actual, hashError) || actual != file.sha256) continue;
        fs::create_directories(dest.parent_path(), ec);
        fs::remove(dest, ec);
        fs::create_hard_link(from, dest, ec);
        if (!ec) return true;
        // No links on this disk (FAT, some network folders): a copy, under
        // another name until it is whole.
        fs::path part = dest;
        part += ".part";
        fs::copy_file(from, part, fs::copy_options::overwrite_existing, ec);
        if (!ec) fs::rename(part, dest, ec);
        if (!ec) return true;
        std::error_code ignored;
        fs::remove(part, ignored);
    }
    return false;
}

Error LocalRuntime::Impl::DoInstallModel(const std::string& modelId, const std::shared_ptr<Job>& job) {
    LocalModelInfo model;
    EngineInfo engine;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!FindModelLocked(modelId, model)) {
            return MakeError(ErrorCode::ModelNotFound, TrF("The model {0} is not known", modelId));
        }
        if (!FindEngineLocked(model.engineId, engine)) {
            return MakeError(ErrorCode::ModelNotFound,
                             TrF("{0} needs the engine {1}, which the gallery does not have", model.displayName,
                                 model.engineId));
        }
    }
    if (job) job->progress.what = model.displayName;
    if (model.source == LocalModelSource::File) {
        std::string primary;
        return IsModelInstalled(model, primary)
                   ? Error{}
                   : MakeError(ErrorCode::ModelNotFound, TrF("The model's file is missing: {0}",
                                                                 model.files.empty() ? model.displayName
                                                                                     : model.files.front().name));
    }

    // The engine first, so one job brings everything a model needs.
    {
        std::string exe, accel;
        bool haveEngine = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            haveEngine = InstalledEngineExecutableLocked(engine, exe, accel);
        }
        if (!haveEngine) {
            Error error = DoInstallEngine(engine.id, "", job);
            if (!error.IsOk()) return error;
            if (job) job->progress.what = model.displayName;
        }
    }

    std::lock_guard<std::mutex> one(installMutex_);
    if (model.installed) return {};
    const fs::path folder = ModelFolder(model.id);
    std::error_code ec;

    // Nothing a catalogue names may land outside the model's own folder.
    for (const auto& f : model.files) {
        if (!IsSafeModelFileName(f.name)) {
            return MakeError(ErrorCode::InvalidRequest,
                             "model \"" + modelId + "\" names a file that is not a plain file name");
        }
    }
    // Hashes and sizes from the host when the catalogue has none.
    bool asked = false;
    for (auto& f : model.files) {
        if (!f.sha256.empty() && f.sizeBytes) continue;
        const uint64_t sizeBefore = f.sizeBytes;
        const std::string shaBefore = f.sha256;
        ResolveHostHash(f);
        if (f.sizeBytes != sizeBefore || f.sha256 != shaBefore) {
            std::lock_guard<std::mutex> lock(mutex_);
            fileFacts_[f.url] = FileFacts{f.sizeBytes, f.sha256};
            asked = true;
        }
    }
    if (asked) {
        std::lock_guard<std::mutex> lock(mutex_);
        SaveFileFactsLocked();
    }
    // What another installed model has is taken from there.
    std::vector<std::vector<fs::path>> copies(model.files.size());
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (size_t i = 0; i < model.files.size(); ++i) copies[i] = InstalledCopiesLocked(model.files[i], model.id);
    }
    uint64_t total = 0;
    for (size_t i = 0; i < model.files.size(); ++i) {
        if (copies[i].empty()) total += model.files[i].sizeBytes;
    }
    if (job) { job->progress.bytesTotal = total; Report(job); }

    // Room on disk, against the cap.
    uint64_t used = FolderSizeBytes(paths_.engines) + FolderSizeBytes(paths_.models);
    if (settings_.diskCapBytes && used + total > settings_.diskCapBytes) {
        return MakeError(ErrorCode::QuotaExceeded,
                         Tr("Installing this model would go over the disk limit for local models. "
                            "Remove a model or raise the limit in the settings."));
    }

    uint64_t done = 0;
    for (size_t i = 0; i < model.files.size(); ++i) {
        const LocalModelFile& f = model.files[i];
        if (f.url.empty()) {
            return MakeError(ErrorCode::InvalidRequest, "file \"" + f.name + "\" has no download URL");
        }
        const fs::path dest = folder / PathFromUtf8(f.name);
        if (fs::is_regular_file(dest, ec) && fs::file_size(dest, ec) > 0) {
            if (copies[i].empty()) done += f.sizeBytes;
            continue;
        }
        if (!copies[i].empty()) {
            if (TakeInstalledCopy(copies[i], f, dest, job)) continue;
            // Not that content after all: downloaded like the others.
            total += f.sizeBytes;
            if (job) { job->progress.bytesTotal = total; Report(job); }
        }
        Error error = DownloadVerified(f.url, dest, f.sha256, f.sizeBytes, job, done, total);
        if (!error.IsOk()) return error;
        done += f.sizeBytes;
    }
    // model.json last: its presence is what "installed" means.
    LocalModelInfo record = model;
    record.installed = false;
    record.running = false;
    record.installedPath.clear();
    record.primaryFile.clear();
    record.sizeBytes = 0;
    for (const auto& f : record.files) record.sizeBytes += f.sizeBytes;
    json doc;
    doc["formatVersion"] = 1;
    doc["installed"]     = NowUnix();
    doc["model"]         = json::parse(SerializeModels({record}))["models"][0];
    std::string writeError;
    if (!WriteFileAtomic(folder / "model.json", doc.dump(2, ' ', false, json::error_handler_t::replace), writeError)) {
        return MakeError(ErrorCode::ProviderError, writeError);
    }
    {
        // A record read before this install is stale.
        std::lock_guard<std::mutex> lock(mutex_);
        orphans_.erase(ModelFolderName(model.id));
    }
    return {};
}

// ===== Supervision =====

std::vector<RunningRecord> LocalRuntime::Impl::ReadRecords() const {
    std::string text;
    if (!ReadWholeFile(paths_.runtimeJson, text)) return {};
    return ParseRecords(text);
}

bool LocalRuntime::Impl::WriteRecords(const std::vector<RunningRecord>& records) const {
    std::string error;
    return WriteFileAtomic(paths_.runtimeJson, SerializeRecords(records), error);
}

bool LocalRuntime::Impl::Healthy(const RunningRecord& record, int timeoutMs) const {
    if (!transport_) return false;
    TransportRequest req;
    req.method    = "GET";
    req.url       = record.baseUrl + EngineHealthPath(record.engineId);
    req.timeoutMs = timeoutMs;
    // sd-server answers nothing without the key; the others are asked as before.
    if (record.engineId == "sd-server") req.headers.emplace_back("Authorization", "Bearer " + ApiKey());
    Error error;
    const TransportResponse resp = transport_->Request(req, &error);
    return error.IsOk() && resp.statusCode == 200;
}

std::string LocalRuntime::Impl::ApiKey() const {
    std::string key;
    if (ReadWholeFile(paths_.runtimeKey, key)) {
        while (!key.empty() && (key.back() == '\n' || key.back() == '\r' || key.back() == ' ')) key.pop_back();
        if (key.size() >= 32) return key;
    }
    key = RandomKeyHex();
    std::string error;
    WriteFileAtomic(paths_.runtimeKey, key + "\n", error);
#if !defined(_WIN32)
    std::error_code ec;
    fs::permissions(paths_.runtimeKey, fs::perms::owner_read | fs::perms::owner_write,
                    fs::perm_options::replace, ec);
#endif
    return key;
}

void LocalRuntime::Impl::StopRecord(const RunningRecord& record) {
    StopEngineProcess(record.pid, 3000);
}

void LocalRuntime::Impl::StopLentLocked(std::vector<RunningRecord>& records, const std::string& exceptModelId) {
    for (auto it = records.begin(); it != records.end();) {
        if (!it->pid || !it->lent || it->modelId == exceptModelId) { ++it; continue; }
        // Nothing of the owner's is in it, and the owner waits for the memory.
        StopEngineProcess(it->pid, 300);
        it = records.erase(it);
    }
}

void LocalRuntime::Impl::SweepRecords(std::vector<RunningRecord>& records, bool stopIdle) {
    const int64_t now = NowUnix();
    // 0 (or less) stops at the next sweep: what a settings page's "stop
    // when done" and the tests mean by it.
    const int64_t idle = settings_.idleMinutes > 0 ? static_cast<int64_t>(settings_.idleMinutes) * 60 : 0;
    const size_t before = records.size();
    for (auto it = records.begin(); it != records.end();) {
        if (!it->pid) { ++it; continue; }       // a failure marker, kept
        if (!IsEngineProcessAlive(it->pid)) {
            it = records.erase(it);
            continue;
        }
        if (stopIdle && now - std::max(it->lastUsedUnix, it->startedUnix) > idle) {
            StopRecord(*it);
            it = records.erase(it);
            continue;
        }
        ++it;
    }
    if (records.size() != before) RemoveReplacedLocked(records);
}

Error LocalRuntime::Impl::StartEngineLocked(const EngineInfo& engine, const std::string& exe,
                                            const std::string& accelerator,
                                            const LocalModelInfo& model, RunningRecord& outRecord) {
    const int port = FindFreeLoopbackPort();
    if (!port) return MakeError(ErrorCode::ProviderError, "no free loopback port");
    const std::string key = ApiKey();
    (void)key;
    ProcessStart start;
    start.argv.push_back(exe);
    for (const std::string& a : BuildEngineArgs(engine, model, accelerator, port,
                                                PathToUtf8(paths_.runtimeKey), hardware_)) {
        start.argv.push_back(a);
    }
    start.workingDirUtf8 = PathToUtf8(PathFromUtf8(exe).parent_path());
    const fs::path log = paths_.logs / PathFromUtf8(engine.id + "-" + ModelFolderName(model.id) + ".log");
    std::error_code ec;
    if (fs::exists(log, ec) && fs::file_size(log, ec) > 4u * 1024 * 1024) fs::remove(log, ec);
    start.logPathUtf8 = PathToUtf8(log);

    uint64_t pid = 0;
    std::string startError;
    if (!StartEngineProcess(start, pid, startError)) {
        return MakeError(ErrorCode::ProviderError, TrF("{0} could not be started: {1}", engine.id, startError));
    }
    RunningRecord record;
    record.engineId     = engine.id;
    record.modelId      = model.id;
    record.baseUrl      = "http://127.0.0.1:" + std::to_string(port);
    record.apiKeyFile   = PathToUtf8(paths_.runtimeKey);
    record.program      = exe;
    record.pid          = pid;
    record.ownerPid     = ThisProcessId();
    record.startedUnix  = NowUnix();
    record.lastUsedUnix = record.startedUnix;
    record.lent         = OwnUse::Lent();

    const int timeout = StartTimeoutSeconds(model, settings_);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
    while (std::chrono::steady_clock::now() < deadline) {
        if (!IsEngineProcessAlive(pid)) {
            return MakeError(ErrorCode::ProviderError,
                             TrF("{0} stopped while loading {1}", engine.id, model.displayName) + ":\n" +
                                 TailOfFile(log, 12));
        }
        if (GivesWay()) {
            StopEngineProcess(pid, 300);
            return GaveWay();
        }
        if (Healthy(record, 2000)) {
            outRecord = record;
            return {};
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    StopEngineProcess(pid, 2000);
    return MakeError(ErrorCode::Timeout,
                     TrF("{0} did not answer within {1} s while loading {2}", engine.id, timeout,
                         model.displayName) + ":\n" + TailOfFile(log, 12));
}

// ===== LocalRuntime =====

LocalRuntime& LocalRuntime::Instance() {
    static LocalRuntime runtime{LocalRuntimeOptions{}};
    return runtime;
}

LocalRuntime::LocalRuntime(LocalRuntimeOptions options)
    : impl_(std::make_unique<Impl>(std::move(options))) {}

LocalRuntime::~LocalRuntime() = default;

std::vector<LocalModelInfo> LocalRuntime::ListModels(const std::string& capability) const {
    std::vector<LocalModelInfo> all;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        all = impl_->AllModelsLocked();
    }
    const std::vector<RunningEngineInfo> running = ListRunning();
    std::vector<LocalModelInfo> out;
    for (auto& m : all) {
        if (!capability.empty() && m.capability != capability) continue;
        m.running = std::any_of(running.begin(), running.end(),
                                [&](const RunningEngineInfo& r) { return r.modelId == m.id; });
        out.push_back(std::move(m));
    }
    return out;
}

bool LocalRuntime::FindModel(const std::string& modelId, LocalModelInfo& out) const {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->FindModelLocked(modelId, out)) return false;
    }
    for (const RunningEngineInfo& r : ListRunning()) {
        if (r.modelId == modelId) out.running = true;
    }
    return true;
}

std::vector<EngineInfo> LocalRuntime::ListEngines() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    std::vector<EngineInfo> out = impl_->gallery_.engines;
    for (auto& e : out) impl_->DecorateEngineLocked(e);
    return out;
}

LocalModelInfo LocalRuntime::Recommend(const std::string& capability) const {
    const std::vector<LocalModelInfo> models = ListModels(capability);
    // Installed and usable first.
    for (const auto& m : models) {
        if (m.installed && m.fit != ModelFit::TooLarge) return m;
    }
    // Then the catalogue's recommended ones that fit the GPU, then any
    // that runs at all, in catalogue order.
    for (const ModelFit wanted : {ModelFit::Recommended, ModelFit::RunsOnCpu}) {
        for (const auto& m : models) {
            if (m.source != LocalModelSource::Catalogue || m.fit != wanted) continue;
            if (std::find(m.tags.begin(), m.tags.end(), "recommended") != m.tags.end()) return m;
        }
        for (const auto& m : models) {
            if (m.source == LocalModelSource::Catalogue && m.fit == wanted) return m;
        }
    }
    // A model the user brought, of unknown size. A catalogue source's is
    // never picked on its own: the user chooses those.
    for (const auto& m : models) {
        if (m.fit == ModelFit::Unknown && m.source != LocalModelSource::Gallery) return m;
    }
    return LocalModelInfo{};
}

ModelFit LocalRuntime::Fit(const LocalModelInfo& model) const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return ComputeFit(model, impl_->hardware_);
}

bool LocalRuntime::ChooseBundle(const std::string& engineId, EngineBundleInfo& out) const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    EngineInfo engine;
    if (!impl_->FindEngineLocked(engineId, engine)) return false;
    for (const auto& b : engine.bundles) {
        if (b.recommended) { out = b; return true; }
    }
    return false;
}

std::string LocalRuntime::PreferredAccelerator(const std::string& engineId) const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->PreferredAcceleratorLocked(engineId);
}

const HardwareProfile& LocalRuntime::Hardware() const { return impl_->hardware_; }

std::vector<RunningEngineInfo> LocalRuntime::ListRunning() const {
    std::vector<RunningEngineInfo> out;
    const uint64_t me = ThisProcessId();
    for (const RunningRecord& r : impl_->ReadRecords()) {
        if (!r.pid || !IsEngineProcessAlive(r.pid)) continue;
        RunningEngineInfo info;
        info.engineId           = r.engineId;
        info.modelId            = r.modelId;
        info.baseUrl            = r.baseUrl;
        info.processId          = r.pid;
        info.startedUnix        = r.startedUnix;
        info.lastUsedUnix       = r.lastUsedUnix;
        info.ownedByThisProcess = r.ownerPid == me;
        info.lent               = r.lent;
        out.push_back(std::move(info));
    }
    return out;
}

uint64_t LocalRuntime::DiskUsedBytes() const {
    return FolderSizeBytes(impl_->paths_.engines) + FolderSizeBytes(impl_->paths_.models);
}

std::string LocalRuntime::RootFolder() const { return PathToUtf8(impl_->paths_.root); }

Error LocalRuntime::AddModelFile(const std::string& pathUtf8, const std::string& capability,
                                 const std::string& displayName, std::string& outModelId) {
    std::error_code ec;
    if (!fs::is_regular_file(PathFromUtf8(pathUtf8), ec)) {
        return MakeError(ErrorCode::InvalidRequest, TrF("This file is not there: {0}", pathUtf8));
    }
    if (capability != "textllm" && capability != "embeddings" && capability != "speechtotext") {
        return MakeError(ErrorCode::InvalidRequest,
                         "a model file serves \"textllm\", \"embeddings\" or \"speechtotext\", not \"" +
                             capability + "\"");
    }
    LocalModelInfo model;
    model.id          = "file:" + pathUtf8;
    model.displayName = displayName.empty() ? PathToUtf8(PathFromUtf8(pathUtf8).filename()) : displayName;
    model.capability  = capability;
    model.engineId    = EngineForCapability(capability);
    model.source      = LocalModelSource::File;
    LocalModelFile file;
    file.name      = pathUtf8;
    file.sizeBytes = fs::file_size(PathFromUtf8(pathUtf8), ec);
    model.files.push_back(file);
    model.sizeBytes = file.sizeBytes;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        impl_->userModels_.erase(
            std::remove_if(impl_->userModels_.begin(), impl_->userModels_.end(),
                           [&](const LocalModelInfo& m) { return m.id == model.id; }),
            impl_->userModels_.end());
        impl_->userModels_.push_back(model);
        impl_->SaveUserModels();
    }
    outModelId = model.id;
    return {};
}

Error LocalRuntime::AddHuggingFaceModel(const std::string& repo, const std::string& file,
                                        const std::string& capability,
                                        const std::string& displayName, std::string& outModelId) {
    HuggingFaceModelRequest request;
    request.repo        = repo;
    request.file        = file;
    request.capability  = capability;
    request.displayName = displayName;
    return AddHuggingFaceModel(request, outModelId);
}

Error LocalRuntime::AddHuggingFaceModel(const HuggingFaceModelRequest& request, std::string& outModelId) {
    // A path inside the repository: no way out of it, nothing an address
    // has no use for.
    auto pathOk = [](const std::string& path) {
        if (path.empty() || path.front() == '/' || path.back() == '/' || path.find("..") != std::string::npos) return false;
        for (unsigned char c : path) {
            if (c <= 0x20 || c == 0x7F || c == '\\' || c == '?' || c == '#') return false;
        }
        return true;
    };
    const size_t slash = request.repo.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= request.repo.size() ||
        request.repo.find('/', slash + 1) != std::string::npos || !pathOk(request.repo) || !pathOk(request.file)) {
        return MakeError(ErrorCode::InvalidRequest,
                         Tr("A Hugging Face repository is written as organisation/repository"));
    }
    if (request.capability != "textllm" && request.capability != "embeddings" && request.capability != "speechtotext") {
        return MakeError(ErrorCode::InvalidRequest,
                         "a model serves \"textllm\", \"embeddings\" (a GGUF) or \"speechtotext\" (a whisper.cpp "
                         "ggml .bin), not \"" + request.capability + "\"");
    }
    LocalModelInfo model;
    model.id          = "hf:" + request.repo + ":" + request.file;
    model.capability  = request.capability;
    model.engineId    = EngineForCapability(request.capability);
    model.source      = LocalModelSource::HuggingFace;
    model.license     = request.license.empty() ? std::string("see the repository") : request.license;
    model.homepage    = "https://huggingface.co/" + request.repo;

    std::set<std::string> names;
    auto add = [&](const std::string& path, bool projector) -> bool {
        if (!pathOk(path)) return false;
        LocalModelFile f;
        const size_t last = path.rfind('/');
        f.name      = last == std::string::npos ? path : path.substr(last + 1);
        f.url       = HuggingFaceFileUrl(request.repo, request.revision, path);
        f.projector = projector;
        if (!IsSafeModelFileName(f.name) || !names.insert(f.name).second) return false;
        impl_->ResolveHostHash(f);
        model.sizeBytes += f.sizeBytes;
        model.files.push_back(std::move(f));
        return true;
    };
    bool ok = add(request.file, false);
    for (const std::string& part : request.extraFiles) ok = ok && add(part, false);
    if (!request.projectorFile.empty()) ok = ok && add(request.projectorFile, true);
    if (!ok) {
        return MakeError(ErrorCode::InvalidRequest,
                         "the files of a Hugging Face model are paths inside its repository, each with a name of its own");
    }
    model.displayName    = request.displayName.empty() ? model.files.front().name : request.displayName;
    model.supportsVision = !request.projectorFile.empty();
    if (request.capability == "embeddings") model.engineArgs = {"--embeddings"};
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        impl_->userModels_.erase(
            std::remove_if(impl_->userModels_.begin(), impl_->userModels_.end(),
                           [&](const LocalModelInfo& m) { return m.id == model.id; }),
            impl_->userModels_.end());
        impl_->userModels_.push_back(model);
        impl_->SaveUserModels();
    }
    outModelId = model.id;
    return {};
}

Error LocalRuntime::SearchHuggingFace(const std::string& query, bool ggufOnly, int limit,
                                      std::vector<HuggingFaceRepo>& out) {
    out.clear();
    std::string body;
    Error error = impl_->GetText(HuggingFaceSearchUrl(query, ggufOnly, limit), 30000, body);
    if (!error.IsOk()) return error;
    if (!ParseHuggingFaceSearch(body, out)) {
        return MakeError(ErrorCode::ProviderError, Tr("Hugging Face's answer could not be read"));
    }
    return {};
}

Error LocalRuntime::ListHuggingFaceFiles(const std::string& repo, std::vector<HuggingFaceFile>& out,
                                         HuggingFaceRepo* outRepo) {
    out.clear();
    const size_t slash = repo.find('/');
    bool plain = slash != std::string::npos && slash > 0 && slash + 1 < repo.size() &&
                 repo.find('/', slash + 1) == std::string::npos && repo.find("..") == std::string::npos;
    for (unsigned char c : repo) {
        if (c <= 0x20 || c == 0x7F || c == '?' || c == '#' || c == '\\') plain = false;
    }
    if (!plain) {
        return MakeError(ErrorCode::InvalidRequest, Tr("A Hugging Face repository is written as organisation/repository"));
    }
    // Hugging Face answers 401 for a repository that does not exist, as it
    // does for a private one (it will not say which); 404 for the rest.
    auto missing = [](const Error& e) {
        return e.code == ErrorCode::ModelNotFound || e.providerCode == "401";
    };
    const Error noSuch = MakeError(ErrorCode::ModelNotFound,
                                   TrF("Hugging Face has no public repository {0}", repo));
    // The repository's own facts first: they say what its files serve. A
    // repository that will not give them still lists its files.
    HuggingFaceRepo facts;
    facts.id = repo;
    std::string body;
    Error error = impl_->GetText(HuggingFaceRepoUrl(repo), 20000, body);
    if (error.IsOk()) {
        ParseHuggingFaceRepo(body, facts);
    } else if (missing(error)) {
        return noSuch;
    }
    if (outRepo) *outRepo = facts;
    error = impl_->GetText(HuggingFaceTreeUrl(repo, "") + "?recursive=true", 30000, body);
    if (!error.IsOk()) return missing(error) ? noSuch : error;
    if (!ParseHuggingFaceFiles(body, facts, out)) {
        return MakeError(ErrorCode::ProviderError, Tr("Hugging Face's answer could not be read"));
    }
    HardwareProfile hardware;
    bool gpuBuild = true;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        hardware = impl_->hardware_;
        gpuBuild = impl_->EngineHasGpuBuildLocked("llama-server");
    }
    for (HuggingFaceFile& f : out) {
        LocalModelInfo probe;
        probe.sizeBytes = f.sizeBytes;
        f.fit = ComputeFit(probe, hardware);
        if (f.fit == ModelFit::Recommended && (f.capability == "speechtotext" || !gpuBuild)) f.fit = ModelFit::RunsOnCpu;
    }
    return {};
}

Error LocalRuntime::ForgetModel(const std::string& modelId) {
    LocalModelInfo model;
    if (!FindModel(modelId, model)) {
        return MakeError(ErrorCode::ModelNotFound, TrF("The model {0} is not known", modelId));
    }
    if (model.source == LocalModelSource::Catalogue || model.source == LocalModelSource::Gallery) {
        return MakeError(ErrorCode::InvalidRequest, "a catalogue model is removed, not forgotten");
    }
    if (model.installed && model.source != LocalModelSource::File) {
        Error error = RemoveModel(modelId);
        if (!error.IsOk()) return error;
    }
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    impl_->userModels_.erase(
        std::remove_if(impl_->userModels_.begin(), impl_->userModels_.end(),
                       [&](const LocalModelInfo& m) { return m.id == modelId; }),
        impl_->userModels_.end());
    impl_->SaveUserModels();
    return {};
}

std::string LocalRuntime::InstallModel(const std::string& modelId, InstallProgressCallback onProgress) {
    auto job = std::make_shared<Job>();
    job->kind       = Job::Kind::Model;
    job->targetId   = modelId;
    job->onProgress = std::move(onProgress);
    LocalModelInfo model;
    if (FindModel(modelId, model)) job->progress.what = model.displayName;
    return impl_->Enqueue(job);
}

std::string LocalRuntime::InstallEngine(const std::string& engineId, const std::string& accelerator,
                                        InstallProgressCallback onProgress) {
    auto job = std::make_shared<Job>();
    job->kind        = Job::Kind::Engine;
    job->targetId    = engineId;
    job->accelerator = accelerator;
    job->onProgress  = std::move(onProgress);
    job->progress.what = engineId;
    return impl_->Enqueue(job);
}

void LocalRuntime::Cancel(const std::string& jobId) {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    auto it = impl_->jobs_.find(jobId);
    if (it != impl_->jobs_.end()) it->second->cancel = true;
}

std::vector<InstallProgress> LocalRuntime::ListJobs() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    std::vector<InstallProgress> out;
    for (const auto& kv : impl_->jobs_) out.push_back(kv.second->progress);
    std::sort(out.begin(), out.end(), [](const InstallProgress& a, const InstallProgress& b) {
        return std::stoi(a.jobId.substr(4)) < std::stoi(b.jobId.substr(4));
    });
    return out;
}

void LocalRuntime::WaitForJobs() {
    std::unique_lock<std::mutex> lock(impl_->mutex_);
    impl_->jobsCv_.wait(lock, [this] { return impl_->jobs_.empty(); });
}

Error LocalRuntime::RemoveModel(const std::string& modelId) {
    LocalModelInfo model;
    if (!FindModel(modelId, model)) {
        return MakeError(ErrorCode::ModelNotFound, TrF("The model {0} is not known", modelId));
    }
    StopModel(modelId);
    if (model.source == LocalModelSource::File) return {};   // the user's file stays
    std::lock_guard<std::mutex> one(impl_->installMutex_);
    std::error_code ec;
    fs::remove_all(impl_->ModelFolder(modelId), ec);
    if (ec) return MakeError(ErrorCode::ProviderError, TrF("The model could not be removed: {0}", ec.message()));
    return {};
}

Error LocalRuntime::RemoveEngine(const std::string& engineId, const std::string& accelerator) {
    EngineInfo engine;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->FindEngineLocked(engineId, engine)) {
            return MakeError(ErrorCode::ModelNotFound, TrF("The engine {0} is not known", engineId));
        }
    }
    // Every engine of this kind stops: the bundle may be the one running.
    for (const RunningEngineInfo& r : ListRunning()) {
        if (r.engineId == engineId) StopModel(r.modelId);
    }
    std::lock_guard<std::mutex> one(impl_->installMutex_);
    std::error_code ec;
    for (const auto& b : engine.bundles) {
        if (!b.installed) continue;
        if (!accelerator.empty() && b.accelerator != accelerator) continue;
        fs::remove_all(PathFromUtf8(b.installedPath), ec);
    }
    return {};
}

Error LocalRuntime::Ensure(const std::string& modelId, EngineEndpoint& outEndpoint, bool allowDownload) {
    if (!impl_->storageError_.empty()) {
        return MakeError(ErrorCode::ProviderError, impl_->storageError_);
    }
    // The owner's own use, from here on: whoever lends this computer lets go
    // of the lock below and of the memory.
    const std::shared_ptr<void> use = OwnUse::Begin();
    const bool lent = OwnUse::Lent();
    if (GivesWay()) return GaveWay();
    LocalModelInfo model;
    EngineInfo engine;
    DownloadPolicy policy;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (!impl_->FindModelLocked(modelId, model)) {
            return MakeError(ErrorCode::ModelNotFound, TrF("The model {0} is not known", modelId));
        }
        if (!impl_->FindEngineLocked(model.engineId, engine)) {
            return MakeError(ErrorCode::ModelNotFound,
                             TrF("{0} needs the engine {1}, which the gallery does not have", model.displayName,
                                 model.engineId));
        }
        policy = impl_->settings_.policy;
    }
    if (model.fit == ModelFit::TooLarge) {
        return MakeError(ErrorCode::ModelNotFound,
                         TrF("{0} is too large for this computer's memory", model.displayName), "too-large");
    }

    // Install what is missing, policy permitting.
    std::string exe, accelerator;
    bool haveEngine = false;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        haveEngine = impl_->InstalledEngineExecutableLocked(engine, exe, accelerator);
    }
    if (!haveEngine || !model.installed) {
        const bool may = policy == DownloadPolicy::Automatic ||
                         (policy == DownloadPolicy::Ask && allowDownload);
        if (!may) {
            return MakeError(ErrorCode::ModelNotFound,
                             NeedsInstallText(model.installed ? std::string() : model.displayName,
                                              haveEngine ? std::string() : engine.id,
                                              policy == DownloadPolicy::Never),
                             "needs-install");
        }
        Error error = impl_->DoInstallModel(modelId, nullptr);
        if (!error.IsOk()) return error;
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        impl_->FindModelLocked(modelId, model);
        if (!impl_->InstalledEngineExecutableLocked(engine, exe, accelerator)) {
            return MakeError(ErrorCode::ProviderError, TrF("The {0} engine could not be installed", engine.id));
        }
    }

    // The shared record: one engine per model across every application.
    ScopedFileLock lock(impl_->paths_.runtimeLock, 15000);
    if (!lock.Held()) {
        return MakeError(ErrorCode::Timeout, Tr("Another UltraAI program is using the local models. Try again in a moment."));
    }
    std::vector<RunningRecord> records = impl_->ReadRecords();
    impl_->SweepRecords(records, true);
    if (GivesWay()) return GaveWay();
    if (!lent) impl_->StopLentLocked(records, modelId);
    for (auto& r : records) {
        if (r.modelId != modelId || !r.pid) continue;
        if (!lent) r.lent = false;          // lent so far, the owner's from now on
        if (impl_->Healthy(r, 3000)) {
            r.lastUsedUnix = NowUnix();
            impl_->WriteRecords(records);
            outEndpoint.baseUrl    = r.baseUrl;
            outEndpoint.apiKey     = impl_->ApiKey();
            outEndpoint.modelAlias = modelId;
            outEndpoint.engineId   = r.engineId;
            outEndpoint.processId  = r.pid;
            return {};
        }
        // Recorded, alive, not answering: it is hung or still loading
        // under another owner. Give a loading one its time once.
        if (NowUnix() - r.startedUnix < StartTimeoutSeconds(model, impl_->settings_)) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(
                StartTimeoutSeconds(model, impl_->settings_));
            while (std::chrono::steady_clock::now() < deadline && IsEngineProcessAlive(r.pid)) {
                if (impl_->Healthy(r, 2000)) {
                    r.lastUsedUnix = NowUnix();
                    impl_->WriteRecords(records);
                    outEndpoint.baseUrl    = r.baseUrl;
                    outEndpoint.apiKey     = impl_->ApiKey();
                    outEndpoint.modelAlias = modelId;
                    outEndpoint.engineId   = r.engineId;
                    outEndpoint.processId  = r.pid;
                    return {};
                }
                if (GivesWay()) return GaveWay();
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
            }
        }
        impl_->StopRecord(r);
        r.pid = 0;
    }
    // A model that failed to start twice in a row is not tried again until
    // something changes (a reinstall clears the marker).
    int failures = 0;
    for (auto it = records.begin(); it != records.end();) {
        if (it->modelId == modelId && !it->pid) {
            failures = it->failures;
            it = records.erase(it);
        } else {
            ++it;
        }
    }
    if (failures >= 2) {
        RunningRecord marker;
        marker.modelId  = modelId;
        marker.engineId = engine.id;
        marker.failures = failures;
        records.push_back(marker);
        impl_->WriteRecords(records);
        return MakeError(ErrorCode::ProviderError,
                         TrF("{0} failed to start twice. Install it again to try once more; the log is in {1}",
                             model.displayName, PathToUtf8(impl_->paths_.logs)),
                         "start-failed");
    }

    RunningRecord started;
    Error error = impl_->StartEngineLocked(engine, exe, accelerator, model, started);
    if (!error.IsOk()) {
        // Giving way is no failure of the model; an earlier one is remembered.
        const bool gaveWay = error.code == ErrorCode::Cancelled;
        if (!gaveWay || failures > 0) {
            RunningRecord marker;
            marker.modelId  = modelId;
            marker.engineId = engine.id;
            marker.failures = failures + (gaveWay ? 0 : 1);
            records.push_back(marker);
        }
        impl_->WriteRecords(records);
        return error;
    }
    records.push_back(started);
    impl_->WriteRecords(records);
    outEndpoint.baseUrl    = started.baseUrl;
    outEndpoint.apiKey     = impl_->ApiKey();
    outEndpoint.modelAlias = modelId;
    outEndpoint.engineId   = engine.id;
    outEndpoint.processId  = started.pid;
    return {};
}

void LocalRuntime::Touch(const EngineEndpoint& endpoint) {
    const int64_t now = NowUnix();
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        int64_t& last = impl_->lastTouchWritten_[endpoint.baseUrl];
        if (now - last < 30) return;        // the record takes a touch every 30 s at most
        last = now;
    }
    ScopedFileLock lock(impl_->paths_.runtimeLock, 2000);
    if (!lock.Held()) return;
    std::vector<RunningRecord> records = impl_->ReadRecords();
    for (auto& r : records) {
        if (r.baseUrl == endpoint.baseUrl) r.lastUsedUnix = now;
    }
    impl_->WriteRecords(records);
}

bool LocalRuntime::Runs(const EngineEndpoint& endpoint) const {
    return IsEngineProcessAlive(endpoint.processId);
}

void LocalRuntime::StopLent(const std::string& exceptModelId) {
    // Asked before every request of the owner's: a look costs a short file,
    // the lock is taken only when there is something to stop.
    const auto lends = [&](const std::vector<RunningRecord>& records) {
        return std::any_of(records.begin(), records.end(), [&](const RunningRecord& r) {
            return r.pid && r.lent && r.modelId != exceptModelId;
        });
    };
    if (!lends(impl_->ReadRecords())) return;
    ScopedFileLock lock(impl_->paths_.runtimeLock, 5000);
    if (!lock.Held()) return;
    std::vector<RunningRecord> records = impl_->ReadRecords();
    impl_->StopLentLocked(records, exceptModelId);
    impl_->WriteRecords(records);
}

void LocalRuntime::StopIdle() {
    ScopedFileLock lock(impl_->paths_.runtimeLock, 5000);
    if (!lock.Held()) return;
    std::vector<RunningRecord> records = impl_->ReadRecords();
    impl_->SweepRecords(records, true);
    impl_->WriteRecords(records);
}

void LocalRuntime::StopAll() {
    ScopedFileLock lock(impl_->paths_.runtimeLock, 5000);
    std::vector<RunningRecord> records = impl_->ReadRecords();
    for (const auto& r : records) {
        if (r.pid) impl_->StopRecord(r);
    }
    std::vector<RunningRecord> markers;
    for (const auto& r : records) {
        if (!r.pid) markers.push_back(r);
    }
    impl_->WriteRecords(markers);
    if (lock.Held()) impl_->RemoveReplacedLocked(markers);
}

void LocalRuntime::StopModel(const std::string& modelId) {
    ScopedFileLock lock(impl_->paths_.runtimeLock, 5000);
    std::vector<RunningRecord> records = impl_->ReadRecords();
    for (auto it = records.begin(); it != records.end();) {
        if (it->modelId == modelId) {
            if (it->pid) impl_->StopRecord(*it);
            it = records.erase(it);     // a failure marker goes too: a stop is a fresh start
        } else {
            ++it;
        }
    }
    impl_->WriteRecords(records);
    if (lock.Held()) impl_->RemoveReplacedLocked(records);
}

LocalRuntimeSettings LocalRuntime::GetSettings() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->settings_;
}

void LocalRuntime::SetSettings(const LocalRuntimeSettings& settings) {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    LocalRuntimeSettings next = settings;
    // Keys pinned for one server say nothing about another: a new gallery
    // address that came without keys of its own starts unpinned.
    if (next.galleryUrl != impl_->settings_.galleryUrl && next.trustedKeys == impl_->settings_.trustedKeys) {
        next.trustedKeys.clear();
    }
    next.catalogueSources = NormalizeSources(next.catalogueSources);
    auto same = [](const CatalogueSource& a, const CatalogueSource& b) {
        return a.id == b.id && a.url == b.url && a.enabled == b.enabled;
    };
    const bool sourcesChanged = !std::equal(next.catalogueSources.begin(), next.catalogueSources.end(),
                                            impl_->settings_.catalogueSources.begin(),
                                            impl_->settings_.catalogueSources.end(), same);
    // The copy of a source that is gone, or points somewhere else now, says
    // nothing about what the list holds.
    std::error_code ec;
    for (const CatalogueSource& old : impl_->settings_.catalogueSources) {
        auto kept = std::find_if(next.catalogueSources.begin(), next.catalogueSources.end(),
                                 [&](const CatalogueSource& n) { return n.id == old.id; });
        if (kept == next.catalogueSources.end() || kept->url != old.url) {
            fs::remove(impl_->paths_.catalogues / PathFromUtf8(old.id + ".json"), ec);
        }
    }
    impl_->settings_ = next;
    impl_->SaveSettings();
    if (sourcesChanged) impl_->LoadSourceCopiesLocked();
}

Error LocalRuntime::RefreshGallery() {
    std::string url;
    std::vector<std::string> trustedKeys;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        url = impl_->settings_.galleryUrl;
        trustedKeys = impl_->settings_.trustedKeys;
    }
    // No gallery address: the copies shipped with the framework stay in use.
    if (url.empty()) return {};
    if (!impl_->transport_) {
        return MakeError(ErrorCode::NetworkError, "this build has no network transport");
    }
    // One document: its bytes and, when it comes with one, its signature
    // (the X-UltraAI-Signature header, else <url>.sig).
    struct Fetched {
        std::string body;
        std::string signature;
    };
    auto fetchText = [&](const std::string& u, std::string& out, std::string* outSignature) -> Error {
        TransportRequest req;
        req.method    = "GET";
        req.url       = u;
        req.timeoutMs = 30000;
        Error error;
        const TransportResponse resp = impl_->transport_->Request(req, &error);
        if (!error.IsOk()) return error;
        if (resp.statusCode != 200) {
            return MakeError(ErrorCode::NetworkError,
                             TrF("{0} answered with HTTP {1}", u, resp.statusCode));
        }
        out = resp.body;
        if (outSignature) *outSignature = resp.GetHeader("X-UltraAI-Signature");
        return {};
    };
    auto fetchDocument = [&](const std::string& u, Fetched& out) -> Error {
        Error error = fetchText(u, out.body, &out.signature);
        if (!error.IsOk()) return error;
        if (out.signature.empty()) {
            std::string sig;
            if (fetchText(u + ".sig", sig, nullptr).IsOk()) out.signature = sig;
        }
        return {};
    };
    auto badSignature = [](const std::string& what) {
        Error e = MakeError(ErrorCode::ProviderError,
                            TrF("The gallery is not signed by a key this computer trusts ({0}). Nothing was changed.",
                                what));
        e.providerCode = "bad-signature";
        return e;
    };
    const size_t slash = url.rfind('/');
    const std::string base = slash == std::string::npos ? std::string() : url.substr(0, slash + 1);

    Fetched index;
    Error error = fetchDocument(url, index);
    if (!error.IsOk()) return error;
    Gallery gallery;
    std::string parseError;
    if (!ParseGallery(index.body, gallery, parseError)) {
        return MakeError(ErrorCode::ProviderError, TrF("The gallery could not be read: {0}", parseError));
    }

    // The keys: the pinned ones, else - trust on first use - the ones the
    // server publishes beside the index, kept when the index verifies
    // against them. A gallery that publishes none stays unsigned.
    std::vector<std::string> pinNow;
    if (trustedKeys.empty()) {
        std::string keysText;
        std::vector<std::string> published;
        if (fetchText(base + "keys.json", keysText, nullptr).IsOk() && ParseGalleryKeys(keysText, published)) {
            if (!VerifyDocumentSignature(index.body, index.signature, published)) return badSignature("index.json");
            trustedKeys = published;
            pinNow = published;
        }
    }
    const bool signedGallery = !trustedKeys.empty();
    if (signedGallery && !VerifyDocumentSignature(index.body, index.signature, trustedKeys)) {
        return badSignature("index.json");
    }

    // The catalogue and the topics sit beside the index. One that is not
    // there keeps the copy in use (a plain mirror may publish no topics);
    // one that is there must verify when the gallery is signed.
    Fetched catalogueDoc, topicsDoc;
    Catalogue catalogue;
    Topics topics;
    bool haveCatalogue = false, haveTopics = false;
    if (fetchDocument(base + "catalogue.json", catalogueDoc).IsOk()) {
        if (signedGallery && !VerifyDocumentSignature(catalogueDoc.body, catalogueDoc.signature, trustedKeys)) {
            return badSignature("catalogue.json");
        }
        haveCatalogue = ParseCatalogue(catalogueDoc.body, catalogue, parseError);
    }
    if (fetchDocument(base + "topics.json", topicsDoc).IsOk()) {
        if (signedGallery && !VerifyDocumentSignature(topicsDoc.body, topicsDoc.signature, trustedKeys)) {
            return badSignature("topics.json");
        }
        haveTopics = ParseTopics(topicsDoc.body, topics, parseError);
    }

    std::string writeError;
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    if (!pinNow.empty() && impl_->settings_.trustedKeys.empty()) {
        impl_->settings_.trustedKeys = pinNow;
        impl_->SaveSettings();
    }
    impl_->gallery_ = gallery;
    WriteFileAtomic(impl_->paths_.galleryJson, index.body, writeError);
    if (haveCatalogue) {
        impl_->catalogue_ = catalogue;
        WriteFileAtomic(impl_->paths_.catalogueJson, catalogueDoc.body, writeError);
    }
    if (haveTopics) {
        impl_->topics_ = topics;
        WriteFileAtomic(impl_->paths_.topicsJson, topicsDoc.body, writeError);
    }
    return {};
}

std::string LocalRuntime::GalleryPublished() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->gallery_.published;
}

Error LocalRuntime::RefreshCatalogueSources(std::vector<CatalogueSourceStatus>* outStatus) {
    std::vector<CatalogueSource> sources;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        sources = impl_->settings_.catalogueSources;
    }
    if (outStatus) outStatus->clear();
    Error first;
    for (const CatalogueSource& source : sources) {
        if (!source.enabled) continue;
        CatalogueSourceStatus status;
        status.source = source;
        std::string body, parseError;
        SourceCopy copy;
        status.error = impl_->GetText(ResolveSourceUrl(source.url), 60000, body);
        if (status.error.IsOk() &&
            !ParseCatalogueSourceDocument(body, source, copy.models, copy.skipped, parseError)) {
            status.error = MakeError(ErrorCode::ProviderError,
                                     TrF("The list of {0} could not be read: {1}", source.name, parseError));
        }
        if (status.error.IsOk()) {
            copy.fetched = TodayText();
            status.models  = static_cast<int>(copy.models.size());
            status.skipped = copy.skipped;
            status.fetched = copy.fetched;
            std::string writeError;
            WriteFileAtomic(impl_->paths_.catalogues / PathFromUtf8(source.id + ".json"),
                            SerializeSourceCache(source, copy.fetched, copy.skipped, copy.models), writeError);
            std::lock_guard<std::mutex> lock(impl_->mutex_);
            // The settings may have moved on while the download ran.
            const auto& now = impl_->settings_.catalogueSources;
            if (std::any_of(now.begin(), now.end(), [&](const CatalogueSource& s) {
                    return s.id == source.id && s.url == source.url && s.enabled; })) {
                impl_->sourceCopies_[source.id] = std::move(copy);
            }
        } else {
            if (first.IsOk()) first = status.error;
            // The earlier copy stays in use; say what it holds.
            std::lock_guard<std::mutex> lock(impl_->mutex_);
            auto kept = impl_->sourceCopies_.find(source.id);
            if (kept != impl_->sourceCopies_.end()) {
                status.models  = static_cast<int>(kept->second.models.size());
                status.skipped = kept->second.skipped;
                status.fetched = kept->second.fetched;
            }
        }
        if (outStatus) outStatus->push_back(std::move(status));
    }
    return first;
}

std::vector<CatalogueSourceStatus> LocalRuntime::ListCatalogueSources() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    std::vector<CatalogueSourceStatus> out;
    for (const CatalogueSource& source : impl_->settings_.catalogueSources) {
        CatalogueSourceStatus status;
        status.source = source;
        auto copy = impl_->sourceCopies_.find(source.id);
        if (copy != impl_->sourceCopies_.end()) {
            status.models  = static_cast<int>(copy->second.models.size());
            status.skipped = copy->second.skipped;
            status.fetched = copy->second.fetched;
        }
        out.push_back(std::move(status));
    }
    return out;
}

Error LocalRuntime::ProbeModel(const std::string& modelId, LocalModelInfo& out) {
    if (!FindModel(modelId, out)) {
        return MakeError(ErrorCode::ModelNotFound, TrF("The model {0} is not known", modelId));
    }
    Error first;
    bool learned = false;
    for (LocalModelFile f : out.files) {
        if ((f.sizeBytes && !f.sha256.empty()) || f.url.empty()) continue;
        const uint64_t sizeBefore = f.sizeBytes;
        const std::string shaBefore = f.sha256;
        const Error error = impl_->QueryHostFile(f);
        if (!error.IsOk()) {
            if (first.IsOk()) first = error;
            continue;
        }
        if (f.sizeBytes == sizeBefore && f.sha256 == shaBefore) continue;
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        impl_->fileFacts_[f.url] = FileFacts{f.sizeBytes, f.sha256};
        learned = true;
    }
    if (learned) {
        {
            std::lock_guard<std::mutex> lock(impl_->mutex_);
            impl_->SaveFileFactsLocked();
        }
        FindModel(modelId, out);
    }
    return first;
}

std::string LocalRuntime::CapabilityOf(const std::string& modelId) const {
    LocalModelInfo model;
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->FindModelLocked(modelId, model) ? model.capability : std::string();
}

// ===== Topics =====

std::vector<ModelTopic> LocalRuntime::ListTopics() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->topics_.topics;
}

bool LocalRuntime::FindTopic(const std::string& topicId, ModelTopic& out) const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    const ModelTopic* t = impl_->topics_.Find(topicId);
    if (!t) return false;
    out = *t;
    return true;
}

TopicPreferences LocalRuntime::GetTopicPreferences() const {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    return impl_->topicPreferences_;
}

void LocalRuntime::SetTopicPreferences(const TopicPreferences& preferences) {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    impl_->topicPreferences_ = preferences;
    impl_->SaveTopicPreferences();
}

void LocalRuntime::SetTopicModel(const std::string& topicId, const std::string& modelId) {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    impl_->topicPreferences_.choices[topicId].modelId = modelId;
    impl_->SaveTopicPreferences();
}

std::string LocalRuntime::ModelForTopic(const std::string& topicId) const {
    ModelTopic topic;
    TopicChoice choice;
    bool haveChoice = false;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        const ModelTopic* t = impl_->topics_.Find(topicId);
        if (!t) return {};
        topic = *t;
        auto it = impl_->topicPreferences_.choices.find(topicId);
        if (it != impl_->topicPreferences_.choices.end()) {
            choice = it->second;
            haveChoice = true;
        }
    }
    const std::vector<LocalModelInfo> models = ListModels(topic.capability);
    return ResolveTopicModel(topic, haveChoice ? &choice : nullptr, models,
                             Recommend(topic.capability).id);
}

std::vector<LocalModelInfo> LocalRuntime::NewModels() const {
    std::vector<std::string> seen;
    std::vector<std::string> catalogueIds;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (impl_->topicPreferences_.newModels == NewModelPolicy::Ignore) return {};
        seen = impl_->topicPreferences_.seenModels;
        for (const auto& m : impl_->catalogue_.models) catalogueIds.push_back(m.id);
    }
    std::vector<LocalModelInfo> out;
    for (const LocalModelInfo& m : ListModels()) {
        if (m.source != LocalModelSource::Catalogue || m.installed) continue;
        if (std::find(seen.begin(), seen.end(), m.id) != seen.end()) continue;
        if (std::find(catalogueIds.begin(), catalogueIds.end(), m.id) == catalogueIds.end()) continue;
        out.push_back(m);
    }
    return out;
}

void LocalRuntime::MarkModelsSeen(const std::vector<std::string>& modelIds) {
    std::lock_guard<std::mutex> lock(impl_->mutex_);
    auto& seen = impl_->topicPreferences_.seenModels;
    std::vector<std::string> ids = modelIds;
    if (ids.empty()) {
        for (const auto& m : impl_->catalogue_.models) ids.push_back(m.id);
    }
    for (const auto& id : ids) {
        if (std::find(seen.begin(), seen.end(), id) == seen.end()) seen.push_back(id);
    }
    impl_->SaveTopicPreferences();
}

std::vector<std::string> LocalRuntime::ApplyTopicUpdates(InstallProgressCallback onProgress) {
    std::vector<ModelTopic> topics;
    TopicPreferences prefs;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex_);
        if (impl_->settings_.policy == DownloadPolicy::Never) return {};
        topics = impl_->topics_.topics;
        prefs = impl_->topicPreferences_;
    }
    std::vector<std::string> wanted;
    auto want = [&](const std::string& id) {
        if (id.empty() || std::find(wanted.begin(), wanted.end(), id) != wanted.end()) return;
        LocalModelInfo m;
        if (!FindModel(id, m) || m.installed || m.fit == ModelFit::TooLarge) return;
        wanted.push_back(id);
    };
    for (const ModelTopic& topic : topics) {
        auto it = prefs.choices.find(topic.id);
        const bool follows = it == prefs.choices.end() || it->second.modelId.empty();
        const bool autoInstall = it == prefs.choices.end() || it->second.autoInstall;
        if (follows && autoInstall) want(ModelForTopic(topic.id));
    }
    if (prefs.newModels == NewModelPolicy::Automatic) {
        for (const LocalModelInfo& m : NewModels()) {
            for (const ModelTopic& topic : topics) {
                auto it = prefs.choices.find(topic.id);
                const bool follows = it == prefs.choices.end() || it->second.modelId.empty();
                if (follows && topic.ServerDefault() == m.id) want(m.id);
            }
        }
    }
    std::vector<std::string> jobs;
    for (const std::string& id : wanted) jobs.push_back(InstallModel(id, onProgress));
    return jobs;
}

} // namespace UltraAI

