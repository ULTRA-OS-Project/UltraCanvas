// core/UltraCanvasThumbnailDiskCache.cpp
// Thumbnails kept as files between runs. See UltraCanvasThumbnailDiskCache.h
// for what is stored and why.
// Version: 1.3.0 - CarryOver: a copied, moved or renamed file takes its thumbnails along (the
//                  sizes asked for in this run are remembered for it)
// Version: 1.2.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasThumbnailDiskCache.h"
#include "UltraCanvasUtils.h"   // PathFromUtf8

#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <set>
#include <tuple>
#include <vector>
#include "UltraCanvasPathUtf8.h"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>    // GetCurrentProcessId, for the temporary's name
#else
#include <unistd.h>     // getpid, likewise
#endif

namespace UltraCanvas {
namespace ThumbnailDiskCache {

namespace fs = std::filesystem;

namespace {

    // The directory under DiskCache::Root(), and the extension every file in
    // it carries. ".tmp" is an interrupted write's leftover and is swept on
    // the same rule, exactly as the icon cache does it.
    constexpr const char* kDirectoryName = "thumbnails";

    const std::vector<std::string>& CacheExtensions() {
        static const std::vector<std::string> extensions = { ".ucth", ".tmp" };
        return extensions;
    }

    // ===== ON-DISK ENTRY FORMAT =====
    // A fixed header followed by the QOI blob. Every field in it exists to
    // answer one question — "is this file still the answer to my request?" —
    // and anything that cannot answer yes is treated as a miss.
    //
    // QOI blobs are documented (QoiPixmapCodec.h) as in-process only: their
    // byte layout is endian-local and carries no interchange guarantees. That
    // is fine for a per-user cache on one machine, and `endian` plus
    // `version` are what make it safe — a file written by a build that laid
    // the bytes out differently fails the check and is re-made rather than
    // decoded into nonsense.
    constexpr uint32_t kMagic = 0x48544355;      // 'UCTH' little-endian
    // 2: the header gained `generation` (kRendererGeneration).
    constexpr uint32_t kFormatVersion = 2;
    constexpr uint32_t kEndianTag = 0x01020304;

    struct Header {
        uint32_t magic = kMagic;
        uint32_t version = kFormatVersion;
        uint32_t endian = kEndianTag;
        uint32_t blobSize = 0;
        // What the thumbnail was made from. A source that has changed size or
        // modification time makes the entry stale — that is the whole
        // freshness rule, and it is the file's own, not a timer.
        uint64_t sourceSize = 0;
        int64_t  sourceTime = 0;
        // The request, repeated. The file name is a hash of exactly these,
        // so this is the collision guard: two different requests that hash
        // alike produce a miss instead of each other's picture.
        uint64_t pathHash = 0;
        int32_t  width = 0;
        int32_t  height = 0;
        int32_t  fit = 0;
        int32_t  scaleQ = 0;
        // The renderer generation of the build that drew it: a thumbnail is
        // as stale after a renderer fix as after an edit of its source.
        uint32_t generation = 0;
        uint32_t reserved = 0;   // keeps the header a multiple of 8 bytes
    };

    uint64_t HashText(const std::string& text, uint64_t seed) {
        uint64_t hash = seed;
        for (unsigned char c : text) {
            hash ^= static_cast<uint64_t>(c);
            hash *= 1099511628211ull;            // FNV-1a, 64 bit
        }
        return hash;
    }

    // The scale as an integer, the same quantisation the in-memory slot key
    // uses (UltraCanvasFilerWidget::ThumbSlotKey) so the two caches agree on
    // what counts as the same request.
    int32_t Quantise(float scale) {
        return static_cast<int32_t>(scale * 100.0f);
    }

    uint64_t HashRequest(const Request& request) {
        uint64_t hash = HashText(request.sourcePath, 1469598103934665603ull);
        hash = HashText("|" + std::to_string(request.width)
                            + "x" + std::to_string(request.height)
                            + "|" + std::to_string(request.fit)
                            + "|" + std::to_string(Quantise(request.scale)),
                        hash);
        return hash;
    }

    std::string HexOf(uint64_t value) {
        char buffer[17] = {};
        std::snprintf(buffer, sizeof buffer, "%016llx",
                      static_cast<unsigned long long>(value));
        return buffer;
    }

    // ===== STATE =====
    // A mutex around the directory and the enabled flag only. The file
    // operations themselves are not serialised: several thumbnail workers
    // read and write different files at once, which is the point of having
    // four of them, and the rename-into-place below is what makes concurrent
    // writes of the SAME file safe.
    std::mutex g_mutex;
    std::string g_directoryOverride;
    std::atomic<bool> g_enabled{true};
    std::atomic<uint32_t> g_generationOverride{0};
    std::atomic<bool> g_swept{false};

    // The sizes thumbnails were asked for at in this run (width, height,
    // fit, quantised scale): what CarryOver looks for, since an entry's file
    // name is a hash of its path and its size and cannot be found by path
    // alone. A handful - one per view and tile size in use - bounded anyway.
    using Geometry = std::tuple<int32_t, int32_t, int32_t, int32_t>;
    constexpr size_t kMaxGeometries = 32;
    std::mutex g_geometryMutex;
    std::set<Geometry> g_geometries;

    void RememberGeometry(const Request& request) {
        const Geometry g{request.width, request.height, request.fit, Quantise(request.scale)};
        std::lock_guard<std::mutex> lock(g_geometryMutex);
        if (g_geometries.size() < kMaxGeometries || g_geometries.count(g)) g_geometries.insert(g);
    }

    std::string ResolveDirectory() {
        std::string override;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            override = g_directoryOverride;
        }
        if (!override.empty()) {
            std::error_code ec;
            fs::create_directories(PathFromUtf8(override), ec);
            return ec ? std::string() : override;
        }
        return DiskCache::Directory(kDirectoryName);
    }

    bool WriteEntry(const std::string& directory, const Request& request,
                    const std::vector<uint8_t>& blob, const SourceStamp& madeFrom);

    std::string FilePathFor(const std::string& directory, const Request& request) {
        return directory + "/" + HexOf(HashRequest(request)) + ".ucth";
    }

    bool ValidHeader(const Header& header, const Request& request,
                     const SourceStamp& source) {
        return header.magic == kMagic
            && header.version == kFormatVersion
            && header.endian == kEndianTag
            && header.blobSize > 0
            && header.sourceSize == source.size
            && header.sourceTime == source.time
            && header.pathHash == HashText(request.sourcePath,
                                           1469598103934665603ull)
            && header.width == request.width
            && header.height == request.height
            && header.fit == request.fit
            && header.scaleQ == Quantise(request.scale)
            && header.generation == RendererGeneration();
    }

    // A file handle that closes itself however the function leaves. The C
    // stdio calls are deliberate: this runs on the thumbnail workers, where a
    // read is a few dozen kilobytes and an iostream's buffering and locale
    // machinery is all cost and no benefit.
    struct FileHandle {
        std::FILE* file = nullptr;
        explicit FileHandle(std::FILE* f) : file(f) {}
        ~FileHandle() { Close(); }
        FileHandle(const FileHandle&) = delete;
        FileHandle& operator=(const FileHandle&) = delete;
        explicit operator bool() const { return file != nullptr; }
        // Closing early, by name rather than by destructor, because what
        // follows is a remove() or a rename() of the same file — and Windows
        // refuses both while a handle is open.
        void Close() {
            if (file) { std::fclose(file); file = nullptr; }
        }
    };

    std::FILE* OpenFile(const std::string& path, const char* mode) {
#if defined(_WIN32) || defined(_WIN64)
        // The path may hold characters the active code page cannot express;
        // go through the wide form, which is what PathFromUtf8 produces.
        const std::wstring wide = PathFromUtf8(path).wstring();
        const std::wstring wideMode(mode, mode + std::strlen(mode));
        return _wfopen(wide.c_str(), wideMode.c_str());
#else
        return UltraCanvas::OpenFileUtf8(path, mode);
#endif
    }

} // namespace

SourceStamp StampSource(const std::string& path) {
    // Unreadable is an invalid stamp, which Load() treats as a miss and
    // Store() refuses: an unreadable source is never a stale hit.
    return StampFile(path);
}

bool IsEnabled() { return g_enabled.load(); }

void SetEnabled(bool enabled) { g_enabled.store(enabled); }

std::string Directory() {
    // Deliberately not gated on the switch: where the cache lives does not
    // stop being true because it is switched off, and a settings page showing
    // the location - with the files still in it, waiting to expire - needs the
    // path either way. Empty means the platform offered nowhere writable.
    return ResolveDirectory();
}

void SetDirectoryOverride(const std::string& directory) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_directoryOverride = directory;
    g_swept.store(false);
}

bool IsAvailable() {
    return g_enabled.load() && !ResolveDirectory().empty();
}

uint32_t RendererGeneration() {
    const uint32_t overridden = g_generationOverride.load();
    return overridden != 0 ? overridden : kRendererGeneration;
}

void SetRendererGenerationOverride(uint32_t generation) {
    g_generationOverride.store(generation);
}

std::vector<uint8_t> Load(const Request& request) {
    if (!g_enabled.load() || request.sourcePath.empty()) return {};
    if (request.width <= 0 || request.height <= 0) return {};
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return {};

    RememberGeometry(request);
    const SourceStamp source = StampSource(request.sourcePath);
    if (!source.valid) return {};

    const std::string path = FilePathFor(directory, request);
    FileHandle handle(OpenFile(path, "rb"));
    if (!handle) return {};

    Header header;
    if (std::fread(&header, sizeof header, 1, handle.file) != 1) return {};
    if (!ValidHeader(header, request, source)) {
        // Either the source changed under it or the file is from another
        // build. Both mean this entry can never be a hit again, so it goes
        // now rather than waiting two weeks to be swept: the same tile is
        // about to write its replacement.
        handle.Close();
        std::error_code ec;
        fs::remove(PathFromUtf8(path), ec);
        return {};
    }

    std::vector<uint8_t> blob(header.blobSize);
    if (std::fread(blob.data(), 1, blob.size(), handle.file) != blob.size()) {
        return {};   // truncated: treated as a miss, rewritten by the caller
    }

    // Served today. DiskCache::Touch writes at most once a day per file, so
    // scrolling a folder of a thousand pictures costs no disk writes at all
    // after the first.
    DiskCache::Touch(path);
    return blob;
}

bool Store(const Request& request, const std::vector<uint8_t>& blob,
           const SourceStamp& madeFrom) {
    if (!g_enabled.load() || blob.empty() || request.sourcePath.empty()) return false;
    if (request.width <= 0 || request.height <= 0) return false;
    if (blob.size() > 0xFFFFFFFFull) return false;
    if (!madeFrom.valid) return false;
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return false;

    RememberGeometry(request);
    // The source moved on while the thumbnail was being made: the blob may
    // show what the file held before, and recording it would make that the
    // answer for what the file holds now. The tile asks again after the
    // change anyway (the folder watch rescans), and that decode stores.
    if (StampSource(request.sourcePath) != madeFrom) return false;
    return WriteEntry(directory, request, blob, madeFrom);
}

namespace {

// One entry written beside its final name and renamed into place.
bool WriteEntry(const std::string& directory, const Request& request,
                const std::vector<uint8_t>& blob, const SourceStamp& madeFrom) {
    Header header;
    header.blobSize = static_cast<uint32_t>(blob.size());
    header.sourceSize = madeFrom.size;
    header.sourceTime = madeFrom.time;
    header.pathHash = HashText(request.sourcePath, 1469598103934665603ull);
    header.width = request.width;
    header.height = request.height;
    header.fit = request.fit;
    header.scaleQ = Quantise(request.scale);
    header.generation = RendererGeneration();

    const std::string path = FilePathFor(directory, request);
    // Write beside the target and rename: four workers (and two copies of the
    // application) can be thumbnailing the same folder, and a reader must
    // never see a half-written entry. The process id keeps two writers from
    // sharing one temporary.
    const std::string temp = path + "."
#if defined(_WIN32) || defined(_WIN64)
            + std::to_string(static_cast<unsigned long>(::GetCurrentProcessId()))
#else
            + std::to_string(static_cast<unsigned long>(::getpid()))
#endif
            + ".tmp";

    {
        FileHandle handle(OpenFile(temp, "wb"));
        if (!handle) return false;
        if (std::fwrite(&header, sizeof header, 1, handle.file) != 1 ||
            std::fwrite(blob.data(), 1, blob.size(), handle.file) != blob.size()) {
            handle.Close();
            std::error_code ec;
            fs::remove(PathFromUtf8(temp), ec);
            return false;
        }
    }

    std::error_code ec;
    fs::rename(PathFromUtf8(temp), PathFromUtf8(path), ec);
    if (ec) {
        // Windows will not rename onto an existing file that someone has
        // open; the entry already there is as good as this one, so drop the
        // temporary and call it done.
        fs::remove(PathFromUtf8(temp), ec);
        return false;
    }
    return true;
}

// The entries of one file carried to another at every remembered size: the
// file `to` holds the bytes `from` held when they were drawn. `fromBefore` is
// `from` now (a copy) or invalid (a move: it is gone, and the copy's size
// alone stands for it, as its time does when the move kept it).
size_t CarryOverFile(const std::string& directory, const std::string& from,
                     const std::string& to, bool moved,
                     const std::vector<Geometry>& geometries) {
    const SourceStamp target = StampSource(to);
    if (!target.valid) return 0;
    SourceStamp source;
    if (!moved) {
        source = StampSource(from);
        if (!source.valid || source.size != target.size) return 0;
    }
    size_t carried = 0;
    for (const Geometry& g : geometries) {
        Request old;
        old.sourcePath = from;
        old.width = std::get<0>(g);
        old.height = std::get<1>(g);
        old.fit = std::get<2>(g);
        // Half a step over, so Quantise truncates back to the same integer.
        old.scale = (static_cast<float>(std::get<3>(g)) + 0.5f) / 100.0f;
        const std::string oldFile = FilePathFor(directory, old);
        std::vector<uint8_t> blob;
        {
            FileHandle handle(OpenFile(oldFile, "rb"));
            if (!handle) continue;
            Header header;
            if (std::fread(&header, sizeof header, 1, handle.file) != 1) continue;
            const bool sameRequest =
                    header.magic == kMagic && header.version == kFormatVersion &&
                    header.endian == kEndianTag && header.blobSize > 0 &&
                    header.pathHash == HashText(from, 1469598103934665603ull) &&
                    header.width == old.width && header.height == old.height &&
                    header.fit == old.fit && header.scaleQ == std::get<3>(g) &&
                    header.generation == RendererGeneration();
            // Drawn from the bytes that went: the source as it is (a copy),
            // or the bytes now at `to` (a move).
            const bool sameBytes = moved
                    ? header.sourceSize == target.size
                    : header.sourceSize == source.size && header.sourceTime == source.time;
            if (!sameRequest || !sameBytes) continue;
            blob.resize(header.blobSize);
            if (std::fread(blob.data(), 1, blob.size(), handle.file) != blob.size()) continue;
        }
        Request fresh = old;
        fresh.sourcePath = to;
        if (WriteEntry(directory, fresh, blob, target)) ++carried;
        if (moved) {
            std::error_code ec;
            fs::remove(PathFromUtf8(oldFile), ec);   // nothing is left to show it
        }
    }
    return carried;
}

} // namespace

size_t CarryOver(const std::string& fromPath, const std::string& toPath, bool moved,
                 size_t maxFiles) {
    if (!g_enabled.load() || fromPath.empty() || toPath.empty() || fromPath == toPath) return 0;
    std::vector<Geometry> geometries;
    {
        std::lock_guard<std::mutex> lock(g_geometryMutex);
        geometries.assign(g_geometries.begin(), g_geometries.end());
    }
    if (geometries.empty()) return 0;   // no thumbnail asked for in this run, none to look for
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return 0;

    std::error_code ec;
    const fs::path to = PathFromUtf8(toPath);
    if (!fs::is_directory(fs::symlink_status(to, ec))) {
        return CarryOverFile(directory, fromPath, toPath, moved, geometries);
    }
    // A folder: each file in the copy, from the file it was copied from.
    const fs::path from = PathFromUtf8(fromPath);
    size_t carried = 0, files = 0;
    for (fs::recursive_directory_iterator it(to, fs::directory_options::skip_permission_denied, ec), end;
         it != end && !ec; it.increment(ec)) {
        std::error_code tec;
        if (!it->is_regular_file(tec) || tec) continue;
        if (++files > maxFiles) break;
        const fs::path rel = it->path().lexically_relative(to);
        carried += CarryOverFile(directory, PathToUtf8(from / rel), PathToUtf8(it->path()), moved,
                                 geometries);
    }
    return carried;
}

void SweepOnce() {
    if (!g_enabled.load()) return;
    if (g_swept.exchange(true)) return;
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return;
    DiskCache::Sweep(directory, CacheExtensions());
}

DiskCache::Usage GetUsage() {
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return {};
    return DiskCache::Measure(directory, CacheExtensions());
}

size_t Clear() {
    const std::string directory = ResolveDirectory();
    if (directory.empty()) return 0;
    return DiskCache::Clear(directory, CacheExtensions());
}

} // namespace ThumbnailDiskCache
} // namespace UltraCanvas
