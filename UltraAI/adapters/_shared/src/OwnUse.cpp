// UltraAI/adapters/_shared/src/OwnUse.cpp
// See the header. flock() on Linux, the BSDs, macOS and Android, LockFileEx
// on Windows; both lock per open file, so two of them in one process see
// each other as well. In a browser there is one process and no file.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIOwnUse.h"

#include "UltraCanvasDataFolder.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace UltraAI {

namespace {

using Clock = std::chrono::steady_clock;

thread_local int lentDepth = 0;

// This process's part. Never destroyed: a request on another thread may
// outlive main().
struct Here {
    std::mutex        mutex;
    std::string       folder;           // SetFolder
    int               running = 0;
    bool              any = false;      // one has run
    Clock::time_point last{};
    intptr_t          file = -1;        // locked while running > 0
};
Here& Mine() {
    static Here* here = new Here;
    return *here;
}

fs::path FileLocked(const Here& here) {
    if (!here.folder.empty()) return UltraCanvas::PathFromUtf8(here.folder) / "in-use";
    const fs::path root = UltraCanvas::UltraCanvasLocalDataFolderRoot();
    return root.empty() ? fs::path() : root / "UltraAI" / "in-use";
}

#if defined(_WIN32)

intptr_t Open(const fs::path& path, bool create) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           create ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    return h == INVALID_HANDLE_VALUE ? -1 : reinterpret_cast<intptr_t>(h);
}
// 1 locked, 0 held by somebody, -1 cannot be locked.
int TryLock(intptr_t file, bool exclusive) {
    OVERLAPPED at{};
    if (LockFileEx(reinterpret_cast<HANDLE>(file),
                   LOCKFILE_FAIL_IMMEDIATELY | (exclusive ? LOCKFILE_EXCLUSIVE_LOCK : 0), 0, 1, 0, &at)) {
        return 1;
    }
    const DWORD code = GetLastError();
    return code == ERROR_LOCK_VIOLATION || code == ERROR_IO_PENDING ? 0 : -1;
}
void Close(intptr_t file) {
    OVERLAPPED at{};
    UnlockFileEx(reinterpret_cast<HANDLE>(file), 0, 1, 0, &at);
    CloseHandle(reinterpret_cast<HANDLE>(file));
}

#elif defined(__EMSCRIPTEN__)

intptr_t Open(const fs::path&, bool) { return -1; }
int  TryLock(intptr_t, bool) { return -1; }
void Close(intptr_t) {}

#else

intptr_t Open(const fs::path& path, bool create) {
    return ::open(path.c_str(), O_RDWR | O_CLOEXEC | (create ? O_CREAT : 0), 0600);
}
int TryLock(intptr_t file, bool exclusive) {
    if (::flock(static_cast<int>(file), (exclusive ? LOCK_EX : LOCK_SH) | LOCK_NB) == 0) return 1;
    return errno == EWOULDBLOCK || errno == EINTR ? 0 : -1;
}
void Close(intptr_t file) { ::close(static_cast<int>(file)); }     // the lock goes with it

#endif

void Date(const fs::path& path) {
    std::error_code ec;
    fs::last_write_time(path, fs::file_time_type::clock::now(), ec);
}

void EndOne() {
    Here& here = Mine();
    std::lock_guard<std::mutex> lock(here.mutex);
    here.last = Clock::now();
    if (--here.running > 0) return;
    if (const fs::path path = FileLocked(here); !path.empty()) Date(path);
    if (here.file != -1) Close(here.file);
    here.file = -1;
}

} // namespace

OwnUse::LentScope::LentScope()  { ++lentDepth; }
OwnUse::LentScope::~LentScope() { --lentDepth; }
bool OwnUse::Lent() { return lentDepth > 0; }

std::shared_ptr<void> OwnUse::Begin() {
    if (Lent()) return nullptr;
    Here& here = Mine();
    {
        std::lock_guard<std::mutex> lock(here.mutex);
        here.any  = true;
        here.last = Clock::now();
        const fs::path path = FileLocked(here);
        if (++here.running == 1 && !path.empty()) {
            std::error_code ec;
            fs::create_directories(path.parent_path(), ec);
            here.file = Open(path, true);
            // Look() holds it for a moment; nobody else ever holds it alone.
            for (int i = 0; here.file != -1 && i < 50 && TryLock(here.file, false) == 0; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!path.empty()) Date(path);
    }
    return std::shared_ptr<void>(&here, [](void*) { EndOne(); });
}

OwnUse::Seen OwnUse::Look() {
    Seen seen;
    Here& here = Mine();
    fs::path path;
    {
        std::lock_guard<std::mutex> lock(here.mutex);
        path = FileLocked(here);
        seen.now = here.running > 0;
        if (here.any) seen.secondsAgo = std::chrono::duration<double>(Clock::now() - here.last).count();
    }
    if (path.empty()) return seen;
    const intptr_t file = Open(path, false);
    if (file == -1) return seen;
    // Another program that looks holds it for microseconds, a request for as
    // long as it runs.
    int free = TryLock(file, true);
    for (int i = 0; free == 0 && i < 4; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        free = TryLock(file, true);
    }
    if (free == 0) seen.now = true;
    Close(file);
    std::error_code ec;
    const auto dated = fs::last_write_time(path, ec);
    if (ec) return seen;
    const double ago = std::chrono::duration<double>(fs::file_time_type::clock::now() - dated).count();
    // A date to come is a clock that was set back since: a little is now, much
    // says nothing.
    if (ago > -5.0 && (seen.secondsAgo < 0.0 || ago < seen.secondsAgo)) seen.secondsAgo = ago < 0.0 ? 0.0 : ago;
    return seen;
}

bool OwnUse::Blocks() {
    const Seen seen = Look();
    return seen.now || (seen.secondsAgo >= 0.0 && seen.secondsAgo < kQuietSeconds);
}

void OwnUse::SetFolder(const std::string& folder) {
    Here& here = Mine();
    std::lock_guard<std::mutex> lock(here.mutex);
    here.folder = folder;
    here.any    = false;
}

} // namespace UltraAI
