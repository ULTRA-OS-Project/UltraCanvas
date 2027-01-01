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
//   |   Copy messages                                                     |
//   |   Translation  |                                                    |
//   | Networks       |                                                    |
//   |   Accounts     |                                                    |
//   |   Local network|                                                    |
//   |   Cloud storage|                                                    |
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
// Version: 0.13.0 - the hook answerHistoryAsk
// Version: 0.12.1 - kTranslationPage, for Show
// Version: 0.12.0 - the hooks deleteId (kDeleteIdPage) and openLink
// Version: 0.11.1 - the hook deviceNote: the Devices page says when a call could not take the device chosen
// Version: 0.11.0 - Calls and sounds: the microphone, speaker and camera chosen and tried (Devices, Test), what
//                   an incoming call does, and each event's sound - the hooks sounds, inCall, mediaPermission
// Version: 0.10.2 - logOutDevice and askBackIn answer the whole result: whether the link could be e-mailed
// Version: 0.10.1 - Networks > Cloud storage: the ULTRA OS Cloud, for files over 64 MB; Show at a page
// Version: 0.10.0 - Networks > Devices: the earlier chats copied from another device - the hooks historyState
//                   and requestHistory, RefreshHistory, HistoryText
// Version: 0.9.1 - Handling > Translation: Translate offered or not, into which language, and the languages
//                   on this device
// Version: 0.9.0 - Networks > Devices: a logout confirmed by an authenticator's code - the hooks startLogOutCode,
//                  finishLogOutCode, removeLogOutCode; logOutDevice and askBackIn take the code
// Version: 0.1.9 - Networks > Devices: a device's own menu - rename, remove, sign out, log out, let back in,
//                  the spare key
// Version: 0.1.8 - Networks > Devices: the ID's devices, and one more linked
// Version: 0.1.7 - Messages > Blocked people
// Version: 0.1.6 - Messages > Last online: whether others see when the owner was last online
// Version: 0.1.5 - Handling > Video previews
// Version: 0.1.4 - Handling > Transfer images
// Version: 0.1.3 - Display > Mouse pointer magnification glass
// Version: 0.1.2 - General > Startup: manually, or when the computer starts
// Version: 0.1.1 - the look applies at once too
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeCloud.h"
#include "ChatCubeSettings.h"

#include "UltraIM/UltraIMTypes.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasWindowBase;
}

namespace ChatCube {

class Translation;
class Sounds;

class ChatCubeSettingsWindow {
public:
    // Networks > Cloud storage, for Show.
    static constexpr const char* kCloudPage = "networks/cloud";
    // Extras > Delete my ID.
    static constexpr const char* kDeleteIdPage = "extras/delete-id";
    // Handling > Translation.
    static constexpr const char* kTranslationPage = "handling/translation";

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
    // One of the ID's devices on the Devices page.
    struct Device {
        std::string id;
        std::string name;               // what the owner calls it ("" : no name yet)
        bool        isMain = false;
        bool        isThisDevice = false;
        bool        isOnline = false;
        int64_t     addedMs = 0;
        int64_t     lastOnlineMs = 0;
        bool        isLoggedOut = false;    // let in no more, until the main device lets it back in
        bool        keepsSpareKey = false;
    };
    // What the window needs from the main one.
    struct Hooks {
        std::function<void()> applied;                              // after every change
        std::function<std::vector<Account>()> accounts;             // the networks, now
        std::function<std::string()> myId;                          // the ChatCube ID ("" signed out)
        std::function<void()> copyMyId;
        std::function<void(const std::string& providerId)> signOut;
        // Networks > Cloud storage; null, or one with no account on this
        // device: no such page.
        std::shared_ptr<CloudStorage> cloud;
        // Whether others see when the owner was last online: kept by the relay,
        // not in the settings file. Asked (`reached`: the relay answered;
        // `supported`: it has the switch) and changed ("" done, else why not).
        std::function<void(std::function<void(bool reached, bool supported, bool shared)> onAnswer)> fetchLastSeen;
        std::function<void(bool shared, std::function<void(const std::string& error)> onAnswer)> shareLastSeen;
        // The people blocked, handed to `show` (with why they cannot be listed).
        std::function<void(std::function<void(const std::string& error, std::vector<Person> people)> show)> blocked;
        // `done` with "" when they are not blocked any more, else why not.
        std::function<void(const std::string& id, std::function<void(const std::string& error)> done)> unblock;
        // Networks > Devices. The ID's devices, handed to `show` (with why
        // they cannot be listed) together with what protects signing in here
        // - asked for again before a device is linked.
        std::function<void(std::function<void(const std::string& error, std::vector<Device> devices,
                                              UltraIMSignInProtection protection)> show)> devices;
        std::function<void(const std::string& deviceId, const std::string& name,
                           std::function<void(const std::string& error)> done)> renameDevice;
        // A new device's pairing joined with its code; `done` with "" when the
        // two are talking (the steps then come through DeviceLinkChanged).
        std::function<void(const std::string& code, const std::string& password, const std::string& otpCode,
                           std::function<void(const std::string& error)> done)> joinDeviceLink;
        // The owner's answer to what a step asks: link it, or not.
        std::function<void(bool yes, std::function<void(const std::string& error)> done)> confirmDeviceLink;
        std::function<UltraIMDeviceLink()> deviceLink;      // where a pairing stands
        // What this device can do about the others, as it stands.
        std::function<UltraIMDeviceSafety()> deviceSafety;
        // The chats from before this device was linked, copied from another
        // of the owner's devices: where that stands, and asked for
        // (everything, the last 30 days) or called off (Nothing).
        std::function<UltraIMHistoryState()> historyState;
        std::function<void(UltraIMHistoryScope scope, std::function<void(const std::string& error)> done)>
            requestHistory;
        // A device that asks this one for the earlier chats, later than at
        // linking, waits for the owner's word (historyState().asks): given.
        std::function<void(const std::string& deviceId, bool allow, std::function<void(const std::string& error)> done)>
            answerHistoryAsk;
        // A device taken out: removed on the main device, this (linked)
        // device signed out, another one logged out at the relay - asked for,
        // and done once the owner confirmed by e-mail - or let back in.
        // `done` with "" when it worked, else why not.
        std::function<void(const std::string& deviceId, bool eraseHistory,
                           std::function<void(const std::string& error)> done)> removeDevice;
        std::function<void(bool eraseHistory, std::function<void(const std::string& error)> done)> leaveDevice;
        std::function<void(const std::string& deviceId, std::function<void(const std::string& error)> done)>
            letDeviceBackIn;
        // `code`: what the owner's authenticator shows, where a logout is
        // confirmed by one (UltraIMDeviceSafety::logOutByCode) - the device
        // is logged out at once then; "" where a link is e-mailed.
        // PluginError: that e-mail could not be sent.
        std::function<void(const std::string& deviceId, const std::string& code, UltraIMResultCallback done)>
            logOutDevice;
        // On a main device that was logged out: asks to be let back in.
        std::function<void(const std::string& code, UltraIMResultCallback done)> askBackIn;
        // A logout confirmed by an authenticator's code instead of the
        // e-mailed link, chosen on the main device. `startLogOutCode` answers
        // why it cannot be ("" when it can) and the otpauth:// link to show
        // as a QR code; `finishLogOutCode` is given the first code the
        // authenticator shows; `removeLogOutCode` goes back to the link.
        std::function<std::string(std::string& outLink)> startLogOutCode;
        std::function<void(const std::string& code, std::function<void(const std::string& error)> done)>
            finishLogOutCode;
        std::function<void(std::function<void(const std::string& error)> done)> removeLogOutCode;
        // The spare key: its passphrase drawn for a device (`done` with the
        // words), the words typed back, and - on the device that keeps it -
        // used to make that device the main one, or deleted.
        std::function<void(const std::string& deviceId,
                           std::function<void(const std::string& error, std::vector<std::string> words)> done)>
            makeSpareKey;
        std::function<void(const std::string& typed, std::function<void(const std::string& error)> done)>
            giveSpareKey, becomeMainDevice;
        std::function<void(std::function<void(const std::string& error)> done)> deleteSpareKey;
        // Handling > Translation; null: this build has none, and no page.
        Translation* translation = nullptr;
        // Calls and sounds. `sounds` plays a sound for its Play button and
        // for the speaker's test (null: neither). `inCall`: a call is going
        // on - the microphone and the camera are its own then, and no test
        // opens them. `mediaPermission`: the main window's
        // HaveMediaPermission - a phone asks before the microphone or the
        // camera opens; false means it is asking, and `retry` runs when the
        // person said yes. `deviceNote`: after `applied`, what a call that is
        // going on made of the devices chosen, "" when all is well.
        Sounds* sounds = nullptr;
        std::function<bool()> inCall;
        std::function<std::string()> deviceNote;
        std::function<bool(bool camera, std::function<void()> retry)> mediaPermission;
        // Extras > Delete my ID: at the relay and on this device, for good.
        // `code` as in logOutDevice. `done` says why not; when it worked, the
        // main window has closed this one before (UltraIM's AccountGone).
        std::function<void(const std::string& code, UltraIMResultCallback done)> deleteId;
        std::function<void(const std::string& url)> openLink;       // a web address in the terms
    };

    ChatCubeSettingsWindow(Settings& settings, std::string version, std::string dataFolder, Hooks hooks);
    ~ChatCubeSettingsWindow();
    ChatCubeSettingsWindow(const ChatCubeSettingsWindow&) = delete;
    ChatCubeSettingsWindow& operator=(const ChatCubeSettingsWindow&) = delete;

    // Opens the window, or raises it when it is open; at `page` ("": where
    // it is, or the start page).
    void Show(UltraCanvas::UltraCanvasWindowBase* parent, const std::string& page = std::string());
    // Closes it when open.
    void Close();
    // The Accounts page read again - a network signed in or out. Nothing
    // while the window is closed.
    void RefreshAccounts();
    // Where the copying of the earlier chats stands, shown again.
    void RefreshHistory();
    // That, in a line - "" while nothing is asked for. (The main window's
    // status line says the same.)
    static std::string HistoryText(const UltraIMHistoryState& state);
    // The Devices page read again - a device linked, or named.
    void RefreshDevices();
    // A device being linked from here came a step further.
    void DeviceLinkChanged(const UltraIMDeviceLink& link);
    // A language came, went or is on its way (Handling > Translation).
    void RefreshLanguages();

    struct State;

private:
    Settings&              settings_;
    std::string            version_;
    std::string            dataFolder_;
    Hooks                  hooks_;
    std::shared_ptr<State> state_;      // the open window and its controls
};

} // namespace ChatCube
