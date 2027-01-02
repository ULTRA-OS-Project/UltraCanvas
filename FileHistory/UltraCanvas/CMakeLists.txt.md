# UltraCanvas/CMakeLists.txt

- **1.5.10** (2027-01-02) Wayland: wlr-screencopy and xdg-output; XFixes for the pointer in a recording
- **1.5.9** (2026-12-28) uc-localisation: UltraLocalisationOrder.cpp
- **1.5.8** the system's audio decoder on Windows, macOS, iOS and Android; libopusenc without a pkg-config file
- **1.5.7** uc-audiofx: the time stretch
- **1.5.6** uc-audiofx: loudness, noise reduction; KissFFT is compiled there, once
- **1.5.5** uc-audiofx: the AudioFX module, effects on decoded sound, in every build
- **1.5.4** WebAssembly builds keep the XAR plugin (zlib only): the Vector plugin reads .xar there too
- **1.5.3** uc-localisation links CoreFoundation on Apple (the system's number and date formats)
- **1.5.2** core/UltraCanvasSlideShowPlayer.cpp: the slide show player and the presenter view
- **1.5.1** an iOS, tvOS, visionOS or watchOS configure stops with a message naming the missing backend
- **1.5.0** ultracanvas-module-link-probes: every module archive linked on its own, whole, with no core, so an undeclared dependency fails here
- **1.4.9** uc-net links UltraCanvasTextUtils, so a program that links UltraNet without the core (ultradbadmin-relay) resolves Trim and Base64Encode
- **1.4.8** the static link cycle between the core and UltraRTC is declared, so a static build links
- **1.4.7**
