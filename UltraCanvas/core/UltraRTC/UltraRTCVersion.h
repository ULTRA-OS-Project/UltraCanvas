// core/UltraRTC/UltraRTCVersion.h
// UltraRTC - the version of the UltraRtc_* API (internal). One definition,
// so the engine build and the build without an engine answer the same.
// Author: UltraCanvas Framework
#pragma once

// The version of the public surface in UltraRTCCore.h / UltraRTCTypes.h, not
// of the engine behind it (UltraRtc_GetCapabilities().engine names that).
// It moves when a function or a type a caller sees changes.
#define ULTRARTC_API_VERSION "0.5.0"
