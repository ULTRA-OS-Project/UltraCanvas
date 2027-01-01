# UltraCanvas/OS/Android/UltraCanvasAndroidWindow.cpp

- **1.7.0** (2026-12-16) the soft keyboard: the window is laid out in the part of the screen above it, and the buffer stays at the window's own size (no stretching)
- **1.6.0** one of the phone's stack of windows: presents only while it has the screen
- **1.5.0** desktop mode: a window of the embedded window manager
- **1.4.0** the destructor releases the native half (the drawing surface)
- **1.3.0** in-place rotation: re-read the window's own size, log each new frame size, and no blank frame on resize
- **1.2.0** surface at the window's real pixel size, not logical x scale
- **1.1.0** logs the first frame it presents, for the emulator smoke test
- **1.0.0**
