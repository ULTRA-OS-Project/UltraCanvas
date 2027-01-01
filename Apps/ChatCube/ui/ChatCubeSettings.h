// Apps/ChatCube/ui/ChatCubeSettings.h
// ChatCube's own preferences: what the Settings window sets, kept in
// <settings folder>/ChatCube/settings.json (UltraCanvasAppSettings) - the
// look, how times and dates are written, which key sends, whether typing is
// shown either way, whether the people on the local network are listed, and
// the magnification glass of the screenshot's selection.
// Everything but the look applies at once; the look is read when ChatCube
// starts, since every element of the window takes its colours as it is built.
//
// Version: 0.15.0 - devices, sounds, callToFront, callNotify: the microphone, speaker and camera of a call, the
//                   sound of each event, and what an incoming call does (Calls and sounds); the chime's
//                   switch is AlertSound() / SetAlertSound()
// Version: 0.14.0 - cloudFiles, cloudDeleteAfterDays, cloudTold: files over 64 MB through the ULTRA OS Cloud
//                   (Networks > Cloud storage)
// Version: 0.13.0 - translateMessages, translateInto: Translate in a message's menu (Handling > Translation)
// Version: 0.12.0 - copyChoosesFromBar, copyChoosesFromMenu: Copy on a message chooses messages, more of them
//                   by a click, before it copies - from the bar over a message, from its menu (Handling >
//                   Copy messages)
// Version: 0.11.0 - showMarkdown: messages written in Markdown shown formatted
// Version: 0.10.0 - videoShare: how much of a chat a video played in it takes, as the bar over it was dragged
// Version: 0.9.0 - videoPreviews: a video the network sends no preview picture of fetched in the
//                  background for one - never, up to 10 MB, up to 50 MB or always (Handling > Video
//                  previews)
// Version: 0.8.0 - pictureTransfer: a picture sent as an optimized copy, after asking, or as the original
//                  file (Handling > Transfer images)
// Version: 0.7.0 - ChatMarks::muted: the chats that announce nothing (the list's menu, Mute)
// Version: 0.6.0 - a new message's alerts: the chime, the desktop notification, the taskbar (Messages >
//                  New messages)
// Version: 0.5.0 - the mouse pointer magnification glass of the screenshot's selection: shown or
//                  not, its factor and size (Display > Mouse pointer magnification glass)
// Version: 0.4.0 - features: where each feature icon around the message field is (Display > Feature
//                  icons); emojiSet: the smileys or stickers shown last
// Version: 0.3.2 - the look applies at once (ChatCube::SetLookChoice / DarkLook replace DarkFor)
// Version: 0.3.1 - ChatMarks: the conversations pinned to the top and marked unread, kept with the settings
// Version: 0.3.0 - the relay server is a setting (Networks > Relay), ULTRA OS's own relay by default
// Version: 0.2.0 - the look is system, light or dark; system follows the desktop
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeCallDevices.h"
#include "ChatCubeFeatures.h"
#include "ChatCubeSounds.h"

#include <set>
#include <string>

namespace ChatCube {

// How a date is written: 31.10.2026, 2026-10-31 or 10/31/2026.
enum class DateStyle { DayMonthYear, YearMonthDay, MonthDayYear };

// What ChatCube does with a picture before it sends it:
//   Optimize  a smaller copy goes (a JPEG of moderate size) whenever that
//             saves space, without asking;
//   Ask       the same, after asking - with the size of the original and
//             of the copy - whether the copy or the original is to go;
//   Original  always the file as it is.
enum class PictureTransfer { Optimize, Ask, Original };

// A video that came without a preview picture (the network has none for
// it, or one ChatCube cannot draw): whether ChatCube fetches the video in
// the background to make one from its frame - never, only up to 10 MB or
// 50 MB (the size the network gives; one of unknown size counts as large),
// or always. A video here already gets its picture either way, at no cost.
enum class VideoPreviews { Off, UpTo10MB, UpTo50MB, AnySize };

// The largest video fetched for its preview picture under `choice`, in
// bytes: 0 for none, -1 for any size.
long long VideoPreviewLimit(VideoPreviews choice);

struct Settings {
    // Appearance
    // The look, applied at once: "system" (the desktop's, light or
    // dark, and UOS-Settings' Look page over it), "light" or "dark".
    std::string look = "system";
    bool      clock24 = true;                       // 14:05; else 2:05 PM
    DateStyle dateStyle = DateStyle::DayMonthYear;
    // Display: where each feature icon around the message field is - in
    // the field's row, behind the + button, or not shown
    FeaturePlaces features;
    // The set of smileys or stickers the smiley button opens on (its key,
    // ChatCubeEmoji.h); the one chosen last with the arrow beside it
    std::string emojiSet = "smileys";
    // How much of the chat's height a video played in it takes, in percent:
    // the bar between the messages and the video, where it was dragged last
    int       videoShare = kVideoShareDefault;
    static constexpr int kVideoShareDefault = 65, kVideoShareMin = 25, kVideoShareMax = 90;
    // The glass that shows the pixels around the pointer enlarged while an
    // area of the screen is chosen for a screenshot (the framework's
    // UltraCanvasScreenAreaPicker draws it and gives the limits)
    bool      magnifierEnabled = true;
    int       magnifierFactor = 4;                  // 2..6 times the screen's size
    int       magnifierSize = 180;                  // 100..400 logical pixels, the square's side
    // Messages
    bool      ctrlEnterSends = false;               // Ctrl+Enter sends and Enter breaks the line
    bool      sendTyping = true;                    // tell the other side while I type
    bool      showTyping = true;                    // show "typing…" when they do
    bool      showMarkdown = true;                  // words written in Markdown shown formatted
    // A message that comes while ChatCube is not in front, or in another chat
    // (the sound: sounds, below - AlertSound() says whether there is one)
    bool      alertDesktop = true;                  // a notification on the desktop (not in front only)
    bool      alertTaskbar = true;                  // the button flashes; the count on it and in the title
    // Calls and sounds
    CallDevices  devices;                           // the microphone, speaker and camera chosen
    SoundChoices sounds;                            // what plays when someone calls, a message comes, ...
    bool      callToFront = true;                   // someone calls: ChatCube comes to the front
    bool      callNotify = true;                    // ... and a notification on the desktop says who
    // A message that comes is heard (the switch on Messages > New messages:
    // off is "no sound" for SoundEvent::MessageIn, on ChatCube's own again).
    bool AlertSound() const { return sounds.Get(SoundEvent::MessageIn).kind != SoundChoice::Kind::Silent; }
    void SetAlertSound(bool on) {
        if (on == AlertSound()) return;
        SoundChoice choice;
        if (!on) choice.kind = SoundChoice::Kind::Silent;
        sounds.Set(SoundEvent::MessageIn, choice);
    }
    // Handling
    PictureTransfer pictureTransfer = PictureTransfer::Optimize;   // a picture on its way out
    VideoPreviews   videoPreviews = VideoPreviews::UpTo10MB;       // a video in, without a preview picture
    // Copy on a message: it chooses that message and waits for more to be
    // ticked, then copies them together - or, off, copies the one at once.
    // One switch for the Copy in the bar over a message, one for Copy text
    // in its menu.
    bool      copyChoosesFromBar = true;
    bool      copyChoosesFromMenu = true;
    // Translate in a message's menu translates: off until the owner turns it
    // on, and Translate opens Handling > Translation until then. And the
    // language it translates into ("de"; "" for the one ChatCube speaks).
    bool        translateMessages = false;
    std::string translateInto;
    // Networks
    bool      showNearby = true;                    // "On this network" in the sidebar
    // The relay ChatCube Direct signs in through, finds people and keeps
    // messages for the offline on; "" = the one this computer used last,
    // or the local network only when there was none.
    static constexpr const char* kDefaultRelay = "https://relay-chatcube.ultraos.eu";
    std::string relayServer = kDefaultRelay;
    // Files larger than the relay takes go through the owner's ULTRA OS Cloud
    // (ChatCubeCloud.h), once they are signed in there; what ChatCube stored
    // longer ago than so many days goes from it (0: never by itself).
    bool      cloudFiles = true;
    int       cloudDeleteAfterDays = 0;
    bool      cloudTold = false;                    // that they do was said once

    // Reads the file; a missing one leaves the defaults.
    void Load();
    // Writes the file; false when it cannot be.
    bool Save() const;
    // Where it is kept (UTF-8; empty without a settings folder).
    static std::string File();
};

// What the chat list's menu sets on a conversation and ChatCube keeps
// between starts, in the same file under "chats.*": pinned to the top of the
// list, marked unread, muted (no sound, notification or taskbar for it). Keys are ConversationListModel::MarkKey's
// ("<provider>/<conversation id>"). Kept apart from Settings, whose Save is
// the Settings window's: the two write their own keys and leave the other's.
struct ChatMarks {
    std::set<std::string> pinned;
    std::set<std::string> unread;
    std::set<std::string> muted;

    void Load();
    bool Save() const;
};

// The words for a date style, as the Settings window offers it: "31.10.2026
// (day, month, year)".
std::string DateStyleExample(DateStyle style);

} // namespace ChatCube
