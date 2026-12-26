// Apps/UltraAIApp/UltraAIPoolBackground.h
// Sharing with an Ultra AI Pool while UltraAI is closed: this program again,
// started without a window (`--pool-background`) when the user signs in and
// by UltraAI itself. It runs as the user and only while the user is signed
// in - no system service, nothing to install and no administrator to ask.
//
// Whether it is wanted is the computer's own startup list
// (UltraCanvasLaunchAtLogin.h), where the user can also turn it off. While it
// is, it alone shares and UltraAI only shows what it does:
//
//   UltraAI   writes pool.json (what is offered, when, on or off), the
//             endpoints and the credentials, as always
//   it        looks at these files every second or two and follows them;
//             writes pool-status.json, its status
//
// Only one program shares: it holds pool-share.lock for as long as it runs,
// which is also how UltraAI sees that it does. A newer copy takes over from
// an older one (pool-background names the newest): after an update, or when
// the user has signed in again.
//
// It ends by itself when sharing is off, the pool was left, the startup
// entry is off, UltraAI was removed or the user has signed out.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAIPool.h"

#include <string>

namespace UltraAIApp {

inline constexpr const char* kPoolBackgroundOption = "--pool-background";

// The program itself: returns when it has ended. Before any window or
// application object is made.
int RunPoolBackground();

// Whether this install can do it: not on a phone or in a browser, in a
// Flatpak, a Snap, an MSIX package or the Mac App Store's sandbox.
bool PoolBackgroundAvailable();
// Whether it is in the startup list, and on there.
bool PoolBackgroundOn();
// Turning on renews an entry: with the program's place after an update.
bool SetPoolBackground(bool on, std::string& error);
// Start it now. One that runs already gives way to it.
bool StartPoolBackground(std::string& error);
// Whether a program shares this computer now, this one included.
bool PoolIsBeingShared();

// What the background program says about itself; false when it says nothing.
struct PoolBackgroundStatus {
    UltraAI::PoolShareStatus status;
    std::string version;                // ULTRAAI_APP_VERSION of the program that runs
};
bool ReadPoolBackgroundStatus(PoolBackgroundStatus& out);

} // namespace UltraAIApp
