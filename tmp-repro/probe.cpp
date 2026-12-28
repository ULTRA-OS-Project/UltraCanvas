// Temporary: which step of a snapshot dump fails or waits. probe.exe <variant> <busy 0/1>
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
static HANDLE out; static LARGE_INTEGER freq, t0;
static void Say(const char* what, long long a = 0, long long b = 0) {
    LARGE_INTEGER t; QueryPerformanceCounter(&t); char line[200];
    int n = wsprintfA(line, "  %5d ms %s 0x%I64x 0x%I64x\r\n", (int)((t.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart), what, a, b);
    DWORD w; WriteFile(out, line, n, &w, nullptr);
}
typedef DWORD(WINAPI* Cap)(HANDLE, DWORD, DWORD, HANDLE*); typedef DWORD(WINAPI* Query)(HANDLE, int, void*, DWORD); typedef DWORD(WINAPI* Free)(HANDLE, HANDLE);
typedef BOOL(WINAPI* Dump)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
static Cap cap; static Query query; static Free freeS; static Dump dump; static int variant; static int seen[64]; static int calls;
static BOOL CALLBACK Cb(PVOID, PMINIDUMP_CALLBACK_INPUT in, PMINIDUMP_CALLBACK_OUTPUT o) {
    if (in->CallbackType < 64 && !seen[in->CallbackType]++) Say("callback type", in->CallbackType, ++calls);
    if (in->CallbackType == 16) o->Status = S_FALSE;
    return TRUE;
}
static LONG WINAPI Filter(EXCEPTION_POINTERS* info) {
    HANDLE file = CreateFileW(L"probe.dmp", GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    MINIDUMP_EXCEPTION_INFORMATION ex = {GetCurrentThreadId(), info, FALSE};
    MINIDUMP_CALLBACK_INFORMATION cb = {Cb, nullptr};
    const MINIDUMP_TYPE type = variant == 3 ? MiniDumpNormal : (MINIDUMP_TYPE)(MiniDumpWithIndirectlyReferencedMemory | MiniDumpScanMemory | MiniDumpWithDataSegs | MiniDumpWithHandleData | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
    // 0: as in the reporter; 1: all of Microsoft's sample; 2: memory only; 3: normal dump; 4: the clone's own handle; 5: sample, no exception
    DWORD flags = 0x200001BD; if (variant == 1 || variant == 5) flags = 0xAC0003FD; if (variant == 2 || variant == 4) flags = 0x20000001;
    Say("begin", flags); HANDLE snap = nullptr;
    DWORD e = cap(GetCurrentProcess(), flags, CONTEXT_ALL, &snap); Say("captured", e, (long long)snap);
    if (e == 0) {
        HANDLE target = snap;
        if (variant == 4) { HANDLE clone = nullptr; Say("query clone", query(snap, 1, &clone, sizeof clone), (long long)clone); target = clone; }
        SetLastError(0);
        BOOL ok = dump(target, variant == 4 ? GetProcessId(target) : GetCurrentProcessId(), file, type, variant == 5 ? nullptr : &ex, nullptr, variant == 4 ? nullptr : &cb);
        Say("dumped", ok, GetLastError());
        LARGE_INTEGER size; GetFileSizeEx(file, &size); Say("size", size.QuadPart);
        Say("freed", freeS(GetCurrentProcess(), snap));
    }
    CloseHandle(file); TerminateProcess(GetCurrentProcess(), 7); return 0;
}
int main(int, char** argv) {
    out = GetStdHandle(STD_OUTPUT_HANDLE); variant = std::atoi(argv[1]); QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0);
    HMODULE k = GetModuleHandleW(L"kernel32.dll"); cap = (Cap)(void*)GetProcAddress(k, "PssCaptureSnapshot"); query = (Query)(void*)GetProcAddress(k, "PssQuerySnapshot"); freeS = (Free)(void*)GetProcAddress(k, "PssFreeSnapshot");
    dump = (Dump)(void*)GetProcAddress(LoadLibraryW(L"dbghelp.dll"), "MiniDumpWriteDump"); Say("resolved", (long long)cap, (long long)dump);
    if (!cap || !dump) return 3;
    SetUnhandledExceptionFilter(Filter);
    if (argv[2][0] == '1') for (int i = 0; i < 4; ++i) std::thread([] { for (SIZE_T s = 20000;; s = s < 200000 ? s + 4096 : 20000) HeapFree(GetProcessHeap(), 0, HeapAlloc(GetProcessHeap(), 0, s)); }).detach();
    Sleep(100); volatile int* volatile p = nullptr; *p = 1; return 9;
}
