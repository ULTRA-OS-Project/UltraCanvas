// UltraCloud/include/UltraCloud/UltraCloudUltraOs.h
// The ULTRA OS Cloud (id "ultraos"): the storage every ULTRA OS account has,
// some of it free and more by the month or the year. The store's portal
// (Server/UltraStorePortal, README.md, "Cloud storage") keeps the folders, the
// names and the limit; the files lie in an object storage behind it, which is
// reached with a link for one file at a time.
//
//   upload     ask the portal for room (/v1/storage/upload) - the answer is a
//              link; PUT the file to it, straight from the disk; tell the
//              portal it is there (/v1/storage/finish), which makes it a file.
//              One that did not get through is cancelled, so that its room is
//              free again at once.
//   download   ask for a link (/v1/storage/download), GET it to the disk.
//
// A link is asked for with the account's token and followed WITHOUT it: the
// token is the account's and not the object storage's to see.
//
//   hand over  a word for a stored file (/v1/storage/share), with which another
//              application, whose person has no account, asks for the link
//              (/v1/storage/shared). ChatCube sends its large files this way.
//
// The sign-in is the account's own page in the browser (OpenID Connect with
// PKCE, https://account.ultraos.eu) as the public client "ultraaccount", so
// there is no secret in the application and no sign-in service in between.
// Files are not encrypted by this provider: an application that promises that
// only the person can read them encrypts them before it uploads them.
//
// Another installation, a developer's machine: ULTRACLOUD_ULTRAOS_ACCOUNT_URL
// and ULTRACLOUD_ULTRAOS_STORE_URL in the environment (both the same address
// when the account has no host of its own).
// Version: 0.3.0 - GetPlanPass: the pass a ChatCube relay takes for a paid plan (POST /v1/chatcube/plan-pass)
// Version: 0.2.1 - what a request was doing is a LocalisedText
// Version: 0.2.0 - HandOver, TakeBack, FetchHandedOver
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCloudOAuth.h"

namespace UltraCloud {

class UltraOsProvider : public OAuthProviderBase, public IStorageUsageProvider,
                        public IHandOverProvider, public IPlanPassProvider {
public:
    static constexpr const char* kAccountUrl = "https://account.ultraos.eu";
    static constexpr const char* kStoreUrl   = "https://store.ultraos.eu";
    static constexpr const char* kClientId   = "ultraaccount";

    // Empty addresses: the environment's, else the two above.
    explicit UltraOsProvider(HttpFn http = nullptr, OAuthHooks hooks = {},
                             std::string accountUrl = "", std::string storeUrl = "");

    std::string Id() const override { return "ultraos"; }
    std::string DisplayName() const override { return "ULTRA OS Cloud"; }
    ProviderCapabilities Capabilities() const override;
    UltraNetOAuth2Config OAuthConfig(const OAuthApp& app) const override;

    // Whether there is a storage behind the account at all, and whether the
    // sign-in was granted it.
    Result Verify(const Account& account, const Credentials& credentials) override;
    Result AccountInfo(const Account& account, const Credentials& credentials,
                       std::string& username, std::string& displayName) override;
    Result List(const Account& account, const Credentials& credentials,
                const std::string& path, std::vector<Entry>& out) override;
    Result MakeDirectory(const Account& account, const Credentials& credentials,
                         const std::string& path) override;
    // Up to just under 5 GB, what the object storage takes in one request.
    Result Upload(const Account& account, const Credentials& credentials,
                  const std::string& localPath, const std::string& remotePath) override;
    Result Download(const Account& account, const Credentials& credentials,
                    const std::string& remotePath, const std::string& localPath) override;
    Result Delete(const Account& account, const Credentials& credentials,
                  const std::string& path, bool isDirectory) override;
    Result Rename(const Account& account, const Credentials& credentials,
                  const std::string& path, const std::string& newName) override;
    // Not offered: a link anybody can follow needs a way to report and stop
    // one, which the portal does not have yet.
    Result CreateShareLink(const Account& account, const Credentials& credentials,
                           const std::string& remotePath,
                           const ShareLinkOptions& options, ShareLink& out) override;
    Result HandOver(const Account& account, const Credentials& credentials,
                    const std::string& remotePath, std::string& word) override;
    Result TakeBack(const Account& account, const Credentials& credentials,
                    const std::string& remotePath) override;
    Result FetchHandedOver(const std::string& word, int64_t expectedBytes,
                           const std::string& localPath) override;
    // What the account keeps, its limit, the page to get more
    // (StorageUsage::moreUrl), and the largest file it may hand over.
    Result GetUsage(const Account& account, const Credentials& credentials,
                    StorageUsage& out) override;
    // The pass that says this account pays for a plan and vouches for the
    // ChatCube ID `subject` (the portal's /v1/chatcube/plan-pass).
    Result GetPlanPass(const Account& account, const Credentials& credentials,
                       const std::string& subject, std::string& pass) override;

private:
    // POST {..} to <store>/v1/storage/<what>.
    Result Ask(const Credentials& credentials, const std::string& endpoint,
               const std::string& jsonBody, UltraNetResponse& response, const LocalisedText& what);

    std::string accountUrl_, storeUrl_;
};

} // namespace UltraCloud
