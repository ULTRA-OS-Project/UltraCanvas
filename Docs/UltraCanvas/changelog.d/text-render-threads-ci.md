- **For tests:** `TextRenderThreadsTest` - text drawn on five threads at once,
  which crashed UltraFiler and ChatCube on Windows - now runs on the Windows
  and macOS CI rows too, not on Linux alone
  (`ULTRACANVAS_BUILD_TEXT_RENDER_TESTS`, `Tests/TextRenderThreadsTests.cmake`).
  `ULTRACANVAS_TEST_TEXT_RENDER_REQUIRED` makes a skip a failure there.
