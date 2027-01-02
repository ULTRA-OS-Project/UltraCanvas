// OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp
// Startup and crash diagnostics for Windows builds. See the header for why.
// Author: UltraCanvas Framework

#include "UltraCanvasWindowsDiagnostics.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>   // the minidump types only; the function is resolved at run time
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2   // GetProcessMemoryInfo from kernel32.dll, not psapi.dll
#endif
#include <psapi.h>

// Older MinGW-w64 winnt.h predates the ARM64 constant; the value is fixed.
#ifndef PROCESSOR_ARCHITECTURE_ARM64
#define PROCESSOR_ARCHITECTURE_ARM64 12
#endif

#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>

#include "../../include/UltraCanvasDebug.h"
#include "../../include/UltraCanvasPathUtf8.h"   // GetEnvUtf8 / PathFromUtf8
#include "../../include/UltraCanvasCrashDumpFolder.h"   // where the dumps go

namespace UltraCanvas {

    namespace {

        // ===== CRASH-TIME STATE =====
        // Everything the unhandled-exception filter needs is captured here while
        // the process is still healthy. The filter itself must not allocate, take
        // a lock or touch a C++ stream: it runs after memory corruption, after a
        // stack overflow, and possibly while another thread holds the debug
        // sink's mutex. Fixed buffers and raw Win32 calls only.
        wchar_t gCrashLogPath[MAX_PATH * 2] = L"";
        char    gCrashAppName[128]          = "UltraCanvas";
        char    gCrashOsVersion[128]        = "";
        char    gCrashCpuSummary[256]       = "";
        char    gCrashMarchAdvice[64]       = "-march=x86-64-v2";
        bool    gCrashDialogAllowed         = true;
        // Why the program ends itself, where something said so: the text of
        // the C++ exception std::terminate() was called for. Empty otherwise.
        char    gCrashReason[384]           = "";

        // The code abort() is reported under: the one Windows' own runtime
        // library uses for it. Nothing raises it; AbortReporter() makes the
        // record itself.
        constexpr DWORD kAbortCode = 0x40000015;            // STATUS_FATAL_APP_EXIT
        constexpr DWORD kHeapCorruptionCode = 0xC0000374;   // STATUS_HEAP_CORRUPTION
        constexpr DWORD kGccThrowCode = 0x20474343;         // 'GCC ': libgcc's and libunwind's throw

        // The thread whose crash has been reported: what follows on it - the
        // abort() a fault leads to - is the same crash, not another one.
        std::atomic<DWORD> gReportedThread{0};

        // What a stack overflow leaves the filter to run on. Windows' default
        // is a few kilobytes; with less than writing the dump takes, a second
        // overflow inside the filter ends the program without a word.
        constexpr ULONG kCrashStackReserve = 128 * 1024;

        // ===== THE CRASH DUMP =====
        // A minidump beside the message: the stack of every thread, the
        // module list and the memory the stacks point at, which is what a
        // debugger needs to say where the crash was and how it got there.
        // The exception code and the faulting module in the message box
        // name the symptom; the dump is the evidence. dbghelp's writer is
        // resolved while the process is healthy (LoadLibrary inside the
        // filter would take the loader lock, which the crashing thread may
        // hold), and the folder is created then too; only the file name,
        // which carries the time, is made in the filter - with wsprintf, no
        // heap. The path is kept in a fixed buffer like everything else here.
        using MiniDumpWriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                                  PMINIDUMP_EXCEPTION_INFORMATION,
                                                  PMINIDUMP_USER_STREAM_INFORMATION,
                                                  PMINIDUMP_CALLBACK_INFORMATION);
        MiniDumpWriteDumpFn gMiniDumpWriteDump = nullptr;
        wchar_t gCrashDumpDir[MAX_PATH * 2]   = L"";   // empty = no dump
        wchar_t gCrashDumpPath[MAX_PATH * 2]  = L"";   // the file, once written
        wchar_t gCrashTextPath[MAX_PATH * 2]  = L"";   // its name with .txt: the report as text
        wchar_t gCrashDumpBaseName[64]        = L"UltraCanvas";

        // What goes into the dump. Not a full dump: that is the whole
        // address space, hundreds of megabytes nobody can attach to a bug
        // report. These keep it in the low tens of megabytes while giving a
        // debugger every stack, every module, the memory each stack refers
        // to and the modules' data segments (the globals).
        constexpr MINIDUMP_TYPE kCrashDumpType = static_cast<MINIDUMP_TYPE>(
                MiniDumpWithIndirectlyReferencedMemory | MiniDumpScanMemory |
                MiniDumpWithDataSegs | MiniDumpWithHandleData |
                MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);

        // Narrow on purpose: the value is an ASCII 0/1 switch, never a path
        // or a name, and this is read on the way to a crash report, where
        // nothing should allocate.
        bool EnvFlagSet(const char* name) {
            const char* value = std::getenv(name);   // path-string-ok: ASCII 0/1 flag, no allocation on the crash path
            if (!value || !*value) return false;
            return !(value[0] == '0' && value[1] == '\0');
        }

        bool DialogsSuppressed() {
            return EnvFlagSet("ULTRACANVAS_NO_ERROR_DIALOG");
        }

        std::wstring Widen(const std::string& utf8) {
            if (utf8.empty()) return L"";
            const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
            if (size <= 0) return L"";
            std::wstring out(static_cast<size_t>(size - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, out.data(), size);
            return out;
        }

        std::string Narrow(const std::wstring& utf16) {
            if (utf16.empty()) return "";
            const int size = WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), -1,
                                                 nullptr, 0, nullptr, nullptr);
            if (size <= 0) return "";
            std::string out(static_cast<size_t>(size - 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), -1, out.data(), size,
                                nullptr, nullptr);
            return out;
        }

        void ShowErrorDialog(const std::string& title, const std::string& text) {
            if (DialogsSuppressed()) return;
            MessageBoxW(nullptr, Widen(text).c_str(), Widen(title).c_str(),
                        MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
        }

        // Human-readable name for the common structured-exception codes. The
        // ones worth naming are those a user actually hits: a bad pointer, a
        // binary built for instructions this CPU does not have, a stack
        // overflow, a failed DLL initialiser.
        const char* ExceptionCodeName(DWORD code) {
            switch (code) {
                case EXCEPTION_ACCESS_VIOLATION:         return "ACCESS_VIOLATION";
                case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "ARRAY_BOUNDS_EXCEEDED";
                case EXCEPTION_DATATYPE_MISALIGNMENT:    return "DATATYPE_MISALIGNMENT";
                case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "FLT_DIVIDE_BY_ZERO";
                case EXCEPTION_ILLEGAL_INSTRUCTION:      return "ILLEGAL_INSTRUCTION "
                                                                "(binary uses CPU instructions this machine lacks)";
                case EXCEPTION_IN_PAGE_ERROR:            return "IN_PAGE_ERROR";
                case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "INT_DIVIDE_BY_ZERO";
                case EXCEPTION_PRIV_INSTRUCTION:         return "PRIV_INSTRUCTION";
                case EXCEPTION_STACK_OVERFLOW:           return "STACK_OVERFLOW";
                case EXCEPTION_BREAKPOINT:               return "BREAKPOINT";
                case kAbortCode:                         return "abort";
                case kHeapCorruptionCode:                return "HEAP_CORRUPTION";
                case 0xC0000142:                         return "DLL_INIT_FAILED";
                case 0xC0000409:                         return "STACK_BUFFER_OVERRUN / __fastfail";
                case 0xE06D7363:                         return "unhandled C++ exception (MSVC)";
                // libgcc raises C++ exceptions through SEH under this code
                // ('GCC ' in ASCII); it reaches the filter only when nothing
                // on the throwing thread could catch it.
                case kGccThrowCode:                      return "unhandled C++ exception (GCC)";
                // Raised by ntdll while unwinding: a frame it cannot walk,
                // typically the kernel-callback boundary under a window
                // procedure, or a corrupted stack.
                case 0xC00000FF:                         return "BAD_FUNCTION_TABLE (unwind failed)";
                case 0xC0000028:                         return "BAD_STACK (unwind failed)";
                default:                                 return "unknown exception code";
            }
        }

        // The three codes an escaped C++ exception shows up as. The faulting
        // address of any of them is inside ntdll / KERNELBASE, never at the
        // throw, so the report has to say where to look instead.
        bool IsEscapedCppException(DWORD code) {
            return code == kGccThrowCode || code == 0xE06D7363 || code == 0xC00000FF;
        }

        // ===== CPU / EMULATION =====
        // An ILLEGAL_INSTRUCTION fault says the binary used an instruction this
        // machine will not execute. Naming the exception is only half an answer;
        // the other half is what the machine actually offers, which is what the
        // helpers below capture. Note the deliberate use of
        // IsProcessorFeaturePresent rather than raw CPUID feature bits: it
        // reports what the OS *permits*, so an x64 process running under
        // emulation on an ARM64 machine is described by what the emulator
        // supports, not by the silicon underneath.

// Older MinGW-w64 winnt.h predates these; the values are fixed by the ABI.
#ifndef PF_SSE4_2_INSTRUCTIONS_AVAILABLE
#define PF_SSE4_2_INSTRUCTIONS_AVAILABLE 38
#endif
#ifndef PF_AVX_INSTRUCTIONS_AVAILABLE
#define PF_AVX_INSTRUCTIONS_AVAILABLE 39
#endif
#ifndef PF_AVX2_INSTRUCTIONS_AVAILABLE
#define PF_AVX2_INSTRUCTIONS_AVAILABLE 40
#endif
#ifndef PF_AVX512F_INSTRUCTIONS_AVAILABLE
#define PF_AVX512F_INSTRUCTIONS_AVAILABLE 41
#endif

        // The brand string comes from CPUID, which exists only on x86 - and the
        // guard has to be on the *architecture*, not on the compiler. Guarding on
        // the compiler is what broke the ARM64 build: MSYS2's CLANGARM64 toolchain
        // defines __clang__, so a "GCC or MSVC" split sent an ARM64 target down
        // the MSVC-intrinsic path and asked for __cpuidex on a CPU that has no
        // CPUID at all.
#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_X64)
    #define ULTRACANVAS_HAS_CPUID 1
#endif

#if defined(ULTRACANVAS_HAS_CPUID)
    #if defined(__GNUC__) || defined(__clang__)
        // GCC's and clang's own header. Preferred over hand-written asm because
        // it gets the 32-bit-PIC EBX save/restore right, which the naive "=b"
        // output constraint does not.
        #include <cpuid.h>
    #elif defined(_MSC_VER)
        #include <intrin.h>
    #endif

        bool CpuIdRaw(unsigned int leaf, unsigned int subleaf, unsigned int out[4]) {
    #if defined(__GNUC__) || defined(__clang__)
            return __get_cpuid_count(leaf, subleaf, &out[0], &out[1], &out[2], &out[3]) != 0;
    #elif defined(_MSC_VER)
            __cpuidex(reinterpret_cast<int*>(out), static_cast<int>(leaf),
                      static_cast<int>(subleaf));
            return true;
    #else
            (void)leaf; (void)subleaf; (void)out;
            return false;
    #endif
        }
#endif // ULTRACANVAS_HAS_CPUID

        // The 48-byte brand string from CPUID leaves 0x80000002..4, if present.
        std::string CpuBrand() {
#if !defined(ULTRACANVAS_HAS_CPUID)
    #if defined(_M_ARM64) || defined(__aarch64__)
            return "ARM64";
    #elif defined(_M_ARM) || defined(__arm__)
            return "ARM";
    #else
            return "unknown (no CPUID on this architecture)";
    #endif
#else
            unsigned int regs[4] = {};
            if (!CpuIdRaw(0x80000000u, 0, regs) || regs[0] < 0x80000004u) return "unknown";

            char brand[49] = {};
            for (unsigned int i = 0; i < 3; ++i) {
                if (!CpuIdRaw(0x80000002u + i, 0, regs)) return "unknown";
                std::memcpy(brand + i * 16, regs, 16);
            }
            brand[48] = '\0';
            std::string out(brand);
            // The brand string is space-padded at both ends.
            while (!out.empty() && out.front() == ' ') out.erase(out.begin());
            while (!out.empty() && out.back()  == ' ') out.pop_back();
            return out.empty() ? "unknown" : out;
#endif
        }

        // "x64 process emulated on ARM64" and friends. An x64 build running on an
        // ARM64 machine is the single most likely reason for an unsupported
        // instruction: the emulator implements a subset, so a binary tuned for
        // the build machine's CPU faults even though both are "x64".
        std::string EmulationDescription() {
            using IsWow64Process2Func = BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*);
            HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
            if (!kernel32) return "";
            auto isWow64Process2 = reinterpret_cast<IsWow64Process2Func>(
                reinterpret_cast<void (*)()>(GetProcAddress(kernel32, "IsWow64Process2")));
            if (!isWow64Process2) return "";  // pre-1511; no emulation to report

            USHORT processMachine = 0, nativeMachine = 0;
            if (!isWow64Process2(GetCurrentProcess(), &processMachine, &nativeMachine)) return "";

            const char* native = nullptr;
            switch (nativeMachine) {
                case IMAGE_FILE_MACHINE_ARM64: native = "ARM64"; break;
                case IMAGE_FILE_MACHINE_AMD64: native = "x64";   break;
                case IMAGE_FILE_MACHINE_I386:  native = "x86";   break;
                default: return "";
            }
            // IMAGE_FILE_MACHINE_UNKNOWN for processMachine means "not running
            // under WOW64", i.e. the image matches the native machine.
            if (processMachine == IMAGE_FILE_MACHINE_UNKNOWN) return "";

            const char* image = (processMachine == IMAGE_FILE_MACHINE_AMD64) ? "x64"
                              : (processMachine == IMAGE_FILE_MACHINE_I386)  ? "x86"
                                                                             : "?";
            return std::string(", EMULATED: ") + image + " image on a " + native + " machine";
        }

        // Feature set read from CPUID rather than IsProcessorFeaturePresent.
        // The Win32 call knows only a handful of PF_* constants, and the
        // extensions that actually break a -march=native build are mostly not
        // among them: a field report had an AVX2-capable Ryzen 5 5500U fault on
        // VGF2P8AFFINEQB, a GFNI instruction, while the old summary read
        // "[SSE4.2 AVX AVX2]" and could not name the one thing that was missing.
        // GFNI, VAES and VPCLMULQDQ are VEX-encoded and need no AVX-512, so a
        // CPU can have every feature this used to print and still refuse the
        // binary.
        struct CpuFeatures {
            bool sse3 = false, ssse3 = false, sse41 = false, sse42 = false;
            bool popcnt = false, cx16 = false, movbe = false, lahf = false, lzcnt = false;
            bool osxsave = false, avx = false, avx2 = false, fma = false, f16c = false;
            bool bmi1 = false, bmi2 = false;
            bool aes = false, pclmul = false, sha = false;
            bool gfni = false, vaes = false, vpclmulqdq = false;
            bool avx512f = false, avx512bw = false, avx512cd = false;
            bool avx512dq = false, avx512vl = false, avx512vnni = false;
        };

#if defined(ULTRACANVAS_HAS_CPUID)
        // Inside the guard: off x86 the whole body of DetectCpuFeatures() below
        // is compiled out, which would leave this defined and unused.
        bool Bit(unsigned int value, int index) {
            return (value & (1u << index)) != 0;
        }
#endif

        CpuFeatures DetectCpuFeatures() {
            CpuFeatures f;
#if defined(ULTRACANVAS_HAS_CPUID)
            unsigned int r[4] = {};
            if (!CpuIdRaw(0, 0, r)) return f;
            const unsigned int maxLeaf = r[0];

            if (maxLeaf >= 1 && CpuIdRaw(1, 0, r)) {
                const unsigned int ecx = r[2];
                f.sse3   = Bit(ecx, 0);   f.pclmul  = Bit(ecx, 1);
                f.ssse3  = Bit(ecx, 9);   f.fma     = Bit(ecx, 12);
                f.cx16   = Bit(ecx, 13);  f.sse41   = Bit(ecx, 19);
                f.sse42  = Bit(ecx, 20);  f.movbe   = Bit(ecx, 22);
                f.popcnt = Bit(ecx, 23);  f.aes     = Bit(ecx, 25);
                f.osxsave= Bit(ecx, 27);  f.avx     = Bit(ecx, 28);
                f.f16c   = Bit(ecx, 29);
            }
            if (maxLeaf >= 7 && CpuIdRaw(7, 0, r)) {
                const unsigned int ebx = r[1];
                const unsigned int ecx = r[2];
                f.bmi1     = Bit(ebx, 3);   f.avx2       = Bit(ebx, 5);
                f.bmi2     = Bit(ebx, 8);   f.avx512f    = Bit(ebx, 16);
                f.avx512dq = Bit(ebx, 17);  f.avx512cd   = Bit(ebx, 28);
                f.sha      = Bit(ebx, 29);  f.avx512bw   = Bit(ebx, 30);
                f.avx512vl = Bit(ebx, 31);
                f.gfni     = Bit(ecx, 8);   f.vaes       = Bit(ecx, 9);
                f.vpclmulqdq = Bit(ecx, 10); f.avx512vnni = Bit(ecx, 11);
            }
            if (CpuIdRaw(0x80000000u, 0, r) && r[0] >= 0x80000001u &&
                CpuIdRaw(0x80000001u, 0, r)) {
                f.lahf  = Bit(r[2], 0);
                f.lzcnt = Bit(r[2], 5);
            }
#endif
            return f;
        }

        // Highest psABI microarchitecture level the CPU satisfies. This is the
        // actionable number: it is exactly what -march=x86-64-v<N> means, so a
        // build that targets it is guaranteed to run here. Note GFNI, VAES,
        // VPCLMULQDQ and SHA belong to *no* level - they are opt-in features
        // that -march=native picks up from the build machine and no
        // -march=x86-64-vN will ever emit.
        int X86_64Level(const CpuFeatures& f) {
            const bool v2 = f.cx16 && f.lahf && f.popcnt && f.sse3 && f.ssse3 &&
                            f.sse41 && f.sse42;
            const bool v3 = v2 && f.avx && f.avx2 && f.bmi1 && f.bmi2 && f.f16c &&
                            f.fma && f.lzcnt && f.movbe && f.osxsave;
            const bool v4 = v3 && f.avx512f && f.avx512bw && f.avx512cd &&
                            f.avx512dq && f.avx512vl;
            if (v4) return 4;
            if (v3) return 3;
            if (v2) return 2;
            return 1;
        }

        std::string CpuSummary() {
            const CpuFeatures f = DetectCpuFeatures();

            std::string out = CpuBrand();
#if defined(ULTRACANVAS_HAS_CPUID)
            out += " (x86-64-v" + std::to_string(X86_64Level(f)) + ")";
#endif
            out += " [";
            struct Named { bool present; const char* name; };
            const Named named[] = {
                { f.sse42,      "SSE4.2"     },
                { f.avx,        "AVX"        },
                { f.avx2,       "AVX2"       },
                { f.fma,        "FMA"        },
                { f.bmi2,       "BMI2"       },
                { f.aes,        "AES"        },
                { f.sha,        "SHA"        },
                // The ones that bite. Absent here and present on the build
                // machine is the whole bug.
                { f.gfni,       "GFNI"       },
                { f.vaes,       "VAES"       },
                { f.vpclmulqdq, "VPCLMULQDQ" },
                { f.avx512f,    "AVX512F"    },
                { f.avx512bw,   "AVX512BW"   },
                { f.avx512vl,   "AVX512VL"   },
                { f.avx512vnni, "AVX512VNNI" },
            };
            bool first = true;
            for (const Named& entry : named) {
                if (!entry.present) continue;
                if (!first) out += " ";
                out += entry.name;
                first = false;
            }
            if (first) out += "baseline";
            out += "]";
            out += EmulationDescription();
            return out;
        }

        // Hex dump of the bytes the CPU refused, so the instruction can be
        // identified. VirtualQuery first: the address faulted on decode, so it is
        // normally readable, but a crash handler must not take that on trust.
        void FormatBytesAt(const void* address, char* out, size_t capacity) {
            if (capacity) out[0] = '\0';
            if (!address || capacity < 8) return;

            MEMORY_BASIC_INFORMATION info = {};
            if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info)) return;
            if (info.State != MEM_COMMIT) return;
            const DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                   PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                   PAGE_EXECUTE_WRITECOPY;
            if (!(info.Protect & readable)) return;
            if (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return;

            // Stay inside the queried region so a 16-byte read cannot run off it.
            const auto  base      = static_cast<const unsigned char*>(address);
            const auto  regionEnd = static_cast<const unsigned char*>(info.BaseAddress) +
                                    info.RegionSize;
            const size_t available = static_cast<size_t>(regionEnd - base);
            const size_t count     = available < 16 ? available : 16;

            size_t used = 0;
            for (size_t i = 0; i < count && used + 4 < capacity; ++i) {
                const int written = std::snprintf(out + used, capacity - used, "%02X ", base[i]);
                if (written <= 0) break;
                used += static_cast<size_t>(written);
            }
            if (used && used <= capacity) out[used - 1] = '\0';
        }

        // Where a report goes as text: the log, and the file beside the dump.
        // Written with no C++ stream and no lock. Neither need exist.
        class ReportFiles {
        public:
            ReportFiles()
                : log_(Open(gCrashLogPath, FILE_APPEND_DATA, OPEN_ALWAYS)),
                  text_(Open(gCrashTextPath, GENERIC_WRITE, CREATE_ALWAYS)) {}
            ~ReportFiles() {
                if (log_ != INVALID_HANDLE_VALUE) CloseHandle(log_);
                if (text_ != INVALID_HANDLE_VALUE) CloseHandle(text_);
            }
            ReportFiles(const ReportFiles&) = delete;
            ReportFiles& operator=(const ReportFiles&) = delete;

            bool HasText() const { return text_ != INVALID_HANDLE_VALUE; }

            void Line(const char* line) {
                for (HANDLE file : {log_, text_}) {
                    if (file == INVALID_HANDLE_VALUE) continue;
                    DWORD written = 0;
                    WriteFile(file, line, static_cast<DWORD>(std::strlen(line)), &written, nullptr);
                    WriteFile(file, "\r\n", 2, &written, nullptr);
                }
            }

        private:
            static HANDLE Open(const wchar_t* path, DWORD access, DWORD disposition) {
                if (!path[0]) return INVALID_HANDLE_VALUE;
                return CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, disposition,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
            }

            HANDLE log_;
            HANDLE text_;
        };

        // ===== THE DUMP'S WRITER =====
        // MiniDumpWriteDump suspends every thread of the process it dumps
        // but the calling one, and then allocates memory and loads a library.
        // Called by the crashed program for itself, it hung for good whenever
        // it had suspended a thread inside the heap or the loader, whose lock
        // it then waited for. So another process writes the dump, with locks
        // of its own: this program, started once more with the arguments
        // below. DumpWriterProcess, at the end of this file, takes over while
        // that process is still loading, before any code of the application
        // (which may look for a running instance first), and ends it.
        //
        //   <program> --ultracanvas-write-crash-dump <pid> <thread> <EXCEPTION_POINTERS> "<file>"
        constexpr wchar_t kWriteDumpArgument[] = L"--ultracanvas-write-crash-dump ";
        constexpr DWORD kDumpWriterWaitMs = 60000;
        wchar_t gProgramPath[MAX_PATH * 2] = L"";   // empty = the crashed process writes it itself

        enum class SecondProcess { Wrote, Failed, NotStarted };

        SecondProcess WriteDumpInSecondProcess(EXCEPTION_POINTERS* info) {
            if (!gProgramPath[0]) return SecondProcess::NotStarted;
            static wchar_t command[MAX_PATH * 5];
            const int n = std::swprintf(command, MAX_PATH * 5, L"\"%ls\" %ls%lu %lu %llx \"%ls\"", gProgramPath,
                                        kWriteDumpArgument, static_cast<unsigned long>(GetCurrentProcessId()),
                                        static_cast<unsigned long>(GetCurrentThreadId()),
                                        static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(info)),
                                        gCrashDumpPath);
            if (n <= 0) return SecondProcess::NotStarted;
            static STARTUPINFOW startup;
            static PROCESS_INFORMATION writer;
            startup = {};
            startup.cb = sizeof(startup);
            if (!CreateProcessW(gProgramPath, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                                &startup, &writer))
                return SecondProcess::NotStarted;
            // It suspends this thread too, so the time runs only while it is
            // not dumping.
            const bool ended = WaitForSingleObject(writer.hProcess, kDumpWriterWaitMs) == WAIT_OBJECT_0;
            if (!ended) TerminateProcess(writer.hProcess, 1);
            DWORD exitCode = 1;
            GetExitCodeProcess(writer.hProcess, &exitCode);
            CloseHandle(writer.hThread);
            CloseHandle(writer.hProcess);
            return ended && exitCode == 0 ? SecondProcess::Wrote : SecondProcess::Failed;
        }

        // Writes the minidump for `info` into gCrashDumpDir and leaves its
        // path in gCrashDumpPath. False (and an empty path) when there is
        // no writer, no folder, or the write failed: the report then says
        // so instead of naming a file that is not there.
        // `kind` goes after the application's name: "-exit" for the exit
        // watchdog's dump, empty for a crash. gCrashTextPath is set whenever
        // there is a folder: the text matters most when the dump failed.
        bool WriteCrashDump(EXCEPTION_POINTERS* info, const wchar_t* kind = L"") {
            gCrashDumpPath[0] = L'\0';
            gCrashTextPath[0] = L'\0';
            if (!gCrashDumpDir[0]) return false;

            SYSTEMTIME now = {};
            GetLocalTime(&now);
            // wsprintfW: a kernel-side formatter that allocates nothing.
            const int n = wsprintfW(gCrashDumpPath, L"%s\\%s%s-%04u%02u%02u-%02u%02u%02u-%lu.dmp",
                                    gCrashDumpDir, gCrashDumpBaseName, kind,
                                    static_cast<unsigned>(now.wYear),
                                    static_cast<unsigned>(now.wMonth),
                                    static_cast<unsigned>(now.wDay),
                                    static_cast<unsigned>(now.wHour),
                                    static_cast<unsigned>(now.wMinute),
                                    static_cast<unsigned>(now.wSecond),
                                    static_cast<unsigned long>(GetCurrentProcessId()));
            if (n <= 4) { gCrashDumpPath[0] = L'\0'; return false; }
            std::wmemcpy(gCrashTextPath, gCrashDumpPath, static_cast<size_t>(n) + 1);
            std::wmemcpy(gCrashTextPath + n - 4, L".txt", 5);
            if (!gMiniDumpWriteDump) { gCrashDumpPath[0] = L'\0'; return false; }

            const SecondProcess second = WriteDumpInSecondProcess(info);
            if (second == SecondProcess::Wrote) return true;
            if (second == SecondProcess::Failed) {
                // Not from this process then: what stopped the other one, a
                // thread in the middle of loading a library, hangs this one.
                DeleteFileW(gCrashDumpPath);
                gCrashDumpPath[0] = L'\0';
                return false;
            }

            // No second process at all (a job that allows none, a system out
            // of memory): from this one, which works unless another thread is
            // stopped at the wrong moment.
            HANDLE file = CreateFileW(gCrashDumpPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) { gCrashDumpPath[0] = L'\0'; return false; }

            MINIDUMP_EXCEPTION_INFORMATION exception = {};
            exception.ThreadId = GetCurrentThreadId();
            exception.ExceptionPointers = info;
            exception.ClientPointers = FALSE;
            const BOOL ok = gMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
                                               kCrashDumpType, info ? &exception : nullptr,
                                               nullptr, nullptr);
            CloseHandle(file);
            if (!ok) {
                DeleteFileW(gCrashDumpPath);   // a partial dump misleads
                gCrashDumpPath[0] = L'\0';
                return false;
            }
            return true;
        }

        // The dump folder: UltraCanvasCrashDumpFolder() - ULTRACANVAS_CRASH_DUMP_DIR
        // when set, else %LOCALAPPDATA%\UltraCanvas\CrashDumps - the per-user
        // application data folder, writable without rights and never inside
        // the installation (which may be read-only, or a download about to be
        // deleted). The rule lives in that header so a tool can show the user
        // the same folder. Created now, with its parents; an empty result
        // means no dump will be written and the report says where to look
        // instead.
        void PrepareCrashDumpDir() {
            gCrashDumpDir[0] = L'\0';
            const std::filesystem::path folder = UltraCanvas::UltraCanvasCrashDumpFolder();
            if (folder.empty()) return;
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            const std::wstring dir = folder.wstring();   // path-string-ok: the native UTF-16 path
            const DWORD attrs = GetFileAttributesW(dir.c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) return;
            if (dir.size() + 1 >= MAX_PATH * 2) return;
            std::wmemcpy(gCrashDumpDir, dir.c_str(), dir.size() + 1);
        }

        // ===== NAMING THE CODE =====
        // "at 0x00007FFB1212C86D in libUltraCanvas.dll" cannot be traced to a
        // function: the DLL loads at a different address every start (ASLR), so
        // the number means nothing without the dump and the matching build in a
        // debugger. The report therefore names, for the fault and for every
        // caller on the stack, the module, the offset inside it - the same on
        // every start - and the function.
        //
        // The function comes from two places, and the nearer of the two names
        // at or below the address wins:
        //
        //   The module's export table. The framework DLL is linked with
        //   WINDOWS_EXPORT_ALL_SYMBOLS, so every function with external linkage
        //   is in it. It stays mapped while the module is loaded.
        //
        //   The COFF symbol table of the module's file. A MinGW link (GNU ld
        //   or lld) keeps it unless the binary is stripped (-s), and it names
        //   what no export table does: every function of an application's
        //   .exe, which exports nothing, and in any module the code with
        //   internal linkage - a lambda, a class or helper in an anonymous
        //   namespace, a static function. ArtCreator's tools are such classes:
        //   with exports alone a crash in one was "ArtCreator.exe+0x60B98" and
        //   no more. The table is not mapped, so it is read from the file the
        //   module was loaded from, through static buffers, after checking
        //   that the file is still that module.
        //
        // No dbghelp, no symbol file and no heap.

        // Appends at most `length` characters of `text`; `out` stays terminated.
        size_t AppendText(char* out, size_t capacity, size_t used, const char* text, size_t length) {
            while (length-- && *text && used + 1 < capacity) out[used++] = *text++;
            out[used] = '\0';
            return used;
        }

        // "_ZN11UltraCanvas20UltraCanvasTextInput5PasteEv" ->
        // "UltraCanvas::UltraCanvasTextInput::Paste". The name only: the
        // parameters are dropped, and where the mangling goes beyond nested
        // names (template arguments, operators) the name ends in "...". An
        // anonymous namespace reads "(anonymous namespace)", and a lambda (or
        // another local entity) is named after the function it is in:
        // "UltraCanvas::ArtCreatorWindow::BuildToolPalette::{lambda}". Anything
        // that is not an Itanium name (a C function, an MSVC "?" name) is kept
        // as it is.
        void DemangledName(const char* mangled, char* out, size_t capacity) {
            if (!capacity) return;
            out[0] = '\0';
            const char* p = mangled;
            // _ZZ <the enclosing function> E <the local entity>
            bool local = false;
            if (std::strncmp(p, "_ZZ", 3) == 0) {
                p += 3;
                local = true;
            } else if (std::strncmp(p, "_Z", 2) == 0) {
                p += 2;
            } else {
                AppendText(out, capacity, 0, mangled, std::strlen(mangled));
                return;
            }
            if (*p == 'L') ++p;   // internal linkage: a static function
            bool nested = false;
            if (*p == 'N') {
                ++p;
                nested = true;
                while (*p == 'r' || *p == 'V' || *p == 'K' || *p == 'R' || *p == 'O') ++p;
            } else if (*p < '1' || *p > '9') {
                AppendText(out, capacity, 0, mangled, std::strlen(mangled));
                return;
            }
            size_t used = 0;
            bool complete = false;
            const char* last = nullptr;      // the enclosing class, for "Class::Class"
            size_t lastLength = 0;
            while (*p) {
                if (*p >= '0' && *p <= '9') {
                    size_t length = 0;
                    while (*p >= '0' && *p <= '9') length = length * 10 + static_cast<size_t>(*p++ - '0');
                    if (length == 0 || std::strlen(p) < length) break;
                    if (used) used = AppendText(out, capacity, used, "::", 2);
                    if (length >= 10 && std::strncmp(p, "_GLOBAL__N", 10) == 0) {
                        used = AppendText(out, capacity, used, "(anonymous namespace)", 21);
                    } else {
                        used = AppendText(out, capacity, used, p, length);
                    }
                    last = p;
                    lastLength = length;
                    p += length;
                    if (!nested) {
                        complete = true;
                        break;
                    }
                } else if (nested && *p == 'L' && p[1] >= '1' && p[1] <= '9') {
                    ++p;   // a static function inside a namespace or class
                } else if (nested && *p == 'S' && p[1] == 't') {
                    used = AppendText(out, capacity, used, "std", 3);
                    p += 2;
                } else if (nested && last && (*p == 'C' || *p == 'D') && p[1] >= '0' && p[1] <= '5') {
                    used = AppendText(out, capacity, used, *p == 'D' ? "::~" : "::", *p == 'D' ? 3 : 2);
                    used = AppendText(out, capacity, used, last, lastLength);
                    p += 2;
                } else if (nested && *p == 'E') {
                    ++p;
                    complete = true;
                    break;
                } else {
                    break;
                }
            }
            if (!used) {
                AppendText(out, capacity, 0, mangled, std::strlen(mangled));
                return;
            }
            if (!complete) {
                AppendText(out, capacity, used, "...", 3);
            } else if (local) {
                // GCC names a lambda "Ul...", Clang "$_<n>".
                const bool lambda = std::strstr(p, "Ul") || std::strchr(p, '$');
                AppendText(out, capacity, used, lambda ? "::{lambda}" : "::{local}", lambda ? 10 : 9);
            }
        }

        // The module's NT headers, or null when `base` is not a PE image.
        const IMAGE_NT_HEADERS* ImageHeaders(const BYTE* base) {
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
            return nt->Signature == IMAGE_NT_SIGNATURE ? nt : nullptr;
        }

        // The section that holds `rva` when it is code, else null: an address
        // in data has no function to name.
        const IMAGE_SECTION_HEADER* CodeSectionOf(const IMAGE_NT_HEADERS* nt, DWORD rva) {
            const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
            for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
                const DWORD size = section->Misc.VirtualSize ? section->Misc.VirtualSize
                                                             : section->SizeOfRawData;
                if (rva >= section->VirtualAddress && rva - section->VirtualAddress < size) {
                    return (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) ? section : nullptr;
                }
            }
            return nullptr;
        }

        // The exported name nearest at or below `rva` inside the code section
        // that holds `rva`, and that export's own RVA. Null when the module has
        // no export table or `rva` is not code.
        const char* NearestExport(const BYTE* base, DWORD rva, DWORD& exportRva) {
            const IMAGE_NT_HEADERS* nt = ImageHeaders(base);
            if (!nt) return nullptr;
            const IMAGE_SECTION_HEADER* code = CodeSectionOf(nt, rva);
            if (!code) return nullptr;

            const IMAGE_DATA_DIRECTORY& directory =
                    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
            if (!directory.VirtualAddress || !directory.Size) return nullptr;
            const auto* exports =
                    reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + directory.VirtualAddress);
            const auto* functions = reinterpret_cast<const DWORD*>(base + exports->AddressOfFunctions);
            const auto* names     = reinterpret_cast<const DWORD*>(base + exports->AddressOfNames);
            const auto* ordinals  = reinterpret_cast<const WORD*>(base + exports->AddressOfNameOrdinals);

            // Data exports (vtables, type info) and forwarders lie outside the
            // code section, so staying inside it keeps only functions.
            const char* best = nullptr;
            exportRva = 0;
            for (DWORD i = 0; i < exports->NumberOfNames; ++i) {
                if (ordinals[i] >= exports->NumberOfFunctions) continue;
                const DWORD function = functions[ordinals[i]];
                if (function > rva || function < code->VirtualAddress) continue;
                if (!best || function > exportRva) {
                    best = reinterpret_cast<const char*>(base + names[i]);
                    exportRva = function;
                }
            }
            return best;
        }

        // Reads `size` bytes at `offset` of `file`; false unless all of them came.
        bool ReadFileAt(HANDLE file, DWORD offset, void* buffer, DWORD size) {
            OVERLAPPED at = {};
            at.Offset = offset;
            DWORD read = 0;
            return ReadFile(file, buffer, size, &read, &at) && read == size;
        }

        // One record of a COFF symbol table (IMAGE_SYMBOL, read as bytes: the
        // table is packed to 18 bytes a record).
        constexpr DWORD kCoffSymbolSize = 18;
        // A chunk of the table per read: 3640 records, about 64 KB.
        constexpr DWORD kCoffSymbolsPerRead = 3640;

        // The function nearest at or below `rva` in the COFF symbol table of
        // the file `module` was loaded from, in the same code section, with its
        // RVA; the name is the raw (mangled) one, cut to `capacity`. False when
        // the binary is stripped, `rva` is not code, the file cannot be read or
        // is no longer the loaded module (rebuilt or replaced while it ran).
        bool NearestFileSymbol(HMODULE module, DWORD rva, char* name, size_t capacity, DWORD& symbolRva) {
            const auto* base = reinterpret_cast<const BYTE*>(module);
            const IMAGE_NT_HEADERS* nt = ImageHeaders(base);
            if (!nt || !capacity) return false;
            const IMAGE_FILE_HEADER& header = nt->FileHeader;
            if (!header.PointerToSymbolTable || !header.NumberOfSymbols) return false;
            const IMAGE_SECTION_HEADER* code = CodeSectionOf(nt, rva);
            if (!code) return false;
            const IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt);
            const int codeNumber = static_cast<int>(code - sections) + 1;   // 1-based, as in the table

            static wchar_t path[MAX_PATH * 2];
            const DWORD pathLength = GetModuleFileNameW(module, path, MAX_PATH * 2);
            if (pathLength == 0 || pathLength >= MAX_PATH * 2) return false;
            HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;

            bool found = false;
            BYTE bestName[8] = {};        // a short name, or 0000 + the string table offset
            DWORD bestRva = 0;
            // The file must still be the module: its file header (time stamp,
            // symbol table position and count) as loaded.
            IMAGE_FILE_HEADER onDisk = {};
            const DWORD headerOffset = static_cast<DWORD>(
                    reinterpret_cast<const BYTE*>(&header) - base);
            const DWORD tableEnd = header.PointerToSymbolTable + header.NumberOfSymbols * kCoffSymbolSize;
            if (ReadFileAt(file, headerOffset, &onDisk, sizeof(onDisk)) &&
                std::memcmp(&onDisk, &header, sizeof(onDisk)) == 0 &&
                header.NumberOfSymbols < 0x10000000u && tableEnd > header.PointerToSymbolTable) {
                static BYTE chunk[kCoffSymbolsPerRead * kCoffSymbolSize];
                DWORD auxiliaryLeft = 0;   // records after a symbol that describe it
                for (DWORD first = 0; first < header.NumberOfSymbols; first += kCoffSymbolsPerRead) {
                    const DWORD count = header.NumberOfSymbols - first < kCoffSymbolsPerRead
                                        ? header.NumberOfSymbols - first : kCoffSymbolsPerRead;
                    if (!ReadFileAt(file, header.PointerToSymbolTable + first * kCoffSymbolSize,
                                    chunk, count * kCoffSymbolSize)) {
                        break;
                    }
                    for (DWORD i = 0; i < count; ++i) {
                        if (auxiliaryLeft) {
                            --auxiliaryLeft;
                            continue;
                        }
                        const BYTE* symbol = chunk + i * kCoffSymbolSize;
                        DWORD value;
                        std::memcpy(&value, symbol + 8, 4);
                        SHORT section;
                        std::memcpy(&section, symbol + 12, 2);
                        WORD type;
                        std::memcpy(&type, symbol + 14, 2);
                        const BYTE storageClass = symbol[16];
                        auxiliaryLeft = symbol[17];
                        // Functions in rva's section; section names (".text",
                        // ".text$<function>") and other dot-names are not.
                        if (section != codeNumber || symbol[0] == '.') continue;
                        if (storageClass != IMAGE_SYM_CLASS_EXTERNAL &&
                            !(storageClass == IMAGE_SYM_CLASS_STATIC &&
                              (type & 0xF0) == (IMAGE_SYM_DTYPE_FUNCTION << 4))) {
                            continue;
                        }
                        const DWORD at = code->VirtualAddress + value;
                        if (at > rva || at < code->VirtualAddress || (found && at <= bestRva)) continue;
                        found = true;
                        bestRva = at;
                        std::memcpy(bestName, symbol, 8);
                    }
                }
            }

            if (found) {
                DWORD stringOffset = 0;
                std::memcpy(&stringOffset, bestName + 4, 4);
                if (bestName[0] || bestName[1] || bestName[2] || bestName[3]) {
                    // Up to eight characters in the record itself.
                    size_t n = 0;
                    while (n < 8 && n + 1 < capacity && bestName[n]) {
                        name[n] = static_cast<char>(bestName[n]);
                        ++n;
                    }
                    name[n] = '\0';
                } else {
                    // The string table follows the symbols; its first four
                    // bytes are its size, so a real offset is at least 4.
                    const DWORD want = capacity - 1 < 0xFFFFu ? static_cast<DWORD>(capacity - 1) : 0xFFFFu;
                    DWORD read = 0;
                    OVERLAPPED stringAt = {};
                    stringAt.Offset = tableEnd + stringOffset;
                    found = stringOffset >= 4 && want > 0 &&
                            ReadFile(file, name, want, &read, &stringAt) && read > 0;
                    if (found) {
                        name[read] = '\0';
                        found = name[0] != '\0';
                    }
                }
                symbolRva = bestRva;
            }
            CloseHandle(file);
            return found;
        }

        // The module that holds `address`, or null.
        HMODULE ModuleAt(DWORD64 address) {
            HMODULE module = nullptr;
            if (!address ||
                !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                    reinterpret_cast<LPCSTR>(static_cast<std::uintptr_t>(address)), &module)) {
                return nullptr;
            }
            return module;
        }

        // "libUltraCanvas.dll+0x12C86D UltraCanvas::UltraCanvasTextInput::Paste+0x3D",
        // or the bare address when no module holds it. A return address is
        // looked up one byte back, inside the call it returns from: a call can
        // be the last instruction of its function, and the return address then
        // already belongs to the next one. Without `withFunction` the module and
        // the offset alone, which takes no reading of files.
        void DescribeCodeAddress(DWORD64 address, bool isReturnAddress, char* out, size_t capacity,
                                 bool withFunction = true) {
            const DWORD64 lookup = isReturnAddress && address ? address - 1 : address;
            const HMODULE module = ModuleAt(lookup);
            if (!module) {
                std::snprintf(out, capacity, "0x%016llX", static_cast<unsigned long long>(address));
                return;
            }
            char path[MAX_PATH] = "";
            GetModuleFileNameA(module, path, MAX_PATH);
            const char* file = path;
            for (const char* c = path; *c; ++c) {
                if (*c == '\\' || *c == '/') file = c + 1;
            }

            const auto* base = reinterpret_cast<const BYTE*>(module);
            const auto offset = static_cast<unsigned long>(address - reinterpret_cast<DWORD64>(base));
            const auto lookupRva = static_cast<DWORD>(lookup - reinterpret_cast<DWORD64>(base));
            DWORD symbolRva = 0;
            const char* symbol = withFunction ? NearestExport(base, lookupRva, symbolRva) : nullptr;
            // The symbol table names what the exports do not; the nearer of
            // the two is the function the address is in.
            static char fileSymbol[512];
            DWORD fileSymbolRva = 0;
            if (withFunction && NearestFileSymbol(module, lookupRva, fileSymbol, sizeof(fileSymbol), fileSymbolRva) &&
                (!symbol || fileSymbolRva > symbolRva)) {
                symbol = fileSymbol;
                symbolRva = fileSymbolRva;
            }
            if (!symbol) {
                std::snprintf(out, capacity, "%s+0x%lX", file, offset);
                return;
            }
            char name[160];
            DemangledName(symbol, name, sizeof(name));
            std::snprintf(out, capacity, "%s+0x%lX %s+0x%lX", file, offset, name,
                          offset - static_cast<unsigned long>(symbolRva));
        }

        // The program counter of a captured context.
        void* ProgramCounter(const CONTEXT& context) {
#if defined(__aarch64__) || defined(_M_ARM64) || defined(__arm__) || defined(_M_ARM)
            return reinterpret_cast<void*>(static_cast<std::uintptr_t>(context.Pc));
#elif defined(__x86_64__) || defined(_M_X64)
            return reinterpret_cast<void*>(static_cast<std::uintptr_t>(context.Rip));
#else
            return reinterpret_cast<void*>(static_cast<std::uintptr_t>(context.Eip));
#endif
        }

        // A thread's return addresses, walked with the unwind tables Windows'
        // own exception dispatch uses. x64 only: that is where the unwinder's
        // interface is the same on every toolchain; an ARM64 report names the
        // function each thread is in and stops there.
#if defined(__x86_64__) || defined(_M_X64)
    #define ULTRACANVAS_CRASH_CALL_STACK 1
#endif

        // Deep enough to reach the program's own code below the libraries': a
        // crash in FreeType is sixteen callers of FreeType, cairo and Pango away
        // from it.
        constexpr int kStackFrames = 48;

#if defined(ULTRACANVAS_CRASH_CALL_STACK)
        // Stops after `capacity` frames, at a frame with no unwind data past the
        // first, when the stack pointer stops moving up, or when it leaves the
        // thread's stack (`stackLow` to `stackHigh`): a smashed stack ends the
        // list instead of being read. `context` is used up by the walk.
        int CaptureCallStack(CONTEXT& context, DWORD64 stackLow, DWORD64 stackHigh, DWORD64* frames, int capacity) {
            int count = 0;
            while (count < capacity && context.Rip) {
                frames[count++] = context.Rip;
                const DWORD64 sp = context.Rsp;
                if (sp < stackLow || sp + sizeof(DWORD64) > stackHigh) break;
                DWORD64 imageBase = 0;
                PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr);
                if (function) {
                    void* handlerData = nullptr;
                    DWORD64 establisherFrame = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context,
                                     &handlerData, &establisherFrame, nullptr);
                } else if (count == 1) {
                    // The faulting frame may be a leaf function, or a call that
                    // landed where no module is - through a freed object's
                    // vtable, say. Either way the return address is on top of
                    // the stack, and the caller it names is the one that matters.
                    context.Rip = *reinterpret_cast<const DWORD64*>(sp);
                    context.Rsp = sp + sizeof(DWORD64);
                } else {
                    break;
                }
                if (context.Rsp <= sp || context.Rsp > stackHigh) break;
            }
            return count;
        }

        // The calling thread's stack.
        int CaptureOwnCallStack(const CONTEXT& fault, DWORD64* frames, int capacity) {
            // MinGW's NtCurrentTeb() reads %gs:0x30 through an inline-asm
            // memory operand, which GCC's bounds check takes for a read of
            // address 0x30 ("array subscript 0 is outside array bounds").
            // Clang has a builtin for it and does not warn.
#if defined(__GNUC__) && !defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Warray-bounds"
#endif
            const auto* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
#if defined(__GNUC__) && !defined(__clang__)
    #pragma GCC diagnostic pop
#endif
            static CONTEXT context;   // static: 1.2 KB of stack the filter may not have
            context = fault;
            return CaptureCallStack(context, reinterpret_cast<DWORD64>(tib->StackLimit),
                                    reinterpret_cast<DWORD64>(tib->StackBase), frames, capacity);
        }
#endif

        // The stack of another thread, which is suspended. `context` is room to
        // work in. Without the walk, the one address the thread is at.
        int CaptureStackOf(HANDLE thread, CONTEXT& context, DWORD64* frames, int capacity) {
            std::memset(&context, 0, sizeof(context));
            context.ContextFlags = CONTEXT_FULL;
            if (!GetThreadContext(thread, &context)) return 0;
#if defined(ULTRACANVAS_CRASH_CALL_STACK)
            MEMORY_BASIC_INFORMATION region = {};
            if (!VirtualQuery(reinterpret_cast<const void*>(context.Rsp), &region, sizeof(region))) return 0;
            // The stack's reservation, up to the end of the committed part that
            // holds the stack pointer: the stack's base.
            return CaptureCallStack(context, reinterpret_cast<DWORD64>(region.AllocationBase),
                                    reinterpret_cast<DWORD64>(region.BaseAddress) + region.RegionSize, frames,
                                    capacity);
#else
            if (capacity < 1) return 0;
            frames[0] = static_cast<DWORD64>(reinterpret_cast<std::uintptr_t>(ProgramCounter(context)));
            return 1;
#endif
        }

        // The application's program file and the framework's library: the same
        // module where the framework is linked in.
        HMODULE gProgramModule = nullptr;
        HMODULE gFrameworkModule = nullptr;

        bool IsOwnCode(DWORD64 address) {
            const HMODULE module = ModuleAt(address);
            return module && (module == gProgramModule || module == gFrameworkModule);
        }

        // Naming one address reads the symbol table of its module's file, and
        // threads that wait share most of theirs; a program with many threads
        // would keep its user waiting for the message. So the last names are
        // kept, and once kNamingMs are over the rest are offsets alone.
        constexpr ULONGLONG kNamingMs = 5000;
        ULONGLONG gNamingEnds = 0;   // on GetTickCount64's clock; 0 = not begun

        void DescribeFrame(DWORD64 address, bool isReturnAddress, char* out, size_t capacity) {
            struct Named {
                DWORD64 address;
                bool isReturnAddress;
                char text[240];
            };
            static Named names[64];
            static unsigned next = 0;
            for (const Named& named : names) {
                if (named.address != address || named.isReturnAddress != isReturnAddress || !address) continue;
                out[0] = '\0';
                AppendText(out, capacity, 0, named.text, sizeof(named.text));
                return;
            }
            const ULONGLONG now = GetTickCount64();
            if (!gNamingEnds) gNamingEnds = now + kNamingMs;
            const bool inTime = now < gNamingEnds;
            DescribeCodeAddress(address, isReturnAddress, out, capacity, inTime);
            if (!inTime) return;
            Named& named = names[next++ % (sizeof(names) / sizeof(names[0]))];
            named.address = address;
            named.isReturnAddress = isReturnAddress;
            named.text[0] = '\0';
            AppendText(named.text, sizeof(named.text), 0, out, capacity);
        }

        // Hands `line` one line per frame, "  #<n> <module>+<offset> <function>":
        // the first `first` frames, and of those below them the first `own` that
        // are the program's own code, after a line "  ..." where some are left out.
        template <typename Line>
        void EachFrame(const DWORD64* frames, int count, int first, int own, Line line) {
            bool gap = false;
            for (int i = 0; i < count; ++i) {
                if (i >= first) {
                    if (own <= 0) return;
                    if (!IsOwnCode(frames[i] - 1)) {
                        gap = true;
                        continue;
                    }
                    --own;
                }
                if (gap) line("  ...");
                gap = false;
                char frame[320];
                char text[340];
                DescribeFrame(frames[i], i > 0, frame, sizeof(frame));
                std::snprintf(text, sizeof(text), "  #%d %s", i, frame);
                line(text);
            }
        }

#if defined(ULTRACANVAS_CRASH_CALL_STACK)
        // Set while the stack is walked. A walk over a stack corrupt enough to
        // make the unwinder fault raises a second exception, which brings the
        // process back into this filter; finding the flag set, it reports
        // without walking again instead of recursing.
        std::atomic<bool> gWalkingCallStack{false};
#endif

        // ===== WHAT THE OTHER THREADS WERE DOING =====
        // A crash in code that is right is often another thread's doing: one
        // frees or closes what the other is reading. ChatCube's file dialog
        // ended in FreeType that way, and a report with the crashed thread alone
        // showed the victim. So the report also says where every other thread
        // was.
        //
        // That is looked up first of all, before the dump: the other threads run
        // on, and writing the dump takes seconds. A thread of the reporter's own
        // does it, which waits from the start of the program: it has a stack
        // when the crashed thread's is used up, and when it gets stuck - it
        // stops one thread at a time, and that one may hold a lock the walk
        // needs - the crashed thread lets the stopped one go on and reports what
        // there is. Nothing is allocated.
        constexpr int kSurveyThreads = 64;
        constexpr DWORD kSurveyMs = 3000;

        struct ThreadState {
            DWORD id = 0;
            int frameCount = 0;
            wchar_t name[48] = L"";
            DWORD64 frames[kStackFrames] = {};
        };

        using NtGetNextThreadFn = LONG(NTAPI*)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, PHANDLE);
        using NtQueryInformationThreadFn = LONG(NTAPI*)(HANDLE, int, PVOID, ULONG, PULONG);

        struct ThreadSurvey {
            NtGetNextThreadFn nextThread = nullptr;
            NtQueryInformationThreadFn queryThread = nullptr;
            HANDLE begin = nullptr;
            HANDLE ended = nullptr;
            DWORD surveyor = 0;
            DWORD interfaceThread = 0;             // the one that installed the reporter
            DWORD crashedThread = 0;
            std::atomic<HANDLE> stopped{nullptr};  // the thread suspended just now
            std::atomic<bool> abandoned{false};
            std::atomic<bool> complete{false};     // every thread was seen
            std::atomic<int> count{0};             // finished entries of `threads`
            std::atomic<int> left{0};              // threads there was no room for
            ThreadState threads[kSurveyThreads];
        };
        ThreadSurvey gSurvey;

        // Lets the thread the survey has stopped go on. Whoever takes it out of
        // `stopped` resumes it, so it is resumed once.
        void ResumeStoppedThread() {
            if (HANDLE thread = gSurvey.stopped.exchange(nullptr)) ResumeThread(thread);
        }

        // The name given with SetThreadDescription(), empty without one.
        // GetThreadDescription() would allocate it.
        void ReadThreadName(HANDLE thread, wchar_t* name, size_t capacity) {
            name[0] = L'\0';
            constexpr int kThreadNameInformation = 38;   // Windows 10 1607 and later
            struct {
                USHORT length;          // in bytes, without an ending zero
                USHORT maximumLength;
                const wchar_t* text;
                wchar_t room[256];
            } answer = {};
            if (!gSurvey.queryThread ||
                gSurvey.queryThread(thread, kThreadNameInformation, &answer, sizeof(answer), nullptr) < 0 ||
                !answer.text) {
                return;
            }
            const size_t length = answer.length / sizeof(wchar_t);
            const size_t kept = length < capacity - 1 ? length : capacity - 1;
            std::wmemcpy(name, answer.text, kept);
            name[kept] = L'\0';
        }

        void SurveyThread(HANDLE thread, DWORD id) {
            const int at = gSurvey.count.load();
            if (at >= kSurveyThreads) {
                ++gSurvey.left;
                return;
            }
            ThreadState& state = gSurvey.threads[at];
            state.id = id;
            ReadThreadName(thread, state.name, sizeof(state.name) / sizeof(wchar_t));
            if (SuspendThread(thread) == static_cast<DWORD>(-1)) return;   // it has just ended
            gSurvey.stopped = thread;
            if (!gSurvey.abandoned.load()) {
                static CONTEXT context;
                state.frameCount = CaptureStackOf(thread, context, state.frames, kStackFrames);
            }
            ResumeStoppedThread();
            if (!gSurvey.abandoned.load()) ++gSurvey.count;
        }

        DWORD WINAPI SurveyorMain(void*) {
            WaitForSingleObject(gSurvey.begin, INFINITE);
            constexpr ACCESS_MASK kAccess = THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION;
            // The interface's thread first: it is the likeliest other party, and
            // has had the least time to move on.
            if (gSurvey.interfaceThread != gSurvey.crashedThread) {
                if (HANDLE thread = OpenThread(kAccess, FALSE, gSurvey.interfaceThread)) {
                    SurveyThread(thread, gSurvey.interfaceThread);
                    CloseHandle(thread);
                }
            }
            HANDLE thread = nullptr;
            while (!gSurvey.abandoned.load()) {
                HANDLE next = nullptr;
                const LONG status = gSurvey.nextThread(GetCurrentProcess(), thread, kAccess, 0, 0, &next);
                if (thread) CloseHandle(thread);
                thread = nullptr;
                if (status < 0) {
                    gSurvey.complete = true;   // STATUS_NO_MORE_ENTRIES
                    break;
                }
                thread = next;
                const DWORD id = GetThreadId(thread);
                if (id != gSurvey.surveyor && id != gSurvey.crashedThread && id != gSurvey.interfaceThread)
                    SurveyThread(thread, id);
            }
            if (thread) CloseHandle(thread);
            SetEvent(gSurvey.ended);
            Sleep(INFINITE);   // the program ends with the report
            return 0;
        }

        // While the program is healthy. On the interface's thread.
        void StartSurveyor() {
            gSurvey.interfaceThread = GetCurrentThreadId();
            if (gSurvey.surveyor) return;
            if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll")) {
                gSurvey.nextThread = reinterpret_cast<NtGetNextThreadFn>(
                    reinterpret_cast<void (*)()>(GetProcAddress(ntdll, "NtGetNextThread")));
                gSurvey.queryThread = reinterpret_cast<NtQueryInformationThreadFn>(
                    reinterpret_cast<void (*)()>(GetProcAddress(ntdll, "NtQueryInformationThread")));
            }
            gSurvey.begin = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            gSurvey.ended = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!gSurvey.nextThread || !gSurvey.begin || !gSurvey.ended) return;
            HANDLE thread = CreateThread(nullptr, 128 * 1024, SurveyorMain, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION,
                                         &gSurvey.surveyor);
            if (!thread) {
                gSurvey.surveyor = 0;
                return;
            }
            CloseHandle(thread);
        }

        // On the crashed thread, once.
        void SurveyOtherThreads() {
            if (!gSurvey.surveyor || gSurvey.crashedThread) return;
            gSurvey.crashedThread = GetCurrentThreadId();
            SetEvent(gSurvey.begin);
            if (WaitForSingleObject(gSurvey.ended, kSurveyMs) == WAIT_OBJECT_0) return;
            gSurvey.abandoned = true;
            ResumeStoppedThread();
            WaitForSingleObject(gSurvey.ended, 500);
        }

        // ===== TWO CRASHES AT ONCE =====
        // Threads that share something freed often crash in the same moment. Both
        // reports would go through the same buffers to the same file names, so
        // the second thread leaves the report to the first, which lists it.
        std::atomic<DWORD> gReportingThread{0};
        std::atomic<bool> gReportWritten{false};   // all but the message box is done
        bool gReportTakenOver = false;             // from a thread that got stuck in it

        struct SecondCrash {
            DWORD thread = 0;
            DWORD64 address = 0;
        };
        SecondCrash gSecondCrashes[8];
        std::atomic<int> gSecondCrashPlaces{0};   // handed out, past the array's end too
        std::atomic<int> gSecondCrashCount{0};    // filled in

        // Whether the calling thread is to report its crash, at `address`. A
        // thread that is not may hold a lock the other one's report needs, the
        // heap's say, and for that the waiting has an end: before the report is
        // written the thread takes it over, afterwards the program ends.
        bool ClaimReport(const void* address) {
            const DWORD self = GetCurrentThreadId();
            DWORD reporting = 0;
            if (gReportingThread.compare_exchange_strong(reporting, self) || reporting == self) return true;
            const int place = gSecondCrashPlaces++;
            if (place < static_cast<int>(sizeof(gSecondCrashes) / sizeof(gSecondCrashes[0]))) {
                gSecondCrashes[place].thread = self;
                gSecondCrashes[place].address = reinterpret_cast<std::uintptr_t>(address);
                ++gSecondCrashCount;
            }
            constexpr ULONGLONG kWriteMs = 90000;   // longer than the dump's writer has
            constexpr DWORD kReadMs = 600000;
            const ULONGLONG givesUp = GetTickCount64() + kWriteMs;
            while (!gReportWritten.load()) {
                if (GetTickCount64() >= givesUp && gReportingThread.compare_exchange_strong(reporting, self)) {
                    gReportTakenOver = true;
                    return true;
                }
                Sleep(50);
            }
            Sleep(kReadMs);
            return false;
        }

        // The crash of a thread that left the report to this one; null when it
        // had none.
        const SecondCrash* CrashOf(const ThreadState& state) {
            const int count = gSecondCrashCount.load();
            for (int i = 0; i < count; ++i) {
                if (gSecondCrashes[i].thread == state.id) return &gSecondCrashes[i];
            }
            return nullptr;
        }

        // The frame a thread's stack is worth reading from: the top, or past this
        // reporter and Windows' exception dispatch, where its own crash was.
        int FirstFrame(const ThreadState& state) {
            if (const SecondCrash* crash = CrashOf(state)) {
                for (int i = 0; i < state.frameCount; ++i) {
                    if (state.frames[i] == crash->address) return i;
                }
            }
            return 0;
        }

        // Whether the thread was waiting: it stands in a system call that does
        // nothing else. A program's idle workers all do.
        bool IsWaiting(const ThreadState& state) {
            if (state.frameCount <= 0 || CrashOf(state)) return false;
            const HMODULE module = ModuleAt(state.frames[0]);
            if (!module) return false;
            const auto* base = reinterpret_cast<const BYTE*>(module);
            DWORD nameRva = 0;
            const char* call =
                NearestExport(base, static_cast<DWORD>(state.frames[0] - reinterpret_cast<DWORD64>(base)), nameRva);
            if (!call || (std::strncmp(call, "Nt", 2) != 0 && std::strncmp(call, "Zw", 2) != 0)) return false;
            for (const char* wait : {"WaitFor", "DelayExecution", "RemoveIoCompletion", "SignalAndWait",
                                     "ReplyWaitReceive", "AlpcSendWaitReceive", "UserGetMessage", "UserMsgWaitFor",
                                     "UserWaitMessage"}) {
                if (std::strncmp(call + 2, wait, std::strlen(wait)) == 0) return true;
            }
            return false;
        }

        bool HasOwnCode(const ThreadState& state) {
            for (int i = 0; i < state.frameCount; ++i) {
                if (IsOwnCode(state.frames[i] - 1)) return true;
            }
            return false;
        }

        // `4321` or `4321, "vips worker"`.
        void FormatThreadId(DWORD id, const wchar_t* name, char* out, size_t capacity) {
            char narrow[96] = "";
            if (name[0]) WideCharToMultiByte(CP_ACP, 0, name, -1, narrow, sizeof(narrow) - 1, nullptr, nullptr);
            std::snprintf(out, capacity, narrow[0] ? "%lu, \"%s\"" : "%lu", static_cast<unsigned long>(id), narrow);
        }

        // "Crashed on a background thread (4321, "vips worker")."
        void FormatCrashedThread(char* out, size_t capacity) {
            wchar_t name[48];
            ReadThreadName(GetCurrentThread(), name, sizeof(name) / sizeof(wchar_t));
            char id[128];
            FormatThreadId(GetCurrentThreadId(), name, id, sizeof(id));
            std::snprintf(out, capacity, "Crashed on %s thread (%s).",
                          GetCurrentThreadId() == gSurvey.interfaceThread ? "the interface's" : "a background", id);
        }

        // "The interface's thread (1234) meanwhile:"
        // "A background thread (4321, "vips worker") meanwhile, waiting:"
        void FormatThreadHeading(const ThreadState& state, char* out, size_t capacity) {
            char id[128];
            FormatThreadId(state.id, state.name, id, sizeof(id));
            const bool isInterface = state.id == gSurvey.interfaceThread;
            std::snprintf(out, capacity, "%s (%s) %s:", isInterface ? "The interface's thread" : "A background thread",
                          id, CrashOf(state) ? "crashed in the same moment"
                              : IsWaiting(state) ? "meanwhile, waiting" : "meanwhile");
        }

        // The threads the message box has room for: the interface's, and one that
        // crashed too or was at work - in the program's own code, if there is
        // such a one. Each as an index into gSurvey.threads, -1 for none.
        struct TellingThreads {
            int interfaceThread = -1;
            int busy = -1;
        };

        TellingThreads FindTellingThreads() {
            TellingThreads telling;
            int best = 0;
            const int count = gSurvey.count.load();
            for (int i = 0; i < count; ++i) {
                const ThreadState& state = gSurvey.threads[i];
                if (state.id == gSurvey.interfaceThread) {
                    telling.interfaceThread = i;
                    continue;
                }
                const int worth = CrashOf(state) ? 3 : IsWaiting(state) ? 0 : HasOwnCode(state) ? 2 : 1;
                if (worth > best) {
                    best = worth;
                    telling.busy = i;
                }
            }
            return telling;
        }

        // "Other threads: 2 at work, 11 waiting."
        void FormatThreadCount(char* out, size_t capacity) {
            const int count = gSurvey.count.load();
            if (!gSurvey.crashedThread || (count == 0 && !gSurvey.complete.load())) {
                std::snprintf(out, capacity, "What the other threads were doing could not be found out.");
                return;
            }
            if (count == 0) {
                std::snprintf(out, capacity, "No other thread was running.");
                return;
            }
            int waiting = 0;
            int crashed = 0;
            for (int i = 0; i < count; ++i) {
                crashed += CrashOf(gSurvey.threads[i]) ? 1 : 0;
                waiting += IsWaiting(gSurvey.threads[i]) ? 1 : 0;
            }
            char also[48] = "";
            if (crashed) std::snprintf(also, sizeof(also), "%d crashed too, ", crashed);
            char more[64] = "";
            if (const int left = gSurvey.left.load())
                std::snprintf(more, sizeof(more), ", %d more not looked at", left);
            else if (!gSurvey.complete.load())
                std::snprintf(more, sizeof(more), ", and some that could not be looked at");
            std::snprintf(out, capacity, "Other threads: %s%d at work, %d waiting%s.", also,
                          count - waiting - crashed, waiting, more);
        }

        // "Memory: 412 MB in use by the program; 15204 of 24410 MB by all". A
        // failed allocation ends in abort() far from whatever took the memory,
        // and takes other programs down in the same moment: these two numbers
        // tell that case from every other.
        void FormatMemoryUse(char* out, size_t capacity) {
            out[0] = '\0';
            constexpr unsigned long long kMegabyte = 1024ull * 1024ull;
            PROCESS_MEMORY_COUNTERS process = {};
            process.cb = sizeof(process);
            MEMORYSTATUSEX system = {};
            system.dwLength = sizeof(system);
            if (!GetProcessMemoryInfo(GetCurrentProcess(), &process, sizeof(process)) ||
                !GlobalMemoryStatusEx(&system)) {
                return;
            }
            // Committed memory, not physical ("PagefileUsage" is a process's
            // commit charge): running out of it is what makes an allocation fail.
            std::snprintf(out, capacity, "Memory: %llu MB in use by the program; %llu of %llu MB by all",
                          static_cast<unsigned long long>(process.PagefileUsage) / kMegabyte,
                          static_cast<unsigned long long>(system.ullTotalPageFile - system.ullAvailPageFile) / kMegabyte,
                          static_cast<unsigned long long>(system.ullTotalPageFile) / kMegabyte);
        }

        LONG WINAPI UnhandledExceptionReporter(EXCEPTION_POINTERS* info) {
            // The survey itself, over a stack too corrupt to walk: the report
            // goes on with the threads it has.
            if (gSurvey.surveyor && GetCurrentThreadId() == gSurvey.surveyor) {
                ResumeStoppedThread();
                SetEvent(gSurvey.ended);
                Sleep(INFINITE);
            }
            const DWORD code = info && info->ExceptionRecord
                                   ? info->ExceptionRecord->ExceptionCode
                                   : 0;
            // A C++ exception nothing on this thread catches. Continued, the
            // throw returns to the C++ runtime, which calls std::terminate()
            // with the exception in hand and the stack still as it was - what
            // MinGW's own filter, which this one replaced, does. The report is
            // made there, with the exception's text.
            if (code == kGccThrowCode && !(info->ExceptionRecord->ExceptionFlags & EXCEPTION_NONCONTINUABLE))
                return EXCEPTION_CONTINUE_EXECUTION;
            // A corrupted heap is reported from HeapCorruptionReporter(), and
            // a Windows that also brings it to the filter would report it twice.
            static std::atomic<bool> heapReported{false};
            if (code == kHeapCorruptionCode && heapReported.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
            void* address = info && info->ExceptionRecord
                                ? info->ExceptionRecord->ExceptionAddress
                                : nullptr;
            if (!ClaimReport(address)) return EXCEPTION_CONTINUE_SEARCH;
            gReportedThread = GetCurrentThreadId();

            // The other threads before they have moved on. Then the dump: it is
            // the one thing that cannot be redone, and the message box below
            // blocks until somebody clicks it.
            SurveyOtherThreads();
            const bool dumped = WriteCrashDump(info);
            char dumpLine[MAX_PATH * 2 + 64] = "";
            if (dumped) {
                char dumpPath[MAX_PATH * 2] = "";
                WideCharToMultiByte(CP_ACP, 0, gCrashDumpPath, -1, dumpPath,
                                    sizeof(dumpPath), nullptr, nullptr);
                std::snprintf(dumpLine, sizeof(dumpLine), "Crash dump: %s", dumpPath);
            } else {
                std::snprintf(dumpLine, sizeof(dumpLine), "No crash dump could be written%s.",
                              gCrashDumpDir[0] ? "" : " (no dump folder)");
            }
            // Which module does the faulting address live in? For a packaged app
            // this is the single most useful fact in the report -- it separates
            // "our code" from "the GPU driver" from "a mismatched DLL".
            char moduleName[MAX_PATH] = "<unknown module>";
            HMODULE module = nullptr;
            if (address &&
                GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                       GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<LPCSTR>(address), &module) &&
                module) {
                GetModuleFileNameA(module, moduleName, MAX_PATH);
            }

            // An instruction fault is the one case where naming the exception is
            // not enough to act on, so it gets the bytes the CPU refused and what
            // this machine actually supports. Every other case — a stack overflow
            // above all, which runs this filter on the stack that just ran out —
            // keeps to the small buffer and the short message.
            char detail[512] = "";
            if (code == kAbortCode) {
                std::snprintf(detail, sizeof(detail), "Reason: %s",
                              gCrashReason[0] ? gCrashReason
                                              : "none was given. The call stack names the code that ended the program.");
            } else if (code == kHeapCorruptionCode) {
                std::snprintf(detail, sizeof(detail),
                              "The program wrote outside a block of memory, or freed one twice, some time "
                              "before this: the call stack names the code that noticed, not the code that did it.");
            } else if (IsEscapedCppException(code)) {
                std::snprintf(detail, sizeof(detail),
                              "A C++ exception was thrown where nothing could catch it: on a "
                              "background thread, or inside a window-procedure callback. The "
                              "address above is the unwinder, not the throw. Set "
                              "ULTRACANVAS_DEBUG_LOG to a file path and reproduce: the log names "
                              "the operation, the file and the error text.");
            } else if (code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_PRIV_INSTRUCTION) {
                char bytes[64] = "";
                FormatBytesAt(address, bytes, sizeof(bytes));
                std::snprintf(detail, sizeof(detail),
                              "This CPU: %s\nBytes at the fault: %s\nThe binary was built for a "
                              "CPU this one is not. Rebuild it with %s instead of -march=native "
                              "(or /arch:AVX*). Note the feature list above is what this machine "
                              "has: an instruction can be missing from it even when AVX2 is "
                              "present -- GFNI, VAES and VPCLMULQDQ belong to no -march level and "
                              "are picked up only from the build machine.",
                              gCrashCpuSummary, bytes[0] ? bytes : "<unreadable>",
                              gCrashMarchAdvice);
            }

            // The offset into the module and the function the fault is in.
            char location[260] = "";
            if (module) {
                char described[256] = "";
                DescribeCodeAddress(reinterpret_cast<DWORD64>(address), false, described,
                                    sizeof(described));
                std::snprintf(location, sizeof(location), " (%s)", described);
            }

            char message[1024];
            if (code == kAbortCode) {
                // No fault, so no address worth naming: it would be the one in
                // this reporter that abort() called.
                std::snprintf(message, sizeof(message), "%s crashed: the program ended itself (abort). %s",
                              gCrashAppName, gCrashOsVersion);
            } else {
                std::snprintf(message, sizeof(message),
                              "%s crashed: exception 0x%08lX (%s) at 0x%016llX%s in %s. %s",
                              gCrashAppName, static_cast<unsigned long>(code),
                              ExceptionCodeName(code),
                              static_cast<unsigned long long>(
                                  reinterpret_cast<std::uintptr_t>(address)),
                              location, moduleName, gCrashOsVersion);
            }
            char memory[160];
            FormatMemoryUse(memory, sizeof(memory));

            char crashedThread[200];
            FormatCrashedThread(crashedThread, sizeof(crashedThread));

            // How the thread got there. Not for a stack overflow, whose filter
            // runs on what is left of the exhausted stack.
            static DWORD64 frames[kStackFrames];
            int frameCount = 0;
#if defined(ULTRACANVAS_CRASH_CALL_STACK)
            if (code != EXCEPTION_STACK_OVERFLOW && info && info->ContextRecord &&
                !gWalkingCallStack.exchange(true)) {
                frameCount = CaptureOwnCallStack(*info->ContextRecord, frames, kStackFrames);
                gWalkingCallStack = false;
            }
#endif
            char threadCount[128];
            FormatThreadCount(threadCount, sizeof(threadCount));

            // The files hold all of it, the facts about the crash first.
            bool hasText = false;
            {
                ReportFiles files;
                hasText = files.HasText();
                const auto toFiles = [&files](const char* line) { files.Line(line); };
                files.Line(message);
                if (detail[0]) files.Line(detail);
                files.Line(crashedThread);
                if (frameCount) files.Line("Call stack:");
                EachFrame(frames, frameCount, kStackFrames, 0, toFiles);
                if (memory[0]) files.Line(memory);
                files.Line(dumpLine);
                files.Line(threadCount);
                const int others = gSurvey.count.load();
                for (int i = 0; i < others; ++i) {
                    const ThreadState& state = gSurvey.threads[i];
                    char heading[200];
                    FormatThreadHeading(state, heading, sizeof(heading));
                    files.Line(heading);
                    const int from = FirstFrame(state);
                    EachFrame(state.frames + from, state.frameCount - from, kStackFrames, 0, toFiles);
                }
            }
            gReportWritten = true;

            if (gCrashDialogAllowed) {
                // The box has to fit on a screen: the top of each stack with the
                // first of the program's own functions below it, and two other
                // threads. Static: it is a few kilobytes.
                static char box[16 * 1024];
                size_t used = 0;
                const auto toBox = [&used](const char* line) {
                    if (used) used = AppendText(box, sizeof(box), used, "\n", 1);
                    used = AppendText(box, sizeof(box), used, line, std::strlen(line));
                };
                toBox(message);
                if (detail[0]) toBox(detail);
                toBox(crashedThread);
                if (frameCount) toBox("Call stack:");
                EachFrame(frames, frameCount, 10, 4, toBox);
                const TellingThreads telling = FindTellingThreads();
                for (const int i : {telling.interfaceThread, telling.busy}) {
                    if (i < 0) continue;
                    const ThreadState& state = gSurvey.threads[i];
                    char heading[200];
                    FormatThreadHeading(state, heading, sizeof(heading));
                    toBox(heading);
                    const int from = FirstFrame(state);
                    EachFrame(state.frames + from, state.frameCount - from, 1, 4, toBox);
                }
                toBox(threadCount);
                if (memory[0]) toBox(memory);
                toBox(dumpLine);
                if (hasText) {
                    char textPath[MAX_PATH * 2] = "";
                    char textLine[sizeof(textPath) + 64];
                    WideCharToMultiByte(CP_ACP, 0, gCrashTextPath, -1, textPath, sizeof(textPath), nullptr, nullptr);
                    std::snprintf(textLine, sizeof(textLine), "This report with every thread: %s", textPath);
                    toBox(textLine);
                }
                if (dumped || hasText)
                    toBox(dumped && hasText ? "Attach both to the bug report." : "Attach it to the bug report.");
                MessageBoxA(nullptr, box, gCrashAppName, MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
            }
            // The thread that is stuck could keep Windows from ending the program.
            if (gReportTakenOver) TerminateProcess(GetCurrentProcess(), code);

            // Let the default handler run so a configured WER dump is still
            // produced; we only wanted the process to say something first.
            return EXCEPTION_CONTINUE_SEARCH;
        }

        // ===== THE ENDS THE FILTER NEVER HEARS OF =====
        // SetUnhandledExceptionFilter() is told of a fault nobody handled. A
        // program also ends in ways that are no such fault, and each of them
        // closed the window with no message, no log line and no dump:
        //
        //   abort(), and everything that ends in it: std::terminate() (an
        //   exception leaving a noexcept function or a destructor, a running
        //   std::thread destroyed), a failed assert(), a pure virtual call, a
        //   GLib fatal error - which is what an allocation GLib cannot make
        //   is. The runtime library ends the process with __fastfail, which
        //   goes past every handler. It raises SIGABRT first.
        //
        //   A corrupted heap. ntdll raises HEAP_CORRUPTION and ends the
        //   process itself, whatever the filter; vectored handlers come first
        //   and do see it.

        // abort() on this thread. Once this returns, abort() ends the process
        // as it would have, so Windows' own error report is still made.
        void AbortReporter(int) {
            if (gReportedThread == GetCurrentThreadId()) return;
            CONTEXT context = {};
            RtlCaptureContext(&context);
            EXCEPTION_RECORD record = {};
            record.ExceptionCode = kAbortCode;
            record.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
            record.ExceptionAddress = ProgramCounter(context);
            EXCEPTION_POINTERS info = {&record, &context};
            UnhandledExceptionReporter(&info);
        }

        LONG CALLBACK HeapCorruptionReporter(EXCEPTION_POINTERS* info) {
            if (info && info->ExceptionRecord && info->ExceptionRecord->ExceptionCode == kHeapCorruptionCode)
                UnhandledExceptionReporter(info);
            return EXCEPTION_CONTINUE_SEARCH;
        }

        std::terminate_handler gPreviousTerminate = nullptr;

        // Keeps what the exception said, then lets the runtime's own handler
        // print it and abort - which AbortReporter() reports.
        [[noreturn]] void TerminateReporter() {
            static std::atomic<bool> entered{false};
            if (!entered.exchange(true)) {
                if (std::current_exception()) {
                    try {
                        throw;
                    } catch (const std::exception& e) {
                        std::snprintf(gCrashReason, sizeof(gCrashReason),
                                      "a C++ exception that nothing could catch: %s", e.what());
                    } catch (...) {
                        std::snprintf(gCrashReason, sizeof(gCrashReason),
                                      "a C++ exception that nothing could catch, of a type that carries no text");
                    }
                } else {
                    std::snprintf(gCrashReason, sizeof(gCrashReason),
                                  "std::terminate() without an exception, as when a std::thread is destroyed "
                                  "while it still runs");
                }
            }
            if (gPreviousTerminate) gPreviousTerminate();
            std::abort();
        }

        // Once, however often the application is initialised.
        void InstallAbortReporters() {
            std::signal(SIGABRT, AbortReporter);   // again each time: raising it resets it
            static const PVOID heapHandler = AddVectoredExceptionHandler(1, HeapCorruptionReporter);
            (void)heapHandler;
            const std::terminate_handler previous = std::set_terminate(TerminateReporter);
            if (previous != TerminateReporter) gPreviousTerminate = previous;
            // For the calling thread, the one the interface runs on; each
            // thread has a reserve of its own.
            ULONG reserve = kCrashStackReserve;
            SetThreadStackGuarantee(&reserve);
        }

        // ===== THE EXIT WATCHDOG =====
        // A program whose last window has closed and whose main loop has
        // ended, but which then never finishes ending - a join that waits for
        // ever, a lock nobody gives back - is a process with no window that
        // keeps its files, its single-instance lock and its bus open: the next
        // start of a single-instance application says it is "already running"
        // until the old one is ended in Task Manager. Once the main loop has
        // ended, a thread waits; if the process is still there when the time is
        // up, it writes where the main thread stood (the log, a text file and a
        // minidump in the crash-dump folder) and ends the process.
        //
        // It cannot help after ExitProcess has begun: Windows kills every
        // other thread first, the watchdog with them.
        constexpr DWORD kExitWatchdogDefaultSeconds = 10;
        // The exit code of a process the watchdog ended, as `timeout` uses.
        constexpr UINT kExitWatchdogExitCode = 124;
        // Bumped by every arm and disarm: a watchdog whose generation is no
        // longer current lets the process be.
        std::atomic<unsigned> gExitWatchdogGeneration{0};

        struct ExitWatch {
            HANDLE mainThread = nullptr;   // the thread whose main loop ended
            unsigned generation = 0;
            DWORD seconds = 0;
        };

        // ULTRACANVAS_EXIT_WATCHDOG_SECONDS: whole seconds, 0 for none; the
        // default when unset or not a number.
        DWORD ExitWatchdogSeconds() {
            const std::string value = UltraCanvas::GetEnvUtf8("ULTRACANVAS_EXIT_WATCHDOG_SECONDS");
            if (value.empty()) return kExitWatchdogDefaultSeconds;
            DWORD seconds = 0;
            for (const char c : value) {
                if (c < '0' || c > '9' || seconds > 86400) return kExitWatchdogDefaultSeconds;
                seconds = seconds * 10 + static_cast<DWORD>(c - '0');
            }
            return seconds;
        }

        void ReportExitHang(const ExitWatch& watch) {
            char message[512];
            std::snprintf(message, sizeof(message),
                          "%s was still running %lu s after its main loop ended (its last window had "
                          "closed), so it has been ended. %s",
                          gCrashAppName, static_cast<unsigned long>(watch.seconds), gCrashOsVersion);

            // Where the main thread stood: the step of the shutdown that
            // never finished. Left suspended: the process ends next, and the
            // dump shows it where it stood.
            static DWORD64 frames[kStackFrames];
            int frameCount = 0;
#if defined(ULTRACANVAS_CRASH_CALL_STACK)
            if (watch.mainThread && SuspendThread(watch.mainThread) != static_cast<DWORD>(-1)) {
                static CONTEXT context;
                frameCount = CaptureStackOf(watch.mainThread, context, frames, kStackFrames);
            }
#endif
            const bool dumped = WriteCrashDump(nullptr, L"-exit");

            // The log, and the same beside the dump for a user without one.
            ReportFiles files;
            files.Line(message);
            if (frameCount) files.Line("Main thread:");
            EachFrame(frames, frameCount, kStackFrames, 0, [&files](const char* line) { files.Line(line); });
            if (dumped) {
                char dumpPath[MAX_PATH * 2] = "";
                char dumpLine[MAX_PATH * 2 + 64] = "";
                WideCharToMultiByte(CP_ACP, 0, gCrashDumpPath, -1, dumpPath, sizeof(dumpPath), nullptr, nullptr);
                std::snprintf(dumpLine, sizeof(dumpLine), "Dump: %s", dumpPath);
                files.Line(dumpLine);
            }
        }

        DWORD WINAPI ExitWatchdogMain(void* parameter) {
            const ExitWatch watch = *static_cast<ExitWatch*>(parameter);
            delete static_cast<ExitWatch*>(parameter);
            Sleep(watch.seconds * 1000);
            if (gExitWatchdogGeneration.load() == watch.generation) {
                ReportExitHang(watch);
                TerminateProcess(GetCurrentProcess(), kExitWatchdogExitCode);
            }
            if (watch.mainThread) CloseHandle(watch.mainThread);
            return 0;
        }

        void CopyToFixedBuffer(char* dest, size_t capacity, const std::string& source) {
            if (capacity == 0) return;
            const size_t count = source.size() < capacity - 1 ? source.size() : capacity - 1;
            std::memcpy(dest, source.data(), count);
            dest[count] = '\0';
        }

        std::string ProcessArchitecture() {
            SYSTEM_INFO info = {};
            GetNativeSystemInfo(&info);
            const char* machine = "unknown";
            switch (info.wProcessorArchitecture) {
                case PROCESSOR_ARCHITECTURE_AMD64: machine = "x64";   break;
                case PROCESSOR_ARCHITECTURE_ARM64: machine = "arm64"; break;
                case PROCESSOR_ARCHITECTURE_ARM:   machine = "arm";   break;
                case PROCESSOR_ARCHITECTURE_INTEL: machine = "x86";   break;
                default: break;
            }
            return std::string(sizeof(void*) == 8 ? "64-bit" : "32-bit") +
                   " process on " + machine;
        }

        bool ProcessIsElevated() {
            HANDLE token = nullptr;
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
            TOKEN_ELEVATION elevation = {};
            DWORD size = sizeof(elevation);
            const bool ok = GetTokenInformation(token, TokenElevation, &elevation,
                                                sizeof(elevation), &size) != 0;
            CloseHandle(token);
            return ok && elevation.TokenIsElevated != 0;
        }

        std::string CurrentModulePath() {
            wchar_t path[MAX_PATH * 2] = L"";
            if (GetModuleFileNameW(nullptr, path, MAX_PATH * 2) == 0) return "<unknown>";
            return Narrow(path);
        }

        std::string CurrentDirectory() {
            wchar_t path[MAX_PATH * 2] = L"";
            if (GetCurrentDirectoryW(MAX_PATH * 2, path) == 0) return "<unknown>";
            return Narrow(path);
        }

    } // namespace

    std::string DescribeWin32Error(unsigned long error) {
        char* buffer = nullptr;
        const DWORD length = FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr, static_cast<DWORD>(error),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<char*>(&buffer), 0, nullptr);

        std::string text;
        if (length && buffer) {
            text.assign(buffer, length);
            while (!text.empty() && (text.back() == '\r' || text.back() == '\n' ||
                                     text.back() == ' ' || text.back() == '.')) {
                text.pop_back();
            }
        }
        if (buffer) LocalFree(buffer);

        std::string out = std::to_string(error);
        if (!text.empty()) out += " (" + text + ")";
        return out;
    }

    bool AttachParentConsole() {
        // Already connected -- a launcher redirecting stderr to a file, or a
        // console subsystem build. Leave the existing streams alone.
        if (GetStdHandle(STD_ERROR_HANDLE) != nullptr &&
            GetStdHandle(STD_ERROR_HANDLE) != INVALID_HANDLE_VALUE) {
            return true;
        }
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
            return false;  // started from Explorer, or detached with `start`
        }

        (void)std::freopen("CONOUT$", "w", stdout);
        (void)std::freopen("CONOUT$", "w", stderr);
        (void)std::freopen("CONIN$",  "r", stdin);
        std::setvbuf(stderr, nullptr, _IONBF, 0);
        return true;
    }

    bool ReleaseOwnConsole() {
        // The log is written to this console when debugOutput is on, so a
        // developer who asked for it keeps the window.
        if (IsDebugOutputEnabled()) return false;
        // One process attached: ours, so Windows made the console for us. A
        // prompt that started us is attached as well; no console at all reads 0.
        DWORD processes[2];
        if (GetConsoleProcessList(processes, 2) != 1) return false;
        return FreeConsole() != 0;
    }

    std::string GetWindowsVersionString() {
        // RtlGetVersion is the only API that reports the true build number to a
        // process without a compatibility manifest; GetVersionEx would answer
        // "6.2" on both Windows 10 and 11, which is worse than useless in a
        // report that exists to tell the two apart.
        using RtlGetVersionFunc = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
        RTL_OSVERSIONINFOW version = {};
        version.dwOSVersionInfoSize = sizeof(version);

        if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll")) {
            // Via a generic function pointer: casting FARPROC straight to the
            // real signature is what -Wcast-function-type warns about.
            auto rtlGetVersion = reinterpret_cast<RtlGetVersionFunc>(
                reinterpret_cast<void (*)()>(GetProcAddress(ntdll, "RtlGetVersion")));
            if (rtlGetVersion && rtlGetVersion(&version) == 0) {
                // Windows 11 kept the major/minor of Windows 10; build 22000 is
                // the documented boundary between them.
                const char* name = "Windows";
                if (version.dwMajorVersion == 10) {
                    name = version.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10";
                }
                return std::string(name) + " (" +
                       std::to_string(version.dwMajorVersion) + "." +
                       std::to_string(version.dwMinorVersion) + " build " +
                       std::to_string(version.dwBuildNumber) + ")";
            }
        }
        return "Windows (version unavailable)";
    }

    void LogWindowsStartupBanner(const std::string& appName) {
        if (!IsDebugOutputEnabled()) return;

        debugOutput << "UltraCanvas: ===== startup =====" << std::endl;
        debugOutput << "UltraCanvas: app          = " << appName << std::endl;
        debugOutput << "UltraCanvas: os           = " << GetWindowsVersionString() << std::endl;
        debugOutput << "UltraCanvas: architecture = " << ProcessArchitecture() << std::endl;
        debugOutput << "UltraCanvas: cpu          = " << CpuSummary() << std::endl;
        debugOutput << "UltraCanvas: executable   = " << CurrentModulePath() << std::endl;
        debugOutput << "UltraCanvas: working dir  = " << CurrentDirectory() << std::endl;
        debugOutput << "UltraCanvas: elevated     = " << (ProcessIsElevated() ? "yes" : "no") << std::endl;
        debugOutput << "UltraCanvas: ansi codepage= " << GetACP() << std::endl;
        // The effective value, not the launcher's: SetupBundledFontconfig() has
        // already run by this point and replaces a FONTCONFIG_FILE that names a
        // file which is not there. Logging whether the file exists is what makes
        // the line worth having -- "missing" here would mean that repair did not
        // happen, and text rendering is about to go wrong.
        if (const std::string fontconfig = UltraCanvas::GetEnvUtf8("FONTCONFIG_FILE"); !fontconfig.empty()) {
            std::error_code ec;
            const bool present = std::filesystem::exists(UltraCanvas::PathFromUtf8(fontconfig), ec);
            debugOutput << "UltraCanvas: FONTCONFIG_FILE = " << fontconfig
                        << (present ? " (present)" : " (MISSING)") << std::endl;
        }
    }

    void InstallWindowsCrashReporter(const std::string& appName) {
        CopyToFixedBuffer(gCrashAppName, sizeof(gCrashAppName), appName);
        CopyToFixedBuffer(gCrashOsVersion, sizeof(gCrashOsVersion), GetWindowsVersionString());
        // Captured now, while the process is healthy: CPUID and the feature
        // queries are not things to be doing inside the filter.
        CopyToFixedBuffer(gCrashCpuSummary, sizeof(gCrashCpuSummary), CpuSummary());
        // Name the level this machine actually satisfies, so the advice is a flag
        // the builder can paste rather than a generic "lower the baseline".
        CopyToFixedBuffer(gCrashMarchAdvice, sizeof(gCrashMarchAdvice),
                          "-march=x86-64-v" +
                              std::to_string(X86_64Level(DetectCpuFeatures())));
        gCrashDialogAllowed = !DialogsSuppressed();

        // The dump writer and its folder, resolved while everything works.
        // dbghelp.dll ships with Windows; nothing links against it, so a
        // system without it (there is none) merely writes no dump. The
        // module stays loaded for the life of the process - a crash handler
        // cannot load anything.
        gMiniDumpWriteDump = nullptr;
        if (HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll")) {
            gMiniDumpWriteDump = reinterpret_cast<MiniDumpWriteDumpFn>(
                reinterpret_cast<void (*)()>(GetProcAddress(dbghelp, "MiniDumpWriteDump")));
        }
        const DWORD programPath = GetModuleFileNameW(nullptr, gProgramPath, MAX_PATH * 2);
        if (programPath == 0 || programPath >= MAX_PATH * 2) gProgramPath[0] = L'\0';
        {
            // The app name as a file-name stem: letters, digits, '-' and '_'.
            size_t n = 0;
            for (const char* c = gCrashAppName; *c && n + 1 < 64; ++c) {
                const bool ok = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
                                (*c >= '0' && *c <= '9') || *c == '-' || *c == '_';
                if (ok) gCrashDumpBaseName[n++] = static_cast<wchar_t>(*c);
            }
            if (n == 0) { std::wmemcpy(gCrashDumpBaseName, L"UltraCanvas", 12); n = 11; }
            gCrashDumpBaseName[n] = L'\0';
        }
        if (!EnvFlagSet("ULTRACANVAS_NO_CRASH_DUMP")) PrepareCrashDumpDir();

        // Resolve the log path here rather than asking the debug sink for it:
        // the crash path must not touch the sink's stream or its mutex. Only a
        // ULTRACANVAS_DEBUG_LOG that names a file gives the handler somewhere to
        // write; the keyword values ("1", "stderr", ...) mean a console sink,
        // which a crashing GUI process cannot use.
        gCrashLogPath[0] = L'\0';
        if (const std::string value = UltraCanvas::GetEnvUtf8("ULTRACANVAS_DEBUG_LOG"); !value.empty()) {
            const bool isKeyword = value == "0" || value == "1" || value == "-" ||
                                   value == "on" || value == "off" || value == "no" ||
                                   value == "yes" || value == "none" || value == "true" ||
                                   value == "false" || value == "stderr";
            if (!value.empty() && !isKeyword) {
                const std::wstring wide = Widen(value);
                if (wide.size() < MAX_PATH * 2) {
                    std::wmemcpy(gCrashLogPath, wide.c_str(), wide.size() + 1);
                }
            }
        }

        gProgramModule = GetModuleHandleW(nullptr);
        gFrameworkModule = ModuleAt(reinterpret_cast<std::uintptr_t>(&InstallWindowsCrashReporter));
        StartSurveyor();
        SetUnhandledExceptionFilter(UnhandledExceptionReporter);
        InstallAbortReporters();
    }

    void ArmWindowsExitWatchdog() {
        const unsigned generation = ++gExitWatchdogGeneration;
        const DWORD seconds = ExitWatchdogSeconds();
        if (seconds == 0) return;
        auto* watch = new ExitWatch;
        watch->generation = generation;
        watch->seconds = seconds;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &watch->mainThread,
                        THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
        HANDLE thread = CreateThread(nullptr, 0, ExitWatchdogMain, watch, 0, nullptr);
        if (thread) {
            CloseHandle(thread);
        } else {
            if (watch->mainThread) CloseHandle(watch->mainThread);
            delete watch;
        }
    }

    void DisarmWindowsExitWatchdog() {
        ++gExitWatchdogGeneration;
    }

    void ReportWindowsEventException(const std::string& where, const std::string& what) {
        debugOutput << "UltraCanvas: exception escaped the " << where
                    << " handler: " << what << std::endl;

        // Once per process: the handler that threw is normally hit again by
        // the next event of the same kind (every mouse move, every repaint),
        // and a dialog per event would be a storm the user cannot get out of.
        static std::atomic<bool> reported{false};
        if (reported.exchange(true)) return;
        if (DialogsSuppressed()) return;

        const std::string message =
                std::string(gCrashAppName) + ": an error occurred while handling " + where +
                ":\n\n" + what +
                "\n\nThe operation was abandoned. Further errors of this kind are only "
                "written to the log (set ULTRACANVAS_DEBUG_LOG to a file path).";
        MessageBoxA(nullptr, message.c_str(), gCrashAppName,
                    MB_OK | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST);
    }

    void ReportWindowsStartupFailure(const std::string& stage, const std::string& detail) {
        const std::string message = stage + (detail.empty() ? "" : ": " + detail);
        debugOutput << "UltraCanvas: FATAL " << message << std::endl;
        ShowErrorDialog("UltraCanvas: startup failed",
                        message +
                            "\n\n" + GetWindowsVersionString() +
                            "\n" + CurrentModulePath() +
                            "\n\nSet ULTRACANVAS_DEBUG_LOG to a file path and start the "
                            "application again for a full log.");
    }

    namespace {

        bool SameProgram(HANDLE process) {
            wchar_t theirs[MAX_PATH * 2] = L"";
            wchar_t ours[MAX_PATH * 2] = L"";
            DWORD theirSize = MAX_PATH * 2;
            DWORD ourSize = MAX_PATH * 2;
            return QueryFullProcessImageNameW(process, 0, theirs, &theirSize) &&
                   QueryFullProcessImageNameW(GetCurrentProcess(), 0, ours, &ourSize) &&
                   CompareStringOrdinal(theirs, -1, ours, -1, TRUE) == CSTR_EQUAL;
        }

        // `arguments` is what follows kWriteDumpArgument.
        bool WriteDumpOfOtherProcess(const wchar_t* arguments) {
            wchar_t* at = nullptr;
            const DWORD pid = std::wcstoul(arguments, &at, 10);
            const DWORD thread = std::wcstoul(at, &at, 10);
            const unsigned long long info = std::wcstoull(at, &at, 16);
            while (*at == L' ' || *at == L'"') ++at;
            wchar_t path[MAX_PATH * 2] = L"";
            size_t length = 0;
            while (at[length] && at[length] != L'"' && length + 1 < MAX_PATH * 2) ++length;
            std::wmemcpy(path, at, length);

            HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_DUP_HANDLE, FALSE, pid);
            // Only this same program's: an application is no tool for reading
            // another program's memory.
            if (!process || !SameProgram(process)) return false;
            HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
            const auto write = dbghelp ? reinterpret_cast<MiniDumpWriteDumpFn>(reinterpret_cast<void (*)()>(
                                             GetProcAddress(dbghelp, "MiniDumpWriteDump")))
                                       : nullptr;
            if (!write) return false;
            HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;
            MINIDUMP_EXCEPTION_INFORMATION exception = {};
            exception.ThreadId = thread;
            exception.ExceptionPointers = reinterpret_cast<EXCEPTION_POINTERS*>(static_cast<std::uintptr_t>(info));
            exception.ClientPointers = TRUE;   // an address in the crashed process
            // It fails when the program's list of libraries is just being
            // changed. Between two tries the program's threads run on.
            constexpr int kTries = 20;
            BOOL ok = FALSE;
            for (int i = 0; i < kTries && !ok; ++i) {
                if (i > 0) {
                    Sleep(25);
                    SetFilePointer(file, 0, nullptr, FILE_BEGIN);
                    SetEndOfFile(file);
                }
                ok = write(process, pid, file, kCrashDumpType, info ? &exception : nullptr, nullptr, nullptr);
            }
            CloseHandle(file);
            return ok != FALSE;
        }

        // Constructed while the process loads. In all but a dump's writer it
        // reads the command line and does nothing.
        const struct DumpWriterProcess {
            DumpWriterProcess() {
                const wchar_t* at = GetCommandLineW();
                if (*at != L'"') return;   // the writer's is quoted
                at = std::wcschr(at + 1, L'"');
                if (!at || at[1] != L' ') return;
                at += 2;
                constexpr size_t length = sizeof(kWriteDumpArgument) / sizeof(wchar_t) - 1;
                if (std::wcsncmp(at, kWriteDumpArgument, length) != 0) return;
                TerminateProcess(GetCurrentProcess(), WriteDumpOfOtherProcess(at + length) ? 0 : 1);
            }
        } gDumpWriterProcess;

    } // namespace

} // namespace UltraCanvas
