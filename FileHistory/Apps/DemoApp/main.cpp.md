# Apps/DemoApp/main.cpp

- **1.0.9** (2026-10-20) no "Build Date" line: __DATE__ / __TIME__ made main.cpp.o miss ccache on every build
- **1.0.8** Builds for iOS: the body is ultracanvas_app_main(), as on Android
- **1.0.7** Initialize is given the name "UltraCanvasDemo", not argv[0]
- **1.0.6** --audit-layout runs in the bundled Ubuntu 12, whatever the desktop's font
- **1.0.5** --audit-layout [--pseudo-loc] [--audit-page <id>]
- **1.0.4** Builds for Android: the body is ultracanvas_app_main(), which OS/Android's android_main() calls, and the X11 and signal setup stay on desktop Linux
- **1.0.3** Builds for the browser: the application object outlives main(), and ?component= / ?about= stand in for the arguments
- **1.0.2** --help prints to stdout, a bad argument to stderr
