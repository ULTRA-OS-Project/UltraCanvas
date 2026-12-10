- **Tests: StartPageTest, AppSettingsTest and ProxySettingsTest no longer
  hang on Windows after their last line.** StartPageTest printed
  "58 checks, 0 failures" and then never ended (PR #1480, again on PR #1503).
  The hang report's debugger found one thread left: `ExitProcess` ->
  `LdrShutdownProcess` -> KernelBase's own detach code, waiting on a one-time
  initialisation (`RtlRunOnceExecuteOnce`) that a thread Windows had already
  ended was inside. No UltraCanvas frame is on that stack and the tests start
  no thread, so the three now end through `UltraCanvasTest::EndTest`
  (`Tests/TestProcessExit.h`): the output flushed, then `TerminateProcess` on
  the process itself with the test's code, which skips the DLL unload. On
  other platforms it returns the code as before. The hang report stays round
  them, for a hang before that point.
