// UltraCloud/include/UltraCloud/UltraCloudR2.h
// Cloudflare R2 (id "r2"): one bucket of the person's own Cloudflare account
// as a drive, over R2's S3 API (https://developers.cloudflare.com/r2/api/s3/).
//
//   serverUrl      the bucket's address in the S3 API,
//                  https://<account id>.r2.cloudflarestorage.com/<bucket>
//                  (.eu. / .us. / .fedramp. before r2 for a bucket that is
//                  kept in one of those jurisdictions)
//   username       Access Key ID      } of an R2 API token with "Object Read
//   password       Secret Access Key  } & Write", for this bucket or for all
//   publicBaseUrl  the bucket's public address, if it has one: its own domain,
//                  https://files.example.org
//
// Every file goes into the Standard storage class, whatever the bucket's
// default is: no charge for reading it back and no minimum time to keep it,
// which the other class, Infrequent Access, has. A rename leaves a file in
// the class it is in.
//
// R2 keeps objects under keys and knows no folders. "/Docs/a.txt" is the key
// "Docs/a.txt"; the folder "/Docs" is what the keys that start with "Docs/"
// have in common, and one made empty is an object "Docs/" of no bytes. So
// renaming and deleting a folder go through every file in it, one request
// each (a rename: copied on R2 itself, then the old one removed), and a
// folder nobody made as one is gone with its last file.
//
// A link: the public address plus the file's path when the account has one,
// which works as long as the file is there; otherwise, and whenever an expiry
// is asked for, a signed address. R2 lets those live seven days at the most,
// and ShareLink::expiresAt says when this one ends.
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCloudHttp.h"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace UltraCloud {

// A bucket's address in the S3 API, taken apart.
struct R2Address {
    std::string endpoint;   // "https://<account id>.r2.cloudflarestorage.com"
    std::string bucket;
};
// Reads what was typed or pasted ("https://" may be left out). InvalidArgument
// with the reason when it is not such an address: no bucket in it, another
// host - a bucket's public domain does not speak the S3 API. http:// only to
// this machine, for a stand-in.
Result R2AddressOf(const std::string& serverUrl, R2Address& out);

class R2Provider : public HttpProviderBase {
public:
    // The longest a signed link can live.
    static constexpr int64_t kLongestLinkSeconds = 7 * 86400;

    explicit R2Provider(HttpFn http = nullptr) : HttpProviderBase(std::move(http)) {}

    // A file up to `singleLimit` goes up in one request, a larger one in
    // parts of `partSize`, each sent from the disk (tests set small ones).
    // The parts grow with the file: an upload has 10,000 at the most.
    void SetUploadLimits(int64_t singleLimit, int64_t partSize) {
        singleUploadLimit_ = singleLimit; partSize_ = partSize;
    }
    // The same for a rename, which copies on R2 itself: 5 GiB is the most one
    // request may copy.
    void SetCopyLimits(int64_t singleLimit, int64_t partSize) {
        singleCopyLimit_ = singleLimit; copyPartSize_ = partSize;
    }

    std::string Id() const override { return "r2"; }
    std::string DisplayName() const override { return "Cloudflare R2"; }
    ProviderCapabilities Capabilities() const override;

    Result Verify(const Account& account, const Credentials& credentials) override;
    Result List(const Account& account, const Credentials& credentials,
                const std::string& path, std::vector<Entry>& out) override;
    Result MakeDirectory(const Account& account, const Credentials& credentials,
                         const std::string& path) override;
    // R2 checks what arrives against a SHA-256 of what was read, so a file
    // damaged on the way is refused rather than kept. The file's date goes
    // along as "mtime" metadata, the one rclone writes and reads.
    Result Upload(const Account& account, const Credentials& credentials,
                  const std::string& localPath, const std::string& remotePath) override;
    Result Download(const Account& account, const Credentials& credentials,
                    const std::string& remotePath, const std::string& localPath) override;
    Result Delete(const Account& account, const Credentials& credentials,
                  const std::string& path, bool isDirectory) override;
    // Refuses a name that is taken. A folder that cannot be copied whole is
    // left as it was.
    Result Rename(const Account& account, const Credentials& credentials,
                  const std::string& path, const std::string& newName) override;
    Result CreateShareLink(const Account& account, const Credentials& credentials,
                           const std::string& remotePath,
                           const ShareLinkOptions& options, ShareLink& out) override;

private:
    using Params = std::vector<std::pair<std::string, std::string>>;
    struct Object { std::string key, modified, storageClass; int64_t size = 0; };
    struct Page { std::vector<Object> objects; std::vector<std::string> folders; std::string next; };
    // One part of a multipart upload: makes `request` carry it.
    using FillPart = std::function<Result(int64_t offset, int64_t length, UltraNetHttpRequest& request)>;

    // Gives `request` the object's URL (the bucket's for an empty key) and
    // signs it; `payloadHash` empty: of the request's own body.
    static Result Sign(const Account& account, const Credentials& credentials,
                       const std::string& key, const Params& params,
                       const std::string& payloadHash, UltraNetHttpRequest& request);
    // Signs and sends.
    Result Ask(const Account& account, const Credentials& credentials, const std::string& key,
               const Params& params, UltraNetHttpRequest request, UltraNetResponse& response,
               const LocalisedText& what, const std::string& payloadHash = std::string()) const;
    // What is there under `prefix`, a page at a time; with `folders` the keys
    // below the next "/" as one folder each.
    Result ListPage(const Account& account, const Credentials& credentials,
                    const std::string& prefix, bool folders, std::string next, int most,
                    Page& out, const LocalisedText& what) const;
    Result ListAll(const Account& account, const Credentials& credentials,
                   const std::string& prefix, std::vector<Object>& out, const LocalisedText& what) const;
    Result DeleteKey(const Account& account, const Credentials& credentials,
                     const std::string& key, const LocalisedText& what) const;
    Result Copy(const Account& account, const Credentials& credentials, const Object& from,
                const std::string& to, const LocalisedText& what) const;
    Result InParts(const Account& account, const Credentials& credentials, const std::string& key,
                   int64_t total, int64_t partSize, const UltraNetHttpRequest& create,
                   const FillPart& fill, const LocalisedText& what) const;

    int64_t singleUploadLimit_ = 100ll * 1024 * 1024;
    int64_t partSize_          = 64ll * 1024 * 1024;
    int64_t singleCopyLimit_   = 4ll * 1024 * 1024 * 1024;
    int64_t copyPartSize_      = 1024ll * 1024 * 1024;
};

} // namespace UltraCloud
