- **Removed: `UltraCanvas/OS/BSD/`.** The folder was never part of any build and
  could not have been: its application source was missing, and its window
  source included a header that no longer exists. Nothing changes for a BSD:
  CMake picks the X11 backend in `OS/Linux/` there, as before.
