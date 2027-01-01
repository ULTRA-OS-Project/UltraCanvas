// Apps/ChatCube/ui/ChatCubeCloud.cpp
// Version: 0.2.0 - AskPlanPass
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeCloud.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#if defined(CHATCUBE_HAVE_ULTRACLOUD)
#include "UltraNet/UltraNetCore.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"

#include <UltraCloud/UltraCloudService.h>
#include <UltraCloud/UltraCloudUltraOs.h>
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <vector>

namespace ChatCube {

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace {

constexpr const char* kInfoFile = "info.json";      // how it stood when ChatCube last heard

constexpr std::chrono::seconds kFirstRefresh{20};   // the window and the chats come first
constexpr std::chrono::hours   kRefreshEvery{6};

// "5 GB" as the store writes it: units of 1024.
std::string SizeText(int64_t bytes) { return UltraCanvas::UltraLocalisation::FormatFileSize(static_cast<uint64_t>(bytes)); }

} // namespace

#if defined(CHATCUBE_HAVE_ULTRACLOUD)

namespace {

using UltraCloud::Result;
using UltraCloud::ResultCode;

constexpr const char* kStore = "ultraos";           // the storage's name in a message, in every application
constexpr const char* kFolder = "/ChatCube";        // where the files lie in the owner's storage
constexpr const char* kAccountsFile = "accounts.db";

// A name ChatCube gave: a file's id, 8-4-4-4-12 hexadecimal digits
// (UltraIM_NewClientMessageId). What the owner put into the folder
// themselves is not ChatCube's to count or delete.
bool IsOurs(const std::string& name) {
    if (name.size() != 36) return false;
    for (size_t i = 0; i < name.size(); ++i) {
        const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
        if (dash ? name[i] != '-' : !std::isxdigit(static_cast<unsigned char>(name[i]))) return false;
    }
    return true;
}

// "2026-12-23T10:00:00Z" or "...+00:00", as the store writes it (UTC); 0
// when it is no such time.
int64_t SecondsOf(const std::string& time) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (std::sscanf(time.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &year, &month, &day, &hour, &minute, &second) != 6)
        return 0;
    const std::chrono::year_month_day date{std::chrono::year(year), std::chrono::month(static_cast<unsigned>(month)),
                                           std::chrono::day(static_cast<unsigned>(day))};
    if (!date.ok()) return 0;
    return std::chrono::sys_days(date).time_since_epoch().count() * int64_t{86400} + hour * 3600 + minute * 60 + second;
}

int64_t NowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// The account's tokens, each read and written in a turn of its own: the
// process has one UltraVault store, which ChatCube Direct and the other
// networks open their own files in.
class VaultInTurns final : public UltraCloud::ISecretStore {
public:
    explicit VaultInTurns(const std::string& folder) : vault_(folder, {"cloud.vault", "chatcube.cloud."}) {}

    bool Store(const std::string& accountId, const UltraCloud::Credentials& credentials) override {
        return InTurn([&](UltraCloud::VaultSecretStore& store) { return store.Store(accountId, credentials); });
    }
    bool Retrieve(const std::string& accountId, UltraCloud::Credentials& out) const override {
        return InTurn([&](UltraCloud::VaultSecretStore& store) { return store.Retrieve(accountId, out); });
    }
    bool Remove(const std::string& accountId) override {
        return InTurn([&](UltraCloud::VaultSecretStore& store) { return store.Remove(accountId); });
    }

private:
    bool InTurn(const std::function<bool(UltraCloud::VaultSecretStore&)>& what) const {
        bool done = false;
        const bool opened = vault_.Use([&](UltraVault::DeviceKeyVault&) {
            UltraCloud::VaultSecretStore store;
            done = what(store);
        });
        return opened && done;
    }
    mutable UltraVault::DeviceKeyVault vault_;
};

// Nothing known but what this ChatCube can.
CloudStorage::Info SignedOut(const CloudStorage::Info& before) {
    CloudStorage::Info info;
    info.canSignIn = before.canSignIn;
    return info;
}

// The account ended the sign-in, or it ran out: not a refusal of the one
// thing that was asked for (403).
bool SignInEnded(const Result& r) { return r.code == ResultCode::AuthFailed && r.httpStatus != 403; }

UltraIMResultCode CodeOf(const Result& r) {
    switch (r.code) {
        case ResultCode::Ok:              return UltraIMResultCode::Ok;
        case ResultCode::NotFound:        return UltraIMResultCode::NotFound;
        case ResultCode::AuthFailed:      return SignInEnded(r) ? UltraIMResultCode::NotAuthenticated
                                                                : UltraIMResultCode::PermissionDenied;
        case ResultCode::StorageFull:
        case ResultCode::NotInPlan:       return UltraIMResultCode::PermissionDenied;
        case ResultCode::Unsupported:     return UltraIMResultCode::Unsupported;
        case ResultCode::Network:         return UltraIMResultCode::NetworkError;
        case ResultCode::RateLimited:     return UltraIMResultCode::RateLimited;
        case ResultCode::InvalidArgument: return UltraIMResultCode::InvalidArgument;
        case ResultCode::Cancelled:
        case ResultCode::IoError:         return UltraIMResultCode::InvalidState;
        case ResultCode::Server:          // down for a while, or it said no
            return r.httpStatus >= 500 ? UltraIMResultCode::NetworkError : UltraIMResultCode::Unknown;
        case ResultCode::Unknown:         break;
    }
    return UltraIMResultCode::Unknown;
}

// Why something with the owner's account did not work.
std::string AccountTrouble(const Result& r) {
    switch (r.code) {
        case ResultCode::StorageFull:
            return Tr("Your ULTRA OS Cloud is full: delete files there, or get more storage.");
        case ResultCode::NotInPlan:
            return Tr("Your ULTRA OS Cloud plan does not take a file of this size for ChatCube.");
        case ResultCode::AuthFailed:
            if (SignInEnded(r))
                return Tr("Your ULTRA OS Cloud asks you to sign in again: Settings > Networks > Cloud storage.");
            break;
        case ResultCode::Network:
            return Tr("The ULTRA OS Cloud cannot be reached at the moment.");
        case ResultCode::RateLimited:
            return Tr("The ULTRA OS Cloud is busy: try again in a moment.");
        case ResultCode::IoError:
            return Tr("A file on this computer could not be read or written.");
        case ResultCode::Unsupported:
            return Tr("The ULTRA OS Cloud has no storage to offer yet.");
        default:
            break;
    }
    return TrF("The ULTRA OS Cloud said no: {0}", r.message);
}

// Why a file somebody sent did not come.
std::string FetchTrouble(const Result& r) {
    switch (r.code) {
        case ResultCode::NotFound:
            return Tr("The file is not there any more. Ask for it to be sent again.");
        case ResultCode::Network:
            return Tr("The ULTRA OS Cloud cannot be reached at the moment.");
        case ResultCode::RateLimited:
            return Tr("The ULTRA OS Cloud is busy: try again in a moment.");
        case ResultCode::IoError:
            return Tr("A file on this computer could not be read or written.");
        default:
            break;
    }
    return TrF("The ULTRA OS Cloud said no: {0}", r.message);
}

// An encrypted file is a little larger than the file: what the store allows
// for that on top of the plan's size (its storage/sharing.py, most_bytes).
int64_t MostSealedBytes(int64_t fileBytes) {
    return fileBytes > 0 ? fileBytes + fileBytes / 1000 + 64 * 1024 : 0;
}

// How far a transfer is and whether it goes on, for the calls this thread
// makes while it lives.
class Watching {
public:
    Watching(const UltraIMTransferWatch& watch, const std::atomic<bool>& closing)
        : progress_(UltraCloud::SetThreadTransferProgress(watch.onProgress)),
          stop_(UltraNet_SetThreadAbortCheck([isStopped = watch.isStopped, &closing]() {
              return closing || (isStopped && isStopped());
          })) {}
    ~Watching() {
        UltraCloud::SetThreadTransferProgress(std::move(progress_));
        UltraNet_SetThreadAbortCheck(std::move(stop_));
    }
    Watching(const Watching&) = delete;
    Watching& operator=(const Watching&) = delete;

private:
    UltraCloud::TransferProgressCallback progress_;
    std::function<bool()> stop_;
};

void KnowTheProvider() {
    static std::once_flag once;
    std::call_once(once, []() {
        if (!UltraCloud::GetProvider(kStore))
            UltraCloud::RegisterProvider(std::make_shared<UltraCloud::UltraOsProvider>());
    });
}

} // namespace

struct CloudStorage::Service {
    std::mutex mutex;
    std::shared_ptr<UltraCloud::CloudService> cloud;        // null until it was needed
    std::shared_ptr<UltraCloud::AccountStore> accounts;

    // Any thread; null when the record of the account cannot be opened.
    std::shared_ptr<UltraCloud::CloudService> Open(const std::string& folder) {
        std::lock_guard<std::mutex> lock(mutex);
        if (cloud) return cloud;
        KnowTheProvider();
        std::error_code ec;
        const fs::path dir = UltraCanvas::PathFromUtf8(folder);
        fs::create_directories(dir, ec);
        auto store = std::make_shared<UltraCloud::AccountStore>();
        if (!store->Open("chatcube-cloud", UltraCanvas::PathToUtf8(dir / kAccountsFile))) return nullptr;
        accounts = std::move(store);
        cloud = std::make_shared<UltraCloud::CloudService>(
            accounts, std::make_shared<VaultInTurns>(UltraCanvas::PathToUtf8(dir / "vault")));
        return cloud;
    }
    // The one account; an empty id: nobody is signed in.
    UltraCloud::Account Account() {
        std::vector<UltraCloud::Account> all;
        if (accounts) accounts->List(all);
        for (const UltraCloud::Account& account : all) {
            if (account.providerId == kStore) return account;
        }
        return {};
    }
};

#else

struct CloudStorage::Service {};

#endif

// ============================================================================
// THE WORKER
// ============================================================================

CloudStorage::CloudStorage(std::string folder, std::function<void(std::function<void()>)> toUI)
    : folder_(std::move(folder)), toUI_(std::move(toUI)), service_(std::make_unique<Service>()) {
    LoadInfo();
#if defined(CHATCUBE_HAVE_ULTRACLOUD)
    worker_ = std::thread([this]() { Run(); });
#endif
}

CloudStorage::~CloudStorage() { Close(); }

void CloudStorage::Close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closing_ = true;
        signInCancelled_ = true;
        wake_.notify_all();
    }
    if (signIn_.joinable()) signIn_.join();
    if (worker_.joinable()) worker_.join();
}

void CloudStorage::Post(std::function<void()> job) {
    std::lock_guard<std::mutex> lock(mutex_);
    jobs_.push_back(std::move(job));
    wake_.notify_all();
}

void CloudStorage::Tell(const Answer& done, const std::string& error) {
    if (!done || closing_) return;
    if (toUI_) toUI_([done, error]() { done(error); });
    else done(error);
}

void CloudStorage::Run() {
#if defined(CHATCUBE_HAVE_ULTRACLOUD)
    UltraNet_SetThreadAbortCheck([this]() { return closing_.load(); });
#endif
    auto next = std::chrono::steady_clock::now() + kFirstRefresh;
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait_until(lock, next, [this]() { return closing_ || !jobs_.empty(); });
            if (closing_) return;
            if (!jobs_.empty()) {
                job = std::move(jobs_.front());
                jobs_.pop_front();
            }
        }
        if (job) {
            job();
            continue;
        }
        RefreshNow();
        next = std::chrono::steady_clock::now() + kRefreshEvery;
    }
}

// ============================================================================
// WHAT IS KNOWN
// ============================================================================

void CloudStorage::LoadInfo() {
#if defined(CHATCUBE_HAVE_ULTRACLOUD) && defined(CHATCUBE_CLOUD_SIGN_IN)
    info_.canSignIn = true;
    std::ifstream in(UltraCanvas::PathFromUtf8(folder_) / kInfoFile, std::ios::binary);
    if (!in) return;
    UltraCanvas::JSONParseResult parsed;
    const JSONValue v = UltraCanvas::JSON::Parse(std::string(std::istreambuf_iterator<char>(in), {}), &parsed);
    if (!parsed.success || !v.IsObject()) return;
    info_.account = v["account"].GetString();
    info_.signedIn = !info_.account.empty();
    info_.signInAgain = v["again"].GetBoolean(false);
    info_.largestFile = v["largest"].GetInteger(0);
    info_.usedBytes = v["used"].GetInteger(-1);
    info_.limitBytes = v["limit"].GetInteger(-1);
    info_.moreUrl = v["more"].GetString();
    info_.ownBytes = v["own"].GetInteger(-1);
    info_.ownFiles = static_cast<int>(v["files"].GetInteger(0));
#endif
}

void CloudStorage::SaveInfo() {
    std::lock_guard<std::mutex> one(savingMutex_);      // the latest is written last
    const Info info = GetInfo();
    JSONValue v = JSONValue::MakeObject();
    v.Set("account", JSONValue(info.account));
    v.Set("again", JSONValue(info.signInAgain));
    v.Set("largest", JSONValue(info.largestFile));
    v.Set("used", JSONValue(info.usedBytes));
    v.Set("limit", JSONValue(info.limitBytes));
    v.Set("more", JSONValue(info.moreUrl));
    v.Set("own", JSONValue(info.ownBytes));
    v.Set("files", JSONValue(static_cast<int64_t>(info.ownFiles)));
    std::error_code ec;
    const fs::path dir = UltraCanvas::PathFromUtf8(folder_);
    fs::create_directories(dir, ec);
    // (Lost, it is asked for again: nothing to tell the owner.)
    UltraCanvas::WriteFileAtomically(UltraCanvas::PathToUtf8(dir / kInfoFile), [&v](const std::string& path) {
        std::ofstream out(UltraCanvas::PathFromUtf8(path), std::ios::binary | std::ios::trunc);
        out << UltraCanvas::JSON::Serialize(v);
        out.close();
        return out ? std::string() : std::string("not written");
    });
}

void CloudStorage::Learn(const std::function<void(Info&)>& change) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        change(info_);
    }
    SaveInfo();
}

CloudStorage::Info CloudStorage::GetInfo() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return info_;
}

void CloudStorage::SetChoices(const Choices& choices) {
    bool tidy = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tidy = info_.signedIn && choices.deleteAfterDays > 0 && choices.deleteAfterDays != choices_.deleteAfterDays;
        choices_ = choices;
    }
    if (tidy) Refresh();
}

CloudStorage::LargeFile CloudStorage::Takes(int64_t fileBytes) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fileBytes <= kDirectFileBytes) return LargeFile::Goes;      // by the relay
    if (!info_.canSignIn) return LargeFile::NoAccountHere;
    if (!info_.signedIn) return LargeFile::NotSignedIn;
    if (info_.signInAgain) return LargeFile::SignInAgain;
    if (!choices_.send) return LargeFile::SwitchedOff;
    if (info_.largestFile <= 0) return LargeFile::NotInPlan;
    if (fileBytes > info_.largestFile) return LargeFile::TooLarge;
    if (info_.usedBytes >= 0 && info_.limitBytes >= 0 && info_.usedBytes + fileBytes > info_.limitBytes)
        return LargeFile::NoRoom;
    return LargeFile::Goes;
}

std::string CloudStorage::WhyNot(LargeFile answer, int64_t fileBytes) const {
    const Info info = GetInfo();
    switch (answer) {
        case LargeFile::Goes:
            break;
        case LargeFile::NoAccountHere:
            return Tr("From this device, ChatCube sends files up to 64 MB.");
        case LargeFile::NotSignedIn:
            return Tr("ChatCube sends files up to 64 MB by itself. Larger ones go through your ULTRA OS Cloud, a "
                      "storage plan of your ULTRA OS account.");
        case LargeFile::SignInAgain:
            return Tr("Your ULTRA OS Cloud asks you to sign in again: Settings > Networks > Cloud storage.");
        case LargeFile::SwitchedOff:
            return Tr("ChatCube sends files up to 64 MB by itself. Sending larger ones through your ULTRA OS Cloud "
                      "is switched off: Settings > Networks > Cloud storage.");
        case LargeFile::NotInPlan:
            return Tr("ChatCube sends files up to 64 MB by itself. Your ULTRA OS Cloud does not take larger ones: "
                      "that comes with a storage plan.");
        case LargeFile::TooLarge:
            return TrF("Your ULTRA OS Cloud takes files up to {0} for ChatCube.", SizeText(info.largestFile));
        case LargeFile::NoRoom:
            return TrF("There is not enough room in your ULTRA OS Cloud: {0} free, and this file needs {1}.",
                       SizeText(std::max<int64_t>(0, info.limitBytes - info.usedBytes)), SizeText(fileBytes));
    }
    return std::string();
}

UltraIMFileStoreState CloudStorage::State() {
    std::lock_guard<std::mutex> lock(mutex_);
    UltraIMFileStoreState state;
    state.isReady = choices_.send && info_.signedIn && !info_.signInAgain;
    state.largestFileBytes = info_.largestFile;
    return state;
}

#if defined(CHATCUBE_HAVE_ULTRACLOUD)

void CloudStorage::Refresh(Answer done) {
    Post([this, done]() { Tell(done, RefreshNow()); });
}

std::string CloudStorage::RefreshNow() {
    // Who never had an account in it gets no record of one either.
    std::error_code ec;
    if (!fs::exists(UltraCanvas::PathFromUtf8(folder_) / kAccountsFile, ec)) return std::string();
    const auto cloud = service_->Open(folder_);
    if (!cloud) return Tr("ChatCube could not open its record of your cloud storage.");
    const UltraCloud::Account account = service_->Account();
    if (account.accountId.empty()) {
        if (GetInfo().signedIn) Learn([](Info& i) { i = SignedOut(i); });
        return std::string();
    }

    UltraCloud::StorageUsage usage;
    Result r = cloud->GetUsage(account.accountId, usage);
    std::vector<UltraCloud::Entry> entries;
    if (r) {
        r = cloud->List(account.accountId, kFolder, entries);
        if (r.code == ResultCode::NotFound) r = Result::Ok();       // nothing was sent yet
    }
    if (closing_) return std::string();
    if (!r) {
        Learn([&](Info& i) {
            i.signedIn = true;
            i.account = account.username;
            if (SignInEnded(r)) i.signInAgain = true;
        });
        return AccountTrouble(r);
    }

    int days = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        days = choices_.deleteAfterDays;
    }
    int64_t ownBytes = 0, freed = 0;
    int ownFiles = 0;
    for (const UltraCloud::Entry& entry : entries) {
        if (entry.isDirectory || !IsOurs(entry.name)) continue;
        const int64_t stored = SecondsOf(entry.modified);
        if (days > 0 && stored > 0 && stored < NowSeconds() - days * int64_t{86400} &&
            cloud->Delete(account.accountId, entry.path, false)) {
            freed += entry.size;
            continue;
        }
        ownBytes += entry.size;
        ++ownFiles;
    }
    Learn([&](Info& i) {
        i.signedIn = true;
        i.signInAgain = false;
        i.account = account.username;
        i.largestFile = usage.handOverBytes;
        i.usedBytes = usage.usedBytes < 0 ? -1 : std::max<int64_t>(0, usage.usedBytes - freed);
        i.limitBytes = usage.HasLimit() ? usage.limitBytes : -1;
        i.moreUrl = usage.moreUrl;
        i.ownBytes = ownBytes;
        i.ownFiles = ownFiles;
    });
    return std::string();
}

void CloudStorage::AskPlanPass(const std::string& chatCubeId, PlanPassAnswer done) {
    if (!done) return;
    Post([this, chatCubeId, done]() {
        PlanPass state = PlanPass::NotSignedIn;
        std::string pass;
        std::error_code ec;
        // (Who never had an account in it gets no record of one either.)
        const auto cloud = fs::exists(UltraCanvas::PathFromUtf8(folder_) / kAccountsFile, ec) ? service_->Open(folder_)
                                                                                              : nullptr;
        const std::string account = cloud ? service_->Account().accountId : std::string();
        if (!account.empty()) {
            const Result r = cloud->GetPlanPass(account, chatCubeId, pass);
            state = r                                   ? PlanPass::Given
                    : r.code == ResultCode::NotInPlan   ? PlanPass::NotPaid
                    : SignInEnded(r)                    ? PlanPass::NotSignedIn
                                                        : PlanPass::NotAnswered;
            if (!r) pass.clear();
        }
        if (closing_) return;
        if (toUI_) toUI_([done, state, pass]() { done(state, pass); });
        else done(state, pass);
    });
}

// ============================================================================
// THE ACCOUNT
// ============================================================================

void CloudStorage::SignIn(std::function<void(const std::string& url)> openUrl, Answer done) {
    if (closing_ || signingIn_.exchange(true)) return;
    if (signIn_.joinable()) signIn_.join();     // the last one's, which has ended
    signInCancelled_ = false;
    signIn_ = std::thread([this, openUrl = std::move(openUrl), done = std::move(done)]() {
        const auto cancelled = [this]() { return closing_ || signInCancelled_; };
        UltraNet_SetThreadAbortCheck(cancelled);
        UltraCloud::SetThreadSignInCancel(cancelled);
        std::string error;
        if (const auto cloud = service_->Open(folder_)) {
            const UltraCloud::Account before = service_->Account();
            UltraCloud::Account account;
            account.providerId = kStore;
            const Result r = cloud->SignInAccount(account, [this, openUrl](const std::string& url) {
                if (toUI_) toUI_([openUrl, url]() { openUrl(url); });
                else openUrl(url);
            });
            if (r) {
                // One account; another one than before takes its place.
                if (!before.accountId.empty() && before.accountId != account.accountId)
                    cloud->RemoveAccount(before.accountId);
                Learn([&](Info& i) {
                    if (i.account != account.username) i = SignedOut(i);
                    i.signedIn = true;
                    i.signInAgain = false;
                    i.account = account.username;
                });
                error = RefreshNow();
            } else if (r.code == ResultCode::AuthFailed) {
                error = Tr("The sign-in in the browser was not completed.");
            } else if (r.code != ResultCode::Cancelled) {
                error = AccountTrouble(r);
            }
        } else {
            error = Tr("ChatCube could not open its record of your cloud storage.");
        }
        signingIn_ = false;
        Tell(done, error);
    });
}

void CloudStorage::CancelSignIn() { signInCancelled_ = true; }

void CloudStorage::SignOut(Answer done) {
    Post([this, done]() {
        std::string error;
        if (const auto cloud = service_->Open(folder_)) {
            const std::string account = service_->Account().accountId;
            if (!account.empty() && !cloud->RemoveAccount(account))
                error = Tr("ChatCube could not open its record of your cloud storage.");
        }
        if (error.empty()) {
            Learn([this](Info& i) {
                i = SignedOut(i);
                uploaded_.clear();
            });
        }
        Tell(done, error);
    });
}

// ============================================================================
// THE FILES
// ============================================================================

UltraIMResult CloudStorage::Put(const std::string& localPath, const std::string& name,
                                const UltraIMTransferWatch& watch, UltraIMStoredFile& stored) {
    const auto cloud = service_->Open(folder_);
    const std::string account = cloud ? service_->Account().accountId : std::string();
    if (account.empty())
        return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated,
                                    Tr("ChatCube is not signed in to your ULTRA OS Cloud."));
    const Watching watching(watch, closing_);
    const std::string path = std::string(kFolder) + "/" + name;
    const auto failed = [this](const Result& r) {
        if (SignInEnded(r)) Learn([](Info& i) { i.signInAgain = true; });
        else if (r.code == ResultCode::NotInPlan) Refresh();        // what it has may have changed
        return UltraIMResult::Error(CodeOf(r), AccountTrouble(r));
    };

    // Stored, and the line broke before the word for it came: not once more.
    bool there = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        there = uploaded_.count(name) != 0;
    }
    if (!there) {
        // Asked before the file is on its way, not after: the plan may have
        // ended since ChatCube last heard.
        UltraCloud::StorageUsage usage;
        Result r = cloud->GetUsage(account, usage);
        if (r) {
            Learn([&](Info& i) { i.largestFile = usage.handOverBytes; });
            std::error_code ec;
            const auto bytes = static_cast<int64_t>(fs::file_size(UltraCanvas::PathFromUtf8(localPath), ec));
            if (!ec && bytes > MostSealedBytes(usage.handOverBytes))
                r = Result::Error(ResultCode::NotInPlan, "larger than the plan has it");
        }
        if (r) r = cloud->MakeDirectory(account, kFolder);
        if (r) r = cloud->Upload(account, localPath, path);
        if (!r) return failed(r);
        std::lock_guard<std::mutex> lock(mutex_);
        uploaded_.insert(name);
    }
    std::string word;
    const Result r = cloud->HandOver(account, path, word);
    if (!r) {
        const UltraIMResult why = failed(r);
        if (why.code == UltraIMResultCode::NetworkError || why.code == UltraIMResultCode::RateLimited ||
            why.code == UltraIMResultCode::InvalidState)
            return why;                                             // asked for again
        cloud->Delete(account, path, false);                        // nobody will ever fetch it
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        uploaded_.erase(name);
    }
    if (!r) return UltraIMResult::Error(CodeOf(r), AccountTrouble(r));
    stored = {kStore, word};
    Refresh();                                                      // fuller now
    return UltraIMResult::Ok();
}

UltraIMResult CloudStorage::Fetch(const UltraIMStoredFile& stored, const std::string& localPath,
                                  int64_t expectedBytes, const UltraIMTransferWatch& watch) {
    if (stored.store != kStore)
        return UltraIMResult::Error(UltraIMResultCode::Unsupported,
                                    Tr("The file is in a storage this ChatCube does not know: update ChatCube."));
    KnowTheProvider();
    const Watching watching(watch, closing_);
    const Result r = UltraCloud::CloudService::FetchHandedOver(kStore, stored.share, expectedBytes, localPath);
    return r ? UltraIMResult::Ok() : UltraIMResult::Error(CodeOf(r), FetchTrouble(r));
}

UltraIMResult CloudStorage::Remove(const std::string& name) {
    const auto cloud = service_->Open(folder_);
    const std::string account = cloud ? service_->Account().accountId : std::string();
    if (account.empty())
        return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated,
                                    Tr("ChatCube is not signed in to your ULTRA OS Cloud."));
    const Watching watching({}, closing_);
    const Result r = cloud->Delete(account, std::string(kFolder) + "/" + name, false);
    if (!r && r.code != ResultCode::NotFound) {
        if (SignInEnded(r)) Learn([](Info& i) { i.signInAgain = true; });
        return UltraIMResult::Error(CodeOf(r), AccountTrouble(r));
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        uploaded_.erase(name);
    }
    Refresh();
    return UltraIMResult::Ok();
}

#else  // no UltraCloud in this build: never ready, and nothing to fetch with

namespace {

UltraIMResult NoCloud() {
    return UltraIMResult::Error(UltraIMResultCode::Unsupported,
                                Tr("This ChatCube cannot fetch files from the ULTRA OS Cloud."));
}

} // namespace

void CloudStorage::Refresh(Answer done) { Tell(done, std::string()); }
std::string CloudStorage::RefreshNow() { return std::string(); }
void CloudStorage::AskPlanPass(const std::string&, PlanPassAnswer done) {
    if (done) done(PlanPass::NotSignedIn, std::string());
}
void CloudStorage::SignIn(std::function<void(const std::string& url)>, Answer done) { Tell(done, NoCloud().message); }
void CloudStorage::CancelSignIn() {}
void CloudStorage::SignOut(Answer done) { Tell(done, std::string()); }
UltraIMResult CloudStorage::Put(const std::string&, const std::string&, const UltraIMTransferWatch&,
                                UltraIMStoredFile&) {
    return NoCloud();
}
UltraIMResult CloudStorage::Fetch(const UltraIMStoredFile&, const std::string&, int64_t, const UltraIMTransferWatch&) {
    return NoCloud();
}
UltraIMResult CloudStorage::Remove(const std::string&) { return NoCloud(); }

#endif

} // namespace ChatCube
