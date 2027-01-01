// Apps/ChatCube/ui/ChatCubeWindow.h
// The ChatCube window. Three views, one shown at a time:
//
// Sign-in page (a computer without a ChatCube ID, or one that asks for its
// password or code):
//                        ChatCube
//      Chat directly with the people you know - end-to-end encrypted
//   A new ID, in four steps - the name first; the terms and the house rules,
//   which are pages of their own in this one's place (ChatCubeTermsPage); and
//   the rest:
//                 Step 1 of 4: your name
//                 [ Your name               ]
//                 [ Next                    ]
//                 [ Recover my ChatCube ID  ]
//                       status line
//
//                 Step 4 of 4: keeping your ID safe
//                 [ E-mail address          ]   to recover the account
//                 [ Phone number (+...)     ]   with, kept for you alone
//                 [x] Also find people on this network
//                 Signing in on this computer: [ No password v ]
//                 [ Password ] [ Repeat ]        (when one is chosen)
//                 [ Create my ChatCube ID   ]
//                 [ Back                    ]
//                       status line
//
//   An ID already here, behind a password or a code: [ Sign in ] / [ Unlock ].
//
// The relay is not asked for here: it is a setting (Settings > Networks >
// Relay), https://relay-chatcube.ultraos.eu unless changed.
//
// Connecting page - while ChatCube Direct signs in (at every start with an
// ID on this computer, and after Create / Unlock):
//
//                        ChatCube
//                      Connecting…
//                relay-chatcube.ultraos.eu
//                     status / error
//            [ Try again ]  [ Settings ]       (when the ID could not be opened)
//
// ChatCube's relay out of reach keeps nobody from the chats, nor from the
// other messengers: those sign in as soon as the ID is open (its password
// and code, when it has them, were right), and the page gives way to the
// chat view when the relay did not answer, one of them connected, or a few
// seconds went by. Over the chats a notice then says why ChatCube is not
// connected, with Try again; it is tried again by itself, too.
//
// An ID behind a password or an authenticator code (UltraIM's sign-in
// protection) is asked for them at every start, one after the other, on the
// same page: [ Password ] and then [ The code UltraAuthenticator shows ].
// The person button beside the ID opens the Edit profile window
// (ChatCubeProfileWindow): the name, e-mail and phone, and the protection.
// So does a click on the round picture at the left of the ID: my profile
// picture once one is set, the ChatCube logo until then.
//
// Chat view:
//
//   | My ID 3f2a 9c01 [Copy][Gear] | Bob            ●  online          [Call] [Video] |
//   | [ Contact's ChatCube ID ][Add]| ---------------- 21.10.2026 ---------------   |
//   | [New group]                   |  ( hello )                                    |
//   | On this network               |                                               |
//   |   Carol            [Add]      |                                               |
//   | ● Bob              14:05      |                          ( hi, how are you ) |
//   |   hi, how are you        [2]  |                                    14:06 ✓✓   |
//   | # Team             13:40      |                                               |
//   |                               | [+] [ Message...                   ] [Send]   |
//   | status line                                                                   |
//
// A picture or a file chosen with the paperclip, or pasted (Ctrl+V with a
// picture or a file on the clipboard), is not sent at once: it waits in a
// strip above the message field, each with a x to take it out again, and
// goes with Enter or the send button - what was typed as the caption of
// the first picture or video.
//
// Next to ChatCube Direct, the other messengers (Matrix, Telegram, Mastodon,
// Mattermost, Zulip, Signal, XMPP, IRC - one UltraIM provider each) are added
// from the sidebar's one "Add messenger" button: its menu lists, by logo and
// name, those not connected yet, and the one chosen signs in in a window of
// its own, over the main one (the account window):
//
//   | [Group] [+ Add messenger]     |        +- Telegram account - ChatCube -- x -+
//   |          | > Matrix      |    |        |  Telegram account                  |
//   |          | > Telegram    |    |  -->   |  [ Phone number, e.g. +44 ...    ] |
//   |          | # IRC         |    |        |  [ Send me the code              ] |
//   | > Mastodon     (3 new messages)      v|  [ Sign in with a QR code instead] |
//   | ● Bob              14:05      |        |  status                            |
//
// A messenger that is connected has a row above the chat list instead, and
// ChatCube's own chats one too from then on. A row's logo and name are a
// switch: every chat is in the one list while no switch is on, and with
// some on the list shows the chats of those messengers only. Beside the
// name a pill says how many messages are new in its chats ("No new
// messages" in quiet words otherwise), blinking while one of those
// messages is less than half an hour old - so a messenger the list leaves
// out still says when something came. The arrow at the end of the row
// opens its menu: the newest unread chat, a Matrix account's room keys,
// Sign out.
// Their chats join the same list, and
// everything done in a conversation goes to that conversation's provider.
//
// On a narrow window - a phone, ChatCube for Android, or a desktop window
// made narrower than kCompactWidth - the two columns take turns: the list
// fills the window, a conversation opened from it fills the window in its
// place with a back arrow before the name, and the arrow (or Android's back
// key) returns to the list:
//
//   | (AM) Chats          [S] [New]   |        | [<] (B) Bob  online [S][C][V]   |
//   | Not connected. Trying again…    |  -->   |  ( hello )                      |
//   | (B) Bob              14:05      |  <--   |            ( hi, how are you )  |
//   | (T) Team             13:40      |        | [+] [ Message      ] [:)] [Mic] |
//
// The list's column has pages there (SidebarPage): the chats, under a bar
// with my picture, "Chats", a search of the chats' names and New chat;
// Me - my picture opens it: my ID in two lines and Copy, Edit profile, the
// messengers (their switches and menus, and those to sign in to) and
// Settings; New chat - the ID to add, a new group, a messenger to sign in
// to, people nearby and public groups. The banner under the bar says when
// ChatCube is not connected (the status line is gone there). In the
// conversation the search opens from the header's magnifier, the composer
// keeps the +, the field, the smileys and the microphone - the send button
// in its place once there is something to send - and puts the rest behind
// the +. A menu (a message's, a chat's, the +'s) is a sheet from the
// bottom edge (MenuSheet), and press and hold opens what a right click
// opens.
//
// A call shows a bar across the top of the chat view:
//
//   | Incoming video call from Bob                        [Accept] [Decline] |
//   | In call with Bob   01:42                 [Camera off] [Mute] [Hang up] |
//
// and a video call the two pictures under it - the other side large, the
// self view small and mirrored (UltraCanvasVideoTile; the provider pushes
// the pictures into them from its media threads).
//
// Everything comes from UltraIM (provider "direct", ChatCube Direct), through
// its dispatcher on the UI thread: this window never takes a lock.
// Sending is optimistic: the bubble appears at once (…), and the provider's
// MessageDelivered events move its ticks (✓ in the relay's queue, ✓✓ on the
// other device, green ✓✓ read).
//
// Version: 0.3.81 - ShowHistoryAsks, AskAboutHistory: a device that asks for the earlier chats later than at linking
// Version: 0.3.80 - RecoveryWaits, WaitingRecoveryText, ShowWaitingRecovery, WatchRecovery, CancelRecovery: a recovery by
//                   phone number goes on with its window closed
// Version: 0.3.79 - idWindow_, OpenIdWindow, LeaveSignInForm, ShowChatsWithoutId; FitCallBar
// Version: 0.3.78 - ResumeRecovery, PollRecoveryEvery: a recovery by the phone number waits a day; recoveryWarned_
// Version: 0.3.77 - WatchCallDevices, callWarning_: a headset unplugged during a call is said under the call bar
// Version: 0.3.76 - GetHostWindow: what an extension opens its dialogs over (ChatCubeExtension.h)
// Version: 0.3.75 - callDeviceNote_: what a call going on made of the devices chosen in Settings
// Version: 0.3.74 - RefreshMessages, LoadEarlierWhenNear, refreshAtEnd_: an open chat that gets earlier messages keeps
//                  the reader's place
// Version: 0.3.73 - sounds_ (ChatCubeSounds): the ring, the calling tone, a call ended, a message in and out;
//                   AnnounceCall: someone calls - the ring, the window to the front, a notification with
//                   Accept and Decline (QuietCall takes them away); ApplyCallSettings: the devices and sounds
//                   of Settings > Calls and sounds
// Version: 0.3.72 - EditLastMessage: Up in the empty message field changes our last message
// Version: 0.3.71 - BringIdHere: an ID on a device that is none of its devices, linked or recovered there
// Version: 0.3.70 - a file larger than the relay takes goes through the owner's ULTRA OS Cloud (ChatCubeCloud.h),
//                   or a question says what it needs (LargeFilesMayGo, AskAboutCloud)
// Version: 0.3.69 - the earlier chats on a device that was linked: AskForHistory, OnHistoryChanged, FetchFailure
// Version: 0.3.68 - ChatCube's own network that cannot connect keeps nobody from the chats and the other
//                   messengers (OnOwnOpened, OnOwnFailed), with a notice that says why and tries again
// Version: 0.3.63 - earlier messages come when the reader scrolls up to the oldest ones shown (LoadEarlierMessages)
// Version: 0.3.62 - the people to tick are a PeoplePicker (PeopleToPick says who): the new group's, and Add
//                   members' - its own window (ChatCubeAddMembersWindow), the group's network's people not in it
// Version: 0.3.61 - copying several messages: Copy chooses messages as Forward does (StartCopying), and the
//                   bar's Copy puts their words on the clipboard (CopyChosenMessages); the choosing is one
//                   mechanism for both (Choosing, StartChoosing, EndChoosing, ToggleChoice, UpdateChoosingBar)
// Version: 0.3.60 - a device taken out, and the spare key: Settings > Networks > Devices gets its hooks; the ID
//                   gone from this device (OnAccountGone)
// Version: 0.3.59 - linking this device to an ID on another one (ToggleLinkForm, LinkThisDevice, OnDeviceLink)
// Version: 0.3.58 - callNoMicrophone_, callNoSpeaker_: a device that would not open, said in the call bar
// Version: 0.3.57 - SetCallFullWindow: the other side's picture across the whole window; BeginScreenShare
//                   with the window picked, which the share follows
// Version: 0.3.56 - sharing the screen in a call: Share screen (a monitor, a window or an area), the
//                   other side's screen shown large (ChatCubeScreenShare)
// Version: 0.3.54 - ShowWholeMessage, SaveAsMarkdown: a message cut short in its bubble whole, in a window of its
//                   own (messageWindow_); words written in Markdown saved as a .md file
// Version: 0.3.53 - PictureFile, CopyPicture, EditPicture: a message's picture copied, or edited in UltraPaint
// Version: 0.3.52 - AlertNewMessage: called once the message is drawn
// Version: 0.3.51 - Report: a chat or a message reported to the network's moderators, in the network's steps
//                   (reportMenu_ for the reason it asks for)
// Version: 0.3.50 - BlocksMembers: a group's Block on Telegram too (its bans), not on ChatCube's network alone
// Version: 0.3.49 - a chat with someone who is no contact yet is a request: Accept, Delete and Block in place of
//                   the field; Block in a chat's menu
// Version: 0.3.48 - ShowMessageMenu knows a finger's press from a mouse's (Select text on an iPad)
// Version: 0.3.47 - a video in the chat in a pane of its own under the messages, two thirds of the height, with a
//                   bar to drag, and over the whole screen (SetVideoFullScreen)
// Version: 0.3.46 - reacting to a message: CanReact, ToggleReaction, OpenReactionPicker
// Version: 0.3.45 - a reply's quote leads to the message it answers: JumpToMessage (older history fetched
//                   for it when it is not shown, LookForMessage), RevealMessage / HoldReveal, and its
//                   picture opens (OpenQuoted; of a message older than those loaded: FindQuoted); the picture in the bar over the field; OpenAttachment
//                   and PlayVideoInChat take the message, not its row
// Version: 0.3.44 - FetchVideoForPreview / NextVideoFetch: a video without a preview picture fetched
//                   in the background for one, as Handling > Video previews allows; IsVideoClip: a
//                   preview that is a clip itself is made a picture of
// Version: 0.3.43 - forwarding: the message menu's and the hover bar's Forward chooses messages (a box
//                   beside each, the one it was asked on ticked; a bar with the count in the field's
//                   place), the bar's Forward opens ChatCubeForwardWindow (the network, then the chats),
//                   and ForwardMessages sends them there, with the words typed to go with them
// Version: 0.3.42 - ShowSendFailureSoon: a click on a message that was not sent shows the report once it
//                   cannot be a double-click's first any more
// Version: 0.3.41 - a double-click on words we cannot change selects the word under it (SelectMessageWord;
//                   a finger's in Select text); OpenLink writes "ChatCube: link opened" to the debug log
// Version: 0.3.40 - links in messages open (OpenLink); part of a message's words selected and copied
//                   (PressMessageText, SetMessageSelection, a phone's StartSelectText and selectBar_)
// Version: 0.3.39 - the Chats page's empty-state hint (chatsEmpty_, UpdateChatsEmpty)
// Version: 0.3.38 - a new ID in two steps (signUpStep_): the name and Next, then the e-mail, phone and
//                   how this device signs in, with Back; signUpStepLabel_ and signUpBack_
// Version: 0.3.37 - Android: LogTestPlaces, where the controls the emulator test taps are (debug log on)
// Version: 0.3.36 - NetworkRow without the count of chats: the pill says the new messages alone;
//                   the drafts on disk with the kept chats (encrypted), back after a restart; DraftLine
// Version: 0.3.35 - drafts_: what a chat had in its composer (words, a reply, files waiting) kept while
//                   another is open, and back when it is opened again; textBeforeEdit_; the chat's
//                   network beside its name (headerNetwork_)
// Version: 0.3.34 - signInWidths_: the sign-in page's widths as built, for fitting it to a phone
// Version: 0.3.33 - the phone layout: the compact list's pages (Chats, Me, New chat, Messengers), the
//                   banner, a search of the chats, the conversation's search behind a button, the
//                   composer's microphone turning into Send, the menus as sheets (MenuSheet)
// Version: 0.3.32 - the new group's members ticked from the chat list's people (FillGroupContacts),
//                   those of one network at a time; the ID field for anyone else
// Version: 0.3.31 - the new group's form closes: Cancel, Escape, or the Group button again (it reads
//                   "Chats" while the form is open) - ShowGroupForm
// Version: 0.3.31 - Handling > Transfer images: a picture goes as an optimized copy, after asking, or as
//                   the original file (SendAttachment's `original`, AskPictureTransfer)
// Version: 0.3.30 - Mute / Unmute in the chat list's menu (SetMuted); a call or a muted chat announces
//                   nothing
// Version: 0.3.29 - a new message while ChatCube is not in front, or in another chat: the chime, the
//                   desktop notification, the taskbar button (AlertNewMessage, alerts_); the number
//                   of new messages on the taskbar button and in the title (UpdateUnreadSignals)
// Version: 0.3.28 - a paused sound goes on where it stopped: pausedVoice_, PauseVoicePlayback
// Version: 0.3.27 - the hover action bar's Download on a message with a file (MessageHasFile)
// Version: 0.3.26 - my own profile picture in place of the logo beside my ID (myPicture_,
//                   RefreshMyPicture); a click on it, or on the logo, opens Edit profile
// Version: 0.3.25 - a message that was not sent says why: sendFailures_ (the network's words), its
//                   report (ShowSendFailure) on a click on its bubble or from its right-click menu
// Version: 0.3.24 - the kept chats saved to disk, encrypted (ChatCubeKeptChats): they open at once after a
//                   restart too; none on disk while ChatCube signs in with a password or a code
// Version: 0.3.23 - a chat opens at once: the messages of the chats opened lately and of the newest
//                   few are kept (keptChats_, PrefetchChats), a chat not kept shows its newest page
//                   first; what is new is fetched behind them (ShowFetchedMessages)
// Version: 0.3.22 - the hover action bar over a message (MessageActionAllowed, OnMessageAction)
// Version: 0.3.21 - the rows of the connected messengers are switches: on, the chat list shows that
//                  messenger's chats only (ToggleNetworkFilter); ChatCube's own row beside them, and an
//                  arrow at the end of a row for its menu
// Version: 0.3.20 - one "Add messenger" button, its menu the networks not connected yet; a network signs
//                  in in a window of its own (ShowAccountForm), which closes once it is signed in - also
//                  after Telegram's QR code was scanned; a connected messenger's row above the chat list
//                  with its new messages (UpdateNetworkRows), blinking while one is under 30 minutes old
// Version: 0.3.19 - a chat scrolled up stays where it is when a message comes or is sent; a round
//                  Down button over the messages' corner goes back to the newest, and blinks while
//                  messages arrived below (followEnd_, unseenBelow_, jumpDown_); those stay unread
//                  until scrolled down to
// Version: 0.3.18 - the search's kinds a segmented control in the search row (filterControl_); no filter row
// Version: 0.3.17 - a location shows as a map card (its click opens openstreetmap.org); My position
//                   in the location window
// Version: 0.3.16 - the feature icons: a + button with a menu of the features put behind it, the
//                   smileys & stickers (a grid, and an arrow listing the sets by an example of
//                   each), a location from OpenStreetMap; Settings > Display > Feature icons
//                   says which are in the field, behind the +, or not shown
// Version: 0.3.15 - a screenshot into the composer: the button beside the paperclip hides the
//                   window, an area of the screen is chosen (UltraCanvasScreenAreaPicker) and
//                   the picture waits in the strip like a pasted one; the field grows with its text
// Version: 0.3.14 - the compact layout: on a window narrower than kCompactWidth (a phone) the list and the
//                  open conversation take turns, with a back arrow; the buttons of networks this build
//                  cannot reach are hidden (Telegram and Signal on Android); the microphone and the camera
//                  asked for on Android before a recording or a call
// Version: 0.3.13 - who is typing, per conversation: in its row of the list and, named in a group, in the header
// Version: 0.3.12 - a network's module loaded when its button is pressed (LoadNetwork); NetworkName
// Version: 0.3.11 - an IRC account (server, nickname, the password of a registered nick); #channel goes to IRC
// Version: 0.3.10 - an XMPP account (the address and password; the server found from its domain)
// Version: 0.3.9 - Signal: linked to the phone by a QR code (signal-cli); +phone asks Telegram or Signal
// Version: 0.3.8 - Mattermost and Zulip accounts (AccountForm); an address more than one signed-in
//                  network takes asks which (ProvidersOfAddress)
// Version: 0.3.7 - the group editor (Group settings): a description, members removed, blocked, messaged
// Version: 0.3.6 - public groups: the "Public groups" list with Join, Make public / Make private
// Version: 0.3.5 - a Mastodon account: ToggleMastodonForm, SignInToMastodon, mastodonProviderId_
// Version: 0.3.4 - sending in the background (SendQueue: the field is free at once, the window never
//                  waits on a big file), a file's progress in its bubble, a video's preview picture and
//                  length shown as it goes, songs played in their bubble, videos played in the chat (a
//                  player over the field), the filter chips over the chat (pictures, videos, audio,
//                  files, links)
// Version: 0.3.3 - a reply (the message menu's Reply: a bar over the field, the quote in the bubble), an
//                  edit (double click on one's own message, or Edit in its menu), the search field over
//                  the chat, voice messages (the microphone: recorded, then sent, played in their bubble)
//                  and video messages (the camera button: recorded over the field, then sent)
// Version: 0.3.2 - the look follows a change while ChatCube runs: the desktop turning dark or light
//                  under System, or the Settings window's Look page, re-colours every window at once
// Version: 0.3.1 - a right-click on a conversation in the list opens its menu: open it, mark it read or
//                  unread, pin it to the top, call, copy the ID, delete the chat; for a group its
//                  members (each with their own menu), add members, rename and leave it
// Version: 0.3.0 - the relay from the settings, not the sign-in page; a Connecting page of its own
// Version: 0.2.9 - a message's right-click menu: its file opened or saved, the message deleted for oneself or
//                  for everyone, as its messenger allows
// Version: 0.2.8 - recovery by the link e-mailed to the ID's address: ChatCube waits for it to be opened
//                  and signs in by itself
// Version: 0.2.7 - "Recover my ChatCube ID" on the sign-in page: the codes sent to the e-mail and phone
//                  bring an ID back on a computer without one
// Version: 0.2.6 - an e-mail address and a phone number for every ID; a password and/or an
//                  UltraAuthenticator code to sign in, chosen at the start or in Edit profile
// Version: 0.2.5 - a gear beside the copy button opens the Settings window (ChatCubeSettingsWindow);
//                  the send key, typing either way, the nearby list and the clock follow its choices
// Version: 0.2.4 - Minimize() (ChatCube --minimized)
// Version: 0.2.3 - a picture or a file waits in the composer, with a x to drop it, until sent; a
//                  picture on the clipboard pastes into it; an SVG drawing shows as a picture
// Version: 0.2.2 - pictures: avatars from the person's photo, photos and videos in the bubbles and a
//                  viewer for them, a paperclip that sends a picture, a video or a file
// Version: 0.2.1 - Telegram signs in by a QR code too, scanned from the phone's Telegram app
// Version: 0.2.0 - the look from ChatCubeTheme: avatars, icon buttons, a rounded composer, --dark
// Version: 0.1.3 - the Telegram form says where the code went and asks for it another way
// Version: 0.1.2 - the status line shows every network's state, one entry each, beside the last action
// Version: 0.1.1 - the Telegram application's keys from the relay; TDLib's connection on the status line
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeAddMembersWindow.h"
#include "ChatCubeAlerts.h"
#include "ChatCubeSounds.h"
#include "ChatCubeForwardWindow.h"
#include "ChatCubeGroupWindow.h"
#include "ChatCubeProfileWindow.h"
#include "ChatCubeCloud.h"
#include "ChatCubeSettings.h"
#include "ChatCubeSettingsWindow.h"
#include "ChatCubeSheet.h"
#include "ChatCubeTranslation.h"
#include "ChatCubeUserWindow.h"
#include "ChatCubeMessageWindow.h"
#include "ChatCubeLegalWindow.h"
#include "ChatCubeReportWindow.h"
#include "ChatCubeTermsPage.h"
#include "ChatCubePeoplePicker.h"
#include "ChatCubeScreenShare.h"
#include "ChatCubeEmoji.h"
#include "ChatCubeLocationWindow.h"
#include "ChatCubeViews.h"

#include "UltraCanvasMediaViewerWindow.h"
#include "UltraCanvasScreenAreaPicker.h"
#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMTypes.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasBadge;
class UltraCanvasButton;
class UltraCanvasCheckbox;
class UltraCanvasContainer;
class UltraCanvasDropdown;
class UltraCanvasImageElement;
class UltraCanvasLabel;
class UltraCanvasListView;
class UltraCanvasMenu;
class UltraCanvasModalDialog;
class UltraCanvasProfilePicture;
class UltraCanvasSegmentedControl;
class UltraCanvasSplitPane;
class UltraCanvasQRCode;
class UltraCanvasTextArea;
class UltraCanvasTextInput;
class UltraCanvasVideoTile;
class UltraCanvasAudioRecorder;
class UltraCanvasAudioPlayer;
class UltraCanvasVideoRecorderElement;
class UltraCanvasVideoPlayerElement;
}

namespace ChatCube {

class ChatCubeWindow {
public:
    // `settings`: what the Settings window set last (read by main.cpp,
    // which takes the look from it before the window is built). `cloud`: the
    // storage large files go through, which outlives the window; null: none.
    ChatCubeWindow(std::string version, std::string providerId, Settings settings = Settings(),
                   std::shared_ptr<CloudStorage> cloud = nullptr);
    ~ChatCubeWindow();

    bool Create();
    void Show();
    // The window to the taskbar (ChatCube --minimized).
    void Minimize();
    std::function<void()> onClosed;
    // The parent of a dialog an extension opens (ChatCubeExtension.h).
    UltraCanvas::UltraCanvasWindow* GetHostWindow() const { return window_.get(); }

private:
    // ---- views ---------------------------------------------------------------
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSignInPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildConnectingPage();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildChatView();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSidebar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildConversationPane();
    void ShowSignInPage();
    void FitSignInPage(int windowWidth);
    // Bringing an ID here (recovering it, linking this device) while the
    // chats are open: the sign-in form in a window of its own, over them and
    // not modal, so every other messenger stays in use. False on a phone, or
    // when no window could be opened: the page is shown instead.
    bool OpenIdWindow();
    bool IdWindowOpen() const;
    void CloseIdWindow();               // and the form back in the main window
    void TakeSignInPageHome();
    // Cancel / Back to the chats, the window's x, Escape: what the form
    // started ends, and the chats are there.
    void LeaveSignInForm();
    void ForgetSignInForm();
    // No ChatCube ID on this device, and other messengers signed in on it:
    // their chats, under a notice with the ways to have an ID here again.
    void ShowChatsWithoutId();
    bool WithoutId() const { return withoutId_ && !hasIdentity_; }
    // Another messenger than ChatCube's own is connected, or has a kept sign-in.
    bool HasOtherMessengers() const;
    // The Connecting page; `failed`: with the error and Try again / Settings.
    void ShowConnectingPage(bool failed = false);
    void ShowChatView();
    // The compact layout (a phone): on below kCompactWidth logical pixels,
    // off above it. Called with the window's width at the start and on every
    // resize (a rotation, a desktop window dragged narrower).
    void UpdateLayoutMode(int windowWidth);
    // Which column a compact window shows: the list, or the open conversation.
    void ApplyCompactPanes();
    void ShowConversationList();
    // The compact list's column, one page at a time (side by side the
    // column is the desktop's, every part of it where it always was).
    enum class SidebarPage { Chats, Me, NewChat, Messengers };
    void ShowSidebarPage(SidebarPage page);
    // Each part of the column shown or hidden for the layout and the page:
    // the parts that come and go by themselves (the group form, the network
    // rows, nearby, public groups) say whether they would be shown in their
    // *Shown_ flags, and this has the last word.
    void ApplySidebarPage();
    // The Chats page with no row to show: in the list's place, "No chats
    // yet" and what to do (on a phone, Start a chat), or "No chats match"
    // when the search or the messengers chosen hide them all. Not before the
    // first list came (chatsFetched_): an empty list then is no news.
    void UpdateChatsEmpty();
    // Me: my name, my picture, how many messengers are signed in.
    void UpdateMePage();
    // The messengers this build reaches and is not signed in to, a row each
    // (New chat, Messengers): a tap opens its sign-in.
    void UpdateMessengerList();
    // The notice over the chats: why ChatCube could not connect, with Try
    // again; on a phone also what its connection does while it is not up.
    void UpdateBanner();
    // The search over the open conversation: always there side by side; in
    // the compact layout only once the header's magnifier opened it.
    void ApplySearchRow();
    void ToggleSearchRow();
    // The compact chats' search: the field under the bar, the list showing
    // the chats whose name has the words.
    void ToggleChatSearch();
    // A menu built as on the desktop, opened as a sheet in the compact
    // layout: true when it was (the caller opens it as a menu otherwise).
    bool OpenAsSheet(UltraCanvas::UltraCanvasMenu& menu, const std::string& title = std::string(),
                     MenuSheet::Style style = MenuSheet::Style::Rows);
    // Compact: the microphone while there is nothing to send, the send
    // button in its place once there is.
    void UpdateSendButton();
    // Where a feature's button goes: the settings' place side by side; in
    // the compact layout the smileys and the voice message in the field,
    // the rest behind the +.
    FeaturePlace PlaceOf(Feature feature) const;
    // The composer's hint: the send key side by side, "Message" on a phone.
    void UpdateComposerPlaceholder();
    // Whether the microphone (and with `camera` the camera) may be used now.
    // Always on the desktop, which asks by itself. On Android, false the
    // first time: the system's prompt is shown, and `retry` runs once it is
    // answered yes (a status line says so when it is answered no).
    bool HaveMediaPermission(bool camera, std::function<void()> retry);
    // Whether this build reaches `providerId`: its provider registered, or a
    // module for it in the plug-in folder. A network it cannot reach is not in
    // the "Add messenger" menu.
    bool NetworkAvailable(const std::string& providerId) const;

    // ---- actions -------------------------------------------------------------
    // To ChatCube's own network: makes the ID, unlocks it, connects - and
    // connects again (Try again, ScheduleOwnRetry), behind the chats when
    // they are shown. One at a time.
    void SignIn();
    // The ID is open and its relay is asked: the other messengers start, and
    // the chats show in a few seconds at the latest.
    void OnOwnOpened();
    // Connected, by a sign-in or by the provider itself: the lists are read
    // when it was not before.
    void OnOwnConnected();
    // The ID is open and its network not reached: the chats and the other
    // messengers are there without it, under a notice that says `why`.
    void OnOwnFailed(const std::string& why);
    void ScheduleOwnRetry();            // SignIn again: soon, then less and less often
    void StopOwnTimers();
    void ShowChatsMeanwhile();          // the chat view, with ChatCube not connected
    void ShowMyId();
    void ForgetTypedSecrets();          // the passwords and the code, once used
    // The other messengers' stored sessions, resumed - once, at the start.
    // Telegram's own: it waits a moment for the relay's keys.
    void StartOtherNetworks();
    void ResumeTelegram();
    bool CanResume(const std::string& providerId) const;   // signed in before, and not now
    // The sign-in page's fields for what it does now: create an ID (name,
    // e-mail, phone, how to sign in), or sign in (the password or the code
    // the provider asks for).
    void UpdateSignInForm();
    // After a new ID: the protection chosen with it set up (a password at
    // once; an authenticator finished in the Edit profile window).
    void FinishCreatedProtection(UltraIMSignInProtection chosen, const std::string& password);
    void EditProfile();
    // My profile picture beside my ID, or the logo while there is none.
    void RefreshMyPicture();
    // "Recover my ChatCube ID": the address, then - once the link e-mailed
    // to it was opened and approved - signed in. While it waits, the relay is
    // asked every few seconds (PollRecovery).
    void ToggleRecoveryForm();
    // The ID is on this device, and the device is none of the ID's: another
    // one is its main device (UltraIMDeviceSafety::isNotListedHere). Said
    // over the chats and on Settings > Networks > Devices (NotListedText);
    // from there the sign-in page opens to link this device, or to recover
    // the ID here - with the chats, and back to them.
    void BringIdHere(bool link);
    std::string NotListedText() const;
    // "Link this device to my ChatCube ID": this device's name, then the
    // pairing code and its QR code for the ID's main device - and, after a
    // typed code, the number both show. Each step comes as a
    // DeviceLinkChange event (OnDeviceLink); once it is Done, signed in.
    void ToggleLinkForm();
    void LinkThisDevice();
    void OnDeviceLink(const UltraIMDeviceLink& link);
    // The ID's devices changed; `newDeviceId`: one that was just linked - said
    // on every device.
    // `note`: something to tell the owner with it ("" nothing).
    void OnDevicesChanged(const std::string& newDeviceId, const std::string& note);
    // The chats from before this device was linked: the owner is asked once,
    // after linking, whether one of the other devices is to send them here
    // (AskForHistory) - and told where that stands (OnHistoryChanged; of a
    // chat: it got earlier messages).
    void AskForHistory();
    void OnHistoryChanged(const std::string& conversationId);
    // Another of the owner's devices asks this one for the chats from before
    // it was linked, later than at linking: the owner is asked here - once
    // for each time it asks - and a question nobody waits for any more goes.
    void ShowHistoryAsks(const UltraIMHistoryState& state);
    void AskAboutHistory(const UltraIMHistoryAsk& ask, const std::string& deviceName);
    // The ChatCube ID is on this device no more: the first page again.
    void OnAccountGone(const std::string& why);
    // The relay says something new of the profile: whether the e-mail with the
    // address's link, or the SMS with the phone number's code, could not be
    // sent, which the status line then says.
    void OnProfileChanged();
    // An ID does not chat before its e-mail address is confirmed (the
    // profile's waitsForEmail): the notice over the chats asks for it, with
    // Send again and Edit profile, and nothing is written, called, added or
    // joined on ChatCube's own network - the other messengers go on.
    void NoteProfile(const UltraIMAccountProfile& profile);
    void SendConfirmationAgain();
    std::string WhyNoChat(const std::string& providerId) const;    // "" when it may
    bool MayChat(const std::string& providerId);                   // and says why not
    void ShowSignUpStep(int step);     // a new ID's step on the form: 0 the name, 1 the rest
    // Between the two, and once for an ID that is here already: the terms and
    // the house rules (ChatCubeTermsPage), in the place of what is shown.
    void ShowTermsPage(ChatCubeTermsPage::Step step, ChatCubeTermsPage::Reason reason);
    void LeaveTermsPage();              // Back to the name; Later, to the chats
    void OnTermsAccepted();
    void AskForTerms();                 // connected: an ID that did not accept the terms in force
    void Recover();
    void PollRecovery();
    // A recovery by the phone number waits a day for the ID: asked for again
    // after ChatCube was closed (the network kept it), every few seconds
    // while the link is still to be confirmed and once a minute after.
    // It is the network's, not the form's: the form closed, the notice over
    // the chats says when the ID comes (WaitingRecoveryText) and the asking
    // goes on (WatchRecovery); CancelRecovery alone gives it up.
    void ResumeRecovery();
    bool RecoveryWaits(UltraIMPendingRecovery& pending) const;
    std::string WaitingRecoveryText(const UltraIMPendingRecovery& pending) const;
    void ShowWaitingRecovery(const UltraIMPendingRecovery& pending);
    void WatchRecovery();
    void CancelRecovery();
    void PollRecoveryEvery(int milliseconds);
    void StopRecoveryPolling();
    void AddContact();
    void AddContactById(const std::string& id);
    // On that network, chosen (the menu that asks) or the address's own.
    void AddContactOn(const std::string& provider, const std::string& id);
    void RefreshNearby();           // the "On this network" list
    // The "Public groups" list: the ChatCube groups anyone may join, those
    // not joined yet, each with Join; and the owner's switch in a group's menu.
    void RefreshPublicGroups();
    void JoinPublicGroup(const std::string& conversationId, const std::string& title);
    void SetGroupPublic(const std::string& conversationId, bool isPublic);
    // ---- the messengers next to ChatCube Direct ---------------------------------
    // The "Add messenger" button's menu: the networks this build reaches
    // that are not connected, each with its logo and name.
    void OpenAddMessengerMenu();
    // One chosen there: its module loaded, its sign-in in the account window.
    void AddMessenger(const std::string& providerId);
    // Signed in to, or its connection lost and coming back: the network has
    // a row above the chat list and is not in the menu.
    bool NetworkConnected(const std::string& providerId) const;
    // The account window: one network's sign-in form at a time, in a window
    // of its own over the main one, as tall as the form (a QR code makes it
    // taller, the next step shorter). The forms are built once
    // (BuildAccountForms) and outlive the window: one closed with a sign-in
    // under way shows where it stands when opened again.
    void BuildAccountForms();
    void ShowAccountForm(const std::string& providerId);
    // The window closed, when it shows that network's form (it signed in, or
    // was signed out of).
    void HideAccountForm(const std::string& providerId);
    void CloseAccountWindow();
    // Every network's form, by its provider.
    std::vector<std::pair<std::string, std::shared_ptr<UltraCanvas::UltraCanvasContainer>>> AccountForms() const;
    // The line under the form: what the network said last (SetProviderStatus
    // sets it too, for the network shown), or what the form misses.
    void SetAccountStatus(const std::string& text);
    // Something a form misses ("enter your phone number"): on the main
    // window's status line and under the form.
    void SetFormStatus(const std::string& text);
    // The connected messengers' rows above the chat list, one each, and the
    // "Add messenger" button shown while a network is left to add. Called
    // when a network connects or goes.
    void UpdateNetworkRows();
    // Their figures - the new messages and the chats they are in - from the
    // chat list, and the blink while one is fresh. Called when the list changes.
    void UpdateNetworkStats();
    // A row's switch: the chat list shows the chats of the messengers
    // switched on (none on: every chat). ApplyNetworkFilter puts
    // networkFilter_ into the list and the switches' colours.
    void ToggleNetworkFilter(const std::string& providerId);
    void ApplyNetworkFilter();
    void SelectActiveRow();
    void ColourNetworkRows();
    // A row's menu: the newest unread chat, a Matrix account's keys, Sign out.
    void ShowNetworkMenu(const std::string& providerId);
    void OpenNewestUnread(const std::string& providerId);

    void SignInToMatrix(bool stored);
    // A Mastodon account: the server, then its sign-in page in the browser.
    void SignInToMastodon(bool stored);
    // A network signed in to with a server, a user and a password - and a
    // code when the account asks for one (Mattermost's MFA): Mattermost and
    // Zulip, one form each, built and run alike.
    struct AccountForm {
        std::string providerId;
        std::string name;                                   // "Mattermost"
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> form;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> server;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> user;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> password;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> code;
        std::shared_ptr<UltraCanvas::UltraCanvasButton>    signIn;
        bool serverOptional = false;        // XMPP: the address's domain finds the server
        bool passwordOptional = false;      // IRC: only a registered nick has one
    };
    void BuildAccountForm(AccountForm& f, UltraCanvas::UltraCanvasContainer& page, const std::string& serverHint,
                          const std::string& userHint);
    void SignInToAccount(AccountForm& f, bool stored);
    AccountForm* AccountFormOf(const std::string& providerId);
    // Signal: this computer linked to the phone's Signal account by a QR
    // code, through signal-cli (a daemon address, or one ChatCube starts).
    void SignInToSignal(bool stored);
    bool OnSignalEvent(const UltraIMEvent& e);
    // A network's sign-in and connection events: true when they were one of these forms'.
    bool OnAccountEvent(const UltraIMEvent& e);
    // The keys to encrypted Matrix rooms to a passphrase-protected file (the
    // format Element reads), and back from one.
    void ExportMatrixKeys();
    void ImportMatrixKeys();
    // Telegram signs in in steps: the form shows the field the next one needs.
    void SignInToTelegram(bool stored);
    // A QR code instead of the number and the code: the form shows one for
    // the phone's Telegram app to scan.
    void SignInToTelegramByQrCode();
    // The credentials to the provider; `stored` when nothing was typed (the
    // stored session resumed).
    void SendTelegramSignIn(UltraIMCredentials credentials, bool stored);
    void UpdateTelegramForm();
    // The Telegram application's API ID and hash the relay keeps, so nobody
    // types them; then `then` (the stored Telegram session resumed, say).
    void FetchTelegramCredentials(std::function<void()> then);
    // The networks an address can belong to, the likeliest first: @name:server
    // Matrix; @user@server Mastodon; @user Telegram or Mattermost; +phone, t.me
    // Telegram; name@domain Zulip or Mattermost; a ChatCube ID ChatCube.
    std::vector<std::string> ProvidersOfAddress(const std::string& address) const;
    // The provider an address belongs to: @name:server Matrix, +phone /
    // @username / t.me/... Telegram, anything else a ChatCube ID.
    std::string ProviderOfAddress(const std::string& address) const;
    // The provider of a conversation (Direct, or Matrix for its rooms).
    std::string ProviderOf(const std::string& conversationId) const;
    // The new group's form over the chat list, open or closed. Closed, its
    // fields are emptied; open, the Group button reads "Chats".
    void ToggleGroupForm();
    void ShowGroupForm(bool show);
    // The people to tick as members: everyone the chat list has a chat with,
    // on a network that makes groups. Ticking one on a network greys out
    // those on the others - a group is on one network.
    void FillGroupContacts();
    // The people of the chat list a group may have: their direct chats, on
    // `providerId` ("" for every network that makes groups), those in
    // `except` left out; by name, the network beside it when there are several.
    std::vector<PickablePerson> PeopleToPick(const std::string& providerId,
                                             const std::vector<std::string>& except) const;
    void CreateGroup();
    void CopyMyId();
    void OpenConversation(const std::string& conversationId);
    void SendCurrentMessage();
    // The paperclip: a picture, a video or any file, chosen through
    // FileLoader's dialog, into the composer's strip of what goes with the
    // next message.
    void AttachFile();
    // Ctrl+V in the message field with a file or a picture on the clipboard:
    // the file, or the picture written to a file of ChatCube's own, into the
    // strip. False when the clipboard holds neither (text pastes as text).
    bool PasteAttachment();
    // The screenshot button: the window hides, the screen is captured once
    // it has gone, an area of it chosen (a window clicked, or a rectangle
    // dragged; Esc gives up), and the picture goes into the strip like a
    // pasted one. The window comes back either way.
    // forShare: the area chosen is shared in the call, not put in a message.
    void TakeScreenshot(bool forShare = false);
    void PickScreenArea();
    void StageScreenshot(const UltraCanvas::Rect2Di& area);
    void EndScreenshot();
    // A new file in ChatCube's cache for a picture of its own (pasted, a
    // screenshot): "<prefix>-<date>-<time>[-n]" with no extension yet, free
    // as .png and .jpg; "" when the folder cannot be made.
    std::string NewCachedPicturePath(const std::string& prefix) const;
    // The feature icons as Settings > Display > Feature icons places them:
    // shown in the field's row, behind the + (its menu), or not at all; a
    // feature the open conversation cannot use is greyed out
    void ApplyFeatureIcons();
    // Whether a feature can be used in the open conversation now
    bool FeatureUsable(Feature feature) const;
    // A feature started, from its icon or from the + menu
    void RunFeature(Feature feature);
    void OpenFeatureMenu();
    // What the registered extensions put under the + (ChatCubeExtension.h)
    std::vector<UltraCanvas::MenuItemData> ExtensionFeatureItems();
    // Smileys & stickers: the grid of the set chosen last, or the list of
    // sets (the arrow beside it)
    void OpenEmojiGrid();
    void OpenEmojiSets();
    void InsertIntoMessage(const std::string& text);
    void StageSticker(const std::string& svgPath);
    // The location window; its place into the message
    void OpenLocation();
    void InsertLocation(const MapPlace& place);
    // Where an element is in the window, for a menu or popup beside it
    UltraCanvas::Rect2Di WindowRectOf(UltraCanvas::UltraCanvasUIElement& element) const;
    // Files dropped on the window (an event filter on it): onto a chat in
    // the list, that chat opens and they wait in its strip; anywhere else,
    // they wait in the open chat's. False when the drop carries no file.
    bool DropFiles(const UltraCanvas::UCEvent& event);
    // Into the strip: a tile with the picture, or the file's name and size,
    // and a x that takes it out again. `ownFile`: a file ChatCube made (a
    // pasted picture), deleted when dropped.
    void StageAttachment(const std::string& path, bool ownFile);
    void RemoveStagedAttachment(const UltraCanvas::UltraCanvasContainer* tile);
    void UpdateAttachmentStrip();
    // The text as a message of its own; a file to the open conversation with
    // `caption` (a picture's or a video's; a file takes none).
    // replyTo: the message the text answers ("" none).
    void SendText(const std::string& text, const std::string& replyTo = std::string());
    // `seconds`: a recording's length; `voice`: a recording from the
    // microphone, sent as a voice message (a file where the network has none).
    // `original`: a picture goes as the file it is, whatever Handling >
    // Transfer images says (the answer to its question); without it the
    // setting decides - an optimized copy when that is smaller, or the file.
    void SendAttachment(const std::string& path, const std::string& caption, const std::string& replyTo = std::string(),
                        double seconds = 0, bool voice = false, bool original = false);
    // Handling > Transfer images, "Ask each time": the pictures waiting in
    // the strip are measured (in the background), and when a copy would make
    // one smaller the person is asked - with the size of the originals and
    // of the copies - which is to go; then what waits is sent.
    void AskPictureTransfer();
    // Whether what waits in the strip may go: a file larger than the relay
    // takes needs the owner's ULTRA OS Cloud. False: it is being asked how
    // it stands (then this is sent again), or the person is asked.
    bool LargeFilesMayGo(bool originalPictures);
    void AskAboutCloud(const std::string& path, int64_t bytes);
    // `why` in the owner's language when it is that the file is too large.
    std::string WhyNotSent(const std::string& providerId, const std::string& path, const std::string& why) const;

    // ---- reply and edit --------------------------------------------------------
    // The composer answers a message (Reply), or changes one of ours (Edit:
    // its words in the field, Enter keeps them, Escape gives up); a bar over
    // the field says which, with a x. A text or a picture's caption can be
    // changed from the moment it shows, also while it is still being sent.
    bool CanReply(const UltraIMMessage& message) const;
    bool CanEdit(const UltraIMMessage& message) const;
    void StartReply(const UltraIMMessage& message);
    // Reactions, where the network takes them: a click on a reaction's pill
    // gives the same one, or takes ours back; React (the hover bar, the
    // message menu) lists what the message can be given, by a point of the
    // window. The network's MessageUpdate shows the outcome.
    bool CanReact(const UltraIMMessage& message) const;
    void ToggleReaction(const UltraIMMessage& message, const std::string& emoji);
    void OpenReactionPicker(const UltraIMMessage& message, const UltraCanvas::Point2Di& at);
    void StartEdit(const UltraIMMessage& message);
    // Up in an empty field: the newest of our messages that can be changed,
    // in sight and in the field. False: there is none, or the field is busy.
    bool EditLastMessage();
    void SaveEdit(const std::string& text);
    void ClearComposerMode();
    void UpdateComposerBar();

    // ---- to the message a reply answers ------------------------------------------
    // A click on a reply's quote (or the message menu's "Go to the replied
    // message"): the chat scrolls to that message and lights it for a
    // moment. One older than what is loaded is looked for in the history,
    // page by page, and shown with everything between; a search's matches
    // give way to the chat first.
    void JumpToMessage(const std::string& messageId);
    // Shows and lights a message that is in the list; false when it is not.
    bool RevealMessage(const std::string& messageId);
    // Rows are measured as they are painted, and history comes behind: for
    // a moment the message gone to is kept in sight, until the reader scrolls.
    bool RevealHeld() const;
    void HoldReveal();
    // A jump that waits for the chat's messages (jumpId_): done now when
    // they have it; `all` when no more of them come by themselves.
    void SettleJump(bool all);
    void LookForMessage(const std::string& messageId);
    struct OlderSearch;
    void LookForMessageOn(const std::shared_ptr<OlderSearch>& search);
    // The messages answered by the replies shown but older than what is
    // loaded, for the pictures in their quotes: out of ChatCube's own
    // history, which is all on this device. The other networks are not
    // asked - their pages come over the line, with every file in them.
    void FindQuoted();
    void FindQuotedOn(const std::string& conversationId, std::set<std::string> wanted, const std::string& before,
                      int page);
    // A click on the picture in a reply's quote: the original's picture or
    // file opened, its video played.
    void OpenQuoted(const UltraIMMessage& original);

    // ---- choosing messages: to forward them, or to copy them ------------------------
    // Forward and Copy (the message menu, the hover bar) start choosing:
    // each message has a box beside it, the one it was asked on ticked, and
    // in the field's place a bar - x, "2 selected", and Forward or Copy. A
    // click on a message ticks it or takes the tick away; x, Escape or
    // another chat end it.
    //   Forward  opens the forward window: the network (when more than one
    //            has chats), then its chats; Send there forwards the
    //            messages ticked, oldest first, to every chat ticked, and
    //            the words typed with them after.
    //   Copy     puts the words of the messages ticked on the clipboard,
    //            oldest first (CopiedText, ChatCubeViews.h: one message's
    //            words as they are, several each with its time and who
    //            wrote it) - the bar's Copy, Enter, or Ctrl+C.
    enum class Choosing { Off, ToForward, ToCopy };
    bool CanForward(const UltraIMMessage& message) const;
    // Words to copy: a message that has some.
    bool CanCopyText(const UltraIMMessage& message) const;
    void StartForwarding(const UltraIMMessage& message);
    void StartCopying(const UltraIMMessage& message);
    void StartChoosing(Choosing what, const UltraIMMessage& message);
    void EndChoosing();
    void ToggleChoice(int row);
    void UpdateChoosingBar();
    void OpenForwardWindow();
    void CopyChosenMessages();
    // Who wrote a message, for a line of copied text: the owner's own name,
    // the sender's, or - in a chat with one person - that person's.
    std::string WriterOf(const UltraIMMessage& message) const;
    // The messages chosen, in the chat's order.
    std::vector<UltraIMMessage> ChosenMessages() const;
    // What is being forwarded, in words, for the window's preview.
    std::string ForwardPreview(const std::vector<UltraIMMessage>& messages) const;
    // Each message to each chat of `providerId`, in order: a file not on
    // this computer yet is fetched from the chat it is in first. Then `note`
    // ("" none) as a text of its own.
    void ForwardMessages(const std::string& providerId, const std::vector<std::string>& conversationIds,
                         const std::vector<UltraIMMessage>& messages, const std::string& note);

    // ---- drafts ------------------------------------------------------------------
    // What the open chat has in its composer - the words, a reply under way,
    // the files waiting - goes with it when another chat is opened
    // (StashDraft), and comes back when it is opened again (RestoreDraft);
    // its row says "Draft:" meanwhile. A chat that goes takes its draft
    // with it (DropDraft). An edit under way is given up; the words it took
    // the field from are the draft. They go to disk with the kept chats
    // (SaveKept), the open chat's composer too, and come back at the next start.
    void StashDraft();
    void RestoreDraft(const std::string& conversationId);
    void DropDraft(const std::string& conversationId);
    // What a draft's row says after "Draft:" ("" when there is nothing to keep).
    std::string DraftLine(const std::string& text, size_t files) const;
    // The field's words set by ChatCube, not typed: no "typing" told for them.
    void SetComposerText(const std::string& text);
    // The networks' icons and names for the chat list's marks, and the header's.
    void UpdateNetworkMarks();

    // ---- search ------------------------------------------------------------------
    // The field over the chat: what is typed searches the conversation's
    // history (the provider's search, else the history fetched and
    // filtered), the list showing only what matches until it is cleared.
    void ScheduleSearch();
    void RunSearch();
    void ClearSearch(bool reload);
    void LoadMessages();

    // ---- the chats' messages kept ------------------------------------------------
    // Opening a chat shows its messages at once when they are kept here: the
    // chats opened lately, and the newest few of the list, fetched in the
    // background once it is there. A chat not kept shows its newest page
    // first (a short fetch) and the rest of its history after it; either
    // way the network is asked for what is new, and the chat follows.
    struct KeptChat {
        std::vector<UltraIMMessage> messages;   // oldest first, as shown
        uint64_t used = 0;                      // when last opened or kept, for the oldest to go
    };
    void KeepMessages(const std::string& conversationId, std::vector<UltraIMMessage> messages);
    // The open chat's rows as they are (not while a search shows its matches).
    void KeepShownMessages();
    // A message that came, changed or went in a chat that is kept and not open.
    void UpdateKept(const UltraIMEvent& e);
    // A fetch's answer for the open chat: in place of what is shown, at its
    // end when the reader was there, else where they were reading. Older
    // history a jump brought (olderShown_) stays above it.
    void ShowFetchedMessages(const std::vector<UltraIMMessage>& list);
    // The newest chats of the list not kept yet, one after the other.
    void PrefetchChats();
    void PrefetchNext();
    // On disk too (ChatCubeKeptChats.h), encrypted, while ChatCube signs in
    // without a password - with one, or a code, nothing is kept there:
    // read once, when the chat list first comes; written a little after a
    // change and when the window closes.
    bool KeptOnDisk() const;
    void LoadKeptFromDisk();
    void ScheduleKeptSave();
    void SaveKept();
    void ForgetKeptOf(const std::string& providerId);
    std::string keptFolder_;
    bool keptLoaded_ = false;
    UltraCanvas::TimerId keptSaveTimer_ = 0;
#if defined(__ANDROID__)
    // The emulator test (scripts/android-emulator-chatcube.sh) taps the
    // controls it needs: with the debug log on, where each is - or that it
    // is hidden - goes to the log whenever that changes.
    void LogTestPlaces();
    UltraCanvas::TimerId testPlacesTimer_ = 0;
    std::map<std::string, std::string> testPlaces_;
#endif
    std::map<std::string, KeptChat> keptChats_;
    uint64_t keptClock_ = 0;
    std::deque<std::string> prefetchQueue_;
    bool prefetching_ = false;

    // ---- messages that were not sent -----------------------------------------
    // Why each of our messages was not sent, by its client id: the network's
    // own words (UltraIMEvent::errorText) or ChatCube's, and when. Kept while
    // ChatCube runs; a message that failed before shows without a reason.
    struct SendFailure {
        std::string providerId;
        std::string conversationId;
        std::string reason;
        int64_t     whenMs = 0;
    };
    std::map<std::string, SendFailure> sendFailures_;
    void NoteSendFailure(const std::string& clientId, const std::string& providerId,
                         const std::string& conversationId, const std::string& reason);
    std::string SendFailureReason(const std::string& clientId) const;
    // The report: what was sent, where, when, and the reason - as text to
    // copy into a bug report - and a dialog that shows it.
    std::string SendFailureReport(const UltraIMMessage& message) const;
    void ShowSendFailure(const UltraIMMessage& message);
    // A click on our message that was not sent: the report, once the click
    // cannot be a double click's first any more (that selects a word, and
    // CancelSendFailureSoon gives the report up). Not shown if the message
    // has left the chat meanwhile.
    void ShowSendFailureSoon(const UltraIMMessage& message);
    void CancelSendFailureSoon();
    UltraCanvas::TimerId failureTimer_ = 0;
    std::string failureId_;            // ShowSendFailureSoon: whose report

    // ---- recordings ------------------------------------------------------------
    // The microphone: a bar in the composer while it records (its length, x
    // to throw it away, send); sent as a voice message.
    void StartVoiceRecording();
    void FinishVoiceRecording(bool send);
    void UpdateRecordBar();
    // The camera button: the camera over the field, recorded with its red
    // button, then sent as a video, or thrown away.
    void OpenVideoRecorder();
    void CloseVideoRecorder(bool keepFile);
    void SendVideoMessage();
    // A sound's bubble - a voice message or a song: played here, or paused;
    // fetched first. A paused one goes on from where it stopped.
    void ToggleVoicePlayback(int row);
    // A video played in the chat: a player under the messages, with its own
    // controls and a x; fetched first. The bar between the two is dragged to
    // make it larger or smaller (kept: Settings::videoShare); its full-screen
    // button and a double click on the picture give it the whole screen.
    void PlayVideoInChat(const UltraIMMessage& message);
    void ShowVideoPlayer(const std::string& path, const std::string& title, const std::string& clientId);
    void CloseVideoPlayer();
    // The player over the whole window, which is made full screen, or back
    // in the chat; it plays on either way.
    void SetVideoFullScreen(bool on);
    // A search's kind (the chips over the chat): everything, or pictures,
    // videos, audio, files or links only.
    void SetSearchKind(UltraIMSearchKind kind);
    // A video without a preview picture (its sender's ChatCube made none,
    // the network has none) or with one that is a short clip itself (an
    // MPEG-4 preview a Telegram sender gave): a picture made from the file
    // here - the video's own, else the clip - in the background, with the
    // video's size and length, once per message. A video not here is fetched
    // for it first when Handling > Video previews allows its size
    // (FetchVideoForPreview).
    void EnsureVideoPreview(const UltraIMMessage& message);
    // A video of the open chat fetched in the background for its preview
    // picture, as Handling > Video previews allows: two at a time, the
    // latest asked first, none of a chat no longer open.
    void FetchVideoForPreview(const UltraIMMessage& message);
    void NextVideoFetch();
    // Whether a file is a video clip (MP4 / QuickTime, WebM / Matroska) by
    // its first bytes - a preview picture that is one cannot be drawn.
    bool IsVideoClip(const std::string& path);
    // Runs `f` on the UI thread, unless the window has gone meanwhile.
    void OnUI(std::function<void()> f);
    void PlayVoice(const std::string& clientId, const std::string& path);
    void StopVoicePlayback();
    // A message from someone else, new now: the chime when it is not in
    // sight, and while ChatCube is not in front the notification on the
    // desktop and the taskbar button (Settings > Messages > New messages).
    // OnEvent calls it in the loop's next turn, once the message is drawn.
    void AlertNewMessage(const UltraIMEvent& e);
    // A message's picture on this computer ("" none: not a picture, or not
    // here yet); onto the clipboard as a PNG; a copy of it opened in UltraPaint.
    std::string PictureFile(const UltraIMMessage& m) const;
    // Why a file could not be fetched, as the status line says it. A file
    // of an earlier message is on another of the owner's devices: said so
    // that the owner can do something about it.
    std::string FetchFailure(const std::string& provider, const std::string& name, int64_t bytes,
                             const UltraIMResult& r) const;
    void CopyPicture(const UltraIMMessage& m);
    void EditPicture(const UltraIMMessage& m);
    // The copy opened in UltraPaint, watched: saved there, it is offered in
    // its chat - in the strip over the message field, for Send (the chat
    // open; otherwise once it is opened). Watched while ChatCube runs, for
    // kPaintWatchHours at most.
    struct PaintEdit {
        std::string path;
        std::string providerId;
        std::string conversationId;
        int64_t written = 0;        // the file's time when copied, then when last offered
        int64_t seenTime = 0;       // at the last look: a save still being written settles first
        int64_t seenSize = -1;
        bool ready = false;         // saved, its chat not open: offered when it is
        int64_t sinceMs = 0;        // when it was opened in UltraPaint
    };
    std::vector<PaintEdit> paintEdits_;
    uint64_t paintTimer_ = 0;
    void WatchPaintEdit(const std::string& path, const std::string& providerId, const std::string& conversationId);
    void PollPaintEdits();
    void OfferPaintEdit(const PaintEdit& edit);     // into the strip, the open chat's
    // A message whole, in a window of its own: one cut short in its bubble
    // ("Show the whole message"), or one written in Markdown.
    void ShowWholeMessage(const UltraIMMessage& m);
    // A message translated on this device (Settings > Handling >
    // Translation, off until turned on: Translate opens that page until then).
    // Its menu's items for that - how many they are; what Translate does:
    // finds out the language, or asks it when that is not clear, and asks
    // before it downloads one.
    int  AddTranslationItems(UltraCanvas::UltraCanvasMenu& menu, const UltraIMMessage& message);
    std::vector<UltraCanvas::MenuItemData> LanguageItems(const UltraIMMessage& message);
    void TranslateMessage(const UltraIMMessage& message, const std::string& source);
    // A message's words as they were written - Markdown, marks and all -
    // into a .md file where the user says.
    void SaveAsMarkdown(const UltraIMMessage& m);
    // The new messages of every chat counted: on the taskbar button (the
    // Dock's icon) and at the head of the title, "(3) ChatCube 0.1.44".
    void UpdateUnreadSignals();
    // Holds the sound playing where it is (pausedVoice_); Stop forgets it.
    void PauseVoicePlayback();
    // Where a recording is written: ChatCube's cache, a name by the time.
    std::string RecordingPath(const std::string& prefix, const std::string& extension) const;
    // Whether the open conversation's network takes pictures and files.
    bool AttachmentsPossible() const;
    // A click on a bubble's picture or file: shown in the media viewer, fetched
    // first when the provider has not yet (a video, a file).
    void OpenAttachment(const UltraIMMessage& message);
    void ShowAttachment(const std::string& path);
    // A right click on a message: its file opened or saved to a place of
    // the user's choosing, and the message deleted - for oneself, for
    // everyone - as far as its messenger's rules allow now
    // (UltraIM_GetDeleteChoices). `byFinger`: opened by a press and hold,
    // which offers Select text in every layout.
    void ShowMessageMenu(int row, int windowX, int windowY, bool byFinger);

    // ---- a message's words: its links, and part of it selected ----------
    // A press on a message's words (the list's onCellPressed): a mouse
    // selects by dragging across them, as in any text, and a click on a link
    // opens it. A finger's tap on a link opens it and its drag scrolls the
    // chat - unless the message is the one a phone's Select text is on, where
    // a drag selects. False leaves the press to the list (a picture, a file).
    bool PressMessageText(int row, const UltraCanvas::Point2Di& at, const UltraCanvas::UCEvent& event);
    void DragMessageText(int row, const UltraCanvas::Point2Di& at);
    void ReleaseMessageText(int row, const UltraCanvas::Point2Di& at);
    // A double-click on a message's words that are not ours to change (the
    // list's onCellDoubleClicked; ours open the editor): the word under it
    // selected, as in any text (WordAt). A finger's double tap starts Select
    // text with that word, so its bar's Copy is at hand. On a link nothing:
    // its first click opened it.
    void SelectMessageWord(int row, const UltraCanvas::Point2Di& at);
    // The part of a message's words selected, bytes [begin, end) in either
    // order: shown by the bubbles, copied by Ctrl+C, the menu's Copy selection,
    // the hover bar's Copy and the phone's bar. begin == end: nothing.
    void SetMessageSelection(const std::string& clientId, int begin, int end);
    void ClearMessageSelection();
    std::string SelectedMessageText() const;           // "" for none
    // Puts the selected words on the clipboard; false when none are.
    bool CopyMessageSelection();
    // A phone's Select text: the message's words all selected (or bytes
    // [begin, end) of them, when end > begin), and in the field's place a
    // bar with Copy, Select all and Done; a finger's drag on the words
    // chooses what is selected. Done, Copy, another chat, or a tap off the
    // words ends it.
    void StartSelectText(const UltraIMMessage& message, int begin = 0, int end = -1);
    void EndSelectText();
    // A link in a message, in the browser. Only http and https (FindLinks
    // makes no other), and never through a shell (OpenURL).
    void OpenLink(const std::string& url);
    // The hover action bar over a message (MessageListView): whether a
    // button does something for that row's message, and what it does.
    bool MessageActionAllowed(int row, MessageAction action) const;
    // A picture, video, audio or file to save (a sticker is none).
    bool MessageHasFile(int row) const;
    void OnMessageAction(int row, MessageAction action, const UltraCanvas::Point2Di& buttonBottomLeftInWindow);
    // The message's file copied to where the user says, fetched first when
    // it is not on this computer yet.
    void SaveAttachment(const UltraIMMessage& message);
    void SaveAttachmentAs(const std::string& path, const std::string& name);
    void DeleteMessage(const UltraIMMessage& message, UltraIMDeleteScope scope);
    void UpdateHeader();
    // The status line: what the last action said, then every network's own
    // state - "Added Bob · ChatCube: connected · Telegram: waiting for the
    // network…" - so one network's news never hides another's.
    void SetStatus(const std::string& text);                                      // the action's part
    void SetProviderStatus(const std::string& providerId, const std::string& text);   // "" removes the entry
    void RenderStatus();
    // The networks of the sidebar, in its order, under the names it shows.
    std::vector<std::pair<std::string, const char*>> Networks() const;
    std::string NetworkName(const std::string& providerId) const;
    // The network's module loaded if it is not yet (on demand); its info.
    bool LoadNetwork(const std::string& providerId, UltraIMProviderInfo& info);
    void SetSignInStatus(const std::string& text);
    void RefreshConversations();
    // The chat to its newest message, and following it again (a conversation
    // opened, its messages loaded, a search's matches shown, the Down button).
    void ScrollToEnd();
    // A message joined the open chat (`added`: a new row, not one changed in
    // place): the chat follows it when the reader is at the end; scrolled
    // up, it stays where it is and the Down button blinks.
    void FollowNewMessage(bool added);
    // The reader scrolled the messages (MessageListView::onScrolled).
    void OnMessagesScrolled(bool atEnd);
    // The page before the oldest message shown, fetched and put above it:
    // asked for when the reader scrolls up to within a screen of it. The
    // reader stays where they are. Not among a search's matches, one page
    // at a time, and no more once nothing earlier came.
    void LoadEarlierMessages();
    // ... when the reader is within a screen of the oldest message shown.
    void LoadEarlierWhenNear();
    // The open chat got messages it did not have - a history copy brings
    // the earlier ones a page at a time, and what a device missed lies
    // between those it has. Its newest page is read again and put in the
    // place of what is shown (ShowFetchedMessages), and nothing is done
    // when it brings nothing new: the reader stays where they are - at the
    // end, or as far from it as before - and the pages they scrolled up to
    // stay above. Not LoadMessages, which opens a chat: at its end, with
    // its newest page alone. A page that does not reach what the reader is
    // looking at further up waits until they are back at the end
    // (refreshAtEnd_).
    void RefreshMessages();
    // Messages that came while scrolled up are in sight: the chat marked read.
    void SeeMessagesBelow();
    // The Down button shown while the chat is scrolled away from its end,
    // blinking while there are messages below that came meanwhile.
    void UpdateJumpDown();
    void ColourJumpDown();

    // ---- the chat list's menu --------------------------------------------------
    // A right-click on a conversation (it does not open it): what can be done
    // with it - for a person and for a group - as far as its network allows
    // (UltraIM's ManageGroups and LeaveConversation capabilities).
    //
    //   Open                      Members (3)  >  Bob     >  Send a message
    //   Mark as unread                             Carol      Copy ID
    //   Pin to top                                 You        Remove from group
    //   Mute
    //   ----------------          Add members
    //   Voice call / Video call   Rename group
    //   Copy ChatCube ID          ----------------
    //   Add to group  >           Leave group
    //   ----------------
    //   Delete chat
    void ShowConversationMenu(int row, int windowX, int windowY);
    bool ProviderCan(const std::string& providerId, UltraIMCapabilityFlags capability) const;
    // Pinned, marked unread and muted: kept in the settings file, shown in
    // the list. A muted chat announces no new message and is not counted on
    // the taskbar or in the title.
    void SetPinned(const std::string& conversationId, bool pinned);
    void SetMuted(const std::string& conversationId, bool muted);
    void SetMarkedUnread(const std::string& conversationId, bool unread);
    void MarkConversationRead(const std::string& conversationId);
    void ApplyMarks();
    // A conversation's new state into the list, the open one kept selected.
    void UpsertConversation(const UltraIMConversation& conversation);
    void CallFromMenu(const std::string& conversationId, bool video);
    void CopyAddress(const std::string& address);
    // A group's members: a name for each, a chat with one, one taken out.
    std::string MemberName(const UltraIMConversation& group, const std::string& memberId) const;
    // Who is typing: kept per conversation, shown in its row and its header.
    void SetTyping(const std::string& conversationId, const std::string& contactId, bool typing);
    void ExpireTyping();
    void ShowTyping(const std::string& conversationId);
    std::string TypingText(const UltraIMConversation& conversation) const;
    void MessageMember(const std::string& providerId, const std::string& memberId);
    void RemoveMember(const std::string& conversationId, const std::string& memberId);
    // Asked in a dialog (Add members: its own window, people to tick), then
    // done through UltraIM.
    void AskToRenameGroup(const std::string& conversationId);
    void AskToAddMembers(const std::string& conversationId);
    void AddToGroup(const std::string& groupId, const std::string& memberId);
    void AskToLeave(const std::string& conversationId);
    // A chat with someone who is no contact (UltraIMConversation::isRequest):
    // who asks, with Accept, Delete and Block, in place of the field.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildRequestBar();
    void UpdateRequestBar();
    void AcceptRequest();
    // Asks, then hears nothing more from the person of a 1:1 chat.
    void AskToBlock(const std::string& conversationId);
    // The group editor (name, description, public, members, blocked).
    void OpenGroupEditor(const std::string& conversationId);
    // The picture or the name over the open chat clicked: who it is with - the
    // group editor for a group, ChatCubeUserWindow for a person.
    void OpenConversationInfo();
    // The owner's: out of the group, and kept out until unblocked (asks first).
    void BlockMember(const std::string& conversationId, const std::string& memberId);
    // Whether the network keeps a group's members out: ChatCube's blocks, Telegram's bans.
    bool BlocksMembers(const std::string& provider) const;
    // To the network's moderators (UltraIM_Report): the chat as a whole
    // (messageIds {}) or those messages. The network leads: a reason chosen
    // from its own list (reportMenu_), a few words, until it is made.
    void Report(const std::string& provider, const std::string& conversationId,
                const std::vector<std::string>& messageIds, const std::string& optionId = std::string(),
                const std::string& text = std::string());
    // The same on ChatCube's own network: the relay's operator, asked for in a
    // window (ChatCubeReportWindow). `name`: who or what it is about.
    void ReportToRelay(const std::string& conversationId, const std::vector<std::string>& messageIds,
                       const std::string& name, bool isGroup);
    // Whether that network takes a report now.
    bool CanReport(const std::string& provider) const;
    // The open conversation gone (left, deleted, its network signed out of).
    void CloseConversationView();

    // ---- settings ------------------------------------------------------------
    // The gear: the Settings window, opened or raised.
    void OpenSettings(const std::string& page = std::string());    // (ChatCubeSettingsWindow::Show)
    // The settings as they are now, onto the window: the send key's words,
    // the nearby list, the typing line, the times and dates in the lists.
    void ApplySettings();
    // The theme changed (the desktop's look, the Settings window's Look
    // page): every colour set by hand set again (RestyleForLook), the
    // header's avatar and the lists painted in the new look.
    void ApplyLook();
    int themeHandler_ = 0;
    // Every network and where it stands, for the Settings window's Accounts page.
    std::vector<ChatCubeSettingsWindow::Account> Accounts() const;
    // Out of Matrix or Telegram: its conversations leave the list.
    void SignOutOf(const std::string& providerId);

    // ---- calls ---------------------------------------------------------------
    void StartCall(bool video);
    void AcceptCall();
    void EndCall();
    void ToggleMute();
    void ToggleCamera();
    void ConnectVideo();            // the call's pictures into the tiles
    // Sharing the screen: what to share (a whole monitor, or a window or an
    // area through the screenshot's picker), the share itself, its end.
    bool CanShareScreen() const;
    void OpenShareMenu();
    // `windowId`: the window the area is (followed when it moves), 0 for an
    // area or a monitor; `desktop`: the screen it is kept on.
    void BeginScreenShare(const UltraCanvas::Rect2Di& area, uint64_t windowId = 0,
                          const UltraCanvas::Rect2Di& desktop = UltraCanvas::Rect2Di());
    void StopScreenShare(const std::string& why = std::string());
    void ShowCallPictures();        // the video panel's size and captions for what is shown
    // The other side's picture across the whole window, the chat out of the
    // way (a double-click on it, Escape back)
    void SetCallFullWindow(bool on);
    void OnCallEvent(const UltraIMEvent& event);
    void UpdateCallBar();
    // The call bar's buttons with their words while there is room beside the
    // name; narrower, as icons that say the words in their tooltips - Hang up
    // (Accept, Decline) last.
    void FitCallBar();
    // Someone calls: the ring, and - as Settings > Calls and sounds >
    // Incoming calls says - the window to the front and a notification with
    // Accept and Decline while ChatCube is not in front.
    void AnnounceCall(const UltraIMEvent& event);
    // The ring and the calling tone end, the call's notification goes.
    void QuietCall();
    // In front of the other windows (out of the taskbar first), for a call.
    void ShowWindowForCall();
    // The devices and sounds of Settings > Calls and sounds, handed on. In a
    // call, the call bar and the status line say what became of its devices.
    void ApplyCallSettings();
    // Once a second in a call: whether its microphone or speaker went silent
    // (a headset unplugged) or is back. The strip under the call bar says so.
    void WatchCallDevices();
    std::string ContactName(const std::string& contactId) const;

    // ---- UltraIM -------------------------------------------------------------
    void OnEvent(const UltraIMEvent& event);

    std::string version_;
    std::string providerId_;
    uint64_t    subscription_ = 0;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    Settings settings_;
    std::shared_ptr<CloudStorage> cloud_;
    std::string dataFolder_;
    std::unique_ptr<ChatCubeSettingsWindow> settingsWindow_;   // made when the gear is first pressed

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> signInPage_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasUIElement>> signInFrame_;   // around its card: not in idWindow_
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     signInHeading_;     // in idWindow_: what it is for
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    signInCancel_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    idWindow_;          // signInPage_ is in it while it is open
    bool        idClosed_ = true;
    bool        withoutId_ = false;     // the chats are shown without an ID here (WithoutId)
    uint64_t    signInTry_ = 0;         // counts the cancelled: a late answer to one is nobody's
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> name_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> email_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> phone_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> protectionRow_;   // "Signing in on this computer" and the list
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>  protection_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> newPasswordRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> newPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> repeatPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> unlockPassword_;  // asked by the provider
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> unlockCode_;
    UltraIMAuthStep unlockStep_ = UltraIMAuthStep::Idle;
    // Recovering an ID instead of making one (a computer without one).
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    recoverToggle_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    recoverStop_;       // gives up the one by the phone number
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> recoverAddress_;
    bool        recovering_ = false;
    // Linking this device to an ID that is on another one, instead of
    // making or recovering one.
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    linkToggle_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> linkName_;          // what the owner calls this device
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> linkBox_;           // the code, its QR code, the hint
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     linkCode_;          // the pairing code, then the number
    std::shared_ptr<UltraCanvas::UltraCanvasQRCode>    linkQr_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     linkHint_;
    bool               linkingDevice_ = false;
    bool               askHistory_ = false;         // linked just now: the earlier chats are offered
    std::string        historyStatus_;              // what the status line said of them last
    bool               historyRunning_ = false;     // seen on their way: "copied" is said when they are here
    bool               historyWaited_ = false;      // ... or waited for, with nothing asked: that line goes again
    // The devices that ask this one for the earlier chats: since when each
    // asks (the question was put for that), and its question while it is open.
    std::map<std::string, int64_t> historyAsksPut_;
    std::map<std::string, std::weak_ptr<UltraCanvas::UltraCanvasModalDialog>> historyAskDialogs_;
    UltraIMDeviceLink  deviceLink_;        // where the pairing stands
    // Making an ID: 0 - the name (Next); then the terms and the house rules,
    // pages of their own (termsPage_); 1 - recovery, network and protection
    // (Create my ChatCube ID, Back).
    int signUpStep_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     signUpStepLabel_;   // "Step 1 of 4: your name"
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    signUpBack_;        // the last step back to the rules
    std::unique_ptr<ChatCubeTermsPage>                 termsPage_;
    bool termsAsked_ = false;          // asked of an ID that is here already, this time ChatCube runs
    bool deletingId_ = false;          // Settings > Extras > Delete my ID, waiting for the relay
    std::string recoveryId_;           // "" until the link is on its way
    uint64_t    recoveryTimer_ = 0;    // asks the relay whether it was opened (0: none)
    int         recoveryEveryMs_ = 0;  // how often it asks
    int64_t     recoveryWarned_ = 0;   // the recovery of this ID the owner was asked about (when it is handed over)
    bool        recoveryAsking_ = false;
    // ChatCube's own network, and the start of the others.
    bool        signingIn_ = false;    // a SignIn not answered yet
    bool        ownOpen_ = false;      // the ID is open: unlocked, its chats readable
    bool        ownOnline_ = false;    // connected, and its lists read
    std::string ownProblem_;           // why it could not connect ("" nothing to say)
    bool        ownNotListed_ = false; // ... because this device is none of the ID's (BringIdHere)
    bool        ownDeleted_ = false;   // ... because the ID was deleted at the relay, on its web page
    bool        emailWaits_ = false;   // connected, and no chat before the e-mail address is confirmed
    bool        emailLinkFailed_ = false;      // ... and the last link could not be sent
    std::string emailToConfirm_;       // the address ("" none yet)
    bool        bannerAsksEmail_ = false;      // what the notice says now
    bool        othersStarted_ = false;
    int         ownRetryMs_ = 0;       // the wait before the last retry (0 none yet)
    uint64_t    ownRetryTimer_ = 0;
    uint64_t    connectWaitTimer_ = 0; // ends the wait on the Connecting page
    // The Connecting page.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> connectingPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     connectingTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     connectingRelay_;   // the relay's host
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     connectingStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> connectingButtons_; // Try again, Settings
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  localNetwork_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    signIn_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     signInStatus_;
    bool hasIdentity_ = false;

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> chatView_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> sidebar_;         // the list's column
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pane_;            // the conversation's column
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    back_;            // compact: back to the list
    bool compact_ = false;              // the list and the conversation take turns
    bool compactShowsChat_ = false;     // compact: the conversation is the one shown
    SidebarPage sidebarPage_ = SidebarPage::Chats;   // compact: the list's page
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> idRow_;      // side by side: my ID, Copy, Settings
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> addRow_;     // the ID to add (New chat)
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> doors_;      // Group, Add messenger
    // Compact, over the chats: my picture (Me), "Chats", the search, New chat.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> phoneBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasProfilePicture> barPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> chatSearch_;
    bool chatSearchOpen_ = false;
    // Over the chats while ChatCube is not connected (UpdateBanner).
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> banner_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     bannerText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerRetry_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerLink_;       // these two instead: ownNotListed_
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerRecover_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerNew_;        // WithoutId
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerSend_;       // the address's link once more
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerProfile_;    // the address, to give or to correct
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    bannerDelete_;      // the ID is gone at the relay: here too
    // Compact, over Me, New chat and Messengers: the way back and the page's name.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pageHeader_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    pageBack_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     pageTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> mePage_;
    std::shared_ptr<UltraCanvas::UltraCanvasProfilePicture> mePicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     meName_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     meId_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    meMessengers_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     newChatCaption_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     newChatHint_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> chatsEmpty_;       // UpdateChatsEmpty
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> chatsEmptyLogo_; // a phone's only (side by side, the chat pane has one)
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     chatsEmptyTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     chatsEmptyText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    chatsEmptyNew_;    // a phone's Start a chat
    bool chatsFetched_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     messengerCaption_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> messengerList_;
    std::vector<std::string>                           messengerListIds_;   // its rows, in order
    std::string myName_;                                // my display name, as the profile has it
    std::map<UltraCanvas::CSSLayout::Element*, float>  signInWidths_;   // the sign-in page's, as built (FitWidths)
    // Whether these would be shown, the layout aside (ApplySidebarPage).
    bool groupFormShown_ = false;
    bool networkRowsShown_ = false;
    bool nearbyShown_ = false;
    bool publicShown_ = false;
    bool addMessengerShown_ = true;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    searchToggle_;   // compact: the conversation's search
    bool searchOpen_ = false;
    MenuSheet sheet_;                   // compact: the menu open as a sheet
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     myId_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement>    myLogo_;     // beside my ID, without a picture
    std::shared_ptr<UltraCanvas::UltraCanvasProfilePicture>  myPicture_;  // beside my ID, with one
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> contactId_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    newGroup_;       // opens and closes groupForm_
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> groupForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> groupTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> groupMembers_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     groupContactsTitle_;  // "Members"
    std::unique_ptr<PeoplePicker>                      groupContacts_;       // their boxes, scrolling
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> nearbyBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> publicBox_;     // "Public groups"
    bool showAllPublic_ = false;                                       // past the first few
    uint64_t publicTimer_ = 0;                                         // asks for the list again
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> matrixForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> matrixServer_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> matrixUser_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> matrixPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    matrixSignIn_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> telegramForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramPhone_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramApiId_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramApiHash_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     telegramHint_;     // where the code went, in the form
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramCode_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    telegramResend_;   // the code another way, when offered
    std::shared_ptr<UltraCanvas::UltraCanvasQRCode>    telegramQr_;       // the link to scan, while Telegram waits for that
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    telegramQrButton_; // asks for the QR code instead
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> telegramName_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    telegramNext_;
    std::string telegramProviderId_ = "telegram";
    std::string telegramRelayApiId_;        // from the relay; "" = the user types them
    std::string telegramRelayApiHash_;
    std::string matrixProviderId_ = "matrix";
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> mastodonForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> mastodonServer_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    mastodonSignIn_;
    std::string mastodonProviderId_ = "mastodon";
    std::string signalProviderId_ = "signal";
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> signalForm_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> signalDaemon_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    signalLink_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     signalHint_;
    std::shared_ptr<UltraCanvas::UltraCanvasQRCode>    signalQr_;
    AccountForm mattermost_{"mattermost", "Mattermost", {}, {}, {}, {}, {}, {}};
    AccountForm zulip_{"zulip", "Zulip", {}, {}, {}, {}, {}, {}};
    AccountForm xmpp_{"xmpp", "XMPP", {}, {}, {}, {}, {}, {}, true};
    AccountForm irc_{"irc", "IRC", {}, {}, {}, {}, {}, {}, false, true};
    // "Add messenger", its menu, and the account window with the form of
    // the network being added.
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    addMessenger_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      addMessengerMenu_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    accountWindow_;
    bool        accountClosed_ = true;      // accountWindow_ was closed (or never made)
    std::string accountNetwork_;            // the provider whose form the window shows ("" none)
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> accountPage_;     // the heading, the forms, the status
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     accountHeading_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     accountStatus_;
    // The connected messengers, one row each above the chat list:
    //   > Telegram                       (3 new messages)
    struct NetworkRow {
        std::string providerId;
        std::shared_ptr<UltraCanvas::UltraCanvasButton> name;    // the logo and the name: the list's switch for it
        std::shared_ptr<UltraCanvas::UltraCanvasButton> more;    // the arrow: the row's menu (none: ChatCube's own row)
        std::shared_ptr<UltraCanvas::UltraCanvasBadge>  news;    // the new messages, or that there are none
        int  unread = -1;       // new messages, in all its chats (-1: not counted yet)
        bool fresh = false;     // one of them came in the last half hour: the pill blinks
    };
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> networkRows_;
    std::vector<NetworkRow> networkRowList_;
    std::set<std::string> networkFilter_;   // the rows switched on: the list shows their chats only (none: all)
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> networkRowMenu_;
    uint64_t networkBlinkTimer_ = 0;        // the pills' blink (0: none)
    bool     networkBlinkOn_ = false;       // its lit half
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> networkMenu_;   // "Add on which network?"
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> reportMenu_;    // the reasons a network offers for a report
    std::string activeProvider_;    // the open conversation's provider
    std::shared_ptr<UltraCanvas::UltraCanvasListView>  conversationList_;
    std::shared_ptr<ConversationListModel>             conversations_;
    ChatMarks                                          marks_;             // pinned, marked unread
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      conversationMenu_;  // keeps the open menu alive

    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     headerAvatar_;   // initials on the person's colour
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> headerPhoto_; // or their picture, when there is one
    std::string headerPhotoPath_;                                       // what headerPhoto_ shows
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     title_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    headerNetwork_;  // the chat's network, left of its name
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     subtitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    voiceCall_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    videoCall_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> emptyHint_;   // the logo and the words before a conversation is open
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> messagesBox_;   // the split below
    std::shared_ptr<UltraCanvas::UltraCanvasSplitPane> messagesSplit_; // the list's pane, and under it a video's while one plays
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> listPane_;      // the list, and the Down button over it
    std::shared_ptr<MessageListView>                   messageList_;
    // Over the messages' bottom right corner while the chat is scrolled up:
    //                                               (v)    back to the newest
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    jumpDown_;
    bool        followEnd_ = true;     // the reader is at the newest message: new ones scroll in
    // JumpToMessage: the message to go to once the chat's messages are here,
    // the number of the look through the history (an older one's pages are
    // dropped), whether older history than the newest page is shown, when a
    // quote was last clicked (the second click of a double click lands on
    // whatever is there by then), and the message kept in sight.
    std::string jumpId_;
    int         jumpSerial_ = 0;
    int         lookSerial_ = 0;       // of the look the status line speaks of
    bool        olderShown_ = false;
    // Earlier messages (LoadEarlierMessages): the list - by searchSerial_ -
    // a page is on its way for, the one that has nothing earlier to be had,
    // and how many answers in a row brought nothing.
    int         earlierLoading_ = -1;
    int         earlierEnd_ = -1;
    int         earlierEmpty_ = 0;
    bool        refreshAtEnd_ = false; // RefreshMessages: the newest page is to be shown once the reader is at the end
    std::set<std::string> quotedGone_;    // FindQuoted: not in the history, or too far back
    // A click on a quote or a reaction: a second one soon after is no double
    // click on the message, whose rows may have moved.
    std::chrono::steady_clock::time_point partClicked_{};
    mutable std::map<std::string, bool> reacts_;    // CanReact: a network's answer, asked once
    int         reactSerial_ = 0;                   // the picker asked for last
    std::string revealId_;             // its client id; "" none
    int         revealOffset_ = 0;     // where the list was scrolled for it
    std::chrono::steady_clock::time_point revealUntil_{};
    int         unseenBelow_ = 0;      // messages come while scrolled up, not yet seen
    uint64_t    blinkTimer_ = 0;       // the Down button's blink (0: none)
    bool        blinkOn_ = false;      // its blink's lit half
    std::shared_ptr<MessageListModel>                  messages_;
    std::shared_ptr<MessageBubbleDelegate>             bubbles_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>  input_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    attach_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    screenshot_;    // hidden where the screen is not captured
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    plus_;          // the menu of the features behind it
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    emoji_;         // smileys & stickers ...
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    emojiSets_;     // ... and the arrow listing the sets
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    location_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      featureMenu_;
    EmojiPicker                                        emojiPicker_;
    std::unique_ptr<ChatCubeLocationWindow>            locationWindow_;   // made when first opened
    int                                                mapTilesListener_ = 0;   // map cards redrawn as tiles come
    // A screenshot in flight: the wait for the window to leave the screen,
    // the frozen screen, and the picker over it
    uint64_t screenshotTimer_ = 0;
    bool     screenshotRunning_ = false;
    bool     screenPickForShare_ = false;     // the area picked is for the call
    UltraCanvas::DesktopScreenImage screenShot_;
    std::unique_ptr<UltraCanvas::UltraCanvasScreenAreaPicker> screenPicker_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    send_;
    // What goes with the next message, in the strip above the field.
    bool pictureAsking_ = false;        // the pictures are being measured, or the question is open
    bool pictureAnswered_ = false;      // answered, for the send that follows
    bool cloudAsking_ = false;          // the storage is being asked how it stands
    bool cloudAsked_ = false;           // it was, for the send that follows
    bool pictureOriginal_ = false;      // ... with "Send original"
    struct StagedAttachment {
        std::string path;
        bool ownFile = false;                                       // deleted when dropped
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> tile;    // its picture or name, and the x
    };
    // Reply and edit: the bar over the field.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> composerBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> composerBarPicture_;   // of the message replied to
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     composerBarTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     composerBarText_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> composerRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> inputRow_;       // the field with all its bars
    // A request's: in place of the field.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> requestBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     requestTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     requestText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    requestDelete_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    requestBlock_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    requestReport_;
    UltraIMMessage replyTo_;            // replying when its messageId is set
    UltraIMMessage editing_;            // editing when its clientMessageId is set
    // Search.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> searchRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> searchInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     searchInfo_;
    std::string searchText_;            // what the list shows the matches of ("" all)
    UltraIMSearchKind searchKind_ = UltraIMSearchKind::AnyKind;
    UltraIMSearchKind shownKind_ = UltraIMSearchKind::AnyKind;   // what the list shows now
    // The kinds of the search (All, pictures, ...), in the search row
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> filterControl_;
    std::vector<UltraIMSearchKind> filterKinds_;   // the control's segments, in order
    uint64_t    searchTimer_ = 0;
    int         searchSerial_ = 0;      // the answer of an older search is dropped
    bool        settingSearch_ = false; // the field set by hand, not typed
    // Recordings.
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    recordVoice_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    recordVideo_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> recordBar_;
    // A phone's Select text: Copy, Select all, Done - in the field's place.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> selectBar_;
    // Choosing messages: x, the count, and Forward or Copy - in the field's place.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> forwardBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     forwardCount_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    forwardGo_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    copyGo_;
    Choosing              choosing_ = Choosing::Off;   // StartChoosing: what the messages are chosen for
    std::set<std::string> forwardChosen_;               // the client ids ticked
    std::unique_ptr<ChatCubeForwardWindow> forwardWindow_;
    // The press on a message's words, until its release (PressMessageText).
    struct TextPress {
        bool active = false;
        std::string clientId;
        int anchor = -1;               // the byte it landed on
        UltraCanvas::Point2Di at;      // where, in the row
        std::string link;              // the link it landed on, until it moved
        bool dragged = false;
        bool selects = true;           // a drag selects: a mouse's, or a finger's in Select text
        bool failed = false;           // our message that was not sent: a click says why
    };
    TextPress textPress_;
    std::string selectedTextId_;       // SetMessageSelection: whose words
    int selectedTextBegin_ = 0;
    int selectedTextEnd_ = 0;
    bool selectTextMode_ = false;      // StartSelectText
    bool pressByFinger_ = false;       // the last press on a message: a finger's (SelectMessageWord)
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     recordText_;
    std::shared_ptr<UltraCanvas::UltraCanvasAudioRecorder> voiceRecorder_;
    uint64_t    recordTimer_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> videoNotePanel_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoRecorderElement> videoRecorder_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     videoNoteText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    videoNoteSend_;
    std::string videoNotePath_;
    int64_t     videoNoteStartedMs_ = 0;
    double      videoNoteSeconds_ = 0;
    bool        videoNoteReady_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasAudioPlayer> voicePlayer_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> videoPlayerPanel_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoPlayerElement> videoPlayer_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     videoPlayerTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> videoOverlay_;   // holds the player while it has the whole screen
    bool        windowWasFull_ = false;     // the window was full screen before the video was
    std::string videoKeepId_;               // the message played: still in sight once the player took its room
    // Everything sent goes through one thread of its own, in order: reading
    // a big file, making a video's preview picture and handing the file to
    // the network never hold up the window. alive_ turns false when the
    // window goes, so nothing comes back to it after.
    class SendQueue {
    public:
        SendQueue();
        ~SendQueue();               // what is queued still goes, then the thread ends
        void Post(std::function<void()> job);
    private:
        void Run();
        std::mutex mutex_;
        std::condition_variable wake_;
        std::deque<std::function<void()>> jobs_;
        bool stop_ = false;
        std::thread thread_;
    };
    std::shared_ptr<bool>      alive_ = std::make_shared<bool>(true);
    std::unique_ptr<SendQueue> sendQueue_ = std::make_unique<SendQueue>();
    std::unique_ptr<SendQueue> previewQueue_ = std::make_unique<SendQueue>();   // previews of videos received
    std::unique_ptr<Translation> translation_;      // null in a build without the translator
    std::string                translatedInto_;     // the language what is shown was translated into
    std::set<std::string>      previewAsked_;
    std::map<std::string, UltraIMAttachment> previewsMade_;   // client id -> what was learned of its video
    struct VideoFetch {
        std::string    provider;
        UltraIMMessage message;
    };
    std::deque<VideoFetch>      videoFetchWaiting_;   // videos to fetch for their picture, the latest last
    std::set<std::string>       videoFetchAsked_;     // "<provider>/<client id>" fetched or on its way
    int                         videoFetchesRunning_ = 0;
    std::map<std::string, bool> videoClipFiles_;      // preview file -> whether it is a clip
    std::string playingVoice_;          // the client id of the voice message playing
    std::string pausedVoice_;           // the one paused in voicePlayer_, to go on with
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> attachmentStrip_;
    std::vector<StagedAttachment>                      staged_;
    // A chat's composer while another is open (StashDraft).
    struct Draft {
        std::string text;
        UltraIMMessage replyTo;
        std::vector<StagedAttachment> staged;   // their tiles out of the strip (none yet: read from disk)
    };
    std::map<std::string, Draft>                       drafts_;         // by conversation id
    std::string textBeforeEdit_;        // the field's words an edit took the place of
    bool settingComposerText_ = false;  // SetComposerText at work
    int                                                stagedCount_ = 0;   // ids for the tiles
    UltraCanvas::UltraCanvasMediaViewerWindow          viewer_;         // a picture or a video, full size
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      messageMenu_;    // a message's right-click menu
    std::unique_ptr<ChatCubeProfileWindow>             profileWindow_;  // Edit profile
    std::unique_ptr<ChatCubeGroupWindow>               groupWindow_;    // a group's editor
    std::unique_ptr<ChatCubeAddMembersWindow>          addMembersWindow_;
    std::unique_ptr<ChatCubeUserWindow>                userWindow_;     // who a chat is with
    std::unique_ptr<ChatCubeMessageWindow>             messageWindow_;  // a message whole
    std::unique_ptr<ChatCubeLegalWindow>               legalWindow_;    // the terms, the privacy declaration
    std::unique_ptr<ChatCubeReportWindow>              reportWindow_;   // a report to the relay's operator
    std::unique_ptr<MessageAlerts>                     alerts_;          // the notifications
    std::unique_ptr<Sounds>                            sounds_;          // the ring, the chime and the rest
    std::string                                        callNotice_;      // the call's notification, "" none shown
    std::set<std::string>                              alerted_;         // messages told of already
    int                                                unreadShown_ = -1; // the count in the title and on the button
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     status_;
    std::string actionStatus_;
    std::map<std::string, std::string> providerStatus_;   // provider id -> its state

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> callBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     callText_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> callWarning_;     // under it: nobody hears us, or we do not
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     callWarningText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    callAccept_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    callMute_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    callCamera_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    callShare_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      shareMenu_;
    std::unique_ptr<ChatCubeScreenShare>               screenShare_;
    bool             sharingScreen_ = false;    // ours goes out
    bool             remoteScreen_ = false;     // the other side's comes in
    bool             remotePictures_ = false;   // the other side sends pictures (camera or screen)
    bool             callFullWindow_ = false;   // its picture across the window (SetCallFullWindow)
    bool             callNoMicrophone_ = false; // the call's devices that would not open
    bool             callNoSpeaker_ = false;
    bool             callMicrophoneSilent_ = false; // ... and those that opened and were unplugged since
    bool             callSpeakerSilent_ = false;
    std::string      callDeviceNote_;           // what the last change of the devices could not open (DeviceMoveNote)
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> videoPanel_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> chatBody_;     // under the call's pictures
    std::shared_ptr<UltraCanvas::UltraCanvasVideoTile> remoteVideo_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoTile> selfVideo_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    callEnd_;
    // The bar's buttons, what each says now and its width with it (FitCallBar).
    struct CallButton {
        std::shared_ptr<UltraCanvas::UltraCanvasButton> button;
        std::string words;
        int width = 0;
    };
    std::vector<CallButton> callWords_;
    bool callMuteIcon_ = false;         // what the two icons show now: muted ...
    bool callCameraIcon_ = true;        // ... and the camera on
    int  layoutWidth_ = 0;              // the window's width, as UpdateLayoutMode was told last
    std::string      callId_;               // empty: no call
    std::string      callContact_;
    bool             callIncoming_ = false;
    bool             callMuted_ = false;
    bool             callVideo_ = false;
    bool             cameraOn_ = false;
    UltraIMCallState callState_ = UltraIMCallState::Ended;
    int64_t          callActiveSinceMs_ = 0;
    uint64_t         callTimer_ = 0;        // the duration ticker (0: none)

    std::string activeConversation_;
    // Who is typing where: conversation id -> contact id -> shown until (ms).
    std::map<std::string, std::map<std::string, int64_t>> typing_;
    int64_t     lastTypingSentMs_ = 0;
    bool        relayoutPending_ = false;
    bool        fillingList_ = false;
};

} // namespace ChatCube
