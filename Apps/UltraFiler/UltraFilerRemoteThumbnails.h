// Apps/UltraFiler/UltraFilerRemoteThumbnails.h
// Thumbnails for the files on a remote drive, without fetching them.
//
// A file on a drive is not on this disk, so the filer widget draws a
// thumbnail for it only from a local file the host names
// (FilerEntry::thumbnailPath). Two are at hand without a transfer:
//
//   - the local file it was uploaded from. Every upload is recorded here -
//     the remote path it went to, the local file and its size - and a listing
//     that shows a file of that path and size takes its thumbnail from the
//     local one, which is usually in the thumbnail cache already. A local
//     file that has gone or changed size since is not used;
//   - a preview copy fetched for the preview pane before
//     (UltraFilerRemoteCache.h: RemotePreviewCacheKey), which is the file.
//
// Any drive kind: FTP, SFTP, WebDAV and the cloud services alike.
//
// The record is kept between runs in a small text file, one upload per line:
//
//     UltraFilerRemoteThumbnails 1
//     size <tab> ultracloud://<account>/<path> <tab> <local path>
//
// escaped as the listing cache is, at most kRemoteThumbnailSourcesMax of them,
// the oldest dropped first. Header-only and free of UltraCloud and of the
// filer widget, so Tests/FilerRemoteCacheTest.cpp checks it on any build.
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerRemoteCache.h"   // EscapeRemoteCacheField, the preview copies' names
#include "UltraCanvasPathUtf8.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace UltraCanvas {

inline constexpr std::size_t kRemoteThumbnailSourcesMax = 4096;
inline constexpr const char* kRemoteThumbnailSourcesHeader = "UltraFilerRemoteThumbnails 1";

class RemoteThumbnailSources {
public:
    // An upload of `localFile` (`size` bytes) to the remote file `remotePath`.
    // A later upload to the same path replaces it.
    void Record(const std::string& remotePath, const std::string& localFile, uint64_t size) {
        if (remotePath.empty() || localFile.empty()) return;
        if (sources_.find(remotePath) == sources_.end()) order_.push_back(remotePath);
        sources_[remotePath] = {localFile, size};
        while (order_.size() > kRemoteThumbnailSourcesMax) {
            sources_.erase(order_.front());
            order_.pop_front();
        }
    }

    // The remote file `from` is now `to` (a rename on the drive). False when
    // nothing was recorded for it.
    bool Rename(const std::string& from, const std::string& to) {
        auto it = sources_.find(from);
        if (it == sources_.end() || to.empty() || from == to) return false;
        const Source source = it->second;
        sources_.erase(it);
        for (std::string& p : order_)
            if (p == from) { p = to; break; }
        if (sources_.find(to) != sources_.end()) {   // replaced what was there
            for (auto o = order_.begin(); o != order_.end(); ++o)
                if (*o == to) { order_.erase(o); break; }
        }
        sources_[to] = source;
        return true;
    }

    // The local file the remote file `remotePath` of `size` bytes was
    // uploaded from, while it is still there at that size; empty otherwise.
    std::string Find(const std::string& remotePath, uint64_t size) const {
        auto it = sources_.find(remotePath);
        if (it == sources_.end() || it->second.size != size) return std::string();
        std::error_code ec;
        const auto onDisk = std::filesystem::file_size(PathFromUtf8(it->second.localFile), ec);
        if (ec || static_cast<uint64_t>(onDisk) != size) return std::string();
        return it->second.localFile;
    }

    std::size_t Size() const { return sources_.size(); }

    // Reads the record from `file`; a line that does not parse is dropped,
    // a file of another format is not read at all.
    bool Load(const std::string& file) {
        std::FILE* in = OpenFileUtf8(file, "rb");
        if (!in) return false;
        std::string text;
        char buffer[16384];
        std::size_t n = 0;
        while ((n = std::fread(buffer, 1, sizeof buffer, in)) > 0) text.append(buffer, n);
        std::fclose(in);
        std::size_t pos = 0;
        bool first = true;
        while (pos < text.size()) {
            std::size_t end = text.find('\n', pos);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(pos, end - pos);
            pos = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (first) {
                first = false;
                if (line != kRemoteThumbnailSourcesHeader) return false;
                continue;
            }
            const std::size_t t1 = line.find('\t');
            const std::size_t t2 = t1 == std::string::npos ? t1 : line.find('\t', t1 + 1);
            if (t2 == std::string::npos) continue;
            std::string remote, local;
            if (!UnescapeRemoteCacheField(line.substr(t1 + 1, t2 - t1 - 1), remote) ||
                !UnescapeRemoteCacheField(line.substr(t2 + 1), local))
                continue;
            char* stop = nullptr;
            const std::string sizeText = line.substr(0, t1);
            const unsigned long long size = std::strtoull(sizeText.c_str(), &stop, 10);
            if (sizeText.empty() || !stop || *stop != '\0') continue;
            Record(remote, local, static_cast<uint64_t>(size));
        }
        return true;
    }

    bool Save(const std::string& file) const {
        std::string text = std::string(kRemoteThumbnailSourcesHeader) + "\n";
        for (const std::string& remote : order_) {
            auto it = sources_.find(remote);
            if (it == sources_.end()) continue;
            text += std::to_string(static_cast<unsigned long long>(it->second.size)) + "\t" +
                    EscapeRemoteCacheField(remote) + "\t" +
                    EscapeRemoteCacheField(it->second.localFile) + "\n";
        }
        const std::string temp = file + ".tmp";
        std::FILE* out = OpenFileUtf8(temp, "wb");
        if (!out) return false;
        const bool written = std::fwrite(text.data(), 1, text.size(), out) == text.size();
        std::fclose(out);
        std::error_code ec;
        if (!written) {
            std::filesystem::remove(PathFromUtf8(temp), ec);
            return false;
        }
        std::filesystem::rename(PathFromUtf8(temp), PathFromUtf8(file), ec);
        return !ec;
    }

private:
    struct Source {
        std::string localFile;
        uint64_t size = 0;
    };
    std::unordered_map<std::string, Source> sources_;
    std::deque<std::string> order_;   // oldest first
};

// The preview copy of the remote file `remotePath` (`size` bytes, modified at
// `modified`, named `name`) in the preview cache `previewDirectory`, when one
// was fetched before; empty otherwise. Where RequestPreviewCopy puts it.
inline std::string RemotePreviewCopyPath(const std::string& previewDirectory,
                                         const std::string& remotePath, const std::string& name,
                                         uint64_t size, std::time_t modified) {
    if (previewDirectory.empty() || name.empty()) return std::string();
    const std::filesystem::path copy = PathFromUtf8(previewDirectory) /
            RemotePreviewCacheKey(remotePath, size, modified) / RemotePreviewLocalName(name);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(copy, ec) || ec) return std::string();
    return PathToUtf8(copy);
}

} // namespace UltraCanvas
