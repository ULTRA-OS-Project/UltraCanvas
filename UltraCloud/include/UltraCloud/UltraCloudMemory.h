// UltraCloud/include/UltraCloud/UltraCloudMemory.h
// The in-memory provider (id "memory"): a fake cloud that lives in the
// process. For tests, demos and UI work without a server — nothing is
// contacted. Links look like https://demo.ultra-os.local/s/<n>.
// Version: 0.2.0 - GetUsage, SetLimit: an upload past the limit is StorageFull
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCloudProvider.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCloud {

class MemoryProvider : public ICloudProvider, public IStorageUsageProvider {
public:
    std::string Id() const override { return "memory"; }
    std::string DisplayName() const override { return "Demo storage (in memory)"; }
    ProviderCapabilities Capabilities() const override;

    Result Verify(const Account& account, const Credentials& credentials) override;
    Result List(const Account& account, const Credentials& credentials,
                const std::string& path, std::vector<Entry>& out) override;
    Result MakeDirectory(const Account& account, const Credentials& credentials,
                         const std::string& path) override;
    Result Upload(const Account& account, const Credentials& credentials,
                  const std::string& localPath, const std::string& remotePath) override;
    Result Download(const Account& account, const Credentials& credentials,
                    const std::string& remotePath, const std::string& localPath) override;
    Result CreateShareLink(const Account& account, const Credentials& credentials,
                           const std::string& remotePath,
                           const ShareLinkOptions& options, ShareLink& out) override;

    Result GetUsage(const Account& account, const Credentials& credentials,
                    StorageUsage& out) override;

    // Give an account's fake storage a limit; below 0 takes it away again. An
    // upload that would go past it is refused as ResultCode::StorageFull.
    static void SetLimit(const std::string& accountId, int64_t limitBytes);
    // Put a file (or a folder when `size` < 0) into an account's fake storage.
    static void Seed(const std::string& accountId, const std::string& path, int64_t size,
                     const std::string& modified = "");
    static void Clear();
};

} // namespace UltraCloud
