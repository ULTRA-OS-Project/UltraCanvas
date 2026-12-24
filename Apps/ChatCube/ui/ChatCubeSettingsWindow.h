// Apps/ChatCube/ui/ChatCubeSettingsWindow.h
// ChatCube's settings window, opened by the gear in the sidebar - built like
// UltraFiler's: a tree of sections on the left (each with its pages), the
// chosen page on the right, a bar at the foot with the page's "Restore
// defaults" on the left and Close on the right.
//
//   | General        | Time & date                                        |
//   |   Startup      | How times and dates are written in the lists:      |
//   | Appearance     |                                                    |
//   |   Look         |                                                    |
//   |   Time & date  |   (o) 14:05   ( ) 2:05 PM                          |
//   | Display        |   (o) 31.10.2026 ...                               |
//   |   Feature icons|                                                    |
//   |   Magnification glass                                               |
//   | Messages       |                                                    |
//   |   Sending      |                                                    |
//   |   Typing       | | notes: what the choice is about                  |
//   |   Last online  |                                                    |
//   | Handling       |                                                    |
//   |   Transfer images                                                   |
//   |   Video previews                                                    |
//   | Networks       |                                                    |
//   |   Accounts     |                                                    |
//   |   Local network|                                                    |
//   | Extras         |                                                    |
//   |   Data folder  |                                                    |
//   |   About        |                                                    |
//   | [Restore defaults]                                         [Close]  |
//
// Every page is the same skeleton: a bold title, a line that says what is
// chosen, the controls, and the notes in a tinted block at the foot. A
// change applies at once (the look too) and is saved
// straight away; there is nothing to confirm. In ChatCube's own colours, the
// light or the dark look.
//
// Version: 0.1.7 - Messages > Blocked people
// Version: 0.1.6 - Messages > Last online: whether others see when the owner was last online
// Version: 0.1.5 - Handling > Video previews
// Version: 0.1.4 - Handling > Transfer images
// Version: 0.1.3 - Display > Mouse pointer magnification glass
// Version: 0.1.2 - General > Startup: manually, or when the computer starts
// Version: 0.1.1 - the look applies at once too
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeSettings.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasWindowBase;
}

namespace ChatCube {

class ChatCubeSettingsWindow {
public:
    // One network on the Accounts page.
    struct Account {
        std::string providerId;
        std::string name;               // "ChatCube Direct", "Matrix", "Telegram"
        std::string state;              // "Signed in as @me:matrix.org", "Not signed in", ...
        bool        canSignOut = false;
    };
    // Someone on the Blocked people page.
    struct Person {
        std::string id;
        std::string name;
    };
    // What the window needs from the main one.
    struct Hooks {
        std::function<void()> applied;                              // after every change
        std::function<std::vector<Account>()> accounts;             // the networks, now
        std::function<std::string()> myId;                          // the ChatCube ID ("" signed out)
        std::function<void()> copyMyId;
        std::function<void(const std::string& providerId)> signOut;
        // Whether others see when the owner was last online: kept by the relay,
        // not in the settings file. Asked (`reached`: the relay answered;
        // `supported`: it has the switch) and changed ("" done, else why not).
        std::function<void(std::function<void(bool reached, bool supported, bool shared)> onAnswer)> fetchLastSeen;
        std::function<void(bool shared, std::function<void(const std::string& error)> onAnswer)> shareLastSeen;
        // The people blocked, handed to `show` (with why they cannot be listed).
        std::function<void(std::function<void(const std::string& error, std::vector<Person> people)> show)> blocked;
        // `done` with "" when they are not blocked any more, else why not.
        std::function<void(const std::string& id, std::function<void(const std::string& error)> done)> unblock;
    };

    ChatCubeSettingsWindow(Settings& settings, std::string version, std::string dataFolder, Hooks hooks);
    ~ChatCubeSettingsWindow();
    ChatCubeSettingsWindow(const ChatCubeSettingsWindow&) = delete;
    ChatCubeSettingsWindow& operator=(const ChatCubeSettingsWindow&) = delete;

    // Opens the window, or raises it when it is open.
    void Show(UltraCanvas::UltraCanvasWindowBase* parent);
    // Closes it when open.
    void Close();
    // The Accounts page read again - a network signed in or out. Nothing
    // while the window is closed.
    void RefreshAccounts();

    struct State;

private:
    Settings&              settings_;
    std::string            version_;
    std::string            dataFolder_;
    Hooks                  hooks_;
    std::shared_ptr<State> state_;      // the open window and its controls
};

} // namespace ChatCube
