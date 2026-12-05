<!-- Generated from VirtualFS/README.md by scripts/generate_llms_txt.py; edit that file, then rerun the script. -->
# VirtualFS

**Unified virtual file system layer for ULTRA OS.**
Sibling of `UltraCanvas` (UI), `UltraNet` (networking), and `UltraAI` (AI capabilities).

VirtualFS gives every ULTRA OS app a single, transparent interface
for accessing files inside archives — ZIP, 7z, TAR, RAR, ISO, CAB,
and 40+ other formats — as if they were regular folders, with a
plugin architecture for format extensions.

> Status: Public API specified in the master registry. Implementation
> complete for core providers; this overview reflects what apps and
> other ULTRA OS modules can rely on.

---

## Why it exists

Archive handling is exactly the kind of concern an OS owns once:
format detection, decompression, entry caching, password handling,
nested archive traversal, progress reporting, streaming extraction.
Without a shared module, every UltraCanvas app and every file manager
would re-implement the same plumbing — and inevitably get the edge
cases wrong.

VirtualFS centralises that plumbing behind a stable C-style API
(`VirtualFS_*` free functions + opaque handles) backed by
**libarchive** for the core, with optional **libmspack** (CHM/LIT),
**wimlib** (WIM), and direct **zlib/zstd/lz4** for raw compression.

---

## Formats at a glance

### Core (Tier 1, via libarchive)

| Category | Formats | Extensions |
|---|---|---|
| General | ZIP, 7-Zip | `.zip`, `.7z`, `.cbz`, `.cbr` |
| TAR family | TAR, GZIP, BZIP2, XZ, LZMA, Zstd | `.tar`, `.tgz`, `.txz`, `.tar.zst` |
| Microsoft | CAB (LZX, MS-ZIP, Quantum) | `.cab` |
| Disc images | ISO 9660, UDF | `.iso`, `.udf` |
| Unix/Linux | CPIO, AR, DEB, RPM | `.cpio`, `.deb`, `.rpm` |
| App bundles | JAR, APK, IPA, EPUB, Office XML | `.jar`, `.apk`, `.epub`, `.docx` |
| RAR | RAR v4/v5 (read-only) | `.rar`, `.cbr` |

### Plugin-supplied (Tier 2/3)

`CHM`, `LIT`, `WIM`, `NSIS`, `InnoSetup`, `SquashFS`, `CramFS`,
`ZPAQ`, `ACE`. Each is added through the `IVirtualFSProvider`
interface in `VirtualFS/VirtualFSProvider.h`.

---

## Compression algorithms

| Algorithm | Type | Speed | Ratio | Use case |
|---|---|---|---|---|
| Deflate | `VirtualFSCompressionMethod::Deflate` | Fast | Good | ZIP default |
| GZIP | `UCVFSCompressionType::GZIP` (bridge) | Fast | Good | Web, HTTP |
| BZip2 | `VirtualFSCompressionMethod::BZip2` | Slow | Better | Legacy TAR |
| LZMA/LZMA2 | `VirtualFSCompressionMethod::LZMA2` | Slow | Best | 7-Zip, XZ |
| **Zstandard** | `VirtualFSCompressionMethod::Zstd` | Very fast | Excellent | **Recommended** |
| LZ4 | `VirtualFSCompressionMethod::LZ4` | Fastest | Moderate | Real-time |
| LZX | `UCVFSCompressionType::LZX` (bridge) | Moderate | Good | CAB, CHM, WIM |
| Brotli | `VirtualFSCompressionMethod::Brotli` | Moderate | Excellent | Web content |

### Raw buffer compression (no archive container)

`VirtualFSCompression.h` exposes the compression codecs directly for
modules that need a compress/decompress primitive without an archive
container — e.g. the UltraWeb bundler compressing `.ucpkg` section
payloads, or FileLoader transparently decompressing `.gz`/`.zst`/`.lz4`
content on load:

```cpp
#include <VirtualFS/VirtualFSCompression.h>
using namespace VirtualFS;

std::vector<uint8_t> compressed;
VirtualFS_CompressBuffer(input, compressed, VirtualFSCompressionMethod::LZ4);

std::vector<uint8_t> restored;
VirtualFS_DecompressBuffer(compressed, restored);   // method auto-detected
```

Supported methods: `Store`, `Deflate` (zlib/gzip), `Zstd`, `LZ4`
(standard LZ4 frame format, interoperable with any LZ4F decoder), and
`Brotli` — each available only when the matching `VIRTUALFS_USE_*`
option is enabled; query with `VirtualFS_IsCompressionMethodAvailable()`.
`VirtualFS_DetectCompressionMethod()` identifies a stream by its magic
bytes (Brotli excepted — it has none).

**What a stream says about its size is not believed.** A compressed stream
(and an archive entry's header) announces how large its content is, and a few
bytes can announce exabytes - or honestly unpack to gigabytes. So the output
buffer of `VirtualFS_DecompressBuffer`, of the bridge's `Decompress*`
functions and of a provider's `ReadFile` grows with the bytes that actually
arrive, and stops at a process-wide limit:

```cpp
uint64_t limit = VirtualFS_GetMaxInMemoryBytes();   // 2 GiB (512 MiB on 32-bit)
VirtualFS_SetMaxInMemoryBytes(256u << 20);          // 0 restores the default

// One call with a limit of its own (it can lower the process limit, not raise it):
VirtualFS_DecompressBuffer(compressed, restored, VirtualFSCompressionMethod::Auto, 0, 64u << 20);
```

Beyond it `VirtualFS_DecompressBuffer` and `ReadFile` answer
`VirtualFSResult::OutOfMemory` (the bridge returns `false`) and leave the
output empty. Unpacking to disk (`ExtractAll`, `ExtractFile`) streams and is
not limited by it. A caller that reads files it did not make - a viewer, a
mail client - can lower the limit to what it is prepared to hold;
`UltraCanvasFileLoader::SetMaxDecompressedBytes` does that for `LoadFile`'s
transparent decompression alone.

Note on the UltraCanvas bridge: `UCVFSBridge::LZ4Compress` (in
`UltraCanvasVirtualFSBridge`) predates this API and emits the LZ4
*block* format, which has no header and is **not** readable by frame
decoders — the two LZ4 outputs are not interchangeable. New code and
anything crossing a process or network boundary (e.g. `.ucpkg`) should
use this frame-format API; migrating the bridge to delegate here is a
planned cleanup.

---

## Architecture

```
App / Module (UltraCanvas, FileDialog, Texter, UltraFiler, ...)
  │
  ├─► VirtualFS_ListDirectory / ReadFile / ExtractAll / CreateArchive
  │     │
  │     ├─► VirtualFSManager                    (singleton, caching)
  │     │     │
  │     │     ├─► VirtualFSPath                 (path parsing, archive detection)
  │     │     │
  │     │     └─► IVirtualFSProvider            (format handlers)
  │     │           ├─► VirtualFSLibArchiveProvider  (ZIP, 7z, TAR, CAB, ...)
  │     │           ├─► VirtualFSCHMProvider         (CHM via libmspack)
  │     │           └─► VirtualFSWIMProvider         (WIM via wimlib)
  │     │
  │     └─► Platform glue                       (Linux / Win / Mac / UltraOS)
  │
  └─► UltraCanvasVirtualFSBridge                (UltraCanvas integration)
```

* Single C-style entrypoint surface (`VirtualFS_*`).
* `VirtualFSResult` for every operation — explicit error codes with
  human-readable messages.
* Transparent nested archive support (`/backup.zip/docs/report.7z/data.csv`)
  — the inner archive is opened straight from memory, so nothing is
  written to the temp directory (see *Nested archives* below).
* Password callbacks for encrypted archives.
* Progress callbacks for extraction/creation with cancellation.
* Entry caching for performance on repeated access.

---

## Quick examples

```cpp
#include <VirtualFS/VirtualFS.h>
using namespace VirtualFS;

// Initialize
VirtualFS_Initialize();

// List contents of a ZIP as if it were a folder
auto entries = VirtualFS_ListDirectory("/home/user/archive.zip");
for (const auto& entry : entries) {
    std::cout << entry.name << " (" << entry.size << " bytes)\n";
}

// Read file from inside archive — decompression is automatic
std::vector<uint8_t> data;
VirtualFS_ReadFile("/home/user/archive.zip/docs/readme.txt", data);

// Nested archives work transparently
VirtualFS_ReadFile("/backup.tar.gz/project.zip/src/main.cpp", data);
```

```cpp
// Extract entire archive with progress
VirtualFS_ExtractAll("/home/user/backup.7z", "/tmp/extracted",
    VirtualFSExtractOptions::Default(),
    [](const VirtualFSProgress& p) {
        std::cout << p.percentComplete << "% " << p.currentFile << "\n";
        return true;  // continue (return false to cancel)
    });
```

```cpp
// Create new archive
VirtualFS_CreateArchive("/home/user/new.zip",
    {"/home/user/docs", "/home/user/images"},
    VirtualFSOpenOptions::Default());
```

```cpp
// Create a .tar.xz the way `tar --format=gnu --exclude=.git -cf - src | xz -9 -T0` would
VirtualFSOpenOptions options = VirtualFSOpenOptions::ForCreating();
options.archiveWrite.filterLevel = 9;      // the compressor's own level
options.archiveWrite.threads = 0;          // xz / zstd: one thread per core
options.archiveWrite.tarFormat = VirtualFSTarFormat::Gnu;
options.archiveWrite.excludePatterns = {".git", "*.tmp", "build/*.o"};
VirtualFS_CreateArchive("/home/user/src.tar.xz", {"/home/user/src"}, options);
```

`VirtualFSOpenOptions::archiveWrite` (`VirtualFSArchiveWriteOptions`) tunes
what `CreateArchive` writes: the level of the stream compressor of a
`.tar.gz` / `.bz2` / `.xz` / `.zst` / `.lz4` (`filterLevel`; -1 takes the
`compressionLevel` preset, which ZIP and 7-Zip follow too and whose `Normal`
leaves every library at its default), the worker threads of xz and Zstandard (`threads`, 0 for
one per core), Zstandard's long-distance window (`zstdLongWindowLog`, 27 =
`--long=27`), the TAR header layout (`tarFormat`: pax, GNU or ustar), and
what is stored of each file - its own modification time, permission bits
and owner (`keepTimestamps`, `keepPermissions`, `keepOwner`), a symbolic
link as a link or as what it points to (`storeSymlinks`), and the names
left out of a packed folder (`excludePatterns`, `*` / `?`, case ignored,
matched against the path below the folder when the pattern holds a `/`).
By default each file keeps its time and permissions, its owner is left
out, links stay links, and the compressor runs at its default level on one
thread. File content is streamed, never read into memory whole.

`VirtualFSOpenOptions::compressionMethod` picks what a ZIP or 7-Zip is
compressed with (`Auto`: Deflate and LZMA, the libraries' defaults). ZIP
takes `Store` and `Deflate` - and `BZip2`, `LZMA`, `XZ` and `Zstd` where
libarchive is 3.8 or newer - and 7-Zip takes `Store`, `Deflate`, `BZip2`,
`LZMA`, `LZMA2` and `PPMd`. A TAR is compressed by what its extension names,
so the only method it accepts is that one (`Store` for a plain `.tar`). A
method that cannot be written is refused with `NotSupported` and no file,
never quietly replaced by another.

Reading follows the symbolic links inside an archive
(`VirtualFSOpenOptions::followSymlinks`, on by default), as a disk does:
`ReadFile` on a link reads its target, `ListDirectory` on a link to a folder
lists that folder (under the link's path), and a path may pass through linked
folders. `GetInfo` and `Exists` still describe a link as the link it is. A
link that points out of the archive - an absolute target, or one climbing
above its root - is never followed, nor is a dangling one or a circle; such
a link reads as itself, which is empty. Off, every link is just an entry.

```cpp
// UltraCanvas integration — drop-in compression
#include <UltraCanvasVirtualFSBridge.h>
using namespace UltraCanvas;

// Compress data with Zstandard (recommended)
std::vector<uint8_t> compressed;
UCVFSBridge::ZstdCompress(rawData, compressed, 3);

// Decompress
std::vector<uint8_t> decompressed;
UCVFSBridge::ZstdDecompress(compressed, decompressed);

// Auto-detect format and decompress
UCVFSBridge::DecompressAuto(unknownData, decompressed);
```

---

## Nested archives

Reading `/backup.zip/bundle/inner.7z/docs/report.txt` requires opening
`inner.7z` while it is still inside `backup.zip`. VirtualFS reads the inner
archive's bytes from the outer provider and hands them straight to the
provider that will open it, via
`IVirtualFSProvider::OpenFromMemory()`:

```cpp
// Providers that can work from a buffer advertise it:
if (HasCapability(provider->GetCapabilities(),
                  VirtualFSCapability::MemoryOpen)) {
    auto bytes = std::make_shared<std::vector<uint8_t>>(std::move(data));
    provider->OpenFromMemory(bytes, "/backup.zip/bundle/inner.7z");
}
```

The libarchive provider implements this over `archive_read_open_memory()`,
so **the nested archive never touches the disk**. This matters most when the
outer archive is password-protected: the decrypted inner archive would
otherwise sit in the temp directory as plaintext.

A provider that can only open a real path simply does not override
`OpenFromMemory()` — the default returns `NotSupported` and
`VirtualFSManager` falls back to extracting a temp file, as before. The
buffer is held for the whole open span, because libarchive streams are
forward-only and every operation reopens the archive.

**Limitation:** an archive opened from memory cannot be modified. Write
operations rewrite the archive through a temp file and rename, which needs a
real path, so `AddFile()`/`Delete()`/`DeleteEntries()` on a memory-opened
archive return `NotSupported`.

---

## RAM discs

`VirtualFSRamDisk.h` provisions an **OS-visible** RAM disc: a real mount
point that `fopen()`, other processes and the platform file manager can all
reach. VirtualFS does not implement a filesystem to do this - that would
mean shipping a kernel driver - it drives the facility each platform already
provides.

```cpp
#include <VirtualFS/VirtualFSRamDisk.h>

VirtualFSRamDisk disk;
if (VirtualFS_CreateRamDisk("scratch", 256 * 1024 * 1024, disk)
        == VirtualFSResult::Ok) {

    // A real path: any process, any API, not just VirtualFS_*
    std::ofstream out(disk.mountPath + "/frame.raw", std::ios::binary);

    // Send VirtualFS's own temp files there too
    VirtualFS_UseRamDiskForTemp(disk);

    VirtualFS_DestroyRamDisk(disk);   // contents go with it
}
```

| Platform | Mechanism | True RAM? | Privileges | Sizing |
|---|---|---|---|---|
| Linux | `/dev/shm` (tmpfs) | Yes | None | Advisory¹ |
| macOS | `hdiutil attach ram://` + `diskutil erasevolume` | Yes | None | Exact |
| Windows | ImDisk driver, when installed | Yes | **Admin** | Exact |
| Windows | `%TEMP%` + wipe on destroy | **No** | None | Advisory |

¹ `/dev/shm` is one shared tmpfs with one global limit; a private quota
needs root. `capacityBytes` reports the space actually free there.

### Windows has no built-in RAM disc

Every real option on Windows is a third-party kernel driver. Rather than
depend on one, the back end **detects** ImDisk and falls back to an ordinary
`%TEMP%` directory when it is absent or the process is not elevated.

That fallback is **not RAM** - it is real storage, wiped on destroy. The
backing is always reported, never silently substituted:

```cpp
if (!disk.IsTrueRam()) {
    // Windows without ImDisk: bytes will reach persistent storage.
    // Refuse to put decrypted content here, or warn the user.
}
```

Check `VirtualFS_IsTrueRamDiskAvailable()` before creating anything if the
distinction matters, so you can warn up front rather than after the fact.

That question - `VirtualFS_GetPreferredRamDiskBacking()` is the same one - is
put to the system **once per process** and the answer kept: on Windows it
launches `where imdisk` and on macOS `command -v hdiutil` through a shell,
which takes seconds on a loaded machine. An application with a user interface
asks the first time from a background thread at start-up, and every later
call, on any thread, answers at once (a call made while the probe still runs
waits for its answer rather than probing again). A driver installed while the
process runs is seen at the next start.

A disc's name is at most **23 characters on Windows** (64 elsewhere;
`VirtualFS_GetMaxRamDiskNameLength()` says which). A drive letter carries no
name, so an ImDisk disc keeps it in its NTFS volume label - that is how
`VirtualFS_ListRamDisks()` finds it again - and a label holds 32 characters,
nine of them the `ultravfs-` prefix. The fallback directory takes the same
limit, so a name does not work on one machine and fail on the next only
because ImDisk is installed there. The label is read from local fixed,
removable and RAM drives on D: to Z: only: a mapped network drive whose
server is away, or an empty CD drive, would otherwise hold every listing for
as long as Windows takes to give up, and neither can carry an ImDisk disc.

### Privacy and lifetime

Discs are private to the calling user - mode `0700` on POSIX, an ACL
granting only the current user on Windows. A disc does not survive a reboot,
and usually not a crash of the creating process either. `VirtualFS_ListRamDisks()`
finds discs left behind by a process that died before destroying them, which
makes a start-up sweep possible:

```cpp
for (auto& stale : VirtualFS_ListRamDisks()) {
    VirtualFS_DestroyRamDisk(stale);
}
```

**Never put the only copy of anything on a RAM disc.**

---

## Module layout

```
VirtualFS/
├── include/
│   ├── VirtualFS.h              (main public header)
│   ├── VirtualFSTypes.h         (enums, structs, callbacks)
│   ├── VirtualFSPath.h          (path parsing, archive detection)
│   ├── VirtualFSProvider.h      (IVirtualFSProvider interface)
│   ├── VirtualFSManager.h       (singleton manager)
│   └── VirtualFSRamDisk.h       (OS-visible RAM discs)
├── core/
│   ├── VirtualFSManager.cpp     (manager implementation)
│   └── VirtualFSRamDisk.cpp     (RAM disc, platform-independent half)
├── providers/
│   ├── VirtualFSLibArchiveProvider.h/.cpp   (40+ formats)
│   ├── VirtualFSCHMProvider.h/.cpp          (CHM via libmspack)
│   └── VirtualFSWIMProvider.h/.cpp          (WIM via wimlib)
├── integration/
│   ├── UltraCanvasVirtualFSBridge.h         (UltraCanvas API)
│   └── UltraCanvasVirtualFSBridge.cpp
├── OS/<Platform>/
│   ├── VirtualFSPlatform.cpp
│   └── VirtualFSRamDiskPlatform.cpp   (one per platform)
└── CMakeLists.txt
```

CMake target: `VirtualFS`. Header include style: `<VirtualFS/VirtualFS.h>`.

---

## Integration with sibling modules

| Caller | Uses VirtualFS for |
|---|---|
| **UltraCanvas FileDialog** | Browsing into archives as folders, preview extraction. |
| **UltraFiler** | Full archive management — browse, extract, create, modify. |
| **Texter** | Opening documents from inside archives directly. |
| **ULTRA Store** | Package extraction (`.ucpkg` bundles use Zstd). |
| **IODeviceManager** | Firmware archives, driver packages. |
| **UltraAI** | Model weight archives (`.safetensors.zst`, `.gguf` bundles). |
| **Package/update tooling** | Delta updates, compressed asset bundles. |

VirtualFS integrates with **UltraCanvas** through the bridge module,
providing `UCVFSBridge::Compress/Decompress` functions that replace
direct zlib calls throughout the codebase.

---

## Conventions

* **Naming:** `VirtualFS_<Action>()` (e.g. `VirtualFS_ListDirectory`,
  `VirtualFS_ReadFile`). Types use `VirtualFS<Type>`. Provider
  interfaces use `IVirtualFSProvider`. Callbacks use `on<Event>`
  (base verb form per Code Guidelines V8).
* **Errors:** every call returns `VirtualFSResult`. Operator `bool`
  for quick success checks; `VirtualFSResultToString()` for messages.
* **Paths:** forward slashes only, normalized automatically. Archive
  boundaries detected by extension matching against 40+ known formats.
* **Extraction stays inside the destination.** `ExtractAll` refuses an
  entry whose path is absolute or contains `..`, and a hard link whose target
  does, before joining it to the destination; libarchive's
  `SECURE_NODOTDOT` / `SECURE_SYMLINKS` guards run behind that, so nothing is
  written through a symbolic link the archive created. Refused entries are
  skipped, the rest extracts, and the result is `InvalidPath` with the names
  in the provider's last error.
* **A file that exists already is the caller's to decide.** Without
  `VirtualFSExtractOptions::onExistingFile`, `ExtractAll` writes over a file
  of the same name at the destination. With it, the callback is asked for
  each regular-file entry whose file exists - on the extracting thread, with
  the entry's name, the path it would go to, its size and its modification
  time (`VirtualFSExistingFile`) - and answers `Overwrite`, `Skip` (the file
  there stays, the entry is not written) or `WriteAs` (the entry goes to the
  path the callback fills in, a free name beside it). UltraCanvas's
  `UCVFSBridge::ExtractArchive` takes the same callback as its last argument
  (`UCVFSExistingFileCallback`).
* **An extracted file keeps its dates.** `ExtractAll` and `ExtractFile` write
  through libarchive's disk writer and give each file and folder the entry's
  modification date (`VirtualFSExtractOptions::preserveTimestamps`, on by
  default; off, a file is dated when it was written). A ZIP or 7z keeps a
  third date, the file's creation date (7-Zip's CTime, the ZIP
  extended-timestamp and NTFS fields), which libarchive reads as the change
  time: the provider hands it to the disk writer as the creation date, which
  Windows and macOS set (Linux cannot). Packing stores a file's modification
  date and, in a ZIP or 7z, its creation date where the system reports one;
  access and change times differ on every machine and are not stored.
* **Entry names are UTF-8**, in listings, reads and on disk after
  `ExtractAll`, whatever the archive stored and whatever the process locale.
  A ZIP entry without the UTF-8 flag is read as IBM437 (the ZIP
  specification's default, and what Windows Explorer writes: "Namensänderung"
  arrives as `Namens\x84nderung`), unless its bytes already are valid UTF-8
  (Info-ZIP on Linux, macOS); other formats fall back to Windows-1252. The
  libarchive provider pins `LC_CTYPE` to UTF-8 for the calling thread while it
  reads, so Thai, Russian or Chinese names do not vanish in the "C" locale.
* **Passwords:** set via `VirtualFS_SetPasswordCallback()` — the
  callback is invoked when an encrypted archive is encountered.
* **Threading:** extraction/creation callbacks run on the calling
  thread. For async operations, wrap in `std::async` or UltraCanvas
  task system.
* **Reserved:** never write `ZipFile`, `TarArchive`, `Uncompress()`
  at module level — always go through `VirtualFS_*` or
  `UCVFSBridge::*` API.

---

## Dependencies

| Library | Purpose | Required |
|---|---|---|
| **libarchive** | Core format support (40+ formats) | Yes¹ |
| **zlib** | Deflate/GZIP compression | Yes¹ |
| **libzstd** | Zstandard compression | Recommended — `-DVIRTUALFS_USE_ZSTD=ON` (default OFF) |
| **liblz4** | LZ4 fast compression | Optional — `-DVIRTUALFS_USE_LZ4=ON` (default OFF) |
| **libmspack** | CHM (`UCVFSBridge::ReadFromCHM`) | Optional — `-DVIRTUALFS_USE_LIBMSPACK=ON` (default OFF); a CHM provider, LIT and extended CAB are planned |
| **wimlib** | WIM format | Planned — WIM provider not yet wired |
| **libbrotli** | Brotli compression | Planned — detected by CMake, not yet used |

¹ The build degrades gracefully: configure succeeds without libarchive or
zlib; the affected features are compiled out with a warning.

---

## Status

| Component | State |
|---|---|
| Public API (master registry) | Locked at v1.0.0 |
| VirtualFSManager | ✅ Complete |
| VirtualFSPath | ✅ Complete |
| LibArchive provider | ✅ Complete |
| UltraCanvas bridge | ✅ Complete |
| Memory-backed nested archives | ✅ Complete |
| RAM discs (Linux / macOS) | ✅ Complete |
| RAM discs (Windows, ImDisk) | ✅ Complete — driver detected, not bundled |
| CHM provider (libmspack) | Planned |
| WIM provider (wimlib) | Planned |
| Linux / macOS / Windows | ✅ Supported |
| ULTRA OS native | Planned |

---

## Reference

* **Master registry** — `VirtualFS_Master_Registry_V1.md`: full
  function list, types, callbacks, provider interfaces, supported
  formats, and integration patterns.
* **UltraCanvas integration** — `UltraCanvasVirtualFSBridge.h`:
  compression API, archive operations, legacy compatibility.
* **Code Guidelines** — `UltraCanvas_Code_Guideline_V8.md`: naming
  conventions, callback patterns, error handling.

---

*Part of ULTRA OS · MIT license · ULTRA OS Development GmbH*
