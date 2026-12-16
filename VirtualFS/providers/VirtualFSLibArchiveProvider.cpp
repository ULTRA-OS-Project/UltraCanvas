// VirtualFS/providers/VirtualFSLibArchiveProvider.cpp
// libarchive-based provider implementation
// Version: 1.9.3 - an entry whose data cannot be passed over (archive_read_data_skip fails)
//                  ends the walk everywhere, as one whose data does not read already did:
//                  the listing keeps what it has and GetLastError says it ends early, ReadFile / ExtractFile / ExtractAll and
//                  the rewrite of an archive answer ReadError
// Version: 1.9.2 - Test answers ArchiveCorrupt for an entry whose data does not read
//                  (it answered Ok), and ExtractAll ReadError; both stop there instead of
//                  asking libarchive for the next entry, which crashed in its CAB reader
//                  (found by ArchiveReaderFuzzer in CI)
// Version: 1.9.1 - a failure libarchive has no message for, and a date the
//                  calendar cannot hold, no longer dereference null; ExtractAll /
//                  ExtractFile no longer leak libarchive's owner-name caches when
//                  an extraction fails; ExtractAll skips a hard link that could not
//                  be made instead of ending the extraction on it
// Version: 1.9.0 - ReadFile reads an entry in pieces up to the in-memory limit
//                  (TooLarge past it), not into the size its header claims - which
//                  was -1 for a format that records none - in one call
// Version: 1.8.0 - ExtractAll asks VirtualFSExtractOptions::onExistingFile about each regular file
//                  that exists already: write over it, skip the entry, or write it under another name
// Version: 1.7.0 - an extracted file keeps its dates: ExtractFile writes through
//                  libarchive's disk writer (it wrote the bytes only, dated now),
//                  ExtractAll follows preserveTimestamps, and a ZIP's or 7z's
//                  creation date is restored (CreationDateFromFormat) and, when
//                  packing, stored
// Version: 1.6.0 - VirtualFSOpenOptions::compressionMethod sets the method of a
//                  ZIP / 7-Zip (NotSupported when libarchive cannot write it, or
//                  when it contradicts a TAR's extension); followSymlinks makes
//                  reads, listings and lookups follow links inside the archive
//                  (ResolveLinks)
// Version: 1.5.0 - creating an archive follows VirtualFSOpenOptions::compressionLevel,
//                  which was ignored: ZIP / 7-Zip get it as their 0-9 level
//                  (Store: stored), a stream compressor on its own scale;
//                  Normal keeps every library's default
// Version: 1.4.0 - creating an archive follows VirtualFSOpenOptions::archiveWrite
//                  (ApplyArchiveWriteOptions, WriteDiskEntry): compressor level,
//                  threads and zstd long mode, the TAR header format, each
//                  file's own time / permissions / owner, symbolic links stored
//                  as links, exclusions; files are streamed instead of read whole
// Version: 1.3.1
// Last Modified: 2026-12-12
// Author: ULTRA OS Framework

#include "VirtualFSLibArchiveProvider.h"
// Relative, so every target that compiles this file finds it (the tests
// build VirtualFS sources into their own executables).
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "VirtualFSManager.h"
#include "VirtualFSCompression.h"   // VirtualFS_GetMaxDecompressedSize

using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

#ifdef VIRTUALFS_HAS_LIBARCHIVE

#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sstream>
#include <thread>

#if !defined(_WIN32)
#include <langinfo.h>
#include <locale.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif
#endif

#ifdef VIRTUALFS_HAS_MINIZ
#include "miniz.h"
#endif

namespace VirtualFS {

// ============================================================================
// ENTRY NAME ENCODING
// ============================================================================
// Everything above this provider expects UTF-8 names. libarchive does not
// guarantee them:
//   * a ZIP entry without the "language encoding" flag (general-purpose bit
//     11) is named in the DOS code page of the machine that made it - IBM437
//     by the specification, and what Windows Explorer, WinZip and older 7-Zip
//     write for "Namensänderung" (ä = 0x84). On POSIX libarchive passes those
//     bytes on as they are, so the listing drew "Namens\uFFFDnderung" and
//     ExtractAll created a folder whose name was not UTF-8 at all;
//   * converting a name to UTF-8 goes through the C library's LC_CTYPE, so in
//     the "C" locale every non-ASCII name - Thai, Russian, Chinese, flagged
//     UTF-8 or not - came back empty, and archive_read_next_header answered
//     ARCHIVE_WARN, which ended every listing loop below early.
// EntryPathUtf8 is the one place a name is read, Utf8LocaleScope pins LC_CTYPE
// to UTF-8 for this thread while libarchive runs, and NextHeader treats a
// warning as the entry it is.
// (UltraCanvasTextUtils has the same code page tables for file names already
// on disk; VirtualFS is a standalone module and cannot link it.)
namespace {

// Length of the well-formed UTF-8 sequence at s[i], or 0.
size_t Utf8SequenceAt(const char* s, size_t n, size_t i) {
    const auto byte = [s](size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char lead = byte(i);
    if (lead < 0x80) return 1;
    size_t len = 0;
    if (lead >= 0xC2 && lead <= 0xDF)      len = 2;
    else if (lead >= 0xE0 && lead <= 0xEF) len = 3;
    else if (lead >= 0xF0 && lead <= 0xF4) len = 4;
    else return 0;
    if (i + len > n) return 0;
    for (size_t k = 1; k < len; ++k) {
        if ((byte(i + k) & 0xC0) != 0x80) return 0;
    }
    const unsigned char second = byte(i + 1);
    if (lead == 0xE0 && second < 0xA0) return 0;
    if (lead == 0xED && second > 0x9F) return 0;
    if (lead == 0xF0 && second < 0x90) return 0;
    if (lead == 0xF4 && second > 0x8F) return 0;
    return len;
}

bool IsWellFormedUtf8(const char* s) {
    const size_t n = std::strlen(s);
    for (size_t i = 0; i < n;) {
        const size_t len = Utf8SequenceAt(s, n, i);
        if (len == 0) return false;
        i += len;
    }
    return true;
}

// IBM437, bytes 0x80..0xFF.
const uint16_t kCp437High[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
    0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
    0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
    0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,
    0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

// Windows-1252, bytes 0x80..0x9F (0xA0..0xFF are ISO-8859-1 = Unicode).
const uint16_t kCp1252C1[32] = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

// A name that is not UTF-8, read in the code page its format implies: IBM437
// for ZIP (the specification's default), Windows-1252 for everything else
// (tar and cpio carry raw bytes, and Latin-1 is what non-UTF-8 ones are).
// Valid UTF-8 runs inside it are kept as they are.
std::string LegacyNameToUtf8(const char* raw, bool zip) {
    const size_t n = std::strlen(raw);
    std::string out;
    out.reserve(n + n / 2);
    for (size_t i = 0; i < n;) {
        const size_t len = Utf8SequenceAt(raw, n, i);
        if (len > 0) {
            out.append(raw + i, len);
            i += len;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(raw[i++]);
        const uint32_t cp = zip ? kCp437High[c - 0x80]
                          : (c < 0xA0 ? kCp1252C1[c - 0x80] : c);
        if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

// A name libarchive offers in two forms, as UTF-8.
std::string NameUtf8(struct archive* a, const char* utf8, const char* raw) {
    // libarchive's own conversion knows the entry's declared charset (the
    // ZIP UTF-8 flag, pax hdrcharset, the OEM code page on Windows).
    if (utf8 && IsWellFormedUtf8(utf8)) return utf8;
    if (!raw) return utf8 ? utf8 : "";
    // Unflagged names that already are UTF-8 (Info-ZIP on Linux, macOS
    // Archive Utility) are kept: decoding them again would be mojibake.
    if (IsWellFormedUtf8(raw)) return raw;
    const bool zip = (archive_format(a) & ARCHIVE_FORMAT_BASE_MASK) == ARCHIVE_FORMAT_ZIP;
    return LegacyNameToUtf8(raw, zip);
}

// The UTF-8 path of the entry archive_read_next_header just returned.
std::string EntryPathUtf8(struct archive* a, struct archive_entry* entry) {
    return NameUtf8(a, archive_entry_pathname_utf8(entry), archive_entry_pathname(entry));
}

// The UTF-8 target of a hard-link entry ("" for any other entry).
std::string HardlinkUtf8(struct archive* a, struct archive_entry* entry) {
    const char* raw = archive_entry_hardlink(entry);
    const char* utf8 = archive_entry_hardlink_utf8(entry);
    if (!raw && !utf8) return {};
    return NameUtf8(a, utf8, raw);
}

// Where ExtractAll writes the entry: `utf8Path` as the file name on disk,
// whatever the process locale. POSIX file names are bytes and UTF-8 is their
// convention; on Windows libarchive writes through the wide API.
void SetEntryDiskPath(struct archive_entry* entry, const std::string& utf8Path) {
#if defined(_WIN32)
    archive_entry_update_pathname_utf8(entry, utf8Path.c_str());
#else
    archive_entry_copy_pathname(entry, utf8Path.c_str());
#endif
}

// Where ExtractAll's hard link points: `utf8Path`, the same way as above.
void SetEntryDiskHardlink(struct archive_entry* entry, const std::string& utf8Path) {
#if defined(_WIN32)
    archive_entry_update_hardlink_utf8(entry, utf8Path.c_str());
#else
    archive_entry_copy_hardlink(entry, utf8Path.c_str());
#endif
}

// ZIP and 7z keep a third date beside the modification and access dates: the
// file's creation date (7-Zip's "CTime", the ZIP extended-timestamp and NTFS
// fields' creation time). libarchive reads it into the entry's ctime - the
// change time on a POSIX disk - while its disk writer sets a file's creation
// date (Windows, macOS) from the birthtime only. So an archive's creation
// dates were dropped on unpacking: this moves the one into the other.
bool FormatKeepsCreationDate(struct archive* a) {
    const int base = archive_format(a) & ARCHIVE_FORMAT_BASE_MASK;
    return base == ARCHIVE_FORMAT_ZIP || base == ARCHIVE_FORMAT_7ZIP;
}
void CreationDateFromFormat(struct archive* a, struct archive_entry* entry) {
    if (!FormatKeepsCreationDate(a) || archive_entry_birthtime_is_set(entry) ||
        !archive_entry_ctime_is_set(entry))
        return;
    archive_entry_set_birthtime(entry, archive_entry_ctime(entry), archive_entry_ctime_nsec(entry));
}

// ============================================================================
// EXTRACTION SAFETY
// ============================================================================
// ExtractAll writes each entry to `destination + "/" + <entry path>`. An
// archive decides those paths, so a crafted one could name "../../.bashrc"
// or "/etc/cron.d/x" and write outside the folder the user chose (the "zip
// slip"). Every path - and every hard-link target - is therefore checked here
// before it is joined to the destination, and libarchive's own guards run
// behind this check (see ExtractAll), so neither has to be right alone.

enum class EntryPathVerdict {
    Safe,     // `out` is a relative path below the destination
    Empty,    // nothing left ("./", ""): the destination itself
    Unsafe    // absolute, or climbing with ".."
};

// `path` as a relative path under the destination: "." and empty components
// dropped, '/' between the rest. Unsafe when it is absolute (a leading
// separator; on Windows also a drive letter "C:" or a UNC "\\server") or has a
// ".." component anywhere. "a/../b" would stay inside, but no archiver writes
// that, and refusing every ".." is what libarchive's SECURE_NODOTDOT does too.
// On Windows a backslash separates components as well; on POSIX it is an
// ordinary file-name character, and "..\x" there is one harmless name.
EntryPathVerdict SanitizeEntryPath(const std::string& path, std::string& out) {
    out.clear();
    if (path.empty()) return EntryPathVerdict::Empty;
#if defined(_WIN32)
    const char* separators = "/\\";
    if (path[0] == '\\' || (path.size() >= 2 && path[1] == ':')) return EntryPathVerdict::Unsafe;
#else
    const char* separators = "/";
#endif
    if (path[0] == '/') return EntryPathVerdict::Unsafe;
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find_first_of(separators, start);
        if (end == std::string::npos) end = path.size();
        const std::string part = path.substr(start, end - start);
        start = end + 1;
        if (part.empty() || part == ".") continue;
        if (part == "..") return EntryPathVerdict::Unsafe;
        if (!out.empty()) out += '/';
        out += part;
    }
    return out.empty() ? EntryPathVerdict::Empty : EntryPathVerdict::Safe;
}

// libarchive's message for the last failure on `a`. It has none for some of
// them (a truncated entry read as far as it went): never a null pointer into
// a std::string.
std::string ErrorText(struct archive* a, const char* otherwise = "The archive could not be read") {
    const char* text = a ? archive_error_string(a) : nullptr;
    return text && *text ? text : otherwise;
}

// ARCHIVE_WARN from archive_read_next_header still delivers the entry (it
// reports, for example, a name that did not convert to the locale charset);
// only EOF and the errors end the walk.
bool NextHeader(struct archive* a, struct archive_entry** entry) {
    const int r = archive_read_next_header(a, entry);
    return r == ARCHIVE_OK || r == ARCHIVE_WARN;
}

// Passes over the current entry's data. False when that failed: the entry
// could not be read to its end, so where the next one starts is not known -
// and libarchive's readers are not safe to ask for it (see Test). The caller
// ends its walk.
bool SkipEntryData(struct archive* a) {
    const int r = archive_read_data_skip(a);
    return r == ARCHIVE_OK || r == ARCHIVE_WARN;
}

// Pins this thread's LC_CTYPE to UTF-8 for the scope when the process runs in
// a locale that is not (the "C" locale of a test runner, a service, a desktop
// session without LANG). libarchive converts names through the C library, so
// in such a locale it cannot produce any non-ASCII name. Windows has no
// per-thread locale for this and converts through code pages instead.
#if !defined(_WIN32)
class Utf8LocaleScope {
public:
    Utf8LocaleScope() {
        const char* codeset = nl_langinfo(CODESET);
        if (codeset && std::strcmp(codeset, "UTF-8") == 0) return;
        static const locale_t utf8Locale = [] {
            for (const char* name : {"C.UTF-8", "C.utf8", "en_US.UTF-8", "UTF-8"}) {
                locale_t loc = newlocale(LC_CTYPE_MASK, name, static_cast<locale_t>(0));
                if (loc) return loc;
            }
            return static_cast<locale_t>(0);
        }();
        if (utf8Locale) previous = uselocale(utf8Locale);
    }
    ~Utf8LocaleScope() {
        if (previous) uselocale(previous);
    }
    Utf8LocaleScope(const Utf8LocaleScope&) = delete;
    Utf8LocaleScope& operator=(const Utf8LocaleScope&) = delete;

private:
    locale_t previous = static_cast<locale_t>(0);
};
#else
struct Utf8LocaleScope {};
#endif

}  // namespace

// ============================================================================
// IMPLEMENTATION DETAILS
// ============================================================================

struct VirtualFSLibArchiveProvider::Impl {
    struct archive* readArchive = nullptr;
    struct archive* writeArchive = nullptr;
    
    std::string archivePath;
    std::string lastError;
    bool isOpen = false;
    bool isWriteMode = false;

    // Set when the archive lives in memory rather than on disk. Held for the
    // whole open span because libarchive streams are forward-only: every
    // operation below reopens the archive and re-reads these same bytes.
    std::shared_ptr<const std::vector<uint8_t>> memoryData;
    
    VirtualFSOpenOptions openOptions;
    VirtualFSArchiveInfo archiveInfo;
    
    // Entry cache
    std::map<std::string, VirtualFSEntry> entryCache;
    std::map<std::string, std::vector<std::string>> directoryContents;
    bool cacheValid = false;
    
    ~Impl() {
        CloseArchives();
    }

    // Creates a configured libarchive read handle over the current source.
    // libarchive cannot rewind, so each pass over the archive needs a fresh
    // handle; this keeps the four call sites from drifting apart.
    // Returns nullptr on failure (caller reads lastError).
    struct archive* NewReadHandle() {
        struct archive* a = archive_read_new();
        if (!a) {
            lastError = "Failed to create archive reader";
            return nullptr;
        }

        archive_read_support_filter_all(a);
        archive_read_support_format_all(a);

        if (!openOptions.password.empty()) {
            archive_read_add_passphrase(a, openOptions.password.c_str());
        }

        const int result = memoryData
            ? archive_read_open_memory(a, memoryData->data(), memoryData->size())
            : archive_read_open_filename(a, archivePath.c_str(), 10240);

        if (result != ARCHIVE_OK) {
            const char* err = archive_error_string(a);
            lastError = err ? err : "Failed to open archive";
            archive_read_free(a);
            return nullptr;
        }
        return a;
    }
    
    void CloseArchives() {
        if (readArchive) {
            archive_read_free(readArchive);
            readArchive = nullptr;
        }
        if (writeArchive) {
            archive_write_free(writeArchive);
            writeArchive = nullptr;
        }
        isOpen = false;
        cacheValid = false;
    }
};

// ============================================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================================

VirtualFSLibArchiveProvider::VirtualFSLibArchiveProvider()
    : pImpl(std::make_unique<Impl>()) {
}

VirtualFSLibArchiveProvider::~VirtualFSLibArchiveProvider() {
    Close();
}

// ============================================================================
// IDENTIFICATION
// ============================================================================

std::string VirtualFSLibArchiveProvider::GetLibraryInfo() const {
    return std::string("libarchive ") + archive_version_string();
}

// ============================================================================
// DETECTION
// ============================================================================

bool VirtualFSLibArchiveProvider::CanHandle(const std::string& path) const {
    std::string ext = path;
    
    size_t dotPos = path.rfind('.');
    if (dotPos != std::string::npos) {
        ext = path.substr(dotPos + 1);
    }
    
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    
    auto extensions = GetSupportedExtensions();
    return std::find(extensions.begin(), extensions.end(), ext) != extensions.end();
}

bool VirtualFSLibArchiveProvider::CanHandleByMagic(const uint8_t* data, size_t size) const {
    if (!data || size < 4) return false;
    
    // ZIP: PK\x03\x04
    if (size >= 4 && data[0] == 0x50 && data[1] == 0x4B &&
        (data[2] == 0x03 || data[2] == 0x05 || data[2] == 0x07)) {
        return true;
    }
    
    // 7z: 7z\xBC\xAF\x27\x1C
    if (size >= 6 && data[0] == 0x37 && data[1] == 0x7A &&
        data[2] == 0xBC && data[3] == 0xAF && data[4] == 0x27 && data[5] == 0x1C) {
        return true;
    }
    
    // RAR: Rar!\x1A\x07
    if (size >= 6 && data[0] == 0x52 && data[1] == 0x61 && data[2] == 0x72 &&
        data[3] == 0x21 && data[4] == 0x1A && data[5] == 0x07) {
        return true;
    }
    
    // GZIP: \x1F\x8B
    if (size >= 2 && data[0] == 0x1F && data[1] == 0x8B) {
        return true;
    }
    
    // BZIP2: BZ
    if (size >= 2 && data[0] == 0x42 && data[1] == 0x5A) {
        return true;
    }
    
    // XZ: \xFD7zXZ\x00
    if (size >= 6 && data[0] == 0xFD && data[1] == 0x37 && data[2] == 0x7A &&
        data[3] == 0x58 && data[4] == 0x5A && data[5] == 0x00) {
        return true;
    }
    
    // Zstandard: \x28\xB5\x2F\xFD
    if (size >= 4 && data[0] == 0x28 && data[1] == 0xB5 &&
        data[2] == 0x2F && data[3] == 0xFD) {
        return true;
    }
    
    // LZ4: \x04\x22\x4D\x18
    if (size >= 4 && data[0] == 0x04 && data[1] == 0x22 &&
        data[2] == 0x4D && data[3] == 0x18) {
        return true;
    }
    
    // TAR: ustar at offset 257
    if (size >= 263 && std::memcmp(data + 257, "ustar", 5) == 0) {
        return true;
    }
    
    // CAB: MSCF
    if (size >= 4 && data[0] == 0x4D && data[1] == 0x53 &&
        data[2] == 0x43 && data[3] == 0x46) {
        return true;
    }
    
    return false;
}

// ============================================================================
// ARCHIVE LIFECYCLE
// ============================================================================

VirtualFSResult VirtualFSLibArchiveProvider::Open(
    const std::string& archivePath,
    const VirtualFSOpenOptions& options) {
    
    Close();
    
    pImpl->archivePath = archivePath;
    pImpl->openOptions = options;
    
    if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(archivePath))) {
        pImpl->lastError = "Archive file not found: " + archivePath;
        return VirtualFSResult::NotFound;
    }
    
    std::error_code ec;
    const uint64_t archiveSize = std::filesystem::file_size(UltraCanvas::PathFromUtf8(archivePath), ec);
    return FinishOpen(options, ec ? 0 : archiveSize);
}

VirtualFSResult VirtualFSLibArchiveProvider::OpenFromMemory(
    std::shared_ptr<const std::vector<uint8_t>> data,
    const std::string& displayName,
    const VirtualFSOpenOptions& options) {
    
    Close();
    
    if (!data || data->empty()) {
        pImpl->lastError = "Empty archive buffer";
        return VirtualFSResult::InvalidArgument;
    }
    
    // Held past this call: every reopen below re-reads these bytes.
    pImpl->memoryData = std::move(data);
    pImpl->archivePath = displayName;
    pImpl->openOptions = options;
    
    return FinishOpen(options, pImpl->memoryData->size());
}

// Shared tail of Open()/OpenFromMemory(): the source is already recorded on
// pImpl, so opening and summarising it is identical from here on.
VirtualFSResult VirtualFSLibArchiveProvider::FinishOpen(
    const VirtualFSOpenOptions& options,
    uint64_t archiveSize) {
    
    // Opened only to establish that this IS an archive we can read, then
    // closed again: an archive kept open holds an OS file handle on it for as
    // long as the provider is cached, and on Windows that handle is what makes
    // the file impossible to overwrite, rename or delete - including by this
    // program, whose own entry-deleting rewrite renames a new archive over the
    // old one. Every pass below opens its own handle and frees it (libarchive
    // cannot rewind, so each pass needs a fresh one anyway), so nothing is
    // lost by not holding one.
    {
        struct archive* probe = pImpl->NewReadHandle();
        if (!probe) {
            pImpl->memoryData.reset();
            return VirtualFSResult::ArchiveCorrupt;
        }
        archive_read_free(probe);
    }
    
    pImpl->isOpen = true;
    pImpl->isWriteMode = (options.mode == VirtualFSOpenMode::Write || 
                          options.mode == VirtualFSOpenMode::Create);
    
    BuildEntryCache();
    
    pImpl->archiveInfo.path = pImpl->archivePath;
    pImpl->archiveInfo.archiveSize = archiveSize;
    pImpl->archiveInfo.entryCount = pImpl->entryCache.size();
    
    for (const auto& pair : pImpl->entryCache) {
        if (pair.second.IsDirectory()) {
            pImpl->archiveInfo.directoryCount++;
        } else {
            pImpl->archiveInfo.fileCount++;
            pImpl->archiveInfo.uncompressedSize += pair.second.size;
        }
    }
    
    if (pImpl->archiveInfo.uncompressedSize > 0) {
        pImpl->archiveInfo.compressionRatio = 100.0f * 
            (1.0f - static_cast<float>(pImpl->archiveInfo.archiveSize) / 
                    static_cast<float>(pImpl->archiveInfo.uncompressedSize));
    }
    
    return VirtualFSResult::Ok;
}

void VirtualFSLibArchiveProvider::Close() {
    pImpl->CloseArchives();
    ClearEntryCache();
    pImpl->archivePath.clear();
    pImpl->memoryData.reset();
    pImpl->lastError.clear();
}

bool VirtualFSLibArchiveProvider::IsOpen() const {
    return pImpl->isOpen;
}

std::string VirtualFSLibArchiveProvider::GetOpenPath() const {
    return pImpl->archivePath;
}

VirtualFSArchiveInfo VirtualFSLibArchiveProvider::GetArchiveInfo() const {
    return pImpl->archiveInfo;
}

// ============================================================================
// ENTRY CACHE
// ============================================================================

void VirtualFSLibArchiveProvider::BuildEntryCache() {
    ClearEntryCache();
    
    if (!pImpl->isOpen) return;
    
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    pImpl->readArchive = pImpl->NewReadHandle();
    if (!pImpl->readArchive) {
        return;
    }
    // The handle lives for this pass only - see FinishOpen: a provider sitting
    // in the manager's cache must hold no handle on the file it describes.
    struct HandleGuard {
        Impl* impl;
        ~HandleGuard() {
            if (impl->readArchive) {
                archive_read_free(impl->readArchive);
                impl->readArchive = nullptr;
            }
        }
    } handleGuard{pImpl.get()};
    
    // A damaged entry ends the listing: what was listed stays, the archive
    // is open, and GetLastError says that the listing is not all of it.
    const auto passOver = [&] {
        if (SkipEntryData(pImpl->readArchive)) return true;
        pImpl->lastError = "The archive is damaged; its listing ends early: " +
                           ErrorText(pImpl->readArchive);
        return false;
    };

    struct archive_entry* entry;
    while (NextHeader(pImpl->readArchive, &entry)) {
        VirtualFSEntry vfsEntry = ConvertArchiveEntry(entry);

        std::string normalizedPath = NormalizeInternalPath(vfsEntry.path);
        if (normalizedPath.empty()) {
            if (!passOver()) break;
            continue;
        }
        vfsEntry.path = normalizedPath;

        // An explicit header may arrive for a directory already synthesized
        // by EnsureParentDirectories (or be listed twice); overwrite the
        // cached entry with the real metadata but don't re-list the name in
        // its parent.
        bool known = pImpl->entryCache.find(normalizedPath) != pImpl->entryCache.end();
        pImpl->entryCache[normalizedPath] = vfsEntry;

        if (!known) {
            std::string parentPath = "";
            size_t lastSlash = normalizedPath.rfind('/');
            if (lastSlash != std::string::npos) {
                parentPath = normalizedPath.substr(0, lastSlash);
            }
            pImpl->directoryContents[parentPath].push_back(vfsEntry.name);
        }

        EnsureParentDirectories(normalizedPath);

        if (!passOver()) break;
    }

    pImpl->cacheValid = true;
}

void VirtualFSLibArchiveProvider::EnsureParentDirectories(const std::string& normalizedPath) {
    // Many archives store only file entries ("sub/b.txt") with no header for
    // the directories they imply, so without synthesis "sub" would never
    // appear when listing the archive root (and directory metadata lookups
    // on it would fail). Walk the parent chain and create a Directory entry
    // for every ancestor not seen yet; stop at the first known one — its own
    // ancestors were ensured when it was created.
    size_t slash = normalizedPath.rfind('/');
    while (slash != std::string::npos) {
        std::string dirPath = normalizedPath.substr(0, slash);
        if (pImpl->entryCache.find(dirPath) != pImpl->entryCache.end()) break;

        size_t parentSlash = dirPath.rfind('/');
        VirtualFSEntry dir;
        dir.path = dirPath;
        dir.name = (parentSlash == std::string::npos)
                ? dirPath : dirPath.substr(parentSlash + 1);
        dir.type = VirtualFSEntryType::Directory;
        dir.providerName = "LibArchive";
        pImpl->entryCache[dirPath] = dir;

        std::string parentPath = (parentSlash == std::string::npos)
                ? std::string() : dirPath.substr(0, parentSlash);
        pImpl->directoryContents[parentPath].push_back(dir.name);

        slash = parentSlash;
    }
}

void VirtualFSLibArchiveProvider::ClearEntryCache() {
    pImpl->entryCache.clear();
    pImpl->directoryContents.clear();
    pImpl->cacheValid = false;
}

VirtualFSEntry VirtualFSLibArchiveProvider::ConvertArchiveEntry(void* archiveEntryPtr) {
    struct archive_entry* entry = static_cast<struct archive_entry*>(archiveEntryPtr);
    VirtualFSEntry vfsEntry;
    
    vfsEntry.path = EntryPathUtf8(pImpl->readArchive, entry);
    if (!vfsEntry.path.empty()) {
        
        size_t lastSlash = vfsEntry.path.rfind('/');
        if (lastSlash != std::string::npos && lastSlash < vfsEntry.path.length() - 1) {
            vfsEntry.name = vfsEntry.path.substr(lastSlash + 1);
        } else if (lastSlash == std::string::npos) {
            vfsEntry.name = vfsEntry.path;
        } else {
            std::string temp = vfsEntry.path.substr(0, lastSlash);
            lastSlash = temp.rfind('/');
            vfsEntry.name = (lastSlash != std::string::npos) ? temp.substr(lastSlash + 1) : temp;
        }
    }
    
    mode_t fileType = archive_entry_filetype(entry);
    switch (fileType) {
        case AE_IFREG: vfsEntry.type = VirtualFSEntryType::File; break;
        case AE_IFDIR: vfsEntry.type = VirtualFSEntryType::Directory; break;
        case AE_IFLNK:
            vfsEntry.type = VirtualFSEntryType::Symlink;
            vfsEntry.linkTarget = archive_entry_symlink_utf8(entry) ?
                archive_entry_symlink_utf8(entry) : 
                (archive_entry_symlink(entry) ? archive_entry_symlink(entry) : "");
            break;
        default: vfsEntry.type = VirtualFSEntryType::Unknown; break;
    }
    
    if (archive_entry_size_is_set(entry)) {
        vfsEntry.size = static_cast<uint64_t>(archive_entry_size(entry));
    }
    
    vfsEntry.permissions = archive_entry_perm(entry);
    
    if (archive_entry_mtime_is_set(entry)) {
        // A date the calendar cannot hold (the archive may say any 64-bit
        // second) converts to nothing: the entry then has no date.
        time_t mtime = archive_entry_mtime(entry);
        char buf[32];
        const std::tm* utc = std::gmtime(&mtime);
        if (utc && std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", utc) > 0)
            vfsEntry.modifiedTime = buf;
    }
    
    vfsEntry.uid = archive_entry_uid(entry);
    vfsEntry.gid = archive_entry_gid(entry);
    vfsEntry.isEncrypted = archive_entry_is_encrypted(entry) != 0;
    vfsEntry.providerName = "LibArchive";
    
    return vfsEntry;
}

std::string VirtualFSLibArchiveProvider::NormalizeInternalPath(const std::string& path) {
    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    
    while (!normalized.empty() && normalized[0] == '/') {
        normalized = normalized.substr(1);
    }
    
    while (normalized.length() > 1 && normalized.back() == '/') {
        normalized.pop_back();
    }
    
    return normalized;
}

std::string VirtualFSLibArchiveProvider::ResolveLinks(const std::string& normalizedPath,
                                                      bool followLast) const {
    auto split = [](const std::string& path, std::vector<std::string>& into) {
        // Pushed in reverse, so the next name to walk is at the back.
        std::vector<std::string> names;
        size_t start = 0;
        while (start <= path.size()) {
            const size_t slash = path.find('/', start);
            const size_t end = slash == std::string::npos ? path.size() : slash;
            names.push_back(path.substr(start, end - start));
            if (slash == std::string::npos) break;
            start = slash + 1;
        }
        into.insert(into.end(), names.rbegin(), names.rend());
    };
    auto join = [](const std::vector<std::string>& names) {
        std::string path;
        for (const std::string& name : names) {
            if (!path.empty()) path += '/';
            path += name;
        }
        return path;
    };

    // A path through more links than this is a circle (the limit Linux sets).
    constexpr int kMaxLinks = 40;
    std::vector<std::string> pending;
    split(normalizedPath, pending);
    std::vector<std::string> walked;
    int links = 0;
    while (!pending.empty()) {
        const std::string name = pending.back();
        pending.pop_back();
        if (name.empty() || name == ".") continue;
        if (name == "..") {
            if (walked.empty()) return normalizedPath;   // above the archive's root
            walked.pop_back();
            continue;
        }
        walked.push_back(name);
        if (pending.empty() && !followLast) break;
        auto it = pImpl->entryCache.find(join(walked));
        if (it == pImpl->entryCache.end()) {
            // Nothing by that name: the path does not exist - unless a link
            // got it here, in which case the link dangles.
            if (links > 0) return normalizedPath;
            continue;
        }
        if (it->second.type != VirtualFSEntryType::Symlink) continue;
        std::string target = it->second.linkTarget;
        std::replace(target.begin(), target.end(), '\\', '/');
        const bool absolute = !target.empty() &&
                (target[0] == '/' || (target.size() > 1 && target[1] == ':'));
        if (target.empty() || absolute || ++links > kMaxLinks) return normalizedPath;
        // The target is relative to the folder holding the link.
        walked.pop_back();
        split(target, pending);
    }
    return join(walked);
}

// ============================================================================
// DIRECTORY OPERATIONS
// ============================================================================

std::vector<VirtualFSEntry> VirtualFSLibArchiveProvider::ListDirectory(const std::string& virtualPath) {
    std::vector<VirtualFSEntry> entries;
    
    if (!pImpl->isOpen || !pImpl->cacheValid) return entries;
    
    std::string normalizedPath = NormalizeInternalPath(virtualPath);
    // Listing a link to a folder lists that folder - under the name asked for.
    const std::string listedPath = pImpl->openOptions.followSymlinks
            ? ResolveLinks(normalizedPath, true) : normalizedPath;
    
    auto it = pImpl->directoryContents.find(listedPath);
    if (it == pImpl->directoryContents.end()) return entries;
    
    for (const auto& name : it->second) {
        std::string fullPath = listedPath.empty() ? name : listedPath + "/" + name;
        
        auto entryIt = pImpl->entryCache.find(fullPath);
        if (entryIt != pImpl->entryCache.end()) {
            entries.push_back(entryIt->second);
            if (listedPath != normalizedPath)
                entries.back().path = normalizedPath.empty() ? name : normalizedPath + "/" + name;
        }
    }
    
    return entries;
}

std::vector<VirtualFSEntry> VirtualFSLibArchiveProvider::ListAll() {
    std::vector<VirtualFSEntry> entries;
    entries.reserve(pImpl->entryCache.size());
    
    for (const auto& pair : pImpl->entryCache) {
        entries.push_back(pair.second);
    }
    
    return entries;
}

bool VirtualFSLibArchiveProvider::Exists(const std::string& virtualPath) {
    if (!pImpl->isOpen || !pImpl->cacheValid) return false;
    
    std::string normalizedPath = NormalizeInternalPath(virtualPath);
    // The folders on the way may be links; the name itself is asked about
    // as it is, so a link exists even where its target does not.
    if (pImpl->openOptions.followSymlinks)
        normalizedPath = ResolveLinks(normalizedPath, false);
    return pImpl->entryCache.find(normalizedPath) != pImpl->entryCache.end();
}

VirtualFSEntry VirtualFSLibArchiveProvider::GetInfo(const std::string& virtualPath) {
    if (!pImpl->isOpen || !pImpl->cacheValid) return VirtualFSEntry();
    
    std::string normalizedPath = NormalizeInternalPath(virtualPath);
    // As Exists: a link is described as the link it is, but the folders
    // leading to it may be links, and the entry carries the path asked for.
    const std::string foundPath = pImpl->openOptions.followSymlinks
            ? ResolveLinks(normalizedPath, false) : normalizedPath;
    
    auto it = pImpl->entryCache.find(foundPath);
    if (it == pImpl->entryCache.end()) return VirtualFSEntry();
    VirtualFSEntry entry = it->second;
    entry.path = normalizedPath;
    return entry;
}

// ============================================================================
// FILE READING
// ============================================================================

VirtualFSResult VirtualFSLibArchiveProvider::ReadFile(
    const std::string& virtualPath,
    std::vector<uint8_t>& outData) {
    
    if (!pImpl->isOpen) return VirtualFSResult::ArchiveNotOpen;
    
    std::string normalizedPath = NormalizeInternalPath(virtualPath);
    // Reading a link reads what it points to, as it does on a disk.
    if (pImpl->openOptions.followSymlinks)
        normalizedPath = ResolveLinks(normalizedPath, true);
    
    auto entryIt = pImpl->entryCache.find(normalizedPath);
    if (entryIt == pImpl->entryCache.end()) {
        pImpl->lastError = "Entry not found: " + virtualPath;
        return VirtualFSResult::NotFound;
    }
    
    if (entryIt->second.IsDirectory()) {
        pImpl->lastError = "Cannot read directory as file";
        return VirtualFSResult::InvalidArgument;
    }
    
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* a = pImpl->NewReadHandle();
    if (!a) {
        return VirtualFSResult::ReadError;
    }
    
    struct archive_entry* entry;
    VirtualFSResult result = VirtualFSResult::NotFound;
    
    while (NextHeader(a, &entry)) {
        std::string entryPath = NormalizeInternalPath(EntryPathUtf8(a, entry));
        
        if (entryPath == normalizedPath) {
            // The entry is read in pieces up to the in-memory limit
            // (VirtualFS_SetMaxDecompressedSize): its header's size is a
            // claim - -1 when the format records none, and from a crafted
            // archive anything at all - so it only sizes the first piece,
            // and an entry that grows past the limit is refused rather
            // than allocated.
            const size_t limit = VirtualFS_GetMaxDecompressedSize();
            const int64_t entrySize = archive_entry_size_is_set(entry) ? archive_entry_size(entry) : -1;
            outData.clear();
            if (entrySize > 0 && static_cast<uint64_t>(entrySize) > limit) {
                pImpl->lastError = "Entry larger than the in-memory limit: " + virtualPath;
                result = VirtualFSResult::TooLarge;
                break;
            }
            outData.resize(entrySize > 0 ? static_cast<size_t>(entrySize)
                                         : std::min<size_t>(limit, 64 * 1024));
            size_t got = 0;
            result = VirtualFSResult::Ok;
            for (;;) {
                if (got == outData.size()) {
                    if (outData.size() >= limit) {
                        // Full at the limit: anything more is over it.
                        char probe;
                        const la_ssize_t more = archive_read_data(a, &probe, 1);
                        if (more > 0) {
                            pImpl->lastError = "Entry larger than the in-memory limit: " + virtualPath;
                            result = VirtualFSResult::TooLarge;
                        } else if (more < 0) {
                            pImpl->lastError = ErrorText(a);
                            result = VirtualFSResult::ReadError;
                        }
                        break;
                    }
                    outData.resize(outData.size() > limit / 2 ? limit : outData.size() * 2);
                }
                const la_ssize_t n = archive_read_data(a, outData.data() + got, outData.size() - got);
                if (n < 0) {
                    pImpl->lastError = ErrorText(a);
                    result = VirtualFSResult::ReadError;
                    break;
                }
                if (n == 0) break;
                got += static_cast<size_t>(n);
            }
            if (result == VirtualFSResult::Ok) outData.resize(got);
            else outData.clear();
            break;
        }
        
        if (!SkipEntryData(a)) {
            pImpl->lastError = ErrorText(a, ("Failed to read past " + entryPath).c_str());
            result = VirtualFSResult::ReadError;
            break;
        }
    }
    
    archive_read_free(a);
    return result;
}

VirtualFSResult VirtualFSLibArchiveProvider::ReadFilePartial(
    const std::string& virtualPath,
    uint64_t offset,
    uint64_t length,
    std::vector<uint8_t>& outData) {
    
    std::vector<uint8_t> fullData;
    auto result = ReadFile(virtualPath, fullData);
    
    if (result != VirtualFSResult::Ok) return result;
    
    if (offset >= fullData.size()) {
        outData.clear();
        return VirtualFSResult::Ok;
    }
    
    uint64_t actualLength = std::min(length, fullData.size() - offset);
    outData.assign(
        fullData.begin() + static_cast<ptrdiff_t>(offset),
        fullData.begin() + static_cast<ptrdiff_t>(offset + actualLength)
    );
    
    return VirtualFSResult::Ok;
}

// ============================================================================
// EXTRACTION
// ============================================================================

VirtualFSResult VirtualFSLibArchiveProvider::ExtractFile(
    const std::string& virtualPath,
    const std::string& destPath,
    const VirtualFSExtractOptions& options) {
    
    if (!pImpl->isOpen) return VirtualFSResult::ArchiveNotOpen;

    std::string normalizedPath = NormalizeInternalPath(virtualPath);
    // Extracting a link extracts what it points to, as reading one does.
    if (pImpl->openOptions.followSymlinks)
        normalizedPath = ResolveLinks(normalizedPath, true);
    auto entryIt = pImpl->entryCache.find(normalizedPath);
    if (entryIt == pImpl->entryCache.end()) {
        pImpl->lastError = "Entry not found: " + virtualPath;
        return VirtualFSResult::NotFound;
    }
    if (entryIt->second.IsDirectory()) {
        pImpl->lastError = "Cannot extract a directory as a file";
        return VirtualFSResult::InvalidArgument;
    }

    std::error_code ec;
    if (options.createDirectories) {
        std::filesystem::path dest(UltraCanvas::PathFromUtf8(destPath));
        if (dest.has_parent_path()) {
            std::filesystem::create_directories(dest.parent_path(), ec);
        }
    }
    
    if (std::filesystem::exists(UltraCanvas::PathFromUtf8(destPath), ec) && !options.overwriteExisting) {
        pImpl->lastError = "File already exists: " + destPath;
        return VirtualFSResult::AlreadyExists;
    }

    // Written through libarchive's disk writer, like ExtractAll: the file
    // gets the entry's dates - modified, and created where the archive kept
    // it and the system can set it (Windows, macOS) - instead of the moment
    // it was written, and its permissions when they are asked for.
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* a = pImpl->NewReadHandle();
    if (!a) return VirtualFSResult::ReadError;
    struct archive* ext = archive_write_disk_new();
    int flags = 0;
    if (options.preserveTimestamps) flags |= ARCHIVE_EXTRACT_TIME;
    if (options.preservePermissions) flags |= ARCHIVE_EXTRACT_PERM;
    if (options.overwriteExisting) flags |= ARCHIVE_EXTRACT_UNLINK;
    archive_write_disk_set_options(ext, flags);
    // No archive_write_disk_set_standard_lookup: owners are not restored
    // (no ARCHIVE_EXTRACT_OWNER), and its name caches are not freed by
    // archive_write_free once the writer has failed fatally (libarchive
    // 3.7) - every extraction a damaged archive stopped leaked them.

    struct archive_entry* entry;
    VirtualFSResult result = VirtualFSResult::NotFound;
    while (NextHeader(a, &entry)) {
        if (NormalizeInternalPath(EntryPathUtf8(a, entry)) != normalizedPath) {
            if (!SkipEntryData(a)) {
                pImpl->lastError = ErrorText(a, "Failed to read the archive");
                result = VirtualFSResult::ReadError;
                break;
            }
            continue;
        }
        // The entry's bytes under the caller's name - never a link: a hard
        // link names another entry, which is not being extracted.
        archive_entry_set_hardlink(entry, nullptr);
        SetEntryDiskPath(entry, destPath);
        CreationDateFromFormat(a, entry);
        if (archive_write_header(ext, entry) < ARCHIVE_WARN) {
            const char* why = archive_error_string(ext);
            pImpl->lastError = why ? why : "Failed to create file: " + destPath;
            result = VirtualFSResult::WriteError;
            break;
        }
        result = VirtualFSResult::Ok;
        const void* buff;
        size_t size;
        la_int64_t offset;
        int got;
        while ((got = archive_read_data_block(a, &buff, &size, &offset)) == ARCHIVE_OK) {
            if (archive_write_data_block(ext, buff, size, offset) != ARCHIVE_OK) {
                const char* why = archive_error_string(ext);
                pImpl->lastError = why ? why : "Failed to write file: " + destPath;
                result = VirtualFSResult::WriteError;
                break;
            }
        }
        if (result == VirtualFSResult::Ok && got != ARCHIVE_EOF) {
            const char* why = archive_error_string(a);
            pImpl->lastError = why ? why : "Failed to read " + virtualPath;
            result = VirtualFSResult::ReadError;
        }
        // The dates are set here, once the bytes are written.
        if (archive_write_finish_entry(ext) < ARCHIVE_WARN && result == VirtualFSResult::Ok) {
            const char* why = archive_error_string(ext);
            pImpl->lastError = why ? why : "Failed to finish " + destPath;
            result = VirtualFSResult::WriteError;
        }
        break;
    }
    archive_read_free(a);
    archive_write_free(ext);
    if (result != VirtualFSResult::Ok && result != VirtualFSResult::NotFound) {
        std::filesystem::remove(UltraCanvas::PathFromUtf8(destPath), ec);   // half a file is no file
    }
    if (result == VirtualFSResult::NotFound) pImpl->lastError = "Entry not found: " + virtualPath;
    return result;
}

VirtualFSResult VirtualFSLibArchiveProvider::ExtractAll(
    const std::string& destDirectory,
    const VirtualFSExtractOptions& options,
    VirtualFSProgressCallback progressCallback) {
    
    if (!pImpl->isOpen) return VirtualFSResult::ArchiveNotOpen;
    
    std::error_code ec;
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(destDirectory), ec);
    // The destination with its own symbolic links resolved (macOS /tmp is
    // /private/tmp, a BSD /home is often /usr/home): SECURE_SYMLINKS below
    // refuses any path that runs through a link, and must only ever find the
    // ones the archive itself put there.
    std::string dest = destDirectory;
    {
        const std::filesystem::path canonical =
                std::filesystem::weakly_canonical(PathFromUtf8(destDirectory), ec);
        if (!ec && !canonical.empty()) dest = PathToUtf8(canonical);
        while (dest.size() > 1 && (dest.back() == '/' || dest.back() == '\\')) dest.pop_back();
    }
    
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* a = pImpl->NewReadHandle();
    if (!a) {
        return VirtualFSResult::ReadError;
    }
    struct archive* ext = archive_write_disk_new();
    
    // libarchive's guards, behind SanitizeEntryPath (see EXTRACTION SAFETY):
    // no ".." in a path, and no write through a symbolic link on disk - which
    // is what stops an archive that first extracts "link -> /etc" and then
    // "link/passwd". SECURE_NOABSOLUTEPATHS cannot be set: every path handed
    // over is the absolute destination plus the entry, so absolute entry
    // names are refused by SanitizeEntryPath instead.
    int flags = ARCHIVE_EXTRACT_SECURE_NODOTDOT | ARCHIVE_EXTRACT_SECURE_SYMLINKS;
    // The entries' dates: modified, and created where the archive kept it
    // (7z, tar's pax headers, a ZIP's NTFS field) and the system can set it.
    if (options.preserveTimestamps) flags |= ARCHIVE_EXTRACT_TIME;
    if (options.preservePermissions) flags |= ARCHIVE_EXTRACT_PERM;
    if (options.overwriteExisting) flags |= ARCHIVE_EXTRACT_UNLINK;
    
    archive_write_disk_set_options(ext, flags);
    // No archive_write_disk_set_standard_lookup: owners are not restored
    // (no ARCHIVE_EXTRACT_OWNER), and its name caches are not freed by
    // archive_write_free once the writer has failed fatally (libarchive
    // 3.7) - every extraction a damaged archive stopped leaked them.
    
    VirtualFSProgress progress;
    progress.totalFiles = pImpl->entryCache.size();
    progress.grandTotalBytes = pImpl->archiveInfo.uncompressedSize;
    
    struct archive_entry* entry;
    VirtualFSResult result = VirtualFSResult::Ok;
    // Entries held back - refused as unsafe here, or refused by libarchive
    // (a write through a symbolic link, a permission it lacks): skipped, the
    // rest still extracted, and named in lastError once the walk is through.
    std::vector<std::string> refused;
    std::vector<std::string> failed;
    
    while (NextHeader(a, &entry)) {
        const std::string currentPath = EntryPathUtf8(a, entry);
        
        if (progressCallback) {
            progress.currentFile = currentPath;
            progress.filesProcessed++;
            progress.UpdatePercent();
            
            if (!progressCallback(progress)) {
                result = VirtualFSResult::Cancelled;
                break;
            }
        }
        
        std::string relative;
        // An entry passed over - refused, failed or declined - still has
        // to be read past; where that fails, the extraction ends.
        const auto skipEntry = [&] {
            if (SkipEntryData(a)) return true;
            pImpl->lastError = ErrorText(a, ("Failed to read past " + currentPath).c_str());
            result = VirtualFSResult::ReadError;
            return false;
        };
        const EntryPathVerdict verdict = SanitizeEntryPath(currentPath, relative);
        if (verdict == EntryPathVerdict::Empty) {   // "./": the destination itself
            if (!skipEntry()) break;
            continue;
        }
        if (verdict == EntryPathVerdict::Unsafe) {
            refused.push_back(currentPath);
            if (!skipEntry()) break;
            continue;
        }
        // A hard link names another entry of the archive: it lives under the
        // destination too, not under the process's working directory, and is
        // held to the same rule as a path.
        const std::string linkTarget = HardlinkUtf8(a, entry);
        if (!linkTarget.empty()) {
            std::string relativeTarget;
            if (SanitizeEntryPath(linkTarget, relativeTarget) != EntryPathVerdict::Safe) {
                refused.push_back(currentPath + " (hard link to " + linkTarget + ")");
                if (!skipEntry()) break;
                continue;
            }
            SetEntryDiskHardlink(entry, dest + "/" + relativeTarget);
        }
        SetEntryDiskPath(entry, dest + "/" + relative);
        // A regular file whose name is taken at the destination: the caller
        // decides - write over it, leave it and skip the entry, or write the
        // entry beside it under another name.
        if (options.onExistingFile && linkTarget.empty() &&
            archive_entry_filetype(entry) == AE_IFREG) {
            const std::string diskPath = dest + "/" + relative;
            std::error_code existsEc;
            if (std::filesystem::is_regular_file(PathFromUtf8(diskPath), existsEc)) {
                VirtualFSExistingFile existing;
                existing.entryPath = currentPath;
                existing.destPath = diskPath;
                existing.entrySize = archive_entry_size_is_set(entry)
                        ? static_cast<uint64_t>(archive_entry_size(entry)) : 0;
                existing.entryModifiedTime = archive_entry_mtime_is_set(entry)
                        ? static_cast<int64_t>(archive_entry_mtime(entry)) : 0;
                std::string writeAs;
                const VirtualFSExistingFileAction action = options.onExistingFile(existing, writeAs);
                if (action == VirtualFSExistingFileAction::Skip) {
                    if (!skipEntry()) break;
                    continue;
                }
                if (action == VirtualFSExistingFileAction::WriteAs && !writeAs.empty())
                    SetEntryDiskPath(entry, writeAs);
            }
        }
        CreationDateFromFormat(a, entry);
        
        // ARCHIVE_WARN: written, with something minor lost (an owner that
        // could not be restored). ARCHIVE_FAILED: this entry was refused -
        // SECURE_SYMLINKS answers a write through a link that way, and so
        // does a folder it may not write to - and the walk goes on. Only
        // ARCHIVE_FATAL ends it.
        const int r = archive_write_header(ext, entry);
        if (r == ARCHIVE_FAILED || r == ARCHIVE_RETRY) {
            // libarchive names the full disk path; the destination part of it
            // is the same for every entry and only buries the name.
            std::string why = archive_error_string(ext) ? archive_error_string(ext) : "";
            const std::string prefix = dest + "/";
            for (size_t at = why.find(prefix); at != std::string::npos; at = why.find(prefix, at))
                why.erase(at, prefix.size());
            failed.push_back(currentPath + (why.empty() ? std::string() : ": " + why));
            if (!skipEntry()) break;
            continue;
        }
        if (r < ARCHIVE_WARN) {
            const char* why = archive_error_string(ext);
            pImpl->lastError = why ? why : "Failed to write " + currentPath;
            result = VirtualFSResult::WriteError;
            break;
        }
        // A hard link that could not be made (its target is missing, or is
        // the entry itself) comes back as a warning with nothing created -
        // and nothing to pour the entry's bytes into: writing them anyway is
        // an error that ends the whole extraction. The entry is one that
        // failed; the walk goes on.
        if (r != ARCHIVE_OK && !linkTarget.empty()) {
            failed.push_back(currentPath + ": " + ErrorText(ext, "the hard link could not be made"));
            if (!skipEntry()) break;
            continue;
        }
        
        if (archive_entry_size(entry) > 0) {
            const void* buff;
            size_t size;
            la_int64_t offset;
            
            int got;
            while ((got = archive_read_data_block(a, &buff, &size, &offset)) == ARCHIVE_OK) {
                if (archive_write_data_block(ext, buff, size, offset) != ARCHIVE_OK) {
                    pImpl->lastError = ErrorText(ext);
                    result = VirtualFSResult::WriteError;
                    break;
                }
                progress.totalBytes += size;
            }
            // An entry whose data cannot be read ends the walk: the file
            // written so far is not the entry, and libarchive's readers are
            // not safe to ask for the next entry after a failed one (the CAB
            // reader of 3.7.2 dereferences null).
            if (result == VirtualFSResult::Ok && got != ARCHIVE_EOF) {
                pImpl->lastError = ErrorText(a);
                result = VirtualFSResult::ReadError;
            }
        }
        
        archive_write_finish_entry(ext);
        if (result != VirtualFSResult::Ok) break;
    }
    
    archive_read_free(a);
    archive_write_free(ext);
    
    // Everything else was extracted; the caller still hears that the archive
    // was not, all of it, and which entries were held back. One heading line
    // per kind, ending in ':', then one entry per line - a file manager shows
    // it as a list, a log reads it as it is.
    if (result == VirtualFSResult::Ok && (!refused.empty() || !failed.empty())) {
        auto listOf = [](const std::vector<std::string>& names) {
            std::string list;
            const size_t shown = std::min<size_t>(names.size(), 20);
            for (size_t i = 0; i < shown; ++i) list += "\n" + names[i];
            if (names.size() > shown)
                list += "\n... and " + std::to_string(names.size() - shown) + " more";
            return list;
        };
        auto entries = [](size_t n) {
            return std::to_string(n) + (n == 1 ? " entry" : " entries");
        };
        std::string message;
        if (!refused.empty())
            message = "Skipped " + entries(refused.size()) +
                      " that would have been written outside the destination:" +
                      listOf(refused);
        if (!failed.empty())
            message += (message.empty() ? "" : "\n") + std::string("Could not extract ") +
                       entries(failed.size()) + ":" + listOf(failed);
        pImpl->lastError = message;
        result = failed.empty() ? VirtualFSResult::InvalidPath : VirtualFSResult::WriteError;
    }
    return result;
}

// ============================================================================
// WRITE OPERATIONS
// ============================================================================

VirtualFSResult VirtualFSLibArchiveProvider::CreateArchive(
    const std::string& archivePath,
    const VirtualFSOpenOptions& options) {
    
    Close();
    
    pImpl->archivePath = archivePath;
    pImpl->openOptions = options;
    pImpl->isWriteMode = true;
    
    pImpl->writeArchive = archive_write_new();
    if (!pImpl->writeArchive) {
        pImpl->lastError = "Failed to create archive writer";
        return VirtualFSResult::OutOfMemory;
    }
    
    ConfigureWriteFormat(pImpl->writeArchive, archivePath);
    const VirtualFSResult tuned = ApplyArchiveWriteOptions(pImpl->writeArchive, options);
    if (tuned != VirtualFSResult::Ok) {
        archive_write_free(pImpl->writeArchive);
        pImpl->writeArchive = nullptr;
        return tuned;
    }

    std::string ext = archivePath;
    size_t dotPos = ext.rfind('.');
    if (dotPos != std::string::npos) ext = ext.substr(dotPos + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (!options.password.empty() && ext == "zip") {
        archive_write_set_passphrase(pImpl->writeArchive, options.password.c_str());
        archive_write_set_options(pImpl->writeArchive, "zip:encryption=aes256");
    }
    
    if (archive_write_open_filename(pImpl->writeArchive, archivePath.c_str()) != ARCHIVE_OK) {
        pImpl->lastError = ErrorText(pImpl->writeArchive);
        archive_write_free(pImpl->writeArchive);
        pImpl->writeArchive = nullptr;
        return VirtualFSResult::WriteError;
    }
    
    pImpl->isOpen = true;
    return VirtualFSResult::Ok;
}

VirtualFSResult VirtualFSLibArchiveProvider::AddFile(
    const std::string& sourcePath,
    const std::string& virtualPath,
    const VirtualFSOpenOptions& options) {
    
    if (!pImpl->writeArchive) return VirtualFSResult::ArchiveNotOpen;
    return WriteDiskEntry(sourcePath, virtualPath, options);
}

VirtualFSResult VirtualFSLibArchiveProvider::WriteDiskEntry(
    const std::string& sourcePath,
    const std::string& virtualPath,
    const VirtualFSOpenOptions& options) {

    if (!pImpl->writeArchive) return VirtualFSResult::ArchiveNotOpen;
    const VirtualFSArchiveWriteOptions& keep = options.archiveWrite;
    const std::filesystem::path source = PathFromUtf8(sourcePath);

    std::error_code ec;
    const bool isLink = std::filesystem::is_symlink(source, ec);
    if (!isLink && !std::filesystem::exists(source, ec)) {
        pImpl->lastError = "Source file not found: " + sourcePath;
        return VirtualFSResult::NotFound;
    }
    // A link pointing nowhere has nothing to follow, so it stays a link.
    const bool followLink = isLink && !keep.storeSymlinks &&
                            std::filesystem::exists(source, ec);

    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING

    // libarchive reads what the file system says about the file - type,
    // size, times, mode, owner, link target - on every platform.
    struct archive* disk = archive_read_disk_new();
    if (!disk) {
        pImpl->lastError = "Failed to create disk reader";
        return VirtualFSResult::OutOfMemory;
    }
    if (followLink) archive_read_disk_set_symlink_logical(disk);
    else            archive_read_disk_set_symlink_physical(disk);
    // Extended attributes, ACLs and file flags are not portable between the
    // systems an archive travels to; nothing above asks for them.
    archive_read_disk_set_behavior(disk, ARCHIVE_READDISK_NO_XATTR |
                                         ARCHIVE_READDISK_NO_ACL |
                                         ARCHIVE_READDISK_NO_FFLAGS);
    if (keep.keepOwner) archive_read_disk_set_standard_lookup(disk);

    struct archive_entry* entry = archive_entry_new();
#if defined(_WIN32)
    archive_entry_copy_sourcepath_w(entry, source.c_str());
#else
    archive_entry_copy_sourcepath(entry, source.c_str());
#endif
    const int read = archive_read_disk_entry_from_file(disk, entry, -1, nullptr);
    if (read < ARCHIVE_WARN) {
        pImpl->lastError = archive_error_string(disk) ? archive_error_string(disk)
                                                      : "Cannot read " + sourcePath;
        archive_entry_free(entry);
        archive_read_free(disk);
        return VirtualFSResult::ReadError;
    }
    archive_read_free(disk);

    const auto type = archive_entry_filetype(entry);
    // Devices, pipes and sockets are not packed (no archive format other
    // than tar can hold them, and a socket not even that).
    if (type != AE_IFREG && type != AE_IFDIR && type != AE_IFLNK) {
        archive_entry_free(entry);
        return VirtualFSResult::Ok;
    }

    std::string name = virtualPath;
    if (type == AE_IFDIR && (name.empty() || name.back() != '/')) name += '/';
    archive_entry_set_pathname_utf8(entry, name.c_str());
    if (type != AE_IFREG) archive_entry_set_size(entry, 0);

    // The modification date travels, and in a ZIP or a 7z the creation date
    // too: those formats keep it as their third date, which libarchive writes
    // from the entry's ctime (see CreationDateFromFormat) - so a file unpacked
    // again keeps the date it was made where the system can set it. The
    // access and change times differ on every machine, and do not travel.
    const bool keepsCreation = keep.keepTimestamps && archive_entry_birthtime_is_set(entry) &&
                               FormatKeepsCreationDate(pImpl->writeArchive);
    const time_t created = archive_entry_birthtime(entry);
    const long createdNsec = archive_entry_birthtime_nsec(entry);
    archive_entry_unset_atime(entry);
    archive_entry_unset_ctime(entry);
    archive_entry_unset_birthtime(entry);
    if (keepsCreation) archive_entry_set_ctime(entry, created, createdNsec);
    if (!keep.keepTimestamps) archive_entry_set_mtime(entry, time(nullptr), 0);
    if (!keep.keepPermissions) {
        archive_entry_set_perm(entry, type == AE_IFDIR ? 0755
                                    : type == AE_IFLNK ? 0777 : 0644);
    }
    if (!keep.keepOwner) {
        archive_entry_set_uid(entry, 0);
        archive_entry_set_gid(entry, 0);
        archive_entry_set_uname(entry, nullptr);
        archive_entry_set_gname(entry, nullptr);
    }

    if (archive_write_header(pImpl->writeArchive, entry) < ARCHIVE_WARN) {
        pImpl->lastError = ErrorText(pImpl->writeArchive);
        archive_entry_free(entry);
        return VirtualFSResult::WriteError;
    }
    const bool hasData = type == AE_IFREG && archive_entry_size(entry) > 0;
    archive_entry_free(entry);
    if (!hasData) return VirtualFSResult::Ok;

    std::ifstream file(source, std::ios::binary);
    if (!file) {
        pImpl->lastError = "Failed to open source file: " + sourcePath;
        return VirtualFSResult::ReadError;
    }
    std::vector<char> buffer(256 * 1024);
    while (file) {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = file.gcount();
        if (got <= 0) break;
        if (archive_write_data(pImpl->writeArchive, buffer.data(),
                               static_cast<size_t>(got)) < 0) {
            pImpl->lastError = ErrorText(pImpl->writeArchive);
            return VirtualFSResult::WriteError;
        }
    }
    if (file.bad()) {
        pImpl->lastError = "Failed to read source file: " + sourcePath;
        return VirtualFSResult::ReadError;
    }
    return VirtualFSResult::Ok;
}

VirtualFSResult VirtualFSLibArchiveProvider::AddFromMemory(
    const std::string& virtualPath,
    const std::vector<uint8_t>& data,
    const VirtualFSOpenOptions& options) {
    
    if (!pImpl->writeArchive) return VirtualFSResult::ArchiveNotOpen;
    
    struct archive_entry* entry = archive_entry_new();
    
    archive_entry_set_pathname(entry, virtualPath.c_str());
    archive_entry_set_size(entry, static_cast<la_int64_t>(data.size()));
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_entry_set_mtime(entry, time(nullptr), 0);
    
    if (archive_write_header(pImpl->writeArchive, entry) != ARCHIVE_OK) {
        pImpl->lastError = ErrorText(pImpl->writeArchive);
        archive_entry_free(entry);
        return VirtualFSResult::WriteError;
    }
    
    if (!data.empty()) {
        if (archive_write_data(pImpl->writeArchive, data.data(), data.size()) < 0) {
            pImpl->lastError = ErrorText(pImpl->writeArchive);
            archive_entry_free(entry);
            return VirtualFSResult::WriteError;
        }
    }
    
    archive_entry_free(entry);
    return VirtualFSResult::Ok;
}

VirtualFSResult VirtualFSLibArchiveProvider::AddDirectory(
    const std::string& sourcePath,
    const std::string& virtualPath,
    bool recursive,
    const VirtualFSOpenOptions& options,
    VirtualFSProgressCallback progressCallback) {
    
    if (!pImpl->writeArchive) return VirtualFSResult::ArchiveNotOpen;
    
    if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(sourcePath))) {
        pImpl->lastError = "Source directory not found";
        return VirtualFSResult::NotFound;
    }
    
    std::filesystem::path srcPath(UltraCanvas::PathFromUtf8(sourcePath));
    const VirtualFSArchiveWriteOptions& keep = options.archiveWrite;

    // Links are stored as links unless asked to pack what they point to -
    // then a linked folder is walked into like any other.
    const auto walkOptions = keep.storeSymlinks
            ? std::filesystem::directory_options::none
            : std::filesystem::directory_options::follow_directory_symlink;

    size_t filesAdded = 0;
    try {
        std::error_code walkEc;
        std::filesystem::recursive_directory_iterator it(srcPath, walkOptions, walkEc);
        const std::filesystem::recursive_directory_iterator end;
        if (walkEc) {
            pImpl->lastError = walkEc.message();
            return VirtualFSResult::ReadError;
        }
        for (; it != end; it.increment(walkEc)) {
            if (walkEc) {
                pImpl->lastError = walkEc.message();
                return VirtualFSResult::ReadError;
            }
            const std::filesystem::directory_entry& dirEntry = *it;
            if (!recursive) it.disable_recursion_pending();

            std::string relativePath =
                    PathToUtf8(dirEntry.path().lexically_relative(srcPath));
            std::replace(relativePath.begin(), relativePath.end(), '\\', '/');
            if (VirtualFSIsExcluded(keep, PathToUtf8(dirEntry.path().filename()),
                                    relativePath)) {
                it.disable_recursion_pending();   // a folder goes with all it holds
                continue;
            }
            const std::string destPath = virtualPath.empty()
                    ? relativePath : virtualPath + "/" + relativePath;

            std::error_code typeEc;
            const bool isLink = dirEntry.is_symlink(typeEc);
            const bool isFile = (!isLink || !keep.storeSymlinks) &&
                                dirEntry.is_regular_file(typeEc);

            // Report every file before it is added, so a caller packing one
            // big folder sees the run advance instead of one callback for the
            // folder. The provider knows this file and its size; the caller
            // owns the running totals (it is the only one that knows the
            // grand total).
            if (progressCallback && isFile) {
                VirtualFSProgress progress;
                progress.currentFile = PathToUtf8(dirEntry.path());
                std::error_code sizeEc;
                progress.currentTotalBytes =
                        std::filesystem::file_size(dirEntry.path(), sizeEc);
                if (sizeEc) progress.currentTotalBytes = 0;
                progress.filesProcessed = filesAdded;
                if (!progressCallback(progress)) return VirtualFSResult::Cancelled;
                ++filesAdded;
            }

            const auto result = WriteDiskEntry(PathToUtf8(dirEntry.path()),
                                               destPath, options);
            if (result != VirtualFSResult::Ok) return result;
        }
    } catch (const std::exception& e) {
        pImpl->lastError = e.what();
        return VirtualFSResult::ReadError;
    }
    
    return VirtualFSResult::Ok;
}

VirtualFSResult VirtualFSLibArchiveProvider::Finalize() {
    if (pImpl->writeArchive) {
        archive_write_close(pImpl->writeArchive);
        archive_write_free(pImpl->writeArchive);
        pImpl->writeArchive = nullptr;
    }

    pImpl->isOpen = false;
    pImpl->isWriteMode = false;

    return VirtualFSResult::Ok;
}

// ============================================================================
// DELETE OPERATIONS
// ============================================================================

namespace {

// True when `entryPath` (normalized, no trailing slash) is `target` itself or
// lies anywhere below it, so directory targets delete their whole subtree.
bool PathMatchesTarget(const std::string& entryPath, const std::string& target) {
    if (entryPath.size() < target.size()) return false;
    if (entryPath.compare(0, target.size(), target) != 0) return false;
    return entryPath.size() == target.size() || entryPath[target.size()] == '/';
}

bool PathMatchesAnyTarget(const std::string& entryPath,
                          const std::vector<std::string>& targets) {
    for (const auto& target : targets) {
        if (PathMatchesTarget(entryPath, target)) return true;
    }
    return false;
}

} // namespace

VirtualFSResult VirtualFSLibArchiveProvider::Delete(const std::string& virtualPath) {
    return DeleteEntries({virtualPath}, nullptr);
}

VirtualFSResult VirtualFSLibArchiveProvider::DeleteEntries(
    const std::vector<std::string>& virtualPaths,
    VirtualFSProgressCallback progressCallback) {

    if (!pImpl->isOpen) return VirtualFSResult::ArchiveNotOpen;
    if (pImpl->writeArchive) {
        pImpl->lastError = "Archive is open for writing";
        return VirtualFSResult::InvalidArgument;
    }

    // Delete works by rewriting the archive, so it is only offered for
    // container formats libarchive (or miniz) can also write. Read-only
    // formats (RAR, CAB, ...) and single-stream compressed files (.gz,
    // .bz2, ...) are rejected up front instead of producing a broken file.
    {
        std::string lowerPath = pImpl->archivePath;
        std::transform(lowerPath.begin(), lowerPath.end(), lowerPath.begin(), ::tolower);
        auto hasSuffix = [&lowerPath](const std::string& suffix) {
            return lowerPath.size() >= suffix.size() &&
                   lowerPath.compare(lowerPath.size() - suffix.size(),
                                     suffix.size(), suffix) == 0;
        };
        static const char* rewritableExts[] = {
            "zip", "cbz", "jar", "war", "ear", "apk", "ipa", "xpi", "crx",
            "epub", "docx", "xlsx", "pptx", "odt", "ods", "odp",
            "7z", "tar", "tgz", "tbz", "tbz2", "txz", "tzst", "cpio",
            "ar", "a", "iso"
        };
        static const char* rewritableSuffixes[] = {
            ".tar.gz", ".tar.bz2", ".tar.xz", ".tar.zst", ".tar.lz4"
        };
        std::string ext = lowerPath;
        size_t dotPos = ext.rfind('.');
        if (dotPos != std::string::npos) ext = ext.substr(dotPos + 1);

        bool rewritable = false;
        for (const char* e : rewritableExts) {
            if (ext == e) { rewritable = true; break; }
        }
        for (const char* s : rewritableSuffixes) {
            if (!rewritable && hasSuffix(s)) { rewritable = true; break; }
        }
        if (!rewritable) {
            pImpl->lastError = "Format does not support deleting entries: " +
                               pImpl->archivePath;
            return VirtualFSResult::NotSupported;
        }
    }

    std::vector<std::string> targets;
    targets.reserve(virtualPaths.size());
    for (const auto& path : virtualPaths) {
        std::string normalized = NormalizeInternalPath(path);
        if (normalized.empty()) {
            pImpl->lastError = "Cannot delete archive root";
            return VirtualFSResult::InvalidArgument;
        }
        targets.push_back(std::move(normalized));
    }
    if (targets.empty()) return VirtualFSResult::Ok;

    // Every requested path must match at least one cached entry. The cache is
    // sorted, so a subtree check is a lower_bound + prefix test.
    for (const auto& target : targets) {
        auto it = pImpl->entryCache.lower_bound(target);
        if (it == pImpl->entryCache.end() || !PathMatchesTarget(it->first, target)) {
            pImpl->lastError = "Entry not found: " + target;
            return VirtualFSResult::NotFound;
        }
    }

    std::string tempPath = pImpl->archivePath + ".vfs-rewrite.tmp";
    std::error_code ec;
    std::filesystem::remove(UltraCanvas::PathFromUtf8(tempPath), ec);

    VirtualFSResult result;
    bool handledByFastPath = false;
    result = DeleteEntriesZipFast(targets, tempPath, progressCallback, handledByFastPath);
    if (!handledByFastPath) {
        result = DeleteEntriesGeneric(targets, tempPath, progressCallback);
    }

    if (result != VirtualFSResult::Ok) {
        std::filesystem::remove(UltraCanvas::PathFromUtf8(tempPath), ec);
        return result;
    }

    std::filesystem::rename(UltraCanvas::PathFromUtf8(tempPath), UltraCanvas::PathFromUtf8(pImpl->archivePath), ec);
    if (ec) {
        pImpl->lastError = "Failed to replace archive: " + ec.message();
        std::filesystem::remove(UltraCanvas::PathFromUtf8(tempPath), ec);
        return VirtualFSResult::WriteError;
    }

    // Reopen so the entry cache and archive info reflect the new file.
    std::string archivePath = pImpl->archivePath;
    VirtualFSOpenOptions options = pImpl->openOptions;
    return Open(archivePath, options);
}

VirtualFSResult VirtualFSLibArchiveProvider::DeleteEntriesZipFast(
    const std::vector<std::string>& targets,
    const std::string& tempPath,
    VirtualFSProgressCallback progressCallback,
    bool& handled) {

    handled = false;
#ifdef VIRTUALFS_HAS_MINIZ
    // Raw-copy fast path: surviving entries move to the new archive as their
    // original compressed streams — no decompression, no recompression. Only
    // plain (non-password) ZIP-family archives qualify; anything else falls
    // back to the generic libarchive rewrite.
    static const char* zipExts[] = {"zip", "cbz", "jar", "war", "ear", "apk",
                                    "ipa", "xpi", "crx", "epub", "docx",
                                    "xlsx", "pptx", "odt", "ods", "odp"};
    std::string lowerPath = pImpl->archivePath;
    std::transform(lowerPath.begin(), lowerPath.end(), lowerPath.begin(), ::tolower);
    std::string ext = lowerPath;
    size_t dotPos = ext.rfind('.');
    if (dotPos != std::string::npos) ext = ext.substr(dotPos + 1);

    bool isZip = false;
    for (const char* z : zipExts) {
        if (ext == z) { isZip = true; break; }
    }
    if (!isZip || !pImpl->openOptions.password.empty()) {
        return VirtualFSResult::NotSupported;
    }

    // Both files are opened here, by their UTF-8 names, and handed to miniz
    // - never opened by miniz, whose fopen converts a UTF-8 name only under
    // MSVC and 64-bit MinGW (elsewhere on Windows a Thai or emoji archive
    // name failed and dropped every delete to the slow generic rewrite) and
    // there opens with _wfopen_s, which locks other programs out of the
    // file. miniz never closes a FILE* it is handed, so this function does,
    // before the caller renames the new archive over the old one.
    std::FILE* srcFile = UltraCanvas::OpenFileUtf8(pImpl->archivePath, "rb");
    if (!srcFile) return VirtualFSResult::NotSupported; // generic path retries
    mz_zip_archive src;
    mz_zip_zero_struct(&src);
    if (!mz_zip_reader_init_cfile(&src, srcFile, 0, 0)) {
        std::fclose(srcFile);
        return VirtualFSResult::NotSupported; // generic path retries
    }

    std::FILE* dstFile = UltraCanvas::OpenFileUtf8(tempPath, "wb");
    mz_zip_archive dst;
    mz_zip_zero_struct(&dst);
    if (!dstFile || !mz_zip_writer_init_cfile(&dst, dstFile, 0)) {
        if (dstFile) std::fclose(dstFile);
        mz_zip_reader_end(&src);
        std::fclose(srcFile);
        return VirtualFSResult::NotSupported;
    }

    handled = true;
    VirtualFSResult result = VirtualFSResult::Ok;

    VirtualFSProgress progress;
    mz_uint fileCount = mz_zip_reader_get_num_files(&src);
    progress.totalFiles = fileCount;

    for (mz_uint i = 0; i < fileCount; ++i) {
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&src, i, &stat)) {
            pImpl->lastError = mz_zip_get_error_string(mz_zip_get_last_error(&src));
            result = VirtualFSResult::ReadError;
            break;
        }

        std::string entryPath = NormalizeInternalPath(stat.m_filename);

        if (progressCallback) {
            progress.currentFile = entryPath;
            progress.filesProcessed++;
            progress.UpdatePercent();
            if (!progressCallback(progress)) {
                result = VirtualFSResult::Cancelled;
                break;
            }
        }

        if (PathMatchesAnyTarget(entryPath, targets)) {
            continue;
        }

        if (!mz_zip_writer_add_from_zip_reader(&dst, &src, i)) {
            pImpl->lastError = mz_zip_get_error_string(mz_zip_get_last_error(&dst));
            result = VirtualFSResult::WriteError;
            break;
        }
    }

    if (result == VirtualFSResult::Ok &&
        !mz_zip_writer_finalize_archive(&dst)) {
        pImpl->lastError = mz_zip_get_error_string(mz_zip_get_last_error(&dst));
        result = VirtualFSResult::WriteError;
    }

    mz_zip_writer_end(&dst);
    mz_zip_reader_end(&src);
    // Closing flushes what is still buffered. A disk that fills up here must
    // fail the rewrite: miniz closed its own file and ignored the answer, so
    // a cut-off archive could be renamed over the original.
    if (std::fclose(dstFile) != 0 && result == VirtualFSResult::Ok) {
        pImpl->lastError = "Failed to write " + tempPath;
        result = VirtualFSResult::WriteError;
    }
    std::fclose(srcFile);
    return result;
#else
    (void)targets; (void)tempPath; (void)progressCallback;
    return VirtualFSResult::NotSupported;
#endif
}

VirtualFSResult VirtualFSLibArchiveProvider::DeleteEntriesGeneric(
    const std::vector<std::string>& targets,
    const std::string& tempPath,
    VirtualFSProgressCallback progressCallback) {

    // Rewrites land on a real file (temp file + rename); an archive opened
    // from memory has no such file to replace.
    if (pImpl->memoryData) {
        pImpl->lastError = "Cannot modify an archive opened from memory";
        return VirtualFSResult::NotSupported;
    }

    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* in = pImpl->NewReadHandle();
    if (!in) {
        return VirtualFSResult::ReadError;
    }

    struct archive* out = archive_write_new();
    ConfigureWriteFormat(out, pImpl->archivePath);

    if (!pImpl->openOptions.password.empty()) {
        std::string ext = pImpl->archivePath;
        size_t dotPos = ext.rfind('.');
        if (dotPos != std::string::npos) ext = ext.substr(dotPos + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == "zip") {
            archive_write_set_passphrase(out, pImpl->openOptions.password.c_str());
            archive_write_set_options(out, "zip:encryption=aes256");
        }
    }

    if (archive_write_open_filename(out, tempPath.c_str()) != ARCHIVE_OK) {
        pImpl->lastError = ErrorText(out);
        archive_read_free(in);
        archive_write_free(out);
        return VirtualFSResult::WriteError;
    }

    VirtualFSProgress progress;
    progress.totalFiles = pImpl->entryCache.size();
    progress.grandTotalBytes = pImpl->archiveInfo.uncompressedSize;

    struct archive_entry* entry;
    VirtualFSResult result = VirtualFSResult::Ok;

    while (NextHeader(in, &entry)) {
        std::string entryPath = NormalizeInternalPath(EntryPathUtf8(in, entry));

        if (progressCallback) {
            progress.currentFile = entryPath;
            progress.filesProcessed++;
            progress.UpdatePercent();
            if (!progressCallback(progress)) {
                result = VirtualFSResult::Cancelled;
                break;
            }
        }

        if (PathMatchesAnyTarget(entryPath, targets)) {
            if (!SkipEntryData(in)) {
                pImpl->lastError = ErrorText(in, ("Failed to read past " + entryPath).c_str());
                result = VirtualFSResult::ReadError;
                break;
            }
            continue;
        }

        if (archive_write_header(out, entry) != ARCHIVE_OK) {
            pImpl->lastError = ErrorText(out);
            result = VirtualFSResult::WriteError;
            break;
        }

        const void* buff;
        size_t size;
        la_int64_t offset;
        la_int64_t written = 0;
        int r;

        while ((r = archive_read_data_block(in, &buff, &size, &offset)) == ARCHIVE_OK) {
            // Sparse entries report holes as offset jumps; fill them with
            // zeros since a plain write archive has no seek support.
            if (offset > written) {
                static const char zeros[8192] = {0};
                la_int64_t gap = offset - written;
                while (gap > 0) {
                    size_t chunk = static_cast<size_t>(
                        std::min<la_int64_t>(gap, sizeof(zeros)));
                    if (archive_write_data(out, zeros, chunk) < 0) {
                        pImpl->lastError = ErrorText(out);
                        result = VirtualFSResult::WriteError;
                        break;
                    }
                    gap -= static_cast<la_int64_t>(chunk);
                }
                if (result != VirtualFSResult::Ok) break;
                written = offset;
            }
            if (size > 0 && archive_write_data(out, buff, size) < 0) {
                pImpl->lastError = ErrorText(out);
                result = VirtualFSResult::WriteError;
                break;
            }
            written += static_cast<la_int64_t>(size);
            progress.totalBytes += size;
        }

        if (result == VirtualFSResult::Ok && r != ARCHIVE_EOF && r != ARCHIVE_OK) {
            pImpl->lastError = ErrorText(in);
            result = VirtualFSResult::ReadError;
        }
        if (result != VirtualFSResult::Ok) break;
    }

    if (archive_write_close(out) != ARCHIVE_OK && result == VirtualFSResult::Ok) {
        pImpl->lastError = ErrorText(out);
        result = VirtualFSResult::WriteError;
    }
    archive_write_free(out);
    archive_read_free(in);

    return result;
}

// ============================================================================
// UTILITY
// ============================================================================

bool VirtualFSLibArchiveProvider::Validate() {
    if (!pImpl->isOpen) return false;
    
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* a = pImpl->NewReadHandle();
    if (!a) {
        return false;
    }
    
    struct archive_entry* entry;
    bool valid = true;
    
    while (NextHeader(a, &entry)) {
        if (!SkipEntryData(a)) {
            valid = false;
            break;
        }
    }
    
    archive_read_free(a);
    return valid;
}

VirtualFSResult VirtualFSLibArchiveProvider::Test(VirtualFSProgressCallback progressCallback) {
    if (!pImpl->isOpen) return VirtualFSResult::ArchiveNotOpen;
    
    Utf8LocaleScope utf8Names;   // see ENTRY NAME ENCODING
    struct archive* a = pImpl->NewReadHandle();
    if (!a) {
        return VirtualFSResult::ReadError;
    }
    
    VirtualFSProgress progress;
    progress.totalFiles = pImpl->entryCache.size();
    
    struct archive_entry* entry;
    VirtualFSResult result = VirtualFSResult::Ok;
    
    while (NextHeader(a, &entry)) {
        if (progressCallback) {
            progress.currentFile = EntryPathUtf8(a, entry);
            progress.filesProcessed++;
            progress.UpdatePercent();
            
            if (!progressCallback(progress)) {
                result = VirtualFSResult::Cancelled;
                break;
            }
        }
        
        const void* buff;
        size_t size;
        la_int64_t offset;
        
        int got;
        while ((got = archive_read_data_block(a, &buff, &size, &offset)) == ARCHIVE_OK) {
            progress.totalBytes += size;
        }
        // The test's whole point: an entry that does not read is a damaged
        // archive. It also ends the walk - see ExtractAll.
        if (got != ARCHIVE_EOF) {
            pImpl->lastError = ErrorText(a);
            result = VirtualFSResult::ArchiveCorrupt;
            break;
        }
    }
    
    archive_read_free(a);
    return result;
}

std::string VirtualFSLibArchiveProvider::GetLastError() const {
    return pImpl->lastError;
}

void VirtualFSLibArchiveProvider::ConfigureWriteFormat(
    void* writeArchivePtr, const std::string& archivePath) {

    struct archive* writeArchive = static_cast<struct archive*>(writeArchivePtr);

    // Determine the archive format and compression filter from the file name.
    // Compound extensions such as ".tar.gz" / ".tar.bz2" must be recognised in
    // full: inspecting only the final token ("gz") would select the ZIP format
    // and then bolt a gzip filter onto it, producing a corrupt archive. Match
    // the longest known suffix first, then fall back to the single-token map.
    std::string lowerPath = archivePath;
    std::transform(lowerPath.begin(), lowerPath.end(), lowerPath.begin(), ::tolower);
    auto hasSuffix = [&lowerPath](const std::string& suffix) {
        return lowerPath.size() >= suffix.size() &&
               lowerPath.compare(lowerPath.size() - suffix.size(),
                                 suffix.size(), suffix) == 0;
    };

    std::string ext = lowerPath;
    size_t dotPos = ext.rfind('.');
    if (dotPos != std::string::npos) ext = ext.substr(dotPos + 1);

    enum class WriteFilter { NoFilter, Gzip, BZip2, XZ, Zstd, LZ4 };
    int format;
    WriteFilter filter;

    if (hasSuffix(".tar.gz") || hasSuffix(".tgz")) {
        format = ARCHIVE_FORMAT_TAR_PAX_RESTRICTED; filter = WriteFilter::Gzip;
    } else if (hasSuffix(".tar.bz2") || hasSuffix(".tbz2") || hasSuffix(".tbz")) {
        format = ARCHIVE_FORMAT_TAR_PAX_RESTRICTED; filter = WriteFilter::BZip2;
    } else if (hasSuffix(".tar.xz") || hasSuffix(".txz")) {
        format = ARCHIVE_FORMAT_TAR_PAX_RESTRICTED; filter = WriteFilter::XZ;
    } else if (hasSuffix(".tar.zst") || hasSuffix(".tzst")) {
        format = ARCHIVE_FORMAT_TAR_PAX_RESTRICTED; filter = WriteFilter::Zstd;
    } else if (hasSuffix(".tar.lz4")) {
        format = ARCHIVE_FORMAT_TAR_PAX_RESTRICTED; filter = WriteFilter::LZ4;
    } else {
        format = GetLibArchiveFormat(ext);
        // Standalone compressed streams keep their zip-family/default format but
        // still receive the matching filter.
        if      (ext == "gz")                   filter = WriteFilter::Gzip;
        else if (ext == "bz2")                  filter = WriteFilter::BZip2;
        else if (ext == "xz")                   filter = WriteFilter::XZ;
        else if (ext == "zst" || ext == "zstd") filter = WriteFilter::Zstd;
        else if (ext == "lz4")                  filter = WriteFilter::LZ4;
        else                                    filter = WriteFilter::NoFilter;
    }

    archive_write_set_format(writeArchive, format);
    switch (filter) {
        case WriteFilter::Gzip:  archive_write_add_filter_gzip(writeArchive);  break;
        case WriteFilter::BZip2: archive_write_add_filter_bzip2(writeArchive); break;
        case WriteFilter::XZ:    archive_write_add_filter_xz(writeArchive);    break;
        case WriteFilter::Zstd:  archive_write_add_filter_zstd(writeArchive);  break;
        case WriteFilter::LZ4:   archive_write_add_filter_lz4(writeArchive);   break;
        case WriteFilter::NoFilter:  break;
    }
}

VirtualFSResult VirtualFSLibArchiveProvider::ApplyArchiveWriteOptions(
    void* writeArchivePtr, const VirtualFSOpenOptions& options) {
    auto* writeArchive = static_cast<struct archive*>(writeArchivePtr);
    const VirtualFSArchiveWriteOptions& tuning = options.archiveWrite;

    // The TAR header layout; ConfigureWriteFormat chose restricted pax.
    if ((archive_format(writeArchive) & ARCHIVE_FORMAT_BASE_MASK) == ARCHIVE_FORMAT_TAR) {
        switch (tuning.tarFormat) {
            case VirtualFSTarFormat::Gnu:
                archive_write_set_format(writeArchive, ARCHIVE_FORMAT_TAR_GNUTAR);
                break;
            case VirtualFSTarFormat::Ustar:
                archive_write_set_format(writeArchive, ARCHIVE_FORMAT_TAR_USTAR);
                break;
            case VirtualFSTarFormat::Pax:
                break;
        }
    }

    // What to compress with. ZIP and 7-Zip choose per archive, and are asked
    // for the method by libarchive's name for it - what a libarchive does
    // not write (ZIP beyond store and deflate before 3.8) it refuses, and the
    // archive is not made. A TAR, or a single compressed stream, is
    // compressed by what its extension names; a method saying otherwise
    // would write a file whose name lies about it, so that is refused too.
    const VirtualFSCompressionMethod method = options.compressionMethod;
    const int formatBase = archive_format(writeArchive) & ARCHIVE_FORMAT_BASE_MASK;
    if (method != VirtualFSCompressionMethod::Auto) {
        using M = VirtualFSCompressionMethod;
        const std::string methodName = VirtualFSCompressionMethodToString(method);
        const char* formatModule = nullptr;
        const char* libraryName = nullptr;
        if (formatBase == ARCHIVE_FORMAT_ZIP) {
            formatModule = "zip";
            switch (method) {
                case M::Store:   libraryName = "store";   break;
                case M::Deflate: libraryName = "deflate"; break;
                case M::BZip2:   libraryName = "bzip2";   break;
                case M::LZMA:    libraryName = "lzma";    break;
                case M::LZMA2:                            // ZIP holds LZMA2 as xz
                case M::XZ:      libraryName = "xz";      break;
                case M::Zstd:    libraryName = "zstd";    break;
                default:         break;   // Deflate64, PPMd, LZ4, Brotli: no ZIP writer has them
            }
        } else if (formatBase == ARCHIVE_FORMAT_7ZIP) {
            formatModule = "7zip";
            switch (method) {
                case M::Store:   libraryName = "store";   break;
                case M::Deflate: libraryName = "deflate"; break;
                case M::BZip2:   libraryName = "bzip2";   break;
                case M::LZMA:    libraryName = "lzma1";   break;
                case M::LZMA2:                            // 7-Zip's xz is LZMA2
                case M::XZ:      libraryName = "lzma2";   break;
                case M::PPMd:    libraryName = "ppmd";    break;
                default:         break;
            }
        }
        if (formatModule) {
            if (!libraryName ||
                archive_write_set_format_option(writeArchive, formatModule, "compression",
                                                libraryName) != ARCHIVE_OK) {
                pImpl->lastError = std::string(formatBase == ARCHIVE_FORMAT_ZIP ? "ZIP" : "7-Zip") +
                        " cannot be written with " + methodName +
                        " by this build's libarchive";
                return VirtualFSResult::NotSupported;
            }
        } else {
            // The compressor the extension chose (none for a plain .tar).
            bool agrees = false;
            switch (archive_filter_code(writeArchive, 0)) {
                case ARCHIVE_FILTER_GZIP:  agrees = method == M::Deflate; break;
                case ARCHIVE_FILTER_BZIP2: agrees = method == M::BZip2;   break;
                case ARCHIVE_FILTER_XZ:    agrees = method == M::XZ || method == M::LZMA2; break;
                case ARCHIVE_FILTER_ZSTD:  agrees = method == M::Zstd;    break;
                case ARCHIVE_FILTER_LZ4:   agrees = method == M::LZ4;     break;
                default:                   agrees = method == M::Store;   break;
            }
            if (!agrees) {
                pImpl->lastError = "The extension of " + pImpl->archivePath +
                        " decides how it is compressed; " + methodName +
                        " does not match it";
                return VirtualFSResult::NotSupported;
            }
        }
    }

    // How hard to compress: archiveWrite.filterLevel when it names one, else
    // the compressionLevel preset. Normal - the default - leaves every
    // library at its own default, so an archive nobody asked to tune is the
    // one it always was.
    const VirtualFSCompressionLevel preset = options.compressionLevel;
    const bool tunePreset = preset != VirtualFSCompressionLevel::Normal;

    // ZIP and 7-Zip compress inside the format, and take the preset as the
    // format's own 0-9 level (Store: no compression at all - unless a method
    // was asked for, which the level then only tunes). libarchive's ZIP
    // writer reads any level but 0 as "deflate", which would undo a stored
    // or other method, so a ZIP with a method other than Deflate keeps it at
    // that method's default level.
    const bool zipLevelUndoesMethod = formatBase == ARCHIVE_FORMAT_ZIP &&
            method != VirtualFSCompressionMethod::Auto &&
            (method != VirtualFSCompressionMethod::Deflate ||
             preset == VirtualFSCompressionLevel::Store);
    if (tunePreset && !zipLevelUndoesMethod &&
        (formatBase == ARCHIVE_FORMAT_ZIP || formatBase == ARCHIVE_FORMAT_7ZIP)) {
        const char* formatModule = formatBase == ARCHIVE_FORMAT_ZIP ? "zip" : "7zip";
        if (preset == VirtualFSCompressionLevel::Store &&
            method == VirtualFSCompressionMethod::Auto) {
            archive_write_set_format_option(writeArchive, formatModule,
                                            "compression", "store");
        } else {
            archive_write_set_format_option(writeArchive, formatModule, "compression-level",
                    std::to_string(GetLibArchiveCompressionLevel(preset)).c_str());
        }
    }

    // The stream compressor. libarchive takes its options by the filter's
    // module name; one it does not know (an older libarchive without zstd's
    // "long") is refused with a warning and the archive is written without it.
    const char* module = nullptr;
    int minLevel = 1, maxLevel = 9;
    bool threaded = false;
    switch (archive_filter_code(writeArchive, 0)) {
        case ARCHIVE_FILTER_GZIP:  module = "gzip";  minLevel = 0; break;
        case ARCHIVE_FILTER_BZIP2: module = "bzip2"; break;
        case ARCHIVE_FILTER_XZ:    module = "xz";    minLevel = 0; threaded = true; break;
        case ARCHIVE_FILTER_ZSTD:  module = "zstd";  maxLevel = 22; threaded = true; break;
        case ARCHIVE_FILTER_LZ4:   module = "lz4";   break;
        default: module = nullptr; break;   // uncompressed, or a format with its own codec
    }
    if (!module) {
        archive_clear_error(writeArchive);
        return VirtualFSResult::Ok;
    }
    int level = -1;
    if (tuning.filterLevel >= 0) {
        level = tuning.filterLevel;
    } else if (tunePreset) {
        // Zstandard counts to 22, not 9: the preset is spread over its own
        // scale (19 is the top of the ordinary range, 22 needs ultra memory).
        if (std::strcmp(module, "zstd") == 0) {
            switch (preset) {
                case VirtualFSCompressionLevel::Store:
                case VirtualFSCompressionLevel::Fastest: level = 1;  break;
                case VirtualFSCompressionLevel::Fast:    level = 2;  break;
                case VirtualFSCompressionLevel::Good:    level = 9;  break;
                case VirtualFSCompressionLevel::Best:    level = 19; break;
                case VirtualFSCompressionLevel::Ultra:   level = 22; break;
                default: break;
            }
        } else {
            level = GetLibArchiveCompressionLevel(preset);
        }
    }
    if (level >= 0) {
        level = std::clamp(level, minLevel, maxLevel);
        archive_write_set_filter_option(writeArchive, module, "compression-level",
                                        std::to_string(level).c_str());
    }
    if (threaded && tuning.threads != 1) {
        int threads = tuning.threads;
        if (threads <= 0) threads = static_cast<int>(std::thread::hardware_concurrency());
        if (threads < 1) threads = 1;
        archive_write_set_filter_option(writeArchive, module, "threads",
                                        std::to_string(threads).c_str());
    }
    if (archive_filter_code(writeArchive, 0) == ARCHIVE_FILTER_ZSTD &&
        tuning.zstdLongWindowLog > 0) {
        const int windowLog = std::clamp(tuning.zstdLongWindowLog, 10, 31);
        archive_write_set_filter_option(writeArchive, module, "long",
                                        std::to_string(windowLog).c_str());
    }
    archive_clear_error(writeArchive);   // a refused tuning option is not a failure
    return VirtualFSResult::Ok;
}

int VirtualFSLibArchiveProvider::GetLibArchiveFormat(const std::string& ext) {
    if (ext == "zip" || ext == "cbz" || ext == "jar" || ext == "apk" ||
        ext == "docx" || ext == "xlsx" || ext == "pptx" || ext == "epub") {
        return ARCHIVE_FORMAT_ZIP;
    } else if (ext == "7z") {
        return ARCHIVE_FORMAT_7ZIP;
    } else if (ext == "tar" || ext == "tgz" || ext == "tbz" || ext == "txz") {
        return ARCHIVE_FORMAT_TAR_PAX_RESTRICTED;
    } else if (ext == "cpio") {
        return ARCHIVE_FORMAT_CPIO;
    } else if (ext == "ar" || ext == "a" || ext == "deb") {
        return ARCHIVE_FORMAT_AR_BSD;
    } else if (ext == "iso") {
        return ARCHIVE_FORMAT_ISO9660;
    }
    
    return ARCHIVE_FORMAT_ZIP;
}

int VirtualFSLibArchiveProvider::GetLibArchiveFilter(VirtualFSCompressionMethod method) {
    switch (method) {
        case VirtualFSCompressionMethod::Store: return ARCHIVE_FILTER_NONE;
        case VirtualFSCompressionMethod::Deflate: return ARCHIVE_FILTER_GZIP;
        case VirtualFSCompressionMethod::BZip2: return ARCHIVE_FILTER_BZIP2;
        case VirtualFSCompressionMethod::LZMA:
        case VirtualFSCompressionMethod::LZMA2: return ARCHIVE_FILTER_LZMA;
        case VirtualFSCompressionMethod::XZ: return ARCHIVE_FILTER_XZ;
        case VirtualFSCompressionMethod::Zstd: return ARCHIVE_FILTER_ZSTD;
        case VirtualFSCompressionMethod::LZ4: return ARCHIVE_FILTER_LZ4;
        default: return ARCHIVE_FILTER_NONE;
    }
}

int VirtualFSLibArchiveProvider::GetLibArchiveCompressionLevel(VirtualFSCompressionLevel level) {
    switch (level) {
        case VirtualFSCompressionLevel::Store: return 0;
        case VirtualFSCompressionLevel::Fastest: return 1;
        case VirtualFSCompressionLevel::Fast: return 3;
        case VirtualFSCompressionLevel::Normal: return 5;
        case VirtualFSCompressionLevel::Good: return 7;
        case VirtualFSCompressionLevel::Best:
        case VirtualFSCompressionLevel::Ultra: return 9;
        default: return 5;
    }
}

VirtualFSResult RegisterLibArchiveProvider() {
    return VirtualFSManager::Instance().RegisterProvider(CreateLibArchiveProvider());
}

} // namespace VirtualFS

#endif // VIRTUALFS_HAS_LIBARCHIVE
