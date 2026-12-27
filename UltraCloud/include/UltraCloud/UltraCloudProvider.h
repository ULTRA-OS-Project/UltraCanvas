// UltraCloud/include/UltraCloud/UltraCloudProvider.h
// The provider interface every cloud storage backend implements, and the
// process-wide provider registry. Providers are stateless: every call gets
// the account and the resolved credentials.
// Version: 0.5.0 - IStorageUsageProvider: how much an account holds and may hold
// Version: 0.4.0 - SetThreadDownloadContinues / DownloadContinues: a download that
//                  continues a partial copy
// Version: 0.3.0 - SetThreadSignInCancel / SignInCancelled
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCloudTypes.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCloud {

class ICloudProvider {
public:
    virtual ~ICloudProvider() = default;

    virtual std::string Id() const = 0;            // "nextcloud", "webdav", ...
    virtual std::string DisplayName() const = 0;   // "Nextcloud / ownCloud"
    virtual ProviderCapabilities Capabilities() const = 0;

    // Check that the account + credentials sign in (a cheap request).
    virtual Result Verify(const Account& account, const Credentials& credentials) = 0;

    // Children of `path` ("/" for the root). Folders first is up to the caller.
    virtual Result List(const Account& account, const Credentials& credentials,
                        const std::string& path, std::vector<Entry>& out) = 0;

    virtual Result MakeDirectory(const Account& account, const Credentials& credentials,
                                 const std::string& path) = 0;

    virtual Result Upload(const Account& account, const Credentials& credentials,
                          const std::string& localPath, const std::string& remotePath) = 0;

    virtual Result Download(const Account& account, const Credentials& credentials,
                            const std::string& remotePath, const std::string& localPath) = 0;

    // ---- Changing what is there (optional) ---------------------------------
    // A provider that only ferries files out (a share-link target) does not
    // need these; one carried as a drive in a file manager does. `isDirectory`
    // is what the caller already knows from the Entry - FTP needs it to pick
    // DELE over RMD, and no provider should pay for a probe to find out.
    virtual Result Delete(const Account& account, const Credentials& credentials,
                          const std::string& path, bool isDirectory) {
        (void)account; (void)credentials; (void)path; (void)isDirectory;
        return Result::Error(ResultCode::Unsupported, "this provider cannot delete");
    }
    // Renames in place: `newName` is a bare name, not a path, so this never
    // moves an entry to another folder.
    virtual Result Rename(const Account& account, const Credentials& credentials,
                          const std::string& path, const std::string& newName) {
        (void)account; (void)credentials; (void)path; (void)newName;
        return Result::Error(ResultCode::Unsupported, "this provider cannot rename");
    }

    // A link anyone can open. Returns Unsupported when the provider (or this
    // account's configuration) cannot mint one.
    virtual Result CreateShareLink(const Account& account, const Credentials& credentials,
                                   const std::string& remotePath,
                                   const ShareLinkOptions& options, ShareLink& out) = 0;

    // ---- Sign-in (OAuth2 providers) ----------------------------------------
    // Interactive sign-in: `openUrl` shows the consent page (the system
    // browser); the tokens land in `out`. Password providers return
    // Unsupported — they sign in with what the user typed. A sign-in waits on
    // the user for minutes; it asks SignInCancelled() while it does, and ends
    // as ResultCode::Cancelled once that says true.
    virtual Result SignIn(const Account& account,
                          const std::function<void(const std::string& url)>& openUrl,
                          Credentials& out) {
        (void)account; (void)openUrl; (void)out;
        return Result::Error(ResultCode::Unsupported, "this provider signs in with a password");
    }
    // Renew an expired access token from the refresh token. Unsupported when
    // the provider has nothing to refresh.
    virtual Result RefreshCredentials(const Account& account, Credentials& credentials) {
        (void)account; (void)credentials;
        return Result::Error(ResultCode::Unsupported, "nothing to refresh");
    }
    // Who the credentials belong to (user name / display name), for filling
    // an account after an OAuth sign-in. Unsupported when unknown.
    virtual Result AccountInfo(const Account& account, const Credentials& credentials,
                               std::string& username, std::string& displayName) {
        (void)account; (void)credentials; (void)username; (void)displayName;
        return Result::Error(ResultCode::Unsupported, "no account info");
    }
};

// ---- How full an account is ---------------------------------------------------
// A provider whose service tells how much an account holds and how much it may
// implements this beside ICloudProvider; CloudService::GetUsage finds it there
// and answers Unsupported for a provider without it. An interface of its own
// rather than a call on ICloudProvider, so provider plug-ins built against that
// keep working.
class IStorageUsageProvider {
public:
    virtual ~IStorageUsageProvider() = default;
    // Unsupported when this account's server says neither.
    virtual Result GetUsage(const Account& account, const Credentials& credentials,
                            StorageUsage& out) = 0;
};

// ---- Calling a sign-in off ---------------------------------------------------
// A sign-in can wait minutes for the user to answer in the browser, and the
// user can walk away: close the dialog that started it, or the application.
// The thread that signs in sets a check for itself here; while it says false
// nothing changes, and once it says true the browser wait ends within a
// fraction of a second, a sign-in ends as ResultCode::Cancelled and
// CloudService stores no account - not one the user has already given up on.
// Returns the previous check, so a caller can put it back. Per thread, like
// the log sink (UltraCloudLog.h); an empty function clears it.
std::function<bool()> SetThreadSignInCancel(std::function<bool()> cancelled);
// Whether the calling thread's sign-in has been called off.
bool SignInCancelled();

// A download can continue a partial copy instead of starting over: while the
// calling thread says so, Download treats a file already at `localPath` as
// the first part of the remote file, asks only for the bytes past its size
// and appends them. A server that cannot continue (no REST on FTP, a 200 to
// an HTTP Range) sends the whole file, which replaces the partial one - the
// result is the same file either way, only the time it takes differs. A
// download that fails while continuing leaves what it has at `localPath`, for
// the next try to continue; the caller decides when a partial copy is to be
// thrown away. Per thread, set around the call, like the log sink - a thread
// rather than a parameter, so ICloudProvider (which provider plug-ins are
// built against) keeps its layout; a provider that does not read it simply
// downloads the whole file. Returns the previous setting.
bool SetThreadDownloadContinues(bool continues);
// Whether the calling thread's downloads continue a partial copy.
bool DownloadContinues();

// ---- Registry ---------------------------------------------------------------
// Register a provider (replaces one with the same id). The built-in set is
// registered by RegisterBuiltInProviders(); apps call that once at start-up.
void RegisterProvider(std::shared_ptr<ICloudProvider> provider);
std::shared_ptr<ICloudProvider> GetProvider(const std::string& providerId);
std::vector<std::shared_ptr<ICloudProvider>> ListProviders();
void RegisterBuiltInProviders();

// ---- Provider plug-ins (DSOs) ------------------------------------------------
// A cloud storage can also ship as a separate shared library, the way UltraNet
// protocol plug-ins do. The library exports one C entry point:
//
//   extern "C" void UltraCloud_PluginInit(const UltraCloudPluginHost* host);
//
// and calls host->registerProvider(...) for each provider it provides.
// LoadProviderPlugins() dlopens every library in the plug-in directory
// (ULTRACLOUD_PLUGIN_DIR, else <executable dir>/plugins/ultracloud) and
// returns how many libraries registered at least one provider.
struct UltraCloudPluginHost {
    int hostVersion = 1;
    void (*registerProvider)(std::shared_ptr<ICloudProvider> provider) = nullptr;
};
std::string GetPluginDirectory();
void SetPluginDirectory(const std::string& path);
int  LoadProviderPlugins();

} // namespace UltraCloud
