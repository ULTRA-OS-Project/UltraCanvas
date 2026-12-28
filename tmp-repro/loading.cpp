// Temporary: a crash while other threads load and free libraries.
#include "UltraCanvasWindowsDiagnostics.h"
#include <windows.h>
#include <thread>
int main() {
    UltraCanvas::InstallWindowsCrashReporter("CrashReporterTest");
    for (const wchar_t* dll : {L"winmm.dll", L"version.dll", L"wtsapi32.dll"})
        std::thread([dll] { for (;;) if (HMODULE m = LoadLibraryW(dll)) FreeLibrary(m); }).detach();
    Sleep(100);
    volatile int* volatile nowhere = nullptr;
    *nowhere = 1;
    return 9;
}
