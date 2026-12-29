// Apps/UltraMail/engine/UltraMailSenderIconCache.cpp
// Version: 0.3.1 - a loader that is fetching counts as a worker (WorkerMark), for the
//                  program's end
// Version: 0.3.0 - a website's icon is found by UltraNet (UltraNetSiteIcon.h)
// Version: 0.2.0 - the loader threads (Request), website icons, keys
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailSenderIconCache.h"
#include "UltraMailWorkers.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraNet/UltraNetSiteIcon.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>
#include <utility>

using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

namespace fs = std::filesystem;

namespace UltraMail {

namespace {

// The extensions a cached icon may have, newest lookup first. Kept in one
// place so IconForBrand and Store cannot disagree about where a file lands.
const char* const kExtensions[] = { "png", "ico", "svg", "jpg", "gif", "webp" };

int64_t Now() { return static_cast<int64_t>(std::time(nullptr)); }

constexpr const char* kSitePrefix = "site:";
// Website icons have a folder of their own, so a domain can never be taken
// for a brand id or the other way round.
constexpr const char* kSiteFolder = "sites";
// Loader threads at most; each ends after this long with nothing to do.
constexpr int kMaxLoaders = 3;
constexpr auto kLoaderIdle = std::chrono::seconds(20);

bool IsSiteKey(const std::string& key) { return key.rfind(kSitePrefix, 0) == 0; }

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A registry brand id: what the brand table uses, and safe as a file name.
bool ValidBrandId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return false;
    return true;
}

bool ValidKey(const std::string& key) {
    return IsSiteKey(key) ? UltraNet_IsSiteHost(key.substr(5)) : ValidBrandId(key);
}

} // namespace

std::string SiteIconKey(const std::string& domain) {
    const std::string reg = RegistrableDomain(Lower(domain));
    return UltraNet_IsSiteHost(reg) ? std::string(kSitePrefix) + reg : std::string();
}

// ---------------------------------------------------------------------------
// The loader
// ---------------------------------------------------------------------------
// Shared by the cache and its loader threads. The threads are detached and
// hold it, not the cache: a cache that goes away sets `owner` to null, and a
// thread whose download is still in flight then drops it and ends.
struct SenderIconCache::Loader {
    std::mutex              mutex;
    std::condition_variable wake;
    std::deque<std::string> queue;
    SenderIconCache*        owner    = nullptr;
    int                     threads  = 0;
    int                     idle     = 0;
    int                     inFlight = 0;
};

namespace {

// One key's download, outside every lock: a registry icon, or a website's
// (its home page's <link rel="icon">, then /favicon.ico).
bool CarryOut(const std::string& iconUrl, const std::string& siteDomain,
              const SenderIconCache::Fetcher& fetcher,
              const SenderIconCache::PageFetcher& pageFetcher,
              std::vector<uint8_t>& bytes) {
    if (!iconUrl.empty())
        return fetcher(iconUrl, bytes) && !UltraNet_ImageExtension(bytes).empty();
    return UltraNet_FetchSiteIcon({ "https://" + siteDomain + "/", "https://www." + siteDomain + "/" },
                                  { fetcher, pageFetcher }, bytes);
}

} // namespace

void RunIconLoader(std::shared_ptr<SenderIconCache::Loader> loader) {
    std::unique_lock<std::mutex> lock(loader->mutex);
    for (;;) {
        ++loader->idle;
        const bool woken = loader->wake.wait_for(lock, kLoaderIdle, [&loader] {
            return !loader->owner || !loader->queue.empty();
        });
        --loader->idle;
        if (!loader->owner || !woken) { --loader->threads; return; }

        const std::string key = loader->queue.front();
        loader->queue.pop_front();
        // Lock order: the loader's, then the cache's (PlanFetch, Finish).
        const SenderIconCache::FetchPlan plan = loader->owner->PlanFetch(key);
        if (plan.Empty()) continue;
        ++loader->inFlight;
        lock.unlock();

        std::vector<uint8_t> bytes;
        bool fetched = false;
        {
            const WorkerMark mark;   // idle, it holds nothing the program's end takes away
            fetched = CarryOut(plan.iconUrl, plan.siteDomain, plan.fetcher, plan.pageFetcher, bytes);
        }

        lock.lock();
        --loader->inFlight;
        if (!loader->owner) { --loader->threads; return; }
        SenderIconCache::ReadyHandler ready;
        const std::string stored = loader->owner->Finish(key, fetched, bytes, &ready);
        // Still under the loader's lock, so the cache (and whoever set the
        // handler) is alive while it runs; it only posts to the UI thread.
        if (!stored.empty() && ready) ready(key);
    }
}

SenderIconCache::SenderIconCache() : loader_(std::make_shared<Loader>()) {
    loader_->owner = this;
}

SenderIconCache::~SenderIconCache() {
    std::lock_guard<std::mutex> lock(loader_->mutex);
    loader_->owner = nullptr;
    loader_->queue.clear();
    loader_->wake.notify_all();
}

void SenderIconCache::Request(const std::string& key) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ValidKey(key) || !network_ || !fetcher_ || root_.empty()) return;
        if (IsSiteKey(key) && !siteIcons_) return;
        if (!PathFor(key).empty()) return;              // cached already
        if (!requested_.insert(key).second) return;     // asked for this session
    }
    std::lock_guard<std::mutex> lock(loader_->mutex);
    if (!loader_->owner) return;
    loader_->queue.push_back(key);
    if (loader_->idle > 0) {
        loader_->wake.notify_one();
    } else if (loader_->threads < kMaxLoaders) {
        ++loader_->threads;
        std::thread(RunIconLoader, loader_).detach();
    }
}

std::size_t SenderIconCache::PendingCount() const {
    std::lock_guard<std::mutex> lock(loader_->mutex);
    return loader_->queue.size() + static_cast<std::size_t>(loader_->inFlight);
}

SenderIconCache::FetchPlan SenderIconCache::PlanFetch(const std::string& key) {
    FetchPlan plan;
    std::lock_guard<std::mutex> lock(mutex_);
    if (root_.empty() || !network_ || !fetcher_ || !ValidKey(key)) return plan;
    if (!PathFor(key).empty() || !RetryAllowed(key)) return plan;
    if (IsSiteKey(key)) {
        if (!siteIcons_) return plan;
        plan.siteDomain  = key.substr(5);
        plan.pageFetcher = pageFetcher_;
    } else {
        const SenderBrand* brand = BrandById(key);
        if (!brand || brand->iconUrl.empty()) return plan;
        plan.iconUrl = brand->iconUrl;
    }
    plan.fetcher = fetcher_;
    return plan;
}

std::string SenderIconCache::Finish(const std::string& key, bool fetched,
                                    const std::vector<uint8_t>& bytes, ReadyHandler* ready) {
    const std::string stored = fetched ? Store(key, bytes) : std::string();
    std::lock_guard<std::mutex> lock(mutex_);
    if (stored.empty()) NoteFailure(key);   // a body that is not an image is a failure too
    if (ready) *ready = ready_;
    return stored;
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
void SenderIconCache::SetRoot(std::string directory) {
    std::lock_guard<std::mutex> lock(mutex_);
    root_ = std::move(directory);
    resolved_.clear();
    primed_ = false;
}

std::string SenderIconCache::Root() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return root_;
}

void SenderIconCache::SetFetcher(Fetcher fetcher) {
    std::lock_guard<std::mutex> lock(mutex_);
    fetcher_ = std::move(fetcher);
}

void SenderIconCache::SetPageFetcher(PageFetcher fetcher) {
    std::lock_guard<std::mutex> lock(mutex_);
    pageFetcher_ = std::move(fetcher);
}

void SenderIconCache::SetReadyHandler(ReadyHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    ready_ = std::move(handler);
}

void SenderIconCache::SetNetworkEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (enabled && !network_) requested_.clear();   // everything may be asked for again
    network_ = enabled;
}

bool SenderIconCache::NetworkEnabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return network_;
}

void SenderIconCache::SetSiteIconsEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    siteIcons_ = enabled;
}

bool SenderIconCache::SiteIconsEnabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return siteIcons_;
}

void SenderIconCache::SetRetryInterval(int64_t seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    retrySeconds_ = seconds;
}

// ---------------------------------------------------------------------------
// The folder
// ---------------------------------------------------------------------------
// The folder a key's files live in, and their name without the extension.
static void Locate(const std::string& root, const std::string& key,
                   fs::path& folder, std::string& name) {
    folder = PathFromUtf8(root);
    if (IsSiteKey(key)) {
        folder /= kSiteFolder;
        name = key.substr(5);
    } else {
        name = key;
    }
}

// Every icon in the folder (and in sites/) into resolved_, in one listing of
// each; where a key has files of two kinds, the earlier in kExtensions wins.
void SenderIconCache::Prime() const {
    if (primed_ || root_.empty()) return;
    primed_ = true;
    std::map<std::string, std::size_t> rank;
    auto scan = [this, &rank](const fs::path& folder, const std::string& prefix) {
        std::error_code ec;
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const fs::path& p = it->path();
            std::string ext = Lower(PathToUtf8(p.extension()));
            if (ext.size() < 2) continue;
            ext.erase(0, 1);
            const std::size_t at = static_cast<std::size_t>(
                std::find_if(std::begin(kExtensions), std::end(kExtensions),
                             [&ext](const char* e) { return ext == e; }) -
                std::begin(kExtensions));
            if (at == std::size(kExtensions)) continue;   // .missing, .part
            const std::string key = prefix + PathToUtf8(p.stem());
            if (!ValidKey(key)) continue;
            if (const auto r = rank.find(key); r != rank.end() && r->second <= at) continue;
            rank[key] = at;
            resolved_[key] = PathToUtf8(p);
        }
    };
    scan(PathFromUtf8(root_), "");
    scan(PathFromUtf8(root_) / kSiteFolder, kSitePrefix);
}

std::string SenderIconCache::PathFor(const std::string& key) const {
    if (root_.empty() || !ValidKey(key)) return "";
    Prime();
    if (const auto memo = resolved_.find(key); memo != resolved_.end())
        return memo->second;
    return "";   // not in the folder; Store() adds it when it is
}

std::string SenderIconCache::IconForKey(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return PathFor(key);
}

std::string SenderIconCache::IconForBrand(const std::string& brandId) const {
    return IconForKey(brandId);
}

std::string SenderIconCache::IconForAddress(const std::string& address) const {
    const SenderBrand* brand = BrandForAddress(address);
    return brand ? IconForBrand(brand->id) : std::string();
}

bool SenderIconCache::RetryAllowed(const std::string& key) const {
    if (root_.empty()) return false;
    fs::path folder;
    std::string name;
    Locate(root_, key, folder, name);
    const fs::path marker = folder / PathFromUtf8(name + ".missing");
    std::error_code ec;
    if (!fs::exists(marker, ec)) return true;
    std::ifstream in(marker);
    int64_t when = 0;
    in >> when;
    return Now() - when >= retrySeconds_;
}

void SenderIconCache::NoteFailure(const std::string& key) {
    if (root_.empty() || !ValidKey(key)) return;
    fs::path folder;
    std::string name;
    Locate(root_, key, folder, name);
    std::error_code ec;
    fs::create_directories(folder, ec);
    std::ofstream out(folder / PathFromUtf8(name + ".missing"), std::ios::trunc);
    if (out) out << Now() << "\n";
}

std::string SenderIconCache::Store(const std::string& key,
                                   const std::vector<uint8_t>& bytes) {
    const std::string ext = UltraNet_ImageExtension(bytes);
    std::lock_guard<std::mutex> lock(mutex_);
    if (root_.empty() || !ValidKey(key) || ext.empty()) return "";

    fs::path folder;
    std::string name;
    Locate(root_, key, folder, name);
    std::error_code ec;
    fs::create_directories(folder, ec);
    const fs::path path = folder / PathFromUtf8(name + "." + ext);
    // Write beside the target and rename, so a half-written icon is never seen
    // by the UI thread reading the same folder.
    const fs::path temp = folder / PathFromUtf8(name + ".part");
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return "";
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
        if (!out) return "";
    }
    fs::rename(temp, path, ec);
    if (ec) { fs::remove(temp, ec); return ""; }
    fs::remove(folder / PathFromUtf8(name + ".missing"), ec);
    resolved_[key] = PathToUtf8(path);
    return PathToUtf8(path);
}

std::string SenderIconCache::EnsureIconForBrand(const SenderBrand& brand) {
    Fetcher fetcher;
    std::string url;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (const std::string cached = PathFor(brand.id); !cached.empty()) return cached;
        if (!network_ || !fetcher_ || brand.iconUrl.empty()) return "";
        if (!RetryAllowed(brand.id)) return "";
        fetcher = fetcher_;
        url     = brand.iconUrl;
    }

    // The fetch runs outside the lock: it is a network round trip, and the UI
    // thread must be able to read cached icons while it is in flight.
    std::vector<uint8_t> bytes;
    if (!fetcher(url, bytes) || bytes.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        NoteFailure(brand.id);
        return "";
    }
    const std::string stored = Store(brand.id, bytes);
    if (stored.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        NoteFailure(brand.id);   // a body that is not an image is a failure too
    }
    return stored;
}

std::string SenderIconCache::EnsureIconForAddress(const std::string& address) {
    const SenderBrand* brand = BrandForAddress(address);
    return brand ? EnsureIconForBrand(*brand) : std::string();
}

int SenderIconCache::WarmAll() {
    int stored = 0;
    for (const auto& brand : KnownBrands())
        if (!EnsureIconForBrand(brand).empty()) ++stored;
    return stored;
}

int SenderIconCache::CachedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (root_.empty()) return 0;
    int count = 0;
    for (const auto& brand : KnownBrands())
        if (!PathFor(brand.id).empty()) ++count;
    return count;
}

} // namespace UltraMail
