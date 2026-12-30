// include/UltraCanvasLaunchScreen.h
// The monitor a program is started from, handed to the program started: its
// first window opens there, not on the primary monitor. An application does
// nothing for it - the framework does both ends:
//
//   - Starting: LaunchDetachedProcess, ShellLaunchProcess and
//     UltraCanvasDesktopShell::LaunchProgram / LaunchApplication tell the new
//     program the monitor of the window the person is working in. A desktop,
//     which knows better which monitor was clicked, says it with a provider:
//
//       SetLaunchScreenProvider([this](LaunchScreen& screen) {
//           screen = {area.x, area.y, area.width, area.height, true};
//           return true;
//       });
//
//   - Started: the first Standard window with neither a place nor a parent
//     opens on that monitor (UltraCanvasWindowBase::Create). A start handed
//     to a copy already running takes the monitor along
//     (UltraCanvasSingleInstance): a hidden window opens there, and one that
//     is open moves there when the starter asks for it (moveOpenWindow).
//
// It travels in the environment of the program started
// (ULTRACANVAS_LAUNCH_SCREEN), with the time: a program of someone else's
// passes its environment on to what it starts much later, and an old monitor
// is not meant for that.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

    struct LaunchScreen {
        // The monitor, in the units of UltraCanvasDesktopShell::ListScreens.
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        // A copy already running moves the window it has open there too: a
        // desktop's click asks for the window here. False for a program that
        // opens a file in another, whose window stays where the person put it.
        bool moveOpenWindow = false;

        bool IsValid() const { return width > 0 && height > 0; }
        bool Contains(int px, int py) const {
            return px >= x && px < x + width && py >= y && py < y + height;
        }
    };

    // "x,y,width,height,move", and back; false for anything else.
    std::string LaunchScreenToText(const LaunchScreen& screen);
    bool LaunchScreenFromText(const std::string& text, LaunchScreen& screen);

    // Which monitor the programs started from now on open on: asked at each
    // start, false for none. Asked on the thread that set it only - the UI
    // thread - so a program started from another carries no monitor. Empty
    // takes it away. The application sets one of its own (the monitor of the
    // active window) unless there is one already.
    void SetLaunchScreenProvider(std::function<bool(LaunchScreen& screen)> provider);
    bool HasLaunchScreenProvider();
    bool CurrentLaunchScreen(LaunchScreen& screen);

    // The variable for a program started now; empty when no monitor is known.
    std::vector<std::pair<std::string, std::string>> LaunchScreenEnvironment();
    // Where the start cannot carry an environment (a Windows package's
    // application, started by the system): left for the next program that
    // starts, for a few seconds. Does nothing elsewhere.
    void LeaveLaunchScreenForNextStart();

    // The monitor this program was started from; false when nobody said, or
    // it was used (ForgetStartScreen) or is too old. The variable is taken out of this
    // process's environment by the first call.
    bool GetStartScreen(LaunchScreen& screen);
    void ForgetStartScreen();

} // namespace UltraCanvas
