// include/UltraCanvasSystemPowerBackend.h
// Internal contract between UltraCanvasSystemPower and its per-platform
// backend. Applications include UltraCanvasSystemPower.h instead. The core
// checks the arguments and fills a missing reason.
// Version: 1.1.0 - Windows and macOS have a backend of their own
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASSYSTEMPOWERBACKEND_H
#define ULTRACANVASSYSTEMPOWERBACKEND_H

#include "UltraCanvasSystemPower.h"

// A platform has a native backend when one of the OS/<Platform> files is
// compiled into the build; everything else links the fallback in the core.
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(_WIN32) || \
    (defined(__APPLE__) && !defined(ULTRACANVAS_IOS))
    #define ULTRACANVAS_SYSTEMPOWER_NATIVE 1
#endif

namespace UltraCanvas {
namespace SystemPowerBackend {

    std::string BackendName();
    bool HasSystemPowerManager(std::string& name);
    int  IdleSeconds();
    bool IsIdleInhibited(std::string& who);
    bool ServeIdleInhibition(std::string& error);
    void StopServingIdleInhibition();
    int  ScreenBrightness();
    bool SetScreenBrightness(int percent, std::string& error);
    bool IsOnBattery();
    bool CanSuspend();
    bool Suspend(std::string& error);

} // namespace SystemPowerBackend
} // namespace UltraCanvas

#endif // ULTRACANVASSYSTEMPOWERBACKEND_H
