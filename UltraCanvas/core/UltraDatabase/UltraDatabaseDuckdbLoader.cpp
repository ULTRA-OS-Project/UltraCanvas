// core/UltraDatabase/UltraDatabaseDuckdbLoader.cpp
// Finds and loads libduckdb for the DuckDB driver when its first connection
// opens, and closes what is still open before the library goes at exit. The
// library is large and few programs want it, so no build links it: see
// UltraDatabaseDuckdb.h for where it is looked for.
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseDuckdbApi.h"
#include "UltraDatabaseInternal.h"

#include "UltraDatabase/UltraDatabaseConnection.h"
#include "UltraDatabase/UltraDatabaseDuckdb.h"

#include "UltraCanvasPathUtf8.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#if defined(_WIN32) || defined(_WIN64)
  #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  #if defined(_MSC_VER) || defined(_UCRT)
    #include <corecrt_startup.h>
  #endif
#elif !defined(__EMSCRIPTEN__)
  #include <dlfcn.h>
  #if defined(__APPLE__)
    #include <mach-o/dyld.h>
    #include <pthread.h>
  #endif
  #if defined(__linux__)
    #include <sys/auxv.h>
    #include <sys/syscall.h>
    #include <unistd.h>
  #endif
#endif

namespace ultradb_internal {

using namespace duckdb_api;

namespace {

namespace fs = std::filesystem;

using UltraCanvas::GetEnvUtf8;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

const char* kDriverId = "duckdb";
const char* kLibraryVariable = "ULTRADATABASE_DUCKDB_LIBRARY";

// Never destroyed: a connection closed by a static destructor or an atexit
// handler still asks for it.
struct Loaded {
    std::mutex        mutex;
    std::string       chosen;              // UltraDb_SetDuckdbLibrary
    Api               api;
    std::string       version;
    InstanceCache     cache = nullptr;
    std::atomic<bool> ready{false};
    std::atomic<bool> exiting{false};
    std::atomic<void (*)()> atExit{nullptr};
};
Loaded& Library() {
    static auto* library = new Loaded;
    return *library;
}

UltraDbResult NotFound(const std::string& message) {
    return UltraDbResult::Error(UltraDbResultCode::DriverNotFound, message, kDriverId);
}

// The library's file name, most usual first.
std::vector<std::string> LibraryNames() {
#if defined(_WIN32) || defined(_WIN64)
    return {"duckdb.dll", "libduckdb.dll"};
#elif defined(__APPLE__)
    return {"libduckdb.dylib"};
#else
    return {"libduckdb.so"};
#endif
}

#if defined(__EMSCRIPTEN__)

using Module = void*;
Module OpenModule(const fs::path&, bool, std::string& why) { why = "no libraries in the browser"; return nullptr; }
void*  Symbol(Module, const char*) { return nullptr; }
fs::path ExecutableFolder() { return {}; }
bool   EnvironmentIsTrusted() { return false; }
bool   ThreadsAreGone() { return false; }

#elif defined(_WIN32) || defined(_WIN64)

using Module = HMODULE;

// `path` is a full path, or a bare name the system is to find - in the
// program's folder and System32, never in the working directory or PATH.
Module OpenModule(const fs::path& path, bool bareName, std::string& why) {
    const DWORD flags = bareName ? LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
                                 : LOAD_LIBRARY_SEARCH_DEFAULT_DIRS | LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR;
    Module module = LoadLibraryExW(path.c_str(), nullptr, flags);
    if (module == nullptr) why = "Windows error " + std::to_string(GetLastError());
    return module;
}
void* Symbol(Module module, const char* name) { return reinterpret_cast<void*>(GetProcAddress(module, name)); }

fs::path ExecutableFolder() {
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) return {};
    buffer.resize(length);
    return fs::path(buffer).parent_path();   // path-string-ok: a wide string
}
bool EnvironmentIsTrusted() { return true; }

// While the process ends, Windows stops every other thread before it unloads
// the DLLs - and a DLL's own atexit handlers run only then: see RunAtExit.
bool ThreadsAreGone() {
    using ShutdownInProgress = BOOLEAN(NTAPI*)();
    static const auto asked = [] {
        const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        return ntdll ? reinterpret_cast<ShutdownInProgress>(
                           reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlDllShutdownInProgress")))
                     : nullptr;
    }();
    return asked != nullptr && asked() != FALSE;
}

#else

using Module = void*;

// RTLD_LOCAL: DuckDB carries copies of a dozen libraries, whose names must
// not answer for the program's own.
Module OpenModule(const fs::path& path, bool, std::string& why) {
    Module module = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (module == nullptr) {
        const char* said = dlerror();
        why = said ? said : "it cannot be loaded";
    }
    return module;
}
void* Symbol(Module module, const char* name) { return dlsym(module, name); }

fs::path ExecutableFolder() {
  #if defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    if (size == 0 || _NSGetExecutablePath(buffer.data(), &size) != 0) return {};
    buffer.resize(std::char_traits<char>::length(buffer.c_str()));
    return PathFromUtf8(buffer).parent_path();
  #elif defined(__linux__)
    std::error_code ec;
    const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path() : exe.parent_path();
  #else
    return {};
  #endif
}

// A program running with more rights than its user (setuid) takes no code
// from the user's environment, as the system's own loader does not.
bool EnvironmentIsTrusted() {
  #if defined(__linux__)
    return getauxval(AT_SECURE) == 0;
  #else
    return true;
  #endif
}
bool ThreadsAreGone() { return false; }

#endif

// Runs `handler` as the program exits, while its other threads still run. On
// Windows std::atexit does that in the program itself only: UltraDatabase is
// usually in the core's DLL, whose handlers run too late to stop or close
// anything. So there it is the C runtime's list, which the program and its
// DLLs share. The runtime holds a lock while that list runs, and a function's
// static object with a destructor takes it as it is first used: nothing the
// driver does as it ends may be the first to use one, or the exit hangs.
void RunAtExit(void (*handler)()) {
#if defined(_MSC_VER) || defined(_UCRT)
    HMODULE self = nullptr;   // pinned: the list outlives a FreeLibrary
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           reinterpret_cast<LPCWSTR>(handler), &self) != FALSE &&
        _crt_atexit(handler) == 0)
        return;
#endif
    std::atexit(handler);
}

// Every function of the interface, or the name of the first one missing.
std::string Resolve(Module module, Api& api) {
    std::string missing;
#define ULTRADB_DUCKDB_RESOLVE(returns, name, cName, arguments)                               \
    api.name = reinterpret_cast<returns(*) arguments>(Symbol(module, "duckdb_" #cName));      \
    if (api.name == nullptr && missing.empty()) missing = "duckdb_" #cName;
    ULTRADB_DUCKDB_FUNCTIONS(ULTRADB_DUCKDB_RESOLVE)
#undef ULTRADB_DUCKDB_RESOLVE
#define ULTRADB_DUCKDB_RESOLVE_OPTIONAL(returns, name, cName, arguments)                      \
    api.name = reinterpret_cast<returns(*) arguments>(Symbol(module, "duckdb_" #cName));
    ULTRADB_DUCKDB_OPTIONAL_FUNCTIONS(ULTRADB_DUCKDB_RESOLVE_OPTIONAL)
#undef ULTRADB_DUCKDB_RESOLVE_OPTIONAL
    return missing;
}

// Before the program's statics and libduckdb's own are torn down: see
// DuckdbCloseAtExit. On a thread of its own: the ending one's
// per-thread objects are destroyed already, DuckDB's among them, and
// closing a database there can crash. Called twice where the main thread is
// watched, and then the first call does it all.
void AtExit() {
    Loaded& library = Library();
    if (library.exiting.load()) return;
    if (!ThreadsAreGone()) {
        try {
            std::thread([&library] {
                if (void (*handler)() = library.atExit.load()) handler();
                std::lock_guard<std::mutex> lock(library.mutex);
                if (library.cache != nullptr) library.api.DestroyInstanceCache(&library.cache);
            }).join();
        } catch (const std::system_error&) {
            // No thread to be had: left open, as a program that is killed leaves it.
        }
    }
    library.exiting.store(true);
}

#if defined(__linux__) || defined(__APPLE__)

// An exit handler alone comes too late there. What was registered last runs
// first, and a function's static object is registered as it is built: DuckDB 2
// builds many of its own only as a statement first needs them (the format of a
// result, its keywords, what an INSERT counts distinct values with), long after
// the handler. So they went first, and a query still running used them: it
// crashed about one time in fifty. But before any handler or static, exit()
// destroys the thread-local objects of the thread that calls it. So the main
// thread, which ends nearly every program, has one that closes DuckDB.
// Nothing like it on Windows: there DuckDB's statics go with its DLL, last.
bool OnMainThread() {
  #if defined(__APPLE__)
    return pthread_main_np() != 0;
  #else
    return static_cast<pid_t>(syscall(SYS_gettid)) == getpid();
  #endif
}

struct MainThreadEnd {
    // With no DuckDB loaded, nothing to do - and if another thread loads it
    // still, its exit handler is there.
    ~MainThreadEnd() { if (Library().ready.load()) AtExit(); }
};

// As this library is loaded, since the main thread may never use DuckDB itself.
[[maybe_unused]] const bool kMainThreadIsWatched = [] {
    if (!OnMainThread()) return false;
    thread_local MainThreadEnd end;
    (void)end;
    return true;
}();

#endif

// Loads `path` and takes it into use; `why` says what is wrong with it. A
// library that turned out unusable stays loaded: unloading one that has
// started threads is not safe, and it happens once.
bool Take(Loaded& library, const fs::path& path, bool bareName, std::string& why) {
    Module module = OpenModule(path, bareName, why);
    if (module == nullptr) return false;
    const auto versionOf = reinterpret_cast<const char* (*)()>(Symbol(module, "duckdb_library_version"));
    if (versionOf == nullptr) { why = "it is not DuckDB"; return false; }
    const char* named = versionOf();
    const std::string version = named ? named : "";
    if (!DuckdbVersionFits(version)) {
        why = "it is DuckDB " + version + ", and " + std::to_string(kOldestMajor) + "." +
              std::to_string(kOldestMinor) + " or later is needed";
        return false;
    }
    Api api;
    if (const std::string missing = Resolve(module, api); !missing.empty()) {
        why = "it lacks " + missing + " (version " + version + ")";
        return false;
    }
    library.api     = api;
    library.version = version;
    library.cache   = api.CreateInstanceCache();
    library.ready.store(true);
    return true;
}

// `named` is a library file or the folder it is in (UTF-8, `~` for home).
UltraDbResult TakeNamed(Loaded& library, const std::string& named, const std::string& namedBy) {
    std::error_code ec;
    const fs::path path = fs::absolute(PathFromUtf8(ExpandUserPath(named)), ec);
    if (ec) return NotFound("DuckDB cannot be loaded: " + namedBy + " names '" + named + "', which is no path");
    std::string why;
    if (!fs::is_directory(path, ec)) {
        if (Take(library, path, false, why)) return UltraDbResult::Ok();
        return NotFound("DuckDB cannot be loaded from '" + PathToUtf8(path) + "', which " + namedBy + " names: " + why);
    }
    for (const std::string& name : LibraryNames()) {
        const fs::path file = path / PathFromUtf8(name);
        if (!fs::exists(file, ec)) continue;
        if (Take(library, file, false, why)) return UltraDbResult::Ok();
        return NotFound("DuckDB cannot be loaded from '" + PathToUtf8(file) + "', which " + namedBy + " names: " + why);
    }
    return NotFound("DuckDB cannot be loaded: no " + LibraryNames().front() + " in '" + PathToUtf8(path) +
                    "', the folder " + namedBy + " names");
}

// The folders a program brings libraries in, and those a package manager
// puts them in that the system's loader does not search by itself.
std::vector<fs::path> SearchFolders() {
    std::vector<fs::path> folders;
    if (const fs::path program = ExecutableFolder(); !program.empty()) {
#if defined(__APPLE__)
        folders.push_back(program.parent_path() / "Frameworks");
#endif
        folders.push_back(program);
        folders.push_back(program / "lib");
        folders.push_back(program.parent_path() / "lib");
    }
#if defined(__APPLE__)
    folders.push_back("/opt/homebrew/lib");
    folders.push_back("/usr/local/lib");
    folders.push_back("/opt/local/lib");
#endif
    return folders;
}

UltraDbResult Load(Loaded& library) {
    if (!library.chosen.empty()) return TakeNamed(library, library.chosen, "UltraDb_SetDuckdbLibrary");
    if (EnvironmentIsTrusted())
        if (const std::string named = GetEnvUtf8(kLibraryVariable); !named.empty())
            return TakeNamed(library, named, kLibraryVariable);

    std::string unusable;   // found, and why it is no use
    for (const fs::path& folder : SearchFolders()) {
        for (const std::string& name : LibraryNames()) {
            const fs::path file = folder / PathFromUtf8(name);
            std::error_code ec;
            if (!fs::exists(file, ec)) continue;
            std::string why;
            if (Take(library, file, false, why)) return UltraDbResult::Ok();
            unusable += " '" + PathToUtf8(file) + "' was found, but " + why + ".";
        }
    }
    // The system's own places. Its refusal is worth telling only when it
    // found something: "no such file" for each name is not.
    for (const std::string& name : LibraryNames()) {
        std::string why;
        if (Take(library, PathFromUtf8(name), true, why)) return UltraDbResult::Ok();
        if (why.rfind("it ", 0) == 0) unusable += " The system's " + name + " was found, but " + why + ".";
    }
    return NotFound("DuckDB is not installed: no usable " + LibraryNames().front() +
                    " beside the program or where the system keeps libraries." + unusable +
                    " Install DuckDB's library, or name it with UltraDb_SetDuckdbLibrary or " +
                    kLibraryVariable + ".");
}

} // namespace

bool DuckdbVersionFits(const std::string& version) {
    size_t i = 0;
    auto number = [&](int& out) {
        const size_t from = i;
        out = 0;
        while (i < version.size() && version[i] >= '0' && version[i] <= '9' && i - from < 6)
            out = out * 10 + (version[i++] - '0');
        return i > from;
    };
    if (i < version.size() && version[i] == 'v') ++i;
    int major = 0, minor = 0;
    if (!number(major) || i >= version.size() || version[i++] != '.' || !number(minor)) return true;
    if (major == 0 && minor == 0) return true;   // a build of DuckDB's own, not a release
    return major > kOldestMajor || (major == kOldestMajor && minor >= kOldestMinor);
}

const Api* DuckdbLibrary(UltraDbResult& error) {
    Loaded& library = Library();
    if (library.exiting.load()) {
        error = UltraDbResult::Error(UltraDbResultCode::Misuse, "the program is ending", kDriverId);
        return nullptr;
    }
    error = UltraDbResult::Ok();
    if (library.ready.load()) return &library.api;
    std::lock_guard<std::mutex> lock(library.mutex);
    if (!library.ready.load()) error = Load(library);
    return library.ready.load() ? &library.api : nullptr;
}

InstanceCache DuckdbInstanceCache() { return Library().cache; }

void DuckdbCloseAtExit(void (*handler)()) {
    Library().atExit.store(handler);
    // What was built last is destroyed first. The manager's tables have to
    // outlive AtExit, since a query it stops still ends in them; and so do the
    // parser's tables, which DuckDB 2 builds as it opens its first database.
    (void)UltraDb_HasConnection(std::string());
    RunAtExit(AtExit);
}

bool DuckdbExiting() { return Library().exiting.load() || ThreadsAreGone(); }

} // namespace ultradb_internal

// ---- Public (UltraDatabaseDuckdb.h) ----------------------------------------

UltraDbResult UltraDb_SetDuckdbLibrary(const std::string& path) {
    auto& library = ultradb_internal::Library();
    std::lock_guard<std::mutex> lock(library.mutex);
    if (library.ready.load())
        return UltraDbResult::Error(UltraDbResultCode::Misuse,
                                    "DuckDB " + library.version + " is loaded already, and stays so until the "
                                    "program ends: name the library before the first DuckDB connection opens",
                                    ultradb_internal::kDriverId);
    library.chosen = path;
    return UltraDbResult::Ok();
}

UltraDbResult UltraDb_LoadDuckdb() {
    UltraDbResult result;
    (void)ultradb_internal::DuckdbLibrary(result);
    return result;
}

std::string UltraDb_DuckdbVersion() {
    auto& library = ultradb_internal::Library();
    std::lock_guard<std::mutex> lock(library.mutex);
    return library.version;
}
