// core/UltraRTC/UltraRTCVersion.h
// UltraRTC - the version of the UltraRtc_* API (internal). One definition,
// so the engine build and the build without an engine answer the same.
// Version: 0.5.0 - API 0.5.0: UltraRtc_GetSilentDevices
// Version: 0.4.0 - API 0.4.0: UltraRtc_SetPreferredDevices answers UltraRtcDevicesMoved; UltraRtcDevices' names
// Version: 0.3.0 - API 0.3.0: UltraRtc_SetPreferredDevices, UltraRtc_GetPreferredDevices
// Version: 0.2.0 - API 0.2.0: UltraRtc_SetVideoConfig
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

// The version of the public surface in UltraRTCCore.h / UltraRTCTypes.h, not
// of the engine behind it (UltraRtc_GetCapabilities().engine names that).
// It moves when a function or a type a caller sees changes.
#define ULTRARTC_API_VERSION "0.5.0"
