// Tests/TestProcessExit.h
// Ending a headless test once its result is printed, without Windows'
// unload of the process's DLLs.
//
// Why: StartPageTest on Windows printed "58 checks, 0 failures", returned
// from main and then never ended (PR #1480, again on PR #1503). The debugger
// the hang report attached found one thread left, in ExitProcess ->
// LdrShutdownProcess -> KernelBase's own detach code, waiting on a one-time
// initialisation (RtlRunOnceExecuteOnce) that never completes. ExitProcess
// ends every other thread first - the loader's worker threads and the
// thread-pool threads system DLLs start included - and a one-time
// initialisation one of them was inside stays "in progress" for ever. No
// UltraCanvas code is on that stack and the test starts no thread of its
// own, so there is nothing of ours to put right; what the test can do is not
// go through that phase. TerminateProcess on itself ends the process at once
// with the code given: no DLL detach, no static destructors, no atexit.
// Everything the test printed is flushed first, so ctest sees all of it.
//
// Elsewhere the code is returned and main returns it as before.
//
//     return UltraCanvasTest::EndTest(g_failures == 0 ? 0 : 1);
//
// Only for a test whose result is complete when it is called: nothing that
// has to happen at exit (a file a destructor writes, a check in atexit) runs
// on Windows.
//
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include <cstdio>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace UltraCanvasTest {

inline int EndTest(int code) {
    std::fflush(nullptr);
#ifdef _WIN32
    ::TerminateProcess(::GetCurrentProcess(), static_cast<UINT>(code));
#endif
    return code;
}

} // namespace UltraCanvasTest
