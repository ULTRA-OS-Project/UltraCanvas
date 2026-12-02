- **Build: MobilePC builds UltraDesktop's sources from UltraDesktop's own
  list.** `Apps/UltraDesktop/UltraDesktopSources.cmake` names the desktop's
  `ui/*.cpp` once, and `Apps/UltraDesktop/CMakeLists.txt` and
  `Apps/MobilePC/CMakeLists.txt` both include it. MobilePC kept a copy of the
  list, so a file added to UltraDesktop alone built everywhere but Android,
  where `libMobilePC.so` then failed to link (the traffic panel did exactly
  that).
- **CI: the Wayland GL check goes straight to the software renderer.** The
  runner has no GPU, and Mesa looked for a device and a Vulkan driver (zink)
  before settling on llvmpipe; now and then the check failed with no verdict
  from the GL child at all - not even `gl=none` - which points at that
  probing outlasting the 15 s `DesktopShellTest` waited, or ending the child. The sway step now sets
  `LIBGL_ALWAYS_SOFTWARE=1` and `GALLIUM_DRIVER=llvmpipe`, the test waits
  45 s and reads the verdict once more after the child has ended, and its
  message carries the child's exit code. A surface that gets no context is
  still a failure (`gl=none`).
