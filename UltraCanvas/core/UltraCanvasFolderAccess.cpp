// core/UltraCanvasFolderAccess.cpp
// FolderAccess where a folder is reachable by its path alone: nothing to keep
// and nothing to download. iOS has its own (OS/iOS/UltraCanvasiOSFolderAccess.mm),
// where a picked folder needs a security-scoped bookmark and an iCloud file
// may not be on the device. ReadCloudPlaceholder is here for every platform.
// Version: 1.2.0 - CloudPlaceholderPath; DownloadNow with nothing to do
// Version: 1.1.0 - ReadCloudPlaceholder; NeedsDownload and Download with nothing to do
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPropertyList.h"

#include <filesystem>
#include <system_error>

namespace UltraCanvas {
namespace FolderAccess {

    bool ReadCloudPlaceholder(const std::string& placeholderPath,
                              std::string& name, uint64_t& size) {
        static const std::string kSuffix = ".icloud";
        const std::string file = PathToUtf8(PathFromUtf8(placeholderPath).filename());
        // "." + at least one character + ".icloud"
        if (file.size() <= kSuffix.size() + 1 || file[0] != '.' ||
            file.compare(file.size() - kSuffix.size(), kSuffix.size(), kSuffix) != 0)
            return false;
        std::error_code ec;
        if (!std::filesystem::is_regular_file(PathFromUtf8(placeholderPath), ec) || ec)
            return false;
        name = file.substr(1, file.size() - 1 - kSuffix.size());
        size = 0;
        // The placeholder is a property list iCloud wrote: the file's own
        // name (NSURLNameKey) and size (NSURLFileSizeKey). One that cannot be
        // read still stands for the file its name gives.
        UCPropertyList plist;
        if (UCPropertyList::Read(placeholderPath, plist)) {
            const std::string recorded = plist.GetString("NSURLNameKey");
            // Only a plain name: a placeholder is never a path elsewhere.
            if (!recorded.empty() && recorded.find_first_of("/\\") == std::string::npos &&
                recorded != "." && recorded != "..")
                name = recorded;
            const long long bytes = plist.GetInteger("NSURLFileSizeKey", 0);
            if (bytes > 0) size = static_cast<uint64_t>(bytes);
        }
        return true;
    }

    std::string CloudPlaceholderPath(const std::string& path) {
        const std::filesystem::path file = PathFromUtf8(path);
        const std::string name = PathToUtf8(file.filename());
        if (name.empty()) return std::string();
        return PathToUtf8(file.parent_path() / PathFromUtf8("." + name + ".icloud"));
    }

} // namespace FolderAccess
} // namespace UltraCanvas

#ifndef ULTRACANVAS_IOS

namespace UltraCanvas {
namespace FolderAccess {

    bool Supported() { return false; }

    bool Remember(const std::string&) { return false; }

    void Forget(const std::string&) {}

    std::vector<std::string> Restore() { return {}; }

    bool NeedsDownload(const std::string&) { return false; }

    void Download(const std::string&,
                  std::function<void(bool ok, const std::string& error)> done) {
        if (done) done(true, std::string());
    }

    bool DownloadNow(const std::string&, std::string& error, const std::function<bool()>&) {
        error.clear();
        return true;
    }

} // namespace FolderAccess
} // namespace UltraCanvas

#endif // !ULTRACANVAS_IOS
