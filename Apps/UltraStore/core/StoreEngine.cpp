// Apps/UltraStore/core/StoreEngine.cpp
// Install, update, remove, collect (StoreEngine.h).
// Version: 0.5.0 - the installed apps in the application menu
// Version: 0.4.0 - SyncLicences
// Version: 0.3.1 - the messages a person reads through Tr, as whole sentences
// Version: 0.3.0 - the update terms of a purchase, the licence file
// Version: 0.2.0 - the URL signer for restricted packages
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StoreEngine.h"

#include "Purchase.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <filesystem>
#include <system_error>

namespace UltraStore {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

StoreEngine::StoreEngine(std::string rootUtf8) : root_(std::move(rootUtf8)), menu_(root_) {}
StoreEngine::~StoreEngine() = default;

void StoreEngine::SetUrlSigner(UrlSigner signer) {
    std::lock_guard<std::mutex> lock(signerMutex_);
    signer_ = std::move(signer);
}

StoreEngine::UrlSigner StoreEngine::Signer() const {
    std::lock_guard<std::mutex> lock(signerMutex_);
    return signer_;
}

std::string StoreEngine::CacheDir() const { return PathToUtf8(PathFromUtf8(root_) / "cache"); }
std::string StoreEngine::DownloadsDir() const { return PathToUtf8(PathFromUtf8(root_) / "downloads"); }

Result<void> StoreEngine::Open() {
    if (root_.empty()) return Result<void>::Failure(ErrorCode::InvalidArgument, Tr("The store has no folder"));
    std::error_code ec;
    const fs::path root = PathFromUtf8(root_);
    for (const char* sub : {"cache", "downloads", "apps", "components"}) {
        fs::create_directories(root / sub, ec);
        if (ec) return Result<void>::Failure(ErrorCode::IoError, Tr("The store folder could not be created"), PathToUtf8(root / sub));
    }
    if (const auto r = registry_.Open(PathToUtf8(root / "registry.sqlite")); !r) return r;
    downloader_ = std::make_unique<Downloader>(DownloadsDir());
    installer_ = std::make_unique<ArchiveInstaller>(root_, registry_);
    return Result<void>::Succeed();
}

Result<InstallOutcome> StoreEngine::Run(const Catalog& catalog, const Component& app, const Release& release,
                                        const PlatformInfo& platform, const EngineCallbacks& callbacks) {
    using R = Result<InstallOutcome>;
    if (!registry_.IsOpen()) return R::Failure(ErrorCode::InvalidArgument, Tr("The store is not open"));
    const Result<InstallPlan> plan = PackageResolver::Plan(catalog, app, release, platform, registry_.Versions());
    if (!plan) return R::Failure(plan.error.code, plan.error.message, plan.error.detail);

    InstallOutcome outcome;
    outcome.plan = plan.Value();
    for (const InstallStep& step : outcome.plan.steps) {
        if (step.alreadyInstalled) continue;
        if (callbacks.onStep) callbacks.onStep(step);
        if (!ArchiveInstaller::SupportsFormat(step.package->format)) {
            return R::Failure(ErrorCode::NotAvailable,
                              TrF("This UltraStore cannot unpack {0} packages ({1})", step.package->format, step.component->name));
        }
        DownloadProgress progress;
        if (callbacks.onDownload) {
            progress = [&](int64_t done, int64_t total) { return callbacks.onDownload(step, done, total); };
        }
        // A restricted package needs the URL the payment service signs for a
        // buyer; a free one is fetched as the catalog says.
        Package fetched = *step.package;
        if (fetched.url.find("/restricted/") != std::string::npos) {
            const UrlSigner signer = Signer();
            const std::string signed_ = signer ? signer(*step.package, app) : std::string();
            if (signed_.empty()) {
                return R::Failure(ErrorCode::NotAvailable, TrF("{0} is a paid app: buy it first, then install", step.component->name),
                                  "the package is in restricted/ and this machine has no licence for " + app.id);
            }
            fetched.url = signed_;
        }
        const Result<std::string> file = downloader_->Fetch(fetched, progress);
        if (!file) return R::Failure(file.error.code, step.component->name + ": " + file.error.message, file.error.detail);
        outcome.bytesDownloaded += step.package->size;

        InstallProgress unpack;
        if (callbacks.onUnpack) {
            unpack = [&](uint64_t done, uint64_t total, const std::string& f) { return callbacks.onUnpack(step, done, total, f); };
        }
        const Result<void> installed = installer_->Install(step, file.Value(), unpack);
        if (!installed) return R::Failure(installed.error.code, step.component->name + ": " + installed.error.message, installed.error.detail);
        std::error_code ec;
        fs::remove(PathFromUtf8(file.Value()), ec);   // unpacked: the download has done its work
        outcome.installed.push_back(step.component->id + " " + step.release->version);
    }
    // A bought app gets its licence beside its versions; a failure to write
    // it is not a failed install (the registry still has the licence).
    if (registry_.GetLicence(app.id)) WriteLicenceFile(app.id);
    // Nor is an app the menu does not get: the store starts it all the same.
    const auto current = registry_.Current(app.id);
    const auto rows = registry_.All();
    if (current && rows) {
        if (const auto put = menu_.Put(current.Value(), rows.Value(), &app); !put) outcome.menuError = put.error.message;
    }
    return R::Succeed(std::move(outcome));
}

void StoreEngine::AddMissingMenuEntries(const Catalog& catalog) {
    if (!menu_.Available() || !registry_.IsOpen()) return;
    const auto rows = registry_.All();
    if (!rows) return;
    for (const InstalledRecord& r : rows.Value()) {
        if (r.kind == ComponentKind::App && r.current && menu_.EntryName(r.id).empty()) menu_.Put(r, rows.Value(), catalog.FindApp(r.id));
    }
}

bool StoreEngine::PurchaseCovers(std::string_view appId, const Release& release) const {
    const auto licence = registry_.GetLicence(appId);
    if (!licence) return true;
    const auto terms = ParseLicence(licence.Value().token);
    return !terms || terms.Value().Covers(release.date);
}

Result<void> StoreEngine::WriteLicenceFile(std::string_view appId) {
    const auto licence = registry_.GetLicence(appId);
    if (!licence) return Result<void>::Failure(licence.error.code, licence.error.message, licence.error.detail);
    return UltraStore::WriteLicenceFile(LicenceFilePath(root_, std::string(appId)), licence.Value().token);
}

Result<LicenceSync> StoreEngine::SyncLicences(const std::string& paymentUrl, const std::string& licenceKeyHex, const HttpCall& http) {
    const auto sync = UltraStore::SyncLicences(registry_, paymentUrl, licenceKeyHex, http);
    if (!sync) return sync;
    std::error_code ec;
    for (const std::string& app : sync.Value().revoked) fs::remove(PathFromUtf8(LicenceFilePath(root_, app)), ec);
    for (const std::string& app : sync.Value().renewed) {
        if (fs::is_regular_file(PathFromUtf8(LicenceFilePath(root_, app)), ec)) WriteLicenceFile(app);   // installed: the file follows
    }
    return sync;
}

Result<InstallOutcome> StoreEngine::Install(const Catalog& catalog, std::string_view appId, const PlatformInfo& platform,
                                            std::string_view channel, const EngineCallbacks& callbacks) {
    using R = Result<InstallOutcome>;
    const Component* app = catalog.FindApp(appId);
    if (!app) return R::Failure(ErrorCode::NotFound, TrF("The catalog has no app {0}", std::string(appId)));
    const Resolution res = PackageResolver::Resolve(*app, platform, channel);
    if (!res.Available()) {
        return R::Failure(ErrorCode::NotAvailable, TrF("{0} is not available for your system", app->name),
                          res.release ? TrF("available for {0}", PackageResolver::SupportedSystems(*res.release)) : std::string());
    }
    return Run(catalog, *app, *res.release, platform, callbacks);
}

Result<InstallOutcome> StoreEngine::Update(const Catalog& catalog, std::string_view appId, const PlatformInfo& platform,
                                           std::string_view channel, const EngineCallbacks& callbacks) {
    using R = Result<InstallOutcome>;
    const Result<InstalledRecord> current = registry_.Current(appId);
    if (!current) return R::Failure(current.error.code, current.error.message, current.error.detail);
    const Component* app = catalog.FindApp(appId);
    if (!app) return R::Failure(ErrorCode::NotFound, TrF("The catalog no longer lists {0}", std::string(appId)));
    const std::string useChannel = channel.empty() ? current.Value().channel : std::string(channel);
    const Resolution res = PackageResolver::Resolve(*app, platform, useChannel);
    if (!res.Available()) {
        return R::Failure(ErrorCode::NotAvailable, TrF("{0} has no release for your system any more", app->name));
    }
    if (!PurchaseCovers(appId, *res.release)) {
        const auto licence = registry_.GetLicence(appId);
        const auto terms = licence ? ParseLicence(licence.Value().token) : Result<Licence>::Failure(ErrorCode::NotFound, "");
        return R::Failure(ErrorCode::NotAvailable, TrF("{0} is not in your purchase: buy the update to install it", app->name + " " + res.release->version),
                          terms ? terms.Value().UpdateTerms() : std::string());
    }
    if (!VersionLess(current.Value().version, res.release->version)) {
        // Up to date. The plan for the installed release says so with every
        // step already installed - and repairs a component that went
        // missing; a release the catalog dropped has nothing to plan.
        if (const Release* same = app->Find(current.Value().version)) return Run(catalog, *app, *same, platform, callbacks);
        return R::Succeed(InstallOutcome{});
    }
    Result<InstallOutcome> outcome = Run(catalog, *app, *res.release, platform, callbacks);
    if (!outcome) return outcome;
    // The new version is current now: the older ones and what only they
    // needed go.
    const auto rows = registry_.Of(appId);
    if (rows) {
        for (const InstalledRecord& r : rows.Value()) {
            if (!r.current) installer_->Remove(r.id, r.version);
        }
    }
    installer_->CollectGarbage();
    return outcome;
}

Result<std::vector<std::pair<std::string, Result<InstallOutcome>>>> StoreEngine::UpdateAll(
    const Catalog& catalog, const PlatformInfo& platform, const EngineCallbacks& callbacks) {
    using R = Result<std::vector<std::pair<std::string, Result<InstallOutcome>>>>;
    const auto all = registry_.All();
    if (!all) return R::Failure(all.error.code, all.error.message, all.error.detail);
    std::vector<std::pair<std::string, Result<InstallOutcome>>> out;
    for (const InstalledRecord& r : all.Value()) {
        if (r.kind != ComponentKind::App || !r.current) continue;
        out.emplace_back(r.id, Update(catalog, r.id, platform, {}, callbacks));
    }
    return R::Succeed(std::move(out));
}

Result<std::vector<InstalledRecord>> StoreEngine::Remove(std::string_view appId) {
    using R = Result<std::vector<InstalledRecord>>;
    const auto rows = registry_.Of(appId);
    if (!rows) return R::Failure(rows.error.code, rows.error.message, rows.error.detail);
    if (rows.Value().empty()) return R::Failure(ErrorCode::NotFound, TrF("{0} is not installed", std::string(appId)));
    const std::string menuEntry = menu_.EntryName(appId);   // kept in the folder that goes
    std::vector<InstalledRecord> removed;
    for (const InstalledRecord& r : rows.Value()) {
        if (const auto res = installer_->Remove(r.id, r.version); !res) return R::Failure(res.error.code, res.error.message, res.error.detail);
        removed.push_back(r);
    }
    menu_.Remove(appId, menuEntry);
    const auto collected = installer_->CollectGarbage();
    if (!collected) return collected;
    for (const InstalledRecord& r : collected.Value()) removed.push_back(r);
    return R::Succeed(std::move(removed));
}

} // namespace UltraStore
