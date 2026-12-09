// core/UltraCanvasZipPackage.cpp
// Implementation of the reusable ZIP package reader/writer.
// Reading wraps miniz's mz_zip_reader. Writing emits the ZIP structures
// directly (using miniz only for deflate + crc32): unlike miniz's own
// writer, local file headers carry the real sizes and NO data-descriptor
// flag — the ODF package readers in LibreOffice/OpenOffice reject archives
// whose "mimetype" entry uses a data descriptor (general-purpose bit 3).
// Both ends open their file through OpenFileUtf8, never miniz's own fopen.
// Version: 1.4.2 - OpenFromMemory reads through a callback of its own: miniz's adds an
//                  offset from a damaged directory to the buffer unchecked (found by
//                  ZipPackageFuzzer in CI)
// Version: 1.4.1 - ReadEntry refuses an entry that claims more than its compressed bytes can hold
// Version: 1.4.0 - ReadEntry checks an entry's declared size against the in-memory limit
//                  (SetMaxEntrySize) before miniz allocates it (found by ODGReaderFuzzer)
// Version: 1.3.0 - UCZipInflateRaw
// Version: 1.2.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasZipPackage.h"

#include "miniz.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include "UltraCanvasPathUtf8.h"

namespace UltraCanvas {

// ===== READER =====

struct UCZipPackageReader::Impl {
    mz_zip_archive zip{};
    // Ours: miniz reads through a FILE* it is handed but never closes it.
    std::FILE* file = nullptr;
    // OpenFromMemory's bytes: miniz reads them in place, so they live here.
    std::vector<uint8_t> memory;
    bool open = false;
};

namespace {

// miniz's read callback over OpenFromMemory's bytes. Its own
// (mz_zip_reader_init_mem) adds the offset to the buffer before it looks
// whether the offset lies inside - undefined for the offset a damaged
// directory names, though it then copies nothing.
size_t ReadPackageMemory(void* opaque, mz_uint64 offset, void* buffer, size_t count) {
    const auto* memory = static_cast<const std::vector<uint8_t>*>(opaque);
    if (offset >= memory->size()) return 0;
    const size_t n = static_cast<size_t>(
            std::min<mz_uint64>(memory->size() - offset, count));
    std::memcpy(buffer, memory->data() + static_cast<size_t>(offset), n);
    return n;
}

}  // namespace

UCZipPackageReader::UCZipPackageReader() : impl_(std::make_unique<Impl>()) {}

UCZipPackageReader::~UCZipPackageReader() {
    Close();
}

bool UCZipPackageReader::Open(const std::string& filePath) {
    Close();
    lastError_.clear();
    std::memset(&impl_->zip, 0, sizeof(impl_->zip));
    // OpenFileUtf8 rather than mz_zip_reader_init_file. miniz turns a UTF-8
    // name into UTF-16 only under MSVC and 64-bit MinGW - any other Windows
    // toolchain hands it to the ANSI fopen, which misses a name outside the
    // code page - and where it does convert, it opens with _wfopen_s, which
    // denies other programs write access for as long as the archive is open
    // (a CorelDRAW save failing while the file display reads the drawing's
    // thumbnail). _wfopen shares the file like every other open here.
    std::FILE* f = OpenFileUtf8(filePath, "rb");
    if (!f) {
        lastError_ = "Cannot open file: " + filePath;
        return false;
    }
    // Size 0: miniz measures the file itself.
    if (!mz_zip_reader_init_cfile(&impl_->zip, f, 0, 0)) {
        std::fclose(f);
        lastError_ = "Not a valid ZIP archive: " + filePath;
        return false;
    }
    impl_->file = f;
    impl_->open = true;
    return true;
}

bool UCZipPackageReader::OpenFromMemory(std::vector<uint8_t> data) {
    Close();
    lastError_.clear();
    std::memset(&impl_->zip, 0, sizeof(impl_->zip));
    impl_->memory = std::move(data);
    impl_->zip.m_pRead = ReadPackageMemory;
    impl_->zip.m_pIO_opaque = &impl_->memory;
    if (impl_->memory.empty() ||
        !mz_zip_reader_init(&impl_->zip, impl_->memory.size(), 0)) {
        impl_->memory.clear();
        lastError_ = "Not a valid ZIP archive";
        return false;
    }
    impl_->open = true;
    return true;
}

void UCZipPackageReader::Close() {
    if (!impl_) return;
    if (impl_->open) {
        mz_zip_reader_end(&impl_->zip);
        impl_->open = false;
    }
    if (impl_->file) {
        std::fclose(impl_->file);
        impl_->file = nullptr;
    }
    impl_->memory.clear();
    impl_->memory.shrink_to_fit();
}

bool UCZipPackageReader::IsOpen() const {
    return impl_ && impl_->open;
}

bool UCZipPackageReader::HasEntry(const std::string& entryName) const {
    if (!IsOpen()) return false;
    return mz_zip_reader_locate_file(&impl_->zip, entryName.c_str(), nullptr, 0) >= 0;
}

namespace {
    constexpr size_t kDefaultMaxEntrySize = size_t(1) << 31;
    std::atomic<size_t> maxEntrySize{kDefaultMaxEntrySize};
}

void UCZipPackageReader::SetMaxEntrySize(size_t bytes) {
    maxEntrySize.store(bytes ? bytes : kDefaultMaxEntrySize, std::memory_order_relaxed);
}

size_t UCZipPackageReader::GetMaxEntrySize() {
    return maxEntrySize.load(std::memory_order_relaxed);
}

bool UCZipPackageReader::ReadEntry(const std::string& entryName, std::vector<uint8_t>& out) const {
    out.clear();
    lastError_.clear();
    if (!IsOpen()) {
        lastError_ = "ZIP package is not open";
        return false;
    }
    int index = mz_zip_reader_locate_file(&impl_->zip, entryName.c_str(), nullptr, 0);
    if (index < 0) {
        lastError_ = "Entry not found in ZIP package: " + entryName;
        return false;
    }
    // miniz allocates the size the entry's header claims before inflating
    // a byte of it: check that claim against the limit first.
    mz_zip_archive_file_stat stat;
    if (!mz_zip_reader_file_stat(&impl_->zip, static_cast<mz_uint>(index), &stat)) {
        lastError_ = "Failed to read ZIP entry header (corrupt archive?): " + entryName;
        return false;
    }
    if (stat.m_uncomp_size > GetMaxEntrySize()) {
        lastError_ = "ZIP entry larger than the in-memory limit (" +
                     std::to_string(GetMaxEntrySize() >> 20) + " MiB): " + entryName;
        return false;
    }
    // Under the limit the claim can still be a lie that costs gigabytes:
    // deflate makes at most 1032 bytes of one, and an entry's compressed
    // bytes are part of the archive, so there are no more of them than the
    // archive is long.
    const mz_uint64 kMaxDeflateRatio = 1032;
    if (stat.m_comp_size > impl_->zip.m_archive_size ||
        stat.m_uncomp_size / kMaxDeflateRatio > stat.m_comp_size) {
        lastError_ = "ZIP entry claims more data than it can hold (corrupt archive?): " + entryName;
        return false;
    }
    size_t size = 0;
    void* data = mz_zip_reader_extract_to_heap(&impl_->zip, static_cast<mz_uint>(index), &size, 0);
    if (!data) {
        lastError_ = "Failed to extract ZIP entry (corrupt archive?): " + entryName;
        return false;
    }
    out.assign(static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + size);
    mz_free(data);
    return true;
}

bool UCZipPackageReader::ReadEntry(const std::string& entryName, std::string& out) const {
    std::vector<uint8_t> bytes;
    if (!ReadEntry(entryName, bytes)) {
        out.clear();
        return false;
    }
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

std::vector<std::string> UCZipPackageReader::EntryNames() const {
    std::vector<std::string> names;
    if (!IsOpen()) return names;
    mz_uint count = mz_zip_reader_get_num_files(&impl_->zip);
    names.reserve(count);
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat st;
        if (mz_zip_reader_file_stat(&impl_->zip, i, &st)) {
            names.emplace_back(st.m_filename);
        }
    }
    return names;
}

// ===== WRITER =====

namespace {

// General-purpose flag: only the UTF-8 filename bit. Bit 3 (data descriptor)
// must stay clear for ODF compatibility.
constexpr uint16_t kGpFlagUtf8 = 0x0800;
constexpr uint16_t kVersionNeeded = 20;

struct ZipEntryRecord {
    std::string name;
    uint32_t crc32 = 0;
    uint32_t compressedSize = 0;
    uint32_t uncompressedSize = 0;
    uint16_t method = 0;            // 0 = stored, 8 = deflate
    uint16_t dosTime = 0;
    uint16_t dosDate = 0;
    uint32_t localHeaderOffset = 0;
};

void PutLE16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void PutLE32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

void CurrentDosDateTime(uint16_t& dosTime, uint16_t& dosDate) {
    std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    dosTime = static_cast<uint16_t>((local.tm_hour << 11) | (local.tm_min << 5)
                                    | (local.tm_sec >> 1));
    int year = local.tm_year + 1900;
    if (year < 1980) year = 1980;
    dosDate = static_cast<uint16_t>(((year - 1980) << 9) | ((local.tm_mon + 1) << 5)
                                    | local.tm_mday);
}

} // namespace

struct UCZipPackageWriter::Impl {
    std::FILE* file = nullptr;
    // OpenInMemory: the archive is built here instead of in a file.
    bool toMemory = false;
    std::vector<uint8_t> memory;
    std::vector<ZipEntryRecord> entries;
    uint64_t offset = 0;
    bool finalized = false;

    bool IsOpen() const { return file || toMemory; }

    bool WriteBytes(const void* data, size_t size, std::string& lastError) {
        if (size == 0) return true;
        if (toMemory) {
            const auto* bytes = static_cast<const uint8_t*>(data);
            memory.insert(memory.end(), bytes, bytes + size);
        } else if (std::fwrite(data, 1, size, file) != size) {
            lastError = "Write failed (disk full?)";
            return false;
        }
        offset += size;
        return true;
    }

    void CloseFile() {
        if (file) {
            std::fclose(file);
            file = nullptr;
        }
    }
};

UCZipPackageWriter::UCZipPackageWriter() : impl_(std::make_unique<Impl>()) {}

UCZipPackageWriter::~UCZipPackageWriter() {
    if (impl_) impl_->CloseFile();
}

bool UCZipPackageWriter::OpenInMemory() {
    lastError_.clear();
    impl_->CloseFile();
    impl_->entries.clear();
    impl_->offset = 0;
    impl_->finalized = false;
    impl_->memory.clear();
    impl_->toMemory = true;
    return true;
}

std::vector<uint8_t> UCZipPackageWriter::TakeBytes() {
    if (!impl_->toMemory || !impl_->finalized) return {};
    impl_->toMemory = false;
    return std::move(impl_->memory);
}

bool UCZipPackageWriter::Open(const std::string& filePath) {
    lastError_.clear();
    impl_->CloseFile();
    impl_->entries.clear();
    impl_->offset = 0;
    impl_->finalized = false;
    impl_->toMemory = false;
    impl_->memory.clear();
    impl_->file = UltraCanvas::OpenFileUtf8(filePath, "wb");
    if (!impl_->file) {
        lastError_ = "Cannot create file: " + filePath;
        return false;
    }
    return true;
}

bool UCZipPackageWriter::AddEntry(const std::string& entryName, const void* data, size_t size,
                                  bool compress) {
    lastError_.clear();
    if (!impl_->IsOpen() || impl_->finalized) {
        lastError_ = "ZIP package is not open for writing";
        return false;
    }
    if (size > 0xFFFFFFFFull || impl_->offset > 0xFFFFFFFFull) {
        lastError_ = "ZIP entry too large (>4GB is not supported): " + entryName;
        return false;
    }

    ZipEntryRecord entry;
    entry.name = entryName;
    entry.uncompressedSize = static_cast<uint32_t>(size);
    entry.crc32 = static_cast<uint32_t>(
        mz_crc32(MZ_CRC32_INIT, static_cast<const unsigned char*>(data), size));
    entry.localHeaderOffset = static_cast<uint32_t>(impl_->offset);
    CurrentDosDateTime(entry.dosTime, entry.dosDate);

    // Raw deflate (window -15, no zlib header). Falls back to stored when
    // compression does not help.
    void* compressed = nullptr;
    size_t compressedSize = 0;
    if (compress && size > 0) {
        mz_uint flags = tdefl_create_comp_flags_from_zip_params(
            MZ_DEFAULT_LEVEL, -MZ_DEFAULT_WINDOW_BITS, MZ_DEFAULT_STRATEGY);
        compressed = tdefl_compress_mem_to_heap(data, size, &compressedSize, flags);
        if (compressed && compressedSize < size) {
            entry.method = 8;
            entry.compressedSize = static_cast<uint32_t>(compressedSize);
        } else {
            mz_free(compressed);
            compressed = nullptr;
        }
    }
    if (!compressed) {
        entry.method = 0;
        entry.compressedSize = entry.uncompressedSize;
    }

    // Local file header with the real sizes — no data descriptor.
    std::vector<uint8_t> header;
    header.reserve(30 + entry.name.size());
    PutLE32(header, 0x04034b50);
    PutLE16(header, kVersionNeeded);
    PutLE16(header, kGpFlagUtf8);
    PutLE16(header, entry.method);
    PutLE16(header, entry.dosTime);
    PutLE16(header, entry.dosDate);
    PutLE32(header, entry.crc32);
    PutLE32(header, entry.compressedSize);
    PutLE32(header, entry.uncompressedSize);
    PutLE16(header, static_cast<uint16_t>(entry.name.size()));
    PutLE16(header, 0);   // extra field length
    header.insert(header.end(), entry.name.begin(), entry.name.end());

    bool ok = impl_->WriteBytes(header.data(), header.size(), lastError_)
              && impl_->WriteBytes(compressed ? compressed : data,
                                   entry.compressedSize, lastError_);
    mz_free(compressed);
    if (!ok) {
        if (lastError_.empty()) lastError_ = "Failed to write ZIP entry: " + entryName;
        return false;
    }
    impl_->entries.push_back(std::move(entry));
    return true;
}

bool UCZipPackageWriter::AddEntry(const std::string& entryName, const std::string& data,
                                  bool compress) {
    return AddEntry(entryName, data.data(), data.size(), compress);
}

bool UCZipPackageWriter::Finalize() {
    lastError_.clear();
    if (!impl_->IsOpen() || impl_->finalized) {
        lastError_ = "ZIP package is not open for writing";
        return false;
    }

    uint64_t centralDirStart = impl_->offset;
    std::vector<uint8_t> central;
    for (const auto& entry : impl_->entries) {
        PutLE32(central, 0x02014b50);
        PutLE16(central, kVersionNeeded);    // version made by
        PutLE16(central, kVersionNeeded);    // version needed
        PutLE16(central, kGpFlagUtf8);
        PutLE16(central, entry.method);
        PutLE16(central, entry.dosTime);
        PutLE16(central, entry.dosDate);
        PutLE32(central, entry.crc32);
        PutLE32(central, entry.compressedSize);
        PutLE32(central, entry.uncompressedSize);
        PutLE16(central, static_cast<uint16_t>(entry.name.size()));
        PutLE16(central, 0);   // extra length
        PutLE16(central, 0);   // comment length
        PutLE16(central, 0);   // disk number
        PutLE16(central, 0);   // internal attributes
        PutLE32(central, 0);   // external attributes
        PutLE32(central, entry.localHeaderOffset);
        central.insert(central.end(), entry.name.begin(), entry.name.end());
    }

    // End of central directory.
    uint32_t centralDirSize = static_cast<uint32_t>(central.size());
    PutLE32(central, 0x06054b50);
    PutLE16(central, 0);   // disk number
    PutLE16(central, 0);   // central dir start disk
    PutLE16(central, static_cast<uint16_t>(impl_->entries.size()));
    PutLE16(central, static_cast<uint16_t>(impl_->entries.size()));
    PutLE32(central, centralDirSize);
    PutLE32(central, static_cast<uint32_t>(centralDirStart));
    PutLE16(central, 0);   // comment length

    bool ok = impl_->WriteBytes(central.data(), central.size(), lastError_);
    impl_->CloseFile();
    impl_->finalized = true;
    if (!ok && lastError_.empty()) {
        lastError_ = "Failed to finalize ZIP archive";
    }
    return ok;
}

bool UCZipInflateRaw(const uint8_t* data, size_t size, std::vector<uint8_t>& out, size_t limit) {
    out.clear();
    mz_stream stream{};
    if (mz_inflateInit2(&stream, -MZ_DEFAULT_WINDOW_BITS) != MZ_OK) return false;
    static const uint8_t kEmpty = 0;
    const uint8_t* in = size ? data : &kEmpty;
    size_t inLeft = size;
    constexpr size_t kChunk = 1u << 20;
    uint8_t buffer[65536];
    int status = MZ_OK;
    while (status != MZ_STREAM_END) {
        if (stream.avail_in == 0 && inLeft > 0) {
            stream.next_in = in;
            stream.avail_in = static_cast<unsigned int>(std::min(inLeft, kChunk));
            in += stream.avail_in;
            inLeft -= stream.avail_in;
        }
        stream.next_out = buffer;
        stream.avail_out = sizeof(buffer);
        status = mz_inflate(&stream, MZ_NO_FLUSH);
        if (status != MZ_OK && status != MZ_STREAM_END) {
            mz_inflateEnd(&stream);
            out.clear();
            return false;
        }
        const size_t produced = sizeof(buffer) - stream.avail_out;
        if (out.size() + produced > limit) {
            mz_inflateEnd(&stream);
            out.clear();
            return false;
        }
        out.insert(out.end(), buffer, buffer + produced);
        if (status == MZ_OK && produced == 0 && stream.avail_in == 0 && inLeft == 0) {
            mz_inflateEnd(&stream);   // the data ended before the stream did
            out.clear();
            return false;
        }
    }
    mz_inflateEnd(&stream);
    return true;
}

} // namespace UltraCanvas
