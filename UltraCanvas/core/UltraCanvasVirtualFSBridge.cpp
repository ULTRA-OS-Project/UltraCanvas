// UltraCanvas/core/UltraCanvasVirtualFSBridge.cpp
// Implementation of VirtualFS bridge for UltraCanvas
// Version: 1.3.3 - IsLZXSupported answers for the build (it said true without
//                  libarchive and libmspack); IsCABSupported, IsCHMSupported
// Version: 1.3.2 - ReadFromCHM opens the UTF-8 path itself (libmspack's own
//                  fopen never found a non-ASCII name on Windows) and unpacks
//                  the entry into memory, not through a file
// Version: 1.3.1 - the decompressors grow their buffer with the data that
//                  arrives and stop at VirtualFS_GetMaxInMemoryBytes() (a
//                  Zstandard header naming exabytes was allocated as told);
//                  ReadFromCHM unpacks into a private folder, not a guessable
//                  name in /tmp
// Version: 1.3.0 - ExtractArchive hands onExistingFile on to VirtualFS (VirtualFSExtractOptions)
// Version: 1.2.0 - CreateArchive hands options.archive.method on as the archive's
//                  compressionMethod (refusing a type no archive can be written in)
// Version: 1.1.0 - CreateArchive hands options.archive on to VirtualFS
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasVirtualFSBridge.h"

// VirtualFS includes
#include <VirtualFS/VirtualFS.h>
#include <VirtualFS/VirtualFSCompression.h>

// Standard library
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <new>
#include <cstdlib>
#include <system_error>
#include "UltraCanvasPathUtf8.h"

// Compression libraries
#ifdef VIRTUALFS_HAS_ZLIB
#include <zlib.h>
#endif

#ifdef VIRTUALFS_HAS_ZSTD
#include <zstd.h>
#endif

#ifdef VIRTUALFS_HAS_LZ4
#include <lz4.h>
#include <lz4hc.h>
#endif

// LZX support via libmspack (optional)
#ifdef VIRTUALFS_HAS_LIBMSPACK
#include <mspack.h>
#endif

namespace UltraCanvas {

#ifdef VIRTUALFS_HAS_LIBMSPACK
// ===== LIBMSPACK'S FILE ACCESS =====
// libmspack reads and writes through a table of functions (mspack_system),
// and its own opens a path with fopen: on Windows that takes the name in the
// process's code page, so a .chm in a folder with a Thai or German name was
// never found. This table opens the UTF-8 path as every other file here is
// opened (PathFromUtf8, the wide name on Windows), and writes an unpacked
// entry into memory instead of a file.
namespace {

    // Where an unpacked entry goes. Its address is the "name" given to
    // extract(); ChmOpen recognises it among the sinks alive in this thread.
    struct ChmSink {
        std::vector<uint8_t> bytes;
        uint64_t limit = 0;
        bool refused = false;    // the entry outgrew `limit`
        ChmSink() : previous(current) { current = this; }
        ~ChmSink() { current = previous; }
        ChmSink(const ChmSink&) = delete;
        ChmSink& operator=(const ChmSink&) = delete;
        static bool IsSink(const char* name) {
            for (const ChmSink* sink = current; sink; sink = sink->previous) {
                if (reinterpret_cast<const char*>(sink) == name) return true;
            }
            return false;
        }
    private:
        ChmSink* previous;
        static thread_local ChmSink* current;
    };
    thread_local ChmSink* ChmSink::current = nullptr;

    // One open "file" of libmspack's: the archive on disk, or a sink.
    struct ChmFile {
        FILE* disk = nullptr;
        ChmSink* sink = nullptr;
    };

    struct mspack_file* ChmOpen(struct mspack_system*, const char* name, int mode) {
        if (!name) return nullptr;
        if (mode == MSPACK_SYS_OPEN_WRITE) {
            // Only into memory: a name that is not a sink is not written.
            if (!ChmSink::IsSink(name)) return nullptr;
            ChmFile* file = new (std::nothrow) ChmFile;
            if (!file) return nullptr;
            file->sink = reinterpret_cast<ChmSink*>(const_cast<char*>(name));
            file->sink->bytes.clear();
            file->sink->refused = false;
            return reinterpret_cast<struct mspack_file*>(file);
        }
        if (mode != MSPACK_SYS_OPEN_READ) return nullptr;
        FILE* disk = nullptr;
        try {
            const std::filesystem::path path = PathFromUtf8(name);
#if defined(_WIN32)
            disk = _wfopen(path.c_str(), L"rb");
#else
            disk = std::fopen(path.c_str(), "rb");
#endif
        } catch (...) {
            return nullptr;      // not UTF-8, or no memory for the name
        }
        if (!disk) return nullptr;
        ChmFile* file = new (std::nothrow) ChmFile;
        if (!file) {
            std::fclose(disk);
            return nullptr;
        }
        file->disk = disk;
        return reinterpret_cast<struct mspack_file*>(file);
    }

    void ChmClose(struct mspack_file* handle) {
        ChmFile* file = reinterpret_cast<ChmFile*>(handle);
        if (!file) return;
        if (file->disk) std::fclose(file->disk);
        delete file;
    }

    int ChmRead(struct mspack_file* handle, void* buffer, int bytes) {
        ChmFile* file = reinterpret_cast<ChmFile*>(handle);
        if (!file || !file->disk || !buffer || bytes < 0) return -1;
        const size_t got = std::fread(buffer, 1, static_cast<size_t>(bytes), file->disk);
        return std::ferror(file->disk) ? -1 : static_cast<int>(got);
    }

    int ChmWrite(struct mspack_file* handle, void* buffer, int bytes) {
        ChmFile* file = reinterpret_cast<ChmFile*>(handle);
        if (!file || !file->sink || !buffer || bytes < 0) return -1;
        ChmSink& sink = *file->sink;
        if (sink.bytes.size() + static_cast<uint64_t>(bytes) > sink.limit) {
            sink.refused = true;
            return -1;
        }
        try {
            const uint8_t* from = static_cast<const uint8_t*>(buffer);
            sink.bytes.insert(sink.bytes.end(), from, from + bytes);
        } catch (...) {
            sink.refused = true;
            return -1;
        }
        return bytes;
    }

    int ChmSeek(struct mspack_file* handle, off_t offset, int mode) {
        ChmFile* file = reinterpret_cast<ChmFile*>(handle);
        if (!file || !file->disk) return -1;
        const int origin = mode == MSPACK_SYS_SEEK_START ? SEEK_SET
                         : mode == MSPACK_SYS_SEEK_CUR   ? SEEK_CUR
                         : mode == MSPACK_SYS_SEEK_END   ? SEEK_END : -1;
        if (origin < 0) return -1;
#if defined(_WIN32)
        return _fseeki64(file->disk, static_cast<long long>(offset), origin);
#else
        return fseeko(file->disk, offset, origin);
#endif
    }

    off_t ChmTell(struct mspack_file* handle) {
        ChmFile* file = reinterpret_cast<ChmFile*>(handle);
        if (!file) return -1;
        if (file->sink) return static_cast<off_t>(file->sink->bytes.size());
#if defined(_WIN32)
        return static_cast<off_t>(_ftelli64(file->disk));
#else
        return ftello(file->disk);
#endif
    }

    void ChmMessage(struct mspack_file*, const char*, ...) {}
    void* ChmAlloc(struct mspack_system*, size_t bytes) { return std::malloc(bytes); }
    void ChmFree(void* pointer) { std::free(pointer); }
    void ChmCopy(void* from, void* to, size_t bytes) { std::memmove(to, from, bytes); }

    struct mspack_system ChmSystem() {
        struct mspack_system io;
        std::memset(&io, 0, sizeof(io));
        io.open = ChmOpen;
        io.close = ChmClose;
        io.read = ChmRead;
        io.write = ChmWrite;
        io.seek = ChmSeek;
        io.tell = ChmTell;
        io.message = ChmMessage;
        io.alloc = ChmAlloc;
        io.free = ChmFree;
        io.copy = ChmCopy;
        io.null_ptr = nullptr;
        return io;
    }

}  // namespace
#endif  // VIRTUALFS_HAS_LIBMSPACK

// Static members
bool UltraCanvasVirtualFSBridge::initialized = false;
std::string UltraCanvasVirtualFSBridge::lastError;

// ============================================================================
// INITIALIZATION
// ============================================================================

bool UltraCanvasVirtualFSBridge::Initialize() {
    if (initialized) {
        return true;
    }
    
    auto result = VirtualFS::VirtualFS_Initialize();
    if (result != VirtualFS::VirtualFSResult::Ok) {
        SetError("Failed to initialize VirtualFS: " + 
                 VirtualFS::VirtualFS_GetErrorMessage(result));
        return false;
    }
    
    initialized = true;
    return true;
}

void UltraCanvasVirtualFSBridge::Shutdown() {
    if (initialized) {
        VirtualFS::VirtualFS_Shutdown();
        initialized = false;
    }
}

bool UltraCanvasVirtualFSBridge::IsInitialized() {
    return initialized;
}

std::string UltraCanvasVirtualFSBridge::GetVersion() {
    return VirtualFS::VirtualFS_GetVersion();
}

// ============================================================================
// RAW DATA COMPRESSION
// ============================================================================

bool UltraCanvasVirtualFSBridge::Compress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    UCVFSCompressionType type,
    UCVFSCompressionLevel level) {
    
    UCVFSCompressionOptions options;
    options.type = type;
    options.level = level;
    return CompressWithOptions(input, output, options);
}

bool UltraCanvasVirtualFSBridge::CompressWithOptions(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    const UCVFSCompressionOptions& options) {
    
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    switch (options.type) {
        case UCVFSCompressionType::Uncompressed:
            output = input;
            return true;
            
        case UCVFSCompressionType::Deflate:
            return DeflateCompress(input, output, static_cast<int>(options.level));
            
        case UCVFSCompressionType::GZIP:
            return GzipCompress(input, output, static_cast<int>(options.level));
            
        case UCVFSCompressionType::Zstd:
            return ZstdCompress(input, output, static_cast<int>(options.level));
            
        case UCVFSCompressionType::LZ4:
            return LZ4Compress(input, output, options.level >= UCVFSCompressionLevel::Good);
            
        case UCVFSCompressionType::LZMA:
        case UCVFSCompressionType::LZMA2:
        case UCVFSCompressionType::BZip2:
        case UCVFSCompressionType::XZ:
        case UCVFSCompressionType::Brotli:
            // These require creating a temporary archive through VirtualFS
            // For now, fall back to Zstd
            SetError("Compression type not directly available, using Zstd");
            return ZstdCompress(input, output, static_cast<int>(options.level));
            
        default:
            SetError("Unknown compression type");
            return false;
    }
}

bool UltraCanvasVirtualFSBridge::Decompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    UCVFSCompressionType type,
    size_t expectedSize) {
    
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    switch (type) {
        case UCVFSCompressionType::Uncompressed:
            output = input;
            return true;
            
        case UCVFSCompressionType::Deflate:
            return DeflateDecompress(input, output, expectedSize);
            
        case UCVFSCompressionType::GZIP:
            return GzipDecompress(input, output);
            
        case UCVFSCompressionType::Zstd:
            return ZstdDecompress(input, output);
            
        case UCVFSCompressionType::LZ4:
            return LZ4Decompress(input, output, expectedSize);
            
        default:
            SetError("Decompression type not supported");
            return false;
    }
}

bool UltraCanvasVirtualFSBridge::DecompressAuto(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output) {
    
    UCVFSCompressionType detected = DetectCompressionFormat(input);
    
    if (detected == UCVFSCompressionType::Uncompressed) {
        // Not compressed or unknown format
        output = input;
        return true;
    }
    
    return Decompress(input, output, detected);
}

// ============================================================================
// DEFLATE IMPLEMENTATION
// ============================================================================

bool UltraCanvasVirtualFSBridge::DeflateCompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    int level) {
    
#ifdef VIRTUALFS_HAS_ZLIB
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    
    // Raw DEFLATE (negative windowBits = no header)
    if (deflateInit2(&stream, level, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        SetError("deflateInit2 failed");
        return false;
    }
    
    stream.next_in = const_cast<uint8_t*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    
    // Allocate output buffer
    output.resize(deflateBound(&stream, static_cast<uLong>(input.size())));
    stream.next_out = output.data();
    stream.avail_out = static_cast<uInt>(output.size());
    
    int ret = deflate(&stream, Z_FINISH);
    deflateEnd(&stream);
    
    if (ret != Z_STREAM_END) {
        SetError("deflate failed: " + std::to_string(ret));
        return false;
    }
    
    output.resize(stream.total_out);
    return true;
#else
    SetError("zlib not available");
    return false;
#endif
}

#ifdef VIRTUALFS_HAS_ZLIB
namespace {

// inflate() of the whole input into `output`, for both envelopes (windowBits
// -15: raw deflate; 15 + 16: gzip). The buffer starts at `expectedSize` where
// the caller knows it - believed only as far as the input could plausibly
// hold that much - and doubles as data arrives, up to
// VirtualFS_GetMaxInMemoryBytes(). `error` names what stopped it.
// `needsEnd`: a stream that stops before its end marker is an error (gzip);
// raw deflate has always been returned as far as it went.
bool InflateAll(const std::vector<uint8_t>& input, std::vector<uint8_t>& output,
                int windowBits, size_t expectedSize, bool needsEnd, std::string& error) {
    if (input.size() > std::numeric_limits<uInt>::max()) {
        error = "input too large";
        return false;
    }
    const size_t limit = static_cast<size_t>(VirtualFS::VirtualFS_GetMaxInMemoryBytes());
    const size_t plausible = std::max<size_t>(input.size() * 64, size_t(1) << 20);
    size_t start = expectedSize > 0 ? std::min(expectedSize, plausible) : input.size() * 4;
    start = std::max<size_t>(std::min(start, limit), 64);

    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, windowBits) != Z_OK) {
        error = "inflateInit2 failed";
        return false;
    }
    stream.next_in = const_cast<uint8_t*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    output.resize(start);

    size_t written = 0;
    int ret = Z_OK;
    for (;;) {
        if (written == output.size()) {
            if (output.size() >= limit) {
                inflateEnd(&stream);
                output.clear();
                error = "decompressed data exceeds the in-memory limit";
                return false;
            }
            output.resize(output.size() > limit / 2 ? limit : output.size() * 2);
        }
        const uInt offered = static_cast<uInt>(
                std::min<size_t>(output.size() - written, size_t(1) << 30));
        stream.next_out = output.data() + written;
        stream.avail_out = offered;
        ret = inflate(&stream, Z_NO_FLUSH);
        written += offered - stream.avail_out;
        if (ret == Z_STREAM_END) break;
        // Z_BUF_ERROR: no progress was possible - the output is full (grown
        // above) or the input ran out before the end marker.
        if (ret == Z_BUF_ERROR && stream.avail_out == 0) continue;
        if (ret == Z_OK && (stream.avail_in > 0 || stream.avail_out == 0)) continue;
        break;
    }
    inflateEnd(&stream);

    const bool truncated = ret == Z_OK || ret == Z_BUF_ERROR;
    if (ret != Z_STREAM_END && !(truncated && !needsEnd)) {
        output.clear();
        error = "inflate failed: " + std::to_string(ret);
        return false;
    }
    output.resize(written);
    return true;
}

}  // namespace
#endif

bool UltraCanvasVirtualFSBridge::DeflateDecompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    size_t expectedSize) {
    
#ifdef VIRTUALFS_HAS_ZLIB
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    // Raw DEFLATE (negative windowBits = no header)
    std::string error;
    if (!InflateAll(input, output, -15, expectedSize, false, error)) {
        SetError(error);
        return false;
    }
    return true;
#else
    SetError("zlib not available");
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::GzipCompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    int level) {
    
#ifdef VIRTUALFS_HAS_ZLIB
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    
    // GZIP format (windowBits + 16)
    if (deflateInit2(&stream, level, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        SetError("deflateInit2 (gzip) failed");
        return false;
    }
    
    stream.next_in = const_cast<uint8_t*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    
    output.resize(deflateBound(&stream, static_cast<uLong>(input.size())));
    stream.next_out = output.data();
    stream.avail_out = static_cast<uInt>(output.size());
    
    int ret = deflate(&stream, Z_FINISH);
    deflateEnd(&stream);
    
    if (ret != Z_STREAM_END) {
        SetError("deflate (gzip) failed");
        return false;
    }
    
    output.resize(stream.total_out);
    return true;
#else
    SetError("zlib not available");
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::GzipDecompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output) {
    
#ifdef VIRTUALFS_HAS_ZLIB
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    // GZIP format (windowBits + 16)
    std::string error;
    if (!InflateAll(input, output, 15 + 16, 0, true, error)) {
        SetError("gzip: " + error);
        return false;
    }
    return true;
#else
    SetError("zlib not available");
    return false;
#endif
}

// ============================================================================
// ZSTANDARD IMPLEMENTATION
// ============================================================================

bool UltraCanvasVirtualFSBridge::ZstdCompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    int level) {
    
#ifdef VIRTUALFS_HAS_ZSTD
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    // Clamp level to valid range (1-22)
    level = std::max(1, std::min(22, level));
    
    size_t compressBound = ZSTD_compressBound(input.size());
    output.resize(compressBound);
    
    size_t compressedSize = ZSTD_compress(
        output.data(), output.size(),
        input.data(), input.size(),
        level);
    
    if (ZSTD_isError(compressedSize)) {
        SetError("ZSTD compress failed: " + std::string(ZSTD_getErrorName(compressedSize)));
        return false;
    }
    
    output.resize(compressedSize);
    return true;
#else
    SetError("Zstandard not available");
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::ZstdDecompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output) {
    
#ifdef VIRTUALFS_HAS_ZSTD
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    // VirtualFS's own decompressor: it streams, so a frame that does not
    // record its size unpacks too, and the size a frame does record is not
    // allocated on its word.
    const VirtualFS::VirtualFSResult result = VirtualFS::VirtualFS_DecompressBuffer(
            input.data(), input.size(), output, VirtualFS::VirtualFSCompressionMethod::Zstd);
    if (result != VirtualFS::VirtualFSResult::Ok) {
        output.clear();
        SetError("ZSTD decompress failed: " + VirtualFS::VirtualFS_GetErrorMessage(result));
        return false;
    }
    return true;
#else
    SetError("Zstandard not available");
    return false;
#endif
}

// ============================================================================
// LZ4 IMPLEMENTATION
// ============================================================================

bool UltraCanvasVirtualFSBridge::LZ4Compress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    bool highCompression) {
    
#ifdef VIRTUALFS_HAS_LZ4
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    int maxCompressedSize = LZ4_compressBound(static_cast<int>(input.size()));
    output.resize(static_cast<size_t>(maxCompressedSize));
    
    int compressedSize;
    if (highCompression) {
        compressedSize = LZ4_compress_HC(
            reinterpret_cast<const char*>(input.data()),
            reinterpret_cast<char*>(output.data()),
            static_cast<int>(input.size()),
            maxCompressedSize,
            LZ4HC_CLEVEL_DEFAULT);
    } else {
        compressedSize = LZ4_compress_default(
            reinterpret_cast<const char*>(input.data()),
            reinterpret_cast<char*>(output.data()),
            static_cast<int>(input.size()),
            maxCompressedSize);
    }
    
    if (compressedSize <= 0) {
        SetError("LZ4 compression failed");
        return false;
    }
    
    output.resize(static_cast<size_t>(compressedSize));
    return true;
#else
    SetError("LZ4 not available");
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::LZ4Decompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    size_t expectedSize) {
    
#ifdef VIRTUALFS_HAS_LZ4
    if (input.empty()) {
        output.clear();
        return true;
    }
    
    if (expectedSize == 0) {
        SetError("LZ4 decompression requires expected size");
        return false;
    }
    // The block API counts in int, and the buffer is allocated whole.
    if (input.size() > static_cast<size_t>(std::numeric_limits<int>::max()) ||
        expectedSize > static_cast<size_t>(std::numeric_limits<int>::max()) ||
        expectedSize > VirtualFS::VirtualFS_GetMaxInMemoryBytes()) {
        SetError("LZ4 decompression: size out of range");
        return false;
    }
    
    output.resize(expectedSize);
    
    int decompressedSize = LZ4_decompress_safe(
        reinterpret_cast<const char*>(input.data()),
        reinterpret_cast<char*>(output.data()),
        static_cast<int>(input.size()),
        static_cast<int>(expectedSize));
    
    if (decompressedSize < 0) {
        SetError("LZ4 decompression failed");
        return false;
    }
    
    output.resize(static_cast<size_t>(decompressedSize));
    return true;
#else
    SetError("LZ4 not available");
    return false;
#endif
}

// ============================================================================
// ARCHIVE OPERATIONS
// ============================================================================

// ============================================================================
// LZX IMPLEMENTATION (Microsoft formats)
// ============================================================================

bool UltraCanvasVirtualFSBridge::LZXDecompress(
    const std::vector<uint8_t>& input,
    std::vector<uint8_t>& output,
    uint32_t windowSize,
    uint32_t resetInterval) {
    
    // A bare LZX stream has no reader here: libmspack decodes LZX only as
    // part of the containers it opens (its LZX decoder is not public API),
    // and libarchive only inside a CAB.
    (void)input; (void)output; (void)windowSize; (void)resetInterval;
    SetError("Direct LZX decompression is not available - use ReadFromCAB() / ReadFromCHM()");
    return false;
}

bool UltraCanvasVirtualFSBridge::ReadFromCAB(
    const std::string& cabPath,
    const std::string& entryName,
    std::vector<uint8_t>& output) {
    
    // CAB files are supported via libarchive (which handles LZX internally)
    return ReadFileFromArchive(cabPath, entryName, output);
}

bool UltraCanvasVirtualFSBridge::ReadFromCHM(
    const std::string& chmPath,
    const std::string& entryPath,
    std::vector<uint8_t>& output) {
    
#ifdef VIRTUALFS_HAS_LIBMSPACK
    output.clear();
    ChmSink sink;
    sink.limit = VirtualFS::VirtualFS_GetMaxInMemoryBytes();
    struct mspack_system io = ChmSystem();

    struct mschm_decompressor* chmd = mspack_create_chm_decompressor(&io);
    if (!chmd) {
        SetError("Failed to create CHM decompressor");
        return false;
    }

    struct mschmd_header* chm = chmd->open(chmd, chmPath.c_str());
    if (!chm) {
        SetError("Failed to open CHM file: " + chmPath);
        mspack_destroy_chm_decompressor(chmd);
        return false;
    }

    std::string failure = "File not found in CHM: " + entryPath;
    bool read = false;
    for (struct mschmd_file* file = chm->files; file; file = file->next) {
        if (entryPath != file->filename) continue;
        if (file->length < 0 || static_cast<uint64_t>(file->length) > sink.limit) {
            failure = "CHM entry is larger than may be held in memory: " + entryPath;
            break;
        }
        // The "file name" libmspack is to write the entry to is the sink
        // itself: ChmOpen knows it by its address and hands the bytes to its
        // vector, so nothing is unpacked to disk on the way.
        if (chmd->extract(chmd, file, reinterpret_cast<const char*>(&sink)) == MSPACK_ERR_OK &&
            !sink.refused) {
            output = std::move(sink.bytes);
            read = true;
        } else {
            failure = sink.refused
                    ? "CHM entry is larger than may be held in memory: " + entryPath
                    : "Failed to unpack CHM entry: " + entryPath;
        }
        break;
    }

    chmd->close(chmd, chm);
    mspack_destroy_chm_decompressor(chmd);
    if (!read) SetError(failure);
    return read;
#else
    SetError("CHM support requires libmspack library");
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::IsCABSupported() {
#ifdef VIRTUALFS_HAS_LIBARCHIVE
    return true;     // libarchive reads a cabinet, its LZX folders included
#else
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::IsCHMSupported() {
#ifdef VIRTUALFS_HAS_LIBMSPACK
    return true;
#else
    return false;
#endif
}

bool UltraCanvasVirtualFSBridge::IsLZXSupported() {
    // LZX is read inside the containers that hold it; a bare stream
    // (LZXDecompress) by no build.
    return IsCABSupported() || IsCHMSupported();
}

bool UltraCanvasVirtualFSBridge::ReadFileFromArchive(
    const std::string& archivePath,
    const std::string& entryPath,
    std::vector<uint8_t>& output) {
    
    if (!initialized && !Initialize()) {
        return false;
    }
    
    std::string virtualPath = archivePath + "/" + entryPath;
    auto result = VirtualFS::VirtualFS_ReadFile(virtualPath, output);
    
    if (result != VirtualFS::VirtualFSResult::Ok) {
        SetError(VirtualFS::VirtualFS_GetErrorMessage(result));
        return false;
    }
    
    return true;
}

bool UltraCanvasVirtualFSBridge::ReadVirtualFile(
    const std::string& virtualPath,
    std::vector<uint8_t>& output) {
    
    if (!initialized && !Initialize()) {
        return false;
    }
    
    auto result = VirtualFS::VirtualFS_ReadFile(virtualPath, output);
    
    if (result != VirtualFS::VirtualFSResult::Ok) {
        SetError(VirtualFS::VirtualFS_GetErrorMessage(result));
        return false;
    }
    
    return true;
}

bool UltraCanvasVirtualFSBridge::ListArchiveContents(
    const std::string& archivePath,
    std::vector<std::string>& entries) {
    
    if (!initialized && !Initialize()) {
        return false;
    }
    
    auto vfsEntries = VirtualFS::VirtualFS_ListDirectory(archivePath);
    
    entries.clear();
    entries.reserve(vfsEntries.size());
    
    for (const auto& entry : vfsEntries) {
        entries.push_back(entry.name);
    }
    
    return true;
}

bool UltraCanvasVirtualFSBridge::ExtractArchive(
    const std::string& archivePath,
    const std::string& destDirectory,
    UCVFSProgressCallback progressCallback,
    std::string* outError,
    UCVFSExistingFileCallback onExistingFile) {
    
    if (outError) outError->clear();
    if (!initialized && !Initialize()) {
        if (outError) *outError = GetLastError();
        return false;
    }
    
    VirtualFS::VirtualFSProgressCallback vfsCallback = nullptr;
    
    if (progressCallback) {
        vfsCallback = [&progressCallback](const VirtualFS::VirtualFSProgress& progress) -> bool {
            return progressCallback(
                progress.totalBytes,
                progress.grandTotalBytes,
                progress.currentFile);
        };
    }
    
    VirtualFS::VirtualFSExtractOptions options = VirtualFS::VirtualFSExtractOptions::Default();
    if (onExistingFile) {
        options.onExistingFile = [&onExistingFile](const VirtualFS::VirtualFSExistingFile& file,
                                                   std::string& writeAs) {
            UCVFSExistingFile existing;
            existing.entryPath = file.entryPath;
            existing.destPath = file.destPath;
            existing.entrySize = file.entrySize;
            existing.entryModifiedTime = file.entryModifiedTime;
            switch (onExistingFile(existing, writeAs)) {
                case UCVFSExistingFileAction::Skip:
                    return VirtualFS::VirtualFSExistingFileAction::Skip;
                case UCVFSExistingFileAction::WriteAs:
                    return VirtualFS::VirtualFSExistingFileAction::WriteAs;
                default:
                    return VirtualFS::VirtualFSExistingFileAction::Overwrite;
            }
        };
    }
    std::string detail;
    auto result = VirtualFS::VirtualFS_ExtractAll(
        archivePath, destDirectory, options, vfsCallback, &detail);
    
    if (result != VirtualFS::VirtualFSResult::Ok) {
        // The provider's own account (which entries were skipped, and why)
        // says more than the result code's generic text.
        if (detail.empty()) detail = VirtualFS::VirtualFS_GetErrorMessage(result);
        SetError(detail);
        if (outError) *outError = detail;
        return false;
    }
    
    return true;
}

bool UltraCanvasVirtualFSBridge::CreateArchive(
    const std::string& archivePath,
    const std::vector<std::string>& sourcePaths,
    const UCVFSCompressionOptions& options,
    UCVFSProgressCallback progressCallback) {
    
    if (!initialized && !Initialize()) {
        return false;
    }
    
    // Map our compression options to VirtualFS options
    VirtualFS::VirtualFSOpenOptions vfsOptions;
    vfsOptions.mode = VirtualFS::VirtualFSOpenMode::Create;
    
    switch (options.level) {
        case UCVFSCompressionLevel::Store:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Store;
            break;
        case UCVFSCompressionLevel::Fastest:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Fastest;
            break;
        case UCVFSCompressionLevel::Fast:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Fast;
            break;
        case UCVFSCompressionLevel::Normal:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Normal;
            break;
        case UCVFSCompressionLevel::Good:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Good;
            break;
        case UCVFSCompressionLevel::Best:
        case UCVFSCompressionLevel::Ultra:
            vfsOptions.compressionLevel = VirtualFS::VirtualFSCompressionLevel::Best;
            break;
    }
    
    const UCVFSArchiveWriteOptions& write = options.archive;
    if (write.method) {
        using M = VirtualFS::VirtualFSCompressionMethod;
        switch (*write.method) {
            case UCVFSCompressionType::Uncompressed: vfsOptions.compressionMethod = M::Store;   break;
            case UCVFSCompressionType::Deflate:
            case UCVFSCompressionType::GZIP:         vfsOptions.compressionMethod = M::Deflate; break;
            case UCVFSCompressionType::LZMA:         vfsOptions.compressionMethod = M::LZMA;    break;
            case UCVFSCompressionType::LZMA2:        vfsOptions.compressionMethod = M::LZMA2;   break;
            case UCVFSCompressionType::BZip2:        vfsOptions.compressionMethod = M::BZip2;   break;
            case UCVFSCompressionType::XZ:           vfsOptions.compressionMethod = M::XZ;      break;
            case UCVFSCompressionType::Zstd:         vfsOptions.compressionMethod = M::Zstd;    break;
            case UCVFSCompressionType::LZ4:          vfsOptions.compressionMethod = M::LZ4;     break;
            case UCVFSCompressionType::Brotli:       vfsOptions.compressionMethod = M::Brotli;  break;
            case UCVFSCompressionType::LZX:
            case UCVFSCompressionType::MSZip:
            case UCVFSCompressionType::Quantum:
                // Cabinet codecs: read through libmspack, written by nothing.
                SetError("No archive can be written with a cabinet (LZX / MS-ZIP / "
                         "Quantum) method");
                return false;
        }
    }
    VirtualFS::VirtualFSArchiveWriteOptions& vfsWrite = vfsOptions.archiveWrite;
    vfsWrite.filterLevel = write.filterLevel;
    vfsWrite.threads = write.threads;
    vfsWrite.zstdLongWindowLog = write.zstdLongWindowLog;
    switch (write.tarFormat) {
        case UCVFSTarFormat::Pax:   vfsWrite.tarFormat = VirtualFS::VirtualFSTarFormat::Pax;   break;
        case UCVFSTarFormat::Gnu:   vfsWrite.tarFormat = VirtualFS::VirtualFSTarFormat::Gnu;   break;
        case UCVFSTarFormat::Ustar: vfsWrite.tarFormat = VirtualFS::VirtualFSTarFormat::Ustar; break;
    }
    vfsWrite.keepTimestamps = write.keepTimestamps;
    vfsWrite.keepPermissions = write.keepPermissions;
    vfsWrite.keepOwner = write.keepOwner;
    vfsWrite.storeSymlinks = write.storeSymlinks;
    vfsWrite.excludePatterns = write.excludePatterns;

    VirtualFS::VirtualFSProgressCallback vfsCallback = nullptr;
    if (progressCallback) {
        vfsCallback = [&progressCallback](const VirtualFS::VirtualFSProgress& progress) -> bool {
            return progressCallback(
                progress.totalBytes,
                progress.grandTotalBytes,
                progress.currentFile);
        };
    }
    
    auto result = VirtualFS::VirtualFS_CreateArchive(
        archivePath, sourcePaths, vfsOptions, vfsCallback);
    
    if (result != VirtualFS::VirtualFSResult::Ok) {
        SetError(VirtualFS::VirtualFS_GetErrorMessage(result));
        return false;
    }
    
    return true;
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

bool UltraCanvasVirtualFSBridge::IsArchiveFormat(const std::string& path) {
    if (!initialized && !Initialize()) {
        return false;
    }
    
    return VirtualFS::VirtualFS_IsArchive(path);
}

UCVFSCompressionType UltraCanvasVirtualFSBridge::DetectCompressionFormat(
    const std::vector<uint8_t>& data) {
    
    if (data.size() < 4) {
        return UCVFSCompressionType::Uncompressed;
    }
    
    // GZIP: 1F 8B
    if (data[0] == 0x1F && data[1] == 0x8B) {
        return UCVFSCompressionType::GZIP;
    }
    
    // Zstandard: 28 B5 2F FD
    if (data.size() >= 4 &&
        data[0] == 0x28 && data[1] == 0xB5 &&
        data[2] == 0x2F && data[3] == 0xFD) {
        return UCVFSCompressionType::Zstd;
    }
    
    // LZ4: 04 22 4D 18
    if (data.size() >= 4 &&
        data[0] == 0x04 && data[1] == 0x22 &&
        data[2] == 0x4D && data[3] == 0x18) {
        return UCVFSCompressionType::LZ4;
    }
    
    // XZ: FD 37 7A 58 5A 00
    if (data.size() >= 6 &&
        data[0] == 0xFD && data[1] == 0x37 && data[2] == 0x7A &&
        data[3] == 0x58 && data[4] == 0x5A && data[5] == 0x00) {
        return UCVFSCompressionType::XZ;
    }
    
    // BZIP2: BZ
    if (data[0] == 0x42 && data[1] == 0x5A) {
        return UCVFSCompressionType::BZip2;
    }
    
    // Raw DEFLATE is harder to detect - no magic number
    // Would need to try decompressing
    
    return UCVFSCompressionType::Uncompressed;
}

float UltraCanvasVirtualFSBridge::GetCompressionRatio(
    size_t originalSize, size_t compressedSize) {
    
    if (originalSize == 0) return 0.0f;
    return 100.0f * (1.0f - static_cast<float>(compressedSize) / 
                            static_cast<float>(originalSize));
}

UCVFSCompressionType UltraCanvasVirtualFSBridge::GetRecommendedCompression(
    size_t dataSize, bool prioritizeSpeed) {
    
    if (prioritizeSpeed) {
        // LZ4 for maximum speed
        return UCVFSCompressionType::LZ4;
    }
    
    if (dataSize < 1024) {
        // Small data: Deflate is good enough
        return UCVFSCompressionType::Deflate;
    }
    
    // Default: Zstandard (best balance)
    return UCVFSCompressionType::Zstd;
}

std::vector<std::string> UltraCanvasVirtualFSBridge::GetSupportedAlgorithms() {
    std::vector<std::string> algorithms;
    
    algorithms.push_back("None");
    
#ifdef VIRTUALFS_HAS_ZLIB
    algorithms.push_back("Deflate");
    algorithms.push_back("GZIP");
#endif

#ifdef VIRTUALFS_HAS_ZSTD
    algorithms.push_back("Zstandard");
#endif

#ifdef VIRTUALFS_HAS_LZ4
    algorithms.push_back("LZ4");
#endif
    
    return algorithms;
}

std::string UltraCanvasVirtualFSBridge::CompressionTypeToString(UCVFSCompressionType type) {
    switch (type) {
        case UCVFSCompressionType::Uncompressed: return "None";
        case UCVFSCompressionType::Deflate: return "Deflate";
        case UCVFSCompressionType::GZIP: return "GZIP";
        case UCVFSCompressionType::LZMA: return "LZMA";
        case UCVFSCompressionType::LZMA2: return "LZMA2";
        case UCVFSCompressionType::BZip2: return "BZip2";
        case UCVFSCompressionType::XZ: return "XZ";
        case UCVFSCompressionType::Zstd: return "Zstandard";
        case UCVFSCompressionType::LZ4: return "LZ4";
        case UCVFSCompressionType::Brotli: return "Brotli";
        case UCVFSCompressionType::LZX: return "LZX";
        case UCVFSCompressionType::MSZip: return "MS-ZIP";
        case UCVFSCompressionType::Quantum: return "Quantum";
        default: return "Unknown";
    }
}

std::string UltraCanvasVirtualFSBridge::GetLastError() {
    return lastError;
}

void UltraCanvasVirtualFSBridge::SetError(const std::string& error) {
    lastError = error;
}

} // namespace UltraCanvas
