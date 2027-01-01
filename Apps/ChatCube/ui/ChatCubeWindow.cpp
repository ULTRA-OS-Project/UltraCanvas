// Apps/ChatCube/ui/ChatCubeWindow.cpp
// The ChatCube window: sign-in page, conversations, messages
// Version: 0.3.89 - the corners are the theme's
// Version: 0.3.88 - a device that asks this one for the earlier chats later than at linking: the owner is asked
//                   here first (ShowHistoryAsks, AskAboutHistory), and the device that asked says that it waits
// Version: 0.3.87 - an ID whose e-mail address is not confirmed cannot chat yet: said over the chats, with Send again
//                   and Edit profile (UpdateBanner, WhyNoChat); the notice about an ID that is not here comes first
// Version: 0.3.86 - a recovery by phone number, which takes about a day, goes on with its window closed: the notice above
//                   the chats says when the ID arrives, and Cancel the recovery is a button of its own
// Version: 0.3.85 - recovering the ID and linking this device in a window of their own beside the chats, with Cancel
//                   at every step (OpenIdWindow, LeaveSignInForm); a device without an ID shows the other
//                   messengers' chats (ShowChatsWithoutId); the call bar's buttons as icons where their words do
//                   not fit, Hang up last (FitCallBar)
// Version: 0.3.84 - an ID back by the link texted to its phone number: the recovery form takes the number, says
//                   when the ID is handed over and asks again after a restart (ResumeRecovery); every device of
//                   the ID asks its owner whether to stop such a recovery (OnProfileChanged)
// Version: 0.3.83 - Translate is in a message's menu before it is turned on: it opens Settings > Handling >
//                   Translation then
// Version: 0.3.82 - the message field's scrollbar is the theme's
// Version: 0.3.81 - a new ID in four steps: the terms of service and the house rules, each one ticked, between the
//                   name and the rest (ChatCubeTermsPage); an ID that is here already is asked once the terms are
//                   in force (AskForTerms). Report on ChatCube's own network goes to the relay's operator, from a
//                   chat, a message, a request or a public group (ReportToRelay). An ID deleted at the relay says
//                   so over the chats, with the way to delete it here
// Version: 0.3.80 - a headset unplugged during a call is said at once: a strip under the call bar tells that nobody
//                   hears us, or that we hear nothing, and its button looks for the devices again
//                   (WatchCallDevices); what would not open at the start of a call is said there too
// Version: 0.3.79 - the + menu and a message's menu take the registered extensions' entries (ChatCubeExtension.h),
//                  of which ChatCube has none
// Version: 0.3.78 - devices changed during a call: a microphone, speaker or camera that will not open is said in
//                   the status line and in Settings, with what the call uses instead, and the call bar's "No
//                   microphone" comes and goes with it; a device whose id changed is found by its name
// Version: 0.3.77 - an open chat that gets earlier messages (a history copy, what a device missed) keeps the
//                  reader's place: its newest page is put in the place of what is shown, not opened anew
//                  (RefreshMessages)
// Version: 0.3.76 - sounds: someone calling rings and the caller hears the calling tone until the call is
//                   answered or over, a call that ended and a message sent are heard too (ChatCubeSounds,
//                   each event's sound chosen in Settings); someone calling brings the window to the front
//                   and shows a notification with Accept and Decline while ChatCube is not in front
//                   (AnnounceCall), a missed call leaves one; the microphone, speaker and camera chosen in
//                   Settings are the calls' (ApplyCallSettings)
// Version: 0.3.75 - Up in the empty message field edits our last message; a message can be changed while it is
//                   still being sent, a picture's or a video's caption as well (CanEdit asks UltraIM, SendText and
//                   SendAttachment announce the message); a change the network refused is taken back and told
// Version: 0.3.74 - a device that holds the ID and is not among its devices says so over the chats, with "Link this
//                   device" and "Recover my ChatCube ID" there: the sign-in page's two ways, which only a
//                   computer without an ID reached (BringIdHere); such a device recovers its ID also with
//                   recovery off (UltraIMRecoveryChallenge::linkSent)
// Version: 0.3.73 - "What do you share?" shows each screen as the monitor or the laptop it is, with its name
//                   and its size
// Version: 0.3.72 - the status line says when the e-mail with the address's link, or the SMS with the phone
//                   number's code, could not be sent, which the sign-in asks the relay for (OnProfileChanged)
// Version: 0.3.71 - a file larger than the relay takes goes through the owner's ULTRA OS Cloud; when it cannot, a
//                   question says why and leads to the settings page or the store
// Version: 0.3.70 - a device that was linked asks "Copy your chats to this device?" - everything, the last 30
//                   days, or not now - and says where the copying stands; a chat that is open shows the earlier
//                   messages it got; a picture of an earlier message is fetched on a click, and a file that
//                   cannot be fetched says where it is (FetchFailure)
// Version: 0.3.69 - ChatCube's own network that cannot connect keeps nobody from the others: they start as soon as
//                   the ID is open, the chats show after a few seconds at the latest, and a notice over them
//                   says why ChatCube is not connected while it is tried again (OnOwnFailed, ScheduleOwnRetry)
// Version: 0.3.68 - Translate in a message's menu, once Settings > Handling > Translation says so: on this
//                   device, the translation under the words; a language is downloaded only after asking
// Version: 0.3.67 - earlier messages come when the reader scrolls up to the oldest ones shown, a page at a time
//                   (LoadEarlierMessages), where a chat showed its newest 200 and no more
// Version: 0.3.66 - no "Edit in UltraPaint" in the macOS App Sandbox (RunsInMacAppSandbox): a program from
//                   the Mac App Store starts no other program
// Version: 0.3.65 - a device that is being linked may choose "Also find people on this network" as well: a
//                   linked device takes part on the local network now
// Version: 0.3.64 - Add members: a window with the people of the chat list on the group's network who are not in
//                   it, to tick, and the field for anyone else - over the group's editor when it asked
// Version: 0.3.63 - Copy on a message chooses messages the way Forward does - a box beside each, more ticked by
//                   a click - and the bar in the field's place has Copy, which puts the words of them all on
//                   the clipboard: several each with its time and who wrote it. Where Settings > Handling >
//                   Copy messages says so; otherwise it copies the one message at once
// Version: 0.3.62 - a device taken out and the spare key: the hooks of Settings > Networks > Devices; the ID
//                   gone from this device - removed, replaced as the main device, signed out - back to the
//                   first page (OnAccountGone)
// Version: 0.3.61 - "Link this device to my ChatCube ID" on the sign-in card: its name, the pairing code and
//                   its QR code, the number both devices show; every device says when one is linked
// Version: 0.3.60 - "verified" over the chat with someone whose security code was compared
// Version: 0.3.59 - a call answered or declined on another of our ChatCubes said so, not missed
// Version: 0.3.58 - a video call that goes on as a voice call (the other ChatCube, or this one, cannot show
//                   video) shown as one; a microphone or speaker that would not open said in the call bar;
//                   "No camera" found in the provider's English words in every language
// Version: 0.3.57 - a double-click on the other side's picture shows it across the whole window (Escape, or
//                   a double-click, brings the chat back); a window shared is followed when it moves
// Version: 0.3.56 - sharing the screen in a call: Share screen in the call bar - a whole monitor, or a
//                   window or an area through the screenshot's picker - sent about ten times a second
//                   (ChatCubeScreenShare); the other side's screen shown large, in a voice call too
// Version: 0.3.55 - words written in Markdown shown formatted in their bubble; one too tall for it cut, with
//                   "Show the whole message" under it, which opens it in a window of its own; the message menu's
//                   Show the whole message and Save as Markdown
// Version: 0.3.54 - a picture: Copy (the hover bar's, and Copy picture in its menu) puts the picture on the
//                   clipboard; Edit in UltraPaint opens a copy of it there
// Version: 0.3.53 - a new message's chime and notification come in the loop's next turn, after the window was
//                   drawn with the message in it (before, the chime could ring a second before it showed)
// Version: 0.3.52 - Report (the chat's menu, a message's menu): to the network's moderators, the reason from the
//                   network's own list, the words it asks for
// Version: 0.3.51 - a group's Block (the member menu, the group editor) on Telegram too, where it is a ban
//                   (BlocksMembers)
// Version: 0.3.50 - chat requests: Accept, Delete and Block in place of the field (BuildRequestBar); Block in a
//                   chat's menu; the people blocked for Settings > Messages > Blocked people
// Version: 0.3.49 - the account window opens over the main window, centred on it and on its monitor
//                   (its parent), not at a place worked out by hand
// Version: 0.3.48 - a click on the picture or the name over the chat shows who it is with
//                   (OpenConversationInfo): the group editor, or ChatCubeUserWindow for a person
// Version: 0.3.47 - Select text in the menu a finger opens in the wide layout too (an iPad, a tablet),
//                   not only a phone's
// Version: 0.3.46 - a video played in the chat is large (a split pane, its share dragged and kept) and goes full
//                   screen; the message played, or the newest one, stays in sight as the room changes
// Version: 0.3.45 - reactions given: a click on a reaction under a message gives the same one or takes ours
//                   back, React on the hover bar and in the message menu lists what it can be given
// Version: 0.3.44 - a click on a reply's quote goes to the message it answers, lit for a moment
//                   (JumpToMessage; older history fetched for one not loaded: LookForMessage), one on
//                   the picture in it opens that picture, video or file; the message menu's "Go to the
//                   replied message"; the picture in the bar over the field; every context menu with
//                   icons (MenuIconPath), red for what deletes, blocks or leaves
// Version: 0.3.43 - Telegram's mark on its chats (the list, the header) is its logo in its colours
//                   (media/icons/chatcube/telegram-logo.png), as ChatCube's own is
// Version: 0.3.42 - video previews: a video without a preview picture fetched in the background for
//                   one as Handling > Video previews allows (FetchVideoForPreview, two at a time, the
//                   open chat's only); a preview picture that is a clip itself (Telegram's MPEG-4
//                   ones) made a picture of (IsVideoClip); turning the setting up asks for the open
//                   chat's videos again
// Version: 0.3.41 - forwarding messages: Forward in the message menu and the hover bar chooses messages
//                   (StartForwarding, the bar in the field's place), ChatCubeForwardWindow asks where
//                   to, ForwardMessages sends them (files fetched first) and the words typed after
// Version: 0.3.40 - the unread count published as a desktop notice too ("ChatCube",
//                   UltraCanvasDesktopShell::PublishNotice) for UltraDesktop, taken back on closing
// Version: 0.3.39 - a click on a message that was not sent shows its report after the double-click time
//                   (ShowSendFailureSoon), so a double-click there selects a word and opens no report;
//                   cc-message-word, cc-select-bar and the selected words logged for the emulator test
// Version: 0.3.38 - a double-click on someone else's words selects the word under it (a finger's double
//                   tap starts Select text with it); our own still open the editor. The emulator test's
//                   cc-message-link place and "ChatCube: link opened" line
// Version: 0.3.37 - a link in a message opens in the browser (a click, a tap); a drag across a message's
//                   words selects part of them, Ctrl+C or Copy copies that part; a phone's Select text
// Version: 0.3.36 - the Chats page's empty-state hint: "No chats yet" and what to do (a phone's Start a
//                   chat), or "No chats match" when the search or the messengers chosen hide them all
// Version: 0.3.35 - LogTestPlaces says whether a tooltip is up (the emulator test: a tap leaves none)
// Version: 0.3.34 - a new ID in two steps: the name and Next first, then the e-mail and phone, the
//                   network box and how this device signs in, with Create my ChatCube ID and Back
// Version: 0.3.33 - the drafts kept on disk with the chats (encrypted, not with a password or a code) and
//                   back after a restart; the Add messenger menu opens at once (it read every network's
//                   kept sign-in first); a messenger row's count says the new messages alone;
//                   Android: with the debug log on, where the controls the emulator test taps are
// Version: 0.3.32 - a chat keeps what its composer held (the words, a reply, the files waiting) while
//                   another is open, its row saying "Draft:"; an edit gives the words back when it
//                   ends; the chat's network beside its name, and on each row of a mixed list
// Version: 0.3.31 - the sign-in page fits a phone's width, and says "this device" on a phone or tablet
// Version: 0.3.30 - the phone layout: the compact list's pages (Chats with a bar, the banner and a
//                   search of the chats; Me; New chat; Messengers), the conversation's search behind
//                   the header's magnifier, the composer's microphone turning into Send and the rest
//                   behind the +, every menu a sheet from the bottom edge (MenuSheet)
// Version: 0.3.29 - Handling > Transfer images: a picture is sent as an optimized copy (a JPEG of at most
//                   2560 pixels a side, when that is smaller), after asking with both sizes shown, or
//                   as the original file - OptimizePicture, AskPictureTransfer, UltraIMSendOptions::picture
// Version: 0.3.28 - Edit profile is told when ChatCube's own connection comes or goes (ConnectionChanged)
// Version: 0.3.27 - a sender's picture beside a group message follows the chat list (senderPicture): the
//                   messages of someone who changed their picture showed their initials until the
//                   chat was opened again
// Version: 0.3.26 - a click on a messenger's count of new messages (the pill in its row) switches to
//                   its chats, as a click on its name does
// Version: 0.3.25 - the new group's members ticked from the people in the chat list, one network at a
//                   time; the ID field stays for anyone else
// Version: 0.3.24 - the new group's form has Cancel, closes on Escape, and the Group button reads
//                   "Chats" (an arrow back) while it is open: the form looked like a place there was
//                   no way back from
// Version: 0.3.23 - Mute / Unmute in the chat list's menu: a muted chat announces nothing and is not
//                   counted on the taskbar; during a call nothing is announced, the count goes on
// Version: 0.3.22 - a new message from someone else, while ChatCube is not in front or in another
//                   chat: a chime, a notification on the desktop (a click opens the chat; opening it
//                   takes the notification away), the taskbar button flashing; the number of new
//                   messages on the taskbar button and in the title
// Version: 0.3.21 - Pause on a sound's bubble holds it where it is, and Play goes on from there (it
//                   started again from the beginning)
// Version: 0.3.20 - the hover action bar has Download on a message with a file: Save as, fetching
//                   the file first when it is not here yet
// Version: 0.3.19 - my profile picture beside my ID in place of the logo (the logo while there is
//                   none); a click on either opens Edit profile
// Version: 0.3.18 - a message that was not sent says why: the network's words in the status line and
//                   its tooltip, and on a click on its bubble (or "Why was it not sent?" in its menu) a
//                   report of what, where, when and why, to read or copy
// Version: 0.3.17 - the kept chats are saved to disk, encrypted, and read again at the start, so chats
//                   open at once after a restart; none on disk with a password or code sign-in, and a
//                   messenger's go when it is signed out of
// Version: 0.3.16 - switching chats is instant: the messages of the chats opened lately and of the
//                   newest few of the list are kept and shown at once, a chat not kept shows its
//                   newest 40 before the rest; the history fetched behind them replaces them
// Version: 0.3.15 - the hover action bar over a message: Reply, Edit, Copy and Delete as icons over the
//                   bubble's top right corner (OnMessageAction; Delete asks for me or for everyone
//                   when both can be done)
// Version: 0.3.14 - the screenshot's selection shows the magnification glass as Settings > Display says
// Version: 0.3.13 - a chat scrolled up is not pulled down by a message received or sent; a round
//                   Down button over the messages' bottom right corner goes back to the newest, and
//                   blinks while messages came below (FollowNewMessage, OnMessagesScrolled, UpdateJumpDown);
//                   those stay unread until scrolled down to (SeeMessagesBelow)
// Version: 0.3.12 - the search and the kinds in one row: the kinds a segmented control (All, then
//                   pictures, videos, audio, files and links as icons with tooltips), the field narrower
// Version: 0.3.11 - the feature icons (ApplyFeatureIcons): the + menu, smileys & stickers with
//                   the list of sets, a location from OpenStreetMap, each placed by
//                   Settings > Display > Feature icons
// Version: 0.3.10 - the screenshot button beside the paperclip: an area of the screen into the
//                   composer (UltraCanvasScreenAreaPicker); hidden where the screen is not captured
// Version: 0.3.9 - the composer's text one row high, growing with its text to four rows, then scrolling
// Version: 0.3.8 - the compact layout (a phone, a narrow window): the list and the conversation take
//                  turns, a back arrow and Android's back key return to the list; network buttons only
//                  for the networks this build reaches; the microphone and camera asked for on Android
// Version: 0.3.7 - who is typing: per conversation, in the list's row and the header, named in a group
// Version: 0.3.6 - a network's module loaded on demand, from its button; names of networks not loaded
// Version: 0.3.5 - a Mastodon account (the server, then its sign-in page in the browser); the network
//                  buttons in two rows; @user@server and https://server/@user go to Mastodon
// Version: 0.3.4 - sending in the background, a file's progress in its bubble, a video's preview picture
//                  and length at once, songs played in their bubble, videos played in the chat, filter
//                  chips over the chat (pictures, videos, audio, files, links)
// Version: 0.3.3 - Reply and Edit in a message's menu (Edit also by a double click), a bar over the
//                  field for either; the search field over the chat; voice messages recorded with the
//                  microphone and played in their bubble; video messages recorded over the field
// Version: 0.3.2 - files dropped on the window: on a chat in the list (it opens) or on the open chat,
//                  into the strip; the paperclip's dialog shows every file, not only pictures
// Version: 0.3.1 - a group's whole member count (MemberCount) in its menu and under its name: a Telegram
//                  supergroup lists only its most active members
// Version: 0.3.0 - the chat list's menu (a right-click): read / unread, pinned, calls, the ID, a group's
//                  members, adding, renaming and leaving; a chat deleted; "1 member" in the singular
// Version: 0.2.9 - the relay from the settings (Networks > Relay) instead of a field on the sign-in
//                  page; a Connecting page while ChatCube Direct signs in, with Try again on a failure
// Version: 0.2.8 - a message's right-click menu: its file opened or saved, the message deleted for oneself or
//                  for everyone, as its messenger allows
// Version: 0.2.7 - recovery by the link e-mailed to the ID's address: the window waits for it and signs in
// Version: 0.2.6 - Tr("Recover my ChatCube ID"): the codes sent to the e-mail and phone bring an ID back
// Version: 0.2.5 - an e-mail address and a phone number for a new ID, a password and/or an
//                  UltraAuthenticator code to sign in; the Edit profile window
// Version: 0.2.4 - the Settings window (the gear beside the copy button): the send key, typing either
//                  way, the nearby list, 12-hour times and other date orders, signing out of a network
// Version: 0.2.3 - a picture or a file waits in a strip above the field, with a x to drop it, and
//                  goes with Enter or the send button; Ctrl+V pastes a picture or a file into it
// Version: 0.2.2 - pictures: avatars from the person's photo, photos and videos in the bubbles and a
//                  viewer for them, a paperclip that sends a picture, a video or a file
// Version: 0.2.1 - Telegram signs in by a QR code too, scanned from the phone's Telegram app
// Version: 0.2.0 - the look from ChatCubeTheme: a card on the sign-in page, avatars, icon buttons,
//                  a rounded composer, soft selection, a light and a dark theme (--dark)
// Version: 0.1.3 - the Telegram form says where the code went and asks for it another way
// Version: 0.1.2 - the status line shows every network's state, one entry each, beside the last action
// Version: 0.1.1 - the Telegram application's keys from the relay; TDLib's connection on the status line
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeWindow.h"
#include "ChatCubeExtension.h"
#include "ChatCubeControls.h"
#include "ChatCubeFit.h"
#include "ChatCubeGroupWindow.h"
#include "ChatCubeKeptChats.h"
#include "ChatCubeProfileWindow.h"
#include "ChatCubeTheme.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasAudioRecorder.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasVideoFileInfo.h"
#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasVideoRecorderElement.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasProfilePicture.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListSelection.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMapView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasScreenPicture.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasVideoTile.h"
#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "Plugins/QRCode/UltraCanvasQRCode.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>
#include <vector>

#if defined(__ANDROID__)
#include "UltraCanvasAndroidPermissions.h"   // OS/Android, on the Android include path (CMakeLists.txt)
#include "UltraCanvasTooltipManager.h"       // LogTestPlaces: whether a tooltip is up
#endif

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int   kSidebarWidth = 320;
// ChatCube's own network not connected: how long the Connecting page is
// shown before the chats are, and how soon it is tried again - twice as late
// each time, up to the last.
constexpr int   kConnectWaitMs = 5000;
constexpr int   kOwnRetryFirstMs = 15 * 1000;
constexpr int   kOwnRetryLastMs = 5 * 60 * 1000;
// The name ChatCube's unread count is published under for the desktop
// (UltraCanvasDesktopShell::PublishNotice); UltraDesktop reads it by this name.
const char* const kDesktopNoticeName = "ChatCube";
// Narrower than this (logical pixels), the window is compact: the list and
// the open conversation take turns instead of standing side by side. A
// phone held upright is 360 to 430; the side-by-side window needs the
// sidebar and a conversation of about as much again.
constexpr int   kCompactWidth = 640;
// A phone or a tablet: the sign-in page says "this device", not "this computer".
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
constexpr bool  kMobileDevice = true;
#else
constexpr bool  kMobileDevice = false;
#endif
constexpr int   kSignInMargin = 12;     // the sign-in card off a phone's edges
constexpr int   kIdWindowMargin = 16;   // and in a window of its own (OpenIdWindow)
constexpr float kCallNameWidth = 170.0f; // the call bar's words keep this much before a button gives up its text
constexpr int   kHeaderNetwork = 18;    // the chat's network's icon, before its name
constexpr int   kListRow = 64;          // a chat's row in the list side by side ...
constexpr int   kPhoneListRow = 72;     // ... and in the compact list, a finger's
constexpr int   kPhoneButton = 40;      // the compact bars' round buttons
constexpr int   kBarPicture = 34;       // my picture in the compact bar
constexpr int   kMePicture = 88;        // and on the Me page
constexpr int   kInputHeight = 28;     // the composer's text before its first fit: one row
constexpr int   kInputMaxRows = 4;     // the composer grows to this many rows, then scrolls
constexpr int   kTileSide = 64;         // a staged picture's tile in the composer
constexpr int   kReplyPicture = 32;     // the picture replied to, in the bar over the field
constexpr int   kFileTileWidth = 180;   // a staged file's tile: its name and size
constexpr int   kTileClose = 20;        // the x on a tile
constexpr size_t  kMenuMembers = 40;     // members listed in a group's menu before "and N more"
constexpr int64_t kTypingShownMs = 5000;
constexpr int64_t kTypingResendMs = 3000;
constexpr unsigned kScreenshotSettleMs = 350;
constexpr float kVideoPanelHeight = 330.0f;      // a call's pictures; a shared screen gets more   // the hidden window has left the screen by then
constexpr int   kJumpDownInset = 16;          // the Down button off the messages' bottom right corner
constexpr int   kVideoPaneMin = 190;          // a video in the chat: its title, a picture and the controls
constexpr int   kVideoChatMin = 90;           // and what the messages over it keep
constexpr unsigned kJumpDownBlinkMs = 600;    // each half of its blink
// Longer than any platform's double-click time: 250 ms on Linux, 300 ms on
// Android, about 500 ms by default on Windows and macOS.
constexpr unsigned kDoubleClickWaitMs = 500;
// The account window: a network's sign-in form, its fields this wide (the
// window with its padding still fits a phone held upright).
constexpr int   kAccountFormWidth = 304;
constexpr int   kAccountPadding = 18;
constexpr int   kAccountWindowWidth = kAccountFormWidth + 2 * kAccountPadding;
constexpr int   kAccountQrSide = 240;         // a QR code to scan, Telegram's and Signal's
// A connected messenger's row: its new messages blink while one of them is
// younger than this.
constexpr int64_t  kFreshMessageMs = 30 * 60 * 1000;
constexpr unsigned kNetworkBlinkMs = 600;     // each half of that blink
constexpr int kNetworkArrow = 24;             // the arrow at the end of a messenger's row: its menu

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

// The composer's text: one row high while the message is one line, growing
// with every row the words wrap or break into up to kInputMaxRows, and
// scrolling past that with the text area's own scrollbar. It fits itself
// when its text changes and when the layout gives it a new width (a wider
// window wraps fewer rows).
class ComposerTextArea : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;

    void FitToText() {
        if (GetWidth() <= 0.0f) return;
        auto ctx = GetRenderContext();
        if (!ctx) return;
        const TextAreaStyle& st = GetStyle();
        ctx->PushState();
        ctx->SetFontStyle(st.fontStyle);
        ctx->SetFontWeight(FontWeight::Normal);
        const float row = std::max(1.0f, std::floor(static_cast<float>(ctx->GetTextLineHeight("M")) * st.lineHeight));
        ctx->PopState();
        const float content = MeasureContentHeight();
        const float text = std::clamp(content, row, row * static_cast<float>(kInputMaxRows));
        // textPadding above and below, and a pixel of slack so the last row
        // clears the padding (GetTextLineHeight rounds down).
        const float height = std::ceil(text + st.textPadding * 2.0f + 2.0f);
        fittedWidth_ = GetWidth();
        if (std::abs(height - GetHeight()) < 0.5f) return;
        SetElementSize(size.width, CSSLayout::Dimension::Px(height));
    }

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasTextArea::Arrange(finalRect, ctx);
        if (std::abs(GetWidth() - fittedWidth_) >= 0.5f) FitToText();
    }

private:
    float fittedWidth_ = -1.0f;
};

// What a file is sent as, by its extension: a photo, a video, or a file
// (a GIF goes as a file: Telegram makes it an animation, where a photo
// would lose its movement).
UltraIMMessageType AttachmentKind(const std::string& path) {
    std::string ext = PathToUtf8(PathFromUtf8(path).extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* const images[] = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".heic", ".heif",
                                         ".tif", ".tiff", ".jxl", ".avif"};
    static const char* const videos[] = {".mp4", ".m4v", ".mov", ".mkv", ".webm", ".avi", ".mpg", ".mpeg", ".3gp"};
    for (const char* e : images) {
        if (ext == e) return UltraIMMessageType::Image;
    }
    for (const char* e : videos) {
        if (ext == e) return UltraIMMessageType::Video;
    }
    return UltraIMMessageType::File;
}

// Whether a file shows as a picture: a photo, or a drawing (SVG), which
// goes as a file - Telegram and Matrix take no SVG as a photo - but is
// shown as its picture, in the strip as in the bubble.
bool IsPictureFile(const std::string& path) {
    if (AttachmentKind(path) == UltraIMMessageType::Image) return true;
    std::string ext = PathToUtf8(PathFromUtf8(path).extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".svg" || ext == ".svgz" || ext == ".gif";
}

// A picture's optimized copy: its longer side at most this (what Telegram's
// apps call high quality), a JPEG.
constexpr int kOptimizedSide = 2560;

struct OptimizedPicture {
    std::string path;               // "" when the copy would save nothing worth it: the original goes
    int         width = 0;
    int         height = 0;
    int64_t     bytes = 0;          // the copy's
    int64_t     originalBytes = 0;
};

// The optimized copy of the picture at `path`, kept in `folder` (ChatCube's
// data: the copy is what the message shows from then on), when it is at
// least a tenth smaller than the picture itself. On a worker thread: the
// picture is decoded and written again. Made once per picture (UltraIM's
// preview maker remembers what it made).
OptimizedPicture OptimizePicture(const std::string& path, const std::string& folder) {
    namespace fs = std::filesystem;
    OptimizedPicture out;
    std::error_code ec;
    out.originalBytes = static_cast<int64_t>(fs::file_size(PathFromUtf8(path), ec));
    if (ec || AttachmentKind(path) != UltraIMMessageType::Image) return out;
    const std::string made = UltraIM_MakePreview(path, "image/jpeg", kOptimizedSide, out.width, out.height);
    if (made.empty()) return out;
    out.bytes = static_cast<int64_t>(fs::file_size(PathFromUtf8(made), ec));
    if (ec || out.bytes <= 0 || out.bytes * 10 > out.originalBytes * 9) return out;
    // Out of the cache, where it was made, into the data.
    const fs::path kept = PathFromUtf8(folder) / PathFromUtf8(made).filename();
    fs::create_directories(kept.parent_path(), ec);
    ec.clear();
    if (!fs::is_regular_file(kept, ec)) {
        ec.clear();
        fs::copy_file(PathFromUtf8(made), kept, fs::copy_options::overwrite_existing, ec);
    }
    out.path = ec ? made : PathToUtf8(kept);
    return out;
}

// A picture as PNG bytes, for the clipboard (every system takes a PNG
// there): a PNG as it is, any other picture written as one through `temp`
// and read back. Empty when it cannot be read. Off the UI thread: a large
// photograph takes a moment to decode.
std::vector<uint8_t> PictureAsPng(const std::string& path, const std::string& temp) {
    namespace fs = std::filesystem;
    auto read = [](const fs::path& file) {
        std::vector<uint8_t> bytes;
        std::ifstream in(file, std::ios::binary);
        if (in) bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return bytes;
    };
    std::vector<uint8_t> bytes = read(PathFromUtf8(path));
    static const uint8_t kPngSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (bytes.size() > 8 && std::equal(kPngSignature, kPngSignature + 8, bytes.begin())) return bytes;
    auto image = UCImage::Load(path, false);
    if (!image) return {};
    std::error_code ec;
    fs::create_directories(PathFromUtf8(temp).parent_path(), ec);
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::PNG;
    if (!image->Save(temp, options).empty()) return {};
    bytes = read(PathFromUtf8(temp));
    fs::remove(PathFromUtf8(temp), ec);
    return bytes;
}

// Whether what the clipboard calls text is text: UTF-8 without a NUL. A
// program that serves one picture under every target (xclip) hands the
// picture's bytes out as the text too, and they are not to be typed.
bool LooksLikeText(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0) return false;
        size_t more = 0;
        if (c < 0x80) more = 0;
        else if ((c & 0xE0) == 0xC0) more = 1;
        else if ((c & 0xF0) == 0xE0) more = 2;
        else if ((c & 0xF8) == 0xF0) more = 3;
        else return false;
        if (i + more >= s.size() + (more ? 0 : 1)) return false;
        for (size_t k = 1; k <= more; ++k) {
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        }
        i += more + 1;
    }
    return true;
}

// A ChatCube contact's: their messages do not wait for them to be there.
std::string PresenceText(UltraIMPresence presence) {
    return presence == UltraIMPresence::Offline ? Tr("offline - messages wait on the relay") : PresenceWord(presence);
}

// The relay as the Connecting page names it: its host, without the scheme
// and the path ("relay-chatcube.ultraos.eu").
std::string RelayHost(const std::string& url) {
    std::string host = Trim(url);
    const size_t scheme = host.find("://");
    if (scheme != std::string::npos) host.erase(0, scheme + 3);
    const size_t path = host.find('/');
    if (path != std::string::npos) host.erase(path);
    return host;
}

} // namespace

ChatCubeWindow::ChatCubeWindow(std::string version, std::string providerId, Settings settings,
                               std::shared_ptr<CloudStorage> cloud)
    : version_(std::move(version)), providerId_(std::move(providerId)), settings_(settings), cloud_(std::move(cloud)),
      dataFolder_(PathToUtf8(UltraCanvasDataFolder("ChatCube"))),
      profileWindow_(std::make_unique<ChatCubeProfileWindow>(providerId_)),
      groupWindow_(std::make_unique<ChatCubeGroupWindow>()),
      addMembersWindow_(std::make_unique<ChatCubeAddMembersWindow>()),
      userWindow_(std::make_unique<ChatCubeUserWindow>()),
      messageWindow_(std::make_unique<ChatCubeMessageWindow>()),
      legalWindow_(std::make_unique<ChatCubeLegalWindow>()),
      reportWindow_(std::make_unique<ChatCubeReportWindow>()),
      alerts_(std::make_unique<MessageAlerts>()),
      sounds_(std::make_unique<Sounds>(PathToUtf8(UltraCanvasDataFolder("ChatCube") / "cache"))) {
    SetDateTimeStyle(settings_.clock24, settings_.dateStyle);
    ApplyCallSettings();
    keptFolder_ = PathToUtf8(UltraCanvasDataFolder("ChatCube") / "cache" / "kept");
    profileWindow_->onSaved = [this](const std::string& text) { SetStatus(text); };
    messageWindow_->onOpenLink = [this](const std::string& url) { OpenLink(url); };
    legalWindow_->onOpenLink = [this](const std::string& url) { OpenLink(url); };
    if (Translation::IsBuiltIn()) {
        translation_ = std::make_unique<Translation>([this](std::function<void()> f) { OnUI(std::move(f)); });
        translation_->onMessagesChanged = [this]() { if (messageList_) messageList_->RequestRedraw(); };
        translation_->onLanguagesChanged = [this]() { if (settingsWindow_) settingsWindow_->RefreshLanguages(); };
        translation_->onError = [this](const std::string& text) { SetStatus(text); };
    }
    if (settings_.translateMessages) translatedInto_ = Translation::Target(settings_.translateInto);
    // A click on a new message's notification: the window, at that chat.
    alerts_->onClicked = [this](const std::string& conversationId) {
        if (!window_) return;
        window_->Show();
        window_->RaiseAndFocus();
        window_->RequestAttention(false);
        if (conversations_ && conversations_->Find(conversationId)) OpenConversation(conversationId);
    };
    // Accept or Decline on the notification of someone calling.
    alerts_->onAction = [this](const std::string& key, const std::string& action) {
        if (callId_.empty() || key != "call:" + callId_) return;
        if (action == "accept") {
            ShowWindowForCall();
            AcceptCall();
        } else if (action == "decline") {
            EndCall();
        }
    };
    // A picture saved or removed in Edit profile shows beside my ID at once.
    profileWindow_->onProfileChanged = [this](const UltraIMAccountProfile&) { RefreshMyPicture(); };
    profileWindow_->SetCloud(cloud_);       // where the pass for a paid plan comes from
    // The editor's actions that ask first are this window's.
    groupWindow_->onStatus = [this](const std::string& text) { SetStatus(text); };
    groupWindow_->nameOf = [this](const UltraIMConversation& g, const std::string& member) { return MemberName(g, member); };
    groupWindow_->onMessage = [this](const std::string& provider, const std::string& member) {
        MessageMember(provider, member);
        if (window_) window_->RaiseAndFocus();
    };
    groupWindow_->onRemove = [this](const std::string& id, const std::string& member) { RemoveMember(id, member); };
    groupWindow_->onBlock = [this](const std::string& id, const std::string& member) { BlockMember(id, member); };
    groupWindow_->onAddMembers = [this](const std::string& id) { AskToAddMembers(id); };
    groupWindow_->onSetPublic = [this](const std::string& id, bool isPublic) { SetGroupPublic(id, isPublic); };
    groupWindow_->onLeave = [this](const std::string& id) { AskToLeave(id); };
    groupWindow_->onChanged = [this](const UltraIMConversation& c) {
        UpsertConversation(c);
        if (c.conversationId == activeConversation_) UpdateHeader();
    };
}

ChatCubeWindow::~ChatCubeWindow() {
    // What is kept goes to disk as it is now, the open chat with it.
    KeepShownMessages();
    SaveKept();
    // The desktop's count goes with ChatCube (UpdateUnreadSignals).
    UltraCanvasDesktopShell::RemoveNotice(kDesktopNoticeName);
    // Nothing comes back to the window from here on; what is still queued
    // to send goes, then the sending thread ends.
    *alive_ = false;
    sendQueue_.reset();
    previewQueue_.reset();
    translation_.reset();
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    // The tiles go with the window: no picture may be pushed into them after.
    screenShare_.reset();           // the capture thread ends first
    if (!callId_.empty()) UltraIM_SetCallVideoSinks(providerId_, callId_, nullptr, nullptr);
    if (subscription_) UltraIM_Unsubscribe(subscription_);
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        if (callTimer_) app->StopTimer(callTimer_);
        if (recordTimer_) app->StopTimer(recordTimer_);
        if (searchTimer_) app->StopTimer(searchTimer_);
        if (publicTimer_) app->StopTimer(publicTimer_);
        if (screenshotTimer_) app->StopTimer(screenshotTimer_);
        if (blinkTimer_) app->StopTimer(blinkTimer_);
        if (networkBlinkTimer_) app->StopTimer(networkBlinkTimer_);
        if (keptSaveTimer_) app->StopTimer(keptSaveTimer_);
        if (failureTimer_) app->StopTimer(failureTimer_);
        if (paintTimer_) app->StopTimer(paintTimer_);
        if (connectWaitTimer_) app->StopTimer(connectWaitTimer_);
        if (ownRetryTimer_) app->StopTimer(ownRetryTimer_);
#if defined(__ANDROID__)
        if (testPlacesTimer_) app->StopTimer(testPlacesTimer_);
#endif
    }
    CloseAccountWindow();
    CloseIdWindow();
    if (mapTilesListener_) MapTiles::RemoveListener(mapTilesListener_);
    // A recording under way goes with the window, nothing sent.
    if (voiceRecorder_) {
        voiceRecorder_->Stop();
        voiceRecorder_->Close();
    }
    if (voicePlayer_) voicePlayer_->Stop();
    if (videoRecorder_) videoRecorder_->CloseCamera();
    StopRecoveryPolling();
}

bool ChatCubeWindow::Create() {
    WindowConfig wc;
    // Every app shows its version in its main window title (AGENTS.md).
    wc.title = "ChatCube " + version_;
    wc.width = 1000;
    wc.height = 680;
    wc.resizable = true;
    window_ = CreateWindow(wc);
    if (!window_ || !window_->IsCreated()) {
        window_.reset();
        return false;
    }
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    OnLook(window_, [](UltraCanvasWindow& w) { w.SetBackgroundColor(L().ground); });
    window_->AddChild(BuildSignInPage());
    termsPage_ = std::make_unique<ChatCubeTermsPage>();
    window_->AddChild(termsPage_->Build());
    termsPage_->onRead = [this](LegalText text) { legalWindow_->Show(window_.get(), text); };
    termsPage_->onLeave = [this]() { LeaveTermsPage(); };
    termsPage_->onAccepted = [this]() { OnTermsAccepted(); };
    window_->AddChild(BuildConnectingPage());
    window_->AddChild(BuildChatView());
    ApplySettings();
    // In front again: the taskbar button stops asking, and the chat in
    // sight has nothing left to notify.
    window_->onWindowFocus = [this]() {
        if (!window_) return;
        window_->RequestAttention(false);
        if (!activeConversation_.empty()) alerts_->Withdraw(activeConversation_);
    };
    // A phone, or a window made narrow: the compact layout (UpdateLayoutMode).
    window_->onWindowResize = [this](int width, int) { UpdateLayoutMode(width); };
    UpdateLayoutMode(window_->GetConfig().width);
#if defined(__ANDROID__)
    // Android's back key asks the window to close: from a conversation in
    // the compact layout it goes back to the list instead, as every phone app.
    window_->onWindowClosing = [this]() {
        // A video over the whole screen: back into the chat.
        if (videoOverlay_) {
            SetVideoFullScreen(false);
            return false;
        }
        // A sheet open: it goes first.
        if (sheet_.IsOpen()) {
            sheet_.Close();
            return false;
        }
        // The terms, the house rules: back a step.
        if (termsPage_->IsVisible()) {
            termsPage_->GoBack();
            return false;
        }
        if (compact_ && compactShowsChat_ && chatView_ && chatView_->IsVisible()) {
            ShowConversationList();
            return false;
        }
        // Me, New chat, Messengers: back a page.
        if (compact_ && sidebarPage_ != SidebarPage::Chats && chatView_ && chatView_->IsVisible()) {
            ShowSidebarPage(sidebarPage_ == SidebarPage::Messengers ? SidebarPage::Me : SidebarPage::Chats);
            return false;
        }
        return true;
    };
    // The emulator test reads where to tap from the log; only while the
    // debug log is on (adb shell setprop debug.ultracanvas.log 1), so a
    // phone in use is not woken for it.
    if (IsDebugOutputEnabled()) {
        if (auto* app = UltraCanvasApplication::GetInstance())
            testPlacesTimer_ = app->StartTimer(300, true, [this](TimerId) { LogTestPlaces(); });
    }
#endif
    // A change of the look while ChatCube runs: the framework's elements
    // follow the theme by themselves, ApplyLook brings ChatCube's own.
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    window_->onWindowClosed = [this]() { if (onClosed) onClosed(); };
    // Files dropped anywhere on the window: the chat list and the open chat
    // take them (DropFiles), whatever element is under the pointer.
    window_->InstallEventFilter("chatcube-drop-files",
                                [this](const UCEvent& event) { return DropFiles(event); },
                                {UCEventType::Drop});

    subscription_ = UltraIM_Subscribe([this](const UltraIMEvent& e) { OnEvent(e); });

    UltraIMProviderInfo info;
    if (!UltraIM_GetProviderInfo(providerId_, info)) {
        ShowSignInPage();
        SetSignInStatus(Tr("The ChatCube Direct module was not found (Plugins/UltraIM). Reinstall ChatCube."));
        signIn_->SetDisabled(true);
        return true;
    }
    hasIdentity_ = info.hasStoredSession;
    UpdateSignInForm();
    // A saved identity signs in without asking, on the Connecting page; a
    // computer without one is asked to make one.
    if (hasIdentity_) {
        SignIn();
    } else if (HasOtherMessengers()) {
        // The other messengers do not wait for a ChatCube ID to be here again.
        ShowChatsWithoutId();
        StartOtherNetworks();
        ResumeTelegram();
        ResumeRecovery();
    } else {
        ShowSignInPage();
        ResumeRecovery();
    }
    return true;
}

void ChatCubeWindow::Show() {
    if (window_) window_->Show();
}

#if defined(__ANDROID__)
void ChatCubeWindow::LogTestPlaces() {
    if (!window_) return;
    // What scripts/android-emulator-chatcube.sh taps or waits for: the
    // sign-in page's fields and button, the terms' box and Continue (the
    // rules' boxes follow below), the Chats bar's picture (Me) and
    // pencil (New chat), the Me page, a page's back arrow, the New group row,
    // the group's name and Create, the composer and its Send, the first
    // link in the chat's messages (cc-message-link) and the first word
    // (cc-message-word), and a phone's Select text bar and its Done. "ChatCube:
    // <id> at x,y wxh" in logical px of the window, or "ChatCube: <id>
    // hidden". Then whether a tooltip is up, and the words selected in a
    // message ("ChatCube: selection <words>", "ChatCube: selection none").
    static const char* const kIds[] = {"cc-signin-name",  "cc-signin-email", "cc-signin-phone",
                                       "cc-signin-go",    "cc-signin-back",  "cc-phone-me",
                                       "cc-terms-accept", "cc-terms-next",   "cc-terms-back",
                                       "cc-phone-new",    "cc-me",           "cc-page-back",
                                       "cc-new-group",    "cc-group-title",  "cc-group-create",
                                       "cc-input",        "cc-send",         "cc-chats-empty",
                                       "cc-chats-empty-new", "cc-select-bar",   "cc-select-done"};
    auto shownOf = [](UltraCanvasUIElement* element) {
        bool shown = element->IsVisible();
        for (UltraCanvasContainer* up = element->GetParentContainer(); shown && up; up = up->GetParentContainer())
            shown = up->IsVisible();
        return shown;
    };
    auto placeOf = [](int x, int y, int w, int h) {
        return "at " + std::to_string(x) + "," + std::to_string(y) + " " + std::to_string(w) + "x" + std::to_string(h);
    };
    auto logPlace = [this](const std::string& id, const std::string& place) {
        std::string& last = testPlaces_[id];
        if (last == place) return;
        last = place;
        debugOutput << "ChatCube: " << id << " " << place << std::endl;
    };
    std::vector<std::string> ids(std::begin(kIds), std::end(kIds));
    for (const HouseRule& rule : HouseRules()) ids.push_back("cc-rule-" + rule.id + "-box");
    for (const std::string& id : ids) {
        std::string place = "hidden";
        if (UltraCanvasUIElement* element = window_->FindChildById(id)) {
            const Rect2Df b = element->GetBoundsInWindow();
            if (shownOf(element) && b.width > 0 && b.height > 0)
                place = placeOf(static_cast<int>(b.x), static_cast<int>(b.y), static_cast<int>(b.width),
                                static_cast<int>(b.height));
        }
        logPlace(id, place);
    }
    // The first link painted in a message, and the first word, wholly
    // inside the list as it is scrolled now: their part on the line they
    // start on.
    std::string link = "hidden";
    std::string word = "hidden";
    if (messageList_ && messages_ && bubbles_ && shownOf(messageList_.get())) {
        const Rect2Df list = messageList_->GetBoundsInWindow();
        auto placeIn = [&](int row, const Rect2Di& in, std::string& place) {
            const Rect2Di cell = messageList_->GetCellRect(row, 0);
            const int x = static_cast<int>(list.x) + cell.x + in.x;
            const int y = static_cast<int>(list.y) + cell.y + in.y;
            if (cell.width <= 0 || y < list.y || y + in.height > list.y + list.height) return;
            place = placeOf(x, y, in.width, in.height);
        };
        for (int row = 0; row < messages_->GetRowCount() && (link == "hidden" || word == "hidden"); ++row) {
            Rect2Di in;
            if (link == "hidden" && bubbles_->LinkRect(messages_.get(), row, in)) placeIn(row, in, link);
            if (word != "hidden") continue;
            const std::string words = bubbles_->PaintedWords(messages_.get(), row);
            for (size_t at = 0; at < words.size(); ++at) {
                const WordSpan w = WordAt(words, at);
                if (w.end <= w.begin) continue;
                if (bubbles_->TextRangeRect(messages_.get(), row, w.begin, w.end, in)) placeIn(row, in, word);
                break;
            }
        }
    }
    logPlace("cc-message-link", link);
    logPlace("cc-message-word", word);
    // On one line: a line break in it as "\n".
    std::string selected;
    for (char c : SelectedMessageText()) selected += c == '\n' ? std::string("\\n") : std::string(1, c);
    logPlace("selection", selected.empty() ? std::string("none") : selected);
    // And a tooltip: a tap must leave none up ("ChatCube: tooltip shown").
    const std::string tooltip = UltraCanvasTooltipManager::IsVisible() ? "shown" : "hidden";
    std::string& lastTooltip = testPlaces_["tooltip"];
    if (lastTooltip != tooltip) {
        lastTooltip = tooltip;
        debugOutput << "ChatCube: tooltip " << tooltip << std::endl;
    }
}
#endif

void ChatCubeWindow::Minimize() {
    if (window_) window_->Minimize();
}

// ===================================================================== views

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildSignInPage() {
    signInPage_ = std::make_shared<UltraCanvasContainer>("cc-signin");
    signInPage_->layout.SetFlexColumn()
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
        .SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexGap(10);
    signInPage_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // What is around the card, not in a window of its own (OpenIdWindow).
    const auto around = [this](std::shared_ptr<UltraCanvasUIElement> element) {
        signInPage_->AddChild(element);
        signInFrame_.push_back(std::move(element));
    };
    around(MakeLogo("cc-signin-logo", 72));
    auto title = MakeLabel("cc-signin-title", "ChatCube", 26.0f);
    title->SetFontWeight(FontWeight::Bold);
    around(title);
    auto tagline = MakeLabel("cc-signin-tagline", Tr("Chat directly with the people you know - end-to-end encrypted"),
                             11.0f, &Look::inkMuted);
    // Two lines on a phone (UpdateLayoutMode narrows it).
    tagline->SetWrap(TextWrap::WrapWord);
    tagline->SetAlignment(TextAlignment::Center);
    tagline->size.width = CSSLayout::Dimension::Px(kFormWidth + 48);
    around(tagline);
    signInFrame_.push_back(signInPage_->AddSpacer(10));

    // The form, on a card.
    auto card = std::make_shared<UltraCanvasContainer>("cc-signin-card");
    card->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    card->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    card->size.width = CSSLayout::Dimension::Px(kFormWidth + 48);
    OnLook(card, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 14.0f);
    });
    card->SetPadding(22, 24, 18, 24);

    // In a window of its own: what it is for.
    signInHeading_ = MakeLabel("cc-signin-heading", "", 13.0f);
    signInHeading_->SetFontWeight(FontWeight::Bold);
    signInHeading_->SetWrap(TextWrap::WrapWord);
    signInHeading_->SetAlignment(TextAlignment::Center);
    signInHeading_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    signInHeading_->SetVisible(false);
    card->AddChild(signInHeading_);
    // A new ID in four steps: the name (Next), the terms and the house rules
    // on pages of their own, then the rest - so the first page asks for one
    // thing alone. Which step it is, above the fields.
    signUpStepLabel_ = MakeLabel("cc-signin-step", "", 9.0f, &Look::inkMuted);
    signUpStepLabel_->SetAlignment(TextAlignment::Center);
    signUpStepLabel_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    card->AddChild(signUpStepLabel_);
    name_ = MakeInput("cc-signin-name", Tr("Your name, as your contacts will see it"), static_cast<int>(kFormWidth));
    name_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(name_);
    // To recover the account with: kept in the key vault and on the relay,
    // for the owner alone.
    email_ = MakeInput("cc-signin-email", Tr("E-mail address, to recover your account"), static_cast<int>(kFormWidth));
    email_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(email_);
    phone_ = MakeInput("cc-signin-phone", Tr("Phone number with + and country code, for recovery"),
                       static_cast<int>(kFormWidth));
    phone_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(phone_);
    // A step's first field has the focus when it opens: its hint stays until
    // something is typed, or the field would be an empty box.
    name_->SetShowPlaceholderAlways(true);
    email_->SetShowPlaceholderAlways(true);
    phone_->SetShowPlaceholderAlways(true);
    // Asked by the provider at a start: the password, then the code.
    unlockPassword_ = MakeInput("cc-signin-password", Tr("Your ChatCube password"), static_cast<int>(kFormWidth));
    unlockPassword_->SetInputType(TextInputType::Password);
    unlockPassword_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(unlockPassword_);
    unlockCode_ = MakeInput("cc-signin-code", Tr("The 6-digit code UltraAuthenticator shows"), static_cast<int>(kFormWidth));
    unlockCode_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(unlockCode_);
    localNetwork_ = MakeCheckbox("cc-signin-lan", Tr("Also find people on this network"), static_cast<int>(kFormWidth));
    card->AddChild(localNetwork_);

    // How signing in on this computer is protected - a new ID's choice;
    // Edit profile changes it later.
    protectionRow_ = std::make_shared<UltraCanvasContainer>("cc-signin-protection-row");
    protectionRow_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    protectionRow_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    const std::string signingInHere = kMobileDevice ? Tr("Signing in on this device") : Tr("Signing in on this computer");
    protectionRow_->AddChild(MakeLabel("cc-signin-protection-caption", signingInHere, 9.0f, &Look::inkMuted));
    protection_ = std::make_shared<UltraCanvasDropdown>("cc-signin-protection", 0, 0, kFormWidth, kControlHeight);
    protection_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    // The theme's colours (ChatCube's), in the page's size.
    OnLook(protection_, [](UltraCanvasDropdown& drop) {
        DropdownStyle dropStyle = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), drop.GetStyle());
        dropStyle.fontSize = kTextFont;
        dropStyle.cornerRadius = kControlRadius;
        dropStyle.maxItemWidth = kFormWidth + 60;
        drop.SetStyle(dropStyle);
    });
    // In UltraIMSignInProtection's order.
    protection_->AddItem(kMobileDevice ? Tr("No password - this device signs in by itself")
                                       : Tr("No password - this computer signs in by itself"));
    protection_->AddItem(Tr("A password"));
    protection_->AddItem(Tr("A code from UltraAuthenticator"));
    protection_->AddItem(Tr("A password and a code from UltraAuthenticator"));
    protection_->SetSelectedIndex(0, false);
    protection_->SetAccessibleName(signingInHere);
    protection_->onSelectionChanged = [this](int, const DropdownItem&) { UpdateSignInForm(); };
    protectionRow_->AddChild(protection_);
    card->AddChild(protectionRow_);
    newPasswordRow_ = MakeRow("cc-signin-new-password", 8);
    const int halfForm = static_cast<int>((kFormWidth - 8) / 2);
    newPassword_ = MakeInput("cc-signin-new", Tr("Password"), halfForm);
    newPassword_->SetInputType(TextInputType::Password);
    newPasswordRow_->AddChild(newPassword_);
    repeatPassword_ = MakeInput("cc-signin-repeat", Tr("The same again"), halfForm);
    repeatPassword_->SetInputType(TextInputType::Password);
    repeatPassword_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    newPasswordRow_->AddChild(repeatPassword_);
    card->AddChild(newPasswordRow_);

    // Recovering an ID made on another computer: the e-mail address it has;
    // the relay e-mails a link to it.
    recoverAddress_ = MakeInput("cc-recover-address", Tr("Your ID's e-mail address or phone number"),
                                static_cast<int>(kFormWidth));
    recoverAddress_->SetShowPlaceholderAlways(true);
    recoverAddress_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(recoverAddress_);

    // Linking this device to an ID that is on another one: what the owner
    // calls it, then the pairing code and its QR code to show to the main
    // device - and, after a typed code, the number both are to show.
    linkName_ = MakeInput("cc-link-name", Tr("A name for this device, such as Phone or Laptop"),
                          static_cast<int>(kFormWidth));
    linkName_->SetShowPlaceholderAlways(true);
    linkName_->onEnterPressed = [this](const std::string&) { SignIn(); return true; };
    card->AddChild(linkName_);
    linkBox_ = std::make_shared<UltraCanvasContainer>("cc-link-box");
    linkBox_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    linkBox_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    linkCode_ = MakeLabel("cc-link-code", "", 24.0f);
    linkCode_->SetFontWeight(FontWeight::Bold);
    linkCode_->SetAlignment(TextAlignment::Center);
    linkBox_->AddChild(linkCode_);
    // Black on white whatever the theme, which every scanner reads.
    constexpr int linkQrSide = 170;         // the card, with it, still fits the window ChatCube opens
    linkQr_ = std::make_shared<UltraCanvasQRCode>("cc-link-qr", 0, 0, linkQrSide, linkQrSide);
    linkQr_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    linkQr_->size.width = CSSLayout::Dimension::Px(static_cast<float>(linkQrSide));
    linkQr_->size.height = CSSLayout::Dimension::Px(static_cast<float>(linkQrSide));
    linkQr_->SetForegroundColor(Colors::Black);
    linkQr_->SetBackgroundColor(Colors::White);
    linkQr_->SetQuietZoneModules(2);
    linkBox_->AddChild(linkQr_);
    linkHint_ = MakeLabel("cc-link-hint", "", kTextFont, &Look::inkMuted);
    linkHint_->SetWrap(TextWrap::WrapWord);
    linkHint_->SetAlignment(TextAlignment::Center);
    linkHint_->size.width = CSSLayout::Dimension::Px(kFormWidth);
    linkBox_->AddChild(linkHint_);
    card->AddChild(linkBox_);

    signIn_ = MakeButton("cc-signin-go", Tr("Create my ChatCube ID"), static_cast<int>(kFormWidth), true);
    signIn_->SetOnClick([this]() { SignIn(); });
    card->AddChild(signIn_);
    signUpBack_ = MakeButton("cc-signin-back", Tr("Back"), static_cast<int>(kFormWidth));
    StyleButton(signUpBack_, false, true);
    signUpBack_->SetOnClick([this]() {
        ShowTermsPage(ChatCubeTermsPage::Step::Rules, ChatCubeTermsPage::Reason::NewId);
    });
    card->AddChild(signUpBack_);
    recoverToggle_ = MakeButton("cc-recover-toggle", Tr("Recover my ChatCube ID"), static_cast<int>(kFormWidth));
    StyleButton(recoverToggle_, false, true);
    recoverToggle_->SetOnClick([this]() { ToggleRecoveryForm(); });
    card->AddChild(recoverToggle_);
    recoverStop_ = MakeButton("cc-recover-stop", Tr("Cancel the recovery"), static_cast<int>(kFormWidth));
    StyleButton(recoverStop_, false, true);
    recoverStop_->SetOnClick([this]() { CancelRecovery(); });
    recoverStop_->SetVisible(false);
    card->AddChild(recoverStop_);
    linkToggle_ = MakeButton("cc-link-toggle", Tr("Link this device to my ChatCube ID"), static_cast<int>(kFormWidth));
    StyleButton(linkToggle_, false, true);
    linkToggle_->SetOnClick([this]() { ToggleLinkForm(); });
    card->AddChild(linkToggle_);
    signInCancel_ = MakeButton("cc-signin-cancel", Tr("Cancel"), static_cast<int>(kFormWidth));
    signInCancel_->SetOnClick([this]() { LeaveSignInForm(); });
    card->AddChild(signInCancel_);

    signInStatus_ = MakeLabel("cc-signin-status", "", kTextFont, &Look::inkMuted);
    signInStatus_->SetWrap(TextWrap::WrapWord);
    signInStatus_->SetAlignment(TextAlignment::Center);
    signInStatus_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    card->AddChild(signInStatus_);
    signInPage_->AddChild(card);

    auto note = MakeLabel(
        "cc-signin-note",
        kMobileDevice
            ? Tr("Your ChatCube ID is a key made on this device. Messages are end-to-end encrypted; "
                 "the relay only connects you and keeps messages for people who are offline. "
                 "Which relay is set in Settings > Networks > Relay.")
            : Tr("Your ChatCube ID is a key made on this computer. Messages are end-to-end encrypted; "
                 "the relay only connects you and keeps messages for people who are offline. "
                 "Which relay is set in Settings > Networks > Relay."),
        9.0f, &Look::inkFaint);
    note->SetWrap(TextWrap::WrapWord);
    note->SetAlignment(TextAlignment::Center);
    note->size.width = CSSLayout::Dimension::Px(kFormWidth + 48);
    around(note);
    return signInPage_;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildConnectingPage() {
    connectingPage_ = std::make_shared<UltraCanvasContainer>("cc-connecting");
    connectingPage_->layout.SetFlexColumn()
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
        .SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexGap(10);
    connectingPage_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    connectingPage_->AddChild(MakeLogo("cc-connecting-logo", 72));
    auto title = MakeLabel("cc-connecting-name", "ChatCube", 26.0f);
    title->SetFontWeight(FontWeight::Bold);
    connectingPage_->AddChild(title);
    connectingPage_->AddSpacer(6);
    connectingTitle_ = MakeLabel("cc-connecting-title", Tr("Connecting\xE2\x80\xA6"), 13.0f);
    connectingPage_->AddChild(connectingTitle_);
    connectingRelay_ = MakeLabel("cc-connecting-relay", "", 10.0f, &Look::inkMuted);
    connectingPage_->AddChild(connectingRelay_);
    connectingStatus_ = MakeLabel("cc-connecting-status", "", kTextFont, &Look::inkMuted);
    connectingStatus_->SetWrap(TextWrap::WrapWord);
    connectingStatus_->SetAlignment(TextAlignment::Center);
    connectingStatus_->size.width = CSSLayout::Dimension::Px(kFormWidth + 48);
    connectingPage_->AddChild(connectingStatus_);

    // On a failure: again, or the Settings window to change the relay.
    connectingButtons_ = MakeRow("cc-connecting-buttons", 8);
    connectingButtons_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    auto retry = MakeButton("cc-connecting-retry", Tr("Try again"), 150, true);
    retry->SetOnClick([this]() { SignIn(); });
    connectingButtons_->AddChild(retry);
    auto settings = MakeButton("cc-connecting-settings", Tr("Settings"), 150);
    settings->SetOnClick([this]() { OpenSettings(); });
    connectingButtons_->AddChild(settings);
    connectingButtons_->SetVisible(false);
    connectingPage_->AddChild(connectingButtons_);

    connectingPage_->SetVisible(false);
    return connectingPage_;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildSidebar() {
    auto sidebar = std::make_shared<UltraCanvasContainer>("cc-sidebar");
    sidebar_ = sidebar;
    sidebar->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    sidebar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    sidebar->size.width = CSSLayout::Dimension::Px(kSidebarWidth);
    sidebar->SetPadding(10, 8, 8, 8);
    OnLook(sidebar, [](UltraCanvasContainer& c) {
        c.SetBorderRight(1, L().line);
        c.SetBackgroundColor(L().sidebar);
    });

    // ----- compact (a phone): the bar over the chats - my picture (Me),
    // "Chats", the search of the chats and New chat - the search's field
    // and the banner; and the header of the other pages -----
    const auto phoneButton = [](const std::string& id, const std::string& icon, const std::string& tip) {
        auto b = MakeIconButton(id, icon, "", kPhoneButton);
        b->size.height = CSSLayout::Dimension::Px(kPhoneButton);
        b->GetStyle().cornerRadius = kPhoneButton / 2.0f;
        b->SetIconSize(22, 22);
        b->SetTooltip(tip);
        return b;
    };
    phoneBar_ = MakeRow("cc-phone-bar", 4);
    phoneBar_->SetPadding(2, 0, 2, 2);
    barPicture_ = std::make_shared<UltraCanvasProfilePicture>("cc-phone-me", 0, 0, kBarPicture, kBarPicture);
    barPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    barPicture_->size.width = CSSLayout::Dimension::Px(kBarPicture);
    barPicture_->size.height = CSSLayout::Dimension::Px(kBarPicture);
    barPicture_->SetMargin(0, 6, 0, 0);
    barPicture_->SetMouseCursor(UCMouseCursor::Hand);
    barPicture_->SetTooltip(Tr("Me: my ChatCube ID, my profile, the messengers and Settings"));
    barPicture_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseUp || event.button != UCMouseButton::Left) return false;
        ShowSidebarPage(SidebarPage::Me);
        return true;
    };
    phoneBar_->AddChild(barPicture_);
    auto chatsTitle = MakeLabel("cc-phone-title", Tr("Chats"), 16.0f);
    chatsTitle->SetFontWeight(FontWeight::Bold);
    chatsTitle->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    phoneBar_->AddChild(chatsTitle);
    auto findChat = phoneButton("cc-phone-search", "search", Tr("Search the chats"));
    findChat->SetOnClick([this]() { ToggleChatSearch(); });
    phoneBar_->AddChild(findChat);
    auto newChat = phoneButton("cc-phone-new", "compose", Tr("New chat"));
    newChat->SetOnClick([this]() { ShowSidebarPage(SidebarPage::NewChat); });
    phoneBar_->AddChild(newChat);
    sidebar->AddChild(phoneBar_);
    chatSearch_ = MakeInput("cc-chat-search", Tr("Search the chats"), kSidebarWidth - 16, true);
    chatSearch_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    chatSearch_->onTextChanged = [this](const std::string& text) {
        if (!conversations_) return;
        fillingList_ = true;
        conversations_->SetTextFilter(text);
        SelectActiveRow();
        fillingList_ = false;
        if (conversationList_) conversationList_->RequestRedraw();
    };
    chatSearch_->onEscapePressed = [this]() {
        ToggleChatSearch();
        return true;
    };
    sidebar->AddChild(chatSearch_);
    // ChatCube not connected: why, in words, while it tries again - or at
    // once, with the button.
    banner_ = std::make_shared<UltraCanvasContainer>("cc-banner");
    banner_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    banner_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    banner_->SetPadding(8, 12, 8, 12);
    OnLook(banner_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().accentSoft);
        c.SetBorders(0.0f, Colors::Transparent, 10.0f);
    });
    bannerText_ = MakeLabel("cc-banner-text", "", 9.5f, &Look::ink);
    bannerText_->SetWrap(TextWrap::WrapWord);
    bannerText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    banner_->AddChild(bannerText_);
    bannerRetry_ = MakeButton("cc-banner-retry", Tr("Try again"), 130);
    bannerRetry_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    bannerRetry_->SetOnClick([this]() { SignIn(); });
    banner_->AddChild(bannerRetry_);
    // Another device is the ID's main one, and this is none of its devices:
    // trying again changes nothing, one of these does.
    bannerLink_ = MakeButton("cc-banner-link", Tr("Link this device"), kSidebarWidth - 16 - 24, true);
    bannerLink_->SetOnClick([this]() { BringIdHere(true); });
    bannerLink_->SetVisible(false);
    banner_->AddChild(bannerLink_);
    bannerRecover_ = MakeButton("cc-banner-recover", Tr("Recover my ChatCube ID"), kSidebarWidth - 16 - 24);
    bannerRecover_->SetOnClick([this]() { BringIdHere(false); });
    bannerRecover_->SetVisible(false);
    banner_->AddChild(bannerRecover_);
    // No ID on this device, and other messengers on it: a new one, on the first page.
    bannerNew_ = MakeButton("cc-banner-new", Tr("Make a new ChatCube ID instead"), kSidebarWidth - 16 - 24);
    StyleButton(bannerNew_, false, true);
    bannerNew_->SetOnClick([this]() {
        ForgetSignInForm();
        ShowSignInPage();
        UpdateSignInForm();
        name_->SetFocus(true);
    });
    bannerNew_->SetVisible(false);
    banner_->AddChild(bannerNew_);
    // Deleted at the relay, on its web page: what is left is this device's.
    bannerDelete_ = MakeButton("cc-banner-delete", Tr("Delete my ID here too"), kSidebarWidth - 16 - 24);
    bannerDelete_->SetOnClick([this]() { OpenSettings(ChatCubeSettingsWindow::kDeleteIdPage); });
    bannerDelete_->SetVisible(false);
    banner_->AddChild(bannerDelete_);
    // Connected, and the ID's e-mail address is not confirmed: no chat yet.
    bannerSend_ = MakeButton("cc-banner-send", Tr("Send again"), kSidebarWidth - 16 - 24, true);
    bannerSend_->SetOnClick([this]() { SendConfirmationAgain(); });
    bannerSend_->SetVisible(false);
    banner_->AddChild(bannerSend_);
    bannerProfile_ = MakeButton("cc-banner-profile", Tr("Edit profile"), kSidebarWidth - 16 - 24);
    bannerProfile_->SetOnClick([this]() { EditProfile(); });
    bannerProfile_->SetVisible(false);
    banner_->AddChild(bannerProfile_);
    sidebar->AddChild(banner_);
    // Me, New chat, Messengers: the way back (to the chats, or to Me) and the page's name.
    pageHeader_ = MakeRow("cc-page-header", 6);
    pageHeader_->SetPadding(2, 0, 6, 0);
    pageBack_ = MakeIconButton("cc-page-back", "back", Tr("Chats"), 96, false, true);
    pageBack_->size.height = CSSLayout::Dimension::Px(kPhoneButton);
    pageBack_->SetTextAlign(TextAlignment::Left);
    pageBack_->SetOnClick([this]() {
        ShowSidebarPage(sidebarPage_ == SidebarPage::Messengers ? SidebarPage::Me : SidebarPage::Chats);
    });
    pageHeader_->AddChild(pageBack_);
    pageTitle_ = MakeLabel("cc-page-title", "", 13.0f);
    pageTitle_->SetFontWeight(FontWeight::Bold);
    pageTitle_->SetAlignment(TextAlignment::Center);
    pageTitle_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    pageHeader_->AddChild(pageTitle_);
    // As wide as the way back, so the name is in the middle.
    auto headerBalance = std::make_shared<UltraCanvasContainer>("cc-page-header-balance");
    headerBalance->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    headerBalance->size.width = CSSLayout::Dimension::Px(96);
    headerBalance->size.height = CSSLayout::Dimension::Px(1);
    pageHeader_->AddChild(headerBalance);
    sidebar->AddChild(pageHeader_);

    // Who I am: my profile picture (the logo while I have none), my ID in
    // groups of four, and a copy button. A click on the picture opens Edit profile.
    auto idRow = MakeRow("cc-myid-row", 8);
    idRow_ = idRow;
    myLogo_ = MakeLogo("cc-myid-logo", 30);
    myLogo_->SetMouseCursor(UCMouseCursor::Hand);
    myLogo_->SetTooltip(Tr("Edit profile"));
    myLogo_->SetClickable(true);
    myLogo_->onClick = [this]() { EditProfile(); };
    idRow->AddChild(myLogo_);
    myPicture_ = std::make_shared<UltraCanvasProfilePicture>("cc-myid-picture", 0, 0, 30, 30);
    myPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    myPicture_->size.width = CSSLayout::Dimension::Px(30);
    myPicture_->size.height = CSSLayout::Dimension::Px(30);
    myPicture_->SetMouseCursor(UCMouseCursor::Hand);
    myPicture_->SetTooltip(Tr("Edit profile"));
    myPicture_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseUp || event.button != UCMouseButton::Left) return false;
        EditProfile();
        return true;
    };
    myPicture_->SetVisible(false);
    idRow->AddChild(myPicture_);
    auto idColumn = std::make_shared<UltraCanvasContainer>("cc-myid-column");
    idColumn->layout.SetFlexColumn().SetFlexGap(1).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    idColumn->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    idColumn->AddChild(MakeLabel("cc-myid-caption", Tr("My ChatCube ID"), 8.5f, &Look::inkFaint));
    myId_ = MakeLabel("cc-myid", "", 9.5f, &Look::ink);
    myId_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    idColumn->AddChild(myId_);
    idRow->AddChild(idColumn);
    auto copy = MakeIconButton("cc-myid-copy", "copy");
    copy->SetTooltip(Tr("Copy my ChatCube ID"));
    copy->SetOnClick([this]() { CopyMyId(); });
    idRow->AddChild(copy);
    // The gear opens the Settings window, as UltraFiler's does.
    auto gear = MakeIconButton("cc-settings", "settings");
    gear->SetTooltip(Tr("Settings"));
    gear->SetOnClick([this]() { OpenSettings(); });
    idRow->AddChild(gear);
    auto profile = MakeIconButton("cc-myid-profile", "profile");
    profile->SetTooltip(Tr("Edit profile: name, e-mail, phone and how you sign in"));
    profile->SetOnClick([this]() { EditProfile(); });
    idRow->AddChild(profile);
    sidebar->AddChild(idRow);

    // ----- compact: Me - my picture and name, my ID in two lines and Copy,
    // then Edit profile, the messengers and Settings -----
    mePage_ = std::make_shared<UltraCanvasContainer>("cc-me");
    mePage_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    mePage_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    OnLook(mePage_, [](UltraCanvasContainer& c) {
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
    });
    mePicture_ = std::make_shared<UltraCanvasProfilePicture>("cc-me-picture", 0, 0, kMePicture, kMePicture);
    mePicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    mePicture_->size.width = CSSLayout::Dimension::Px(kMePicture);
    mePicture_->size.height = CSSLayout::Dimension::Px(kMePicture);
    mePicture_->SetMargin(8, 0, 0, 0);
    mePicture_->SetMouseCursor(UCMouseCursor::Hand);
    mePicture_->SetTooltip(Tr("Edit profile"));
    mePicture_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseUp || event.button != UCMouseButton::Left) return false;
        EditProfile();
        return true;
    };
    mePage_->AddChild(mePicture_);
    meName_ = MakeLabel("cc-me-name", "", 15.0f);
    meName_->SetFontWeight(FontWeight::Bold);
    meName_->SetAlignment(TextAlignment::Center);
    meName_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    mePage_->AddChild(meName_);
    // The ID on a card: four groups a line, and Copy under it.
    auto idCard = std::make_shared<UltraCanvasContainer>("cc-me-id-card");
    idCard->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    idCard->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    idCard->SetPadding(12, 12, 12, 12);
    idCard->SetMargin(6, 0, 0, 0);
    OnLook(idCard, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 12.0f);
    });
    idCard->AddChild(MakeLabel("cc-me-id-caption", Tr("My ChatCube ID"), 9.0f, &Look::inkMuted));
    meId_ = MakeLabel("cc-me-id", "", 12.0f);
    meId_->SetAlignment(TextAlignment::Center);
    meId_->SetWrap(TextWrap::WrapWord);
    meId_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    idCard->AddChild(meId_);
    auto meCopy = MakeIconButton("cc-me-copy", "copy", Tr("Copy"), 120);
    meCopy->size.height = CSSLayout::Dimension::Px(kPhoneButton);
    meCopy->SetMargin(4, 0, 0, 0);
    meCopy->SetOnClick([this]() { CopyMyId(); });
    idCard->AddChild(meCopy);
    mePage_->AddChild(idCard);
    // The rows: what each opens, the messengers with how many are signed in.
    const auto meRow = [](const std::string& id, const std::string& icon, const std::string& text) {
        auto b = MakeIconButton(id, icon, text, 200, false, true);
        b->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        b->size.height = CSSLayout::Dimension::Px(48);
        b->SetTextAlign(TextAlignment::Left);
        b->SetIconSize(20, 20);
        b->SetIconSpacing(14);
        b->SetPadding(0, 14, 0, 14);
        b->GetStyle().fontSize = 11.5f;
        return b;
    };
    auto meRows = std::make_shared<UltraCanvasContainer>("cc-me-rows");
    meRows->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    meRows->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    meRows->SetPadding(4, 4, 4, 4);
    OnLook(meRows, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 12.0f);
    });
    auto meProfile = meRow("cc-me-profile", "profile", Tr("Edit profile"));
    meProfile->SetOnClick([this]() { EditProfile(); });
    meRows->AddChild(meProfile);
    meMessengers_ = meRow("cc-me-messengers", "plus", Tr("Messengers"));
    meMessengers_->SetOnClick([this]() { ShowSidebarPage(SidebarPage::Messengers); });
    meRows->AddChild(meMessengers_);
    auto meSettings = meRow("cc-me-settings", "settings", Tr("Settings"));
    meSettings->SetOnClick([this]() { OpenSettings(); });
    meRows->AddChild(meSettings);
    mePage_->AddChild(meRows);
    sidebar->AddChild(mePage_);

    // Compact, New chat: the ID to add, under its caption, with a hint.
    newChatCaption_ = MakeLabel("cc-new-chat-caption", Tr("Add a ChatCube ID"), 10.0f, &Look::inkMuted);
    newChatCaption_->SetMargin(4, 4, 0, 4);
    sidebar->AddChild(newChatCaption_);

    // Adding someone: a pill, and a round plus.
    auto addRow = MakeRow("cc-add-row", 6);
    addRow_ = addRow;
    contactId_ = MakeInput("cc-add-id", Tr("Add: a ChatCube ID, @name:server, @telegram or @user@server"),
                           kSidebarWidth - 16 - kIconButton - 6, true);
    contactId_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    contactId_->onEnterPressed = [this](const std::string&) { AddContact(); return true; };
    addRow->AddChild(contactId_);
    auto add = MakeIconButton("cc-add", "plus", "", kIconButton, true);
    add->SetTooltip(Tr("Add the contact"));
    add->SetOnClick([this]() { AddContact(); });
    addRow->AddChild(add);
    sidebar->AddChild(addRow);
    newChatHint_ = MakeLabel("cc-new-chat-hint", Tr("Ask them for theirs: it is on their Me page."), 9.0f,
                             &Look::inkFaint);
    newChatHint_->SetWrap(TextWrap::WrapWord);
    newChatHint_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    newChatHint_->SetMargin(0, 4, 6, 4);
    sidebar->AddChild(newChatHint_);

    // The doors: a new group, and one button for every other messenger -
    // its menu lists those not connected yet (OpenAddMessengerMenu).
    auto doors = MakeRow("cc-doors", 6);
    doors_ = doors;
    newGroup_ = MakeIconButton("cc-new-group", "group", Tr("Group"), 104, false, false);
    newGroup_->SetTooltip(Tr("New group"));
    newGroup_->SetOnClick([this]() { ToggleGroupForm(); });
    doors->AddChild(newGroup_);
    addMessenger_ = MakeIconButton("cc-add-messenger", "plus", Tr("Add messenger"),
                                   kSidebarWidth - 16 - 6 - 104, false, false);
    addMessenger_->SetTooltip(Tr("Connect another messenger"));
    addMessenger_->SetOnClick([this]() { OpenAddMessengerMenu(); });
    addMessenger_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    doors->AddChild(addMessenger_);
    sidebar->AddChild(doors);
    // Their sign-in forms: built here, shown in the account window.
    BuildAccountForms();

    groupForm_ = std::make_shared<UltraCanvasContainer>("cc-group-form");
    groupForm_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    groupForm_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    groupTitle_ = MakeInput("cc-group-title", Tr("Group name"), kSidebarWidth - 16);
    groupForm_->AddChild(groupTitle_);
    // The people of the chat list to tick (FillGroupContacts, as the form opens).
    groupContactsTitle_ = MakeLabel("cc-group-contacts-title", Tr("Members"), 9.0f, &Look::inkMuted);
    groupForm_->AddChild(groupContactsTitle_);
    groupContacts_ = std::make_unique<PeoplePicker>("cc-group-contacts", kSidebarWidth - 16);
    groupForm_->AddChild(groupContacts_->Element());
    groupMembers_ = MakeInput("cc-group-members", Tr("Members' ChatCube IDs, separated by commas"), kSidebarWidth - 16);
    groupMembers_->onEnterPressed = [this](const std::string&) { CreateGroup(); return true; };
    groupForm_->AddChild(groupMembers_);
    // Escape in either field, Cancel or the Group button again: back to the
    // chat list as it was.
    groupTitle_->onEscapePressed = [this]() { ShowGroupForm(false); return true; };
    groupMembers_->onEscapePressed = [this]() { ShowGroupForm(false); return true; };
    auto groupButtons = MakeRow("cc-group-buttons", 6);
    const int half = (kSidebarWidth - 16 - 6) / 2;
    auto cancel = MakeButton("cc-group-cancel", Tr("Cancel"), half);
    cancel->SetOnClick([this]() { ShowGroupForm(false); });
    cancel->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    groupButtons->AddChild(cancel);
    auto create = MakeButton("cc-group-create", Tr("Create group"), half, true);
    create->SetOnClick([this]() { CreateGroup(); });
    create->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    groupButtons->AddChild(create);
    groupForm_->AddChild(groupButtons);
    groupForm_->SetVisible(false);
    sidebar->AddChild(groupForm_);

    // The connected messengers, one row each (UpdateNetworkRows).
    networkRows_ = std::make_shared<UltraCanvasContainer>("cc-networks");
    networkRows_->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    networkRows_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    networkRows_->SetVisible(false);
    sidebar->AddChild(networkRows_);

    // Compact, New chat and Messengers: the messengers to sign in to, a row each (UpdateMessengerList).
    messengerCaption_ = MakeLabel("cc-messengers-caption", Tr("Add a messenger"), 10.0f, &Look::inkMuted);
    messengerCaption_->SetMargin(8, 4, 0, 4);
    sidebar->AddChild(messengerCaption_);
    messengerList_ = std::make_shared<UltraCanvasContainer>("cc-messenger-list");
    messengerList_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    messengerList_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    messengerList_->SetPadding(4, 4, 4, 4);
    OnLook(messengerList_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 12.0f);
    });
    sidebar->AddChild(messengerList_);

    // People on the local network who are not contacts yet (filled by RefreshNearby).
    nearbyBox_ = std::make_shared<UltraCanvasContainer>("cc-nearby");
    nearbyBox_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    nearbyBox_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    nearbyBox_->SetVisible(false);
    sidebar->AddChild(nearbyBox_);

    // Public groups anyone may join, not joined yet (filled by RefreshPublicGroups).
    publicBox_ = std::make_shared<UltraCanvasContainer>("cc-public-groups");
    publicBox_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    publicBox_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    publicBox_->SetVisible(false);
    sidebar->AddChild(publicBox_);

    conversations_ = std::make_shared<ConversationListModel>();
    UpdateNetworkMarks();
    conversationList_ = std::make_shared<UltraCanvasListView>("cc-conversations", 0, 0, kSidebarWidth - 16, 300);
    conversationList_->SetModel(conversations_);
    conversationList_->SetDelegate(std::make_shared<ConversationDelegate>());
    conversationList_->SetRowHeight(kListRow);
    OnLook(conversationList_, [](UltraCanvasListView& list) {
        // The theme's scrollbars; the rows paint their own rounded selection and hover.
        ListViewStyle listStyle = ListViewStyle::FromTheme(UltraCanvasTheme::Current(), list.GetStyle());
        listStyle.backgroundColor = L().sidebar;
        listStyle.selectionBackgroundColor = Colors::Transparent;
        listStyle.hoverBackgroundColor = Colors::Transparent;
        list.SetStyle(listStyle);
        list.SetBackgroundColor(L().sidebar);
        list.SetBorders(0, Colors::Transparent);
    });
    conversationList_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    conversationList_->onSelectionChanged = [this](const std::vector<int>& rows) {
        if (fillingList_ || rows.empty()) return;
        const auto& list = conversations_->Conversations();
        if (rows.front() >= 0 && rows.front() < static_cast<int>(list.size()))
            OpenConversation(list[static_cast<size_t>(rows.front())].conversationId);
    };
    // Compact, back on the list: a tap on the conversation still selected
    // changes no selection, and opens it again from here.
    conversationList_->onItemClicked = [this](int row) {
        if (!compact_ || compactShowsChat_) return;
        const auto& list = conversations_->Conversations();
        if (row >= 0 && row < static_cast<int>(list.size()) &&
            list[static_cast<size_t>(row)].conversationId == activeConversation_)
            OpenConversation(activeConversation_);
    };
    // A right-click opens the conversation's menu, not the conversation:
    // selecting a row here opens it, so the press leaves the selection alone.
    conversationList_->SetSelectsOnContextMenu(false);
    conversationList_->onContextMenu = [this](int row, const UCEvent& event) {
        ShowConversationMenu(row, event.pointerWindow.x, event.pointerWindow.y);
    };
    marks_.Load();
    ApplyMarks();
    sidebar->AddChild(conversationList_);

    // No chat to show: in the list's place, what to do about it.
    chatsEmpty_ = std::make_shared<UltraCanvasContainer>("cc-chats-empty");
    chatsEmpty_->layout.SetFlexColumn()
        .SetFlexGap(8)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    chatsEmpty_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    chatsEmpty_->SetPadding(24, 24, 24, 24);
    chatsEmptyLogo_ = MakeLogo("cc-chats-empty-logo", 56);
    chatsEmpty_->AddChild(chatsEmptyLogo_);
    chatsEmptyTitle_ = MakeLabel("cc-chats-empty-title", "", 13.0f);
    chatsEmptyTitle_->SetFontWeight(FontWeight::Bold);
    chatsEmptyTitle_->SetAlignment(TextAlignment::Center);
    chatsEmptyTitle_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    chatsEmpty_->AddChild(chatsEmptyTitle_);
    chatsEmptyText_ = MakeLabel("cc-chats-empty-text", "", kTextFont, &Look::inkMuted);
    chatsEmptyText_->SetWrap(TextWrap::WrapWord);
    chatsEmptyText_->SetAlignment(TextAlignment::Center);
    chatsEmptyText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    chatsEmpty_->AddChild(chatsEmptyText_);
    chatsEmptyNew_ = MakeButton("cc-chats-empty-new", Tr("Start a chat"), 180, true);
    chatsEmptyNew_->SetOnClick([this]() { ShowSidebarPage(SidebarPage::NewChat); });
    chatsEmpty_->AddChild(chatsEmptyNew_);
    chatsEmpty_->SetVisible(false);
    sidebar->AddChild(chatsEmpty_);
    conversations_->onRowsChanged = [this]() { UpdateChatsEmpty(); };
    UpdateNetworkRows();
    ApplySidebarPage();
    return sidebar;
}

// Every network's sign-in form, into the account window's page: the heading,
// the forms - one shown at a time (ShowAccountForm) - and a status line.
// Built once, with the sidebar; the page is put into the window when that
// opens and taken out again when it closes.
void ChatCubeWindow::BuildAccountForms() {
    accountPage_ = std::make_shared<UltraCanvasContainer>("cc-account-page");
    accountPage_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    accountPage_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    accountPage_->SetPadding(kAccountPadding, kAccountPadding, kAccountPadding, kAccountPadding);
    accountHeading_ = MakeLabel("cc-account-heading", "", 13.0f);
    accountHeading_->SetFontWeight(FontWeight::Bold);
    accountPage_->AddChild(accountHeading_);

    // A Matrix account next to ChatCube Direct.
    matrixForm_ = std::make_shared<UltraCanvasContainer>("cc-matrix-form");
    matrixForm_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    matrixForm_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    matrixServer_ = MakeInput("cc-matrix-server", Tr("Homeserver, e.g. matrix.org"), kAccountFormWidth);
    matrixForm_->AddChild(matrixServer_);
    matrixUser_ = MakeInput("cc-matrix-user", Tr("User name, or @name:server"), kAccountFormWidth);
    matrixForm_->AddChild(matrixUser_);
    matrixPassword_ = MakeInput("cc-matrix-password", Tr("Password"), kAccountFormWidth);
    matrixPassword_->SetInputType(TextInputType::Password);
    matrixPassword_->onEnterPressed = [this](const std::string&) { SignInToMatrix(false); return true; };
    matrixForm_->AddChild(matrixPassword_);
    matrixSignIn_ = MakeButton("cc-matrix-go", Tr("Sign in to Matrix"), kAccountFormWidth, true);
    matrixSignIn_->SetOnClick([this]() { SignInToMatrix(false); });
    matrixForm_->AddChild(matrixSignIn_);
    matrixForm_->SetVisible(false);
    accountPage_->AddChild(matrixForm_);

    // A Mastodon account: the server; the sign-in itself is its own page,
    // opened in the browser.
    mastodonForm_ = std::make_shared<UltraCanvasContainer>("cc-mastodon-form");
    mastodonForm_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    mastodonForm_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    mastodonServer_ = MakeInput("cc-mastodon-server", Tr("Server, e.g. mastodon.social"), kAccountFormWidth);
    mastodonServer_->onEnterPressed = [this](const std::string&) { SignInToMastodon(false); return true; };
    mastodonForm_->AddChild(mastodonServer_);
    mastodonSignIn_ = MakeButton("cc-mastodon-go", Tr("Sign in in the browser"), kAccountFormWidth, true);
    mastodonSignIn_->SetOnClick([this]() { SignInToMastodon(false); });
    mastodonForm_->AddChild(mastodonSignIn_);
    mastodonForm_->SetVisible(false);
    accountPage_->AddChild(mastodonForm_);

    // Signal: this computer becomes a linked device of the phone's account -
    // a QR code the phone's Signal scans, through signal-cli.
    signalForm_ = std::make_shared<UltraCanvasContainer>("cc-signal-form");
    signalForm_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    signalForm_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    signalDaemon_ = MakeInput("cc-signal-daemon", Tr("signal-cli daemon (empty: ChatCube starts one)"), kAccountFormWidth);
    signalForm_->AddChild(signalDaemon_);
    signalLink_ = MakeButton("cc-signal-go", Tr("Link with my phone"), kAccountFormWidth, true);
    signalLink_->SetOnClick([this]() { SignInToSignal(false); });
    signalForm_->AddChild(signalLink_);
    signalHint_ = MakeLabel("cc-signal-hint", "", 9.0f, &Look::inkMuted);
    signalHint_->SetWrap(TextWrap::WrapWord);
    signalHint_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kAccountFormWidth));
    signalHint_->SetVisible(false);
    signalForm_->AddChild(signalHint_);
    constexpr int signalQrSide = kAccountQrSide;
    signalQr_ = std::make_shared<UltraCanvasQRCode>("cc-signal-qr", 0, 0, signalQrSide, signalQrSide);
    signalQr_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    signalQr_->size.width = CSSLayout::Dimension::Px(static_cast<float>(signalQrSide));
    signalQr_->size.height = CSSLayout::Dimension::Px(static_cast<float>(signalQrSide));
    signalQr_->SetForegroundColor(Colors::Black);
    signalQr_->SetBackgroundColor(Colors::White);
    signalQr_->SetQuietZoneModules(2);
    signalQr_->SetVisible(false);
    signalForm_->AddChild(signalQr_);
    signalForm_->SetVisible(false);
    accountPage_->AddChild(signalForm_);

    BuildAccountForm(mattermost_, *accountPage_, Tr("Server, e.g. chat.example.org"), Tr("User name or e-mail address"));
    BuildAccountForm(zulip_, *accountPage_, Tr("Organization, e.g. chat.zulip.org"), Tr("E-mail address"));
    BuildAccountForm(xmpp_, *accountPage_, Tr("Server (empty: found from your address)"),
                     Tr("Your address, e.g. erin@example.org"));
    BuildAccountForm(irc_, *accountPage_, Tr("Server, e.g. irc.libera.chat"), Tr("Nickname"));
    irc_.password->SetPlaceholder(Tr("Password (only for a registered nickname)"));

    // A Telegram account: the phone number, then the code, then the
    // two-step password if there is one - one field at a time; or a QR code
    // the phone's Telegram app scans, in place of the number and the code.
    telegramForm_ = std::make_shared<UltraCanvasContainer>("cc-telegram-form");
    telegramForm_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    telegramForm_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto next = [this](const std::string&) { SignInToTelegram(false); return true; };
    telegramPhone_ = MakeInput("cc-telegram-phone", Tr("Phone number, e.g. +44 20 7946 0000"), kAccountFormWidth);
    telegramPhone_->onEnterPressed = next;
    telegramForm_->AddChild(telegramPhone_);
    telegramApiId_ = MakeInput("cc-telegram-api-id", Tr("API ID (my.telegram.org; empty if built in)"), kAccountFormWidth);
    telegramForm_->AddChild(telegramApiId_);
    telegramApiHash_ = MakeInput("cc-telegram-api-hash", Tr("API hash"), kAccountFormWidth);
    telegramForm_->AddChild(telegramApiHash_);
    // Where the code went, in the form itself: the status line moves on,
    // and a code that went to another Telegram app is easy to miss.
    telegramHint_ = MakeLabel("cc-telegram-hint", "", 9.0f, &Look::inkMuted);
    telegramHint_->SetWrap(TextWrap::WrapWord);
    telegramHint_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kAccountFormWidth));
    telegramForm_->AddChild(telegramHint_);
    // The link Telegram gives, as a QR code for the phone's Telegram app to
    // scan - black on white whatever the theme, which every scanner reads.
    const int qrSide = kAccountQrSide;
    telegramQr_ = std::make_shared<UltraCanvasQRCode>("cc-telegram-qr", 0, 0, qrSide, qrSide);
    telegramQr_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Center);
    telegramQr_->size.width = CSSLayout::Dimension::Px(static_cast<float>(qrSide));
    telegramQr_->size.height = CSSLayout::Dimension::Px(static_cast<float>(qrSide));
    telegramQr_->SetForegroundColor(Colors::Black);
    telegramQr_->SetBackgroundColor(Colors::White);
    telegramQr_->SetQuietZoneModules(2);
    telegramQr_->SetVisible(false);
    telegramForm_->AddChild(telegramQr_);
    telegramCode_ = MakeInput("cc-telegram-code", Tr("The code Telegram sent"), kAccountFormWidth);
    telegramCode_->onEnterPressed = next;
    telegramForm_->AddChild(telegramCode_);
    // Telegram's other way of sending the code (SMS, a call), when it offers one.
    telegramResend_ = MakeButton("cc-telegram-resend", Tr("Send it another way"), kAccountFormWidth);
    telegramResend_->SetOnClick([this]() {
        telegramResend_->SetDisabled(true);
        SetProviderStatus(telegramProviderId_, Tr("asking Telegram for the code another way\xE2\x80\xA6"));
        UltraIM_ResendAuthCode(telegramProviderId_, [this](const UltraIMResult& r) {
            telegramResend_->SetDisabled(false);
            if (!r) SetProviderStatus(telegramProviderId_, r.message);
            UpdateTelegramForm();
        });
    });
    telegramForm_->AddChild(telegramResend_);
    telegramPassword_ = MakeInput("cc-telegram-password", Tr("Two-step verification password"), kAccountFormWidth);
    telegramPassword_->SetInputType(TextInputType::Password);
    telegramPassword_->onEnterPressed = next;
    telegramForm_->AddChild(telegramPassword_);
    telegramName_ = MakeInput("cc-telegram-name", Tr("Your name (a new account)"), kAccountFormWidth);
    telegramName_->onEnterPressed = next;
    telegramForm_->AddChild(telegramName_);
    telegramNext_ = MakeButton("cc-telegram-go", Tr("Send me the code"), kAccountFormWidth, true);
    telegramNext_->SetOnClick([this]() { SignInToTelegram(false); });
    telegramForm_->AddChild(telegramNext_);
    // The QR code instead - of the number, or of a code that never came.
    telegramQrButton_ = MakeButton("cc-telegram-qr-go", Tr("Sign in with a QR code instead"), kAccountFormWidth);
    telegramQrButton_->SetOnClick([this]() { SignInToTelegramByQrCode(); });
    telegramForm_->AddChild(telegramQrButton_);
    telegramForm_->SetVisible(false);
    accountPage_->AddChild(telegramForm_);

    // What the network says while it signs in, and what a form misses.
    accountStatus_ = MakeLabel("cc-account-status", "", 9.0f, &Look::inkMuted);
    accountStatus_->SetWrap(TextWrap::WrapWord);
    accountStatus_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kAccountFormWidth));
    accountStatus_->SetVisible(false);
    accountPage_->AddChild(accountStatus_);
}

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildConversationPane() {
    auto pane = std::make_shared<UltraCanvasContainer>("cc-pane");
    pane_ = pane;
    pane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pane->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    OnLook(pane, [](UltraCanvasContainer& c) { c.SetBackgroundColor(L().ground); });

    // ----- header: the avatar, the name and its state, the call buttons -----
    auto header = MakeRow("cc-header", 10);
    header->SetPadding(9, 14, 9, 14);
    OnLook(header, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderBottom(1, L().line);
    });
    // The compact layout's way back to the list (hidden side by side).
    back_ = MakeIconButton("cc-back", "back", "", kIconButton, false, true);
    back_->SetTooltip(Tr("Back to the chats"));
    back_->SetOnClick([this]() { ShowConversationList(); });
    back_->SetVisible(false);
    header->AddChild(back_);
    // The picture, the name and the line under it: who the chat is with.
    const auto showInfo = [this]() { OpenConversationInfo(); };
    // Its colours are the conversation's (UpdateHeader).
    headerAvatar_ = MakeLabel("cc-header-avatar", "", 12.0f);
    headerAvatar_->SetFontWeight(FontWeight::Bold);
    headerAvatar_->SetAlignment(TextAlignment::Center);
    headerAvatar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    headerAvatar_->size.width = CSSLayout::Dimension::Px(36);
    headerAvatar_->size.height = CSSLayout::Dimension::Px(36);
    headerAvatar_->SetBorderRadius(18.0f);
    headerAvatar_->SetVisible(false);
    headerAvatar_->onClick = showInfo;
    header->AddChild(headerAvatar_);
    // The person's picture in its place, when the provider fetched one.
    headerPhoto_ = std::make_shared<UltraCanvasImageElement>("cc-header-photo", 0, 0, 36, 36);
    headerPhoto_->SetFitMode(ImageFitMode::Cover);
    headerPhoto_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    headerPhoto_->size.width = CSSLayout::Dimension::Px(36);
    headerPhoto_->size.height = CSSLayout::Dimension::Px(36);
    headerPhoto_->SetBorderRadius(18.0f);
    headerPhoto_->SetVisible(false);
    headerPhoto_->SetClickable(true);
    headerPhoto_->onClick = showInfo;
    header->AddChild(headerPhoto_);
    auto titles = std::make_shared<UltraCanvasContainer>("cc-header-titles");
    titles->layout.SetFlexColumn().SetFlexGap(1);
    titles->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    // The name, after the icon of the network the chat is on (UpdateHeader).
    auto titleLine = MakeRow("cc-title-line", 6);
    titleLine->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    headerNetwork_ = MakeIconButton("cc-header-network", "group", "", kHeaderNetwork, false, true);
    headerNetwork_->size.height = CSSLayout::Dimension::Px(kHeaderNetwork);
    headerNetwork_->SetIconSize(kHeaderNetwork - 4, kHeaderNetwork - 4);
    // A mark, not a button: the same under the pointer; a click is the name's.
    headerNetwork_->SetOnClick(showInfo);
    headerNetwork_->SetMouseCursor(UCMouseCursor::Hand);
    OnLook(headerNetwork_, [](UltraCanvasButton& b) {
        ButtonStyle st = b.GetStyle();
        st.cornerRadius = 0.0f;
        st.normalColor = st.hoverColor = st.pressedColor = Colors::Transparent;
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = L().inkMuted;
        b.SetStyle(st);
    });
    headerNetwork_->SetVisible(false);
    titleLine->AddChild(headerNetwork_);
    title_ = MakeLabel("cc-title", "", 12.5f);
    title_->SetFontWeight(FontWeight::Bold);
    title_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    title_->onClick = showInfo;
    titleLine->AddChild(title_);
    titles->AddChild(titleLine);
    subtitle_ = MakeLabel("cc-subtitle", "", 9.0f, &Look::inkMuted);
    subtitle_->onClick = showInfo;
    titles->AddChild(subtitle_);
    header->AddChild(titles);
    // Compact: the search over the chat opens from here (side by side it is always there).
    searchToggle_ = MakeIconButton("cc-search-toggle", "search", "", kIconButton + 2);
    searchToggle_->SetTooltip(Tr("Search in this chat"));
    searchToggle_->SetOnClick([this]() { ToggleSearchRow(); });
    searchToggle_->SetVisible(false);
    header->AddChild(searchToggle_);
    voiceCall_ = MakeIconButton("cc-call", "call", "", kIconButton + 2);
    voiceCall_->SetTooltip(Tr("Call"));
    voiceCall_->SetDisabled(true);
    voiceCall_->SetOnClick([this]() { StartCall(false); });
    header->AddChild(voiceCall_);
    videoCall_ = MakeIconButton("cc-video", "video", "", kIconButton + 2);
    videoCall_->SetTooltip(Tr("Video call"));
    videoCall_->SetDisabled(true);
    videoCall_->SetOnClick([this]() { StartCall(true); });
    header->AddChild(videoCall_);
    pane->AddChild(header);

    // ----- search: one row over the chat - the field, how many match, the
    // kinds (All, then pictures, videos, sound, files and links as icons, each
    // naming itself in its tooltip) and the x - the list showing what matches -----
    searchRow_ = MakeRow("cc-search-row", 8);
    searchRow_->SetPadding(6, 14, 6, 14);
    searchRow_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    OnLook(searchRow_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderBottom(1, L().line);
    });
    searchInput_ = MakeInput("cc-search", Tr("Search in this chat"), 160, true);
    searchInput_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    searchInput_->onTextChanged = [this](const std::string&) {
        if (!settingSearch_) ScheduleSearch();
    };
    searchInput_->onEnterPressed = [this](const std::string&) {
        RunSearch();
        return true;
    };
    searchRow_->AddChild(searchInput_);
    searchInfo_ = MakeLabel("cc-search-info", "", 9.0f, &Look::inkMuted);
    searchInfo_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    searchRow_->AddChild(searchInfo_);
    // The kinds: the list shows only pictures, videos, sound, files or
    // messages with a link (with the words, when some are typed)
    struct KindSegment { UltraIMSearchKind kind; const char* icon; std::string tooltip; };
    const KindSegment kinds[] = {
        {UltraIMSearchKind::AnyKind, "", Tr("Everything in this chat")},
        {UltraIMSearchKind::Images, "filter-pictures", Tr("Pictures")},
        {UltraIMSearchKind::Videos, "filter-videos", Tr("Videos")},
        {UltraIMSearchKind::Audio, "filter-audio", Tr("Audio")},
        {UltraIMSearchKind::Files, "filter-files", Tr("Files")},
        {UltraIMSearchKind::Links, "filter-links", Tr("Links")}};
    filterControl_ = CreateSegmentedControl("cc-filter", 0, 0, 0, 30);
    filterControl_->SetWidthMode(SegmentWidthMode::FitContent);
    filterKinds_.clear();
    for (const KindSegment& k : kinds) {
        const int index = k.icon[0] ? filterControl_->AddSegment("", IconPath(k.icon))
                                    : filterControl_->AddSegment(Tr("All"));
        filterControl_->SetSegmentTooltip(index, k.tooltip);
        filterKinds_.push_back(k.kind);
    }
    filterControl_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(filterControl_, [](UltraCanvasSegmentedControl& control) {
        SegmentedControlStyle st = control.GetStyle();
        st.fontSize = 9.5f;
        st.iconSize = 16;
        st.iconAsMask = true;
        st.paddingHorizontal = 10;
        st.paddingVertical = 4;
        st.cornerRadius = 8.0f;
        st.normalColor = L().panel;
        st.hoverColor = L().hover;
        st.selectedColor = L().accent;
        st.normalTextColor = st.hoverTextColor = L().ink;
        st.selectedTextColor = L().onAccent;
        st.disabledTextColor = L().inkFaint;
        st.borderColor = L().line;
        st.separatorColor = L().line;
        control.SetStyle(st);
    });
    filterControl_->SetSelectedIndex(0);
    filterControl_->onSegmentSelected = [this](int index) {
        if (settingSearch_ || index < 0 || index >= static_cast<int>(filterKinds_.size())) return;
        SetSearchKind(filterKinds_[static_cast<size_t>(index)]);
    };
    searchRow_->AddChild(filterControl_);
    auto searchClear = MakeIconButton("cc-search-clear", "close", "", kIconButton, false, true);
    searchClear->SetTooltip(Tr("Show the whole chat again"));
    searchClear->SetOnClick([this]() {
        ClearSearch(true);
        // Compact: the row goes with it, the magnifier opens it again.
        if (compact_) {
            searchOpen_ = false;
            ApplySearchRow();
        }
    });
    searchRow_->AddChild(searchClear);
    searchRow_->SetVisible(false);
    pane->AddChild(searchRow_);

    // ----- messages -----
    auto empty = std::make_shared<UltraCanvasContainer>("cc-empty-box");
    empty->layout.SetFlexColumn().SetFlexGap(10)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    empty->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto emptyLogo = MakeLogo("cc-empty-logo", 64);
    emptyLogo->SetOpacity(0.35f);
    empty->AddChild(emptyLogo);
    empty->AddChild(MakeLabel("cc-empty-title", Tr("Your conversations"), 13.0f, &Look::inkMuted));
    auto hint = MakeLabel("cc-empty",
                          Tr("Pick a conversation on the left, or add a contact by the ChatCube ID they give you."),
                          10.0f, &Look::inkFaint);
    hint->SetAlignment(TextAlignment::Center);
    hint->SetWrap(TextWrap::WrapWord);
    hint->size.width = CSSLayout::Dimension::Px(380);
    empty->AddChild(hint);
    emptyHint_ = empty;
    pane->AddChild(emptyHint_);

    messages_ = std::make_shared<MessageListModel>();
    messages_->failureReason = [this](const std::string& clientId) { return SendFailureReason(clientId); };
    // A sender's picture as the chat list has it now.
    messages_->senderPicture = [this](const UltraIMMessage& m) {
        if (!conversations_ || m.isOwn || m.senderId.empty()) return std::string();
        std::string provider = m.providerId;
        if (provider.empty()) {
            const UltraIMConversation* open = conversations_->Find(activeConversation_);
            if (open) provider = open->providerId;
        }
        return conversations_->PictureOfContact(provider, m.senderId);
    };
    bubbles_ = std::make_shared<MessageBubbleDelegate>();
    bubbles_->translationOf = [this](const UltraIMMessage& message) {
        return translation_ ? translation_->Of(message) : nullptr;
    };
    bubbles_->SetMarkdown(settings_.showMarkdown);
    // A bubble measured while painting came out another height than laid
    // out: lay the list out again once this frame is done.
    bubbles_->onHeightsChanged = [this]() {
        if (relayoutPending_) return;
        relayoutPending_ = true;
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() {
                relayoutPending_ = false;
                if (messageList_) {
                    const bool held = RevealHeld();
                    messageList_->InvalidateRowHeights();
                    if (held) HoldReveal();
                    // The newest message measured taller than guessed: still
                    // shown to its foot while the reader follows the end.
                    else if (followEnd_) messageList_->ScrollToEnd();
                    messageList_->RequestRedraw();
                }
            });
        }
    };
    messageList_ = std::make_shared<MessageListView>("cc-messages", 0, 0, 500, 400);
    messageList_->SetModel(messages_);
    messageList_->SetDelegate(bubbles_);
    messageList_->SetVariableRowHeights(true);
    OnLook(messageList_, [](UltraCanvasListView& list) {
        ListViewStyle messageStyle = ListViewStyle::FromTheme(UltraCanvasTheme::Current(), list.GetStyle());
        messageStyle.backgroundColor = L().ground;
        messageStyle.selectionBackgroundColor = Colors::Transparent;   // bubbles show their own state
        messageStyle.hoverBackgroundColor = Colors::Transparent;
        list.SetStyle(messageStyle);
        list.SetBackgroundColor(L().ground);
        list.SetBorders(0, Colors::Transparent);
    });
    messageList_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    messageList_->onScrolled = [this](bool atEnd) { OnMessagesScrolled(atEnd); };
    // A click on a picture, or on a file's bubble, opens it.
    messageList_->onCellClicked = [this](int row, int, const Point2Di& posInCell) {
        // Choosing what to forward or to copy: a click ticks the message, or takes the tick away.
        if (choosing_ != Choosing::Off) {
            ToggleChoice(row);
            return;
        }
        const auto& all = messages_->Rows();
        // A reaction under the words: ours as well, or no more.
        const std::string reaction = bubbles_->ReactionAt(messages_.get(), row, posInCell);
        if (!reaction.empty()) {
            const UltraIMMessage message = all[static_cast<size_t>(row)].message;
            if (!CanReact(message)) return;
            partClicked_ = std::chrono::steady_clock::now();
            ToggleReaction(message, reaction);
            return;
        }
        // Under words cut short: the whole message, in a window of its own.
        if (bubbles_->WholeMessageAt(messages_.get(), row, posInCell)) {
            partClicked_ = std::chrono::steady_clock::now();
            ShowWholeMessage(all[static_cast<size_t>(row)].message);
            return;
        }
        // A reply's quote: its picture opens, the rest leads to the message.
        Rect2Di quote;
        if (row >= 0 && row < static_cast<int>(all.size()) && bubbles_->QuoteRect(messages_.get(), row, quote) &&
            quote.Contains(posInCell)) {
            partClicked_ = std::chrono::steady_clock::now();
            const UltraIMMessage reply = all[static_cast<size_t>(row)].message;    // the rows change under a jump
            const UltraIMMessage* original = messages_->QuotedMessage(reply);
            Rect2Di picture;
            if (original && bubbles_->QuotePictureRect(messages_.get(), row, picture) && picture.Contains(posInCell))
                OpenQuoted(UltraIMMessage(*original));
            else
                JumpToMessage(reply.replyTo.messageId);
            return;
        }
        // Our message that was not sent: the report, why.
        Rect2Di bubble;
        if (row >= 0 && row < static_cast<int>(all.size()) && all[static_cast<size_t>(row)].kind == MessageRow::Kind::Message &&
            all[static_cast<size_t>(row)].message.isOwn &&
            all[static_cast<size_t>(row)].message.deliveryStatus == UltraIMDeliveryStatus::Failed &&
            bubbles_->BubbleRect(messages_.get(), row, bubble) && bubble.Contains(posInCell)) {
            ShowSendFailureSoon(all[static_cast<size_t>(row)].message);
            return;
        }
        Rect2Di media;
        if (!bubbles_->MediaRect(messages_.get(), row, media) || !media.Contains(posInCell)) return;
        const auto& rows = messages_->Rows();
        // Sound plays in its bubble, a video in the chat; anything else opens.
        if (row < 0 || row >= static_cast<int>(rows.size())) return;
        const UltraIMMessage clicked = rows[static_cast<size_t>(row)].message;
        // A location's card: the place on openstreetmap.org, in the browser
        MapPlace place;
        if (LocationOf(clicked, place)) {
            if (!place.url.empty()) OpenURL(place.url);
            return;
        }
        if (IsAudioMessage(clicked)) ToggleVoicePlayback(row);
        else if (clicked.type == UltraIMMessageType::Video) PlayVideoInChat(clicked);
        else OpenAttachment(clicked);
    };
    // A double click on one of our own messages changes it; on other words
    // it selects the word under it, as in any text.
    messageList_->onCellDoubleClicked = [this](int row, int, const Point2Di& at) {
        if (choosing_ != Choosing::Off) return;
        // Its first click was on a reply's quote or a reaction, and the chat
        // may have moved since: the second is not one on the message now under it.
        if (std::chrono::steady_clock::now() - partClicked_ < std::chrono::milliseconds(2 * kDoubleClickWaitMs))
            return;
        const auto& rows = messages_->Rows();
        if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
            return;
        // Its first click is no click on a message that was not sent.
        CancelSendFailureSoon();
        const UltraIMMessage& m = rows[static_cast<size_t>(row)].message;
        // (On the picture itself the first click opened it.)
        Rect2Di media;
        const bool onPicture = bubbles_->MediaRect(messages_.get(), row, media) && media.Contains(at);
        if (!onPicture && CanEdit(m)) StartEdit(m);
        else SelectMessageWord(row, at);
    };
    messageList_->onContextMenu = [this](int row, const UCEvent& event) {
        if (choosing_ != Choosing::Off) return;
        ShowMessageMenu(row, event.pointerWindow.x, event.pointerWindow.y, event.fromTouch);
    };
    // A message's words: a link opens, a drag selects part of them.
    messageList_->onCellPressed = [this](int row, int, const Point2Di& at, const UCEvent& event) {
        // Choosing messages: the press is a click on the row (onCellClicked).
        if (choosing_ != Choosing::Off) return false;
        return PressMessageText(row, at, event);
    };
    messageList_->onCellDragged = [this](int row, int, const Point2Di& at) { DragMessageText(row, at); };
    messageList_->onCellReleased = [this](int row, int, const Point2Di& at, const UCEvent&) {
        ReleaseMessageText(row, at);
    };
    // A finger's drag selects only on the words of the message a phone's
    // Select text is on; anywhere else it scrolls the chat.
    messageList_->claimsTouchDragInCell = [this](int row, int, const Point2Di& at) {
        const auto& rows = messages_->Rows();
        return selectTextMode_ && row >= 0 && row < static_cast<int>(rows.size()) &&
               rows[static_cast<size_t>(row)].kind == MessageRow::Kind::Message &&
               rows[static_cast<size_t>(row)].message.clientMessageId == selectedTextId_ &&
               bubbles_->TextIndexAt(messages_.get(), row, at, false) >= 0;
    };
    // Ctrl+C (Cmd+C) copies the words selected; Escape lets them go.
    messageList_->onKeyDown = [this](const UCEvent& e) {
        // Escape ends choosing messages; Enter or Ctrl+C (Cmd+C) copies the ones chosen to be copied.
        if (choosing_ != Choosing::Off && e.type == UCEventType::KeyDown) {
            if (e.virtualKey == UCKeys::Escape) {
                EndChoosing();
                return true;
            }
            const bool copyKey = e.virtualKey == UCKeys::C && (e.ctrl || e.meta) && !e.alt && !e.shift;
            if (choosing_ == Choosing::ToCopy && (copyKey || e.virtualKey == UCKeys::Return)) {
                CopyChosenMessages();
                return true;
            }
        }
        if (e.type != UCEventType::KeyDown || selectedTextId_.empty()) return false;
        if (e.virtualKey == UCKeys::C && (e.ctrl || e.meta) && !e.alt && !e.shift) return CopyMessageSelection();
        if (e.virtualKey == UCKeys::Escape) {
            if (selectTextMode_) EndSelectText();
            else ClearMessageSelection();
            return true;
        }
        return false;
    };
    // Over the bubble under the pointer: Reply, Forward, Edit, Copy, Download (a
    // message with a file) and Delete as icons, as UltraFiler shows its icon
    // menu over a file.
    messageList_->SetBubbles(bubbles_);
    messageList_->actionEnabled = [this](int row, MessageAction action) { return MessageActionAllowed(row, action); };
    messageList_->actionShown = [this](int row, MessageAction action) {
        if (action == MessageAction::Download) return MessageHasFile(row);
        if (action == MessageAction::React) return MessageActionAllowed(row, action);
        return true;
    };
    messageList_->onMessageAction = [this](int row, MessageAction action, const Point2Di& at) {
        OnMessageAction(row, action, at);
    };
    // The messages, and under them the video played from one of them while it
    // is open (ShowVideoPlayer), with a bar between the two to drag.
    messagesBox_ = std::make_shared<UltraCanvasContainer>("cc-messages-box");
    messagesBox_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    messagesBox_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    messagesSplit_ = CreateVerticalSplitPane("cc-messages-split", 0, 0, 500, 400);
    messagesSplit_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    OnLook(messagesSplit_, [](UltraCanvasSplitPane& split) {
        SplitPaneStyle st = split.GetSplitPaneStyle();
        st.splitterThickness = 1;
        st.splitterHitMargin = kMobileDevice ? 10 : 5;      // a finger needs more to take hold of
        st.splitterColor = L().line;
        st.splitterHoverColor = L().accent;
        st.splitterActiveColor = L().accent;
        st.handle.shape = SplitterHandleShape::Round;
        st.handle.crossSize = 6;
        st.handle.axisLength = 44;
        st.handle.color = L().inkMuted;
        st.handle.hoverColor = L().accent;
        st.handle.activeColor = L().accent;
        st.handle.borderColor = Colors::Transparent;
        st.handle.showGrip = false;
        split.SetSplitPaneStyle(st);
    });
    messagesSplit_->onSplitterDragEnd = [this](size_t) {
        if (messagesSplit_->PaneCount() < 2) return;
        const double list = messagesSplit_->GetPaneWeight(0), video = messagesSplit_->GetPaneWeight(1);
        if (list + video <= 0) return;
        settings_.videoShare = std::clamp(static_cast<int>(std::lround(100.0 * video / (list + video))),
                                          Settings::kVideoShareMin, Settings::kVideoShareMax);
        settings_.Save();
    };
    messagesBox_->AddChild(messagesSplit_);
    // The list, and over its bottom right corner the Down button: shown while
    // the chat is scrolled up, blinking when messages came below meanwhile.
    listPane_ = messagesSplit_->AddPane(100 - settings_.videoShare);
    listPane_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    listPane_->AddChild(messageList_);
    // More or less room for the messages: the one whose video opened stays
    // in sight, and a reader at the newest message stays there.
    messageList_->onHeightChanged = [this]() {
        const int played = videoKeepId_.empty() ? -1 : messages_->RowOfId(videoKeepId_);
        videoKeepId_.clear();
        if (played >= 0) messageList_->ShowRow(played);
        else if (followEnd_) messageList_->ScrollToEnd();
    };
    jumpDown_ = MakeIconButton("cc-jump-down", "chevron-down", "", kIconButton, false, false);
    jumpDown_->SetIconSize(20, 20);
    if (!jumpDown_->layoutItem.position) jumpDown_->layoutItem.position = CSSLayout::Position();
    jumpDown_->layoutItem.position->right = CSSLayout::Dimension::Px(kJumpDownInset);
    jumpDown_->layoutItem.position->bottom = CSSLayout::Dimension::Px(kJumpDownInset);
    jumpDown_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
    jumpDown_->SetShadow(true, Color(0, 0, 0, 48), Point2Di(0, 2));
    OnLook(jumpDown_, [this](UltraCanvasButton&) { ColourJumpDown(); });
    jumpDown_->SetTooltip(Tr("Go to the newest message"));
    jumpDown_->SetOnClick([this]() { ScrollToEnd(); });
    jumpDown_->SetVisible(false);
    listPane_->AddChild(jumpDown_);
    messagesBox_->SetVisible(false);
    pane->AddChild(messagesBox_);
    // A location's map card draws again as its tiles come in
    mapTilesListener_ = MapTiles::AddListener([this]() {
        if (messageList_ && messagesBox_->IsVisible()) messageList_->RequestRedraw();
    });

    // ----- a video played in the chat: its title, a x and the player; in a
    //       pane of its own under the messages while it is open -----
    videoPlayerPanel_ = std::make_shared<UltraCanvasContainer>("cc-video-player-panel");
    videoPlayerPanel_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    videoPlayerPanel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    videoPlayerPanel_->SetPadding(4, 14, 10, 14);
    OnLook(videoPlayerPanel_, [](UltraCanvasContainer& c) { c.SetBackgroundColor(L().panel); });
    auto playerBar = MakeRow("cc-video-player-bar", 8);
    videoPlayerTitle_ = MakeLabel("cc-video-player-title", "", 10.5f);
    videoPlayerTitle_->SetFontWeight(FontWeight::Bold);
    videoPlayerTitle_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    playerBar->AddChild(videoPlayerTitle_);
    auto playerClose = MakeIconButton("cc-video-player-close", "close", "", kIconButton, false, true);
    playerClose->SetTooltip(Tr("Close the video"));
    // Once the click is over: the button's pane goes with the video.
    playerClose->SetOnClick([this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([this]() { CloseVideoPlayer(); });
        else CloseVideoPlayer();
    });
    playerBar->AddChild(playerClose);
    videoPlayerPanel_->AddChild(playerBar);
    videoPlayer_ = CreateVideoPlayer("cc-video-player", 0, 0, 560, 315);
    videoPlayer_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0))
        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    videoPlayer_->size.width = CSSLayout::Dimension::Auto();
    videoPlayer_->size.height = CSSLayout::Dimension::Auto();
    VideoPlayerStyle playerStyle = VideoPlayerStyle::FromTheme(UltraCanvasTheme::Current(), videoPlayer_->GetStyle());
    playerStyle.showFullScreenButton = true;
    videoPlayer_->SetStyle(playerStyle);
    videoPlayer_->SetFollowTheme(true);
    videoPlayer_->onFullScreenRequested = [this](bool on) {
        // Once the player's event is over: it moves to another container.
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this, on]() { SetVideoFullScreen(on); });
    };
    videoPlayerPanel_->AddChild(videoPlayer_);
    videoPlayerPanel_->SetVisible(false);

    // ----- a video message: the camera over the field while it is recorded -----
    videoNotePanel_ = MakeRow("cc-video-note", 12);
    videoNotePanel_->SetPadding(10, 14, 10, 14);
    videoNotePanel_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    OnLook(videoNotePanel_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderTop(1, L().line);
    });
    videoRecorder_ = CreateVideoRecorder("cc-video-recorder", 0, 0, 360, 270);
    videoRecorder_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    videoRecorder_->size.width = CSSLayout::Dimension::Px(360);
    videoRecorder_->size.height = CSSLayout::Dimension::Px(270);
    // Its callbacks come from the camera's threads.
    videoRecorder_->onRecordStarted = [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this]() {
                videoNoteStartedMs_ = NowMs();
                videoNoteReady_ = false;
                videoNoteSend_->SetDisabled(true);
                videoNoteText_->SetText(Tr("Recording - press the red button again to stop."));
            });
    };
    videoRecorder_->onSaved = [this](const std::string& path) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this, path]() {
                videoNotePath_ = path;
                videoNoteSeconds_ = videoNoteStartedMs_ > 0 ? (NowMs() - videoNoteStartedMs_) / 1000.0 : 0.0;
                std::error_code ec;
                videoNoteReady_ = std::filesystem::is_regular_file(PathFromUtf8(path), ec);
                videoNoteSend_->SetDisabled(!videoNoteReady_);
                videoNoteText_->SetText(videoNoteReady_ ? TrF("Recorded {0} - send it, or record again.",
                                                              FormatDuration(videoNoteSeconds_))
                                                        : Tr("The recording could not be saved."));
                if (window_) window_->RequestRedraw();
            });
    };
    videoRecorder_->onError = [this](const std::string& message) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this, message]() { videoNoteText_->SetText(TrF("Camera: {0}", message)); });
    };
    videoNotePanel_->AddChild(videoRecorder_);
    auto videoNoteSide = std::make_shared<UltraCanvasContainer>("cc-video-note-side");
    videoNoteSide->layout.SetFlexColumn().SetFlexGap(10);
    videoNoteSide->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    videoNoteSide->AddChild(MakeLabel("cc-video-note-title", Tr("Video message"), 12.0f));
    videoNoteText_ = MakeLabel("cc-video-note-text", "", 10.0f, &Look::inkMuted);
    videoNoteText_->SetWrap(TextWrap::WrapWord);
    videoNoteSide->AddChild(videoNoteText_);
    auto videoNoteButtons = MakeRow("cc-video-note-buttons", 8);
    videoNoteSend_ = MakeIconButton("cc-video-note-send", "send", Tr("Send"), 96, true);
    videoNoteSend_->SetOnClick([this]() { SendVideoMessage(); });
    videoNoteButtons->AddChild(videoNoteSend_);
    auto videoNoteCancel = MakeIconButton("cc-video-note-cancel", "close", Tr("Cancel"), 104);
    videoNoteCancel->SetOnClick([this]() { CloseVideoRecorder(false); });
    videoNoteButtons->AddChild(videoNoteCancel);
    videoNoteSide->AddChild(videoNoteButtons);
    videoNotePanel_->AddChild(videoNoteSide);
    videoNotePanel_->SetVisible(false);
    pane->AddChild(videoNotePanel_);

    // ----- the composer: a rounded field with the send button inside -----
    auto inputRow = std::make_shared<UltraCanvasContainer>("cc-input-row");
    inputRow->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::End);
    inputRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    inputRow->SetPadding(10, 14, 10, 14);
    OnLook(inputRow, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderTop(1, L().line);
    });
    // The rounded field: the strip of what goes with the next message
    // (hidden while empty) over the row with the paperclip, the text and
    // the send button.
    auto composer = std::make_shared<UltraCanvasContainer>("cc-composer");
    composer->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    composer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    OnLook(composer, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().well);
        c.SetBorders(1.0f, L().line, 22.0f);
    });
    composer->SetPadding(5, 6, 5, 6);
    // Replying to a message, or changing one of ours: which, and a x.
    composerBar_ = MakeRow("cc-composer-bar", 8);
    composerBar_->SetPadding(4, 8, 0, 10);
    // The picture of the message replied to, when it has one.
    composerBarPicture_ = std::make_shared<UltraCanvasImageElement>("cc-composer-bar-picture", 0, 0,
                                                                    kReplyPicture, kReplyPicture);
    composerBarPicture_->SetFitMode(ImageFitMode::Cover);
    composerBarPicture_->SetBorderRadius(5.0f);
    composerBarPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    composerBarPicture_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kReplyPicture));
    composerBarPicture_->size.height = CSSLayout::Dimension::Px(static_cast<float>(kReplyPicture));
    composerBarPicture_->SetVisible(false);
    composerBar_->AddChild(composerBarPicture_);
    auto barWords = std::make_shared<UltraCanvasContainer>("cc-composer-bar-words");
    barWords->layout.SetFlexColumn().SetFlexGap(1);
    barWords->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    composerBarTitle_ = MakeLabel("cc-composer-bar-title", "", 9.5f, &Look::accent);
    composerBarTitle_->SetFontWeight(FontWeight::Bold);
    barWords->AddChild(composerBarTitle_);
    composerBarText_ = MakeLabel("cc-composer-bar-text", "", 9.5f, &Look::inkMuted);
    barWords->AddChild(composerBarText_);
    composerBar_->AddChild(barWords);
    auto barClose = MakeIconButton("cc-composer-bar-close", "close", "", kTileClose + 8, false, true);
    barClose->SetTooltip(Tr("Cancel (Escape)"));
    barClose->SetOnClick([this]() { ClearComposerMode(); });
    composerBar_->AddChild(barClose);
    composerBar_->SetVisible(false);
    composer->AddChild(composerBar_);
    attachmentStrip_ = std::make_shared<UltraCanvasContainer>("cc-attachments");
    attachmentStrip_->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(6)
        .SetFlexAlignItems(CSSLayout::AlignItems::Start);
    attachmentStrip_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    attachmentStrip_->SetPadding(4, 8, 0, 8);
    attachmentStrip_->SetVisible(false);
    composer->AddChild(attachmentStrip_);
    // A voice message being recorded: in place of the field.
    recordBar_ = MakeRow("cc-record-bar", 8);
    recordBar_->SetPadding(2, 4, 2, 8);
    recordBar_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto recordCancel = MakeIconButton("cc-record-cancel", "close", "", kIconButton, false, true);
    recordCancel->SetTooltip(Tr("Throw the recording away"));
    recordCancel->SetOnClick([this]() { FinishVoiceRecording(false); });
    recordBar_->AddChild(recordCancel);
    recordText_ = MakeLabel("cc-record-text", "", 11.0f, &Look::danger);
    recordText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    recordBar_->AddChild(recordText_);
    auto recordSend = MakeIconButton("cc-record-send", "send", "", kIconButton, true);
    recordSend->SetTooltip(Tr("Send the voice message"));
    recordSend->SetOnClick([this]() { FinishVoiceRecording(true); });
    recordBar_->AddChild(recordSend);
    recordBar_->SetVisible(false);
    composer->AddChild(recordBar_);
    // A phone's Select text: in place of the field, what to do with the words.
    selectBar_ = MakeRow("cc-select-bar", 8);
    selectBar_->SetPadding(2, 4, 2, 8);
    selectBar_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto selectHint = MakeLabel("cc-select-hint", Tr("Drag to choose"), 10.0f, &Look::inkMuted);
    selectHint->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    selectBar_->AddChild(selectHint);
    auto selectAll = MakeButton("cc-select-all", Tr("Select all"), 100);
    selectAll->SetOnClick([this]() {
        const int row = messages_->RowOfMessage(selectedTextId_);
        const std::string words = bubbles_->PaintedWords(messages_.get(), row);
        if (!words.empty()) SetMessageSelection(selectedTextId_, 0, static_cast<int>(words.size()));
    });
    selectBar_->AddChild(selectAll);
    auto selectCopy = MakeButton("cc-select-copy", Tr("Copy"), 90, true);
    selectCopy->SetOnClick([this]() {
        if (CopyMessageSelection()) EndSelectText();
    });
    selectBar_->AddChild(selectCopy);
    auto selectDone = MakeIconButton("cc-select-done", "close", "", kIconButton, false, true);
    selectDone->SetTooltip(Tr("Done"));
    selectDone->SetOnClick([this]() { EndSelectText(); });
    selectBar_->AddChild(selectDone);
    selectBar_->SetVisible(false);
    composer->AddChild(selectBar_);
    // Choosing messages: in place of the field, x, how many, and Forward or Copy.
    forwardBar_ = MakeRow("cc-forward-bar", 8);
    forwardBar_->SetPadding(2, 4, 2, 4);
    forwardBar_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto forwardCancel = MakeIconButton("cc-forward-cancel", "close", "", kIconButton, false, true);
    forwardCancel->SetTooltip(Tr("Stop choosing messages"));
    forwardCancel->SetOnClick([this]() { EndChoosing(); });
    forwardBar_->AddChild(forwardCancel);
    forwardCount_ = MakeLabel("cc-forward-count", "", 11.0f);
    forwardCount_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    forwardBar_->AddChild(forwardCount_);
    forwardGo_ = MakeIconButton("cc-forward-go", "forward", TrC("message", "Forward"), 120, true, false);
    forwardGo_->SetTooltip(Tr("Forward the messages chosen to other chats"));
    forwardGo_->SetOnClick([this]() { OpenForwardWindow(); });
    forwardBar_->AddChild(forwardGo_);
    copyGo_ = MakeIconButton("cc-copy-go", "copy", Tr("Copy"), 120, true, false);
    copyGo_->SetTooltip(Tr("Copy the words of the messages chosen"));
    copyGo_->SetOnClick([this]() { CopyChosenMessages(); });
    copyGo_->SetVisible(false);
    forwardBar_->AddChild(copyGo_);
    forwardBar_->SetVisible(false);
    composer->AddChild(forwardBar_);
    auto composerRow = std::make_shared<UltraCanvasContainer>("cc-composer-row");
    composerRow_ = composerRow;
    composerRow->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::End);
    composerRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // The + first: the features put behind it (Settings > Display >
    // Feature icons), then those in the field.
    plus_ = MakeIconButton("cc-plus", "plus", "", kIconButton);
    plus_->SetTooltip(Tr("More: pictures, screenshots, places and more"));
    plus_->SetOnClick([this]() { OpenFeatureMenu(); });
    composerRow->AddChild(plus_);
    attach_ = MakeIconButton("cc-attach", "attach", "", kIconButton);
    attach_->SetTooltip(Tr("Send a picture, a video or a file"));
    attach_->SetDisabled(true);
    attach_->SetOnClick([this]() { AttachFile(); });
    composerRow->AddChild(attach_);
    screenshot_ = MakeIconButton("cc-screenshot", "screenshot", "", kIconButton);
    screenshot_->SetTooltip(Tr("Insert a screenshot: choose a window or drag an area"));
    screenshot_->SetDisabled(true);
    screenshot_->SetOnClick([this]() { TakeScreenshot(); });
    composerRow->AddChild(screenshot_);
    // Smileys & stickers: the face opens the set chosen last, the narrow
    // arrow beside it lists the sets
    emoji_ = MakeIconButton("cc-emoji", "smile", "", kIconButton);
    emoji_->SetTooltip(Tr("Smileys & stickers"));
    emoji_->SetOnClick([this]() { OpenEmojiGrid(); });
    composerRow->AddChild(emoji_);
    emojiSets_ = MakeIconButton("cc-emoji-sets", "chevron-down", "", 16);
    emojiSets_->SetIconSize(12, 12);
    emojiSets_->GetStyle().cornerRadius = 6.0f;
    emojiSets_->SetTooltip(Tr("Choose the smileys or stickers"));
    emojiSets_->SetOnClick([this]() { OpenEmojiSets(); });
    composerRow->AddChild(emojiSets_);
    emojiPicker_.onEmoji = [this](const std::string& emoji) { InsertIntoMessage(emoji); };
    emojiPicker_.onSticker = [this](const std::string& path) { StageSticker(path); };
    emojiPicker_.onSetChosen = [this](const std::string& key) {
        settings_.emojiSet = key;
        settings_.Save();
    };
    location_ = MakeIconButton("cc-location", "location", "", kIconButton);
    location_->SetTooltip(Tr("Insert a location (OpenStreetMap)"));
    location_->SetOnClick([this]() { OpenLocation(); });
    composerRow->AddChild(location_);
    auto composerText = std::make_shared<ComposerTextArea>("cc-input", 0, 0, 300, kInputHeight);
    input_ = composerText;
    input_->SetEditingMode(TextAreaEditingMode::PlainText);
    input_->SetWordWrap(true);
    input_->SetShowLineNumbers(false);
    input_->SetFontSize(11.0f);
    // Centred on the buttons while it is one row; taller, it sets the row's
    // height and the buttons stay at the bottom, by the last line.
    input_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Center);
    OnLook(input_, [](UltraCanvasTextArea& area) {
        TextAreaStyle st = area.GetStyle();
        st.backgroundColor = L().well;
        st.borderColor = Colors::Transparent;
        st.fontColor = L().ink;
        st.placeholderColor = L().inkFaint;
        st.cursorColor = L().ink;
        st.selectionColor = Color(L().accent.r, L().accent.g, L().accent.b, 90);
        st.currentLineHighlightColor = Colors::Transparent;
        area.SetStyle(st);
        area.SetBackgroundColor(L().well);
        area.SetBorders(0, Colors::Transparent);
    });
    // Enter sends; Shift+Enter is left to the text area, which breaks the
    // line - or, as the Settings window may say, Ctrl+Enter sends and Enter
    // is the text area's. Ctrl+V (Shift+Insert) with a picture or a file on
    // the clipboard puts it in the strip; with text, the area pastes it as usual.
    input_->onBeforeKeyDown = [this](const UCEvent& e) {
        // Escape gives up a reply or an edit.
        if (e.virtualKey == UCKeys::Escape && (!replyTo_.messageId.empty() || !editing_.clientMessageId.empty())) {
            ClearComposerMode();
            return true;
        }
        // Up with nothing written goes to our last message, to change it.
        if (e.virtualKey == UCKeys::Up && !e.shift && !e.ctrl && !e.alt && !e.meta && EditLastMessage()) return true;
        const bool enter = e.virtualKey == UCKeys::Return || e.virtualKey == UCKeys::NumPadEnter;
        const bool sends = settings_.ctrlEnterSends ? (e.ctrl && !e.shift && !e.alt) : !e.shift;
        if (enter && sends) {
            SendCurrentMessage();
            return true;
        }
        const bool paste = (e.virtualKey == UCKeys::V && e.ctrl && !e.shift && !e.alt) ||
                           (e.virtualKey == UCKeys::Insert && e.shift && !e.ctrl && !e.alt);
        return paste && PasteAttachment();
    };
    std::weak_ptr<ComposerTextArea> fitText = composerText;
    input_->SetOnTextChanged([this, fitText](const std::string& text) {
        if (auto area = fitText.lock()) area->FitToText();
        if (compact_) UpdateSendButton();
        if (settingComposerText_ || activeConversation_.empty() || text.empty() || !settings_.sendTyping) return;
        const int64_t now = NowMs();
        if (now - lastTypingSentMs_ < kTypingResendMs) return;
        lastTypingSentMs_ = now;
        UltraIM_SetTyping(activeProvider_, activeConversation_, true);
    });
    composerRow->AddChild(input_);
    recordVideo_ = MakeIconButton("cc-record-video", "video-message", "", kIconButton);
    recordVideo_->SetTooltip(Tr("Record a video message"));
    recordVideo_->SetDisabled(true);
    recordVideo_->SetOnClick([this]() { OpenVideoRecorder(); });
    composerRow->AddChild(recordVideo_);
    recordVoice_ = MakeIconButton("cc-record-voice", "mic", "", kIconButton);
    recordVoice_->SetTooltip(Tr("Record a voice message"));
    recordVoice_->SetDisabled(true);
    recordVoice_->SetOnClick([this]() { StartVoiceRecording(); });
    composerRow->AddChild(recordVoice_);
    send_ = MakeIconButton("cc-send", "send", "", kIconButton, true);
    send_->SetOnClick([this]() { SendCurrentMessage(); });
    composerRow->AddChild(send_);
    composer->AddChild(composerRow);
    inputRow->AddChild(composer);
    ApplyFeatureIcons();
    pane->AddChild(inputRow);
    inputRow_ = inputRow;
    pane->AddChild(BuildRequestBar());
    return pane;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildChatView() {
    chatView_ = std::make_shared<UltraCanvasContainer>("cc-chat");
    chatView_->SetVisible(false);          // until the ID is open (ShowChatView)
    chatView_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    chatView_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // ----- the call bar (hidden without a call) -----
    callBar_ = MakeRow("cc-call-bar");
    callBar_->SetPadding(8, 14, 8, 14);
    OnLook(callBar_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().callBar);
        c.SetBorderBottom(1, L().line);
    });
    callText_ = MakeLabel("cc-call-text", "", 11.0f);
    callText_->SetFontWeight(FontWeight::Bold);
    callText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    callText_->SetWrap(TextWrap::WrapNone);     // cut with "...", never the buttons pushed out
    callBar_->AddChild(callText_);
    callAccept_ = MakeIconButton("cc-call-accept", "accept", Tr("Accept"), 96, true);
    callAccept_->SetOnClick([this]() { AcceptCall(); });
    callBar_->AddChild(callAccept_);
    callShare_ = MakeIconButton("cc-call-share", "share-screen", Tr("Share screen"), 140, false, false);
    callShare_->SetOnClick([this]() { OpenShareMenu(); });
    callShare_->SetVisible(false);
    callBar_->AddChild(callShare_);
    callCamera_ = MakeIconButton("cc-call-camera", "video", Tr("Camera off"), 116, false, false);
    callCamera_->SetOnClick([this]() { ToggleCamera(); });
    callBar_->AddChild(callCamera_);
    callMute_ = MakeIconButton("cc-call-mute", "mic", Tr("Mute"), 86, false, false);
    callMute_->SetOnClick([this]() { ToggleMute(); });
    callBar_->AddChild(callMute_);
    callEnd_ = MakeIconButton("cc-call-end", "hangup", Tr("Hang up"), 104, true);
    OnLook(callEnd_, [](UltraCanvasButton& b) {
        ButtonStyle st = b.GetStyle();
        st.normalColor = L().danger;
        st.hoverColor = Darker(L().danger, 24);
        st.pressedColor = Darker(L().danger, 40);
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = InkOn(L().danger);
        b.SetStyle(st);
    });
    callEnd_->SetOnClick([this]() { EndCall(); });
    callBar_->AddChild(callEnd_);
    callBar_->SetVisible(false);
    chatView_->AddChild(callBar_);
    // Under it, while the call has no microphone or no speaker - none would
    // open, or the headset was unplugged: across the window, whatever the
    // name and the buttons above leave, with the way back.
    callWarning_ = MakeRow("cc-call-warning", 10);
    callWarning_->SetPadding(5, 14, 5, 14);
    callWarning_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
    OnLook(callWarning_, [](UltraCanvasContainer& c) { c.SetBackgroundColor(L().danger); });
    callWarningText_ = MakeLabel("cc-call-warning-text", "", 11.0f);
    callWarningText_->SetFontWeight(FontWeight::Bold);
    callWarningText_->SetWrap(TextWrap::WrapWord);
    callWarningText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    OnLook(callWarningText_, [](UltraCanvasLabel& label) { label.SetTextColor(InkOn(L().danger)); });
    callWarning_->AddChild(callWarningText_);
    auto lookAgain = MakeButton("cc-call-devices-again", Tr("Look for devices again"), 200);
    lookAgain->SetOnClick([this]() { ApplyCallSettings(); });
    callWarning_->AddChild(lookAgain);
    callWarning_->SetVisible(false);
    chatView_->AddChild(callWarning_);

    // ----- the pictures of a video call (hidden otherwise) -----
    videoPanel_ = MakeRow("cc-video-panel", 10);
    videoPanel_->SetPadding(10, 12, 10, 12);
    videoPanel_->SetBackgroundColor(Color(16, 16, 20, 255));
    videoPanel_->layout.SetFlexAlignItems(CSSLayout::AlignItems::End);
    videoPanel_->size.height = CSSLayout::Dimension::Px(kVideoPanelHeight);
    videoPanel_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(kVideoPanelHeight));
    remoteVideo_ = std::make_shared<UltraCanvasVideoTile>("cc-remote-video", 0, 0, 400, 310);
    remoteVideo_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    VideoTileStyle remoteStyle;
    remoteStyle.cornerRadius = 6.0f;
    remoteStyle.captionFontSize = 12.0f;
    remoteVideo_->SetStyle(remoteStyle);
    // A double-click: the picture across the whole window, and back.
    remoteVideo_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDoubleClick || event.button != UCMouseButton::Left) return false;
        if (!remotePictures_ && !callFullWindow_) return false;
        SetCallFullWindow(!callFullWindow_);
        return true;
    };
    videoPanel_->AddChild(remoteVideo_);
    selfVideo_ = std::make_shared<UltraCanvasVideoTile>("cc-self-video", 0, 0, 192, 144);
    selfVideo_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    selfVideo_->SetMirrored(true);
    selfVideo_->SetFit(VideoTileFit::Cover);
    VideoTileStyle selfStyle;
    selfStyle.cornerRadius = 6.0f;
    selfStyle.captionFontSize = 10.0f;
    selfStyle.borderColor = Color(90, 90, 100, 255);
    selfStyle.borderWidth = 1.0f;
    selfVideo_->SetStyle(selfStyle);
    videoPanel_->AddChild(selfVideo_);
    videoPanel_->SetVisible(false);
    chatView_->AddChild(videoPanel_);
    // Escape, wherever the focus is, brings the chat back.
    window_->InstallEventFilter("cc-call-full-window", [this](const UCEvent& event) {
        if (!callFullWindow_ || event.type != UCEventType::KeyDown || event.virtualKey != UCKeys::Escape) return false;
        SetCallFullWindow(false);
        return true;
    }, {UCEventType::KeyDown});

    auto body = std::make_shared<UltraCanvasContainer>("cc-chat-body");
    body->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    chatBody_ = body;
    body->AddChild(BuildSidebar());
    body->AddChild(BuildConversationPane());
    chatView_->AddChild(body);

    status_ = MakeLabel("cc-status", "", 9.0f, &Look::inkMuted);
    status_->SetMargin(3, 14, 5, 14);
    chatView_->AddChild(status_);
    return chatView_;
}

void ChatCubeWindow::ShowSignInPage() {
    CloseIdWindow();                    // the page is shown here now
    termsPage_->Hide();
    if (chatView_) chatView_->SetVisible(false);
    if (connectingPage_) connectingPage_->SetVisible(false);
    if (signInPage_) signInPage_->SetVisible(true);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ShowConnectingPage(bool failed) {
    const std::string host = RelayHost(settings_.relayServer);
    connectingTitle_->SetText(failed ? Tr("Could not connect") : Tr("Connecting\xE2\x80\xA6"));
    connectingRelay_->SetText(host.empty() ? Tr("the local network") : host);
    connectingButtons_->SetVisible(failed);
    termsPage_->Hide();
    if (chatView_) chatView_->SetVisible(false);
    if (signInPage_) signInPage_->SetVisible(false);
    connectingPage_->SetVisible(true);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ShowChatView() {
    // (Connected again while the terms are read: they stay until answered.)
    if (termsPage_->IsVisible() && termsPage_->GetReason() != ChatCubeTermsPage::Reason::NewId) return;
    termsPage_->Hide();
    if (signInPage_ && !IdWindowOpen()) signInPage_->SetVisible(false);
    if (connectingPage_) connectingPage_->SetVisible(false);
    if (chatView_) chatView_->SetVisible(true);
    if (window_) window_->RequestRedraw();
}

bool ChatCubeWindow::HasOtherMessengers() const {
    for (const auto& network : Networks()) {
        if (network.first.empty() || network.first == providerId_) continue;
        UltraIMProviderInfo info;
        if (NetworkConnected(network.first) ||
            (UltraIM_GetProviderInfo(network.first, info) && info.hasStoredSession))
            return true;
    }
    return false;
}

void ChatCubeWindow::ShowChatsWithoutId() {
    withoutId_ = true;
    ShowMyId();
    ShowChatView();
    RefreshConversations();
    UpdateBanner();
}

bool ChatCubeWindow::IdWindowOpen() const {
    return idWindow_ && !idClosed_;
}

bool ChatCubeWindow::OpenIdWindow() {
    // A phone shows one thing at a time: the page itself, with its way back.
    if (!window_ || kMobileDevice) return false;
    if (IdWindowOpen()) return true;
    CloseIdWindow();
    WindowConfig wc;
    wc.title = "ChatCube ID - ChatCube";
    // As wide as the form; as tall as its step, which the window follows by
    // itself (a QR code makes it taller, the next step shorter).
    wc.width = static_cast<int>(kFormWidth) + 48 + 2 * kIdWindowMargin;
    wc.minWidth = wc.maxWidth = wc.width;
    wc.height = 300;
    wc.minHeight = 120;
    wc.autoResizeToContent = true;
    wc.resizable = false;
    wc.minimizable = false;
    wc.maximizable = false;
    wc.type = WindowType::Dialog;
    wc.backgroundColor = L().ground;
    // Over the main window, centred on it and on its monitor (Create does
    // that for a window with a parent) - not modal: the chats go on behind it.
    wc.parentWindow = window_.get();
    idWindow_ = CreateWindow(wc);
    if (!idWindow_ || !idWindow_->IsCreated()) {
        idWindow_.reset();
        return false;
    }
    idClosed_ = false;
    OnLook(idWindow_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
    idWindow_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    for (const auto& element : signInFrame_) element->SetVisible(false);
    signInPage_->SetPadding(kIdWindowMargin);
    signInPage_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);    // the window grows with it
    signInPage_->SetVisible(true);
    idWindow_->AddChild(signInPage_);
    FitSignInPage(wc.width);
    // Its x and Escape are Cancel: what was started ends with the window -
    // but a recovery by the phone number, which goes on without it.
    idWindow_->onWindowClosed = [this]() {
        if (idClosed_) return;
        ForgetSignInForm();
        TakeSignInPageHome();
        UpdateSignInForm();
        UpdateBanner();
    };
    idWindow_->eventCallback = [this](const UCEvent& event) {
        if (event.type != UCEventType::KeyUp || event.virtualKey != UCKeys::Escape) return false;
        LeaveSignInForm();
        return true;
    };
    return true;
}

void ChatCubeWindow::TakeSignInPageHome() {
    idClosed_ = true;
    if (!signInPage_ || !window_) return;
    if (idWindow_) idWindow_->RemoveChild(signInPage_);
    signInPage_->SetVisible(false);
    signInPage_->SetPadding(0);
    signInPage_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    for (const auto& element : signInFrame_) element->SetVisible(true);
    window_->AddChild(signInPage_);
    FitSignInPage(window_->GetWidth());
}

void ChatCubeWindow::CloseIdWindow() {
    if (!idWindow_) return;
    std::shared_ptr<UltraCanvasWindow> old = std::move(idWindow_);
    if (!idClosed_) {
        old->RemoveChild(signInPage_);
        TakeSignInPageHome();
        old->Close();
    }
    // Closed from one of its own buttons, the window is still handling that
    // click: it is let go once the click is over.
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
}

void ChatCubeWindow::FitSignInPage(int windowWidth) {
    // The card and its texts: as wide as the window has room for.
    if (!signInPage_ || windowWidth <= 0) return;
    FitRule rule;
    rule.column = kFormWidth + 48;
    rule.wideFrom = kFormWidth - 40;                       // a field, the card, a text
    rule.partFrom = (kFormWidth - 8) / 2 - 20;             // half a row: a password field
    const float room = static_cast<float>(windowWidth - 2 * kSignInMargin);
    FitWidths(*signInPage_, std::max(0.0f, rule.column - room), rule, signInWidths_);
    signInPage_->InvalidateLayout();
}

void ChatCubeWindow::UpdateLayoutMode(int windowWidth) {
    if (windowWidth <= 0) return;
    layoutWidth_ = windowWidth;
    if (!IdWindowOpen()) FitSignInPage(windowWidth);
    FitCallBar();
    if (termsPage_) termsPage_->Layout(windowWidth);
    const bool compact = windowWidth < kCompactWidth;
    if (compact == compact_ && sidebar_) {
        return;
    }
    compact_ = compact;
    // Made compact with a conversation open: it stays in sight.
    compactShowsChat_ = compact && !activeConversation_.empty();
    sidebarPage_ = SidebarPage::Chats;
    searchOpen_ = false;
    if (!compact) sheet_.Close();
    ApplyCompactPanes();
    ApplySidebarPage();
    ApplySearchRow();
    ApplyFeatureIcons();
    RenderStatus();
    // The rows a finger's height on a phone.
    if (conversationList_) conversationList_->SetRowHeight(compact ? kPhoneListRow : kListRow);
    // A phone's composer: "Message"; the keys are a keyboard's.
    UpdateComposerPlaceholder();
}

void ChatCubeWindow::ApplyCompactPanes() {
    if (!sidebar_ || !pane_) return;
    if (!compact_) {
        // Side by side: the sidebar at its width, the conversation beside it.
        sidebar_->size.width = CSSLayout::Dimension::Px(kSidebarWidth);
        sidebar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        sidebar_->SetVisible(true);
        pane_->SetVisible(true);
        if (back_) back_->SetVisible(false);
    } else {
        // One at a time, the one shown across the whole window.
        const bool chat = compactShowsChat_ && !activeConversation_.empty();
        sidebar_->size.width = CSSLayout::Dimension::Auto();
        sidebar_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        sidebar_->SetVisible(!chat);
        pane_->SetVisible(chat);
        if (back_) back_->SetVisible(true);
    }
    if (searchToggle_) searchToggle_->SetVisible(compact_);
    sidebar_->InvalidateLayout();
    pane_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ShowConversationList() {
    if (!compact_ || !compactShowsChat_) return;
    // What the conversation had under way stays with it, as when another is
    // opened; it is still the active one, shown again by a tap on its row.
    FinishVoiceRecording(false);
    CloseVideoRecorder(false);
    CloseVideoPlayer();
    compactShowsChat_ = false;
    ApplyCompactPanes();
}

void ChatCubeWindow::ShowSidebarPage(SidebarPage page) {
    if (!compact_) return;
    if (page == SidebarPage::Me) UpdateMePage();
    if (page == SidebarPage::NewChat || page == SidebarPage::Messengers) UpdateMessengerList();
    // Out of New chat: a group begun there is given up, the field emptied.
    if (sidebarPage_ == SidebarPage::NewChat && page != SidebarPage::NewChat && groupFormShown_) ShowGroupForm(false);
    sidebarPage_ = page;
    ApplySidebarPage();
    // (New chat does not focus the field: the keyboard would cover the page.)
}

void ChatCubeWindow::UpdateChatsEmpty() {
    if (!chatsEmpty_ || !conversations_ || !conversationList_) return;
    const bool chatsPage = !compact_ || sidebarPage_ == SidebarPage::Chats;
    const bool empty = chatsPage && chatsFetched_ && conversations_->Conversations().empty();
    if (empty) {
        // Chats there are, all hidden: by the search, or by the messengers'
        // switches (the list shows the chats of those switched on).
        const bool filtered = !conversations_->All().empty();
        chatsEmptyTitle_->SetText(filtered ? Tr("No chats match") : Tr("No chats yet"));
        chatsEmptyText_->SetText(filtered ? Tr("Change the search, or the messengers chosen.")
                                 : compact_ ? Tr("Use the pencil at the top to add someone by their ChatCube ID, "
                                                 "or to start a group.")
                                            : Tr("Add someone by their ChatCube ID above, or start a group."));
        // A phone's Chats page has no add row: the button opens New chat.
        chatsEmptyNew_->SetVisible(compact_ && !filtered);
        // Side by side, the chat pane beside shows the cube already.
        chatsEmptyLogo_->SetVisible(compact_);
    }
    if (chatsEmpty_->IsVisible() != empty) chatsEmpty_->SetVisible(empty);
    const bool list = chatsPage && !empty;
    if (conversationList_->IsVisible() != list) conversationList_->SetVisible(list);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ApplySidebarPage() {
    if (!sidebar_) return;
    const bool phone = compact_;
    const SidebarPage page = sidebarPage_;
    const bool chats = !phone || page == SidebarPage::Chats;
    const bool newChat = phone && page == SidebarPage::NewChat;
    const auto show = [](const auto& element, bool visible) {
        if (element && element->IsVisible() != visible) element->SetVisible(visible);
    };
    // Side by side: the desktop's column, every part where it always was.
    show(idRow_, !phone);
    show(phoneBar_, phone && page == SidebarPage::Chats);
    show(chatSearch_, phone && page == SidebarPage::Chats && chatSearchOpen_);
    show(banner_, chats && bannerText_ && !bannerText_->GetText().empty() &&
                      (phone || !ownProblem_.empty() || WithoutId() || bannerAsksEmail_));
    show(pageHeader_, phone && page != SidebarPage::Chats);
    show(mePage_, phone && page == SidebarPage::Me);
    show(newChatCaption_, newChat);
    show(addRow_, !phone || newChat);
    show(newChatHint_, newChat);
    show(doors_, !phone || newChat);
    // On a phone the messengers to add are rows of their own (messengerList_),
    // and the group's button is a row too.
    show(addMessenger_, !phone && addMessengerShown_);
    if (newGroup_) {
        newGroup_->layoutItem.SetFlexGrow(phone ? 1 : 0);
        newGroup_->size.height = CSSLayout::Dimension::Px(phone ? 48 : kIconButton);
        newGroup_->SetTextAlign(phone ? TextAlignment::Left : TextAlignment::Center);
        if (phone) newGroup_->SetPadding(0, 14, 0, 14);
        else newGroup_->SetPadding(4, 8, 4, 8);   // a button's own
        if (!groupFormShown_) newGroup_->SetText(phone ? Tr("New group") : Tr("Group"));
    }
    show(groupForm_, groupFormShown_ && (!phone || newChat));
    show(networkRows_, networkRowsShown_ && (!phone || page == SidebarPage::Messengers));
    const bool listsMessengers = phone && (newChat || page == SidebarPage::Messengers) && !messengerListIds_.empty();
    show(messengerCaption_, listsMessengers);
    show(messengerList_, listsMessengers);
    show(nearbyBox_, nearbyShown_ && (!phone || newChat));
    show(publicBox_, publicShown_ && (!phone || newChat));
    show(conversationList_, chats);
    UpdateChatsEmpty();                    // or the hint in the list's place
    if (pageTitle_ && pageBack_) {
        switch (page) {
            case SidebarPage::Me:
                pageTitle_->SetText(Tr("Me"));
                pageBack_->SetText(Tr("Chats"));
                pageBack_->SetIcon(IconPath("back"));
                break;
            case SidebarPage::NewChat:
                pageTitle_->SetText(Tr("New chat"));
                pageBack_->SetText(Tr("Cancel"));
                pageBack_->SetIcon(std::string());
                break;
            case SidebarPage::Messengers:
                pageTitle_->SetText(Tr("Messengers"));
                pageBack_->SetText(Tr("Me"));
                pageBack_->SetIcon(IconPath("back"));
                break;
            case SidebarPage::Chats:
                break;
        }
    }
    // A page that is not the chats has the column's height for its own: it scrolls, the list does not.
    if (sidebar_) {
        ContainerStyle st = sidebar_->GetContainerStyle();
        const bool scrolls = phone && page != SidebarPage::Chats;
        if (st.autoShowScrollbars != scrolls) {
            st.autoShowScrollbars = scrolls;
            st.autoShowHorizontalScrollbar = false;
            sidebar_->SetContainerStyle(st);
        }
        sidebar_->InvalidateLayout();
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::UpdateMePage() {
    if (meName_) meName_->SetText(myName_.empty() ? Tr("My ChatCube") : myName_);
    if (meMessengers_) {
        int signedIn = 0;
        for (const auto& network : Networks()) {
            if (network.first != providerId_ && NetworkConnected(network.first)) ++signedIn;
        }
        meMessengers_->SetText(signedIn == 0   ? Tr("Messengers")
                               : signedIn == 1 ? Tr("Messengers: 1 signed in")
                                               : TrF("Messengers: {0} signed in", std::to_string(signedIn)));
    }
}

void ChatCubeWindow::UpdateMessengerList() {
    if (!messengerList_) return;
    std::vector<std::pair<std::string, std::string>> toAdd;    // provider id, name
    for (const auto& network : Networks()) {
        if (network.first == providerId_ || !NetworkAvailable(network.first) || NetworkConnected(network.first)) continue;
        toAdd.emplace_back(network.first, network.second);
    }
    std::vector<std::string> ids;
    for (const auto& n : toAdd) ids.push_back(n.first);
    if (ids == messengerListIds_) return;
    messengerListIds_ = ids;
    messengerList_->ClearChildren();
    for (const auto& [id, name] : toAdd) {
        auto row = MakeIconButton("cc-messenger-" + id, id, name, 200, false, true);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        row->size.height = CSSLayout::Dimension::Px(48);
        row->SetTextAlign(TextAlignment::Left);
        row->SetIconSize(20, 20);
        row->SetIconSpacing(14);
        row->SetPadding(0, 14, 0, 14);
        row->GetStyle().fontSize = 11.5f;
        row->SetTooltip(TrF("Sign in to {0}", name));
        const std::string providerId = id;
        // After the tap: the sign-in opens a window.
        row->SetOnClick([this, providerId]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, providerId, alive = std::weak_ptr<bool>(alive_)]() {
                    if (auto a = alive.lock(); a && *a) AddMessenger(providerId);
                });
            }
        });
        messengerList_->AddChild(row);
    }
    ApplySidebarPage();
}

void ChatCubeWindow::UpdateBanner() {
    if (!banner_) return;
    // ChatCube's own state while it is not connected: why, once it could not
    // - and what it does about it, on a phone (ApplySidebarPage): that has
    // no status line for it.
    std::string text;
    const bool notListed = ownNotListed_ && !ownProblem_.empty();
    const bool deleted = ownDeleted_ && !ownProblem_.empty();
    const bool withoutId = WithoutId();
    // Asked for by its phone number, the ID is on its way: when it comes.
    UltraIMPendingRecovery pending;
    const bool waits = (withoutId || notListed) && RecoveryWaits(pending);
    if (waits) {
        text = WaitingRecoveryText(pending);
    } else if (withoutId) {
        text = Tr("There is no ChatCube ID on this device. Your other messengers work without one.");
    } else if (notListed) {
        text = NotListedText();
    } else if (deleted) {
        text = Tr("Your ChatCube ID was deleted at the relay, by the link that was e-mailed to you. Your chats are "
                  "still on this device.");
    } else if (!ownProblem_.empty()) {
        text = TrF("ChatCube is not connected and tries again by itself: {0}", ownProblem_);
    } else {
        const auto own = providerStatus_.find(providerId_);
        if (own != providerStatus_.end() && !own->second.empty() && own->second != Tr("connected"))
            text = TrF("Not connected: {0}", own->second);
    }
    bannerAsksEmail_ = text.empty() && emailWaits_;
    if (bannerAsksEmail_) {
        text = emailToConfirm_.empty()
                   ? Tr("You can chat once your ChatCube ID has a confirmed e-mail address. Give yours in Edit profile.")
               : emailLinkFailed_
                   ? TrF("You can chat once your e-mail address is confirmed, but the e-mail to {0} could not be sent. "
                         "Check the address, or send it again.", emailToConfirm_)
                   : TrF("You can chat once your e-mail address is confirmed: open the link in the e-mail we sent to "
                         "{0}. No e-mail? Look in the spam folder too.", emailToConfirm_);
    }
    bannerSend_->SetVisible(bannerAsksEmail_ && !emailToConfirm_.empty());
    bannerProfile_->SetVisible(bannerAsksEmail_);
    bannerRetry_->SetVisible(!ownProblem_.empty() && !notListed && !withoutId && !deleted);
    bannerDelete_->SetVisible(deleted);
    bannerLink_->SetVisible(notListed || withoutId);
    bannerRecover_->SetVisible(notListed || withoutId);
    bannerNew_->SetVisible(withoutId && !waits);
    bannerRetry_->SetDisabled(signingIn_);
    if (bannerText_->GetText() == text) return;
    bannerText_->SetText(text);
    banner_->InvalidateLayout();
    ApplySidebarPage();
}

void ChatCubeWindow::ApplySearchRow() {
    if (!searchRow_) return;
    const bool open = !activeConversation_.empty() && (!compact_ || searchOpen_);
    // A phone's row too narrow for all of it: the kinds go to a second line.
    searchRow_->layout.SetFlexWrap(compact_ ? CSSLayout::FlexWrap::Wrap : CSSLayout::FlexWrap::NoWrap);
    if (searchInput_) {
        searchInput_->layoutItem.SetFlexBasis(compact_ ? CSSLayout::Dimension::Pct(100)
                                                       : CSSLayout::Dimension::Auto());
    }
    searchRow_->SetVisible(open);
    searchRow_->InvalidateLayout();
    if (searchToggle_) searchToggle_->SetVisible(compact_);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ToggleSearchRow() {
    if (activeConversation_.empty()) return;
    searchOpen_ = !searchOpen_;
    // Closed: the whole chat again.
    if (!searchOpen_) ClearSearch(true);
    ApplySearchRow();
    if (searchOpen_ && searchInput_) searchInput_->SetFocus(true);
}

void ChatCubeWindow::ToggleChatSearch() {
    chatSearchOpen_ = !chatSearchOpen_;
    if (!chatSearchOpen_ && chatSearch_) {
        chatSearch_->SetText("");
        if (conversations_) {
            fillingList_ = true;
            conversations_->SetTextFilter(std::string());
            SelectActiveRow();
            fillingList_ = false;
        }
    }
    ApplySidebarPage();
    if (chatSearchOpen_ && chatSearch_) chatSearch_->SetFocus(true);
}

bool ChatCubeWindow::OpenAsSheet(UltraCanvasMenu& menu, const std::string& title, MenuSheet::Style style) {
    if (!compact_ || !window_) return false;
    sheet_.Open(*window_, menu.GetItems(), title, style);
    return true;
}

void ChatCubeWindow::UpdateSendButton() {
    if (!send_ || !recordVoice_) return;
    if (!compact_) {
        send_->SetVisible(true);
        recordVoice_->SetVisible(PlaceOf(Feature::VoiceMessage) == FeaturePlace::Field);
        return;
    }
    const bool hasText = input_ && !Trim(input_->GetText()).empty();
    const bool sends = hasText || !staged_.empty() || PlaceOf(Feature::VoiceMessage) != FeaturePlace::Field;
    if (send_->IsVisible() == sends && recordVoice_->IsVisible() == !sends) return;
    send_->SetVisible(sends);
    recordVoice_->SetVisible(!sends);
    if (composerRow_) composerRow_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

FeaturePlace ChatCubeWindow::PlaceOf(Feature feature) const {
    FeaturePlace place = settings_.features.Get(feature);
    // A screenshot where this system takes none: not offered anywhere
    if (feature == Feature::Screenshot && !UltraCanvasDesktopShell::CanCaptureScreen()) return FeaturePlace::Off;
    if (!compact_ || place == FeaturePlace::Off) return place;
    // A phone's field: the smileys and the microphone; the rest behind the +.
    return feature == Feature::Emoji || feature == Feature::VoiceMessage ? FeaturePlace::Field : FeaturePlace::Menu;
}

bool ChatCubeWindow::HaveMediaPermission(bool camera, std::function<void()> retry) {
#if defined(__ANDROID__)
    // Each permission the system's own way: the prompt the first time,
    // remembered after (the manifest declares both, android/AndroidManifest.xml).
    const char* needed = nullptr;
    if (!AndroidPermissions::IsGranted(AndroidPermissions::RecordAudio)) needed = AndroidPermissions::RecordAudio;
    else if (camera && !AndroidPermissions::IsGranted(AndroidPermissions::Camera)) needed = AndroidPermissions::Camera;
    if (!needed) return true;
    const bool asksCamera = needed == AndroidPermissions::Camera;
    AndroidPermissions::Request(needed, [this, asksCamera, retry](bool granted) {
        if (granted) {
            if (retry) retry();    // asks for the next one, if there is one
        } else {
            SetStatus(asksCamera ? Tr("ChatCube may not use the camera: allow it in the system's settings for ChatCube.")
                                 : Tr("ChatCube may not use the microphone: allow it in the system's settings for ChatCube."));
        }
    });
    return false;
#else
    (void)camera;
    (void)retry;
    return true;
#endif
}

bool ChatCubeWindow::NetworkAvailable(const std::string& providerId) const {
    if (providerId.empty()) return false;
    if (UltraIM_HasProvider(providerId)) return true;     // registered (or loaded) already
    const std::vector<std::string> modules = UltraIM_ListProviderModules();
    return std::find(modules.begin(), modules.end(), providerId) != modules.end();
}

void ChatCubeWindow::SetStatus(const std::string& text) {
    actionStatus_ = text;
    RenderStatus();
}

void ChatCubeWindow::SetProviderStatus(const std::string& providerId, const std::string& text) {
    if (text.empty()) providerStatus_.erase(providerId);
    else providerStatus_[providerId] = text;
    RenderStatus();
    // Under the form too, while that network signs in in the account
    // window; and where its row stands, as the tooltip of the row's arrow.
    if (!accountNetwork_.empty() && providerId == accountNetwork_) SetAccountStatus(text);
    for (NetworkRow& row : networkRowList_) {
        if (row.providerId == providerId && row.more)
            row.more->SetTooltip(text.empty() ? NetworkName(providerId) : TrF("{0}: {1}", NetworkName(providerId), text));
    }
}

void ChatCubeWindow::SetAccountStatus(const std::string& text) {
    if (!accountStatus_) return;
    accountStatus_->SetText(text);
    accountStatus_->SetVisible(!text.empty());
    if (accountWindow_ && !accountClosed_) accountWindow_->RequestRedraw();
}

void ChatCubeWindow::SetFormStatus(const std::string& text) {
    SetStatus(text);
    SetAccountStatus(text);
}

std::vector<std::pair<std::string, const char*>> ChatCubeWindow::Networks() const {
    return {{providerId_, "ChatCube"}, {matrixProviderId_, "Matrix"}, {telegramProviderId_, "Telegram"},
            {mastodonProviderId_, "Mastodon"}, {mattermost_.providerId, "Mattermost"}, {zulip_.providerId, "Zulip"},
            {signalProviderId_, "Signal"}, {xmpp_.providerId, "XMPP"}, {irc_.providerId, "IRC"}};
}

std::string ChatCubeWindow::NetworkName(const std::string& providerId) const {
    for (const auto& network : Networks()) {
        if (network.first == providerId) return network.second;
    }
    UltraIMProviderInfo info;
    if (UltraIM_GetProviderInfo(providerId, info) && !info.displayName.empty()) return info.displayName;
    return providerId;
}

bool ChatCubeWindow::LoadNetwork(const std::string& providerId, UltraIMProviderInfo& info) {
    // A network's module is loaded the first time it is asked for (UltraIM
    // loads at start only those in use): "Add messenger" opens its form.
    const bool wasLoaded = UltraIM_GetProviderInfo(providerId, info);
    if (!wasLoaded && !UltraIM_LoadProvider(providerId)) return false;
    if (!UltraIM_GetProviderInfo(providerId, info)) return false;
    // Telegram's keys come from the relay, asked for at start when Telegram
    // was loaded then: now, when it is loaded only now.
    if (!wasLoaded && providerId == telegramProviderId_ && telegramRelayApiId_.empty())
        FetchTelegramCredentials([this]() { UpdateTelegramForm(); });
    return true;
}

void ChatCubeWindow::RenderStatus() {
    if (!status_) return;
    UpdateBanner();
    // A phone: the networks' states are the banner's and the Messengers
    // page's; the line under the chat says what was done last, while there is that.
    if (compact_) {
        status_->SetText(actionStatus_);
        if (status_->IsVisible() == actionStatus_.empty()) status_->SetVisible(!actionStatus_.empty());
        return;
    }
    if (!status_->IsVisible()) status_->SetVisible(true);
    std::string line = actionStatus_;
    // The networks in a fixed order, each under the name the sidebar uses.
    for (const auto& network : Networks()) {
        auto it = providerStatus_.find(network.first);
        if (it == providerStatus_.end()) continue;
        if (!line.empty()) line += " \xC2\xB7 ";       // a middle dot
        line += TrF("{0}: {1}", network.second, it->second);
    }
    status_->SetText(line);
}

void ChatCubeWindow::SetSignInStatus(const std::string& text) {
    if (signInStatus_) signInStatus_->SetText(text);
    if (connectingStatus_) connectingStatus_->SetText(text);
}

// =================================================================== actions

void ChatCubeWindow::UpdateSignInForm() {
    // Linking this device to an ID that is on another one, instead of making
    // or recovering one: its name, then the pairing as far as it is.
    // (Also where an ID is that does not let this device in: BringIdHere.)
    const bool notListed = hasIdentity_ && ownNotListed_;
    const bool linking = (!hasIdentity_ || notListed) && linkingDevice_;
    const UltraIMDeviceLinkStep linkStep = linking ? deviceLink_.step : UltraIMDeviceLinkStep::Idle;
    const bool pairing = linkStep == UltraIMDeviceLinkStep::Waiting || linkStep == UltraIMDeviceLinkStep::Compare ||
                         linkStep == UltraIMDeviceLinkStep::Linking;
    const bool comparing = linkStep == UltraIMDeviceLinkStep::Compare;
    linkName_->SetVisible(linking && !pairing);
    linkBox_->SetVisible(pairing);
    linkQr_->SetVisible(linkStep == UltraIMDeviceLinkStep::Waiting);
    linkCode_->SetVisible(linkStep != UltraIMDeviceLinkStep::Linking);
    linkCode_->SetText(comparing ? deviceLink_.number : deviceLink_.code);
    linkHint_->SetText(
        comparing ? Tr("Does your main device show this number? Then the two are talking to each other, and to "
                       "nobody in between.")
        : linkStep == UltraIMDeviceLinkStep::Linking ? Tr("Linking\xE2\x80\xA6")
        : Tr("On your main device, open Settings > Networks > Devices and choose \"Link a device\". Type this "
             "pairing code there, or scan the QR code."));
    const bool recovering = (!hasIdentity_ || notListed) && recovering_ && !linking;
    const bool creating = !hasIdentity_ && !recovering_ && !linking;
    const int chosen = protection_->GetSelectedIndex();
    const auto protection = static_cast<UltraIMSignInProtection>(std::clamp(chosen, 0, 3));
    // A new ID: the name on the first step, the rest on the last (the two
    // between them are termsPage_'s).
    const bool nameStep = creating && signUpStep_ == 0;
    const bool safetyStep = creating && signUpStep_ == 1;
    signUpStepLabel_->SetVisible(creating);
    signUpStepLabel_->SetText(nameStep ? Tr("Step 1 of 4: your name") : Tr("Step 4 of 4: keeping your ID safe"));
    name_->SetVisible(nameStep);
    email_->SetVisible(safetyStep);
    phone_->SetVisible(safetyStep);
    protectionRow_->SetVisible(safetyStep);
    newPasswordRow_->SetVisible(safetyStep && UltraIM_ProtectionHasPassword(protection));
    // (A device that is being linked chooses it too: it takes part there with its own key.)
    localNetwork_->SetVisible(!recovering && !nameStep);
    signUpBack_->SetVisible(safetyStep);
    unlockPassword_->SetVisible(!hasIdentity_ ? false : unlockStep_ == UltraIMAuthStep::Password);
    unlockCode_->SetVisible(!hasIdentity_ ? false : unlockStep_ == UltraIMAuthStep::Code);
    recoverAddress_->SetVisible(recovering && recoveryId_.empty());
    // The way out, on every step: to the chats, when they are there without
    // this ID - or, while a link is waited for, to making a new one.
    const bool inWindow = IdWindowOpen();
    const bool chatsThere = notListed || WithoutId();
    const bool waiting = recovering && !recoveryId_.empty();
    // By the phone number it takes a day: closing the form does not end it,
    // and giving it up is a button of its own.
    UltraIMPendingRecovery pending;
    const bool byPhone = waiting && RecoveryWaits(pending);
    signInHeading_->SetVisible(inWindow);
    signInHeading_->SetText(linking ? Tr("Link this device to my ChatCube ID") : Tr("Recover my ChatCube ID"));
    signInCancel_->SetVisible(inWindow || chatsThere || (waiting && !byPhone));
    signInCancel_->SetText(chatsThere && !inWindow ? Tr("Back to the chats")
                           : byPhone ? Tr("Close and keep waiting")
                                     : Tr("Cancel"));
    recoverStop_->SetVisible(byPhone);
    // (No new link once this one was confirmed: the day has begun.)
    const bool dayBegun = byPhone && pending.releaseAt > 0;
    recoverToggle_->SetVisible(!dayBegun && (waiting ||
                                             (!hasIdentity_ && !chatsThere && !safetyStep && !linking) ||
                                             (WithoutId() && !inWindow && nameStep)));
    recoverToggle_->SetText(waiting ? Tr("Start over - send a new link")
                            : recovering ? Tr("Make a new ChatCube ID instead")
                                         : Tr("Recover my ChatCube ID"));
    linkToggle_->SetVisible(comparing || (!hasIdentity_ && !chatsThere && !safetyStep && !recovering) ||
                            (WithoutId() && !inWindow && nameStep));
    linkToggle_->SetText(!linking ? Tr("Link this device to my ChatCube ID")
                         : comparing ? Tr("It shows another number")
                         : pairing ? Tr("Cancel")
                                   : Tr("Make a new ChatCube ID instead"));
    // While the pairing waits for the main device there is nothing to press.
    signIn_->SetVisible(!(pairing && !comparing));
    if (linking) signIn_->SetText(comparing ? Tr("It shows the same number") : Tr("Show the pairing code"));
    else if (recovering) signIn_->SetText(recoveryId_.empty() ? Tr("Send me a link") : Tr("Check now"));
    else if (nameStep) signIn_->SetText(Tr("Next"));
    else if (creating) signIn_->SetText(Tr("Create my ChatCube ID"));
    else if (unlockStep_ == UltraIMAuthStep::Password || unlockStep_ == UltraIMAuthStep::Code) signIn_->SetText(Tr("Unlock"));
    else signIn_->SetText(Tr("Sign in"));
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ShowSignUpStep(int step) {
    signUpStep_ = std::clamp(step, 0, 1);
    SetSignInStatus(std::string());
    UpdateSignInForm();
    // The first field of the step, ready to type in.
    (signUpStep_ == 0 ? name_ : email_)->SetFocus(true);
}

void ChatCubeWindow::ShowTermsPage(ChatCubeTermsPage::Step step, ChatCubeTermsPage::Reason reason) {
    SetSignInStatus(std::string());
    if (signInPage_) signInPage_->SetVisible(false);
    if (connectingPage_) connectingPage_->SetVisible(false);
    if (chatView_) chatView_->SetVisible(false);
    termsPage_->Show(step, reason);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::LeaveTermsPage() {
    const bool newId = termsPage_->GetReason() == ChatCubeTermsPage::Reason::NewId;
    termsPage_->Hide();
    if (!newId) return ShowChatView();          // Later: asked again when ChatCube starts anew
    ShowSignInPage();
    ShowSignUpStep(0);
}

void ChatCubeWindow::OnTermsAccepted() {
    const bool newId = termsPage_->GetReason() == ChatCubeTermsPage::Reason::NewId;
    // Kept with the ID, and told to its relay with the next sign-in - or now.
    UltraIM_AcceptTerms(providerId_, LegalVersion(), [this, newId](const UltraIMResult& r) {
        if (!r) {
            UltraCanvasAlert::Error(TrF("That you accepted the terms could not be saved: {0}", r.message), "ChatCube",
                                    nullptr, window_.get());
            return;
        }
        termsPage_->Hide();
        if (newId) {
            ShowSignInPage();
            ShowSignUpStep(1);
            return;
        }
        termsPage_->Reset();
        ShowChatView();
        SetStatus(Tr("Thank you. The terms are always in Settings > Extras > About."));
    });
}

void ChatCubeWindow::AskForTerms() {
    // Not with a draft: whoever has an ID is asked for the final text.
    if (termsAsked_ || LegalIsDraft()) return;
    UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (!r || termsAsked_ || !ownOnline_ || !callId_.empty() || !MustAcceptAgain(p.acceptedTerms)) return;
        termsAsked_ = true;
        termsPage_->Reset();
        ShowTermsPage(ChatCubeTermsPage::Step::Terms, p.acceptedTerms.empty() ? ChatCubeTermsPage::Reason::FirstTerms
                                                                              : ChatCubeTermsPage::Reason::NewerTerms);
    });
}

void ChatCubeWindow::ToggleRecoveryForm() {
    // While a link is on its way, back to the address (a new link); from
    // there, or from making an ID, between the two.
    if (recovering_ && !recoveryId_.empty()) {
        recoveryId_.clear();
        UltraIM_CancelRecovery(providerId_);
        WatchRecovery();
        UpdateBanner();
        SetSignInStatus(Tr("Ask for a new link - the one before stops working when it expires."));
        UpdateSignInForm();
        return;
    }
    recovering_ = !recovering_;
    recoveryId_.clear();
    WatchRecovery();
    signUpStep_ = 0;                   // making an ID again starts at the name
    // With the ID here, its key says whose device this is: that takes no
    // recovery turned on before, and only the owner's yes.
    SetSignInStatus(!recovering_   ? std::string()
                    : hasIdentity_ ? Tr("Your relay e-mails a link to your ID's address. Confirm there, and this device "
                                        "becomes the main device; the other one is signed out.")
                                   : Tr("Your ID comes back from your relay, if recovery was turned on in Edit "
                                        "profile: it e-mails a link to your ID's address - or texts it to your "
                                        "ID's confirmed phone number, if you type that instead."));
    UpdateSignInForm();
    if (recovering_) recoverAddress_->SetFocus(true);
}

void ChatCubeWindow::ForgetSignInForm() {
    // What was asked for and is not answered yet answers nobody any more -
    // but a recovery by the phone number, which is not the form's (WatchRecovery).
    ++signInTry_;
    if (linkingDevice_ && deviceLink_.step != UltraIMDeviceLinkStep::Idle &&
        deviceLink_.step != UltraIMDeviceLinkStep::Failed)
        UltraIM_CancelDeviceLink(providerId_);
    recovering_ = false;
    linkingDevice_ = false;
    recoveryId_.clear();
    deviceLink_ = UltraIMDeviceLink();
    linkQr_->SetContent(std::string());
    signUpStep_ = 0;
    signIn_->SetDisabled(signingIn_);
    SetSignInStatus(std::string());
    WatchRecovery();
}

void ChatCubeWindow::LeaveSignInForm() {
    ForgetSignInForm();
    CloseIdWindow();
    UpdateSignInForm();
    UpdateBanner();
    if (ownNotListed_ || WithoutId()) ShowChatView();
}

std::string ChatCubeWindow::NotListedText() const {
    return Tr("This device is not connected: another device is your ChatCube ID's main device. Link this one to use "
              "both, or recover your ID here to make this one the main device instead. Your chats stay on it either "
              "way.");
}

void ChatCubeWindow::BringIdHere(bool link) {
    if (!(hasIdentity_ ? ownNotListed_ : WithoutId()) || signingIn_) return;
    // Asked for already, and waiting: that window again, not a new start.
    const bool pairing = linkingDevice_ && deviceLink_.step != UltraIMDeviceLinkStep::Idle &&
                         deviceLink_.step != UltraIMDeviceLinkStep::Failed;
    UltraIMPendingRecovery pending;
    const bool waits = RecoveryWaits(pending);
    const bool instead = link && waits && !pairing;     // the main device was found again, say
    if (IdWindowOpen() && (!recoveryId_.empty() || pairing) && !instead) return idWindow_->RaiseAndFocus();
    ForgetSignInForm();
    // In a window of its own, so the other messengers' chats stay in use.
    const bool open = IdWindowOpen();
    if (!OpenIdWindow()) ShowSignInPage();
    if (link) ToggleLinkForm();
    else if (waits) ShowWaitingRecovery(pending);
    else ToggleRecoveryForm();
    if (open) idWindow_->RaiseAndFocus();
    else if (IdWindowOpen()) idWindow_->Show();
    if (waits && !link) {
        signIn_->SetFocus(true);
        return;
    }
    (link ? linkName_ : recoverAddress_)->SetFocus(true);
    if (link || !hasIdentity_) return;
    // The address the ID has, as this device knows it.
    if (!Trim(recoverAddress_->GetText()).empty()) return;
    UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (r && recovering_ && Trim(recoverAddress_->GetText()).empty()) recoverAddress_->SetText(p.email);
    });
}

void ChatCubeWindow::ToggleLinkForm() {
    const bool pairing = linkingDevice_ && deviceLink_.step != UltraIMDeviceLinkStep::Idle &&
                         deviceLink_.step != UltraIMDeviceLinkStep::Failed;
    if (pairing) {
        // Cancel - or the number was another one: the pairing ends, here and
        // on the main device, and nothing was linked.
        const bool another = deviceLink_.step == UltraIMDeviceLinkStep::Compare;
        UltraIM_CancelDeviceLink(providerId_);
        deviceLink_ = UltraIMDeviceLink();
        SetSignInStatus(another ? Tr("Nothing was linked. Another number means that somebody may be between the "
                                     "two devices - start again, and say no on your main device too.")
                                : std::string());
        UpdateSignInForm();
        return;
    }
    linkingDevice_ = !linkingDevice_;
    recovering_ = false;
    recoveryId_.clear();
    WatchRecovery();
    signUpStep_ = 0;
    deviceLink_ = UltraIMDeviceLink();
    SetSignInStatus(linkingDevice_ ? Tr("Your ChatCube ID stays on your main device. This device gets a key of its "
                                        "own and receives your messages from now on. The earlier ones can be "
                                        "copied from another of your devices afterwards.")
                                   : std::string());
    UpdateSignInForm();
    if (linkingDevice_) linkName_->SetFocus(true);
}

void ChatCubeWindow::LinkThisDevice() {
    if (deviceLink_.step == UltraIMDeviceLinkStep::Compare) {
        // The same number on both: this device takes the ID it is given.
        UltraIM_ConfirmDeviceLink(providerId_, true, [this](const UltraIMResult& r) {
            if (!r) SetSignInStatus(r.message);
        });
        return;
    }
    if (deviceLink_.step != UltraIMDeviceLinkStep::Idle && deviceLink_.step != UltraIMDeviceLinkStep::Failed) return;
    const std::string server = Trim(settings_.relayServer);
    if (server.empty()) return SetSignInStatus(Tr("Set the relay your ID uses in Settings > Networks > Relay."));
    std::string name = Trim(linkName_->GetText());
    if (name.empty()) name = kMobileDevice ? Tr("Phone") : Tr("Computer");
    signIn_->SetDisabled(true);
    SetSignInStatus(Tr("Asking the relay\xE2\x80\xA6"));
    UltraIM_StartDeviceLink(providerId_, server, name,
                            [this, asked = signInTry_](const UltraIMResult& r, const UltraIMDeviceLink& link) {
        if (asked != signInTry_) {              // cancelled meanwhile
            if (r && !linkingDevice_) UltraIM_CancelDeviceLink(providerId_);
            return;
        }
        signIn_->SetDisabled(false);
        if (!r) return SetSignInStatus(r.message);
        SetSignInStatus(std::string());
        OnDeviceLink(link);
    });
}

void ChatCubeWindow::OnDeviceLink(const UltraIMDeviceLink& link) {
    // The main device's side of a pairing is on Settings > Networks > Devices.
    if (!link.isNewDevice && link.step != UltraIMDeviceLinkStep::Idle) {
        if (settingsWindow_) settingsWindow_->DeviceLinkChanged(link);
        return;
    }
    if (!linkingDevice_) {
        if (settingsWindow_) settingsWindow_->DeviceLinkChanged(link);
        return;
    }
    deviceLink_ = link;
    switch (link.step) {
        case UltraIMDeviceLinkStep::Waiting:
            linkQr_->SetContent(link.qrText);
            break;
        case UltraIMDeviceLinkStep::Done:
            // The ID is on this device now - its public half, and a place
            // on its list: signed in like any other start.
            linkingDevice_ = false;
            hasIdentity_ = true;
            askHistory_ = true;         // asked once it is signed in (AskForHistory)
            deviceLink_ = UltraIMDeviceLink();
            linkQr_->SetContent(std::string());
            withoutId_ = false;
            CloseIdWindow();
            UpdateSignInForm();
            SetSignInStatus(TrF("This device is linked to the ChatCube ID of {0}.", link.accountName));
            SetStatus(TrF("This device is linked to the ChatCube ID of {0}.", link.accountName));
            SignIn();
            return;
        case UltraIMDeviceLinkStep::Failed:
            deviceLink_ = UltraIMDeviceLink();
            linkQr_->SetContent(std::string());
            SetSignInStatus(link.errorText);
            break;
        default:
            break;
    }
    UpdateSignInForm();
}

// The ChatCube ID is on this device no more - removed on the main device,
// replaced as the main device, or signed out here: back to the first page,
// with what happened said.
void ChatCubeWindow::OnAccountGone(const std::string& reason) {
    // (Deleted here, on the owner's word: said in their language.)
    const bool deleted = deletingId_;
    deletingId_ = false;
    const std::string why = deleted ? Tr("Your ChatCube ID was deleted, and with it the chats on this device.") : reason;
    if (settingsWindow_) settingsWindow_->Close();
    reportWindow_->Close();
    termsPage_->Hide();
    termsPage_->Reset();                // the next ID's owner accepts for themselves
    termsAsked_ = false;
    std::vector<std::string> gone;
    for (const UltraIMConversation& c : conversations_->Conversations()) {
        if (c.providerId == providerId_) gone.push_back(c.conversationId);
    }
    for (const std::string& id : gone) conversations_->Remove(id);
    if (activeProvider_ == providerId_ && !activeConversation_.empty()) CloseConversationView();
    for (const std::string& id : gone) DropDraft(id);
    // And what this window keeps of them on disk, to show them at once.
    ForgetKeptOf(providerId_);
    // Nothing to connect with any more (a sign-in under way answers no one).
    StopOwnTimers();
    signingIn_ = false;
    ownOpen_ = false;
    ownOnline_ = false;
    ownProblem_.clear();
    ownNotListed_ = false;
    ownDeleted_ = false;
    unlockStep_ = UltraIMAuthStep::Idle;
    UpdateBanner();
    hasIdentity_ = false;
    ForgetSignInForm();
    CloseIdWindow();
    // The other messengers are not this ID's: their chats stay, with the
    // ways to have an ID here again over them.
    withoutId_ = HasOtherMessengers();
    if (withoutId_) ShowChatsWithoutId();
    else ShowSignInPage();
    UpdateSignInForm();
    SetSignInStatus(why);
    if (conversationList_) conversationList_->RequestRedraw();
    UltraCanvasAlert::Info(why, deleted ? std::string("ChatCube") : TrC("account", "Devices"), nullptr, window_.get());
}

void ChatCubeWindow::AskForHistory() {
    // Once, on the device that was linked just now - when it knows of
    // another device that could have the chats.
    if (!askHistory_ || !UltraIM_GetHistoryState(providerId_).supported) return;
    askHistory_ = false;
    DialogConfig config;
    config.title = "ChatCube";
    config.heading = Tr("Copy your chats to this device?");
    config.message = Tr("This device receives your messages from now on. The earlier ones are on your other devices, "
                        "and one of them can send them here - directly from device to device, not through the "
                        "relay. ChatCube has to be running on both while it copies; after a break it goes on by "
                        "itself.\n\nYou can start or stop this later in Settings > Networks > Devices.");
    config.dialogType = DialogType::Question;
    config.buttons = DialogButtons::NoButtons;
    config.width = 560;
    config.height = 320;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    dialog->AddCustomButton(TrC("copy chats", "Everything"), DialogResult::Yes, DialogButtonRole::Default);
    dialog->AddCustomButton(TrC("copy chats", "The last 30 days"), DialogResult::No);
    dialog->AddCustomButton(Tr("Not now"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->SetFollowTheme(true);
    std::weak_ptr<bool> alive = alive_;
    UltraCanvasDialogManager::ShowDialog(dialog, [this, alive](DialogResult result) {
        if (auto a = alive.lock(); !a || !*a) return;
        if (result != DialogResult::Yes && result != DialogResult::No) return;
        UltraIM_RequestHistory(providerId_,
                               result == DialogResult::Yes ? UltraIMHistoryScope::Everything : UltraIMHistoryScope::Recent,
                               [this, alive](const UltraIMResult& r) {
            if (auto a = alive.lock(); !a || !*a) return;
            if (!r) SetStatus(r.message);
        });
    }, window_.get());
}

void ChatCubeWindow::OnHistoryChanged(const std::string& conversationId) {
    if (!conversationId.empty()) {
        // The chat that is open got earlier messages: shown, where they
        // belong, and the reader stays where they are - unless a search
        // has the list.
        if (conversationId == activeConversation_ && activeProvider_ == providerId_) RefreshMessages();
        return;
    }
    // Where it stands: said when that changes, not with every page. That
    // it is done is said once, when it was seen going; what a device missed
    // while it was away comes without a word, unless it has to wait.
    const UltraIMHistoryState state = UltraIM_GetHistoryState(providerId_);
    const bool going = state.scope != UltraIMHistoryScope::Nothing && !state.finished;
    std::string text = historyStatus_;
    if (going || state.waiting) {
        (going ? historyRunning_ : historyWaited_) = true;
        text = ChatCubeSettingsWindow::HistoryText(state);
    } else if (historyRunning_ || historyWaited_) {
        // Here now, or called off - or nothing is waited for any more.
        text = historyRunning_ ? ChatCubeSettingsWindow::HistoryText(state) : std::string();
        historyRunning_ = historyWaited_ = false;
    }
    if (text != historyStatus_) {
        historyStatus_ = text;
        SetStatus(text);
    }
    if (settingsWindow_) settingsWindow_->RefreshHistory();
    ShowHistoryAsks(state);
}

void ChatCubeWindow::ShowHistoryAsks(const UltraIMHistoryState& state) {
    bool changed = false;
    // A question nobody waits for any more - answered in the settings, or
    // the device was given the chats elsewhere, or is gone - is taken away.
    for (auto it = historyAsksPut_.begin(); it != historyAsksPut_.end();) {
        bool asks = false;
        for (const UltraIMHistoryAsk& ask : state.asks) asks = asks || (ask.deviceId == it->first && ask.askedMs == it->second);
        if (asks) {
            ++it;
            continue;
        }
        const auto open = historyAskDialogs_.find(it->first);
        if (open != historyAskDialogs_.end()) {
            if (auto dialog = open->second.lock()) dialog->CloseDialog(DialogResult::Cancel);
            historyAskDialogs_.erase(open);
        }
        it = historyAsksPut_.erase(it);
        changed = true;
    }
    for (const UltraIMHistoryAsk& ask : state.asks) {
        const auto put = historyAsksPut_.find(ask.deviceId);
        if (put != historyAsksPut_.end() && put->second == ask.askedMs) continue;
        historyAsksPut_[ask.deviceId] = ask.askedMs;
        changed = true;
        // By the name the owner gave it.
        std::weak_ptr<bool> alive = alive_;
        UltraIM_FetchDevices(providerId_, [this, alive, ask](const UltraIMResult&, const std::vector<UltraIMDevice>& devices) {
            if (auto a = alive.lock(); !a || !*a) return;
            std::string name;
            for (const UltraIMDevice& device : devices) {
                if (device.deviceId != ask.deviceId) continue;
                name = !device.name.empty() ? device.name : device.isMain ? Tr("Main device") : Tr("Linked device");
            }
            // (Off the list, or answered meanwhile.)
            const auto put = historyAsksPut_.find(ask.deviceId);
            if (name.empty() || put == historyAsksPut_.end() || put->second != ask.askedMs) return;
            AskAboutHistory(ask, name);
        });
    }
    // (The devices' page says who asks, and takes the answer too.)
    if (changed && settingsWindow_) settingsWindow_->RefreshDevices();
}

void ChatCubeWindow::AskAboutHistory(const UltraIMHistoryAsk& ask, const std::string& deviceName) {
    DialogConfig config;
    config.title = "ChatCube";
    config.heading = TrF("Let \"{0}\" copy your earlier chats?", deviceName);
    config.message =
        (ask.sinceMs > 0
             ? TrF("\"{0}\" asks for the chats from before it was linked to your ChatCube ID - those since {1}. They "
                   "would go from this device straight to that one, not through the relay.",
                   deviceName, FormatDate(ask.sinceMs))
             : TrF("\"{0}\" asks for the chats from before it was linked to your ChatCube ID - all of them. They "
                   "would go from this device straight to that one, not through the relay.",
                   deviceName)) +
        "\n\n" +
        Tr("Allow it only if you asked for this on that device a moment ago. If you did not, the device may be in "
           "someone else's hands: log it out in Settings > Networks > Devices.");
    config.dialogType = DialogType::Question;
    config.buttons = DialogButtons::NoButtons;
    config.width = 560;
    config.height = 340;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    // (Enter says no: what gives the chats away takes a deliberate click.)
    dialog->AddCustomButton(TrC("copy chats", "Allow"), DialogResult::Yes);
    dialog->AddCustomButton(TrC("copy chats", "Don't allow"), DialogResult::No, DialogButtonRole::Default);
    dialog->SetFollowTheme(true);
    historyAskDialogs_[ask.deviceId] = dialog;
    std::weak_ptr<bool> alive = alive_;
    const std::string deviceId = ask.deviceId;
    UltraCanvasDialogManager::ShowDialog(dialog, [this, alive, deviceId](DialogResult result) {
        if (auto a = alive.lock(); !a || !*a) return;
        historyAskDialogs_.erase(deviceId);
        // Closed without an answer: it waits - the devices' page takes the answer too.
        if (result != DialogResult::Yes && result != DialogResult::No) return;
        UltraIM_AnswerHistoryAsk(providerId_, deviceId, result == DialogResult::Yes, [this, alive](const UltraIMResult& r) {
            if (auto a = alive.lock(); !a || !*a) return;
            // (NotFound: it asks no more - nothing to say.)
            if (!r && r.code != UltraIMResultCode::NotFound) SetStatus(r.message);
        });
    }, window_.get());
}

void ChatCubeWindow::OnDevicesChanged(const std::string& newDeviceId, const std::string& note) {
    if (settingsWindow_) settingsWindow_->RefreshDevices();
    AskForHistory();
    // Something the owner is to know - a spare key the other device did not take.
    if (!note.empty()) UltraCanvasAlert::Warning(note, TrC("account", "Devices"), nullptr, window_.get());
    if (newDeviceId.empty()) return;
    // (Not on the device it was just linked from: its owner is looking at
    // the page that says so.)
    const UltraIMDeviceLink own = UltraIM_GetDeviceLink(providerId_);
    if (!own.isNewDevice &&
        (own.step == UltraIMDeviceLinkStep::Linking || own.step == UltraIMDeviceLinkStep::Done))
        return;
    // Said on every device of the owner's, at once: a device nobody
    // expected is to be noticed.
    UltraIM_FetchDevices(providerId_, [this, newDeviceId](const UltraIMResult&, const std::vector<UltraIMDevice>& all) {
        std::string name;
        for (const UltraIMDevice& device : all) {
            if (device.deviceId == newDeviceId) name = device.name;
        }
        const std::string text =
            name.empty() ? Tr("A new device was linked to your ChatCube ID. It receives your messages from now on.")
                         : TrF("A new device was linked to your ChatCube ID: \"{0}\". It receives your messages from "
                               "now on.", name);
        SetStatus(text);
        UltraCanvasAlert::Info(text + "\n\n" + Tr("Your devices are listed in Settings > Networks > Devices."),
                               Tr("A new device was linked"), nullptr, window_.get());
    });
}

void ChatCubeWindow::StopRecoveryPolling() {
    if (recoveryTimer_)
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(recoveryTimer_);
    recoveryTimer_ = 0;
    recoveryEveryMs_ = 0;
}

void ChatCubeWindow::PollRecoveryEvery(int milliseconds) {
    if (recoveryTimer_ && recoveryEveryMs_ == milliseconds) return;
    StopRecoveryPolling();
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        recoveryTimer_ = app->StartTimer(milliseconds, true, [this](TimerId) { PollRecovery(); });
        recoveryEveryMs_ = milliseconds;
    }
}

bool ChatCubeWindow::RecoveryWaits(UltraIMPendingRecovery& pending) const {
    return (!hasIdentity_ || ownNotListed_) && UltraIM_GetPendingRecovery(providerId_, pending);
}

std::string ChatCubeWindow::WaitingRecoveryText(const UltraIMPendingRecovery& pending) const {
    if (pending.releaseAt <= 0)
        return TrF("ChatCube is still waiting for the ChatCube ID you asked to recover with {0}.", pending.address);
    return TrF("The link was confirmed. Your ChatCube ID is handed over on {0} - leave ChatCube open, or open it again "
               "then.",
               UltraLocalisation::FormatDateTime(static_cast<std::time_t>(pending.releaseAt)));
}

void ChatCubeWindow::ResumeRecovery() {
    // Asked for by the ID's phone number before ChatCube was closed: the
    // relay hands the ID over a day after the texted link was confirmed.
    UltraIMPendingRecovery pending;
    if (!RecoveryWaits(pending)) return;
    // Over the chats the notice says so; the first page has nothing else to
    // show.
    if (!hasIdentity_ && !WithoutId()) ShowWaitingRecovery(pending);
    UpdateBanner();
    WatchRecovery();
    PollRecovery();
}

void ChatCubeWindow::ShowWaitingRecovery(const UltraIMPendingRecovery& pending) {
    recovering_ = true;
    recoveryId_ = pending.recoveryId;
    UpdateSignInForm();
    SetSignInStatus(WaitingRecoveryText(pending));
}

void ChatCubeWindow::WatchRecovery() {
    // The form's own, or the one by the phone number, with or without a form.
    UltraIMPendingRecovery pending;
    const bool waits = RecoveryWaits(pending);
    if (!waits && recoveryId_.empty()) return StopRecoveryPolling();
    // Nothing to ask every few seconds for a day; again when it is nearly time.
    const int64_t left = waits && pending.releaseAt > 0
                             ? pending.releaseAt - static_cast<int64_t>(std::time(nullptr)) : 0;
    PollRecoveryEvery(left > 90 ? 60000 : 3000);
}

void ChatCubeWindow::CancelRecovery() {
    const auto cancel = [this]() {
        UltraIMPendingRecovery pending;
        if (!RecoveryWaits(pending)) return;            // it came meanwhile
        recoveryId_.clear();
        UltraIM_CancelRecovery(providerId_);
        LeaveSignInForm();
    };
    // Asked only once the link was confirmed: another one is another day.
    UltraIMPendingRecovery pending;
    if (!RecoveryWaits(pending) || pending.releaseAt <= 0) return cancel();
    UltraCanvasAlert::Confirm(
        Tr("Your ChatCube ID is not handed to this device then, and asking for it again starts the wait anew.\n\n"
           "Cancel the recovery?"),
        Tr("Recover my ChatCube ID"),
        [cancel, alive = alive_](bool yes) { if (yes && *alive) cancel(); },
        IdWindowOpen() ? idWindow_.get() : window_.get());
}

void ChatCubeWindow::Recover() {
    const std::string server = Trim(settings_.relayServer);
    if (!recoveryId_.empty()) return PollRecovery();        // Tr("Check now")
    // The link, e-mailed to the address - if an ID with recovery on has it.
    const std::string address = Trim(recoverAddress_->GetText());
    if (server.empty()) return SetSignInStatus(Tr("Set the relay your ID used in Settings > Networks > Relay."));
    // The address - or, for who cannot read it any more, the ID's confirmed
    // phone number: the link then comes by SMS.
    if (address.find('@') == std::string::npos && address.rfind("+", 0) != 0)
        return SetSignInStatus(Tr("Type your ID's e-mail address - or its confirmed phone number, starting with + "
                                  "and the country's code."));
    signIn_->SetDisabled(true);
    SetSignInStatus(Tr("Asking the relay\xE2\x80\xA6"));
    UltraIM_StartRecovery(providerId_, server, address,
                          [this, address, asked = signInTry_](const UltraIMResult& r,
                                                              const UltraIMRecoveryChallenge& challenge) {
        if (asked != signInTry_) return;        // cancelled meanwhile
        signIn_->SetDisabled(false);
        if (r.code == UltraIMResultCode::PluginError)
            return SetSignInStatus(Tr("The e-mail could not be sent. Check the address, or try again later."));
        if (!r) return SetSignInStatus(r.message);
        recoveryId_ = challenge.recoveryId;
        SetSignInStatus(
            challenge.byPhone
                ? Tr("If that number belongs to an ID with recovery on, a link is on its way to it by SMS. Open it "
                     "and confirm. Your ID is not handed over at once: your relay waits, usually a day, so that the "
                     "owner can stop a recovery that is not theirs. ChatCube signs in here by itself then.")
            : challenge.linkSent
                ? TrF("A link is on its way to {0}. Open it and confirm - this device then becomes the main device by "
                      "itself. (Not there? Look in the spam folder.)", address)
                : Tr("If that address belongs to an ID with recovery on, a link is on its way to it. Open it "
                     "and confirm - ChatCube signs in here by itself. (Not there? Look in the spam folder.)"));
        UpdateSignInForm();
        UpdateBanner();
        // Asked every few seconds until the link is approved or expires.
        WatchRecovery();
    });
}

void ChatCubeWindow::PollRecovery() {
    UltraIMPendingRecovery kept;
    const bool byPhone = RecoveryWaits(kept);
    if ((!byPhone && recoveryId_.empty()) || recoveryAsking_) return;
    recoveryAsking_ = true;
    UltraIMRecoveryAnswer answer;
    answer.server = byPhone ? kept.server : Trim(settings_.relayServer);
    answer.recoveryId = byPhone ? kept.recoveryId : recoveryId_;
    UltraIM_FinishRecovery(providerId_, answer, [this, byPhone, asked = signInTry_](const UltraIMResult& r) {
        recoveryAsking_ = false;
        if (!r && !byPhone && asked != signInTry_) return;          // cancelled meanwhile
        if (r.code == UltraIMResultCode::NeedsInput) {              // not opened yet - or opened, and not handed over yet
            UltraIMPendingRecovery pending;
            if (!RecoveryWaits(pending) || pending.releaseAt <= 0) return;
            if (!recoveryId_.empty()) {
                UpdateSignInForm();
                SetSignInStatus(WaitingRecoveryText(pending));
            }
            UpdateBanner();
            WatchRecovery();
            return;
        }
        // (Asked for with the form closed: nothing of it is shown there.)
        const bool shown = !recoveryId_.empty();
        if (!r) {
            if (r.code == UltraIMResultCode::AuthFailed) {
                // Expired, or stopped by the ID's owner: back to the address,
                // for a new link.
                recoveryId_.clear();
                WatchRecovery();
                UpdateSignInForm();
                UpdateBanner();
                if (!shown)
                    UltraCanvasAlert::Info(r.message, Tr("Recover my ChatCube ID"), nullptr, window_.get());
            }
            if (shown) SetSignInStatus(r.message);  // the relay away: asked again in a moment
            return;
        }
        hasIdentity_ = true;
        withoutId_ = false;
        ForgetSignInForm();             // and what else was begun meanwhile
        StopRecoveryPolling();
        CloseIdWindow();
        UpdateSignInForm();
        SetSignInStatus(Tr("Your ChatCube ID is back on this computer."));
        SetStatus(Tr("Your ChatCube ID is back on this computer."));
        SignIn();                       // with what FinishRecovery stored
    });
}

void ChatCubeWindow::SignIn() {
    if (signingIn_) return;
    if (linkingDevice_) return LinkThisDevice();
    if (recovering_) return Recover();
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::KeyPair;
    // The relay is a setting (Networks > Relay), ULTRA OS's own unless
    // changed; empty, the provider uses the one it remembers, if any.
    credentials.server = Trim(settings_.relayServer);
    credentials.displayName = Trim(name_->GetText());
    credentials.createAccount = !hasIdentity_;
    const auto chosen = static_cast<UltraIMSignInProtection>(std::clamp(protection_->GetSelectedIndex(), 0, 3));
    std::string password;
    if (!hasIdentity_) {
        credentials.email = Trim(email_->GetText());
        credentials.phoneNumber = Trim(phone_->GetText());
        if (credentials.displayName.empty()) {
            ShowSignUpStep(0);
            SetSignInStatus(Tr("Enter the name your contacts will see."));
            return;
        }
        // The name is the first step: Next (or Enter) goes on to the terms.
        if (signUpStep_ == 0)
            return ShowTermsPage(ChatCubeTermsPage::Step::Terms, ChatCubeTermsPage::Reason::NewId);
        if (credentials.email.empty() || credentials.phoneNumber.empty()) {
            SetSignInStatus(Tr("Enter your e-mail address and phone number: they are how you get your account back."));
            return;
        }
        if (UltraIM_ProtectionHasPassword(chosen)) {
            password = newPassword_->GetText();
            if (password.size() < 8) {
                SetSignInStatus(Tr("Choose a password of 8 characters or more."));
                return;
            }
            if (password != repeatPassword_->GetText()) {
                SetSignInStatus(Tr("The two passwords are not the same."));
                return;
            }
        }
    } else if (unlockStep_ == UltraIMAuthStep::Password) {
        credentials.password = unlockPassword_->GetText();
        if (credentials.password.empty()) {
            SetSignInStatus(Tr("Type your ChatCube password."));
            return;
        }
    } else if (unlockStep_ == UltraIMAuthStep::Code) {
        credentials.otpCode = Trim(unlockCode_->GetText());
        if (credentials.otpCode.empty()) {
            SetSignInStatus(Tr("Type the code UltraAuthenticator shows for ChatCube."));
            return;
        }
    }
    // No relay: the local network only (the provider says so when there is
    // no relay remembered either).
    credentials.localNetwork = localNetwork_->IsChecked();
    signIn_->SetDisabled(true);
    // Signing in has a page of its own: the form is not shown while it runs.
    SetSignInStatus(unlockStep_ == UltraIMAuthStep::Password ? Tr("Opening the key vault\xE2\x80\xA6")
                    : !hasIdentity_ ? Tr("Making your ChatCube ID\xE2\x80\xA6")
                               : std::string());
    // (Tried again behind the chats: they stay.)
    if (!chatView_->IsVisible()) ShowConnectingPage();
    if (ownRetryTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(ownRetryTimer_);
        ownRetryTimer_ = 0;
    }
    signingIn_ = true;
    UpdateBanner();
    const bool created = !hasIdentity_;
    UltraIM_SignIn(providerId_, credentials, [this, created, chosen, password](const UltraIMResult& r) {
        signingIn_ = false;
        signIn_->SetDisabled(false);
        if (!r) {
            // A protected ID: the password, then the code, on this page.
            UltraIMProviderInfo asked;
            const bool unlock = hasIdentity_ && UltraIM_GetProviderInfo(providerId_, asked) &&
                                (asked.authStep == UltraIMAuthStep::Password ||
                                 asked.authStep == UltraIMAuthStep::Code);
            if (unlock) {
                // Typed again from the start: a wrong one, or the next step.
                unlockPassword_->SetText(std::string());
                unlockCode_->SetText(std::string());
                unlockStep_ = asked.authStep;
                UpdateSignInForm();
                (unlockStep_ == UltraIMAuthStep::Password ? unlockPassword_ : unlockCode_)->SetFocus(true);
            }
            SetSignInStatus(r.message);
            // A new ID, or a password or code to type: the form again.
            if (unlock || !hasIdentity_) return ShowSignInPage();
            // The ID is open - what it asks for was right - and only its
            // network cannot be reached: the chats and the other messengers
            // are there without it, and it is tried again.
            const bool open = UltraIM_GetProviderInfo(providerId_, asked) && !asked.localUserId.empty();
            if (open) {
                ForgetTypedSecrets();
                OnOwnFailed(r.message);
                ScheduleOwnRetry();
                return;
            }
            // The ID itself could not be opened: the Connecting page says
            // why, with Try again and the Settings.
            ShowConnectingPage(true);
            return;
        }
        ForgetTypedSecrets();
        SetSignInStatus(std::string());
        hasIdentity_ = true;
        withoutId_ = false;
        UpdateSignInForm();
        OnOwnConnected();
        if (created) FinishCreatedProtection(chosen, password);
    });
}

void ChatCubeWindow::ForgetTypedSecrets() {
    unlockStep_ = UltraIMAuthStep::Idle;
    unlockPassword_->SetText(std::string());
    unlockCode_->SetText(std::string());
    newPassword_->SetText(std::string());
    repeatPassword_->SetText(std::string());
}

// ================================= ChatCube's own network, and the others

void ChatCubeWindow::OnOwnOpened() {
    // Its password and code, if it has them, were right: the relay is asked
    // now, and nothing else waits for its answer.
    ownOpen_ = true;
    StartOtherNetworks();
    if (connectWaitTimer_ || !connectingPage_->IsVisible()) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    connectWaitTimer_ = app->StartTimer(kConnectWaitMs, false, [this](TimerId) {
        connectWaitTimer_ = 0;
        if (!ownOpen_) return;
        if (connectingPage_->IsVisible()) ShowChatsMeanwhile();
        ResumeTelegram();
    });
}

void ChatCubeWindow::OnOwnConnected() {
    StopOwnTimers();
    ownRetryMs_ = 0;
    ownOpen_ = true;
    ownProblem_.clear();
    // (Let in again while its way back was asked for: there is nothing to bring here.)
    if (IdWindowOpen()) {
        ForgetSignInForm();
        CloseIdWindow();
    }
    ownNotListed_ = false;
    ownDeleted_ = false;
    // Linked meanwhile, say: the ID that was asked for by its phone number
    // has no place to come to any more.
    UltraIMPendingRecovery pending;
    if (UltraIM_GetPendingRecovery(providerId_, pending)) UltraIM_CancelRecovery(providerId_);
    ShowChatView();
    SetProviderStatus(providerId_, Tr("connected"));
    if (ownOnline_) return;             // its socket opened, again perhaps
    ownOnline_ = true;
    ShowMyId();
    RefreshMyPicture();
    RefreshConversations();
    RefreshNearby();
    // The public groups now, and again every few minutes: new ones appear.
    RefreshPublicGroups();
    if (auto* app = UltraCanvasApplicationBase::GetCurrent(); app && !publicTimer_)
        publicTimer_ = app->StartTimer(5 * 60 * 1000, true, [this](TimerId) { RefreshPublicGroups(); });
    StartOtherNetworks();
    // The relay's Telegram keys first: a stored Telegram session resumes
    // with them, so a change of keys on the relay reaches it.
    FetchTelegramCredentials([this]() { ResumeTelegram(); });
    AskForTerms();
}

void ChatCubeWindow::OnOwnFailed(const std::string& why) {
    StopOwnTimers();
    ownOpen_ = true;
    ownOnline_ = false;
    ownProblem_ = why;
    // (No error to wait out: the notice says what its owner can do.)
    const UltraIMDeviceSafety safety = UltraIM_GetDeviceSafety(providerId_);
    ownNotListed_ = safety.isNotListedHere;
    ownDeleted_ = safety.isDeletedAtService;
    SetProviderStatus(providerId_, ownNotListed_ || ownDeleted_ ? Tr("signed out") : TrF("error: {0}", why));   // and the notice (UpdateBanner)
    if (!chatView_->IsVisible()) ShowChatsMeanwhile();
    StartOtherNetworks();
    ResumeTelegram();                   // with the keys of its last sign-in
    if (ownNotListed_) ResumeRecovery();
}

void ChatCubeWindow::ScheduleOwnRetry() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || ownRetryTimer_ || ownNotListed_ || ownDeleted_) return;
    ownRetryMs_ = ownRetryMs_ == 0 ? kOwnRetryFirstMs : std::min(ownRetryMs_ * 2, kOwnRetryLastMs);
    ownRetryTimer_ = app->StartTimer(ownRetryMs_, false, [this](TimerId) {
        ownRetryTimer_ = 0;
        if (hasIdentity_ && !ownOnline_) SignIn();
    });
}

void ChatCubeWindow::StopOwnTimers() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    for (uint64_t* timer : {&connectWaitTimer_, &ownRetryTimer_}) {
        if (*timer && app) app->StopTimer(*timer);
        *timer = 0;
    }
}

void ChatCubeWindow::ShowChatsMeanwhile() {
    ShowMyId();
    RefreshMyPicture();
    ShowChatView();
    RefreshConversations();
    RefreshNearby();
}

void ChatCubeWindow::ShowMyId() {
    UltraIMProviderInfo info;
    if (!UltraIM_GetProviderInfo(providerId_, info)) return;
    myId_->SetText(GroupUserId(info.localUserId));
    // Me: four groups a line.
    std::string lines;
    for (size_t i = 0; i < info.localUserId.size(); ++i) {
        if (i > 0 && i % 16 == 0) lines += '\n';
        else if (i > 0 && i % 4 == 0) lines += ' ';
        lines += info.localUserId[i];
    }
    if (meId_) meId_->SetText(lines);
}

bool ChatCubeWindow::CanResume(const std::string& providerId) const {
    UltraIMProviderInfo info;
    return UltraIM_GetProviderInfo(providerId, info) && info.hasStoredSession &&
           info.connectionState == UltraIMConnectionState::Disconnected;
}

void ChatCubeWindow::StartOtherNetworks() {
    if (othersStarted_) return;
    othersStarted_ = true;
    if (CanResume(matrixProviderId_)) SignInToMatrix(true);
    if (CanResume(mastodonProviderId_)) SignInToMastodon(true);
    if (CanResume(signalProviderId_)) SignInToSignal(true);
    for (AccountForm* f : {&mattermost_, &zulip_, &xmpp_, &irc_}) {
        if (CanResume(f->providerId)) SignInToAccount(*f, true);
    }
}

void ChatCubeWindow::ResumeTelegram() {
    if (CanResume(telegramProviderId_)) SignInToTelegram(true);
}

void ChatCubeWindow::FinishCreatedProtection(UltraIMSignInProtection chosen, const std::string& password) {
    if (chosen == UltraIMSignInProtection::DeviceKey) return;
    // The authenticator to add is shown in Edit profile, the password (when
    // chosen with it) already set and filled in there.
    auto authenticator = [this, chosen, password]() {
        if (!UltraIM_ProtectionHasCode(chosen)) return;
        SetStatus(Tr("Add ChatCube to UltraAuthenticator to finish: scan the code in Edit profile."));
        profileWindow_->Show(window_.get(), chosen, password);
    };
    if (!UltraIM_ProtectionHasPassword(chosen)) {
        authenticator();
        return;
    }
    UltraIMProtectionChange change;
    change.protection = UltraIMSignInProtection::Password;
    change.newPassword = password;
    SetStatus(Tr("Encrypting your ID with your password\xE2\x80\xA6"));
    UltraIM_SetSignInProtection(providerId_, change, [this, authenticator](const UltraIMResult& r) {
        if (!r) {
            SetStatus(TrF("The password could not be set: {0} - set it in Edit profile.", r.message));
            return;
        }
        SetStatus(Tr("Your ID is protected by your password: ChatCube asks for it at every start."));
        authenticator();
    });
}

void ChatCubeWindow::EditProfile() {
    profileWindow_->Show(window_.get());
}

void ChatCubeWindow::RefreshMyPicture() {
    if (!myPicture_ || !myLogo_) return;
    UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (!myPicture_ || !myLogo_) return;
        if (r) NoteProfile(p);
        const bool show = r && p.pictureSupported && !p.picturePath.empty();
        UltraIMProviderInfo info;
        const bool known = UltraIM_GetProviderInfo(providerId_, info);
        if (show) {
            if (known) myPicture_->SetColorKey(info.localUserId);
            myPicture_->SetName(p.displayName);
            myPicture_->SetPicturePath(p.picturePath);
        }
        myPicture_->SetVisible(show);
        myLogo_->SetVisible(!show);
        // The compact bar's and the Me page's: the picture, or the initials of the name.
        if (r) myName_ = p.displayName;
        const std::string name = myName_.empty() ? std::string("ChatCube") : myName_;
        for (const auto& picture : {barPicture_, mePicture_}) {
            if (!picture) continue;
            if (known) picture->SetColorKey(info.localUserId);
            picture->SetName(name);
            picture->SetPicturePath(show ? p.picturePath : std::string());
        }
        UpdateMePage();
    });
}

void ChatCubeWindow::NoteProfile(const UltraIMAccountProfile& profile) {
    const bool waited = emailWaits_;
    emailWaits_ = profile.waitsForEmail;
    emailLinkFailed_ = profile.emailLinkFailed;
    emailToConfirm_ = profile.email;
    UpdateBanner();
    if (waited == emailWaits_) return;
    UpdateComposerPlaceholder();
    UpdateHeader();                         // calls can be made now, or not
    if (!emailWaits_ && profile.emailVerified) SetStatus(Tr("Your e-mail address is confirmed. You can chat now."));
}

void ChatCubeWindow::SendConfirmationAgain() {
    bannerSend_->SetDisabled(true);
    UltraIM_ResendContactCode(providerId_, UltraIMContactChannel::Email, [this](const UltraIMResult& r) {
        bannerSend_->SetDisabled(false);
        SetStatus(r ? Tr("A new link is on its way to your e-mail - the one before no longer works.") : r.message);
        OnProfileChanged();                 // whether it could be sent; or it is confirmed already
    });
}

std::string ChatCubeWindow::WhyNoChat(const std::string& providerId) const {
    if (providerId != providerId_ || !emailWaits_) return std::string();
    return emailToConfirm_.empty()
               ? Tr("Give your e-mail address in Edit profile first, and confirm it. Then you can chat.")
               : Tr("Confirm your e-mail address first: open the link in the e-mail we sent you. Then you can chat.");
}

bool ChatCubeWindow::MayChat(const std::string& providerId) {
    const std::string why = WhyNoChat(providerId);
    if (!why.empty()) SetStatus(why);
    return why.empty();
}

void ChatCubeWindow::OnProfileChanged() {
    profileWindow_->ConnectionChanged();    // Edit profile, when open, reads it again
    UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (!r) return;
        NoteProfile(p);
        const bool noLink = (p.recoveryAvailable || p.waitsForEmail) && p.emailLinkFailed;
        const bool noCode = p.phoneCodesAvailable && p.phoneCodeFailed;
        if (noLink && noCode)
            SetStatus(Tr("Neither the e-mail nor the SMS that confirms your profile could be sent - Edit profile sends them again."));
        else if (noLink)
            SetStatus(Tr("The e-mail with the link for your address could not be sent - Edit profile sends it again."));
        else if (noCode)
            SetStatus(Tr("The SMS with the code for your phone number could not be sent - Edit profile sends it again."));
        // Somebody confirmed the link texted to this ID's phone number, and
        // another computer is handed the ID at that time: the owner, or
        // whoever has the number now. Asked once for each such recovery.
        if (p.recoveryWaitingUntil <= 0 || p.recoveryWaitingUntil == recoveryWarned_) return;
        recoveryWarned_ = p.recoveryWaitingUntil;
        UltraCanvasAlert::Confirm(
            TrF("Somebody asked to recover your ChatCube ID on another computer and confirmed the link texted to "
                "your ID's phone number. That computer gets your ID on {0}.\n\n"
                "If that is you, answer No. If it is not, somebody else reads the SMS of your number: stop the "
                "recovery now, then take the phone number out of your profile.\n\nStop the recovery?",
                UltraLocalisation::FormatDateTime(static_cast<std::time_t>(p.recoveryWaitingUntil))),
            Tr("Your ChatCube ID is being recovered"),
            [this, alive = alive_](bool stop) {
                if (!stop || !*alive) return;
                UltraIM_StopRecovery(providerId_, [this, alive](const UltraIMResult& r) {
                    if (!*alive) return;
                    SetStatus(r ? Tr("The recovery was stopped. Nobody is handed your ChatCube ID.") : r.message);
                });
            },
            window_.get());
    });
}

void ChatCubeWindow::FetchTelegramCredentials(std::function<void()> then) {
    UltraIMProviderInfo telegramInfo;
    if (!UltraIM_GetProviderInfo(telegramProviderId_, telegramInfo)) {
        if (then) then();
        return;
    }
    UltraIM_FetchSharedCredentials(providerId_, telegramProviderId_,
                                   [this, then](const UltraIMResult& r, const UltraIMCredentials& c) {
        if (r) {
            telegramRelayApiId_ = c.apiId;
            telegramRelayApiHash_ = c.apiHash;
        } else {
            // No relay, or one without the keys: the user types them.
            telegramRelayApiId_.clear();
            telegramRelayApiHash_.clear();
        }
        UpdateTelegramForm();
        if (then) then();
    });
}

void ChatCubeWindow::RefreshConversations() {
    UltraIM_FetchConversations([this](const UltraIMResult&, const std::vector<UltraIMConversation>& list) {
        fillingList_ = true;
        chatsFetched_ = true;              // an empty list now means no chats
        conversations_->SetConversations(list);
        SelectActiveRow();
        fillingList_ = false;
        UpdateNetworkStats();
        // The newest chats' messages, so they open at once.
        PrefetchChats();
    });
}

// ======================================================= the chat list's menu

bool ChatCubeWindow::ProviderCan(const std::string& providerId, UltraIMCapabilityFlags capability) const {
    UltraIMProviderInfo info;
    return UltraIM_GetProviderInfo(providerId, info) && UltraIM_HasCapability(info.capabilities, capability);
}

void ChatCubeWindow::ShowConversationMenu(int row, int windowX, int windowY) {
    if (!window_ || row < 0 || row >= conversations_->GetRowCount()) return;
    // A copy: the list may change while the menu is open, so the actions
    // look the conversation up again by its id.
    const UltraIMConversation c = conversations_->Conversations()[static_cast<size_t>(row)];
    const std::string id = c.conversationId;
    const std::string provider = c.providerId.empty() ? providerId_ : c.providerId;
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(provider, info);
    const bool connected = info.connectionState == UltraIMConnectionState::Connected;
    const bool manage = connected && UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::ManageGroups);
    const bool leave = UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::LeaveConversation);
    const bool active = id == activeConversation_;

    // Sections, with a line between those that have something in them.
    std::vector<std::vector<MenuItemData>> sections(3);

    // ---- the conversation in the list
    std::vector<MenuItemData>& list = sections[0];
    // (The open one too, from the list a compact window shows in its place.)
    if (!active || (compact_ && !compactShowsChat_))
        list.push_back(MenuItemData::Action(Tr("Open"), MenuIconPath("chat"), [this, id]() { OpenConversation(id); }));
    if (c.unreadCount > 0 || conversations_->IsMarkedUnread(c)) {
        list.push_back(MenuItemData::Action(Tr("Mark as read"), MenuIconPath("mark-read"),
                                            [this, id]() { MarkConversationRead(id); }));
    } else if (!active) {
        list.push_back(MenuItemData::Action(Tr("Mark as unread"), MenuIconPath("mark-unread"),
                                            [this, id]() { SetMarkedUnread(id, true); }));
    }
    const bool pinned = conversations_->IsPinned(c);
    list.push_back(MenuItemData::Action(pinned ? Tr("Unpin") : Tr("Pin to top"), MenuIconPath(pinned ? "unpin" : "pin"),
                                        [this, id, pinned]() { SetPinned(id, !pinned); }));
    const bool muted = conversations_->IsMuted(c);
    list.push_back(MenuItemData::Action(muted ? Tr("Unmute") : Tr("Mute"), MenuIconPath(muted ? "unmute" : "mute"),
                                        [this, id, muted]() { SetMuted(id, !muted); }));

    // ---- the person, or the group
    std::vector<MenuItemData>& who = sections[1];
    if (c.isGroup) {
        who.push_back(MenuItemData::Action(Tr("Group settings\xE2\x80\xA6"), MenuIconPath("settings"),
                                           [this, id]() { OpenGroupEditor(id); }));
    }
    if (!c.isGroup) {
        const auto addCall = [&](bool video) {
            const UltraIMCapabilityFlags needed = video ? UltraIMCapabilityFlags::VideoCalls
                                                        : UltraIMCapabilityFlags::VoiceCalls;
            if (!UltraIM_HasCapability(info.capabilities, needed)) return;
            MenuItemData item = MenuItemData::Action(video ? Tr("Video call") : Tr("Voice call"),
                                                     MenuIconPath(video ? "video" : "call"),
                                                     [this, id, video]() { CallFromMenu(id, video); });
            item.enabled = callId_.empty() && UltraIM_CanCall(provider, id, video);
            who.push_back(item);
        };
        addCall(false);
        addCall(true);
        const std::string contact = c.directContactId;
        if (!contact.empty()) {
            who.push_back(MenuItemData::Action(provider == providerId_ ? Tr("Copy ChatCube ID") : Tr("Copy address"),
                                               MenuIconPath("copy-id"),
                                               [this, contact]() { CopyAddress(contact); }));
        }
        // Into one of the groups of the same network it is not in yet.
        if (manage && !contact.empty()) {
            std::vector<MenuItemData> groups;
            for (const UltraIMConversation& g : conversations_->All()) {
                if (!g.isGroup || g.providerId != c.providerId) continue;
                if (std::find(g.memberIds.begin(), g.memberIds.end(), contact) != g.memberIds.end()) continue;
                const std::string groupId = g.conversationId;
                groups.push_back(MenuItemData::Action(g.title, MenuIconPath("group"),
                                                      [this, groupId, contact]() { AddToGroup(groupId, contact); }));
            }
            if (!groups.empty()) who.push_back(MenuItemData::Submenu(Tr("Add to group"), MenuIconPath("group-add"), groups));
        }
    } else {
        // Every member with a menu of their own.
        const std::string me = info.localUserId;
        std::vector<MenuItemData> members;
        const long long total = MemberCount(c);
        long long listed = 0;
        for (const std::string& member : c.memberIds) {
            if (listed == static_cast<long long>(kMenuMembers)) break;
            ++listed;
            const bool self = member == me;
            std::vector<MenuItemData> actions;
            if (!self) {
                actions.push_back(MenuItemData::Action(Tr("Send a message"), MenuIconPath("chat"),
                                                       [this, provider, member]() { MessageMember(provider, member); }));
            }
            actions.push_back(MenuItemData::Action(Tr("Copy ID"), MenuIconPath("copy-id"),
                                                   [this, member]() { CopyAddress(member); }));
            // Someone else out: the owner's, where the network has one.
            if (manage && !self && (c.ownerId.empty() || c.ownerId == me)) {
                actions.push_back(MenuItemData::Action(Tr("Remove from group"), MenuIconPath("danger/person-remove"),
                                                       [this, id, member]() { RemoveMember(id, member); }));
            }
            // Blocking: the owner's, where the network keeps members out.
            if (!self && BlocksMembers(provider) && !c.ownerId.empty() && c.ownerId == me) {
                actions.push_back(MenuItemData::Action(Tr("Block"), MenuIconPath("danger/block"),
                                                       [this, id, member]() { BlockMember(id, member); }));
            }
            std::string name = self ? Tr("You") : MemberName(c, member);
            if (!c.ownerId.empty() && member == c.ownerId) name = TrF("{0} (owner)", name);
            members.push_back(MenuItemData::Submenu(name, MenuIconPath("person"), actions));
        }
        // A big group: the first ones, and a line saying how many more - also
        // those the network did not list (a supergroup's members past its first page).
        if (total > listed && listed > 0) {
            MenuItemData more = MenuItemData::Action(TrN("and {n} more", "and {n} more", total - listed),
                                                     MenuIconPath("more"), []() {});
            more.enabled = false;
            members.push_back(more);
        }
        if (!members.empty()) {
            who.push_back(MenuItemData::Submenu(TrF("Members ({0})", total), MenuIconPath("group"), members));
        }
        if (manage) {
            who.push_back(MenuItemData::Action(Tr("Add members"), MenuIconPath("person-add"),
                                               [this, id]() { AskToAddMembers(id); }));
            who.push_back(MenuItemData::Action(Tr("Rename group"), MenuIconPath("rename"),
                                               [this, id]() { AskToRenameGroup(id); }));
        }
        // A ChatCube group's owner: listed for everyone, or for its members alone.
        if (provider == providerId_ && !c.ownerId.empty() && c.ownerId == me) {
            const bool makePublic = !c.isPublic;
            who.push_back(MenuItemData::Action(makePublic ? Tr("Make public") : Tr("Make private"),
                                               MenuIconPath(makePublic ? "public" : "private"),
                                               [this, id, makePublic]() { SetGroupPublic(id, makePublic); }));
        }
    }

    // ---- out of it
    if (!c.isGroup && info.contactRequests) {
        sections[2].push_back(MenuItemData::Action(Tr("Block"), MenuIconPath("danger/block"),
                                                   [this, id]() { AskToBlock(id); }));
    }
    if (connected && info.reporting) {
        sections[2].push_back(MenuItemData::Action(Tr("Report\xE2\x80\xA6"), MenuIconPath("danger/report"),
                                                   [this, provider, id, name = c.title, group = c.isGroup]() {
                                                       if (provider == providerId_) ReportToRelay(id, {}, name, group);
                                                       else Report(provider, id, {});
                                                   }));
    }
    if (leave) {
        sections[2].push_back(MenuItemData::Action(c.isGroup ? Tr("Leave group") : Tr("Delete chat"),
                                                   MenuIconPath(c.isGroup ? "danger/leave" : "danger/delete"),
                                                   [this, id]() { AskToLeave(id); }));
    }

    conversationMenu_ = std::make_shared<UltraCanvasMenu>("cc-conversation-menu", 0, 0, 240, 0);
    conversationMenu_->SetMenuType(MenuType::PopupMenu);
    conversationMenu_->AddItem(MenuItemData::Header(c.title));
    bool first = true;
    for (const auto& section : sections) {
        if (section.empty()) continue;
        if (!first) conversationMenu_->AddItem(MenuItemData::Separator());
        first = false;
        for (const MenuItemData& item : section) conversationMenu_->AddItem(item);
    }
    if (OpenAsSheet(*conversationMenu_)) return;
    PopupElementSettings settings;
    conversationMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

void ChatCubeWindow::ApplyMarks() {
    fillingList_ = true;
    conversations_->SetMarks(marks_.pinned, marks_.unread, marks_.muted);
    SelectActiveRow();
    fillingList_ = false;
    if (conversationList_) conversationList_->RequestRedraw();
    UpdateUnreadSignals();      // a chat muted or unmuted counts, or not
}

void ChatCubeWindow::UpsertConversation(const UltraIMConversation& conversation) {
    fillingList_ = true;
    conversations_->Upsert(conversation);
    SelectActiveRow();
    fillingList_ = false;
    if (conversation.conversationId == activeConversation_) UpdateHeader();
    UpdateNetworkStats();
}

void ChatCubeWindow::SetPinned(const std::string& conversationId, bool pinned) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string key = ConversationListModel::MarkKey(*c);
    if (pinned) marks_.pinned.insert(key);
    else marks_.pinned.erase(key);
    marks_.Save();
    ApplyMarks();
}

void ChatCubeWindow::SetMuted(const std::string& conversationId, bool muted) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string key = ConversationListModel::MarkKey(*c);
    if (muted) marks_.muted.insert(key);
    else marks_.muted.erase(key);
    marks_.Save();
    // Muting takes away what it already announced.
    if (muted) alerts_->Withdraw(conversationId);
    ApplyMarks();
}

void ChatCubeWindow::SetMarkedUnread(const std::string& conversationId, bool unread) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string key = ConversationListModel::MarkKey(*c);
    if (unread) marks_.unread.insert(key);
    else marks_.unread.erase(key);
    marks_.Save();
    ApplyMarks();
}

void ChatCubeWindow::MarkConversationRead(const std::string& conversationId) {
    const UltraIMConversation* found = conversations_->Find(conversationId);
    if (!found) return;
    UltraIMConversation c = *found;
    UltraIM_MarkRead(c.providerId.empty() ? providerId_ : c.providerId, conversationId);
    if (c.unreadCount > 0) {
        c.unreadCount = 0;
        UpsertConversation(c);
    }
    if (conversations_->IsMarkedUnread(c)) SetMarkedUnread(conversationId, false);
}

void ChatCubeWindow::CallFromMenu(const std::string& conversationId, bool video) {
    if (conversationId != activeConversation_) OpenConversation(conversationId);
    StartCall(video);
}

void ChatCubeWindow::CopyAddress(const std::string& address) {
    if (address.empty()) return;
    if (SetClipboardText(address)) SetStatus(TrF("{0} is on the clipboard.", address));
}

// ---- Who is typing ------------------------------------------------------------
// Per conversation, each person typing and until when it is shown: a network
// says "typing" again every few seconds while it lasts, and not every one
// says when it stops - so it goes kTypingShownMs after the last word of it,
// or when that person's message arrives.

void ChatCubeWindow::SetTyping(const std::string& conversationId, const std::string& contactId, bool typing) {
    if (conversationId.empty() || contactId.empty()) return;
    auto it = typing_.find(conversationId);
    if (typing) {
        typing_[conversationId][contactId] = NowMs() + kTypingShownMs;
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->StartTimer(static_cast<unsigned>(kTypingShownMs + 100), false,
                            [this](TimerId) { ExpireTyping(); });
        }
    } else {
        if (it == typing_.end() || !it->second.erase(contactId)) return;
        if (it->second.empty()) typing_.erase(it);
    }
    ShowTyping(conversationId);
}

void ChatCubeWindow::ExpireTyping() {
    const int64_t now = NowMs();
    std::vector<std::string> changed;
    for (auto it = typing_.begin(); it != typing_.end();) {
        const size_t before = it->second.size();
        for (auto who = it->second.begin(); who != it->second.end();) {
            if (who->second <= now) who = it->second.erase(who);
            else ++who;
        }
        if (it->second.size() != before) changed.push_back(it->first);
        if (it->second.empty()) it = typing_.erase(it);
        else ++it;
    }
    for (const std::string& id : changed) ShowTyping(id);
}

void ChatCubeWindow::ShowTyping(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    conversations_->SetTyping(conversationId, c ? TypingText(*c) : std::string());
    if (conversationId == activeConversation_) UpdateHeader();
}

std::string ChatCubeWindow::TypingText(const UltraIMConversation& c) const {
    auto it = typing_.find(c.conversationId);
    if (it == typing_.end() || it->second.empty()) return std::string();
    // A chat with one person: just that they are typing - their name is above it.
    if (!c.isGroup) return Tr("typing\xE2\x80\xA6");
    std::vector<std::string> names;
    for (const auto& who : it->second) names.push_back(MemberName(c, who.first));
    std::sort(names.begin(), names.end());
    if (names.size() == 1) return TrF("{0} is typing\xE2\x80\xA6", names[0]);
    if (names.size() == 2) return TrF("{0} and {1} are typing\xE2\x80\xA6", names[0], names[1]);
    return TrF("{0} and others are typing\xE2\x80\xA6", names[0]);
}

std::string ChatCubeWindow::MemberName(const UltraIMConversation& group, const std::string& memberId) const {
    const auto named = group.memberNames.find(memberId);
    if (named != group.memberNames.end() && !named->second.empty()) return named->second;
    for (const UltraIMConversation& c : conversations_->All()) {
        if (!c.isGroup && c.providerId == group.providerId && c.directContactId == memberId && !c.title.empty())
            return c.title;
    }
    // Nobody we chat with: their ID, in groups of four for a ChatCube ID.
    return group.providerId == providerId_ ? GroupUserId(memberId) : memberId;
}

void ChatCubeWindow::MessageMember(const std::string& providerId, const std::string& memberId) {
    for (const UltraIMConversation& c : conversations_->All()) {
        if (!c.isGroup && c.providerId == providerId && c.directContactId == memberId) {
            OpenConversation(c.conversationId);
            return;
        }
    }
    if (!MayChat(providerId)) return;
    SetStatus(Tr("Opening the chat\xE2\x80\xA6"));
    UltraIM_AddContact(providerId, memberId, [this](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not open the chat: {0}", r.message));
            return;
        }
        UpsertConversation(c);
        SetStatus(std::string());
        OpenConversation(c.conversationId);
    });
}

void ChatCubeWindow::RemoveMember(const std::string& conversationId, const std::string& memberId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    const std::string name = MemberName(*c, memberId);
    const std::string question = TrF("Take {0} out of {1}?", name, c->title);
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Remove from group"),
                                               [this, provider, conversationId, memberId, name](bool yes) {
        if (!yes) return;
        UltraIM_RemoveGroupMember(provider, conversationId, memberId, [this, name](const UltraIMResult& r) {
            SetStatus(r ? TrF("{0} is no longer in the group.", name)
                        : TrF("Could not remove {0}: {1}", name, r.message));
        });
    }, window_.get());
}

void ChatCubeWindow::OpenGroupEditor(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c || !c->isGroup || !window_) return;
    UltraIMConversation group = *c;
    if (group.providerId.empty()) group.providerId = providerId_;
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(group.providerId, info);
    groupWindow_->Show(window_.get(), group, info.localUserId, group.providerId == providerId_,
                       BlocksMembers(group.providerId));
}

void ChatCubeWindow::OpenConversationInfo() {
    const UltraIMConversation* c = conversations_->Find(activeConversation_);
    if (!c || !window_) return;
    if (c->isGroup) {
        OpenGroupEditor(c->conversationId);
        return;
    }
    UltraIMConversation person = *c;
    if (person.providerId.empty()) person.providerId = providerId_;
    userWindow_->Show(window_.get(), person, person.providerId == providerId_);
}

void ChatCubeWindow::Report(const std::string& provider, const std::string& conversationId,
                            const std::vector<std::string>& messageIds, const std::string& optionId,
                            const std::string& text) {
    UltraIM_Report(provider, conversationId, messageIds, optionId, text,
                   [this, provider, conversationId, messageIds](const UltraIMResult& r, const UltraIMReportState& state) {
        if (!r) {
            SetStatus(TrF("Could not report it: {0}", r.message));
            return;
        }
        const std::string network = NetworkName(provider);
        switch (state.step) {
        case UltraIMReportStep::Done:
            SetStatus(TrF("Reported to the moderators of {0}.", network));
            return;
        case UltraIMReportStep::ChooseMessages:
            // The chat as a whole will not do for this reason.
            SetStatus(TrF("{0} needs the messages it is about: open the menu of one of them and choose Report.",
                          network));
            return;
        case UltraIMReportStep::AddText: {
            const bool optional = state.textOptional;
            const std::string next = state.optionId;
            UltraCanvasDialogManager::ShowInputDialog(
                optional ? Tr("Anything to add for the moderators? (You may leave it empty.)")
                         : Tr("Tell the moderators what is wrong:"),
                Tr("Report"), "", InputType::Text,
                [this, provider, conversationId, messageIds, optional, next](DialogResult result, const std::string& typed) {
                    const std::string words = Trim(typed);
                    if (result != DialogResult::OK) {
                        SetStatus(Tr("Nothing was reported."));
                        return;
                    }
                    if (words.empty() && !optional) {
                        SetStatus(Tr("The report needs a few words - nothing was reported."));
                        return;
                    }
                    Report(provider, conversationId, messageIds, next, words);
                }, window_.get());
            return;
        }
        case UltraIMReportStep::ChooseOption:
            break;
        }
        if (!window_) return;
        // The network's own reasons, in its words; one may lead to more.
        reportMenu_ = std::make_shared<UltraCanvasMenu>("cc-report-menu", 0, 0, 280, 0);
        reportMenu_->SetMenuType(MenuType::PopupMenu);
        reportMenu_->AddItem(MenuItemData::Header(state.title.empty() ? Tr("Why do you report it?") : state.title));
        for (const UltraIMReportOption& option : state.options) {
            const std::string chosen = option.id;
            reportMenu_->AddItem(MenuItemData::Action(option.text, "", [this, provider, conversationId, messageIds,
                                                                        chosen]() {
                Report(provider, conversationId, messageIds, chosen);
            }));
        }
        if (OpenAsSheet(*reportMenu_)) return;
        PopupElementSettings settings;
        const int x = std::max(16, (static_cast<int>(window_->GetWidth()) - 280) / 2);
        reportMenu_->OpenMenu(Point2Di(x, 88), *window_, settings);
    });
}

bool ChatCubeWindow::CanReport(const std::string& provider) const {
    UltraIMProviderInfo info;
    return UltraIM_GetProviderInfo(provider, info) && info.reporting &&
           info.connectionState == UltraIMConnectionState::Connected;
}

void ChatCubeWindow::ReportToRelay(const std::string& conversationId, const std::vector<std::string>& messageIds,
                                   const std::string& name, bool isGroup) {
    ChatCubeReportWindow::About about;
    about.name = name;
    about.isGroup = isGroup;
    about.messages = messageIds.size();
    reportWindow_->Show(window_.get(), about, [this, conversationId, messageIds](const std::string& reason,
                                                                                 const std::string& note,
                                                                                 ChatCubeReportWindow::Answer answer) {
        // The window asked for everything: the reason with '+' says that the
        // words were asked for, so an empty note is the answer (UltraIM_Report).
        UltraIM_Report(providerId_, conversationId, messageIds, note.empty() ? reason + "+" : reason, note,
                       [this, answer](const UltraIMResult& r, const UltraIMReportState&) {
            answer(r ? std::string() : TrF("Could not report it: {0}", r.message));
            if (r) SetStatus(Tr("Reported to the people who run the relay. Thank you."));
        });
    });
}

bool ChatCubeWindow::BlocksMembers(const std::string& provider) const {
    // ChatCube's own blocks, and Telegram's bans.
    return provider == providerId_ || provider == telegramProviderId_;
}

void ChatCubeWindow::BlockMember(const std::string& conversationId, const std::string& memberId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    const std::string name = MemberName(*c, memberId);
    const std::string question = TrF("Block {0}? They are taken out of {1} and cannot join it again until you "
                                     "unblock them.", name, c->title);
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Block"),
                                               [this, provider, conversationId, memberId, name](bool yes) {
        if (!yes) return;
        UltraIM_BlockGroupMember(provider, conversationId, memberId, [this, name](const UltraIMResult& r) {
            SetStatus(r ? TrF("{0} is blocked.", name) : TrF("Could not block {0}: {1}", name, r.message));
            groupWindow_->RefreshBlocked();
        });
    }, window_.get());
}

void ChatCubeWindow::AskToRenameGroup(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    const std::string current = c->title;
    UltraCanvasDialogManager::ShowInputDialog(Tr("The group's new name:"), Tr("Rename group"), current, InputType::Text,
                                              [this, provider, conversationId, current](DialogResult result,
                                                                                         const std::string& text) {
        const std::string title = Trim(text);
        if (result != DialogResult::OK || title.empty() || title == current) return;
        UltraIM_RenameGroup(provider, conversationId, title,
                            [this, title](const UltraIMResult& r, const UltraIMConversation& c) {
            if (!r) {
                SetStatus(TrF("Could not rename the group: {0}", r.message));
                return;
            }
            if (!c.conversationId.empty()) UpsertConversation(c);
            SetStatus(TrF("The group is called {0} now.", title));
        });
    }, window_.get());
}

void ChatCubeWindow::AskToAddMembers(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c || !window_) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    std::vector<PickablePerson> people = PeopleToPick(provider, c->memberIds);
    // With people to tick, the field is for the others.
    const std::string prompt = provider != providerId_
        ? Tr("The addresses of the people to add (@name:server), separated by commas:")
        : people.empty() ? Tr("The ChatCube IDs of the people to add, separated by commas:")
                         : Tr("Anyone else: their IDs, separated by commas");
    // Over the group's editor when it asked, else over the main window.
    UltraCanvasWindowBase* host = window_.get();
    if (groupWindow_->IsOpenFor(conversationId) && groupWindow_->Window()) host = groupWindow_->Window();
    addMembersWindow_->onAdd = [this, provider](const std::string& id, const std::vector<std::string>& ids) {
        if (!MayChat(provider)) return addMembersWindow_->Failed(WhyNoChat(provider));
        SetStatus(Tr("Adding to the group\xE2\x80\xA6"));
        UltraIM_AddGroupMembers(provider, id, ids,
                                [this, count = ids.size()](const UltraIMResult& r, const UltraIMConversation& c) {
            if (!r) {
                const std::string why = TrF("Could not add to the group: {0}", r.message);
                SetStatus(why);
                addMembersWindow_->Failed(why);
                return;
            }
            if (!c.conversationId.empty()) UpsertConversation(c);
            SetStatus(TrN("Added {n} person to the group.", "Added {n} people to the group.",
                          static_cast<long long>(count)));
            addMembersWindow_->Done();
        });
    };
    addMembersWindow_->Show(host, conversationId, c->title, std::move(people), prompt);
}

void ChatCubeWindow::AddToGroup(const std::string& groupId, const std::string& memberId) {
    const UltraIMConversation* g = conversations_->Find(groupId);
    if (!g) return;
    const std::string provider = g->providerId.empty() ? providerId_ : g->providerId;
    const std::string name = MemberName(*g, memberId);
    const std::string title = g->title;
    if (!MayChat(provider)) return;
    UltraIM_AddGroupMembers(provider, groupId, {memberId},
                            [this, name, title](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not add {0} to {1}: {2}", name, title, r.message));
            return;
        }
        if (!c.conversationId.empty()) UpsertConversation(c);
        SetStatus(TrF("Added {0} to {1}.", name, title));
    });
}

void ChatCubeWindow::AskToLeave(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    const bool group = c->isGroup;
    const std::string title = c->title;
    const std::string question = group
        ? TrF("Leave {0}? Its messages stop coming to you, and the others are told you left.", title)
        : TrF("Delete the chat with {0} and its messages on this computer? {0} keeps theirs.", title);
    UltraCanvasDialogManager::ShowConfirmation(question, group ? Tr("Leave group") : Tr("Delete chat"),
                                               [this, provider, conversationId, group, title](bool yes) {
        if (!yes) return;
        // The conversation leaves the list with the ConversationRemove that follows.
        UltraIM_LeaveConversation(provider, conversationId, [this, group, title](const UltraIMResult& r) {
            if (!r) {
                SetStatus(group ? TrF("Could not leave {0}: {1}", title, r.message)
                                : TrF("Could not delete the chat: {0}", r.message));
                return;
            }
            SetStatus(group ? TrF("You left {0}.", title) : TrF("Deleted the chat with {0}.", title));
        });
    }, window_.get());
}

std::shared_ptr<UltraCanvasContainer> ChatCubeWindow::BuildRequestBar() {
    requestBar_ = std::make_shared<UltraCanvasContainer>("cc-request-bar");
    requestBar_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    requestBar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    requestBar_->SetPadding(12, 18, 14, 18);
    OnLook(requestBar_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderTop(1, L().line);
    });
    requestTitle_ = MakeLabel("cc-request-title", "", 11.0f);
    requestTitle_->SetFontWeight(FontWeight::Bold);
    requestTitle_->SetWrap(TextWrap::WrapWord);
    requestBar_->AddChild(requestTitle_);
    requestText_ = MakeLabel("cc-request-text", "", 10.0f, &Look::inkMuted);
    requestText_->SetWrap(TextWrap::WrapWord);
    requestText_->SetSelectable(true);              // the ID in it is compared, or copied
    requestBar_->AddChild(requestText_);
    auto buttons = MakeRow("cc-request-buttons", 8);
    buttons->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    auto accept = MakeButton("cc-request-accept", TrC("request", "Accept"), 110, true);
    accept->SetOnClick([this]() { AcceptRequest(); });
    buttons->AddChild(accept);
    requestDelete_ = MakeButton("cc-request-delete", Tr("Delete"), 110);
    requestDelete_->SetOnClick([this]() { AskToLeave(activeConversation_); });
    buttons->AddChild(requestDelete_);
    requestBlock_ = MakeButton("cc-request-block", Tr("Block"), 110);
    requestBlock_->SetOnClick([this]() { AskToBlock(activeConversation_); });
    buttons->AddChild(requestBlock_);
    requestReport_ = MakeButton("cc-request-report", Tr("Report\xE2\x80\xA6"), 110);
    requestReport_->SetOnClick([this]() {
        const UltraIMConversation* c = conversations_->Find(activeConversation_);
        if (!c) return;
        // What the stranger wrote is what a request is reported for: it goes with it, and the window says so.
        if (activeProvider_ == providerId_)
            ReportToRelay(c->conversationId, messages_->NewestOfOthers(20), c->title, c->isGroup);
        else Report(activeProvider_, c->conversationId, {});
    });
    buttons->AddChild(requestReport_);
    requestBar_->AddChild(buttons);
    requestBar_->SetVisible(false);
    return requestBar_;
}

void ChatCubeWindow::UpdateRequestBar() {
    if (!requestBar_ || !inputRow_) return;
    const UltraIMConversation* c = conversations_->Find(activeConversation_);
    const bool request = c && c->isRequest;
    if (request && c->isGroup) {
        requestTitle_->SetText(Tr("Someone who is not one of your contacts put you into this group."));
        requestText_->SetText(Tr("Until you accept, the others do not see that you read this, or your picture."));
        requestDelete_->SetText(Tr("Leave group"));
    } else if (request) {
        requestTitle_->SetText(TrF("{0} wants to chat with you.", c->title));
        requestText_->SetText(TrF("Until you accept, they do not see whether you are online, that you read this, or "
                                  "your picture. Their ChatCube ID: {0}", GroupUserId(c->directContactId)));
        requestDelete_->SetText(Tr("Delete"));
    }
    if (request) requestBlock_->SetVisible(!c->isGroup);
    if (request) requestReport_->SetVisible(CanReport(activeProvider_));
    if (request == requestBar_->IsVisible()) return;
    requestBar_->SetVisible(request);
    inputRow_->SetVisible(!request);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::AcceptRequest() {
    if (!MayChat(activeProvider_)) return;
    // The chat's own field comes back with the ConversationUpdate that follows.
    UltraIM_AcceptRequest(activeProvider_, activeConversation_, [this](const UltraIMResult& r) {
        if (!r) SetStatus(TrF("Could not accept the request: {0}", r.message));
    });
}

void ChatCubeWindow::AskToBlock(const std::string& conversationId) {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (!c || c->isGroup) return;
    const std::string provider = c->providerId.empty() ? providerId_ : c->providerId;
    const std::string contact = c->directContactId.empty() ? conversationId : c->directContactId;
    const std::string name = c->title;
    const std::string question = TrF("Block {0}? This chat and its messages are deleted on this computer, and nothing "
                                     "{0} sends you reaches you until you unblock them. They are not told.", name);
    UltraCanvasDialogManager::ShowConfirmation(question, Tr("Block"), [this, provider, contact, name](bool yes) {
        if (!yes) return;
        UltraIM_BlockContact(provider, contact, [this, name](const UltraIMResult& r) {
            SetStatus(r ? TrF("{0} is blocked.", name) : TrF("Could not block {0}: {1}", name, r.message));
        });
    }, window_.get());
}

void ChatCubeWindow::CloseConversationView() {
    EndChoosing();
    KeepShownMessages();
    FinishVoiceRecording(false);
    CloseVideoRecorder(false);
    StopVoicePlayback();
    CloseVideoPlayer();
    // The chat is gone (left, deleted, signed out of): what its composer
    // held goes with it.
    StashDraft();
    DropDraft(activeConversation_);
    ClearComposerMode();
    ClearSearch(false);
    searchOpen_ = false;
    searchRow_->SetVisible(false);
    activeConversation_.clear();
    messages_->Clear();
    ScrollToEnd();      // no Down button, no blink, for the next chat
    messagesBox_->SetVisible(false);
    emptyHint_->SetVisible(true);
    UpdateHeader();
}

void ChatCubeWindow::CopyMyId() {
    UltraIMProviderInfo info;
    if (!UltraIM_GetProviderInfo(providerId_, info) || info.localUserId.empty()) return;
    if (SetClipboardText(info.localUserId))
        SetStatus(Tr("Your ChatCube ID is on the clipboard - send it to the people who should reach you."));
}

void ChatCubeWindow::AddContact() {
    const std::string id = Trim(contactId_->GetText());
    if (id.empty()) return;
    AddContactById(id);
}

void ChatCubeWindow::AddContactById(const std::string& id) {
    // More than one signed-in network takes this address (@user: Telegram and
    // Mattermost; an e-mail: Zulip and Mattermost): which one is asked.
    std::vector<std::pair<std::string, std::string>> connected;     // provider, name
    for (const std::string& provider : ProvidersOfAddress(id)) {
        UltraIMProviderInfo info;
        if (UltraIM_GetProviderInfo(provider, info) && info.connectionState == UltraIMConnectionState::Connected)
            connected.push_back({provider, info.displayName.empty() ? provider : info.displayName});
    }
    if (connected.size() > 1 && window_) {
        networkMenu_ = std::make_shared<UltraCanvasMenu>("cc-network-menu", 0, 0, 220, 0);
        networkMenu_->SetMenuType(MenuType::PopupMenu);
        networkMenu_->AddItem(MenuItemData::Header(TrF("Add {0} - on which network?", id)));
        for (const auto& [provider, name] : connected) {
            const std::string chosen = provider;
            const std::string icon = provider == providerId_ ? MenuIconPath("chat") : IconPath(provider);
            networkMenu_->AddItem(MenuItemData::Action(name, icon, [this, chosen, id]() { AddContactOn(chosen, id); }));
        }
        if (OpenAsSheet(*networkMenu_)) return;
        PopupElementSettings settings;
        networkMenu_->OpenMenu(Point2Di(16, 88), *window_, settings);
        return;
    }
    // Several networks could take it and none is signed in: say which.
    const std::vector<std::string> candidates = ProvidersOfAddress(id);
    if (connected.empty() && candidates.size() > 1) {
        std::string names;
        for (const std::string& provider : candidates) {
            names += (names.empty() ? "" : ", ") + NetworkName(provider);
        }
        SetStatus(TrF("Sign in to one of these first: {0}", names));
        return;
    }
    AddContactOn(ProviderOfAddress(id), id);
}

void ChatCubeWindow::AddContactOn(const std::string& provider, const std::string& address) {
    if (!MayChat(provider)) return;
    // An xmpp: link is the address after it.
    const std::string id = address.rfind("xmpp:", 0) == 0  ? address.substr(5)
                           : address.rfind("irc:", 0) == 0 ? address.substr(4)
                                                           : address;
    SetStatus(Tr("Adding contact\xE2\x80\xA6"));
    UltraIM_AddContact(provider, id, [this](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not add the contact: {0}", r.message));
            return;
        }
        contactId_->SetText("");
        conversations_->Upsert(c);
        SetStatus(TrF("Added {0}", c.title));
        OpenConversation(c.conversationId);
        RefreshNearby();
    });
}

// ============================================================ the messengers

bool ChatCubeWindow::NetworkConnected(const std::string& providerId) const {
    // Its state alone: the provider's whole info would read its kept sign-in
    // too, slow enough that the Add messenger menu, which asks this of every
    // network, came most of a second after the click.
    const UltraIMConnectionState state = UltraIM_GetConnectionState(providerId);
    return state == UltraIMConnectionState::Connected || state == UltraIMConnectionState::Reconnecting;
}

void ChatCubeWindow::OpenAddMessengerMenu() {
    if (!window_ || !addMessenger_) return;
    addMessengerMenu_ = std::make_shared<UltraCanvasMenu>("cc-add-messenger-menu", 0, 0, 220, 0);
    addMessengerMenu_->SetMenuType(MenuType::PopupMenu);
    int items = 0;
    for (const auto& network : Networks()) {
        const std::string id = network.first;
        if (id == providerId_ || !NetworkAvailable(id) || NetworkConnected(id)) continue;
        // After the menu has gone: the choice opens a window
        addMessengerMenu_->AddItem(MenuItemData::Action(network.second, IconPath(id), [this, id]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, id, alive = std::weak_ptr<bool>(alive_)]() {
                    if (auto a = alive.lock(); a && *a) AddMessenger(id);
                });
            }
        }));
        ++items;
    }
    if (items == 0) return;
    if (OpenAsSheet(*addMessengerMenu_, Tr("Add a messenger"))) return;
    addMessengerMenu_->OpenMenuAnchored(WindowRectOf(*addMessenger_), *window_, PopupElementSettings());
}

void ChatCubeWindow::AddMessenger(const std::string& providerId) {
    UltraIMProviderInfo info;
    if (!LoadNetwork(providerId, info)) {
        SetStatus(TrF("The {0} module was not found (Plugins/UltraIM).", NetworkName(providerId)));
        return;
    }
    // Connected meanwhile (a stored session that was still signing in): it
    // has its row, and nothing to ask.
    if (NetworkConnected(providerId)) {
        UpdateNetworkRows();
        return;
    }
    ShowAccountForm(providerId);
}

std::vector<std::pair<std::string, std::shared_ptr<UltraCanvasContainer>>> ChatCubeWindow::AccountForms() const {
    return {{matrixProviderId_, matrixForm_},       {telegramProviderId_, telegramForm_},
            {mastodonProviderId_, mastodonForm_},   {mattermost_.providerId, mattermost_.form},
            {zulip_.providerId, zulip_.form},       {signalProviderId_, signalForm_},
            {xmpp_.providerId, xmpp_.form},         {irc_.providerId, irc_.form}};
}

void ChatCubeWindow::ShowAccountForm(const std::string& providerId) {
    if (!window_ || !accountPage_) return;
    const auto forms = AccountForms();
    const bool known = std::any_of(forms.begin(), forms.end(),
                                   [&](const auto& form) { return form.first == providerId && form.second; });
    if (!known) return;
    const std::string heading = TrF("{0} account", NetworkName(providerId));
    const std::string title = heading + " - ChatCube";
    const bool open = accountWindow_ && !accountClosed_;
    if (!open) {
        CloseAccountWindow();
        WindowConfig wc;
        wc.title = title;
        // As wide as a form; as tall as the one shown, which the window
        // follows by itself (a QR code makes it taller, the next step shorter).
        wc.width = kAccountWindowWidth;
        wc.minWidth = kAccountWindowWidth;
        wc.maxWidth = kAccountWindowWidth;
        wc.height = 260;
        wc.minHeight = 120;
        wc.autoResizeToContent = true;
        wc.resizable = false;
        wc.minimizable = false;
        wc.maximizable = false;
        wc.type = WindowType::Dialog;
        wc.backgroundColor = L().ground;
        // Over the main window, centred on it and on its monitor: Create
        // does that for a window with a parent and no place of its own.
        wc.parentWindow = window_.get();
        accountWindow_ = CreateWindow(wc);
        if (!accountWindow_ || !accountWindow_->IsCreated()) {
            accountWindow_.reset();
            SetStatus(Tr("The sign-in window could not be opened."));
            return;
        }
        accountClosed_ = false;
        OnLook(accountWindow_, [](UltraCanvasWindow& w) {
            w.SetBackgroundColor(L().ground);
            w.RequestRedraw();
        });
        accountWindow_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        accountWindow_->AddChild(accountPage_);
        // Closed by its x, by Escape or with the main window: the forms
        // stay (a sign-in under way goes on, and is shown again when the
        // window is), out of a window that is going.
        accountWindow_->onWindowClosed = [this]() {
            accountClosed_ = true;
            accountNetwork_.clear();
            if (accountWindow_ && accountPage_) accountWindow_->RemoveChild(accountPage_);
        };
        accountWindow_->eventCallback = [this](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
                CloseAccountWindow();
                return true;
            }
            return false;
        };
    }
    // One form at a time, under the network's name.
    for (const auto& form : forms) {
        if (form.second) form.second->SetVisible(form.first == providerId);
    }
    accountNetwork_ = providerId;
    accountHeading_->SetText(heading);
    // What the network said last ("the session ended - sign in again").
    const auto said = providerStatus_.find(providerId);
    SetAccountStatus(said == providerStatus_.end() ? std::string() : said->second);
    if (providerId == telegramProviderId_) UpdateTelegramForm();
    accountPage_->InvalidateLayout();
    if (open) {
        accountWindow_->SetWindowTitle(title);
        accountWindow_->RaiseAndFocus();
    } else {
        accountWindow_->Show();
    }
    accountWindow_->RequestRedraw();
}

void ChatCubeWindow::HideAccountForm(const std::string& providerId) {
    if (!accountNetwork_.empty() && accountNetwork_ == providerId) CloseAccountWindow();
}

void ChatCubeWindow::CloseAccountWindow() {
    if (accountWindow_) {
        if (!accountClosed_) accountWindow_->Close();
        // (onWindowClosed took the page out; a window that never told is asked to here.)
        if (accountPage_) accountWindow_->RemoveChild(accountPage_);
        accountWindow_.reset();
    }
    accountClosed_ = true;
    accountNetwork_.clear();
}

void ChatCubeWindow::UpdateNetworkRows() {
    if (!networkRows_ || !conversations_) return;
    std::vector<std::pair<std::string, std::string>> connected;     // provider id, name
    bool anyToAdd = false;
    for (const auto& network : Networks()) {
        if (network.first == providerId_) continue;
        if (NetworkConnected(network.first)) connected.emplace_back(network.first, network.second);
        else if (NetworkAvailable(network.first)) anyToAdd = true;
    }
    // ChatCube's own chats have a row once another messenger is connected:
    // with one network there is nothing to choose between.
    if (!connected.empty()) connected.insert(connected.begin(), {providerId_, NetworkName(providerId_)});
    // Nothing left to add: the button goes, and the group's takes the row.
    if (addMessengerShown_ != anyToAdd) {
        addMessengerShown_ = anyToAdd;
        ApplySidebarPage();
    }
    bool same = connected.size() == networkRowList_.size();
    for (size_t i = 0; same && i < connected.size(); ++i) same = connected[i].first == networkRowList_[i].providerId;
    if (!same) {
        networkRows_->ClearChildren();
        networkRowList_.clear();
        for (const auto& [id, name] : connected) {
            const bool own = id == providerId_;
            NetworkRow row;
            row.providerId = id;
            auto line = MakeRow("cc-network-" + id, 6);
            // The logo and the name: a switch - on, the chat list shows this
            // messenger's chats only (with those of the others switched on).
            row.name = MakeIconButton("cc-network-name-" + id, own ? "group" : id, name, 120, false, true);
            if (own) {
                row.name->SetIcon(NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png"));
                row.name->SetUseIconAsMask(false);
            }
            row.name->SetTextAlign(TextAlignment::Left);
            row.name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row.name->SetOnClick([this, id]() { ToggleNetworkFilter(id); });
            row.name->SetTooltip(TrF("Show only the chats of {0} - click again for all", name));
            line->AddChild(row.name);
            // How many messages are new: nothing while none is.
            row.news = std::make_shared<UltraCanvasBadge>("cc-network-news-" + id);
            row.news->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            BadgeStyle pill = row.news->GetStyle();
            pill.height = 20.0f;
            pill.paddingH = 8.0f;
            pill.fontSize = 9.0f;
            pill.borderWidth = 1.0f;
            row.news->SetStyle(pill);
            // A click on the count goes to this messenger's chats, as one on
            // its name does.
            row.news->SetMouseCursor(UCMouseCursor::Hand);
            row.news->SetTooltip(TrF("Show only the chats of {0} - click again for all", name));
            row.news->onClick = [this, id]() { ToggleNetworkFilter(id); };
            line->AddChild(row.news);
            // The arrow: the account's menu (ChatCube's own is Edit profile
            // and the settings, at the top), its tooltip how the account stands.
            if (own) {
                row.news->SetMargin(0, kNetworkArrow + 8, 0, 0);
            } else {
                row.more = MakeIconButton("cc-network-more-" + id, "chevron-down", "", kNetworkArrow, false, true);
                row.more->SetIconSize(14, 14);
                row.more->GetStyle().cornerRadius = 8.0f;
                row.more->SetMargin(0, 2, 0, 0);
                row.more->SetOnClick([this, id]() { ShowNetworkMenu(id); });
                const auto said = providerStatus_.find(id);
                row.more->SetTooltip(said == providerStatus_.end() ? name : TrF("{0}: {1}", name, said->second));
                line->AddChild(row.more);
            }
            networkRows_->AddChild(line);
            networkRowList_.push_back(row);
        }
        networkRowsShown_ = !networkRowList_.empty();
        ApplySidebarPage();
        // A messenger that went takes its switch with it.
        std::set<std::string> still;
        for (const NetworkRow& row : networkRowList_) {
            if (networkFilter_.count(row.providerId) > 0) still.insert(row.providerId);
        }
        if (still != networkFilter_) {
            networkFilter_ = std::move(still);
            ApplyNetworkFilter();
        }
    }
    UpdateNetworkStats();
    UpdateMessengerList();
    UpdateMePage();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::UpdateNetworkStats() {
    if (!conversations_) return;
    const int64_t now = NowMs();
    bool anyFresh = false;
    for (NetworkRow& row : networkRowList_) {
        int unread = 0;
        bool fresh = false;
        for (const UltraIMConversation& c : conversations_->All()) {
            if (c.providerId != row.providerId || c.unreadCount <= 0) continue;
            unread += c.unreadCount;
            if (c.lastMessageTimeMs > 0 && now - c.lastMessageTimeMs < kFreshMessageMs) fresh = true;
        }
        // The new messages alone: how many chats they are in took room the
        // row has not got (the list says which chats).
        if (unread != row.unread) {
            row.unread = unread;
            row.news->SetText(unread > 0 ? TrN("{n} new message", "{n} new messages", unread) : Tr("No new messages"));
        }
        row.fresh = fresh;
        anyFresh = anyFresh || fresh;
    }
    // The blink runs while a pill has something fresh to show; every tick
    // counts again, so it stops by itself once the half hour is over.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (anyFresh && !networkBlinkTimer_ && app) {
        networkBlinkOn_ = true;
        networkBlinkTimer_ = app->StartTimer(kNetworkBlinkMs, true, [this](TimerId) {
            networkBlinkOn_ = !networkBlinkOn_;
            UpdateNetworkStats();
        });
    } else if (!anyFresh && networkBlinkTimer_) {
        if (app) app->StopTimer(networkBlinkTimer_);
        networkBlinkTimer_ = 0;
        networkBlinkOn_ = false;
    }
    ColourNetworkRows();
}

// With nothing new the words are quiet, on the sidebar itself. A pill with
// new messages is filled with the accent; one with a fresh message blinks
// between that and its outline alone, the figures staying readable in both.
void ChatCubeWindow::ColourNetworkRows() {
    for (NetworkRow& row : networkRowList_) {
        // The switch: on, the name stands on the tint a selected chat has.
        const bool on = networkFilter_.count(row.providerId) > 0;
        ButtonStyle& name = row.name->GetStyle();
        name.normalColor = on ? L().accentSoft : Colors::Transparent;
        name.borderColor = on ? L().accent : L().line;
        name.borderWidth = on ? 1.0f : 0.0f;
        row.name->RequestRedraw();
        BadgeStyle& pill = row.news->GetStyle();
        if (row.unread <= 0) {
            pill.textColor = L().inkMuted;
            pill.borderColor = L().sidebar;
            row.news->SetColor(L().sidebar);
            continue;
        }
        const bool lit = !row.fresh || networkBlinkOn_;
        pill.textColor = lit ? L().onAccent : L().accent;
        pill.borderColor = L().accent;
        row.news->SetColor(lit ? L().accent : L().sidebar);
    }
}

// A row's switch pressed: its messenger's chats alone in the list, with
// those of the other switches that are on; none on, every chat.
void ChatCubeWindow::ToggleNetworkFilter(const std::string& providerId) {
    if (networkFilter_.erase(providerId) == 0) networkFilter_.insert(providerId);
    ApplyNetworkFilter();
}

void ChatCubeWindow::ApplyNetworkFilter() {
    if (!conversations_ || !conversationList_) return;
    fillingList_ = true;
    conversations_->SetProviderFilter(networkFilter_);
    SelectActiveRow();
    fillingList_ = false;
    ColourNetworkRows();
    conversationList_->RequestRedraw();
}

// The open chat's row selected - or no row, when the list does not show it.
// Called with fillingList_ set: the selection changing opens nothing.
void ChatCubeWindow::SelectActiveRow() {
    if (!conversations_ || !conversationList_) return;
    const int row = conversations_->FindRow(activeConversation_);
    if (row >= 0) conversationList_->GetSelection()->Select(row);
    else conversationList_->GetSelection()->Clear();
}

void ChatCubeWindow::ShowNetworkMenu(const std::string& providerId) {
    if (!window_) return;
    const auto found = std::find_if(networkRowList_.begin(), networkRowList_.end(),
                                    [&](const NetworkRow& row) { return row.providerId == providerId; });
    if (found == networkRowList_.end()) return;
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(providerId, info);
    // After the menu has gone: an action opens a dialog, or takes the row away
    const auto later = [this](std::function<void()> action) {
        return [action, alive = std::weak_ptr<bool>(alive_)]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([action, alive]() {
                    if (auto a = alive.lock(); a && *a) action();
                });
            }
        };
    };
    networkRowMenu_ = std::make_shared<UltraCanvasMenu>("cc-network-menu", 0, 0, 250, 0);
    networkRowMenu_->SetMenuType(MenuType::PopupMenu);
    networkRowMenu_->AddItem(MenuItemData::Header(NetworkName(providerId)));
    if (found->unread > 0) {
        networkRowMenu_->AddItem(MenuItemData::Action(Tr("Open the newest unread chat"), MenuIconPath("mark-unread"),
                                                      later([this, providerId]() { OpenNewestUnread(providerId); })));
    }
    // A Matrix account's keys to its encrypted rooms, to keep or to move -
    // or why there are none.
    if (providerId == matrixProviderId_) {
        if (UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::E2EEncryption)) {
            networkRowMenu_->AddItem(MenuItemData::Action(Tr("Export keys"), MenuIconPath("export-keys"),
                                                          later([this]() { ExportMatrixKeys(); })));
            networkRowMenu_->AddItem(MenuItemData::Action(Tr("Import keys"), MenuIconPath("import-keys"),
                                                          later([this]() { ImportMatrixKeys(); })));
        } else {
            SetStatus(Tr("Matrix: this ChatCube was built without end-to-end encryption."));
        }
    }
    networkRowMenu_->AddItem(MenuItemData::Separator());
    networkRowMenu_->AddItem(MenuItemData::Action(Tr("Sign out"), MenuIconPath("sign-out"),
                                                  later([this, providerId]() { SignOutOf(providerId); })));
    if (OpenAsSheet(*networkRowMenu_, NetworkName(providerId))) return;
    networkRowMenu_->OpenMenuAnchored(WindowRectOf(found->more ? *found->more : *found->name), *window_,
                                      PopupElementSettings());
}

void ChatCubeWindow::OpenNewestUnread(const std::string& providerId) {
    const UltraIMConversation* newest = nullptr;
    for (const UltraIMConversation& c : conversations_->All()) {
        if (c.providerId != providerId || c.unreadCount <= 0) continue;
        if (!newest || c.lastMessageTimeMs > newest->lastMessageTimeMs) newest = &c;
    }
    // A copy of the id: opening the chat changes the list it came from.
    if (newest) OpenConversation(std::string(newest->conversationId));
}

void ChatCubeWindow::UpdateTelegramForm() {
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(telegramProviderId_, info);
    const UltraIMAuthStep step = info.authStep;
    const bool start = step == UltraIMAuthStep::Idle || step == UltraIMAuthStep::PhoneNumber;
    // The application's keys come from the relay when it has them; the
    // fields are for a relay without, or a ChatCube with no relay.
    const bool keysFromRelay = !telegramRelayApiId_.empty() && !telegramRelayApiHash_.empty();
    // Waiting for the phone to scan: the hint is the link, shown as the QR
    // code, and the words say what to do with it.
    const bool scan = step == UltraIMAuthStep::OtherDevice;
    telegramPhone_->SetVisible(start);
    telegramApiId_->SetVisible(start && !keysFromRelay);
    telegramApiHash_->SetVisible(start && !keysFromRelay);
    telegramCode_->SetVisible(step == UltraIMAuthStep::Code);
    telegramHint_->SetVisible((step == UltraIMAuthStep::Code && !info.authHint.empty()) || scan);
    telegramHint_->SetText(step == UltraIMAuthStep::Code ? info.authHint
                           : scan ? Tr("Scan this with the Telegram app on your phone: Settings, Devices, "
                                       "Link Desktop Device. No code is needed; the two-step password "
                                       "is asked for here afterwards, if your account has one.")
                                  : std::string());
    telegramQr_->SetVisible(scan);
    if (scan) telegramQr_->SetContent(info.authHint);
    telegramResend_->SetVisible(step == UltraIMAuthStep::Code && !info.authResendHint.empty());
    if (!info.authResendHint.empty()) telegramResend_->SetText(info.authResendHint);
    telegramPassword_->SetVisible(step == UltraIMAuthStep::Password);
    telegramName_->SetVisible(step == UltraIMAuthStep::Registration);
    if (step == UltraIMAuthStep::Code) telegramCode_->SetPlaceholder(Tr("The code"));
    if (step == UltraIMAuthStep::Password && !info.authHint.empty()) telegramPassword_->SetPlaceholder(info.authHint);
    telegramNext_->SetText(start ? Tr("Send me the code") : scan ? Tr("Use my phone number instead") : Tr("Sign in to Telegram"));
    telegramQrButton_->SetVisible(start || step == UltraIMAuthStep::Code);
    telegramQrButton_->SetText(start ? Tr("Sign in with a QR code instead") : Tr("Scan a QR code instead"));
    if (accountWindow_ && !accountClosed_) accountWindow_->RequestRedraw();
}

void ChatCubeWindow::SignInToTelegram(bool stored) {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::PhoneOTP;
    if (!stored) {
        UltraIMProviderInfo info;
        UltraIM_GetProviderInfo(telegramProviderId_, info);
        switch (info.authStep) {
            case UltraIMAuthStep::Code:         credentials.otpCode = Trim(telegramCode_->GetText()); break;
            case UltraIMAuthStep::Password:     credentials.password = telegramPassword_->GetText(); break;
            case UltraIMAuthStep::Registration: credentials.displayName = Trim(telegramName_->GetText()); break;
            case UltraIMAuthStep::OtherDevice:
                // Back from the QR code to the number: Telegram takes none
                // while the code waits, so the sign-in starts over, with the
                // form back at the number.
                UltraIM_SignOut(telegramProviderId_);
                UpdateTelegramForm();
                return;
            default:
                credentials.phoneNumber = Trim(telegramPhone_->GetText());
                credentials.apiId = Trim(telegramApiId_->GetText());
                credentials.apiHash = Trim(telegramApiHash_->GetText());
                if (credentials.phoneNumber.empty()) {
                    SetFormStatus(Tr("Telegram: enter your phone number with its country code, or sign in with a QR code."));
                    return;
                }
                break;
        }
        telegramNext_->SetDisabled(true);
    }
    SendTelegramSignIn(std::move(credentials), stored);
}

void ChatCubeWindow::SignInToTelegramByQrCode() {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::QRCode;
    credentials.apiId = Trim(telegramApiId_->GetText());
    credentials.apiHash = Trim(telegramApiHash_->GetText());
    telegramNext_->SetDisabled(true);
    telegramQrButton_->SetDisabled(true);
    SendTelegramSignIn(std::move(credentials), false);
}

void ChatCubeWindow::SendTelegramSignIn(UltraIMCredentials credentials, bool stored) {
    // The relay's keys, unless the user typed a pair (a relay without them,
    // or their own application).
    if (credentials.apiId.empty() || credentials.apiHash.empty()) {
        credentials.apiId = telegramRelayApiId_;
        credentials.apiHash = telegramRelayApiHash_;
    }
    SetProviderStatus(telegramProviderId_,
                      credentials.loginType == UltraIMLoginType::QRCode ? Tr("asking Telegram for a QR code\xE2\x80\xA6")
                                                                         : Tr("signing in\xE2\x80\xA6"));
    UltraIM_SignIn(telegramProviderId_, credentials, [this, stored](const UltraIMResult& r) {
        telegramNext_->SetDisabled(false);
        telegramQrButton_->SetDisabled(false);
        if (r.code == UltraIMResultCode::NeedsInput) {
            UpdateTelegramForm();
            // A stored session that asks again has ended: the status line
            // says so, and "Add messenger" opens the form - no window opens
            // by itself at the start.
            if (stored) {
                SetProviderStatus(telegramProviderId_, Tr("the session ended - sign in again"));
                return;
            }
            // The hint, except the QR code's: that is the link, with the
            // sign-in token in it, and the form shows it as the code.
            UltraIMProviderInfo info;
            UltraIM_GetProviderInfo(telegramProviderId_, info);
            SetProviderStatus(telegramProviderId_, info.authStep == UltraIMAuthStep::OtherDevice
                                                       ? Tr("scan the QR code with your phone's Telegram app")
                                                       : r.message);
            return;
        }
        if (!r) {
            SetProviderStatus(telegramProviderId_, r.message);
            UpdateTelegramForm();
            return;
        }
        // Nothing of the sign-in is kept here: TDLib keeps the session.
        telegramCode_->SetText("");
        telegramPassword_->SetText("");
        HideAccountForm(telegramProviderId_);
        RefreshConversations();
    });
}

void ChatCubeWindow::ExportMatrixKeys() {
    UltraCanvasFileLoader::RequestNewDocumentPassword(window_.get(), [this](bool proceed, const std::string& passphrase) {
        if (!proceed) return;
        SetStatus(Tr("Matrix: exporting the room keys\xE2\x80\xA6"));
        UltraIM_ExportEncryptionKeys(matrixProviderId_, passphrase, [this](const UltraIMResult& r, const std::string& data) {
            if (!r) {
                SetStatus(TrF("Matrix: {0}", r.message));
                return;
            }
            FileDialogOptions opts;
            opts.SetTitle(Tr("Save the Matrix room keys"))
                .SetDefaultFileName("matrix-room-keys.txt")
                .AddFilter(Tr("Matrix room keys"), std::vector<std::string>{"txt"})
                .AddFilter(Tr("All files"), std::vector<std::string>{"*"})
                .SetParentWindow(window_.get());
            UltraCanvasFileLoader::SaveFileDialog(opts, [this, data](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK || path.empty()) return;
                // The provider wrote the format; the file is the user's.
                std::FILE* f = OpenFileUtf8(path, "wb");
                const bool written = f && std::fwrite(data.data(), 1, data.size(), f) == data.size();
                if (f) std::fclose(f);
                SetStatus(written ? TrF("Matrix: room keys saved to {0}", path) : TrF("Matrix: could not write {0}", path));
            });
        });
    });
}

void ChatCubeWindow::ImportMatrixKeys() {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Import Matrix room keys"))
        .AddFilter(Tr("Matrix room keys"), std::vector<std::string>{"txt"})
        .AddFilter(Tr("All files"), std::vector<std::string>{"*"})
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        const FileBytesResult file = UltraCanvasFileLoader::LoadFile(path);
        if (!file.success) {
            SetStatus(TrF("Matrix: {0}", file.error));
            return;
        }
        const std::string data(file.bytes.begin(), file.bytes.end());
        UltraCanvasFileLoader::RequestDocumentPassword(path, window_.get(),
                                                       [this, data](bool proceed, const std::string& passphrase) {
            if (!proceed) return;
            SetStatus(Tr("Matrix: importing the room keys\xE2\x80\xA6"));
            UltraIM_ImportEncryptionKeys(matrixProviderId_, data, passphrase, [this](const UltraIMResult& r, int imported) {
                SetStatus(r ? TrN("Matrix: {n} room key imported", "Matrix: {n} room keys imported", imported)
                          : TrF("Matrix: {0}", r.message));
                if (r) RefreshConversations();
            });
        });
    });
}

void ChatCubeWindow::SignInToMatrix(bool stored) {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::UsernamePassword;
    if (!stored) {
        credentials.server = Trim(matrixServer_->GetText());
        credentials.username = Trim(matrixUser_->GetText());
        credentials.password = matrixPassword_->GetText();
        if (credentials.username.empty() || credentials.password.empty()) {
            SetFormStatus(Tr("Matrix: enter your user name and password."));
            return;
        }
        matrixSignIn_->SetDisabled(true);
    }
    SetProviderStatus(matrixProviderId_, Tr("signing in\xE2\x80\xA6"));
    UltraIM_SignIn(matrixProviderId_, credentials, [this, stored](const UltraIMResult& r) {
        if (!stored) matrixSignIn_->SetDisabled(false);
        if (!r) {
            SetProviderStatus(matrixProviderId_, r.message);
            return;
        }
        matrixPassword_->SetText("");      // not kept: the session token is
        HideAccountForm(matrixProviderId_);
        RefreshConversations();
    });
}

void ChatCubeWindow::SignInToMastodon(bool stored) {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::SsoOidc;
    if (!stored) {
        credentials.server = Trim(mastodonServer_->GetText());
        if (credentials.server.empty()) {
            SetFormStatus(Tr("Mastodon: enter your server, e.g. mastodon.social."));
            return;
        }
        mastodonSignIn_->SetDisabled(true);
    }
    SetProviderStatus(mastodonProviderId_, Tr("signing in\xE2\x80\xA6"));
    UltraIM_SignIn(mastodonProviderId_, credentials, [this, stored](const UltraIMResult& r) {
        if (!stored) mastodonSignIn_->SetDisabled(false);
        if (!r) {
            SetProviderStatus(mastodonProviderId_, r.message);
            return;
        }
        HideAccountForm(mastodonProviderId_);
        RefreshConversations();
    });
}

void ChatCubeWindow::SignInToSignal(bool stored) {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::QRCode;
    if (!stored) {
        credentials.server = Trim(signalDaemon_->GetText());
        signalLink_->SetDisabled(true);
    }
    SetProviderStatus(signalProviderId_, Tr("starting signal-cli\xE2\x80\xA6"));
    UltraIM_SignIn(signalProviderId_, credentials, [this, stored](const UltraIMResult& r) {
        if (!stored) signalLink_->SetDisabled(false);
        // The QR code to scan: shown by the AuthStepChange that comes with it.
        if (r.code == UltraIMResultCode::NeedsInput) return;
        if (!r) {
            SetProviderStatus(signalProviderId_, r.message);
            signalHint_->SetText(r.message);
            signalHint_->SetVisible(true);
            return;
        }
        HideAccountForm(signalProviderId_);
        RefreshConversations();
    });
}

bool ChatCubeWindow::OnSignalEvent(const UltraIMEvent& e) {
    if (e.providerId != signalProviderId_) return false;
    switch (e.type) {
        case UltraIMEventType::ConnectionStateChange:
            if (settingsWindow_) settingsWindow_->RefreshAccounts();
            if (e.connectionState == UltraIMConnectionState::Connected) {
                UltraIMProviderInfo info;
                UltraIM_GetProviderInfo(signalProviderId_, info);
                SetProviderStatus(signalProviderId_, TrF("signed in as {0}", info.localUserId));
                signalQr_->SetVisible(false);
                signalQr_->SetContent(std::string());
                signalHint_->SetVisible(false);
                HideAccountForm(signalProviderId_);
                RefreshConversations();
            } else if (e.connectionState == UltraIMConnectionState::Error) {
                SetProviderStatus(signalProviderId_, e.errorText);
                signalLink_->SetDisabled(false);
            } else if (e.connectionState == UltraIMConnectionState::Reconnecting) {
                SetProviderStatus(signalProviderId_, Tr("connection lost - reconnecting\xE2\x80\xA6"));
            } else if (e.connectionState == UltraIMConnectionState::Disconnected) {
                SetProviderStatus(signalProviderId_, Tr("signed out"));
            }
            return true;
        case UltraIMEventType::AuthStepChange:
            if (e.authStep == UltraIMAuthStep::OtherDevice && !e.errorText.empty()) {
                // The link for the phone to scan (sgnl://linkdevice?...).
                signalQr_->SetContent(e.errorText);
                signalQr_->SetVisible(true);
                signalHint_->SetText(Tr("On your phone, open Signal: Settings > Linked devices > Link new device, "
                                        "and scan this code."));
                signalHint_->SetVisible(true);
                SetProviderStatus(signalProviderId_, Tr("scan the code with Signal on your phone"));
                if (accountWindow_ && !accountClosed_) accountWindow_->RequestRedraw();
            }
            return true;
        case UltraIMEventType::AuthRequire:
            // (On the status line; "Add messenger" has Signal again.)
            SetProviderStatus(signalProviderId_, Tr("this computer was unlinked - link it again"));
            UpdateNetworkRows();
            return true;
        default:
            return false;
    }
}

void ChatCubeWindow::BuildAccountForm(AccountForm& f, UltraCanvasContainer& page, const std::string& serverHint,
                                      const std::string& userHint) {
    const std::string id = "cc-" + f.providerId;
    f.form = std::make_shared<UltraCanvasContainer>(id + "-form");
    f.form->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    f.form->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    AccountForm* form = &f;
    const auto go = [this, form](const std::string&) { SignInToAccount(*form, false); return true; };
    f.server = MakeInput(id + "-server", serverHint, kAccountFormWidth);
    f.form->AddChild(f.server);
    f.user = MakeInput(id + "-user", userHint, kAccountFormWidth);
    f.form->AddChild(f.user);
    f.password = MakeInput(id + "-password", Tr("Password"), kAccountFormWidth);
    f.password->SetInputType(TextInputType::Password);
    f.password->onEnterPressed = go;
    f.form->AddChild(f.password);
    // The account's second step, when it has one (an authenticator's code).
    f.code = MakeInput(id + "-code", Tr("The code from your authenticator app"), kAccountFormWidth);
    f.code->onEnterPressed = go;
    f.code->SetVisible(false);
    f.form->AddChild(f.code);
    f.signIn = MakeButton(id + "-go", TrF("Sign in to {0}", f.name), kAccountFormWidth, true);
    f.signIn->SetOnClick([this, form]() { SignInToAccount(*form, false); });
    f.form->AddChild(f.signIn);
    f.form->SetVisible(false);
    page.AddChild(f.form);
}

ChatCubeWindow::AccountForm* ChatCubeWindow::AccountFormOf(const std::string& providerId) {
    if (providerId == mattermost_.providerId) return &mattermost_;
    if (providerId == zulip_.providerId) return &zulip_;
    if (providerId == xmpp_.providerId) return &xmpp_;
    if (providerId == irc_.providerId) return &irc_;
    return nullptr;
}

void ChatCubeWindow::SignInToAccount(AccountForm& f, bool stored) {
    UltraIMCredentials credentials;
    credentials.loginType = UltraIMLoginType::UsernamePassword;
    if (!stored) {
        UltraIMProviderInfo info;
        UltraIM_GetProviderInfo(f.providerId, info);
        if (info.authStep == UltraIMAuthStep::Code && f.code->IsVisible()) {
            // The second step: the code alone (the provider kept the rest).
            credentials.otpCode = Trim(f.code->GetText());
            if (credentials.otpCode.empty()) {
                SetFormStatus(TrF("{0}: enter the code from your authenticator app.", f.name));
                return;
            }
        } else {
            credentials.server = Trim(f.server->GetText());
            credentials.username = Trim(f.user->GetText());
            credentials.password = f.password->GetText();
            if ((credentials.server.empty() && !f.serverOptional) || credentials.username.empty() ||
                (credentials.password.empty() && !f.passwordOptional)) {
                SetFormStatus(f.serverOptional    ? TrF("{0}: enter your address and your password.", f.name)
                              : f.passwordOptional ? TrF("{0}: enter the server and your nickname.", f.name)
                                                   : TrF("{0}: enter the server, your account and your password.", f.name));
                return;
            }
        }
        f.signIn->SetDisabled(true);
    }
    SetProviderStatus(f.providerId, Tr("signing in\xE2\x80\xA6"));
    AccountForm* form = &f;
    UltraIM_SignIn(f.providerId, credentials, [this, form, stored](const UltraIMResult& r) {
        if (!stored) form->signIn->SetDisabled(false);
        if (r.code == UltraIMResultCode::NeedsInput) {
            // A code is asked for (AuthStepChange shows the field).
            SetProviderStatus(form->providerId, Tr("enter the code from your authenticator app"));
            return;
        }
        if (!r) {
            SetProviderStatus(form->providerId, r.message);
            return;
        }
        // A note from the network (IRC: the nickname was taken, another given).
        if (!r.message.empty()) SetStatus(TrF("{0}: {1}", form->name, r.message));
        form->password->SetText("");        // not kept: the session token is
        form->code->SetText("");
        form->code->SetVisible(false);
        HideAccountForm(form->providerId);
        RefreshConversations();
    });
}

bool ChatCubeWindow::OnAccountEvent(const UltraIMEvent& e) {
    AccountForm* f = AccountFormOf(e.providerId);
    if (!f) return false;
    switch (e.type) {
        case UltraIMEventType::ConnectionStateChange: {
            if (settingsWindow_) settingsWindow_->RefreshAccounts();
            if (e.connectionState == UltraIMConnectionState::Connected) {
                UltraIMProviderInfo info;
                UltraIM_GetProviderInfo(f->providerId, info);
                SetProviderStatus(f->providerId, TrF("signed in as {0}", info.localUserId));
                // The account's name rather than its id, which means nothing to a person.
                UltraIM_FetchAccountProfile(f->providerId, [this, f](const UltraIMResult& r,
                                                                     const UltraIMAccountProfile& profile) {
                    if (!r || profile.displayName.empty()) return;
                    SetProviderStatus(f->providerId, TrF("signed in as {0}", profile.displayName));
                });
                RefreshConversations();
                // The next sign-in starts at the server again, not at a code.
                f->server->SetVisible(true);
                f->user->SetVisible(true);
                f->password->SetVisible(true);
                f->code->SetVisible(false);
            } else if (e.connectionState == UltraIMConnectionState::Error) {
                SetProviderStatus(f->providerId, e.errorText);
                f->signIn->SetDisabled(false);
            } else if (e.connectionState == UltraIMConnectionState::Reconnecting) {
                SetProviderStatus(f->providerId, Tr("connection lost - reconnecting\xE2\x80\xA6"));
            } else if (e.connectionState == UltraIMConnectionState::Connecting) {
                SetProviderStatus(f->providerId, Tr("signing in\xE2\x80\xA6"));
            } else if (e.connectionState == UltraIMConnectionState::Disconnected) {
                SetProviderStatus(f->providerId, Tr("signed out"));
            }
            return true;
        }
        case UltraIMEventType::AuthStepChange: {
            const bool code = e.authStep == UltraIMAuthStep::Code;
            f->code->SetVisible(code);
            f->server->SetVisible(!code);
            f->user->SetVisible(!code);
            f->password->SetVisible(!code);
            if (code && !e.errorText.empty()) f->code->SetPlaceholder(e.errorText);
            if (accountWindow_ && !accountClosed_) accountWindow_->RequestRedraw();
            return true;
        }
        case UltraIMEventType::AuthRequire:
            SetProviderStatus(f->providerId, Tr("the session ended - sign in again"));
            UpdateNetworkRows();
            return true;
        default:
            return false;
    }
}

void ChatCubeWindow::RefreshNearby() {
    UltraIM_FetchNearbyContacts(providerId_, [this](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
        nearbyBox_->ClearChildren();
        if (!list.empty()) nearbyBox_->AddChild(MakeLabel("cc-nearby-title", Tr("On this network"), 9.0f, &Look::inkMuted));
        for (const UltraIMContact& person : list) {
            auto row = MakeRow("cc-nearby-row", 6);
            auto name = MakeLabel("cc-nearby-name", person.displayName, kTextFont);
            name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(name);
            auto add = MakeButton("cc-nearby-add", Tr("Add"), 52, true);
            const std::string id = person.contactId;
            add->SetOnClick([this, id]() { AddContactById(id); });
            row->AddChild(add);
            nearbyBox_->AddChild(row);
        }
        nearbyShown_ = !list.empty() && settings_.showNearby;
        ApplySidebarPage();
        if (window_) window_->RequestRedraw();
    });
}

void ChatCubeWindow::RefreshPublicGroups() {
    UltraIM_FetchPublicGroups(providerId_, std::string(),
                              [this](const UltraIMResult& r, const std::vector<UltraIMPublicGroup>& list) {
        publicBox_->ClearChildren();
        std::vector<UltraIMPublicGroup> open;
        if (r) {
            for (const UltraIMPublicGroup& g : list) {
                if (!g.joined) open.push_back(g);
            }
        }
        if (!open.empty()) publicBox_->AddChild(MakeLabel("cc-public-title", Tr("Public groups"), 9.0f, &Look::inkMuted));
        // The biggest few; the rest on asking.
        constexpr size_t kShown = 4;
        const size_t shown = showAllPublic_ ? open.size() : std::min(open.size(), kShown);
        const bool canReport = CanReport(providerId_);
        for (size_t i = 0; i < shown; ++i) {
            const UltraIMPublicGroup& g = open[i];
            auto row = MakeRow("cc-public-row", 6);
            auto name = MakeLabel("cc-public-name", g.title, kTextFont);
            // What it is about, when hovered.
            name->SetTooltip(g.description.empty() ? TrN("{n} member", "{n} members", g.memberCount) : g.description);
            name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            row->AddChild(name);
            auto count = MakeLabel("cc-public-count", std::to_string(g.memberCount), 9.0f, &Look::inkMuted);
            count->SetTooltip(TrN("{n} member", "{n} members", g.memberCount));
            row->AddChild(count);
            auto join = MakeButton("cc-public-join", Tr("Join"), 52, true);
            const std::string id = g.conversationId;
            const std::string title = g.title;
            join->SetOnClick([this, id, title]() { JoinPublicGroup(id, title); });
            // What its name and description say is seen by everyone, joined or not.
            if (canReport) {
                auto report = MakeIconButton("cc-public-report", "report", std::string(), 26);
                report->size.height = CSSLayout::Dimension::Px(26);
                report->SetIconSize(14, 14);
                report->SetTooltip(TrF("Report {0}", title));
                report->SetAccessibleName(TrF("Report {0}", title));
                report->SetOnClick([this, id, title]() { ReportToRelay(id, {}, title, true); });
                row->AddChild(report);
            }
            row->AddChild(join);
            publicBox_->AddChild(row);
        }
        if (open.size() > shown) {
            auto more = MakeButton("cc-public-more", TrF("Show all public groups ({0})", open.size()),
                                   kSidebarWidth - 16);
            more->SetOnClick([this]() {
                showAllPublic_ = true;
                RefreshPublicGroups();
            });
            publicBox_->AddChild(more);
        }
        publicShown_ = !open.empty();
        ApplySidebarPage();
        if (window_) window_->RequestRedraw();
    });
}

void ChatCubeWindow::JoinPublicGroup(const std::string& conversationId, const std::string& title) {
    if (!MayChat(providerId_)) return;
    SetStatus(TrF("Joining {0}\xE2\x80\xA6", title));
    UltraIM_JoinGroup(providerId_, conversationId, [this, title](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not join {0}: {1}", title, r.message));
            RefreshPublicGroups();
            return;
        }
        UpsertConversation(c);
        SetStatus(TrF("You joined {0}.", title));
        RefreshPublicGroups();
        OpenConversation(c.conversationId);
    });
}

void ChatCubeWindow::SetGroupPublic(const std::string& conversationId, bool isPublic) {
    UltraIM_SetGroupPublic(providerId_, conversationId, isPublic,
                           [this, isPublic](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not change the group: {0}", r.message));
            return;
        }
        UpsertConversation(c);
        SetStatus(isPublic ? TrF("{0} is public: everyone on ChatCube finds it under Public groups and can join.", c.title)
                           : TrF("{0} is private again: only those in it see it.", c.title));
        RefreshPublicGroups();
    });
}

void ChatCubeWindow::ToggleGroupForm() {
    ShowGroupForm(!groupForm_->IsVisible());
}

std::vector<PickablePerson> ChatCubeWindow::PeopleToPick(const std::string& providerId,
                                                         const std::vector<std::string>& except) const {
    std::vector<PickablePerson> people;
    std::set<std::string> networks;
    for (const UltraIMConversation& c : conversations_->All()) {
        if (c.isGroup || c.directContactId.empty()) continue;
        const std::string provider = c.providerId.empty() ? providerId_ : c.providerId;
        if (providerId.empty() ? !ProviderCan(provider, UltraIMCapabilityFlags::CreateGroup) : provider != providerId)
            continue;
        if (std::find(except.begin(), except.end(), c.directContactId) != except.end()) continue;
        people.push_back({provider, c.directContactId, c.title.empty() ? c.directContactId : c.title});
        networks.insert(provider);
    }
    std::sort(people.begin(), people.end(), [](const PickablePerson& a, const PickablePerson& b) {
        return a.label < b.label;
    });
    // Several networks: each person's says which.
    if (networks.size() > 1)
        for (PickablePerson& p : people) p.label += " (" + NetworkName(p.providerId) + ")";
    return people;
}

void ChatCubeWindow::FillGroupContacts() {
    groupContacts_->SetPeople(PeopleToPick(std::string(), {}));
    const bool anyone = !groupContacts_->Empty();
    groupContactsTitle_->SetVisible(anyone);
    groupMembers_->SetPlaceholder(anyone ? Tr("Anyone else: their IDs, separated by commas")
                                         : Tr("Members' ChatCube IDs, separated by commas"));
}

void ChatCubeWindow::ShowGroupForm(bool show) {
    if (show) FillGroupContacts();
    groupFormShown_ = show;
    ApplySidebarPage();
    // (Not focused on opening: a focused empty field hides its "Group name".)
    if (!show) {
        groupTitle_->SetText("");
        groupMembers_->SetText("");
    }
    // While the form is open the Group button is the way back: "Chats",
    // with an arrow back.
    if (newGroup_) {
        // A phone's New chat: a row of its own, Cancel while the form is open.
        if (compact_) newGroup_->SetText(show ? Tr("Cancel the group") : Tr("New group"));
        else newGroup_->SetText(show ? Tr("Chats") : Tr("Group"));
        newGroup_->SetIcon(IconPath(show ? "back" : "group"));
        newGroup_->SetTooltip(show ? Tr("Back to the chats") : Tr("New group"));
        newGroup_->RequestRedraw();
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::CreateGroup() {
    const std::string title = Trim(groupTitle_->GetText());
    if (title.empty()) {
        SetStatus(Tr("Give the group a name."));
        return;
    }
    // The ticked people first: they say the network.
    std::vector<std::string> members;
    std::string provider = groupContacts_->Network();
    for (const PickablePerson& p : groupContacts_->Ticked()) members.push_back(p.contactId);
    std::stringstream stream(groupMembers_->GetText());
    std::string item;
    while (std::getline(stream, item, ',')) {
        std::string id;
        for (char ch : item) {
            if (ch != ' ' && ch != '\t') id += ch;
        }
        if (!id.empty() && std::find(members.begin(), members.end(), id) == members.end()) members.push_back(id);
    }
    // None ticked: the addresses typed say where - a Matrix room, a Telegram
    // group, or ChatCube.
    if (provider.empty()) provider = members.empty() ? providerId_ : ProviderOfAddress(members.front());
    if (!MayChat(provider)) return;
    SetStatus(Tr("Creating the group\xE2\x80\xA6"));
    UltraIM_CreateGroup(provider, title, members,
                        [this](const UltraIMResult& r, const UltraIMConversation& c) {
        if (!r) {
            SetStatus(TrF("Could not create the group: {0}", r.message));
            return;
        }
        ShowGroupForm(false);
        conversations_->Upsert(c);
        SetStatus(TrF("Created {0}", c.title));
        OpenConversation(c.conversationId);
    });
}

std::vector<std::string> ChatCubeWindow::ProvidersOfAddress(const std::string& address) const {
    if (address.empty()) return {providerId_};
    // Mastodon: @user@server, or a profile's page (https://server/@user).
    if (address[0] == '@' && address.find('@', 1) != std::string::npos) return {mastodonProviderId_};
    if (address.rfind("https://", 0) == 0 && address.find("/@") != std::string::npos) return {mastodonProviderId_};
    if (address[0] == '@') {
        if (address.find(':') != std::string::npos) return {matrixProviderId_};
        return {telegramProviderId_, mattermost_.providerId};
    }
    if (address[0] == '+') return {telegramProviderId_, signalProviderId_};
    if (address.rfind("t.me/", 0) == 0 || address.rfind("https://t.me/", 0) == 0) return {telegramProviderId_};
    // A Signal username: a name, a dot and two or more digits ("erin.42").
    {
        const size_t dot = address.rfind('.');
        if (dot != std::string::npos && dot > 0 && address.size() - dot >= 3 && address.find('@') == std::string::npos &&
            std::all_of(address.begin() + static_cast<std::ptrdiff_t>(dot) + 1, address.end(),
                        [](char c) { return c >= '0' && c <= '9'; }))
            return {signalProviderId_};
    }
    if (address.rfind("xmpp:", 0) == 0) return {xmpp_.providerId};
    // IRC: a channel (#name), or irc:nick.
    if (address[0] == '#' || address.rfind("irc:", 0) == 0) return {irc_.providerId};
    // An address name@domain: a Zulip or Mattermost account's e-mail, or an
    // XMPP address (a room's too).
    const size_t at = address.find('@');
    if (at != std::string::npos && at > 0 && address.find('.', at) != std::string::npos &&
        address.find(' ') == std::string::npos)
        return {zulip_.providerId, mattermost_.providerId, xmpp_.providerId};
    return {providerId_};
}

std::string ChatCubeWindow::ProviderOfAddress(const std::string& address) const {
    // The first signed-in network that takes the address, else the likeliest.
    const std::vector<std::string> candidates = ProvidersOfAddress(address);
    for (const std::string& id : candidates) {
        UltraIMProviderInfo info;
        if (UltraIM_GetProviderInfo(id, info) && info.connectionState == UltraIMConnectionState::Connected) return id;
    }
    return candidates.front();
}

std::string ChatCubeWindow::ProviderOf(const std::string& conversationId) const {
    const UltraIMConversation* c = conversations_->Find(conversationId);
    return c && !c->providerId.empty() ? c->providerId : providerId_;
}

void ChatCubeWindow::OpenConversation(const std::string& conversationId) {
    // What belonged to the chat before stays with it: a reply or an edit
    // under way, a recording, a voice message playing, a search.
    const bool switching = conversationId != activeConversation_;
    if (switching) {
        StashDraft();
        KeepShownMessages();
        FinishVoiceRecording(false);
        CloseVideoRecorder(false);
        StopVoicePlayback();
        CloseVideoPlayer();
        ClearComposerMode();
        ClearSearch(false);
        EndSelectText();
        EndChoosing();
        ClearMessageSelection();
    }
    activeConversation_ = conversationId;
    alerts_->Withdraw(conversationId);
    activeProvider_ = ProviderOf(conversationId);
    if (switching) {
        RestoreDraft(conversationId);
        UpdateComposerPlaceholder();        // whether it may be written to is the network's
    }
    // A picture saved in UltraPaint while this chat was not open: offered now.
    for (PaintEdit& edit : paintEdits_) {
        if (!edit.ready || edit.conversationId != conversationId || edit.providerId != activeProvider_) continue;
        edit.ready = false;
        OfferPaintEdit(edit);
    }
    // Compact: the conversation takes the window; back from it, the chats.
    if (compact_ && sidebarPage_ != SidebarPage::Chats) {
        sidebarPage_ = SidebarPage::Chats;
        ApplySidebarPage();
    }
    if (compact_ && !compactShowsChat_) {
        compactShowsChat_ = true;
        ApplyCompactPanes();
    }
    const UltraIMConversation* c = conversations_->Find(conversationId);
    if (c && conversations_->IsMarkedUnread(*c)) SetMarkedUnread(conversationId, false);   // read now
    c = conversations_->Find(conversationId);
    messages_->SetGroup(c && c->isGroup);
    ++jumpSerial_;      // a look for a message ends with the chat it was in
    jumpId_.clear();
    revealId_.clear();
    messages_->Clear();
    ScrollToEnd();      // a chat opens at its newest message, following it
    emptyHint_->SetVisible(false);
    messagesBox_->SetVisible(true);
    searchOpen_ = false;
    ApplySearchRow();
    // A chat opened from elsewhere (a member's menu, a row's newest unread
    // chat, a contact just added) while the list shows other messengers
    // only: its messenger's switch goes on, so the chat is in the list.
    const UltraIMConversation* opened = conversations_->Find(conversationId);
    if (opened && !networkFilter_.empty() && networkFilter_.count(opened->providerId) == 0) {
        networkFilter_.insert(opened->providerId);
        ApplyNetworkFilter();
    }
    fillingList_ = true;
    SelectActiveRow();
    fillingList_ = false;
    UpdateHeader();

    LoadMessages();
    UltraIM_MarkRead(activeProvider_, conversationId);
    input_->SetFocus(true);
    if (window_) window_->RequestRedraw();
}

namespace {
// A chat not kept opens with its newest messages first - a screenful and
// more, which most networks have at hand - and the rest of the history
// (kHistoryPage) comes behind them.
constexpr int kFirstPage = 40;
constexpr int kHistoryPage = 200;
// How many chats' messages are kept, and how many of the newest chats are
// fetched in the background once the list is there.
constexpr size_t kKeptChats = 40;
constexpr size_t kPrefetchChats = 8;
} // namespace

void ChatCubeWindow::LoadMessages() {
    const std::string conversationId = activeConversation_;
    if (conversationId.empty()) return;
    const int serial = ++searchSerial_;
    const std::string provider = activeProvider_;
    olderShown_ = false;
    earlierEmpty_ = 0;
    refreshAtEnd_ = false;
    auto history = [this, conversationId, serial, provider]() {
        UltraIM_FetchMessages(provider, conversationId, "", kHistoryPage,
                              [this, conversationId, serial](const UltraIMResult& r, const std::vector<UltraIMMessage>& list) {
            if (r) KeepMessages(conversationId, list);
            // The user moved on, or searched meanwhile.
            if (conversationId != activeConversation_ || serial != searchSerial_) return;
            if (!r) {
                jumpId_.clear();
                SetStatus(TrF("Could not load the messages: {0}", r.message));
                if (messages_->GetRowCount() > 0) return;      // what is shown stays
            }
            ShowFetchedMessages(list);
            FindQuoted();
            SettleJump(true);
        });
    };
    // Kept: at once, and what is new behind it.
    auto kept = keptChats_.find(conversationId);
    if (kept != keptChats_.end() && !kept->second.messages.empty()) {
        kept->second.used = ++keptClock_;
        messages_->SetMessages(kept->second.messages);
        ScrollToEnd();
        for (const UltraIMMessage& m : kept->second.messages) EnsureVideoPreview(m);
        SettleJump(false);
        history();
        return;
    }
    // Not kept: the newest page first, then the rest of the history.
    UltraIM_FetchMessages(provider, conversationId, "", kFirstPage,
                          [this, conversationId, serial, history](const UltraIMResult& r,
                                                                  const std::vector<UltraIMMessage>& list) {
        if (conversationId != activeConversation_ || serial != searchSerial_) return;
        if (r) ShowFetchedMessages(list);
        // A short history is all there: no second fetch for it.
        if (r && static_cast<int>(list.size()) < kFirstPage) {
            KeepMessages(conversationId, list);
            SettleJump(true);
            return;
        }
        SettleJump(false);
        history();
    });
}

void ChatCubeWindow::ShowFetchedMessages(const std::vector<UltraIMMessage>& fetched) {
    std::vector<UltraIMMessage> list = fetched;
    // What a jump brought of the history before this page stays above it, as
    // long as the page's first message is shown and the two meet.
    if (olderShown_ && !list.empty()) {
        const int meet = messages_->RowOfId(list.front().messageId);
        std::vector<UltraIMMessage> older;
        for (int i = 0; i < meet; ++i) {
            const MessageRow& row = messages_->Rows()[static_cast<size_t>(i)];
            if (row.kind == MessageRow::Kind::Message) older.push_back(row.message);
        }
        list.insert(list.begin(), older.begin(), older.end());
        olderShown_ = !older.empty();
    }
    const bool held = RevealHeld();
    // Scrolled up, reading: stay as far from the end as before - what came
    // is older history above, or something new below.
    const bool atEnd = followEnd_;
    const MessageListView::ScrollMetrics before = messageList_->GetScrollMetrics();
    const int fromEnd = before.maxScroll - before.scrollOffset;
    messages_->SetMessages(list);
    if (held) {
        HoldReveal();
    } else if (atEnd) {
        ScrollToEnd();
    } else {
        const MessageListView::ScrollMetrics after = messageList_->GetScrollMetrics();
        messageList_->SetVerticalScrollOffset(std::max(0, after.maxScroll - fromEnd));
    }
    for (const UltraIMMessage& m : fetched) EnsureVideoPreview(m);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::KeepMessages(const std::string& conversationId, std::vector<UltraIMMessage> messages) {
    if (conversationId.empty()) return;
    KeptChat& kept = keptChats_[conversationId];
    kept.messages = std::move(messages);
    kept.used = ++keptClock_;
    ScheduleKeptSave();
    // The chat looked at longest ago goes first.
    while (keptChats_.size() > kKeptChats) {
        auto oldest = keptChats_.begin();
        for (auto it = keptChats_.begin(); it != keptChats_.end(); ++it) {
            if (it->second.used < oldest->second.used) oldest = it;
        }
        if (oldest->first == activeConversation_) break;
        keptChats_.erase(oldest);
    }
}

void ChatCubeWindow::KeepShownMessages() {
    if (activeConversation_.empty() || !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) return;
    std::vector<UltraIMMessage> shown;
    for (const MessageRow& r : messages_->Rows()) {
        if (r.kind == MessageRow::Kind::Message) shown.push_back(r.message);
    }
    // Nothing fetched yet (a chat left before its first page came): nothing
    // to keep, and what was kept before stays.
    if (shown.empty()) return;
    // The newest page: older history a jump brought is fetched again when asked for.
    if (shown.size() > static_cast<size_t>(kHistoryPage)) shown.erase(shown.begin(), shown.end() - kHistoryPage);
    KeepMessages(activeConversation_, std::move(shown));
}

void ChatCubeWindow::UpdateKept(const UltraIMEvent& e) {
    if (e.conversationId == activeConversation_) return;     // the rows are kept when it is left
    auto kept = keptChats_.find(e.conversationId);
    if (kept == keptChats_.end()) return;
    std::vector<UltraIMMessage>& list = kept->second.messages;
    auto same = [&e](const UltraIMMessage& m) {
        return (!e.message.clientMessageId.empty() && m.clientMessageId == e.message.clientMessageId) ||
               (!e.message.messageId.empty() && m.messageId == e.message.messageId);
    };
    switch (e.type) {
        case UltraIMEventType::MessageReceive:
        case UltraIMEventType::MessageUpdate: {
            auto it = std::find_if(list.begin(), list.end(), same);
            if (it != list.end()) {
                *it = e.message;
            } else if (e.type == UltraIMEventType::MessageReceive) {
                auto at = std::upper_bound(list.begin(), list.end(), e.message,
                                           [](const UltraIMMessage& a, const UltraIMMessage& b) {
                                               return a.timestampMs < b.timestampMs;
                                           });
                list.insert(at, e.message);
            }
            break;
        }
        case UltraIMEventType::MessageDelivered:
            for (UltraIMMessage& m : list) {
                if (same(m)) m.deliveryStatus = std::max(m.deliveryStatus, e.deliveryStatus);
            }
            break;
        case UltraIMEventType::MessageEditFailed:
            for (UltraIMMessage& m : list) {
                if (!same(m)) continue;
                m.text = e.message.text;
                m.isEdited = e.message.isEdited;
            }
            break;
        case UltraIMEventType::MessageDelete:
            list.erase(std::remove_if(list.begin(), list.end(), same), list.end());
            break;
        case UltraIMEventType::ConversationRemove:
            keptChats_.erase(kept);
            break;
        default:
            return;
    }
    ScheduleKeptSave();
}

bool ChatCubeWindow::KeptOnDisk() const {
    // Signed in with a password or a code, whoever has the computer must
    // not read the chats without it: nothing goes to disk then.
    return KeptChatsFile::Available() &&
           UltraIM_GetSignInProtection(providerId_) == UltraIMSignInProtection::DeviceKey;
}

void ChatCubeWindow::LoadKeptFromDisk() {
    if (keptLoaded_) return;
    keptLoaded_ = true;
    KeptChatsFile file(keptFolder_);
    if (!KeptOnDisk()) {
        file.Remove();      // one written before a password was chosen
        return;
    }
    KeptMessages chats;
    KeptDrafts drafts;
    if (!file.Load(chats, &drafts)) return;
    // The drafts: each in its row, and the open chat's in its composer when
    // nothing was written there yet in this run.
    for (KeptDraft& d : drafts) {
        if (drafts_.count(d.conversationId)) continue;
        Draft draft;
        draft.text = std::move(d.text);
        draft.replyTo = std::move(d.replyTo);
        for (const auto& [path, own] : d.files) draft.staged.push_back({path, own, nullptr});
        const std::string line = DraftLine(draft.text, draft.staged.size());
        if (line.empty()) continue;
        conversations_->SetDraft(d.conversationId, line);
        drafts_[d.conversationId] = std::move(draft);
        if (d.conversationId == activeConversation_ && input_ && input_->GetText().empty() && staged_.empty() &&
            editing_.clientMessageId.empty() && replyTo_.messageId.empty())
            RestoreDraft(d.conversationId);
    }
    // Oldest first, so the order they were looked at in stays; what was
    // kept in this run already is newer than the file.
    for (auto& [conversationId, messages] : chats) {
        if (keptChats_.count(conversationId)) continue;
        // The chat open already, still waiting on its first page: at once.
        if (conversationId == activeConversation_ && messages_->GetRowCount() == 0 && searchText_.empty() &&
            shownKind_ == UltraIMSearchKind::AnyKind) {
            messages_->SetMessages(messages);
            ScrollToEnd();
        }
        KeptChat& kept = keptChats_[conversationId];
        kept.messages = std::move(messages);
        kept.used = ++keptClock_;
    }
}

void ChatCubeWindow::ScheduleKeptSave() {
    if (keptSaveTimer_ || !keptLoaded_) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    // A little after the change, once for a burst of them.
    keptSaveTimer_ = app->StartTimer(10000, false, [this](TimerId) {
        keptSaveTimer_ = 0;
        SaveKept();
    });
}

void ChatCubeWindow::SaveKept() {
    if (!keptLoaded_) return;       // the file not read yet: it is not to be overwritten
    KeptChatsFile file(keptFolder_);
    if (!KeptOnDisk()) {
        file.Remove();
        return;
    }
    std::vector<std::pair<uint64_t, std::string>> order;
    for (const auto& [id, kept] : keptChats_) order.emplace_back(kept.used, id);
    std::sort(order.begin(), order.end());
    KeptMessages chats;
    for (const auto& [used, id] : order) chats.emplace_back(id, keptChats_[id].messages);
    // The drafts, the open chat's composer with them.
    KeptDrafts drafts;
    auto keep = [&drafts](const std::string& id, const std::string& text, const UltraIMMessage& replyTo,
                          const std::vector<StagedAttachment>& staged) {
        KeptDraft d;
        d.conversationId = id;
        d.text = text;
        d.replyTo = replyTo;
        for (const StagedAttachment& item : staged) d.files.emplace_back(item.path, item.ownFile);
        drafts.push_back(std::move(d));
    };
    for (const auto& [id, draft] : drafts_) keep(id, draft.text, draft.replyTo, draft.staged);
    if (!activeConversation_.empty() && input_) {
        const std::string text = editing_.clientMessageId.empty() ? input_->GetText() : textBeforeEdit_;
        if (!DraftLine(text, staged_.size()).empty()) keep(activeConversation_, text, replyTo_, staged_);
    }
    file.Save(chats, drafts);
}

void ChatCubeWindow::ForgetKeptOf(const std::string& providerId) {
    for (auto it = keptChats_.begin(); it != keptChats_.end();) {
        const std::vector<UltraIMMessage>& list = it->second.messages;
        const bool theirs = (!list.empty() && list.front().providerId == providerId) ||
                            ProviderOf(it->first) == providerId;
        it = theirs ? keptChats_.erase(it) : std::next(it);
    }
    prefetchQueue_.clear();
    SaveKept();
}

void ChatCubeWindow::PrefetchChats() {
    LoadKeptFromDisk();
    // The newest chats of the list, as it shows them, that are not kept.
    for (const UltraIMConversation& c : conversations_->Conversations()) {
        if (prefetchQueue_.size() >= kPrefetchChats) break;
        if (keptChats_.count(c.conversationId) ||
            std::find(prefetchQueue_.begin(), prefetchQueue_.end(), c.conversationId) != prefetchQueue_.end())
            continue;
        prefetchQueue_.push_back(c.conversationId);
    }
    if (!prefetching_) PrefetchNext();
}

void ChatCubeWindow::PrefetchNext() {
    prefetching_ = false;
    while (!prefetchQueue_.empty()) {
        const std::string conversationId = prefetchQueue_.front();
        prefetchQueue_.pop_front();
        // Opened meanwhile, or kept by then: its own fetch has it.
        if (conversationId == activeConversation_ || keptChats_.count(conversationId)) continue;
        const std::string provider = ProviderOf(conversationId);
        if (provider.empty()) continue;
        prefetching_ = true;
        // One at a time, the newest page only: the network's other work
        // (the open chat) is not kept waiting.
        UltraIM_FetchMessages(provider, conversationId, "", kFirstPage,
                              [this, conversationId](const UltraIMResult& r, const std::vector<UltraIMMessage>& list) {
            if (r && !list.empty() && conversationId != activeConversation_ && !keptChats_.count(conversationId))
                KeepMessages(conversationId, list);
            PrefetchNext();
        });
        return;
    }
}

void ChatCubeWindow::UpdateHeader() {
    const UltraIMConversation* c = conversations_->Find(activeConversation_);
    UpdateRequestBar();
    if (!c) {
        title_->SetText("");
        subtitle_->SetText("");
        headerAvatar_->SetVisible(false);
        headerPhoto_->SetVisible(false);
        headerNetwork_->SetVisible(false);
        ApplyFeatureIcons();
        return;
    }
    title_->SetText(c->title);
    // The network it is on, before the name.
    if (const ConversationListModel::NetworkMark* mark = conversations_->MarkOf(c->providerId)) {
        headerNetwork_->SetIcon(mark->icon);
        headerNetwork_->SetUseIconAsMask(mark->mask);
        headerNetwork_->SetTooltip(TrF("A chat on {0}", mark->name));
        headerNetwork_->SetVisible(true);
    } else {
        headerNetwork_->SetVisible(false);
    }
    // What a group is about, when its name is hovered.
    title_->SetTooltip(c->isGroup ? c->description : std::string());
    // Their picture when there is one and it reads; else the initials.
    bool photo = false;
    if (!c->avatarPath.empty()) {
        if (c->avatarPath != headerPhotoPath_) {
            headerPhotoPath_ = c->avatarPath;
            headerPhoto_->LoadFromFile(c->avatarPath);
        }
        UCImagePtr image = UCImage::Get(c->avatarPath);
        photo = image && image->IsValid();
    }
    headerAvatar_->SetText(c->isGroup ? "#" : Initials(c->title));
    const Color avatar = c->isGroup ? L().well : AvatarColor(c->conversationId, L());
    headerAvatar_->SetBackgroundColor(avatar);
    headerAvatar_->SetTextColor(c->isGroup ? L().inkMuted : InkOn(avatar));
    headerAvatar_->SetVisible(!photo);
    headerPhoto_->SetVisible(photo);
    // The paperclip, for a network that takes pictures or files.
    const bool attachments = AttachmentsPossible();
    attach_->SetTooltip(attachments ? Tr("Send a picture, a video or a file")
                                    : Tr("This network does not take pictures or files yet"));
    screenshot_->SetTooltip(attachments ? Tr("Insert a screenshot: choose a window or drag an area")
                                        : Tr("This network does not take pictures or files yet"));
    ApplyFeatureIcons();
    if (const std::string typing = TypingText(*c); !typing.empty()) {
        subtitle_->SetText(typing);
    } else if (c->isRequest && !c->isGroup) {
        subtitle_->SetText(Tr("Wants to chat with you"));
    } else if (c->isGroup) {
        subtitle_->SetText(TrN("{n} member", "{n} members", MemberCount(*c)) +
                           (c->isPublic ? " \xC2\xB7 " + Tr("public group") : std::string()) +
                           (c->isEncrypted ? " \xC2\xB7 " + Tr("end-to-end encrypted") : std::string()));
    } else if (c->providerId == providerId_) {
        subtitle_->SetText(PresenceText(c->presence) +
                           (c->isVerified ? " \xC2\xB7 " + TrC("person", "verified") : std::string()));
    } else {
        // Not ChatCube Direct: no relay to wait on.
        // A network with no presence (Signal) leaves only the encryption: no dot before it.
        const std::string presence = PresenceWord(c->presence);
        std::string line = presence;
        if (c->isEncrypted) line += (line.empty() ? std::string() : std::string(" \xC2\xB7 ")) + Tr("end-to-end encrypted");
        subtitle_->SetText(line);
    }
    // Calls need UltraRTC media; the provider says when they are possible.
    // One call at a time.
    voiceCall_->SetDisabled(!callId_.empty() || !UltraIM_CanCall(activeProvider_, activeConversation_, false));
    videoCall_->SetDisabled(!callId_.empty() || !UltraIM_CanCall(activeProvider_, activeConversation_, true));
}

void ChatCubeWindow::ScrollToEnd() {
    followEnd_ = true;
    SeeMessagesBelow();
    messageList_->ScrollToEnd();
    UpdateJumpDown();
}

// ---- to the message a reply answers -------------------------------------------

namespace {
// How long a message gone to is kept in sight while rows are measured, and
// how far back it is looked for: pages of kHistoryPage, and answers without
// anything older before giving up (a Matrix page may hold no message at all).
constexpr int kRevealMs = 2500;
constexpr int kLookPages = 25;
constexpr int kLookEmpty = 3;
// How far back the pictures of quotes are looked for each time a chat opens.
constexpr int kQuotedPages = 10;
} // namespace

// A look back through a chat's history for one message.
struct ChatCubeWindow::OlderSearch {
    std::string id;                         // of the message looked for
    std::string conversation, provider;
    int serial = 0;
    std::string before;                     // the oldest message known so far
    std::set<std::string> known;            // the ids shown when it began, and found since
    std::vector<UltraIMMessage> found;      // older than those shown, oldest first
    int pages = 0;
    int empty = 0;
};

void ChatCubeWindow::JumpToMessage(const std::string& messageId) {
    if (messageId.empty() || activeConversation_.empty()) return;
    ++jumpSerial_;                  // a look for another one ends
    jumpId_.clear();
    if (RevealMessage(messageId)) return;
    // Among a search's matches: the chat itself, then there.
    if (!searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) {
        searchOpen_ = false;
        jumpId_ = messageId;
        ClearSearch(true);
        ApplySearchRow();
        return;
    }
    LookForMessage(messageId);
}

bool ChatCubeWindow::RevealMessage(const std::string& messageId) {
    const int row = messages_->RowOfId(messageId);
    if (row < 0) return false;
    revealId_ = messages_->Rows()[static_cast<size_t>(row)].message.clientMessageId;
    revealUntil_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(kRevealMs);
    HoldReveal();
    messageList_->FlashMessage(revealId_);
    return true;
}

bool ChatCubeWindow::RevealHeld() const {
    return !revealId_.empty() && messageList_ && std::chrono::steady_clock::now() < revealUntil_ &&
           messageList_->GetScrollMetrics().scrollOffset == revealOffset_;
}

void ChatCubeWindow::HoldReveal() {
    const int row = messages_->RowOfId(revealId_);
    if (row < 0) {
        revealId_.clear();
        return;
    }
    messageList_->ShowRow(row);
    revealOffset_ = messageList_->GetScrollMetrics().scrollOffset;
    OnMessagesScrolled(messageList_->IsAtEnd());
}

void ChatCubeWindow::SettleJump(bool all) {
    if (jumpId_.empty()) return;
    const std::string id = jumpId_;
    if (RevealMessage(id)) {
        jumpId_.clear();
    } else if (all) {
        jumpId_.clear();
        LookForMessage(id);
    }
}

void ChatCubeWindow::LookForMessage(const std::string& messageId) {
    auto search = std::make_shared<OlderSearch>();
    search->id = messageId;
    search->conversation = activeConversation_;
    search->provider = activeProvider_;
    search->serial = ++jumpSerial_;
    for (const MessageRow& row : messages_->Rows()) {
        if (row.kind != MessageRow::Kind::Message || row.message.messageId.empty()) continue;
        if (search->before.empty()) search->before = row.message.messageId;
        search->known.insert(row.message.messageId);
    }
    if (search->before.empty()) return;
    lookSerial_ = search->serial;
    SetStatus(Tr("Looking for the message\xE2\x80\xA6"));
    LookForMessageOn(search);
}

void ChatCubeWindow::LookForMessageOn(const std::shared_ptr<OlderSearch>& search) {
    UltraIM_FetchMessages(search->provider, search->conversation, search->before, kHistoryPage,
                          [this, search](const UltraIMResult& r, const std::vector<UltraIMMessage>& page) {
        // The user moved on, jumped elsewhere, or searches.
        if (search->serial != jumpSerial_ || search->conversation != activeConversation_ || !searchText_.empty() ||
            shownKind_ != UltraIMSearchKind::AnyKind) {
            if (lookSerial_ == search->serial) SetStatus("");     // no longer looking
            return;
        }
        if (!r) {
            SetStatus(TrF("Could not load the messages: {0}", r.message));
            return;
        }
        // Older ones only: a network that does not page answers with what
        // is known, which ends the look, not the order of the chat.
        std::vector<UltraIMMessage> older;
        for (const UltraIMMessage& m : page) {
            if (search->known.count(m.messageId)) {
                if (m.messageId != search->before) older.clear();
                break;
            }
            older.push_back(m);
        }
        bool there = false;
        for (const UltraIMMessage& m : older) {
            search->known.insert(m.messageId);
            there = there || m.messageId == search->id || m.clientMessageId == search->id;
        }
        ++search->pages;
        if (older.empty()) {
            ++search->empty;
        } else {
            search->empty = 0;
            search->before = older.front().messageId;
            search->found.insert(search->found.begin(), older.begin(), older.end());
        }
        if (there) {
            SetStatus("");
            messages_->Prepend(search->found);
            olderShown_ = true;
            RevealMessage(search->id);
            // The previews of the videos after it, a page of them at most.
            const auto& found = search->found;
            const auto at = std::find_if(found.begin(), found.end(), [&](const UltraIMMessage& m) {
                return m.messageId == search->id || m.clientMessageId == search->id;
            });
            for (auto it = at; it != found.end() && it - at < kHistoryPage; ++it) EnsureVideoPreview(*it);
            if (window_) window_->RequestRedraw();
            return;
        }
        if (search->empty >= kLookEmpty || search->pages >= kLookPages) {
            SetStatus(Tr("The replied message was not found in this chat."));
            return;
        }
        LookForMessageOn(search);
    });
}

void ChatCubeWindow::FindQuoted() {
    if (activeProvider_ != providerId_ || !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) return;
    std::set<std::string> wanted;
    std::string before;
    for (const MessageRow& row : messages_->Rows()) {
        if (row.kind != MessageRow::Kind::Message) continue;
        if (before.empty()) before = row.message.messageId;
        const std::string& id = row.message.replyTo.messageId;
        if (!id.empty() && !quotedGone_.count(id) && !messages_->QuotedMessage(row.message)) wanted.insert(id);
    }
    if (!wanted.empty() && !before.empty()) FindQuotedOn(activeConversation_, std::move(wanted), before, 1);
}

void ChatCubeWindow::FindQuotedOn(const std::string& conversationId, std::set<std::string> wanted,
                                  const std::string& before, int page) {
    UltraIM_FetchMessages(providerId_, conversationId, before, kHistoryPage,
                          [this, conversationId, wanted, page](const UltraIMResult& r,
                                                               const std::vector<UltraIMMessage>& list) {
        if (!r || conversationId != activeConversation_) return;
        std::set<std::string> left = wanted;
        for (const UltraIMMessage& m : list) {
            if (!left.erase(m.messageId)) continue;
            messages_->KeepQuoted(m);
            EnsureVideoPreview(m);
        }
        if (left.size() < wanted.size() && messageList_) messageList_->RequestRedraw();
        if (left.empty()) return;
        // Deleted, or further back than is looked: not asked for again.
        if (list.empty() || page >= kQuotedPages) quotedGone_.insert(left.begin(), left.end());
        else FindQuotedOn(conversationId, std::move(left), list.front().messageId, page + 1);
    });
}

void ChatCubeWindow::OpenQuoted(const UltraIMMessage& original) {
    if (original.type == UltraIMMessageType::Video) PlayVideoInChat(original);
    else OpenAttachment(original);
}

void ChatCubeWindow::FollowNewMessage(bool added) {
    if (followEnd_) {
        messageList_->ScrollToEnd();
        return;
    }
    // Scrolled up, reading something older: the chat stays where it is.
    if (added) ++unseenBelow_;
    UpdateJumpDown();
}

namespace {
// How near the oldest message shown the reader has to scroll for the page
// before it to be fetched: a screen, and this at least.
constexpr int kEarlierWithin = 600;
} // namespace

void ChatCubeWindow::LoadEarlierMessages() {
    if (activeConversation_.empty() || !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) return;
    const int serial = searchSerial_;
    if (earlierLoading_ == serial || earlierEnd_ == serial) return;
    const std::string before = messages_->OldestMessageId();
    if (before.empty()) return;
    earlierLoading_ = serial;
    const std::string conversationId = activeConversation_;
    std::weak_ptr<bool> alive = alive_;
    UltraIM_FetchMessages(activeProvider_, conversationId, before, kHistoryPage,
                          [this, alive, conversationId, serial, before](const UltraIMResult& r,
                                                                        const std::vector<UltraIMMessage>& page) {
        if (auto a = alive.lock(); !a || !*a) return;
        if (earlierLoading_ == serial) earlierLoading_ = -1;
        // The user moved on, or searches - or it did not come: asked again at the next scroll.
        if (conversationId != activeConversation_ || serial != searchSerial_ || !r || !messageList_) return;
        std::vector<UltraIMMessage> older;
        // (A jump put older messages there meanwhile: from those, at the next scroll.)
        if (!messages_->OlderOf(page, before, older)) return;
        if (older.empty()) {
            // Nothing older in it. A page may come empty though there is
            // more (Matrix, of a stretch without messages): asked again a
            // few times, then this is the chat's beginning.
            if (page.empty() && ++earlierEmpty_ < kLookEmpty) LoadEarlierMessages();
            else earlierEnd_ = serial;
            return;
        }
        earlierEmpty_ = 0;
        // The reader stays where they are: as far from the end as before.
        const bool held = RevealHeld();
        const MessageListView::ScrollMetrics was = messageList_->GetScrollMetrics();
        const int fromEnd = was.maxScroll - was.scrollOffset;
        messages_->Prepend(older);
        olderShown_ = true;
        if (held) HoldReveal();
        else messageList_->SetVerticalScrollOffset(std::max(0, messageList_->GetScrollMetrics().maxScroll - fromEnd));
        for (const UltraIMMessage& m : older) EnsureVideoPreview(m);
        FindQuoted();
        if (window_) window_->RequestRedraw();
    });
}

void ChatCubeWindow::LoadEarlierWhenNear() {
    if (!messageList_) return;
    const MessageListView::ScrollMetrics at = messageList_->GetScrollMetrics();
    if (at.scrollOffset <= std::max(kEarlierWithin, at.viewportHeight)) LoadEarlierMessages();
}

void ChatCubeWindow::RefreshMessages() {
    const std::string conversationId = activeConversation_;
    if (conversationId.empty() || !messageList_ || !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind)
        return;
    // There may be earlier messages to scroll up to now, where there were none.
    earlierEnd_ = -1;
    earlierEmpty_ = 0;
    const int serial = searchSerial_;       // (the list that is shown, not a new one)
    std::weak_ptr<bool> alive = alive_;
    UltraIM_FetchMessages(activeProvider_, conversationId, "", kHistoryPage,
                          [this, alive, conversationId, serial](const UltraIMResult& r,
                                                                const std::vector<UltraIMMessage>& list) {
        if (auto a = alive.lock(); !a || !*a) return;
        if (!r) return;                     // what is shown stays; the next page of the copy asks again
        KeepMessages(conversationId, list);
        // The user moved on, searches, or the chat was opened anew meanwhile.
        if (conversationId != activeConversation_ || serial != searchSerial_ || !messageList_ ||
            !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind)
            return;
        const MessageListModel::PageFit fit = messages_->FitOf(list);
        if (fit == MessageListModel::PageFit::Apart && olderShown_ && !followEnd_) {
            // The reader is further up, in pages they scrolled to, and this
            // one does not reach them: shown in their place it would take
            // the reader's away. It is shown when they are back at the end.
            refreshAtEnd_ = true;
        } else if (fit != MessageListModel::PageFit::Same) {
            ShowFetchedMessages(list);
            FindQuoted();
        }
        // At the oldest message shown already: the page before it, which
        // may be there now - no scrolling would ask for it.
        if (!followEnd_) LoadEarlierWhenNear();
    });
}

void ChatCubeWindow::OnMessagesScrolled(bool atEnd) {
    // Scrolled up to within a screen of the oldest message shown: the page
    // before it is fetched, to be there when the reader gets to it.
    if (!atEnd) LoadEarlierWhenNear();
    if (atEnd != followEnd_ || (atEnd && unseenBelow_ > 0)) {
        followEnd_ = atEnd;
        if (atEnd) SeeMessagesBelow();     // scrolled down to them
        UpdateJumpDown();
    }
    // Back at the end, with a newest page that was held back (RefreshMessages)
    // - once it is said that the reader follows the end: a fetch may answer
    // within the call.
    if (atEnd && refreshAtEnd_) {
        refreshAtEnd_ = false;
        RefreshMessages();
    }
}

// The messages that came while the chat was scrolled up are in sight now:
// the chat is read, as it would have been had they come with the reader at
// the end. (A chat just opened or closed has none: its rows were cleared.)
void ChatCubeWindow::SeeMessagesBelow() {
    const bool unseen = unseenBelow_ > 0;
    unseenBelow_ = 0;
    if (unseen && messages_->GetRowCount() > 0 && !activeConversation_.empty() && (!compact_ || compactShowsChat_))
        MarkConversationRead(activeConversation_);
}

void ChatCubeWindow::UpdateJumpDown() {
    if (!jumpDown_) return;
    const bool show = !followEnd_ && messages_->GetRowCount() > 0;
    const bool blink = show && unseenBelow_ > 0;
    jumpDown_->SetTooltip(unseenBelow_ > 0 ? TrN("{n} new message - go to it", "{n} new messages - go to them",
                                                 unseenBelow_)
                                           : Tr("Go to the newest message"));
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (blink && !blinkTimer_ && app) {
        blinkOn_ = true;
        blinkTimer_ = app->StartTimer(kJumpDownBlinkMs, true, [this](TimerId) {
            blinkOn_ = !blinkOn_;
            ColourJumpDown();
        });
    } else if (!blink && blinkTimer_) {
        if (app) app->StopTimer(blinkTimer_);
        blinkTimer_ = 0;
        blinkOn_ = false;
    }
    ColourJumpDown();
    if (jumpDown_->IsVisible() != show) {
        jumpDown_->SetVisible(show);
        if (listPane_) listPane_->InvalidateLayout();
    }
    if (window_) window_->RequestRedraw();
}

// At rest the panel's colour with a hairline, like the other buttons; the
// lit half of a blink the accent, so a new message below catches the eye.
void ChatCubeWindow::ColourJumpDown() {
    if (!jumpDown_) return;
    ButtonStyle st = jumpDown_->GetStyle();
    st.borderWidth = blinkOn_ ? 0.0f : 1.0f;
    st.borderColor = L().line;
    st.normalColor = blinkOn_ ? L().accent : L().panel;
    st.hoverColor = blinkOn_ ? L().accentHover : L().hover;
    st.pressedColor = L().pressed;
    st.normalTextColor = blinkOn_ ? L().onAccent : L().ink;
    st.hoverTextColor = blinkOn_ ? L().onAccent : L().ink;
    st.pressedTextColor = L().ink;
    jumpDown_->SetStyle(st);
    jumpDown_->RequestRedraw();
}

bool ChatCubeWindow::AttachmentsPossible() const {
    UltraIMProviderInfo info;
    return !activeConversation_.empty() && UltraIM_GetProviderInfo(activeProvider_, info) &&
           (UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::ImageMessages) ||
            UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::FileTransfer));
}

void ChatCubeWindow::SendCurrentMessage() {
    if (activeConversation_.empty()) return;
    if (!MayChat(activeProvider_)) return;      // what was typed stays in the field
    const std::string text = Trim(input_->GetText());
    if (!editing_.clientMessageId.empty()) {
        SaveEdit(text);
        return;
    }
    // What is sent shows in the whole chat, not among a search's matches.
    if ((!searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) && (!text.empty() || !staged_.empty()))
        ClearSearch(true);
    const std::string replyTo = replyTo_.messageId;
    if (staged_.empty()) {
        if (!text.empty()) {
            SendText(text, replyTo);
            ClearComposerMode();
        }
        return;
    }
    // Handling > Transfer images, "Ask each time": the question first (it
    // comes back here with the answer), while the pictures wait in the strip.
    bool original = false;
    if (settings_.pictureTransfer == PictureTransfer::Ask) {
        if (!pictureAnswered_) return AskPictureTransfer();
        original = pictureOriginal_;
    }
    if (!LargeFilesMayGo(original || settings_.pictureTransfer == PictureTransfer::Original)) return;
    pictureAnswered_ = false;
    // What waits in the strip, each as a message of its own, the text as the
    // caption of the first picture or video; a strip of files alone sends
    // the text after them.
    std::vector<StagedAttachment> items;
    items.swap(staged_);
    for (const StagedAttachment& item : items) {
        if (item.tile) attachmentStrip_->RemoveChild(item.tile);
    }
    UpdateAttachmentStrip();
    bool captionSent = text.empty();
    bool replied = replyTo.empty();         // the first message answers
    for (const StagedAttachment& item : items) {
        const bool takesCaption = !captionSent && AttachmentKind(item.path) != UltraIMMessageType::File;
        SendAttachment(item.path, takesCaption ? text : std::string(), replied ? std::string() : replyTo, 0, false,
                       original);
        replied = true;
        if (takesCaption) captionSent = true;
    }
    if (!captionSent) SendText(text);
    ClearComposerMode();
    input_->SetText("");
    lastTypingSentMs_ = 0;
    UltraIM_SetTyping(activeProvider_, activeConversation_, false);
}

void ChatCubeWindow::SendText(const std::string& text, const std::string& replyTo) {
    if (activeConversation_.empty() || text.empty()) return;

    // Optimistic: the bubble is shown now, its ticks follow the events.
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(activeProvider_, info);
    UltraIMMessage message;
    message.providerId = activeProvider_;
    message.conversationId = activeConversation_;
    message.clientMessageId = UltraIM_NewClientMessageId();
    message.messageId = message.clientMessageId;
    message.senderId = info.localUserId;
    message.text = text;
    message.replyTo.messageId = replyTo;    // the list fills in the quote from the message shown
    message.timestampMs = NowMs();
    message.isOwn = true;
    message.deliveryStatus = UltraIMDeliveryStatus::Sending;
    UltraIM_AnnounceMessage(activeProvider_, message);      // can be changed from here on (CanEdit)
    const int rowsBefore = messages_->GetRowCount();
    messages_->Upsert(message);
    FollowNewMessage(messages_->GetRowCount() > rowsBefore);
    input_->SetText("");
    lastTypingSentMs_ = 0;
    UltraIM_SetTyping(activeProvider_, activeConversation_, false);

    sounds_->Play(SoundEvent::MessageOut);
    UltraIMSendOptions options;
    options.clientMessageId = message.clientMessageId;
    options.replyToMessageId = replyTo;
    // In the background, behind what was sent before it.
    const std::string provider = activeProvider_;
    const std::string conversation = activeConversation_;
    sendQueue_->Post([this, provider, conversation, text, options]() {
        const UltraIMResult r = UltraIM_SendText(provider, conversation, text, options);
        if (r) return;
        OnUI([this, id = options.clientMessageId, why = r.message, provider, conversation]() {
            NoteSendFailure(id, provider, conversation, why);
            messages_->UpdateStatus(id, UltraIMDeliveryStatus::Failed);
            SetStatus(TrF("Not sent: {0} - click the message for the details.", why));
        });
    });
}

void ChatCubeWindow::AttachFile() {
    if (activeConversation_.empty()) return;
    FileDialogOptions opts;
    opts.SetTitle(Tr("Send a picture, a video or a file")).SetParentWindow(window_.get());
    // Any file goes: every file shows (All files is the first type, the one
    // the dialog opens with); the pictures and videos this build reads are
    // a choice after it.
    opts.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    UltraCanvasFileLoader::AddLoadTypes(opts, Tr("Pictures and videos"), {MediaFormatCategory::Bitmap, MediaFormatCategory::Video});
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        StageAttachment(path, false);
    });
}

bool ChatCubeWindow::DropFiles(const UCEvent& event) {
    if (event.droppedFiles.empty()) return false;
    if (!chatView_ || !chatView_->IsVisible()) return true;     // signed out: nothing takes them
    // On a chat in the list: that chat, opened.
    const Point2Df at(static_cast<float>(event.pointerWindow.x), static_cast<float>(event.pointerWindow.y));
    if (conversationList_ && conversationList_->IsVisible() && conversationList_->ContainsInWindow(at)) {
        // The row whose rectangle, as drawn now (scrolled), holds the point.
        const Point2Di local(static_cast<int>(at.x - conversationList_->GetXInWindow()),
                             static_cast<int>(at.y - conversationList_->GetYInWindow()));
        const auto& list = conversations_->Conversations();
        for (size_t row = 0; row < list.size(); ++row) {
            if (!conversationList_->GetCellRect(static_cast<int>(row), 0).Contains(local)) continue;
            if (list[row].conversationId != activeConversation_) OpenConversation(list[row].conversationId);
            break;
        }
    }
    if (activeConversation_.empty()) {
        SetStatus(Tr("Drop the files on a chat, or open one first."));
        return true;
    }
    int staged = 0, folders = 0;
    std::error_code ec;
    for (const std::string& file : event.droppedFiles) {
        if (std::filesystem::is_regular_file(PathFromUtf8(file), ec)) {
            StageAttachment(file, false);
            ++staged;
        } else if (std::filesystem::is_directory(PathFromUtf8(file), ec)) {
            ++folders;
        }
    }
    if (folders > 0 && staged == 0) SetStatus(Tr("A folder cannot be sent - drop the files in it."));
    if (staged > 0) input_->SetFocus(true);
    if (window_) window_->RequestRedraw();
    return true;
}

bool ChatCubeWindow::PasteAttachment() {
    if (activeConversation_.empty()) return false;
    auto* clipboard = GetClipboard();
    if (!clipboard) return false;
    // Files copied in a file manager first - they come with their path as
    // text, which is not what to paste - then text, which the field takes,
    // then a picture: a screenshot, a copy from a browser or a drawing program.
    std::vector<std::string> files;
    if (clipboard->GetFiles(files) && !files.empty()) {
        int staged = 0;
        std::error_code ec;
        for (const std::string& file : files) {
            if (!std::filesystem::is_regular_file(PathFromUtf8(file), ec)) continue;
            StageAttachment(file, false);
            ++staged;
        }
        if (staged) return true;
    }
    std::string text;
    if (clipboard->GetText(text) && !text.empty() && LooksLikeText(text)) return false;
    std::vector<uint8_t> bytes;
    std::string format;
    if (!clipboard->GetImage(bytes, format) || bytes.empty()) return false;
    if (!AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures yet."));
        return true;
    }

    // Into a file of ChatCube's own, in its cache: the provider reads the
    // file, and the bubble shows it from there. PNG and JPEG as they came;
    // anything else (a bitmap, say) decoded and written as PNG.
    const std::string base = NewCachedPicturePath("Pasted");
    std::string path;
    if (base.empty()) {
        // no cache folder: reported below as unreadable
    } else if (format == "image/png" || format == "image/jpeg") {
        path = base + (format == "image/png" ? ".png" : ".jpg");
        std::FILE* out = OpenFileUtf8(path, "wb");
        const bool written = out && std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
        if (out) std::fclose(out);
        if (!written) path.clear();
    } else {
        UCImagePtr image = UCImage::LoadFromMemory(bytes);
        if (image && image->IsValid()) {
            path = base + ".png";
            UCImageSave::ImageExportOptions options;
            options.format = UCImageSaveFormat::PNG;
            if (!image->Save(path, options).empty()) path.clear();
        }
    }
    if (path.empty()) {
        SetStatus(Tr("The picture on the clipboard could not be read."));
        return true;
    }
    StageAttachment(path, true);
    return true;
}

std::string ChatCubeWindow::NewCachedPicturePath(const std::string& prefix) const {
    std::error_code ec;
    const std::filesystem::path folder = UltraCanvasDataFolder("ChatCube") / "cache" / "pasted";
    std::filesystem::create_directories(folder, ec);
    if (!std::filesystem::is_directory(folder, ec)) return {};
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32) || defined(_WIN64)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
    std::string name = prefix + "-" + stamp;
    for (int n = 1; std::filesystem::exists(folder / PathFromUtf8(name + ".png"), ec) ||
                    std::filesystem::exists(folder / PathFromUtf8(name + ".jpg"), ec); ++n)
        name = prefix + "-" + stamp + "-" + std::to_string(n);
    return PathToUtf8(folder / PathFromUtf8(name));
}

// ===== THE FEATURE ICONS =====

bool ChatCubeWindow::FeatureUsable(Feature feature) const {
    if (activeConversation_.empty()) return false;
    switch (feature) {
        case Feature::Emoji:
        case Feature::Location:
            return true;        // text (a location is its link); a sticker only where pictures go
        case Feature::Screenshot:
            return UltraCanvasDesktopShell::CanCaptureScreen() && AttachmentsPossible();
        case Feature::Attach:
        case Feature::VoiceMessage:
        case Feature::VideoMessage:
            break;
    }
    return AttachmentsPossible();
}

void ChatCubeWindow::ApplyFeatureIcons() {
    if (!plus_) return;
    const auto button = [this](Feature f) -> std::shared_ptr<UltraCanvasButton> {
        switch (f) {
            case Feature::Attach: return attach_;
            case Feature::Emoji: return emoji_;
            case Feature::Screenshot: return screenshot_;
            case Feature::Location: return location_;
            case Feature::VoiceMessage: return recordVoice_;
            case Feature::VideoMessage: return recordVideo_;
        }
        return nullptr;
    };
    bool anyBehindPlus = !ExtensionFeatureItems().empty();
    for (Feature f : kAllFeatures) {
        auto b = button(f);
        if (!b) continue;
        const FeaturePlace place = PlaceOf(f);
        b->SetVisible(place == FeaturePlace::Field);
        b->SetDisabled(!FeatureUsable(f));
        if (f == Feature::Emoji && emojiSets_) {
            // A phone: the face alone, its sets from the grid's own list.
            emojiSets_->SetVisible(place == FeaturePlace::Field && !compact_);
            emojiSets_->SetDisabled(!FeatureUsable(f));
        }
        if (place == FeaturePlace::Menu) anyBehindPlus = true;
    }
    plus_->SetVisible(anyBehindPlus);
    plus_->SetDisabled(activeConversation_.empty());
    // A phone's row: +, the field, the smileys, then the microphone or Send.
    if (emoji_) emoji_->layoutItem.SetFlexOrder(compact_ ? 1 : 0);
    for (const auto& b : {recordVideo_, recordVoice_, send_}) {
        if (b) b->layoutItem.SetFlexOrder(compact_ ? 2 : 0);
    }
    UpdateSendButton();
    if (composerRow_) composerRow_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::RunFeature(Feature feature) {
    if (!FeatureUsable(feature)) return;
    switch (feature) {
        case Feature::Attach: AttachFile(); break;
        case Feature::Emoji: OpenEmojiGrid(); break;
        case Feature::Screenshot: TakeScreenshot(); break;
        case Feature::Location: OpenLocation(); break;
        case Feature::VoiceMessage: StartVoiceRecording(); break;
        case Feature::VideoMessage: OpenVideoRecorder(); break;
    }
}

Rect2Di ChatCubeWindow::WindowRectOf(UltraCanvasUIElement& element) const {
    const Point2Df at = element.GetPositionInWindow();
    return Rect2Di(static_cast<int>(at.x), static_cast<int>(at.y), static_cast<int>(element.GetWidth()),
                   static_cast<int>(element.GetHeight()));
}

std::vector<MenuItemData> ChatCubeWindow::ExtensionFeatureItems() {
    std::vector<MenuItemData> items;
    for (const auto& extension : UltraCanvasAppExtensions<ChatCubeExtension>::All())
        extension->ExtendFeatureMenu(*this, activeProvider_, activeConversation_, items);
    return items;
}

void ChatCubeWindow::OpenFeatureMenu() {
    if (!window_ || !plus_) return;
    featureMenu_ = std::make_shared<UltraCanvasMenu>("cc-feature-menu", 0, 0, 260, 0);
    featureMenu_->SetMenuType(MenuType::PopupMenu);
    int items = 0;
    for (Feature f : kAllFeatures) {
        if (PlaceOf(f) != FeaturePlace::Menu) continue;
        // After the menu has gone: a feature may open a window or a popup
        MenuItemData item = MenuItemData::Action(FeatureName(f), IconPath(FeatureIcon(f)), [this, f]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([this, f, alive = std::weak_ptr<bool>(alive_)]() {
                    if (auto a = alive.lock(); a && *a) RunFeature(f);
                });
            }
        });
        item.enabled = FeatureUsable(f);
        featureMenu_->AddItem(item);
        ++items;
    }
    for (const MenuItemData& item : ExtensionFeatureItems()) {
        featureMenu_->AddItem(item);
        ++items;
    }
    if (items == 0) return;
    // A phone: the features as tiles over the keyboard's place.
    if (OpenAsSheet(*featureMenu_, std::string(), MenuSheet::Style::Tiles)) return;
    featureMenu_->OpenMenuAnchored(WindowRectOf(*plus_), *window_, PopupElementSettings());
}

void ChatCubeWindow::OpenEmojiGrid() {
    if (!window_ || activeConversation_.empty()) return;
    // From its own button when that is shown, else from the + it is behind
    UltraCanvasUIElement* anchor = emoji_ && emoji_->IsVisible() ? static_cast<UltraCanvasUIElement*>(emoji_.get())
                                                                 : static_cast<UltraCanvasUIElement*>(plus_.get());
    if (!anchor) return;
    emojiPicker_.OpenGrid(*window_, WindowRectOf(*anchor), settings_.emojiSet);
}

void ChatCubeWindow::OpenEmojiSets() {
    if (!window_ || !emojiSets_ || activeConversation_.empty()) return;
    emojiPicker_.OpenSetList(*window_, WindowRectOf(*emoji_));
}

void ChatCubeWindow::InsertIntoMessage(const std::string& text) {
    if (!input_ || text.empty()) return;
    input_->SetFocus(true);
    input_->InsertText(text);
}

void ChatCubeWindow::StageSticker(const std::string& svgPath) {
    if (!AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures yet."));
        return;
    }
    // As a PNG, which every network shows; the drawing itself if that
    // cannot be made
    const std::string base = NewCachedPicturePath("Sticker");
    if (!base.empty()) {
        UCImagePtr drawing = UCImage::Get(svgPath);
        if (drawing && drawing->IsValid()) {
            const std::string path = base + ".png";
            UCImageSave::ImageExportOptions options;
            options.format = UCImageSaveFormat::PNG;
            options.targetWidth = 256;
            options.targetHeight = 256;
            if (drawing->Save(path, options).empty()) {
                StageAttachment(path, true);
                return;
            }
        }
    }
    std::error_code ec;
    const std::string copy = base.empty() ? std::string() : base + ".svg";
    if (!copy.empty() && std::filesystem::copy_file(PathFromUtf8(svgPath), PathFromUtf8(copy), ec)) {
        StageAttachment(copy, true);
    } else {
        SetStatus(Tr("The sticker could not be prepared."));
    }
}

void ChatCubeWindow::OpenLocation() {
    if (!window_ || activeConversation_.empty()) return;
    if (!locationWindow_) {
        locationWindow_ = std::make_unique<ChatCubeLocationWindow>(
            version_, [this](const MapPlace& place) { InsertLocation(place); });
    }
    locationWindow_->Show(window_.get());
}

void ChatCubeWindow::InsertLocation(const MapPlace& place) {
    if (activeConversation_.empty() || !input_) return;
    // The text alone: ChatCube shows it as a map card, every other program
    // as the place's name and its link
    std::string text = LocationText(place);
    // On a line of its own after what is written already
    const std::string written = input_->GetText();
    if (!written.empty() && written.back() != '\n') text = "\n" + text;
    input_->MoveCursorToEnd();
    InsertIntoMessage(text);
    if (window_) window_->RaiseAndFocus();
}

// ===== A SCREENSHOT INTO THE COMPOSER =====

void ChatCubeWindow::TakeScreenshot(bool forShare) {
    if (screenshotRunning_ || !window_) return;
    if (forShare && callId_.empty()) return;
    if (!forShare && activeConversation_.empty()) return;
    if (!forShare && !AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures yet."));
        return;
    }
    screenPickForShare_ = forShare;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    // Out of the picture: hidden, and given a moment to leave the screen
    // (the window system takes it off after the call returns)
    screenshotRunning_ = true;
    window_->Hide();
    screenshotTimer_ = app->StartTimer(kScreenshotSettleMs, false, [this](TimerId) {
        screenshotTimer_ = 0;
        PickScreenArea();
    });
}

void ChatCubeWindow::PickScreenArea() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    std::string error;
    if (!app || !UltraCanvasDesktopShell::CaptureScreenImage(screenShot_, &error)) {
        EndScreenshot();
        SetStatus(TrF("The screen could not be captured: {0}", error));
        return;
    }
    // A window clicked or an area dragged; where the platform lists no
    // windows (Wayland, macOS), an area, Enter taking the whole screen
    std::vector<ScreenAreaWindow> windows = ScreenArea::ListPickableWindows();
    const ScreenAreaMode mode = windows.empty() ? ScreenAreaMode::Rectangle : ScreenAreaMode::Window;
    screenPicker_ = std::make_unique<UltraCanvasScreenAreaPicker>();
    screenPicker_->SetTitle("ChatCube");
    screenPicker_->SetMagnifier(settings_.magnifierEnabled, settings_.magnifierFactor, settings_.magnifierSize);
    // The picker is let go of from the UI thread's queue, not from inside
    // its own callback
    std::weak_ptr<bool> alive = alive_;
    // A window clicked: the one whose rectangle - on the screen - is the
    // area, topmost first; a shared window is followed when it moves.
    const Rect2Di desktop(screenShot_.x, screenShot_.y, screenShot_.width, screenShot_.height);
    screenPicker_->onSelected = [this, app, alive, windows, desktop](const Rect2Di& area) {
        uint64_t windowId = 0;
        for (auto w = windows.rbegin(); w != windows.rend() && windowId == 0; ++w)
            if (w->bounds == area || ScreenArea::ClipRect(w->bounds, desktop) == area) windowId = w->id;
        app->PostToUIThread([this, area, alive, windowId, desktop]() {
            if (auto a = alive.lock(); !a || !*a) return;
            screenPicker_.reset();
            const bool forShare = screenPickForShare_;
            if (!forShare) StageScreenshot(area);
            EndScreenshot();
            // Shared once ChatCube is back: what was picked is what goes out.
            if (forShare) BeginScreenShare(area, windowId, desktop);
        });
    };
    screenPicker_->onCancelled = [this, app, alive]() {
        app->PostToUIThread([this, alive]() {
            if (auto a = alive.lock(); !a || !*a) return;
            screenPicker_.reset();
            EndScreenshot();
        });
    };
    if (!screenPicker_->Open(screenShot_, mode, windows, &error)) {
        screenPicker_.reset();
        EndScreenshot();
        SetStatus(error);
    }
}

void ChatCubeWindow::StageScreenshot(const Rect2Di& area) {
    ClipboardDib::RgbaImage image;
    std::vector<uint8_t> png;
    const std::string base = NewCachedPicturePath("Screenshot");
    if (base.empty() || !ScreenArea::CropToRgba(screenShot_, area, image) || !ClipboardDib::EncodePng(image, png)) {
        SetStatus(Tr("The screenshot could not be kept."));
        return;
    }
    const std::string path = base + ".png";
    std::FILE* out = OpenFileUtf8(path, "wb");
    const bool written = out && std::fwrite(png.data(), 1, png.size(), out) == png.size();
    const bool closed = out && std::fclose(out) == 0;
    if (!written || !closed) {
        std::error_code ec;
        std::filesystem::remove(PathFromUtf8(path), ec);
        SetStatus(Tr("The screenshot could not be kept."));
        return;
    }
    StageAttachment(path, true);
}

void ChatCubeWindow::EndScreenshot() {
    screenShot_ = DesktopScreenImage();     // the whole screen's pixels, let go of
    screenshotRunning_ = false;
    screenPickForShare_ = false;
    if (!window_) return;
    window_->Show();
    window_->RaiseAndFocus();
    if (input_) input_->SetFocus(true);
}

void ChatCubeWindow::StageAttachment(const std::string& path, bool ownFile) {
    if (activeConversation_.empty() || path.empty()) return;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(PathFromUtf8(path), ec)) {
        SetStatus(TrF("There is no file {0}", path));
        return;
    }
    if (!AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures or files yet."));
        if (ownFile) std::filesystem::remove(PathFromUtf8(path), ec);
        return;
    }
    for (const StagedAttachment& item : staged_) {
        if (item.path == path) return;      // already waiting
    }

    // The tile: the picture, or the file's name and size, with the x at its
    // top right corner.
    const std::string id = "cc-staged-" + std::to_string(++stagedCount_);
    const bool picture = IsPictureFile(path);
    const int width = picture ? kTileSide : kFileTileWidth;
    auto tile = std::make_shared<UltraCanvasContainer>(id);
    tile->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    tile->size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
    tile->size.height = CSSLayout::Dimension::Px(static_cast<float>(kTileSide));
    OnLook(tile, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 10.0f);
    });
    const std::string fileName = PathToUtf8(PathFromUtf8(path).filename());
    if (picture) {
        auto image = std::make_shared<UltraCanvasImageElement>(id + "-picture", 0, 0, kTileSide, kTileSide);
        image->SetFitMode(ImageFitMode::Cover);
        image->SetBorderRadius(10.0f);
        image->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        image->size.width = CSSLayout::Dimension::Px(static_cast<float>(kTileSide));
        image->size.height = CSSLayout::Dimension::Px(static_cast<float>(kTileSide));
        image->SetTooltip(fileName);
        image->LoadFromFile(path, true);
        tile->AddChild(image);
    } else {
        // The name over the size, each at its place (a non-zero offset keeps
        // a child out of the flow, which is what leaves the x its corner).
        const int textWidth = width - kTileClose - 20;
        auto name = std::make_shared<UltraCanvasLabel>(id + "-name", 10, 12, textWidth, 18);
        name->SetText(fileName);
        name->SetFontSize(kTextFont);
        name->SetFontWeight(FontWeight::Bold);
        SetInk(name, &Look::ink);
        name->SetWrap(TextWrap::WrapNone);
        name->SetTooltip(fileName);
        tile->AddChild(name);
        const int64_t bytes = static_cast<int64_t>(std::filesystem::file_size(PathFromUtf8(path), ec));
        auto size = std::make_shared<UltraCanvasLabel>(id + "-size", 10, 34, textWidth, 16);
        size->SetText(bytes > 0 ? FormatSize(bytes) : std::string());
        size->SetFontSize(kTextFont - 1.0f);
        SetInk(size, &Look::inkMuted);
        tile->AddChild(size);
    }
    // The x, over the tile's top right corner (a non-zero offset places it
    // there, outside the flow).
    auto remove = std::make_shared<UltraCanvasButton>(id + "-remove", width - kTileClose - 3, 3, kTileClose, kTileClose, "");
    // White on a dark disc over the picture, red under the pointer.
    OnLook(remove, [](UltraCanvasButton& b) {
        ButtonStyle st = b.GetStyle();
        st.cornerRadius = kTileClose / 2.0f;
        st.borderWidth = 0.0f;
        st.normalColor = Color(0, 0, 0, 150);
        st.hoverColor = L().danger;
        st.pressedColor = Darker(L().danger, 24);
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = Color(255, 255, 255, 255);
        b.SetStyle(st);
    });
    remove->SetIcon(IconPath("close"));
    remove->SetIconSize(12, 12);
    remove->SetUseIconAsMask(true);
    remove->SetTooltip(Tr("Remove"));
    remove->SetOnClick([this, tile = tile.get()]() { RemoveStagedAttachment(tile); });
    tile->AddChild(remove);

    staged_.push_back({path, ownFile, tile});
    attachmentStrip_->AddChild(tile);
    UpdateAttachmentStrip();
    input_->SetFocus(true);
}

void ChatCubeWindow::RemoveStagedAttachment(const UltraCanvasContainer* tile) {
    for (auto it = staged_.begin(); it != staged_.end(); ++it) {
        if (it->tile.get() != tile) continue;
        if (it->ownFile) {
            std::error_code ec;
            std::filesystem::remove(PathFromUtf8(it->path), ec);
        }
        attachmentStrip_->RemoveChild(it->tile);
        staged_.erase(it);
        break;
    }
    UpdateAttachmentStrip();
    // The click on the x took the focus: back to the field, so Enter sends.
    input_->SetFocus(true);
}

void ChatCubeWindow::UpdateAttachmentStrip() {
    attachmentStrip_->SetVisible(!staged_.empty());
    if (compact_) UpdateSendButton();
    const std::string key = settings_.ctrlEnterSends ? Tr("Ctrl+Enter") : Tr("Enter");
    send_->SetTooltip(staged_.empty()       ? TrF("Send ({0})", key)
                      : staged_.size() == 1 ? TrF("Send the file ({0})", key)
                                            : TrF("Send the files ({0})", key));
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::AskPictureTransfer() {
    if (pictureAsking_ || !window_) return;
    std::vector<std::string> pictures;
    for (const StagedAttachment& item : staged_) {
        if (AttachmentKind(item.path) == UltraIMMessageType::Image) pictures.push_back(item.path);
    }
    // Nothing a copy could be made of: nothing to ask.
    if (pictures.empty()) {
        pictureAnswered_ = true;
        pictureOriginal_ = false;
        return SendCurrentMessage();
    }
    pictureAsking_ = true;
    SetStatus(pictures.size() == 1 ? Tr("Measuring the picture\xE2\x80\xA6") : Tr("Measuring the pictures\xE2\x80\xA6"));
    const std::string folder = PathToUtf8(UltraCanvasDataFolder("ChatCube") / "sent-pictures");
    const std::string conversation = activeConversation_;
    sendQueue_->Post([this, pictures, folder, conversation]() {
        int64_t originals = 0, optimized = 0;
        int smaller = 0;
        OptimizedPicture one;
        for (const std::string& path : pictures) {
            const OptimizedPicture copy = OptimizePicture(path, folder);
            originals += copy.originalBytes;
            optimized += copy.path.empty() ? copy.originalBytes : copy.bytes;
            if (!copy.path.empty() && smaller++ == 0) one = copy;
        }
        OnUI([this, pictures, originals, optimized, smaller, one, conversation]() {
            pictureAsking_ = false;
            SetStatus(std::string());
            // Taken out of the strip meanwhile, or another chat opened (they wait in its draft).
            if (!window_ || staged_.empty() || conversation != activeConversation_) return;
            // No copy would be smaller: the pictures go as they are.
            if (smaller == 0) {
                pictureAnswered_ = true;
                pictureOriginal_ = false;
                return SendCurrentMessage();
            }
            const bool single = pictures.size() == 1;
            // (A file's name in a code span: its underscores are not read as emphasis.)
            std::string name = PathToUtf8(PathFromUtf8(pictures.front()).filename());
            name.erase(std::remove(name.begin(), name.end(), '`'), name.end());
            DialogConfig config;
            config.title = "ChatCube";
            config.heading = single ? Tr("Send the optimized picture or the original?")
                                    : Tr("Send the optimized pictures or the originals?");
            config.message =
                single ? TrF("`{0}`\n\nOriginal: {1}\n\nOptimized: {2} - a JPEG of {3} x {4} pixels", name,
                             FormatSize(originals), FormatSize(optimized), std::to_string(one.width),
                             std::to_string(one.height))
                       : TrF("{0} pictures\n\nOriginals: {1}\n\nOptimized: {2}", std::to_string(pictures.size()),
                             FormatSize(originals), FormatSize(optimized));
            config.message += "\n\n" + Tr("The optimized copy arrives faster and looks the same on a screen; the "
                                           "original keeps every pixel. Settings > Handling > Transfer images "
                                           "decides whether this is asked.");
            config.dialogType = DialogType::Question;
            config.buttons = DialogButtons::NoButtons;
            config.width = 560;
            config.height = 330;
            auto dialog = UltraCanvasDialogManager::CreateDialog(config);
            if (!dialog) return;
            dialog->AddCustomButton(Tr("Send optimized"), DialogResult::Yes, DialogButtonRole::Default);
            dialog->AddCustomButton(Tr("Send original"), DialogResult::No);
            dialog->AddCustomButton(Tr("Cancel"), DialogResult::Cancel, DialogButtonRole::Cancel);
            dialog->SetFollowTheme(true);
            pictureAsking_ = true;
            std::weak_ptr<bool> alive = alive_;
            UltraCanvasDialogManager::ShowDialog(dialog, [this, alive](DialogResult result) {
                if (auto a = alive.lock(); !a || !*a) return;
                pictureAsking_ = false;
                if (result != DialogResult::Yes && result != DialogResult::No) return;   // what waits stays in the strip
                pictureAnswered_ = true;
                pictureOriginal_ = result == DialogResult::No;
                SendCurrentMessage();
            }, window_.get());
        });
    });
}

// ============================================================================
// LARGE FILES (ChatCubeCloud.h)
// ============================================================================

bool ChatCubeWindow::LargeFilesMayGo(bool originalPictures) {
    if (!cloud_ || activeProvider_ != providerId_) return true;     // the other networks have their own limits
    std::string path;
    int64_t bytes = 0;
    for (const StagedAttachment& item : staged_) {
        // The optimized copy of a picture is far below it.
        if (!originalPictures && AttachmentKind(item.path) == UltraIMMessageType::Image) continue;
        std::error_code ec;
        const auto size = std::filesystem::file_size(PathFromUtf8(item.path), ec);
        if (ec || static_cast<int64_t>(size) <= bytes) continue;
        bytes = static_cast<int64_t>(size);
        path = item.path;
    }
    const bool asked = std::exchange(cloudAsked_, false);
    if (bytes <= kDirectFileBytes) return true;
    if (cloudAsking_) return false;
    if (cloud_->Takes(bytes) == CloudStorage::LargeFile::Goes) {
        if (!settings_.cloudTold) {
            settings_.cloudTold = true;
            settings_.Save();
            SetStatus(Tr("Files over 64 MB now go through your ULTRA OS Cloud, encrypted - see Settings > Networks > "
                         "Cloud storage."));
        }
        return true;
    }
    // As it stands now: a plan may have been bought, or room made, since
    // ChatCube last heard.
    const CloudStorage::Info info = cloud_->GetInfo();
    if (!asked && info.signedIn && !info.signInAgain && settings_.cloudFiles) {
        cloudAsking_ = true;
        SetStatus(Tr("Asking your ULTRA OS Cloud\xE2\x80\xA6"));
        std::weak_ptr<bool> alive = alive_;
        cloud_->Refresh([this, alive, conversation = activeConversation_](const std::string&) {
            if (auto a = alive.lock(); !a || !*a) return;
            cloudAsking_ = false;
            SetStatus(std::string());
            // Taken out of the strip meanwhile, or another chat opened (they wait in its draft).
            if (staged_.empty() || conversation != activeConversation_) {
                pictureAnswered_ = false;
                return;
            }
            cloudAsked_ = true;
            SendCurrentMessage();
        });
        return false;
    }
    AskAboutCloud(path, bytes);
    return false;
}

void ChatCubeWindow::AskAboutCloud(const std::string& path, int64_t bytes) {
    pictureAnswered_ = false;           // asked again with the next send
    if (!window_) return;
    const CloudStorage::LargeFile answer = cloud_->Takes(bytes);
    const CloudStorage::Info info = cloud_->GetInfo();
    const bool settings = answer == CloudStorage::LargeFile::NotSignedIn ||
                          answer == CloudStorage::LargeFile::SignInAgain ||
                          answer == CloudStorage::LargeFile::SwitchedOff;
    const bool store = !settings && answer != CloudStorage::LargeFile::NoAccountHere &&
                       info.moreUrl.rfind("http", 0) == 0;
    // (A file's name in a code span: its underscores are not read as emphasis.)
    std::string name = PathToUtf8(PathFromUtf8(path).filename());
    name.erase(std::remove(name.begin(), name.end(), '`'), name.end());
    DialogConfig config;
    config.title = "ChatCube";
    config.heading = Tr("This file is too large to send like this");
    config.message = "`" + name + "`  (" + UltraLocalisation::FormatFileSize(static_cast<uint64_t>(bytes)) + ")\n\n" +
                     cloud_->WhyNot(answer, bytes);
    if (settings)
        config.message += "\n\n" + Tr("A file is encrypted on this computer before it leaves, and only the chat can "
                                      "open it. Whoever receives it needs no account.");
    config.dialogType = DialogType::Information;
    config.buttons = DialogButtons::NoButtons;
    config.width = 560;
    config.height = 330;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    if (settings) dialog->AddCustomButton(Tr("Cloud storage settings"), DialogResult::Yes, DialogButtonRole::Default);
    if (store) dialog->AddCustomButton(Tr("Get more storage"), DialogResult::No, DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Close"), DialogResult::Cancel, DialogButtonRole::Cancel);
    dialog->SetFollowTheme(true);
    std::weak_ptr<bool> alive = alive_;
    UltraCanvasDialogManager::ShowDialog(dialog, [this, alive, more = info.moreUrl](DialogResult result) {
        if (auto a = alive.lock(); !a || !*a) return;
        if (result == DialogResult::Yes) OpenSettings(ChatCubeSettingsWindow::kCloudPage);
        else if (result == DialogResult::No) OpenURL(more);
    }, window_.get());
}

std::string ChatCubeWindow::WhyNotSent(const std::string& providerId, const std::string& path,
                                       const std::string& why) const {
    if (!cloud_ || providerId != providerId_ || path.empty()) return why;
    std::error_code ec;
    const auto size = static_cast<int64_t>(std::filesystem::file_size(PathFromUtf8(path), ec));
    if (ec) return why;
    const std::string reason = cloud_->WhyNot(cloud_->Takes(size), size);
    return reason.empty() ? why : reason;
}

void ChatCubeWindow::SendAttachment(const std::string& path, const std::string& caption, const std::string& replyTo,
                                    double seconds, bool voice, bool original) {
    if (activeConversation_.empty() || path.empty()) return;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(PathFromUtf8(path), ec)) {
        SetStatus(TrF("There is no file {0}", path));
        return;
    }
    const UltraIMMessageType kind = voice ? UltraIMMessageType::Audio : AttachmentKind(path);

    // Optimistic, like a text: the bubble shows the file at once; what takes
    // time - a picture's size, a video's preview picture and length - is
    // found in the background and the bubble follows.
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(activeProvider_, info);
    UltraIMMessage message;
    message.providerId = activeProvider_;
    message.conversationId = activeConversation_;
    message.clientMessageId = UltraIM_NewClientMessageId();
    message.messageId = message.clientMessageId;
    message.senderId = info.localUserId;
    message.type = kind;
    message.text = kind == UltraIMMessageType::File ? std::string() : caption;
    message.attachment.localPath = path;
    message.attachment.isDownloaded = true;
    message.attachment.fileName = PathToUtf8(PathFromUtf8(path).filename());
    message.attachment.fileSizeBytes = static_cast<int64_t>(std::filesystem::file_size(PathFromUtf8(path), ec));
    message.attachment.durationSeconds = seconds;
    message.replyTo.messageId = replyTo;
    message.timestampMs = NowMs();
    message.isOwn = true;
    message.deliveryStatus = UltraIMDeliveryStatus::Sending;
    UltraIM_AnnounceMessage(activeProvider_, message);      // its caption can be changed from here on (CanEdit)
    const int rowsBefore = messages_->GetRowCount();
    messages_->Upsert(message);
    // A file of some size shows its bar from the start.
    if (message.attachment.fileSizeBytes > 256 * 1024)
        messages_->SetTransfer(message.clientMessageId, {0, message.attachment.fileSizeBytes, true});
    FollowNewMessage(messages_->GetRowCount() > rowsBefore);

    sounds_->Play(SoundEvent::MessageOut);
    UltraIMSendOptions options;
    options.clientMessageId = message.clientMessageId;
    options.replyToMessageId = replyTo;
    options.durationSeconds = seconds;
    const std::string provider = activeProvider_;
    const std::string conversation = activeConversation_;
    const bool voiceNotes = UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::VoiceNotes);
    // Handling > Transfer images: the original, or an optimized copy when
    // that is smaller (the question of "Ask each time" is answered by now).
    const bool keepOriginal = original || settings_.pictureTransfer == PictureTransfer::Original;
    const std::string sentFolder = PathToUtf8(UltraCanvasDataFolder("ChatCube") / "sent-pictures");
    sendQueue_->Post([this, message, provider, conversation, path, caption, kind, voice, voiceNotes, options,
                      keepOriginal, sentFolder]() mutable {
        // What the bubble can show before the file is gone: a picture's size,
        // a video's preview picture, size and length.
        UltraIMAttachment found = message.attachment;
        bool learned = false;
        // The file that goes: the picture's optimized copy, or what was chosen.
        std::string sendPath = path;
        if (kind == UltraIMMessageType::Image && !voice) {
            if (keepOriginal) {
                options.picture = UltraIMPictureHandling::Original;
            } else {
                const OptimizedPicture copy = OptimizePicture(path, sentFolder);
                if (!copy.path.empty()) {
                    sendPath = copy.path;
                    options.picture = UltraIMPictureHandling::Prepared;
                    found.localPath = copy.path;
                    found.fileSizeBytes = copy.bytes;
                    found.width = copy.width;
                    found.height = copy.height;
                    learned = true;
                }
            }
        }
        if (sendPath != path) {
            // (Measured with the copy.)
        } else if (IsPictureFile(path)) {
            // GetFresh: not the shared cache, from this thread.
            UCImagePtr image = UCImage::GetFresh(path);
            if (image && image->IsValid()) {
                found.width = image->GetWidth();
                found.height = image->GetHeight();
                learned = true;
            }
        } else if (kind == UltraIMMessageType::Video) {
            VideoFileInfo facts;
            if (ReadVideoFileInfo(path, facts)) {
                if (facts.duration > 0) found.durationSeconds = facts.duration;
                found.width = facts.displayWidth > 0 ? facts.displayWidth : facts.width;
                found.height = facts.displayHeight > 0 ? facts.displayHeight : facts.height;
                learned = true;
            }
            int w = 0, h = 0;
            // The provider asks for the same preview; it is made once.
            const std::string preview = UltraIM_MakePreview(path, "video/mp4", 320, w, h);
            if (!preview.empty()) {
                found.thumbnailPath = preview;
                if (found.width <= 0 || found.height <= 0) {
                    found.width = w;
                    found.height = h;
                }
                learned = true;
            }
            if (found.durationSeconds > 0) options.durationSeconds = found.durationSeconds;
        }
        if (learned) {
            OnUI([this, id = message.clientMessageId, found]() {
                const UltraIMMessage* shown = messages_->FindMessage(id);
                if (!shown) return;
                UltraIMMessage updated = *shown;
                updated.attachment.localPath = found.localPath;         // the optimized copy, when one goes
                updated.attachment.fileSizeBytes = found.fileSizeBytes;
                updated.attachment.width = found.width;
                updated.attachment.height = found.height;
                updated.attachment.thumbnailPath = found.thumbnailPath;
                if (found.durationSeconds > 0) updated.attachment.durationSeconds = found.durationSeconds;
                messages_->Upsert(updated);
            });
        }
        UltraIMResult r;
        if (voice && voiceNotes) r = UltraIM_SendVoiceNote(provider, conversation, path, options);
        else if (kind == UltraIMMessageType::Image) r = UltraIM_SendImage(provider, conversation, sendPath, caption, options);
        else if (kind == UltraIMMessageType::Video) r = UltraIM_SendVideo(provider, conversation, path, caption, options);
        else r = UltraIM_SendFile(provider, conversation, path, options);   // a recording, where no voice messages
        if (r) return;
        OnUI([this, id = message.clientMessageId, why = WhyNotSent(provider, sendPath, r.message), provider,
              conversation]() {
            NoteSendFailure(id, provider, conversation, why);
            messages_->ClearTransfer(id);
            messages_->UpdateStatus(id, UltraIMDeliveryStatus::Failed);
            SetStatus(TrF("Not sent: {0} - click the message for the details.", why));
        });
    });
}

// ============================================================================
// MESSAGES THAT WERE NOT SENT
// ============================================================================

namespace {

// What the reason most likely means, for the networks' usual refusals; empty
// when there is nothing to add to the network's own words.
std::string SendFailureHint(const std::string& reason) {
    auto has = [&reason](const char* word) { return reason.find(word) != std::string::npos; };
    if (has("PHOTO_INVALID") || has("IMAGE_PROCESS_FAILED") || has("PHOTO_EXT_INVALID") ||
        has("PHOTO_SAVE_FILE_INVALID"))
        return Tr("Telegram did not take the picture as a photo (its size, shape or format). "
                  "Sent as a file, it usually goes.");
    if (has("SEND_PHOTOS_FORBIDDEN") || has("SEND_MEDIA_FORBIDDEN") || has("SEND_DOCS_FORBIDDEN") ||
        has("SEND_PLAIN_FORBIDDEN") || has("Not enough rights") || has("CHAT_WRITE_FORBIDDEN") || has("M_FORBIDDEN"))
        return Tr("This chat does not let you send this kind of message.");
    if (has("USER_IS_BLOCKED") || has("YOU_BLOCKED_USER") || has("PRIVACY") || has("PEER_ID_INVALID"))
        return Tr("The other person does not take messages from you: blocked, or by their privacy settings.");
    if (has("FLOOD_WAIT") || has("Too Many Requests") || has("M_LIMIT_EXCEEDED") || has("HTTP 429") ||
        reason.rfind("429", 0) == 0)
        return Tr("Too many messages in a short time: the network asks you to wait a while before sending again.");
    if (has("FILE_PART") || has("FILE_REFERENCE") || has("There is no file") || has("Can't open") ||
        has("Failed to open") || has("No such file") || has("FILE_ID_INVALID"))
        return Tr("The file could not be read or uploaded completely. Check that it is still there and send it again.");
    if (has("No answer") || has("Timeout") || has("timed out") || has("NETWORK") || has("Connection"))
        return Tr("The network did not answer. Check the connection and send it again.");
    return std::string();
}

const char* OperatingSystemName() {
#if defined(__ANDROID__)
    return "Android";
#elif defined(ULTRACANVAS_IOS)
    return "iOS";
#elif defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "unknown system";
#endif
}

std::string MessageKindWords(const UltraIMMessage& m) {
    switch (m.type) {
        case UltraIMMessageType::Text:        return Tr("text");
        case UltraIMMessageType::Image:       return Tr("picture");
        case UltraIMMessageType::File:        return Tr("file");
        case UltraIMMessageType::Sticker:     return Tr("sticker");
        case UltraIMMessageType::Audio:       return Tr("voice message or sound");
        case UltraIMMessageType::Video:       return Tr("video");
        case UltraIMMessageType::SystemEvent: return Tr("event");
    }
    return std::string();
}

} // namespace

void ChatCubeWindow::NoteSendFailure(const std::string& clientId, const std::string& providerId,
                                     const std::string& conversationId, const std::string& reason) {
    if (clientId.empty()) return;
    SendFailure& failure = sendFailures_[clientId];
    failure.providerId = providerId;
    failure.conversationId = conversationId;
    // A later report without words keeps the earlier one's.
    if (!reason.empty() || failure.reason.empty()) failure.reason = reason;
    failure.whenMs = NowMs();
    if (messages_) {
        // Its tooltip says why from now on.
        if (const UltraIMMessage* shown = messages_->FindMessage(clientId)) messages_->Upsert(*shown);
    }
}

std::string ChatCubeWindow::SendFailureReason(const std::string& clientId) const {
    auto it = sendFailures_.find(clientId);
    return it != sendFailures_.end() ? it->second.reason : std::string();
}

std::string ChatCubeWindow::SendFailureReport(const UltraIMMessage& message) const {
    auto it = sendFailures_.find(message.clientMessageId);
    const SendFailure* failure = it != sendFailures_.end() ? &it->second : nullptr;
    const std::string provider = failure && !failure->providerId.empty() ? failure->providerId
                               : !message.providerId.empty() ? message.providerId : activeProvider_;
    const std::string conversationId = failure && !failure->conversationId.empty() ? failure->conversationId
                                                                                   : message.conversationId;
    std::ostringstream out;
#ifdef CHATCUBE_VERSION
    out << "ChatCube " << CHATCUBE_VERSION << " (" << OperatingSystemName() << ")\n";
#else
    out << "ChatCube (" << OperatingSystemName() << ")\n";
#endif
    out << Tr("Network") << ": " << NetworkName(provider) << " (" << provider << ")\n";
    const UltraIMConversation* chat = conversations_ ? conversations_->Find(conversationId) : nullptr;
    out << Tr("Chat") << ": " << (chat && !chat->title.empty() ? chat->title : conversationId);
    if (chat && chat->isGroup) out << " (" << Tr("group") << ")";
    out << "\n";
    out << Tr("Message") << ": " << MessageKindWords(message);
    const UltraIMAttachment& a = message.attachment;
    if (message.type != UltraIMMessageType::Text) {
        std::string name = a.fileName;
        if (name.empty() && !a.localPath.empty()) name = PathToUtf8(PathFromUtf8(a.localPath).filename());
        if (!name.empty()) out << ", " << name;
        if (a.fileSizeBytes > 0) out << ", " << FormatSize(a.fileSizeBytes);
        if (!a.mimeType.empty()) out << ", " << a.mimeType;
        if (a.width > 0 && a.height > 0) out << ", " << a.width << " x " << a.height;
    } else {
        out << ", " << TrF("{0} characters", std::to_string(message.text.size()));
    }
    out << "\n";
    if (!a.localPath.empty()) {
        std::error_code ec;
        const bool there = std::filesystem::is_regular_file(PathFromUtf8(a.localPath), ec);
        out << Tr("File") << ": " << a.localPath << " (" << (there ? Tr("still there") : Tr("no longer there")) << ")\n";
    }
    if (!message.replyTo.messageId.empty()) out << Tr("In reply to") << ": " << message.replyTo.messageId << "\n";
    const int64_t when = message.timestampMs > 0 ? message.timestampMs : (failure ? failure->whenMs : 0);
    if (when > 0) out << Tr("Sent at") << ": " << FormatDate(when) << " " << FormatTime(when) << "\n";
    if (failure && failure->whenMs > 0)
        out << Tr("Failed at") << ": " << FormatDate(failure->whenMs) << " " << FormatTime(failure->whenMs) << "\n";
    out << Tr("Reason") << ": ";
    if (failure && !failure->reason.empty()) out << failure->reason;
    else if (failure) out << Tr("the network gave none");
    else out << Tr("not known - it failed before ChatCube was started this time");
    out << "\n";
    out << Tr("Message id") << ": " << message.clientMessageId;
    if (message.messageId != message.clientMessageId && !message.messageId.empty()) out << " / " << message.messageId;
    out << "\n";
    return out.str();
}

void ChatCubeWindow::ShowSendFailureSoon(const UltraIMMessage& message) {
    CancelSendFailureSoon();
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) {
        const UltraIMMessage failed = message;   // the rows may change under the report
        ShowSendFailure(failed);
        return;
    }
    failureId_ = message.clientMessageId;
    failureTimer_ = app->StartTimer(kDoubleClickWaitMs, false, [this](TimerId) {
        failureTimer_ = 0;
        const std::string id = failureId_;
        failureId_.clear();
        if (const UltraIMMessage* found = messages_->FindMessage(id)) {
            const UltraIMMessage failed = *found;   // the rows may change under the report
            ShowSendFailure(failed);
        }
    });
}

void ChatCubeWindow::CancelSendFailureSoon() {
    if (failureTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(failureTimer_);
        failureTimer_ = 0;
    }
    failureId_.clear();
}

void ChatCubeWindow::ShowSendFailure(const UltraIMMessage& message) {
    if (!window_) return;
    // What the emulator test (scripts/android-emulator-chatcube.sh) looks
    // for: a double tap on such a message must show no report.
    debugOutput << "ChatCube: send failure report shown" << std::endl;
    const std::string reason = SendFailureReason(message.clientMessageId);
    const std::string report = SendFailureReport(message);
    // The reason as code: its underscores (PHOTO_INVALID_DIMENSIONS) are not
    // read as Markdown emphasis.
    std::string quoted = reason;
    quoted.erase(std::remove(quoted.begin(), quoted.end(), '`'), quoted.end());
    std::string text = reason.empty() ? Tr("The network did not say why.")
                                      : TrF("The network answered: {0}", "`" + quoted + "`");
    const std::string hint = SendFailureHint(reason);
    if (!hint.empty()) text += "\n\n" + hint;

    DialogConfig config;
    config.title = "ChatCube";
    config.heading = Tr("This message was not sent");
    config.message = text;
    // The report as it is copied, in a code block: the network's codes keep
    // their underscores, unread as Markdown.
    config.details = "```\n" + report + "```";
    config.dialogType = DialogType::Warning;
    config.buttons = DialogButtons::NoButtons;
    config.width = 600;
    config.height = 420;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    dialog->AddCustomButton(Tr("Copy report"), DialogResult::Yes);
    dialog->AddCustomButton(Tr("Close"), DialogResult::Close, DialogButtonRole::Default);
    dialog->SetFollowTheme(true);
    std::weak_ptr<bool> alive = alive_;
    UltraCanvasDialogManager::ShowDialog(dialog, [this, report, alive](DialogResult result) {
        if (auto a = alive.lock(); !a || !*a) return;
        if (result == DialogResult::Yes && SetClipboardText(report)) SetStatus(Tr("The report is on the clipboard."));
    }, window_.get());
}

void ChatCubeWindow::OpenAttachment(const UltraIMMessage& m) {
    if (m.type == UltraIMMessageType::Text || m.type == UltraIMMessageType::SystemEvent) return;
    if (m.attachment.isDownloaded && !m.attachment.localPath.empty()) {
        ShowAttachment(m.attachment.localPath);
        return;
    }
    // A picture comes by itself as a rule; its box says so meanwhile. One of
    // an earlier message, copied from another of the owner's devices, is
    // fetched from there like a file - when it is asked for.
    if (m.type == UltraIMMessageType::Sticker) return;
    if (m.type == UltraIMMessageType::Image && activeProvider_ != providerId_) return;
    if (m.deliveryStatus == UltraIMDeliveryStatus::Sending || m.deliveryStatus == UltraIMDeliveryStatus::Failed) return;
    const std::string name = m.attachment.fileName.empty()
                                 ? (m.type == UltraIMMessageType::Video ? Tr("the video") : Tr("the file"))
                                 : m.attachment.fileName;
    SetStatus(TrF("Fetching {0}\xE2\x80\xA6", name));
    const std::string provider = activeProvider_;
    UltraIM_DownloadAttachment(provider, m.conversationId, m.messageId,
                               [this, name, provider, bytes = m.attachment.fileSizeBytes](
                                   const UltraIMResult& r, const UltraIMAttachment& a) {
        if (!r) {
            SetStatus(FetchFailure(provider, name, bytes, r));
            return;
        }
        SetStatus("");
        ShowAttachment(a.localPath);
    });
}

std::string ChatCubeWindow::FetchFailure(const std::string& provider, const std::string& name, int64_t bytes,
                                         const UltraIMResult& r) const {
    // A large file comes from an online storage, not from one of the owner's
    // devices: what the storage says is why it does not come - unless this
    // device was not told where it is.
    if (provider == providerId_ && bytes > kDirectFileBytes) {
        if (r.code == UltraIMResultCode::CapabilityMissing)
            return TrF("Could not fetch {0}: it is only on another of your devices. Open it there.", name);
        return TrF("Could not fetch {0}: {1}", name, r.message);
    }
    if (provider == providerId_ && r.code == UltraIMResultCode::NotConnected)
        return TrF("Could not fetch {0}: it is on another of your devices. Open ChatCube there.", name);
    if (provider == providerId_ && r.code == UltraIMResultCode::NotFound)
        return TrF("Could not fetch {0}: none of your devices that are running ChatCube has it.", name);
    return TrF("Could not fetch {0}: {1}", name, r.message);
}

std::string ChatCubeWindow::PictureFile(const UltraIMMessage& m) const {
    if (m.type != UltraIMMessageType::Image || !m.attachment.isDownloaded) return std::string();
    return m.attachment.localPath;
}

void ChatCubeWindow::CopyPicture(const UltraIMMessage& m) {
    const std::string path = PictureFile(m);
    if (path.empty()) return;
    const std::string temp = PathToUtf8(UltraCanvasDataFolder("ChatCube") / "cache" / "copied" / "picture.png");
    const std::string id = m.clientMessageId;
    previewQueue_->Post([this, path, temp, id]() {
        std::vector<uint8_t> png = PictureAsPng(path, temp);
        OnUI([this, png = std::move(png), id]() {
            UltraCanvasClipboard* clipboard = GetClipboard();
            if (png.empty() || !clipboard || !clipboard->SetImage(png, "image/png")) {
                SetStatus(Tr("The picture could not be put on the clipboard."));
                return;
            }
            SetStatus(Tr("The picture is on the clipboard."));
            const int row = messages_->RowOfMessage(id);
            if (row >= 0) messageList_->FlashAction(row, MessageAction::Copy);
        });
    });
}

// UltraPaint edits a copy: the chat's picture stays as it came, and what is
// drawn is saved from UltraPaint, where the person wants it.
void ChatCubeWindow::EditPicture(const UltraIMMessage& m) {
    namespace fs = std::filesystem;
    const std::string path = PictureFile(m);
    if (path.empty()) return;
    std::error_code ec;
    const fs::path source = PathFromUtf8(path);
    const fs::path folder = UltraCanvasDataFolder("ChatCube") / "edited-pictures";
    fs::create_directories(folder, ec);
    const fs::path named = m.attachment.fileName.empty() ? source.filename() : PathFromUtf8(m.attachment.fileName).filename();
    fs::path target = folder / named;
    // A name taken already (an earlier picture, or this one edited before): "photo (2).jpg".
    for (int n = 2; fs::exists(target, ec) && n < 1000; ++n)
        target = folder / PathFromUtf8(PathToUtf8(named.stem()) + " (" + std::to_string(n) + ")" + PathToUtf8(named.extension()));
    ec.clear();
    fs::copy_file(source, target, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        SetStatus(TrF("The picture could not be copied for UltraPaint: {0}", ec.message()));
        return;
    }
    std::string error;
    if (!UltraCanvasDesktopShell::LaunchProgram("UltraPaint", {PathToUtf8(target)}, &error)) {
        SetStatus(TrF("UltraPaint could not be started: {0}", error));
        return;
    }
    SetStatus(Tr("Opened in UltraPaint - a copy, so the picture in the chat stays as it is. Saved there, it is "
                 "offered here for sending."));
    WatchPaintEdit(PathToUtf8(target), activeProvider_, m.conversationId.empty() ? activeConversation_
                                                                                  : m.conversationId);
}

namespace {

constexpr unsigned kPaintPollMs = 2000;
constexpr int64_t  kPaintWatchHours = 8;

// The file's time and size; false when it is not there (being replaced)
bool FileState(const std::string& path, int64_t& time, int64_t& size) {
    std::error_code ec;
    const std::filesystem::path p = PathFromUtf8(path);
    const auto written = std::filesystem::last_write_time(p, ec);
    if (ec) return false;
    const auto bytes = std::filesystem::file_size(p, ec);
    if (ec) return false;
    time = static_cast<int64_t>(written.time_since_epoch().count());
    size = static_cast<int64_t>(bytes);
    return true;
}

} // namespace

void ChatCubeWindow::WatchPaintEdit(const std::string& path, const std::string& providerId,
                                    const std::string& conversationId) {
    PaintEdit edit;
    edit.path = path;
    edit.providerId = providerId;
    edit.conversationId = conversationId;
    edit.sinceMs = NowMs();
    if (!FileState(path, edit.written, edit.seenSize)) return;
    edit.seenTime = edit.written;
    paintEdits_.push_back(std::move(edit));
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app && !paintTimer_) paintTimer_ = app->StartTimer(kPaintPollMs, true, [this](TimerId) { PollPaintEdits(); });
}

void ChatCubeWindow::PollPaintEdits() {
    const int64_t now = NowMs();
    for (auto it = paintEdits_.begin(); it != paintEdits_.end();) {
        if (now - it->sinceMs > kPaintWatchHours * 3600 * 1000) {
            it = paintEdits_.erase(it);
            continue;
        }
        int64_t time = 0, size = 0;
        if (FileState(it->path, time, size) && time != it->written && size > 0) {
            // Offered once the same at two looks in a row: not half written.
            if (time == it->seenTime && size == it->seenSize) {
                it->written = time;
                if (it->conversationId == activeConversation_ && it->providerId == activeProvider_) {
                    it->ready = false;
                    OfferPaintEdit(*it);
                } else {
                    it->ready = true;
                    const UltraIMConversation* c = conversations_->Find(it->conversationId);
                    SetStatus(c ? TrF("The picture saved in UltraPaint waits in {0}, to be sent.", c->title)
                                : Tr("The picture saved in UltraPaint waits in its chat, to be sent."));
                }
            }
            it->seenTime = time;
            it->seenSize = size;
        }
        ++it;
    }
    if (paintEdits_.empty() && paintTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(paintTimer_);
        paintTimer_ = 0;
    }
}

void ChatCubeWindow::OfferPaintEdit(const PaintEdit& edit) {
    // Saved again: the strip's tile goes, the picture as it is now comes.
    auto old = std::find_if(staged_.begin(), staged_.end(),
                            [&](const StagedAttachment& item) { return item.path == edit.path; });
    if (old != staged_.end()) {
        attachmentStrip_->RemoveChild(old->tile);
        staged_.erase(old);
    }
    StageAttachment(edit.path, false);
    SetStatus(Tr("The picture saved in UltraPaint waits over the message field: Send shares it, its x leaves it "
                 "out."));
}

// ============================================================================
// REPLY AND EDIT
// ============================================================================

namespace {

bool Settled(const UltraIMMessage& m) {
    return m.deliveryStatus != UltraIMDeliveryStatus::Sending && m.deliveryStatus != UltraIMDeliveryStatus::Failed;
}

} // namespace

bool ChatCubeWindow::CanReply(const UltraIMMessage& message) const {
    if (message.type == UltraIMMessageType::SystemEvent || message.messageId.empty() || !Settled(message)) return false;
    UltraIMProviderInfo info;
    return UltraIM_GetProviderInfo(activeProvider_, info) &&
           UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::ReplyToMessage);
}

bool ChatCubeWindow::CanEdit(const UltraIMMessage& message) const {
    // Ours, sent or still on its way (UltraIM keeps the new words for it);
    // what else can be changed than a text is the network's to say.
    return UltraIM_CanEditMessage(activeProvider_, message);
}

bool ChatCubeWindow::CanReact(const UltraIMMessage& message) const {
    if (message.type == UltraIMMessageType::SystemEvent || message.messageId.empty() || !Settled(message)) return false;
    // Asked with every move of the pointer: what a network can do stays.
    auto known = reacts_.find(activeProvider_);
    if (known == reacts_.end()) {
        UltraIMProviderInfo info;
        if (!UltraIM_GetProviderInfo(activeProvider_, info)) return false;
        known = reacts_.emplace(activeProvider_, UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::Reactions))
                    .first;
    }
    return known->second;
}

void ChatCubeWindow::ToggleReaction(const UltraIMMessage& message, const std::string& emoji) {
    // Telegram's star costs money (Telegram Stars) and is never taken back:
    // not something a click here gives.
    if (activeProvider_ == telegramProviderId_ && emoji == "\xE2\xAD\x90") {
        SetStatus(Tr("This reaction is paid with Telegram Stars. Give it in the Telegram app."));
        return;
    }
    SetStatus("");       // what it said of the reaction before
    const bool given =
        std::find(message.ownReactions.begin(), message.ownReactions.end(), emoji) != message.ownReactions.end();
    UltraIM_SetReaction(activeProvider_, message.conversationId, message.messageId, emoji, !given,
                        [this](const UltraIMResult& r) {
        if (!r) SetStatus(TrF("Could not react to the message: {0}", r.message));
    });
}

void ChatCubeWindow::OpenReactionPicker(const UltraIMMessage& message, const Point2Di& at) {
    const int serial = ++reactSerial_;
    UltraIM_FetchReactionChoices(activeProvider_, message.conversationId, message.messageId,
                                 [this, message, at, serial](const UltraIMResult& r, const std::vector<std::string>& emoji) {
        if (serial != reactSerial_ || message.conversationId != activeConversation_ || !window_) return;
        if (!r) {
            SetStatus(TrF("Could not react to the message: {0}", r.message));
            return;
        }
        if (emoji.empty()) {
            SetStatus(Tr("This chat takes no reactions."));
            return;
        }
        // Ours as they are when one is picked.
        const auto now = [this, message]() {
            const UltraIMMessage* shown = messages_->FindMessage(message.clientMessageId);
            return shown ? *shown : message;
        };
        emojiPicker_.OpenReactions(*window_, Rect2Di(at.x, at.y, 1, 1), emoji, now().ownReactions,
                                   [this, now](const std::string& chosen) { ToggleReaction(now(), chosen); });
    });
}

void ChatCubeWindow::StartReply(const UltraIMMessage& message) {
    // An edit under way is given up: the words it took the field from come back.
    if (!editing_.clientMessageId.empty()) {
        editing_ = UltraIMMessage();
        SetComposerText(textBeforeEdit_);
        textBeforeEdit_.clear();
    }
    replyTo_ = message;
    UpdateComposerBar();
    input_->SetFocus(true);
}

void ChatCubeWindow::StartEdit(const UltraIMMessage& message) {
    if (voiceRecorder_) return;
    replyTo_ = UltraIMMessage();
    // What was being written waits for the edit to end (ClearComposerMode).
    if (editing_.clientMessageId.empty()) textBeforeEdit_ = input_->GetText();
    editing_ = message;
    SetComposerText(message.text);
    input_->MoveCursorToEnd();          // typing goes on where the words end
    UpdateComposerBar();
    input_->SetFocus(true);
}

bool ChatCubeWindow::EditLastMessage() {
    if (activeConversation_.empty() || voiceRecorder_ || choosing_ != Choosing::Off || !input_->GetText().empty() ||
        !staged_.empty() || !replyTo_.messageId.empty() || !editing_.clientMessageId.empty())
        return false;
    // Among a search's matches the last one is not the last one written.
    if (!searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) return false;
    const UltraIMMessage* last = messages_->LastOwnMessage([this](const UltraIMMessage& m) { return CanEdit(m); });
    if (!last) return false;
    const UltraIMMessage message = *last;
    messageList_->ShowRow(messages_->RowOfId(message.clientMessageId));
    StartEdit(message);
    return true;
}

void ChatCubeWindow::SaveEdit(const std::string& text) {
    // As it is now: while the words were being changed it may have been sent,
    // and has the network's id and its ticks since.
    const UltraIMMessage* shown = messages_->FindMessage(editing_.clientMessageId);
    UltraIMMessage message = shown ? *shown : editing_;
    if (text == editing_.text || text == message.text) {
        ClearComposerMode();
        return;
    }
    // (A picture can do without a caption.)
    if (text.empty() && message.type == UltraIMMessageType::Text) {
        SetStatus(Tr("A message cannot be empty - delete it instead."));
        return;
    }
    const UltraIMResult r = UltraIM_EditMessage(activeProvider_, message.conversationId, message.messageId, text);
    if (!r) {
        SetStatus(TrF("Could not change the message: {0}", r.message));
        return;
    }
    // At once here; the provider's MessageUpdate follows. (One not sent yet
    // is not marked: nobody has seen it with other words.)
    message.text = text;
    if (Settled(message)) message.isEdited = true;
    if (message.conversationId == activeConversation_) messages_->Upsert(message);
    ClearComposerMode();
}

void ChatCubeWindow::ClearComposerMode() {
    const bool wasEditing = !editing_.clientMessageId.empty();
    replyTo_ = UltraIMMessage();
    editing_ = UltraIMMessage();
    // The edit over: the words it took the field from, back.
    if (wasEditing && input_) {
        SetComposerText(textBeforeEdit_);
        input_->MoveCursorToEnd();
    }
    textBeforeEdit_.clear();
    UpdateComposerBar();
}

void ChatCubeWindow::SetComposerText(const std::string& text) {
    if (!input_) return;
    settingComposerText_ = true;
    input_->SetText(text);
    settingComposerText_ = false;
}

void ChatCubeWindow::StashDraft() {
    if (activeConversation_.empty() || !input_) return;
    Draft draft;
    draft.text = editing_.clientMessageId.empty() ? input_->GetText() : textBeforeEdit_;
    draft.replyTo = replyTo_;
    draft.staged.swap(staged_);
    for (const StagedAttachment& item : draft.staged) {
        if (item.tile) attachmentStrip_->RemoveChild(item.tile);
    }
    // They were typing there: no longer.
    if (lastTypingSentMs_ != 0) {
        UltraIM_SetTyping(activeProvider_, activeConversation_, false);
        lastTypingSentMs_ = 0;
    }
    // Kept when there are words or files; its row says so.
    const std::string line = DraftLine(draft.text, draft.staged.size());
    conversations_->SetDraft(activeConversation_, line);
    if (line.empty()) drafts_.erase(activeConversation_);
    else drafts_[activeConversation_] = std::move(draft);
    ScheduleKeptSave();
    // The composer empty for the next chat.
    replyTo_ = UltraIMMessage();
    editing_ = UltraIMMessage();
    textBeforeEdit_.clear();
    SetComposerText("");
    UpdateComposerBar();
    UpdateAttachmentStrip();
}

void ChatCubeWindow::RestoreDraft(const std::string& conversationId) {
    auto it = drafts_.find(conversationId);
    if (it == drafts_.end() || !input_) return;
    Draft draft = std::move(it->second);
    drafts_.erase(it);
    conversations_->SetDraft(conversationId, "");
    replyTo_ = draft.replyTo;
    for (StagedAttachment& item : draft.staged) {
        // Read from disk: its tile is made now.
        if (!item.tile) {
            StageAttachment(item.path, item.ownFile);
            continue;
        }
        attachmentStrip_->AddChild(item.tile);
        staged_.push_back(std::move(item));
    }
    SetComposerText(draft.text);
    input_->MoveCursorToEnd();
    UpdateComposerBar();
    UpdateAttachmentStrip();
    ScheduleKeptSave();
}

std::string ChatCubeWindow::DraftLine(const std::string& text, size_t files) const {
    std::string line = Trim(text);
    if (line.empty() && files > 0) line = TrN("{n} file", "{n} files", static_cast<int>(files));
    return line;
}

void ChatCubeWindow::DropDraft(const std::string& conversationId) {
    auto it = drafts_.find(conversationId);
    if (it != drafts_.end()) {
        // Files made for it (a screenshot, a recording) are not needed any more.
        for (const StagedAttachment& item : it->second.staged) {
            if (!item.ownFile) continue;
            std::error_code ec;
            std::filesystem::remove(PathFromUtf8(item.path), ec);
        }
        drafts_.erase(it);
        ScheduleKeptSave();
    }
    conversations_->SetDraft(conversationId, "");
}

void ChatCubeWindow::UpdateNetworkMarks() {
    if (!conversations_) return;
    std::map<std::string, ConversationListModel::NetworkMark> marks;
    for (const auto& [id, name] : Networks()) {
        ConversationListModel::NetworkMark mark;
        mark.name = name;
        if (id == providerId_) {
            mark.icon = NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png");
            mark.mask = false;
        } else if (id == telegramProviderId_) {
            // Telegram's own logo, in its colours (a 256-pixel picture, sharp
            // on a high-density screen too); its outline stays for the menus.
            mark.icon = NormalizePath(GetResourcesDir() + "media/icons/chatcube/telegram-logo.png");
            mark.mask = false;
        } else {
            mark.icon = IconPath(id);
        }
        marks[id] = std::move(mark);
    }
    conversations_->SetNetworkMarks(std::move(marks));
}

void ChatCubeWindow::UpdateComposerBar() {
    if (!composerBar_) return;
    const bool editing = !editing_.clientMessageId.empty();
    const bool replying = !replyTo_.messageId.empty();
    if (editing) {
        composerBarTitle_->SetText(Tr("Edit message"));
        composerBarText_->SetText(OneLine(MessageGist(editing_), 90));
    } else if (replying) {
        const std::string who = replyTo_.isOwn ? Tr("yourself")
                                : !replyTo_.senderName.empty() ? replyTo_.senderName
                                : (conversations_->Find(activeConversation_) ? conversations_->Find(activeConversation_)->title
                                                                             : std::string());
        composerBarTitle_->SetText(TrF("Reply to {0}", who));
        composerBarText_->SetText(OneLine(MessageGist(replyTo_), 90));
    }
    // The picture replied to, or whose caption is changed, beside its words.
    const std::string picture = editing ? MessagePicture(editing_) : replying ? MessagePicture(replyTo_) : std::string();
    composerBarPicture_->SetVisible(!picture.empty() && composerBarPicture_->LoadFromFile(picture));
    composerBar_->SetVisible(editing || replying);
    const std::string key = settings_.ctrlEnterSends ? Tr("Ctrl+Enter") : Tr("Enter");
    if (editing) send_->SetTooltip(TrF("Save the change ({0})", key));
    else UpdateAttachmentStrip();
    if (window_) window_->RequestRedraw();
}

// ============================================================================
// SEARCH
// ============================================================================

void ChatCubeWindow::ScheduleSearch() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    if (searchTimer_) app->StopTimer(searchTimer_);
    // A moment after the last key, not at every key.
    searchTimer_ = app->StartTimer(350, false, [this](TimerId) {
        searchTimer_ = 0;
        RunSearch();
    });
}

void ChatCubeWindow::RunSearch() {
    if (searchTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(searchTimer_);
        searchTimer_ = 0;
    }
    if (activeConversation_.empty()) return;
    const std::string text = Trim(searchInput_->GetText());
    if (text == searchText_ && searchKind_ == shownKind_) return;
    searchText_ = text;
    shownKind_ = searchKind_;
    if (text.empty() && searchKind_ == UltraIMSearchKind::AnyKind) {
        searchInfo_->SetText("");
        LoadMessages();
        return;
    }
    searchInfo_->SetText(Tr("Searching\xE2\x80\xA6"));
    const int serial = ++searchSerial_;
    const std::string conversationId = activeConversation_;
    const std::string provider = activeProvider_;
    UltraIMMessageSearch search;
    search.conversationId = conversationId;
    search.text = text;
    search.kind = searchKind_;
    search.limit = 200;
    // The matches, oldest first like the chat.
    auto show = [this, serial, conversationId](std::vector<UltraIMMessage> found, bool more) {
        if (serial != searchSerial_ || conversationId != activeConversation_) return;
        std::stable_sort(found.begin(), found.end(), [](const UltraIMMessage& a, const UltraIMMessage& b) {
            return a.timestampMs < b.timestampMs;
        });
        messages_->SetMessages(found);
        ScrollToEnd();
        for (const UltraIMMessage& m : found) EnsureVideoPreview(m);
        const long long n = static_cast<long long>(found.size());
        searchInfo_->SetText(n == 0 ? Tr("Nothing found")
                             : more ? TrN("the newest {n} found", "the newest {n} found", n)
                                    : TrN("{n} found", "{n} found", n));
        if (window_) window_->RequestRedraw();
    };
    UltraIMProviderInfo info;
    if (UltraIM_GetProviderInfo(provider, info) &&
        UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::SearchMessages)) {
        UltraIM_SearchMessages(provider, search, [this, show, serial](const UltraIMResult& r, const UltraIMSearchPage& page) {
            if (!r && serial == searchSerial_) SetStatus(TrF("Could not search: {0}", r.message));
            show(page.messages, !page.nextCursor.empty());
        });
        return;
    }
    // A network that cannot search: its history as far as it gives it, filtered here.
    UltraIM_FetchMessages(provider, conversationId, "", 1000,
                          [show, search](const UltraIMResult&, const std::vector<UltraIMMessage>& list) {
        std::vector<UltraIMMessage> found;
        for (const UltraIMMessage& m : list) {
            if (UltraIM_MessageMatchesSearch(m, search)) found.push_back(m);
        }
        show(found, false);
    });
}

void ChatCubeWindow::ClearSearch(bool reload) {
    if (searchTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(searchTimer_);
        searchTimer_ = 0;
    }
    const bool searched = !searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind;
    searchText_.clear();
    searchKind_ = shownKind_ = UltraIMSearchKind::AnyKind;
    settingSearch_ = true;
    if (filterControl_) filterControl_->SetSelectedIndex(0);    // All
    if (searchInput_) searchInput_->SetText("");
    settingSearch_ = false;
    if (searchInfo_) searchInfo_->SetText("");
    if (reload && searched) LoadMessages();
}

// ============================================================================
// RECORDINGS
// ============================================================================

namespace {

// The format a voice message is written in: the smallest this build can
// write (FileLoader's inventory says which), else WAV.
std::pair<AudioFormat, std::string> VoiceFormat() {
    const auto formats = UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Audio);
    for (const char* wanted : {"opus", "ogg", "m4a", "mp3"}) {
        for (const auto& f : formats) {
            if (!f.canSave) continue;
            const bool named = f.extension == wanted ||
                               std::find(f.aliases.begin(), f.aliases.end(), wanted) != f.aliases.end();
            const AudioFormat format = AudioFormatFromExtension(wanted);
            if (named && format != AudioFormat::Unknown) return {format, wanted};
        }
    }
    return {AudioFormat::WAV, "wav"};
}

} // namespace

std::string ChatCubeWindow::RecordingPath(const std::string& prefix, const std::string& extension) const {
    std::error_code ec;
    const std::filesystem::path folder = UltraCanvasDataFolder("ChatCube") / "cache" / "recorded";
    std::filesystem::create_directories(folder, ec);
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32) || defined(_WIN64)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
    std::string name = prefix + "-" + stamp;
    for (int n = 1; std::filesystem::exists(folder / PathFromUtf8(name + "." + extension), ec); ++n)
        name = prefix + "-" + stamp + "-" + std::to_string(n);
    return PathToUtf8(folder / PathFromUtf8(name + "." + extension));
}

void ChatCubeWindow::StartVoiceRecording() {
    if (voiceRecorder_ || activeConversation_.empty() || !MayChat(activeProvider_)) return;
    if (!AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures or files yet."));
        return;
    }
    if (!HaveMediaPermission(false, [this]() { StartVoiceRecording(); })) return;
    if (!editing_.clientMessageId.empty()) ClearComposerMode();
    StopVoicePlayback();
    CloseVideoRecorder(false);
    AudioCaptureConfig config;
    config.sampleRate = 48000;
    config.channels = 1;
    config.maxDurationMs = 15 * 60 * 1000;
    auto recorder = std::make_shared<UltraCanvasAudioRecorder>(config);
    // From the audio thread: onto the UI's.
    recorder->onMaxDurationReached = [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this]() { FinishVoiceRecording(true); });
    };
    recorder->onError = [this](const std::string& message) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this, message]() { SetStatus(TrF("Microphone: {0}", message)); });
    };
    if (!recorder->Open() || !recorder->Start()) {
        const std::string why = recorder->GetLastError();
        recorder->Close();
        SetStatus(why.empty() ? Tr("The microphone could not be opened.")
                              : TrF("The microphone could not be opened: {0}", why));
        return;
    }
    voiceRecorder_ = recorder;
    composerRow_->SetVisible(false);
    recordBar_->SetVisible(true);
    UpdateRecordBar();
    if (auto* app = UltraCanvasApplicationBase::GetCurrent())
        recordTimer_ = app->StartTimer(250, true, [this](TimerId) { UpdateRecordBar(); });
}

void ChatCubeWindow::UpdateRecordBar() {
    if (!voiceRecorder_) return;
    recordText_->SetText("\xE2\x97\x8F  " + TrF("Recording {0}", FormatDuration(voiceRecorder_->GetElapsed())));
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::FinishVoiceRecording(bool send) {
    if (!voiceRecorder_) return;
    std::shared_ptr<UltraCanvasAudioRecorder> recorder = voiceRecorder_;
    voiceRecorder_.reset();
    if (recordTimer_) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(recordTimer_);
        recordTimer_ = 0;
    }
    const double seconds = recorder->GetElapsed();
    recorder->Stop();
    recordBar_->SetVisible(false);
    composerRow_->SetVisible(true);
    if (send && seconds < 0.5) {
        SetStatus(Tr("Too short to send - record a little longer."));
    } else if (send) {
        auto [format, extension] = VoiceFormat();
        std::string path = RecordingPath("Voice", extension);
        bool saved = recorder->SaveToFile(path, format);
        if (!saved && format != AudioFormat::WAV) {
            path = RecordingPath("Voice", "wav");
            saved = recorder->SaveToFile(path, AudioFormat::WAV);
        }
        if (!saved) {
            SetStatus(TrF("The recording could not be saved: {0}", recorder->GetLastError()));
        } else {
            if (!searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) ClearSearch(true);
            SendAttachment(path, std::string(), replyTo_.messageId, seconds, true);
            ClearComposerMode();
        }
    }
    recorder->Discard();
    recorder->Close();
    if (input_) input_->SetFocus(true);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::OpenVideoRecorder() {
    if (activeConversation_.empty() || videoNotePanel_->IsVisible() || !MayChat(activeProvider_)) return;
    if (!AttachmentsPossible()) {
        SetStatus(Tr("This network does not take pictures or files yet."));
        return;
    }
    if (!HaveMediaPermission(true, [this]() { OpenVideoRecorder(); })) return;
    FinishVoiceRecording(false);
    StopVoicePlayback();
    // The camera opens as a preview; the red button records into ChatCube's
    // cache, and again stops.
    VideoCaptureConfig config = videoRecorder_->GetConfig();
    config.width = 640;
    config.height = 480;
    config.captureAudio = true;
    config.maxDurationMs = 5 * 60 * 1000;
    config.outputPath.clear();
    videoRecorder_->SetConfig(config);
    videoNotePath_.clear();
    videoNoteReady_ = false;
    videoNoteStartedMs_ = 0;
    videoNoteSeconds_ = 0;
    videoNoteSend_->SetDisabled(true);
    videoNoteText_->SetText(Tr("Press the red button to record, and again to stop."));
    videoNotePanel_->SetVisible(true);
    if (!videoRecorder_->OpenCamera(true)) {
        auto engine = videoRecorder_->GetRecorder();
        const std::string why = engine ? engine->GetLastError() : std::string();
        videoNoteText_->SetText(why.empty() ? Tr("The camera could not be opened.")
                                            : TrF("The camera could not be opened: {0}", why));
    }
    videoRecorder_->SetOutputPath(RecordingPath("Video", "mp4"));
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::CloseVideoRecorder(bool keepFile) {
    if (!videoNotePanel_ || !videoNotePanel_->IsVisible()) return;
    auto engine = videoRecorder_->GetRecorder();
    if (engine && (engine->GetState() == VideoRecordingState::Recording ||
                   engine->GetState() == VideoRecordingState::Paused))
        videoRecorder_->StopRecording();
    videoRecorder_->CloseCamera();
    videoNotePanel_->SetVisible(false);
    // A recording not sent is not kept.
    std::error_code ec;
    if (!keepFile) {
        const std::string path = engine ? engine->GetConfig().outputPath : std::string();
        if (!path.empty()) std::filesystem::remove(PathFromUtf8(path), ec);
    }
    videoNoteReady_ = false;
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::SendVideoMessage() {
    if (!videoNoteReady_ || videoNotePath_.empty() || activeConversation_.empty()) return;
    const std::string path = videoNotePath_;
    const double seconds = videoNoteSeconds_;
    CloseVideoRecorder(true);
    if (!searchText_.empty() || shownKind_ != UltraIMSearchKind::AnyKind) ClearSearch(true);
    SendAttachment(path, Trim(input_->GetText()), replyTo_.messageId, seconds, false);
    input_->SetText("");
    ClearComposerMode();
}

void ChatCubeWindow::ToggleVoicePlayback(int row) {
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size())) return;
    const UltraIMMessage m = rows[static_cast<size_t>(row)].message;
    if (playingVoice_ == m.clientMessageId) {
        PauseVoicePlayback();
        return;
    }
    // The one paused: on from where it stopped.
    if (pausedVoice_ == m.clientMessageId && voicePlayer_ && voicePlayer_->Play()) {
        playingVoice_ = pausedVoice_;
        pausedVoice_.clear();
        bubbles_->SetPlaying(playingVoice_);
        if (messageList_) messageList_->RequestRedraw();
        return;
    }
    StopVoicePlayback();
    if (m.attachment.isDownloaded && !m.attachment.localPath.empty()) {
        PlayVoice(m.clientMessageId, m.attachment.localPath);
        return;
    }
    if (!Settled(m)) return;
    SetStatus(Tr("Fetching the voice message\xE2\x80\xA6"));
    const std::string id = m.clientMessageId;
    const std::string provider = activeProvider_;
    const std::string name = m.attachment.fileName.empty() ? Tr("the file") : m.attachment.fileName;
    UltraIM_DownloadAttachment(provider, m.conversationId, m.messageId,
                               [this, id, provider, name](const UltraIMResult& r, const UltraIMAttachment& a) {
        if (!r) {
            // (On another of the owner's devices, or on none: said in full.)
            const bool elsewhere = provider == providerId_ && (r.code == UltraIMResultCode::NotConnected ||
                                                               r.code == UltraIMResultCode::NotFound);
            SetStatus(elsewhere ? FetchFailure(provider, name, 0, r)
                                : TrF("Could not fetch the voice message: {0}", r.message));
            return;
        }
        SetStatus("");
        PlayVoice(id, a.localPath);
    });
}

void ChatCubeWindow::PlayVoice(const std::string& clientId, const std::string& path) {
    auto player = std::make_shared<UltraCanvasAudioPlayer>();
    if (path.empty() || !player->LoadFromFile(path) || !player->Play()) {
        // Not a sound this build plays itself: the media viewer may.
        ShowAttachment(path);
        return;
    }
    player->onEnded = [this, clientId]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([this, clientId]() {
                if (playingVoice_ == clientId) StopVoicePlayback();
            });
    };
    voicePlayer_ = player;
    playingVoice_ = clientId;
    bubbles_->SetPlaying(clientId);
    if (messageList_) messageList_->RequestRedraw();
}

void ChatCubeWindow::StopVoicePlayback() {
    if (voicePlayer_) {
        voicePlayer_->onEnded = nullptr;
        voicePlayer_->Stop();
        voicePlayer_.reset();
    }
    playingVoice_.clear();
    pausedVoice_.clear();
    if (bubbles_) bubbles_->SetPlaying("");
    if (messageList_) messageList_->RequestRedraw();
}

void ChatCubeWindow::PauseVoicePlayback() {
    if (!voicePlayer_ || playingVoice_.empty() || !voicePlayer_->Pause()) {
        StopVoicePlayback();
        return;
    }
    pausedVoice_ = playingVoice_;
    playingVoice_.clear();
    if (bubbles_) bubbles_->SetPlaying("");
    if (messageList_) messageList_->RequestRedraw();
}

void ChatCubeWindow::SetSearchKind(UltraIMSearchKind kind) {
    searchKind_ = kind;
    RunSearch();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::PlayVideoInChat(const UltraIMMessage& m) {
    const std::string title = m.attachment.fileName.empty() ? Tr("Video") : m.attachment.fileName;
    if (m.attachment.isDownloaded && !m.attachment.localPath.empty()) {
        ShowVideoPlayer(m.attachment.localPath, title, m.clientMessageId);
        return;
    }
    if (!Settled(m)) return;
    SetStatus(TrF("Fetching {0}\xE2\x80\xA6", title));
    const std::string conversation = activeConversation_;
    const std::string clientId = m.clientMessageId;
    const std::string provider = activeProvider_;
    UltraIM_DownloadAttachment(provider, m.conversationId, m.messageId,
                               [this, title, conversation, clientId, provider, bytes = m.attachment.fileSizeBytes](
                                   const UltraIMResult& r, const UltraIMAttachment& a) {
        if (!r) {
            SetStatus(FetchFailure(provider, title, bytes, r));
            return;
        }
        SetStatus("");
        if (conversation == activeConversation_) ShowVideoPlayer(a.localPath, title, clientId);
    });
}

void ChatCubeWindow::ShowVideoPlayer(const std::string& path, const std::string& title, const std::string& clientId) {
    if (path.empty()) return;
    StopVoicePlayback();
    CloseVideoRecorder(false);
    if (!videoPlayer_->LoadFromFile(path)) {
        // Not a video this build plays itself: the media viewer may.
        ShowAttachment(path);
        return;
    }
    videoPlayerTitle_->SetText(title);
    if (messagesSplit_->PaneCount() < 2) {
        auto pane = messagesSplit_->AddPane(settings_.videoShare);
        pane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        pane->AddChild(videoPlayerPanel_);
        messagesSplit_->SetPaneWeight(0, 100 - settings_.videoShare);
        messagesSplit_->SetPaneMinSize(0, kVideoChatMin);
        messagesSplit_->SetPaneMinSize(1, kVideoPaneMin);
        videoKeepId_ = clientId;
    }
    videoPlayerPanel_->SetVisible(true);
    videoPlayer_->Play();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::CloseVideoPlayer() {
    if (!videoPlayerPanel_ || !videoPlayerPanel_->IsVisible()) return;
    SetVideoFullScreen(false);
    videoPlayer_->Unload();          // lets go of the file
    videoPlayerPanel_->SetVisible(false);
    videoKeepId_.clear();
    if (messagesSplit_->PaneCount() > 1) {
        messagesSplit_->GetPane(1)->RemoveChild(videoPlayerPanel_);
        messagesSplit_->RemovePane(static_cast<size_t>(1));
        messagesSplit_->SetPaneMinSize(0, 0);
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::SetVideoFullScreen(bool on) {
    if (!window_ || !videoPlayer_ || on == (videoOverlay_ != nullptr)) return;
    if (on) {
        if (!videoPlayerPanel_->IsVisible()) return;
        videoOverlay_ = std::make_shared<UltraCanvasContainer>("cc-video-overlay");
        videoOverlay_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
        if (!videoOverlay_->layoutItem.position) videoOverlay_->layoutItem.position = CSSLayout::Position();
        videoOverlay_->layoutItem.position->left = CSSLayout::Dimension::Px(0);
        videoOverlay_->layoutItem.position->top = CSSLayout::Dimension::Px(0);
        videoOverlay_->layoutItem.position->right = CSSLayout::Dimension::Px(0);
        videoOverlay_->layoutItem.position->bottom = CSSLayout::Dimension::Px(0);
        videoOverlay_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        videoOverlay_->SetBackgroundColor(Colors::Black);
        videoPlayerPanel_->RemoveChild(videoPlayer_);
        videoOverlay_->AddChild(videoPlayer_);
        window_->AddChild(videoOverlay_);
        windowWasFull_ = window_->IsFullscreen();
        if (!windowWasFull_) window_->SetFullscreen(true);
        videoPlayer_->SetFullScreen(true);
        videoPlayer_->SetFocus(true);       // Escape, Space and the arrows are its
    } else {
        videoPlayer_->SetFullScreen(false);
        videoOverlay_->RemoveChild(videoPlayer_);
        videoPlayerPanel_->AddChild(videoPlayer_);
        window_->RemoveChild(videoOverlay_);
        videoOverlay_.reset();
        if (!windowWasFull_) window_->SetFullscreen(false);
        // Typing goes on; on a phone it would bring up the keyboard.
        if (!compact_ && !kMobileDevice) input_->SetFocus(true);
    }
    window_->InvalidateLayout();
    window_->RequestRedraw();
}

void ChatCubeWindow::EnsureVideoPreview(const UltraIMMessage& m) {
    if (m.type != UltraIMMessageType::Video) return;
    const UltraIMAttachment& a = m.attachment;
    // A preview the network gave that is a short clip itself (a Telegram
    // sender may give an MPEG-4 one): nothing draws it, a frame of it is
    // made the picture.
    const bool clipPreview = !a.thumbnailPath.empty() && IsVideoClip(a.thumbnailPath);
    if (!a.thumbnailPath.empty() && !clipPreview) return;
    // Made before (the chat loaded again, a search's results): at once.
    const auto apply = [this](const std::string& id, const UltraIMAttachment& found) {
        const UltraIMMessage* shown = messages_->FindMessage(id);
        // Not in the list, but answered by a reply there: for its quote.
        const UltraIMMessage* quoted = shown ? nullptr : messages_->QuotedById(id);
        if (!shown && !quoted) return;
        UltraIMMessage updated = shown ? *shown : *quoted;
        if (!found.thumbnailPath.empty()) updated.attachment.thumbnailPath = found.thumbnailPath;
        if (found.width > 0 && found.height > 0) {
            updated.attachment.width = found.width;
            updated.attachment.height = found.height;
        }
        if (found.durationSeconds > 0 && updated.attachment.durationSeconds <= 0)
            updated.attachment.durationSeconds = found.durationSeconds;
        if (!quoted) {
            messages_->Upsert(updated);
            return;
        }
        messages_->KeepQuoted(updated);
        if (messageList_) messageList_->RequestRedraw();
    };
    auto made = previewsMade_.find(m.clientMessageId);
    if (made != previewsMade_.end()) {
        apply(m.clientMessageId, made->second);
        return;
    }
    // The video's own file, else the clip that stands for it; neither here:
    // the video fetched for it, when the setting allows.
    const bool own = a.isDownloaded && !a.localPath.empty();
    if (!own && !clipPreview) {
        FetchVideoForPreview(m);
        return;
    }
    if (!previewAsked_.insert(m.clientMessageId).second) return;
    const std::string id = m.clientMessageId;
    const std::string path = own ? a.localPath : a.thumbnailPath;
    previewQueue_->Post([this, id, path, own, apply]() {
        UltraIMAttachment found;
        VideoFileInfo facts;
        // The size and length are the video's: a preview clip's are not.
        if (own && ReadVideoFileInfo(path, facts)) {
            found.durationSeconds = facts.duration;
            found.width = facts.displayWidth > 0 ? facts.displayWidth : facts.width;
            found.height = facts.displayHeight > 0 ? facts.displayHeight : facts.height;
        }
        int w = 0, h = 0;
        found.thumbnailPath = UltraIM_MakePreview(path, "video/mp4", 320, w, h);
        if (own && (found.width <= 0 || found.height <= 0)) {
            found.width = w;
            found.height = h;
        }
        if (found.thumbnailPath.empty() && found.width <= 0) return;
        OnUI([this, id, found, apply]() {
            previewsMade_[id] = found;
            apply(id, found);
        });
    });
}

void ChatCubeWindow::FetchVideoForPreview(const UltraIMMessage& m) {
    const long long limit = VideoPreviewLimit(settings_.videoPreviews);
    if (limit == 0) return;
    // Ours on its way, or one that did not go: its file is ours, not theirs to fetch.
    if (m.deliveryStatus == UltraIMDeliveryStatus::Sending || m.deliveryStatus == UltraIMDeliveryStatus::Failed) return;
    // A size the network does not say counts as large.
    if (limit > 0 && (m.attachment.fileSizeBytes <= 0 || m.attachment.fileSizeBytes > limit)) return;
    const std::string provider = m.providerId.empty() ? activeProvider_ : m.providerId;
    if (provider.empty() || m.messageId.empty()) return;
    if (!videoFetchAsked_.insert(provider + "/" + m.clientMessageId).second) return;
    videoFetchWaiting_.push_back({provider, m});
    NextVideoFetch();
}

void ChatCubeWindow::NextVideoFetch() {
    constexpr int kAtOnce = 2;
    while (videoFetchesRunning_ < kAtOnce && !videoFetchWaiting_.empty()) {
        // The latest asked first: a chat opens at its end, and the list
        // asks from the oldest down.
        VideoFetch next = std::move(videoFetchWaiting_.back());
        videoFetchWaiting_.pop_back();
        const std::string key = next.provider + "/" + next.message.clientMessageId;
        // A chat left meanwhile: its videos wait until it is open again.
        if (next.message.conversationId != activeConversation_ || next.provider != activeProvider_ ||
            settings_.videoPreviews == VideoPreviews::Off) {
            videoFetchAsked_.erase(key);
            continue;
        }
        ++videoFetchesRunning_;
        const UltraIMMessage m = next.message;
        std::weak_ptr<bool> alive = alive_;
        UltraIM_DownloadAttachment(next.provider, m.conversationId, m.messageId,
                                   [this, alive, m](const UltraIMResult& r, const UltraIMAttachment& fetched) {
            auto stillAlive = alive.lock();
            if (!stillAlive || !*stillAlive) return;
            --videoFetchesRunning_;
            // One that cannot be fetched is not asked for again (until ChatCube starts again).
            if (r && !fetched.localPath.empty()) {
                UltraIMMessage here = m;
                here.attachment.localPath = fetched.localPath;
                here.attachment.isDownloaded = true;
                // The row knows its file is here: a click plays it at once.
                if (const UltraIMMessage* shown = messages_->FindMessage(m.clientMessageId)) {
                    UltraIMMessage updated = *shown;
                    updated.attachment.localPath = fetched.localPath;
                    updated.attachment.isDownloaded = true;
                    messages_->Upsert(updated);
                }
                EnsureVideoPreview(here);
            }
            NextVideoFetch();
        });
    }
}

bool ChatCubeWindow::IsVideoClip(const std::string& path) {
    auto known = videoClipFiles_.find(path);
    if (known != videoClipFiles_.end()) return known->second;
    // Not here yet: asked again once it is.
    std::error_code ec;
    if (!std::filesystem::is_regular_file(PathFromUtf8(path), ec)) return false;
    const bool clip = IsVideoClipFile(path);
    videoClipFiles_[path] = clip;
    return clip;
}

void ChatCubeWindow::OnUI(std::function<void()> f) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || !f) return;
    app->PostToUIThread([alive = alive_, f = std::move(f)]() {
        if (*alive) f();
    });
}

ChatCubeWindow::SendQueue::SendQueue() : thread_([this]() { Run(); }) {}

ChatCubeWindow::SendQueue::~SendQueue() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void ChatCubeWindow::SendQueue::Post(std::function<void()> job) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        jobs_.push_back(std::move(job));
    }
    wake_.notify_one();
}

void ChatCubeWindow::SendQueue::Run() {
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this]() { return stop_ || !jobs_.empty(); });
            if (jobs_.empty()) return;          // stopping, and everything went
            job = std::move(jobs_.front());
            jobs_.pop_front();
        }
        job();
    }
}

void ChatCubeWindow::ShowAttachment(const std::string& path) {
    if (path.empty()) return;
    MediaViewerWindowOptions options;
    options.browseFolder = false;       // the provider's cache is no album
    if (!viewer_.Show(path, window_.get(), options)) SetStatus(TrF("Could not open {0}", path));
}

// A message's right-click menu. What it offers is what is true of this
// message now: a file to open or save when it has one, and the deletes its
// messenger allows - ChatCube's own, Matrix's and Telegram's differ.
void ChatCubeWindow::ShowMessageMenu(int row, int windowX, int windowY, bool byFinger) {
    const auto& rows = messages_->Rows();
    if (!window_ || row < 0 || row >= static_cast<int>(rows.size()) ||
        rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return;
    const UltraIMMessage message = rows[static_cast<size_t>(row)].message;
    const bool hasFile = message.type != UltraIMMessageType::Text && message.type != UltraIMMessageType::SystemEvent;
    const bool sent = message.deliveryStatus != UltraIMDeliveryStatus::Sending &&
                      message.deliveryStatus != UltraIMDeliveryStatus::Failed;
    const UltraIMDeleteChoices choices =
        UltraIM_GetDeleteChoices(activeProvider_, message.conversationId, message.messageId);

    messageMenu_ = std::make_shared<UltraCanvasMenu>("cc-message-menu", 0, 0, 220, 0);
    messageMenu_->SetMenuType(MenuType::PopupMenu);
    int entries = 0;
    if (message.isOwn && message.deliveryStatus == UltraIMDeliveryStatus::Failed) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Why was it not sent?"), MenuIconPath("alert"),
                                                   [this, message]() { ShowSendFailure(message); }));
        messageMenu_->AddItem(MenuItemData::Separator());
        ++entries;
    }
    if (CanReact(message)) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("React"), MenuIconPath("react"),
                                                   [this, message, windowX, windowY]() {
                                                       OpenReactionPicker(message, Point2Di(windowX, windowY));
                                                   }));
        ++entries;
    }
    if (CanReply(message)) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Reply"), MenuIconPath("reply"),
                                                   [this, message]() { StartReply(message); }));
        ++entries;
    }
    // A reply: to the message it answers, as a click on its quote.
    if (!message.replyTo.messageId.empty()) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Go to the replied message"), MenuIconPath("go-to-message"),
                                                   [this, message]() { JumpToMessage(message.replyTo.messageId); }));
        ++entries;
    }
    if (CanForward(message)) {
        messageMenu_->AddItem(MenuItemData::Action(TrC("message", "Forward"), MenuIconPath("forward"),
                                                   [this, message]() { StartForwarding(message); }));
        ++entries;
    }
    if (CanEdit(message)) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Edit"), MenuIconPath("edit"),
                                                   [this, message]() { StartEdit(message); }));
        ++entries;
    }
    // Part of the words selected: that part; the words all, in any case.
    if (selectedTextId_ == message.clientMessageId && !SelectedMessageText().empty()) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Copy selection"), MenuIconPath("copy-selection"),
                                                   [this]() { CopyMessageSelection(); }));
        ++entries;
    }
    if (!message.text.empty()) {
        // Its words - and, where Settings > Handling > Copy messages says so,
        // those of more messages, ticked like the ones to forward.
        messageMenu_->AddItem(MenuItemData::Action(Tr("Copy text"), MenuIconPath("copy"), [this, message]() {
            if (settings_.copyChoosesFromMenu) StartCopying(message);
            else if (SetClipboardText(message.text)) SetStatus(Tr("The text is on the clipboard."));
        }));
        ++entries;
    }
    entries += AddTranslationItems(*messageMenu_, message);
    // Words cut short in their bubble, or written in Markdown: whole, in a
    // window; Markdown into a file of its own.
    const bool markdownWords = !message.text.empty() && LooksLikeMarkdown(message.text);
    if (bubbles_->IsCut(messages_.get(), row) || markdownWords) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Show the whole message"), MenuIconPath("whole-message"),
                                                   [this, message]() { ShowWholeMessage(message); }));
        ++entries;
    }
    if (markdownWords) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Save as Markdown\xE2\x80\xA6"), MenuIconPath("save-markdown"),
                                                   [this, message]() { SaveAsMarkdown(message); }));
        ++entries;
    }
    const bool picture = !PictureFile(message).empty();
    if (picture) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Copy picture"), MenuIconPath("copy-picture"),
                                                   [this, message]() { CopyPicture(message); }));
        ++entries;
    }
    // A finger's drag scrolls the chat: Select text lets it select words
    // instead - on a phone, and on a tablet's wide layout.
    if ((compact_ || byFinger) && !bubbles_->PaintedWords(messages_.get(), row).empty()) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Select text"), MenuIconPath("select-text"),
                                                   [this, message]() { StartSelectText(message); }));
        ++entries;
    }
    if (hasFile && (sent || message.attachment.isDownloaded)) {
        if (entries) messageMenu_->AddItem(MenuItemData::Separator());
        messageMenu_->AddItem(MenuItemData::Action(Tr("Open"), MenuIconPath("open"),
                                                   [this, message]() { OpenAttachment(message); }));
        messageMenu_->AddItem(MenuItemData::Action(Tr("Save as"), MenuIconPath("save-as"),
                                                   [this, message]() { SaveAttachment(message); }));
        entries += 2;
    }
    // A program from the Mac App Store starts no other program, and
    // UltraPaint is not in the store.
    if (picture && !RunsInMacAppSandbox()) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Edit in UltraPaint"), MenuIconPath("paint"),
                                                   [this, message]() { EditPicture(message); }));
        ++entries;
    }
    std::vector<MenuItemData> added;
    for (const auto& extension : UltraCanvasAppExtensions<ChatCubeExtension>::All())
        extension->ExtendMessageMenu(*this, activeProvider_, message, added);
    if (entries && !added.empty()) messageMenu_->AddItem(MenuItemData::Separator());
    for (const MenuItemData& item : added) messageMenu_->AddItem(item);
    entries += static_cast<int>(added.size());
    // Someone else's message, to the network's moderators.
    const bool report = !message.isOwn && sent && message.type != UltraIMMessageType::SystemEvent &&
                        CanReport(activeProvider_);
    if (entries && (report || choices.forMe || choices.forEveryone)) messageMenu_->AddItem(MenuItemData::Separator());
    if (report) {
        const std::string provider = activeProvider_;
        messageMenu_->AddItem(MenuItemData::Action(Tr("Report\xE2\x80\xA6"), MenuIconPath("danger/report"),
                                                   [this, provider, message]() {
            if (provider != providerId_) return Report(provider, message.conversationId, {message.messageId});
            const UltraIMConversation* c = conversations_->Find(message.conversationId);
            const bool group = c && c->isGroup;
            ReportToRelay(message.conversationId, {message.messageId},
                          group ? MemberName(*c, message.senderId) : c ? c->title : GroupUserId(message.senderId), group);
        }));
        ++entries;
    }
    if (choices.forMe) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Delete for me"), MenuIconPath("danger/delete"),
                                                   [this, message]() {
                                                       DeleteMessage(message, UltraIMDeleteScope::ForMe);
                                                   }));
        ++entries;
    }
    if (choices.forEveryone) {
        messageMenu_->AddItem(MenuItemData::Action(Tr("Delete for everyone"), MenuIconPath("danger/delete-everyone"),
                                                   [this, message]() {
                                                       DeleteMessage(message, UltraIMDeleteScope::ForEveryone);
                                                   }));
        ++entries;
    }
    if (!entries) {
        messageMenu_.reset();
        return;
    }
    if (OpenAsSheet(*messageMenu_)) return;
    PopupElementSettings settings;
    messageMenu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

int ChatCubeWindow::AddTranslationItems(UltraCanvasMenu& menu, const UltraIMMessage& message) {
    if (!translation_ || Translation::WordsOf(message).empty()) return 0;
    const std::string id = message.clientMessageId;
    if (translation_->IsWaiting(message)) {
        menu.AddItem(MenuItemData::Action(Tr("Cancel the download"), MenuIconPath("translate"),
                                          [this, message]() { translation_->StopWaiting(message); }));
        return 1;
    }
    if (const MessageTranslation* shown = translation_->Of(message)) {
        int entries = 2;
        menu.AddItem(MenuItemData::Action(Tr("Hide the translation"), MenuIconPath("translate"),
                                          [this, id]() { translation_->Hide(id); }));
        if (!shown->text.empty()) {
            menu.AddItem(MenuItemData::Action(Tr("Copy the translation"), MenuIconPath("copy"),
                                              [this, text = shown->text]() {
                if (SetClipboardText(text)) SetStatus(Tr("The translation is on the clipboard."));
            }));
            ++entries;
        }
        if (bubbles_->IsTranslationCut(id)) {
            UltraIMMessage whole = message;
            whole.text = shown->text;
            menu.AddItem(MenuItemData::Action(Tr("Show the whole translation"), MenuIconPath("whole-message"),
                                              [this, whole]() { ShowWholeMessage(whole); }));
            ++entries;
        }
        menu.AddItem(MenuItemData::Submenu(Tr("It is written in"), MenuIconPath("translate"), LanguageItems(message)));
        return entries;
    }
    if (!settings_.translateMessages) {
        // Not turned on yet: where that is done, and what it takes. In every
        // message with words, or it would seem missing in the reader's own.
        menu.AddItem(MenuItemData::Action(Tr("Translate"), MenuIconPath("translate"),
                                          [this]() { OpenSettings(ChatCubeSettingsWindow::kTranslationPage); }));
        return 1;
    }
    // What else this person wrote here says which language an "ok, bis
    // morgen" is in.
    std::vector<std::string> others;
    const auto& rows = messages_->Rows();
    for (auto row = rows.rbegin(); row != rows.rend() && others.size() < 12; ++row) {
        const UltraIMMessage& other = row->message;
        if (row->kind != MessageRow::Kind::Message || other.clientMessageId == id || other.isOwn != message.isOwn ||
            other.senderId != message.senderId)
            continue;
        const std::string words = Translation::WordsOf(other);
        if (!words.empty()) others.push_back(words);
    }
    const std::string source = Translation::Guess(message, others);
    if (source == Translation::Target(settings_.translateInto)) return 0;       // nothing to translate
    const std::vector<std::string> languages = Translation::Languages();
    if (std::find(languages.begin(), languages.end(), source) != languages.end()) {
        menu.AddItem(MenuItemData::Action(Tr("Translate"), MenuIconPath("translate"),
                                          [this, message, source]() { TranslateMessage(message, source); }));
        return 1;
    }
    // Not clear, or one it has no models for: the reader knows.
    menu.AddItem(MenuItemData::Submenu(Tr("Translate, it is written in"), MenuIconPath("translate"),
                                       LanguageItems(message)));
    return 1;
}

std::vector<MenuItemData> ChatCubeWindow::LanguageItems(const UltraIMMessage& message) {
    std::vector<MenuItemData> items;
    for (const std::string& language : Translation::Languages()) {
        if (language == Translation::Target(settings_.translateInto)) continue;
        items.push_back(MenuItemData::Action(Translation::NameOf(language), [this, message, language]() {
            TranslateMessage(message, language);
        }));
    }
    return items;
}

void ChatCubeWindow::TranslateMessage(const UltraIMMessage& message, const std::string& source) {
    const std::string target = Translation::Target(settings_.translateInto);
    int64_t bytes = 0;
    std::string names;
    std::vector<std::string> toFetch;
    for (const std::string& language : translation_->Missing(source, target)) {
        const Translation::Stage stage = translation_->StateOf(language).stage;
        if (stage == Translation::Stage::Waiting || stage == Translation::Stage::Fetching) continue;
        toFetch.push_back(language);
        bytes += translation_->StateOf(language).bytes;
        names += (names.empty() ? "" : ", ") + Translation::NameOf(language);
    }
    if (toFetch.empty()) return translation_->Translate(message, source, target);
    // Nothing is downloaded that was not asked for.
    UltraCanvasAlert::Confirm(
        TrF("To translate this message, ChatCube first has to download: {0} ({1}, from {2}).\n\n"
            "This is done once. The message is then translated on this device; its words are not sent anywhere.",
            names, FormatSize(bytes), Translation::FetchHost()),
        Tr("Translate"),
        [this, alive = alive_, message, source, target, toFetch](bool yes) {
            if (!yes || !*alive) return;
            SetStatus(std::string());       // not what went wrong the last time
            for (const std::string& language : toFetch) translation_->Fetch(language);
            translation_->Translate(message, source, target);
        },
        window_.get());
}

bool ChatCubeWindow::PressMessageText(int row, const Point2Di& at, const UCEvent& event) {
    textPress_ = TextPress();
    // A double click's first press: its second comes as a double click
    // alone (onCellDoubleClicked), which does not say whose it is.
    pressByFinger_ = event.fromTouch;
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return false;
    const UltraIMMessage& message = rows[static_cast<size_t>(row)].message;
    const std::string link = bubbles_->LinkAt(messages_.get(), row, at);
    const int index = bubbles_->TextIndexAt(messages_.get(), row, at, false);
    const bool selecting = selectTextMode_ && message.clientMessageId == selectedTextId_;
    // Off the words: the list's (a picture opens, a file's bubble). A tap
    // there ends a phone's Select text; a click lets a selection go.
    if (index < 0 && link.empty()) {
        if (selectTextMode_) EndSelectText();
        else ClearMessageSelection();
        return false;
    }
    if (event.fromTouch && !selecting) {
        // A finger on plain words scrolls the chat, and ends a Select text
        // on another message; on a link it opens it, unless it scrolls.
        if (selectTextMode_) EndSelectText();
        if (link.empty()) return false;
    }
    textPress_.active = true;
    textPress_.clientId = message.clientMessageId;
    textPress_.anchor = index >= 0 ? index : bubbles_->TextIndexAt(messages_.get(), row, at, true);
    textPress_.at = at;
    textPress_.link = link;
    // A finger slid off a link scrolls or does nothing; it selects only in
    // Select text.
    textPress_.selects = !event.fromTouch || selecting;
    // Our message that was not sent: a click on its words says why, as a
    // click beside them does (onCellClicked); a drag still selects.
    textPress_.failed = message.isOwn && message.deliveryStatus == UltraIMDeliveryStatus::Failed;
    // A new click starts a new selection; a finger in Select text keeps the
    // words selected until it drags.
    if (!event.fromTouch) ClearMessageSelection();
    return true;
}

void ChatCubeWindow::DragMessageText(int row, const Point2Di& at) {
    if (!textPress_.active || textPress_.anchor < 0) return;
    if (!textPress_.dragged) {
        // A hand's tremor is no drag: the link still opens.
        if (std::abs(at.x - textPress_.at.x) < 4 && std::abs(at.y - textPress_.at.y) < 4) return;
        textPress_.dragged = true;
        textPress_.link.clear();
    }
    if (!textPress_.selects) return;
    const int index = bubbles_->TextIndexAt(messages_.get(), row, at, true);
    if (index >= 0) SetMessageSelection(textPress_.clientId, textPress_.anchor, index);
}

void ChatCubeWindow::ReleaseMessageText(int row, const Point2Di& at) {
    const TextPress press = textPress_;
    textPress_ = TextPress();
    if (!press.active || press.dragged) return;
    // Released on the link it was pressed on: a click, or a tap - not a
    // finger that turned into a scroll (released far away).
    if (!press.link.empty()) {
        if (bubbles_->LinkAt(messages_.get(), row, at) == press.link) OpenLink(press.link);
        return;
    }
    if (press.failed) {
        if (const UltraIMMessage* message = messages_->FindMessage(press.clientId)) ShowSendFailureSoon(*message);
    }
}

void ChatCubeWindow::SelectMessageWord(int row, const Point2Di& at) {
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return;
    if (!bubbles_->LinkAt(messages_.get(), row, at).empty()) return;
    const int index = bubbles_->CharIndexAt(messages_.get(), row, at);
    if (index < 0) return;
    const WordSpan word = WordAt(bubbles_->PaintedWords(messages_.get(), row), static_cast<size_t>(index));
    if (word.end <= word.begin) return;
    const UltraIMMessage message = rows[static_cast<size_t>(row)].message;
    if (pressByFinger_) StartSelectText(message, static_cast<int>(word.begin), static_cast<int>(word.end));
    else SetMessageSelection(message.clientMessageId, static_cast<int>(word.begin), static_cast<int>(word.end));
}

void ChatCubeWindow::SetMessageSelection(const std::string& clientId, int begin, int end) {
    selectedTextId_ = begin != end ? clientId : std::string();
    selectedTextBegin_ = selectedTextId_.empty() ? 0 : std::min(begin, end);
    selectedTextEnd_ = selectedTextId_.empty() ? 0 : std::max(begin, end);
    bubbles_->SetTextSelection(selectedTextId_, selectedTextBegin_, selectedTextEnd_);
    messageList_->RequestRedraw();
}

void ChatCubeWindow::ClearMessageSelection() {
    if (selectedTextId_.empty()) return;
    SetMessageSelection(std::string(), 0, 0);
}

std::string ChatCubeWindow::SelectedMessageText() const {
    if (selectedTextId_.empty()) return {};
    const std::string words = bubbles_->PaintedWords(messages_.get(), messages_->RowOfMessage(selectedTextId_));
    // The words may have changed since (an edit): what is left of the range.
    const size_t begin = std::min(static_cast<size_t>(std::max(0, selectedTextBegin_)), words.size());
    const size_t end = std::min(static_cast<size_t>(std::max(0, selectedTextEnd_)), words.size());
    return begin < end ? words.substr(begin, end - begin) : std::string();
}

bool ChatCubeWindow::CopyMessageSelection() {
    const std::string text = SelectedMessageText();
    if (text.empty() || !SetClipboardText(text)) return false;
    SetStatus(Tr("The selected text is on the clipboard."));
    return true;
}

void ChatCubeWindow::StartSelectText(const UltraIMMessage& message, int begin, int end) {
    const int row = messages_->RowOfMessage(message.clientMessageId);
    const std::string words = bubbles_->PaintedWords(messages_.get(), row);
    if (words.empty()) return;
    // The field's own bars give way: one bar at a time under the chat.
    FinishVoiceRecording(false);
    selectTextMode_ = true;
    const int size = static_cast<int>(words.size());
    if (end > begin && begin >= 0 && end <= size) SetMessageSelection(message.clientMessageId, begin, end);
    else SetMessageSelection(message.clientMessageId, 0, size);
    composerRow_->SetVisible(false);
    selectBar_->SetVisible(true);
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::EndSelectText() {
    if (!selectTextMode_) return;
    selectTextMode_ = false;
    ClearMessageSelection();
    selectBar_->SetVisible(false);
    composerRow_->SetVisible(true);
    if (window_) window_->RequestRedraw();
}

// ============================================================================
// FORWARDING
// ============================================================================

bool ChatCubeWindow::CanForward(const UltraIMMessage& message) const {
    switch (message.type) {
        case UltraIMMessageType::SystemEvent:
            return false;
        case UltraIMMessageType::Text:
            return !message.text.empty();
        case UltraIMMessageType::Sticker:
            // Its picture goes, where it is one (an animation, not).
            return message.attachment.isDownloaded && IsPictureFile(message.attachment.localPath);
        default: {
            // A file goes from this computer, or is fetched from the network first.
            const bool here = message.attachment.isDownloaded && !message.attachment.localPath.empty();
            const bool sent = message.deliveryStatus != UltraIMDeliveryStatus::Sending &&
                              message.deliveryStatus != UltraIMDeliveryStatus::Failed;
            return here || sent;
        }
    }
}

bool ChatCubeWindow::CanCopyText(const UltraIMMessage& message) const {
    return message.type != UltraIMMessageType::SystemEvent && !message.text.empty();
}

void ChatCubeWindow::StartForwarding(const UltraIMMessage& message) {
    if (CanForward(message)) StartChoosing(Choosing::ToForward, message);
}

void ChatCubeWindow::StartCopying(const UltraIMMessage& message) {
    if (CanCopyText(message)) StartChoosing(Choosing::ToCopy, message);
}

void ChatCubeWindow::StartChoosing(Choosing what, const UltraIMMessage& message) {
    if (what == Choosing::Off || activeConversation_.empty()) return;
    // One bar at a time in the field's place.
    EndSelectText();
    ClearMessageSelection();
    FinishVoiceRecording(false);
    choosing_ = what;
    forwardChosen_ = {message.clientMessageId};
    bubbles_->SetChoosing(true, forwardChosen_);
    messageList_->SetActionBarEnabled(false);
    composerRow_->SetVisible(false);
    forwardGo_->SetVisible(what == Choosing::ToForward);
    copyGo_->SetVisible(what == Choosing::ToCopy);
    forwardBar_->SetVisible(true);
    UpdateChoosingBar();
    // The keys go to the chat: Escape ends it, Enter or Ctrl+C copies.
    messageList_->SetFocus(true);
    messageList_->RequestRedraw();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::EndChoosing() {
    if (choosing_ == Choosing::Off) return;
    choosing_ = Choosing::Off;
    forwardChosen_.clear();
    bubbles_->SetChoosing(false);
    messageList_->SetActionBarEnabled(true);
    forwardBar_->SetVisible(false);
    composerRow_->SetVisible(true);
    messageList_->RequestRedraw();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::ToggleChoice(int row) {
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return;
    const UltraIMMessage& m = rows[static_cast<size_t>(row)].message;
    if (choosing_ == Choosing::ToCopy ? !CanCopyText(m) : !CanForward(m)) {
        SetStatus(choosing_ == Choosing::ToCopy ? Tr("This message has no words to copy.")
                                              : Tr("This message cannot be forwarded."));
        return;
    }
    if (!forwardChosen_.erase(m.clientMessageId)) forwardChosen_.insert(m.clientMessageId);
    bubbles_->SetChoosing(true, forwardChosen_);
    UpdateChoosingBar();
    messageList_->RequestRedraw();
}

void ChatCubeWindow::UpdateChoosingBar() {
    const size_t n = ChosenMessages().size();
    forwardCount_->SetText(n ? TrN("{n} selected", "{n} selected", static_cast<long long>(n))
                             : choosing_ == Choosing::ToCopy ? Tr("Click the messages to copy")
                                                           : Tr("Click the messages to forward"));
    forwardGo_->SetDisabled(n == 0);
    copyGo_->SetDisabled(n == 0);
    if (window_) window_->RequestRedraw();
}

std::string ChatCubeWindow::WriterOf(const UltraIMMessage& message) const {
    if (message.isOwn) return myName_.empty() ? Tr("You") : myName_;
    if (!message.senderName.empty()) return message.senderName;
    // A chat with one person: theirs.
    const UltraIMConversation* chat = conversations_ ? conversations_->Find(message.conversationId) : nullptr;
    return chat && !chat->isGroup && !chat->title.empty() ? chat->title : message.senderId;
}

void ChatCubeWindow::CopyChosenMessages() {
    if (choosing_ != Choosing::ToCopy) return;
    std::vector<CopiedMessage> copied;
    for (const UltraIMMessage& m : ChosenMessages())
        if (CanCopyText(m)) copied.push_back({m.timestampMs, WriterOf(m), m.text});
    if (copied.empty()) return;
    if (!SetClipboardText(CopiedText(copied))) {
        SetStatus(Tr("The text could not be put on the clipboard."));
        return;
    }
    const size_t n = copied.size();
    EndChoosing();
    SetStatus(n == 1 ? Tr("The text is on the clipboard.")
                     : TrN("{n} message is on the clipboard.", "{n} messages are on the clipboard.",
                           static_cast<long long>(n)));
}

std::vector<UltraIMMessage> ChatCubeWindow::ChosenMessages() const {
    std::vector<UltraIMMessage> chosen;
    for (const MessageRow& r : messages_->Rows())
        if (r.kind == MessageRow::Kind::Message && forwardChosen_.count(r.message.clientMessageId))
            chosen.push_back(r.message);
    return chosen;
}

std::string ChatCubeWindow::ForwardPreview(const std::vector<UltraIMMessage>& messages) const {
    if (messages.empty()) return std::string();
    // The first one's words (or what it is), cut short.
    const UltraIMMessage& first = messages.front();
    std::string words = first.text;
    if (first.type == UltraIMMessageType::File && !first.attachment.fileName.empty()) words = first.attachment.fileName;
    if (first.type != UltraIMMessageType::Text) {
        std::string kind = MessageKindWords(first);
        if (!kind.empty()) kind[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(kind[0])));
        words = words.empty() ? kind : kind + " - " + words;
    }
    constexpr size_t kShown = 140;
    if (words.size() > kShown) {
        size_t cut = kShown;
        while (cut > 0 && (static_cast<unsigned char>(words[cut]) & 0xC0) == 0x80) --cut;   // not inside a character
        words = words.substr(0, cut) + "\xE2\x80\xA6";
    }
    if (messages.size() == 1) return words;
    return TrF("{0} and {1} more", words, messages.size() - 1);
}

void ChatCubeWindow::OpenForwardWindow() {
    const std::vector<UltraIMMessage> chosen = ChosenMessages();
    if (chosen.empty() || !window_) return;
    // The networks signed in to that have a chat to send to, in the sidebar's order.
    std::vector<ChatCubeForwardWindow::Network> networks;
    for (const auto& n : Networks()) {
        const std::string& id = n.first;
        if (!NetworkConnected(id)) continue;
        const bool hasChats = std::any_of(conversations_->All().begin(), conversations_->All().end(),
                                          [this, &id](const UltraIMConversation& c) {
            return (c.providerId.empty() ? providerId_ : c.providerId) == id;
        });
        if (hasChats) networks.push_back({id, NetworkName(id)});
    }
    if (networks.empty()) {
        SetStatus(Tr("There is no chat to forward to."));
        return;
    }
    if (!forwardWindow_) {
        forwardWindow_ = std::make_unique<ChatCubeForwardWindow>();
        // A network's chats as the list has them: pinned first, then the newest.
        forwardWindow_->chatsOf = [this](const std::string& providerId) {
            std::vector<ChatCubeForwardWindow::Chat> chats;
            for (const UltraIMConversation& c : conversations_->All()) {
                if ((c.providerId.empty() ? providerId_ : c.providerId) != providerId) continue;
                std::string title = c.title.empty() ? c.directContactId : c.title;
                chats.push_back({c.conversationId, title, c.isGroup});
            }
            return chats;
        };
    }
    // What goes is what was chosen when the window opened.
    forwardWindow_->onSend = [this, chosen](const std::string& providerId, const std::vector<std::string>& targets,
                                            const std::string& note) {
        EndChoosing();
        ForwardMessages(providerId, targets, chosen, note);
    };
    forwardWindow_->Show(window_.get(), std::move(networks), ForwardPreview(chosen));
}

void ChatCubeWindow::ForwardMessages(const std::string& providerId, const std::vector<std::string>& conversationIds,
                                     const std::vector<UltraIMMessage>& messages, const std::string& note) {
    if (conversationIds.empty() || (messages.empty() && note.empty()) || !MayChat(providerId)) return;
    // Where the messages are: a file not here yet is fetched from there.
    const std::string source = activeProvider_;
    UltraIMProviderInfo info;
    UltraIM_GetProviderInfo(providerId, info);
    const bool voiceNotes = UltraIM_HasCapability(info.capabilities, UltraIMCapabilityFlags::VoiceNotes);
    const std::string me = info.localUserId;

    struct Run {
        std::vector<UltraIMMessage> messages;
        size_t next = 0;
        int skipped = 0;                    // not sent at all: no file to send
        std::atomic<int> failed{0};         // a send a network refused (on the send thread)
    };
    auto run = std::make_shared<Run>();
    run->messages = messages;
    SetStatus(Tr("Forwarding\xE2\x80\xA6"));

    // One message (`path`: its file, "" for a text) to every chat, in the
    // send queue's order. A chat open here shows it at once, as anything sent.
    auto post = [this, providerId, conversationIds, voiceNotes, me, run](const UltraIMMessage& m,
                                                                        const std::string& path) {
        for (const std::string& target : conversationIds) {
            UltraIMSendOptions options;
            options.clientMessageId = UltraIM_NewClientMessageId();
            options.durationSeconds = m.attachment.durationSeconds;
            if (target == activeConversation_ && providerId == activeProvider_) {
                UltraIMMessage shown;
                shown.providerId = providerId;
                shown.conversationId = target;
                shown.clientMessageId = options.clientMessageId;
                shown.messageId = options.clientMessageId;
                shown.senderId = me;
                shown.type = path.empty() ? UltraIMMessageType::Text : m.type;
                shown.text = m.type == UltraIMMessageType::File ? std::string() : m.text;
                if (!path.empty()) {
                    shown.attachment = m.attachment;
                    shown.attachment.localPath = path;
                    shown.attachment.isDownloaded = true;
                }
                shown.timestampMs = NowMs();
                shown.isOwn = true;
                shown.deliveryStatus = UltraIMDeliveryStatus::Sending;
                UltraIM_AnnounceMessage(providerId, shown);
                const int rowsBefore = messages_->GetRowCount();
                messages_->Upsert(shown);
                FollowNewMessage(messages_->GetRowCount() > rowsBefore);
            }
            const UltraIMMessageType kind = m.type;
            const std::string text = m.text;
            sendQueue_->Post([this, providerId, target, kind, text, path, options, voiceNotes, run]() {
                UltraIMResult r;
                if (path.empty()) r = UltraIM_SendText(providerId, target, text, options);
                else if (kind == UltraIMMessageType::Image || kind == UltraIMMessageType::Sticker)
                    r = UltraIM_SendImage(providerId, target, path, text, options);
                else if (kind == UltraIMMessageType::Video) r = UltraIM_SendVideo(providerId, target, path, text, options);
                else if (kind == UltraIMMessageType::Audio && voiceNotes)
                    r = UltraIM_SendVoiceNote(providerId, target, path, options);
                else r = UltraIM_SendFile(providerId, target, path, options);
                if (r) return;
                ++run->failed;
                OnUI([this, id = options.clientMessageId, why = WhyNotSent(providerId, path, r.message), providerId,
                      target]() {
                    NoteSendFailure(id, providerId, target, why);
                    messages_->UpdateStatus(id, UltraIMDeliveryStatus::Failed);
                });
            });
        }
    };

    // The messages one after the other, waiting only for a file to be
    // fetched; then the words typed with them, then what came of it.
    auto step = std::make_shared<std::function<void()>>();
    std::weak_ptr<std::function<void()>> weakStep = step;
    std::weak_ptr<bool> alive = alive_;
    const size_t chats = conversationIds.size();
    *step = [this, run, post, weakStep, alive, source, note, providerId, chats]() {
        auto locked = alive.lock();
        if (!locked || !*locked) return;
        while (run->next < run->messages.size()) {
            const UltraIMMessage m = run->messages[run->next++];
            if (m.type == UltraIMMessageType::Text) {
                post(m, std::string());
                continue;
            }
            if (m.attachment.isDownloaded && !m.attachment.localPath.empty()) {
                post(m, m.attachment.localPath);
                continue;
            }
            auto again = weakStep.lock();
            if (!again) return;
            const std::string name = m.attachment.fileName.empty() ? Tr("the file") : m.attachment.fileName;
            SetStatus(TrF("Fetching {0}\xE2\x80\xA6", name));
            UltraIM_DownloadAttachment(source, m.conversationId, m.messageId,
                                       [this, run, post, again, alive, m](const UltraIMResult& r,
                                                                          const UltraIMAttachment& fetched) {
                auto stillAlive = alive.lock();
                if (!stillAlive || !*stillAlive) return;
                if (r && !fetched.localPath.empty()) post(m, fetched.localPath);
                else ++run->skipped;
                (*again)();
            });
            return;
        }
        if (!note.empty()) {
            UltraIMMessage words;
            words.type = UltraIMMessageType::Text;
            words.text = note;
            post(words, std::string());
        }
        // Behind the last send: what came of it.
        const size_t count = run->messages.size();
        sendQueue_->Post([this, run, count, chats]() {
            OnUI([this, run, count, chats]() {
                const int failed = run->failed.load();
                if (run->skipped == 0 && failed == 0) {
                    SetStatus(count ? TrN("Forwarded to {n} chat.", "Forwarded to {n} chats.", static_cast<long long>(chats))
                                    : TrN("Sent to {n} chat.", "Sent to {n} chats.", static_cast<long long>(chats)));
                } else {
                    SetStatus(TrF("Forwarded, but {0} could not be fetched and {1} sends failed - click a message "
                                  "that was not sent for the details.", run->skipped, failed));
                }
            });
        });
    };
    (*step)();
}

void ChatCubeWindow::ShowWholeMessage(const UltraIMMessage& m) {
    if (!window_ || m.text.empty()) return;
    const std::string sender = m.isOwn ? Tr("You") : m.senderName;
    messageWindow_->Show(window_.get(), m, sender, LooksLikeMarkdown(m.text));
}

void ChatCubeWindow::SaveAsMarkdown(const UltraIMMessage& m) {
    if (!window_ || m.text.empty()) return;
    SaveMessageAsMarkdown(window_.get(), m.text, [this](const std::string& status) { SetStatus(status); });
}

void ChatCubeWindow::OpenLink(const std::string& url) {
    // FindLinks makes http and https addresses only; anything else (a file,
    // a program's own scheme) is not opened from a message.
    std::string scheme = url.substr(0, std::min<size_t>(url.size(), 8));
    std::transform(scheme.begin(), scheme.end(), scheme.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (scheme.rfind("http://", 0) != 0 && scheme.rfind("https://", 0) != 0) return;
    OpenURL(url);
    // What the emulator test (scripts/android-emulator-chatcube.sh) looks
    // for after it taps a link.
    debugOutput << "ChatCube: link opened " << url << std::endl;
    SetStatus(TrF("Opened {0} in the browser.", url));
}

bool ChatCubeWindow::MessageActionAllowed(int row, MessageAction action) const {
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return false;
    const UltraIMMessage& message = rows[static_cast<size_t>(row)].message;
    switch (action) {
        case MessageAction::React:  return CanReact(message);
        case MessageAction::Reply:  return CanReply(message);
        case MessageAction::Edit:   return CanEdit(message);
        case MessageAction::Copy:   return !message.text.empty() || !PictureFile(message).empty();
        case MessageAction::Forward: return CanForward(message);
        case MessageAction::Download: {
            // Here already, or on the network to fetch it from.
            const bool here = message.attachment.isDownloaded && !message.attachment.localPath.empty();
            const bool sent = message.deliveryStatus != UltraIMDeliveryStatus::Sending &&
                              message.deliveryStatus != UltraIMDeliveryStatus::Failed;
            return MessageHasFile(row) && (here || sent);
        }
        case MessageAction::Delete: {
            const UltraIMDeleteChoices choices =
                UltraIM_GetDeleteChoices(activeProvider_, message.conversationId, message.messageId);
            return choices.forMe || choices.forEveryone;
        }
    }
    return false;
}

bool ChatCubeWindow::MessageHasFile(int row) const {
    const auto& rows = messages_->Rows();
    if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<size_t>(row)].kind != MessageRow::Kind::Message)
        return false;
    switch (rows[static_cast<size_t>(row)].message.type) {
        case UltraIMMessageType::Image:
        case UltraIMMessageType::File:
        case UltraIMMessageType::Audio:
        case UltraIMMessageType::Video:
            return true;
        default:
            return false;
    }
}

void ChatCubeWindow::OnMessageAction(int row, MessageAction action, const Point2Di& at) {
    if (!MessageActionAllowed(row, action)) return;
    const UltraIMMessage message = messages_->Rows()[static_cast<size_t>(row)].message;
    switch (action) {
        case MessageAction::React:
            OpenReactionPicker(message, at);
            return;
        case MessageAction::Reply:
            StartReply(message);
            return;
        case MessageAction::Forward:
            StartForwarding(message);
            return;
        case MessageAction::Edit:
            StartEdit(message);
            return;
        case MessageAction::Copy:
            // Part of the words selected: that part.
            if (selectedTextId_ == message.clientMessageId && !SelectedMessageText().empty()) {
                if (CopyMessageSelection()) messageList_->FlashAction(row, MessageAction::Copy);
                return;
            }
            // A picture: the picture (its words are Copy text, in its menu).
            if (!PictureFile(message).empty()) {
                CopyPicture(message);
                return;
            }
            // Its words: this message chosen, and more by a click on them -
            // the bar's Copy puts them on the clipboard (Settings > Handling >
            // Copy messages). Or at once, as it was.
            if (settings_.copyChoosesFromBar) {
                StartCopying(message);
            } else if (SetClipboardText(message.text)) {
                messageList_->FlashAction(row, MessageAction::Copy);
                SetStatus(Tr("The text is on the clipboard."));
            }
            return;
        case MessageAction::Download:
            SaveAttachment(message);
            return;
        case MessageAction::Delete: {
            const UltraIMDeleteChoices choices =
                UltraIM_GetDeleteChoices(activeProvider_, message.conversationId, message.messageId);
            if (!(choices.forMe && choices.forEveryone)) {
                DeleteMessage(message, choices.forEveryone ? UltraIMDeleteScope::ForEveryone : UltraIMDeleteScope::ForMe);
                return;
            }
            // Both can be done: which one, in a menu under the button.
            if (!window_) return;
            messageMenu_ = std::make_shared<UltraCanvasMenu>("cc-message-delete-menu", 0, 0, 200, 0);
            messageMenu_->SetMenuType(MenuType::PopupMenu);
            messageMenu_->AddItem(MenuItemData::Action(Tr("Delete for me"), MenuIconPath("danger/delete"),
                                                       [this, message]() {
                                                           DeleteMessage(message, UltraIMDeleteScope::ForMe);
                                                       }));
            messageMenu_->AddItem(MenuItemData::Action(Tr("Delete for everyone"), MenuIconPath("danger/delete-everyone"),
                                                       [this, message]() {
                                                           DeleteMessage(message, UltraIMDeleteScope::ForEveryone);
                                                       }));
            if (OpenAsSheet(*messageMenu_)) return;
            PopupElementSettings settings;
            messageMenu_->OpenMenu(at, *window_, settings);
            return;
        }
    }
}

void ChatCubeWindow::SaveAttachment(const UltraIMMessage& message) {
    const UltraIMAttachment& a = message.attachment;
    const std::string name = a.fileName.empty() ? Tr("the file") : a.fileName;
    if (a.isDownloaded && !a.localPath.empty()) {
        SaveAttachmentAs(a.localPath, a.fileName);
        return;
    }
    SetStatus(TrF("Fetching {0}\xE2\x80\xA6", name));
    const std::string provider = activeProvider_;
    UltraIM_DownloadAttachment(provider, message.conversationId, message.messageId,
                               [this, name, provider, bytes = a.fileSizeBytes](
                                   const UltraIMResult& r, const UltraIMAttachment& fetched) {
        if (!r) {
            SetStatus(FetchFailure(provider, name, bytes, r));
            return;
        }
        SetStatus("");
        SaveAttachmentAs(fetched.localPath, fetched.fileName);
    });
}

void ChatCubeWindow::SaveAttachmentAs(const std::string& path, const std::string& name) {
    if (path.empty()) return;
    const std::string suggested = name.empty() ? PathToUtf8(PathFromUtf8(path).filename()) : name;
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save the file"))
        .SetDefaultFileName(suggested)
        .AddFilter(Tr("All files"), std::vector<std::string>{"*"})
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this, path](DialogResult result, const std::string& target) {
        if (result != DialogResult::OK || target.empty()) return;
        // The bytes as they were received: a copy, nothing converted.
        std::error_code ec;
        std::filesystem::copy_file(PathFromUtf8(path), PathFromUtf8(target),
                                   std::filesystem::copy_options::overwrite_existing, ec);
        SetStatus(ec ? TrF("Could not save to {0}", target) : TrF("Saved to {0}", target));
    });
}

void ChatCubeWindow::DeleteMessage(const UltraIMMessage& message, UltraIMDeleteScope scope) {
    const std::string provider = activeProvider_;
    const auto remove = [this, provider, message, scope]() {
        const UltraIMResult r = UltraIM_DeleteMessage(provider, message.conversationId, message.messageId, scope);
        // The row goes when the provider says the message is gone (MessageDelete).
        SetStatus(r ? std::string() : TrF("Could not delete the message: {0}", r.message));
    };
    if (scope == UltraIMDeleteScope::ForMe) {
        remove();
        return;
    }
    // For everyone cannot be taken back, so it asks first.
    UltraCanvasDialogManager::ShowConfirmation(
        Tr("This message will be removed for everyone in the conversation. This cannot be undone."),
        Tr("Delete for everyone"), [remove](bool confirmed) { if (confirmed) remove(); }, window_.get());
}

// =================================================================== calls

std::string ChatCubeWindow::ContactName(const std::string& contactId) const {
    const UltraIMConversation* c = conversations_->Find(contactId);
    if (c && !c->title.empty()) return c->title;
    return GroupUserId(contactId);
}

void ChatCubeWindow::StartCall(bool video) {
    if (!callId_.empty() || activeConversation_.empty() || !MayChat(activeProvider_)) return;
    if (!HaveMediaPermission(video, [this, video]() { StartCall(video); })) return;
    std::string callId;
    const UltraIMResult r = UltraIM_StartCall(activeProvider_, activeConversation_, video, callId);
    if (!r) {
        SetStatus(TrF("Could not call: {0}", r.message));
        return;
    }
    // The Ringing event that follows fills the bar; set it up now so a fast
    // answer finds the call.
    callId_ = callId;
    callContact_ = activeConversation_;
    callIncoming_ = false;
    callMuted_ = false;
    callVideo_ = video;
    cameraOn_ = video;
    callState_ = UltraIMCallState::Ringing;
    // The calling tone, until the other side answers or the call is over.
    sounds_->Play(SoundEvent::Calling);
    // A voice call too: the other side may share its screen in it.
    ConnectVideo();
    UpdateCallBar();
    UpdateHeader();
}

void ChatCubeWindow::ConnectVideo() {
    // The tiles take pictures from any thread; the window outlives the call's
    // sinks (they are cleared when the call ends and in the destructor).
    UltraCanvasVideoTile* remote = remoteVideo_.get();
    UltraCanvasVideoTile* self = selfVideo_.get();
    remote->ClearFrame();
    self->ClearFrame();
    remote->SetCaption(Tr("Connecting\xE2\x80\xA6"));
    self->SetCaption(!callVideo_ ? std::string() : cameraOn_ ? Tr("Starting camera\xE2\x80\xA6") : Tr("Camera off"));
    sharingScreen_ = false;
    remoteScreen_ = false;
    remotePictures_ = callVideo_;
    ShowCallPictures();
    UltraIM_SetCallVideoSinks(providerId_, callId_,
        [remote](const uint8_t* rgba, int width, int height) { remote->PushFrame(rgba, width, height); },
        [self](const uint8_t* rgba, int width, int height) { self->PushFrame(rgba, width, height); });
}

void ChatCubeWindow::ToggleCamera() {
    if (callId_.empty() || !callVideo_) return;
    if (!UltraIM_SetCallCamera(providerId_, callId_, !cameraOn_)) return;
    cameraOn_ = !cameraOn_;
    // The self view shows the shared screen meanwhile; the camera's turn comes after.
    if (sharingScreen_) {
        UpdateCallBar();
        return;
    }
    if (!cameraOn_) {
        selfVideo_->ClearFrame();
        selfVideo_->SetCaption(Tr("Camera off"));
    } else {
        selfVideo_->SetCaption(Tr("Starting camera\xE2\x80\xA6"));
    }
    UpdateCallBar();
}

void ChatCubeWindow::AcceptCall() {
    if (callId_.empty() || !callIncoming_ || callState_ != UltraIMCallState::Ringing) return;
    if (!MayChat(providerId_)) return;
    if (!HaveMediaPermission(callVideo_, [this]() { AcceptCall(); })) return;
    const UltraIMResult r = UltraIM_AcceptCall(providerId_, callId_, callVideo_);
    if (!r) {
        SetStatus(TrF("Could not answer: {0}", r.message));
        return;
    }
    QuietCall();        // at once: the state's event comes a moment later
}

void ChatCubeWindow::QuietCall() {
    sounds_->Stop(SoundEvent::Ring);
    sounds_->Stop(SoundEvent::Calling);
    if (callNotice_.empty()) return;
    alerts_->Withdraw(callNotice_);
    callNotice_.clear();
}

void ChatCubeWindow::ShowWindowForCall() {
    if (!window_) return;
    const bool inFront = window_->IsWindowFocused();
    if (window_->IsMinimized()) window_->Restore();
    window_->Show();
    window_->RaiseAndFocus();
    // Where the system lets no window take the front by itself, its taskbar
    // button asks for it (nothing once the window is the active one).
    if (!inFront) window_->RequestAttention(true);
}

void ChatCubeWindow::AnnounceCall(const UltraIMEvent& e) {
    sounds_->Play(SoundEvent::Ring);
    if (!window_) return;
    // The call bar is over the chats: the terms can wait for the next start.
    if (termsPage_->IsVisible()) LeaveTermsPage();
    const bool inFront = window_->IsWindowFocused();
    if (!inFront && settings_.callNotify) {
        const UltraIMConversation* chat = conversations_ ? conversations_->Find(e.contactId) : nullptr;
        const std::string name = ContactName(e.contactId);
        callNotice_ = "call:" + e.callId;
        alerts_->NotifyCall(callNotice_, e.contactId, name,
                            e.isVideo ? TrF("Incoming video call from {0}", name) : TrF("Incoming call from {0}", name),
                            chat ? chat->avatarPath : std::string());
    }
    if (settings_.callToFront) ShowWindowForCall();
    else if (!inFront && settings_.alertTaskbar) window_->RequestAttention(true);
}

void ChatCubeWindow::ApplyCallSettings() {
    const UltraRtcDevicesMoved moved = ApplyCallDevices(settings_.devices);
    sounds_->SetChoices(settings_.sounds);
    sounds_->SetOutputDevice(settings_.devices.ringer.id, settings_.devices.ringer.name);
    const std::string said = callDeviceNote_;
    callDeviceNote_ = callId_.empty() ? std::string() : DeviceMoveNote(moved);
    // What was said about a device last is over once this choice worked.
    if (!said.empty() && actionStatus_ == said) SetStatus(callDeviceNote_);
    if (callId_.empty()) return;
    using Move = UltraRtcDeviceMove;
    if (moved.microphone != Move::NotInUse) callNoMicrophone_ = moved.microphone == Move::Lost;
    if (moved.speaker != Move::NotInUse) callNoSpeaker_ = moved.speaker == Move::Lost;
    // The self view shows the shared screen meanwhile.
    if (moved.camera != Move::NotInUse && !sharingScreen_) {
        if (moved.camera == Move::Lost) selfVideo_->ClearFrame();
        selfVideo_->SetCaption(moved.camera == Move::Lost ? Tr("No camera") : Tr("Starting camera\xE2\x80\xA6"));
    }
    if (!callDeviceNote_.empty()) SetStatus(callDeviceNote_);
    WatchCallDevices();
}

void ChatCubeWindow::WatchCallDevices() {
    if (callId_.empty() || callState_ != UltraIMCallState::Active) return UpdateCallBar();
    const bool warned = callNoMicrophone_ || callNoSpeaker_ || callMicrophoneSilent_ || callSpeakerSilent_;
    const UltraRtcSilentDevices silent = SilentCallDevices();
    callMicrophoneSilent_ = silent.microphone;
    callSpeakerSilent_ = silent.speaker;
    // Talking on behind another window, nobody would see it: the taskbar's
    // button says there is something.
    if (!warned && (silent.microphone || silent.speaker) && settings_.alertTaskbar && window_ &&
        !window_->IsWindowFocused())
        window_->RequestAttention(true);
    UpdateCallBar();
}

void ChatCubeWindow::EndCall() {
    if (callId_.empty()) return;
    UltraIM_EndCall(providerId_, callId_);
}

void ChatCubeWindow::ToggleMute() {
    if (callId_.empty()) return;
    if (UltraIM_SetCallMuted(providerId_, callId_, !callMuted_)) {
        callMuted_ = !callMuted_;
        UpdateCallBar();
    }
}

void ChatCubeWindow::UpdateCallBar() {
    if (!callBar_) return;
    const bool inCall = !callId_.empty();
    callBar_->SetVisible(inCall);
    // The pictures once the call is answered (the caller sees its own while ringing).
    // A screen shared, ours or theirs, shows in a voice call as well.
    const bool showVideo = inCall && (callVideo_ || sharingScreen_ || remoteScreen_) &&
                           (callState_ != UltraIMCallState::Ringing || !callIncoming_);
    videoPanel_->SetVisible(showVideo);
    if (inCall) {
        const std::string name = ContactName(callContact_);
        std::string text;
        switch (callState_) {
            case UltraIMCallState::Ringing:
                text = !callIncoming_ ? TrF("Calling {0}\xE2\x80\xA6", name)
                       : callVideo_     ? TrF("Incoming video call from {0}", name)
                                        : TrF("Incoming call from {0}", name);
                break;
            case UltraIMCallState::Connecting:
                text = TrF("Connecting to {0}\xE2\x80\xA6", name);
                break;
            case UltraIMCallState::Active: {
                const int64_t seconds = std::max<int64_t>(0, (NowMs() - callActiveSinceMs_) / 1000);
                char clock[16];
                std::snprintf(clock, sizeof(clock), "%02d:%02d", static_cast<int>(seconds / 60),
                              static_cast<int>(seconds % 60));
                text = TrF("In call with {0}   {1}", name, clock);
                if (callMuted_) text += "   " + Tr("(muted)");
                if (sharingScreen_) text += "   " + Tr("Sharing your screen");
                else if (remoteScreen_) text += "   " + TrF("{0} is sharing the screen", name);
                break;
            }
            case UltraIMCallState::Ended:
            case UltraIMCallState::Failed:
                break;
        }
        callText_->SetText(text);
        const bool ringingHere = callIncoming_ && callState_ == UltraIMCallState::Ringing;
        callAccept_->SetVisible(ringingHere);
        callMute_->SetVisible(!ringingHere);
        callCamera_->SetVisible(!ringingHere && callVideo_);
        callShare_->SetVisible(!ringingHere && callState_ == UltraIMCallState::Active &&
                               (sharingScreen_ || CanShareScreen()));
        // The icons show how it stands (crossed out: off), which is all a
        // narrow bar has of these buttons; the words say what a press does.
        if (callMuteIcon_ != callMuted_) callMute_->SetIcon(IconPath(callMuted_ ? "mic-off" : "mic"));
        if (callCameraIcon_ != cameraOn_) callCamera_->SetIcon(IconPath(cameraOn_ ? "video" : "camera-off"));
        callMuteIcon_ = callMuted_;
        callCameraIcon_ = cameraOn_;
        callWords_ = {{callAccept_, Tr("Accept"), 96},
                      {callShare_, sharingScreen_ ? Tr("Stop sharing") : Tr("Share screen"), 140},
                      {callCamera_, cameraOn_ ? Tr("Camera off") : Tr("Camera on"), 116},
                      {callMute_, callMuted_ ? Tr("Unmute") : Tr("Mute"), 86},
                      {callEnd_, ringingHere ? Tr("Decline")
                                 : callState_ == UltraIMCallState::Ringing ? Tr("Cancel") : Tr("Hang up"), 104}};
        FitCallBar();
    }
    // A device that would not open, or was unplugged since: said where the
    // call is, not only in the status line - the other side hears nothing, or we do.
    const bool active = inCall && callState_ == UltraIMCallState::Active;
    const bool noMicrophone = active && (callNoMicrophone_ || callMicrophoneSilent_);
    const bool noSpeaker = active && (callNoSpeaker_ || callSpeakerSilent_);
    if (noMicrophone && noSpeaker) callWarningText_->SetText(Tr("No microphone or speaker"));
    else if (noMicrophone) callWarningText_->SetText(Tr("No microphone: you are not heard"));
    else if (noSpeaker) callWarningText_->SetText(Tr("No speaker: you hear nothing"));
    if (callWarning_->IsVisible() != (noMicrophone || noSpeaker)) {
        callWarning_->SetVisible(noMicrophone || noSpeaker);
        if (window_) window_->InvalidateLayout();
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::FitCallBar() {
    if (!callBar_ || !window_ || callId_.empty() || layoutWidth_ <= 0) return;
    IRenderContext* measure = window_->GetRenderContext();
    if (!measure) return;
    // What the bar has for its buttons: the window's width without the
    // paddings, the gap before each button and the words' share.
    float room = static_cast<float>(layoutWidth_) - 2 * 14 - kCallNameWidth;
    float all = 0, last = 0;            // every button with its words; the ones that keep them longest
    const auto keepsLongest = [this](const CallButton& b) { return b.button == callEnd_ || b.button == callAccept_; };
    for (CallButton& b : callWords_) {
        if (!b.button->IsVisible()) continue;
        const ButtonStyle& style = b.button->GetStyle();
        measure->PushState();
        measure->SetFontFace(style.fontFamily, style.fontWeight, FontSlant::Normal);
        measure->SetFontSize(style.fontSize);
        const float words = static_cast<float>(measure->GetTextLineWidth(b.words));
        measure->PopState();
        const float width = std::max(static_cast<float>(b.width), std::ceil(words + 18 + 6 + 2 * 8 + 2));
        room -= 8;
        all += width;
        last += keepsLongest(b) ? width : static_cast<float>(kIconButton);
    }
    const bool allWords = all <= room;
    const bool lastWords = last <= room;
    for (CallButton& b : callWords_) {
        const bool words = allWords || (lastWords && keepsLongest(b));
        const std::string text = words ? b.words : std::string();
        const bool share = b.button == callShare_ && !sharingScreen_;
        b.button->SetAccessibleName(b.words);
        b.button->SetTooltip(!words ? b.words : share ? Tr("Share your screen, a window or an area of it") : std::string());
        if (b.button->GetText() == text) continue;
        b.button->SetText(text);
        b.button->size.width = CSSLayout::Dimension::Px(static_cast<float>(words ? b.width : kIconButton));
        b.button->GetStyle().cornerRadius = words ? kControlRadius : kIconButton / 2.0f;
        b.button->InvalidateLayout();
    }
}

bool ChatCubeWindow::CanShareScreen() const {
    return !callId_.empty() && UltraCanvasDesktopShell::CanCaptureScreen() &&
           UltraIM_CanShareScreen(providerId_, callId_);
}

void ChatCubeWindow::OpenShareMenu() {
    if (callId_.empty() || !window_) return;
    if (sharingScreen_) {
        StopScreenShare();
        return;
    }
    if (!CanShareScreen()) {
        SetStatus(TrF("{0}'s ChatCube cannot show a screen yet.", ContactName(callContact_)));
        return;
    }
    // A whole monitor at once; a window or an area through the picker.
    shareMenu_ = std::make_shared<UltraCanvasMenu>("cc-share-menu", 0, 0, 260, 0);
    shareMenu_->SetMenuType(MenuType::PopupMenu);
    // Rows with room for a picture of each screen.
    constexpr int shareIcon = 40;
    MenuStyle shareStyle = shareMenu_->GetStyle();
    shareStyle.iconSize = shareIcon;
    shareStyle.itemHeight = shareIcon + 6;
    shareMenu_->SetStyle(shareStyle);
    shareMenu_->AddItem(MenuItemData::Header(Tr("What do you share?")));
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    for (size_t i = 0; i < screens.size(); ++i) {
        const DesktopScreenInfo& screen = screens[i];
        // In the capture's pixels (a display's own on macOS).
        Rect2Di area(static_cast<int>(static_cast<float>(screen.x) * screen.scale),
                     static_cast<int>(static_cast<float>(screen.y) * screen.scale),
                     static_cast<int>(static_cast<float>(screen.width) * screen.scale),
                     static_cast<int>(static_cast<float>(screen.height) * screen.scale));
        const int number = screen.number > 0 ? screen.number : static_cast<int>(i) + 1;
        // "Screen 2 - DELL U2720Q, 27\xE2\x80\xB3, 3840 \xC3\x97 2160"
        MenuItemData item = MenuItemData::Action(
                screens.size() == 1 ? Tr("The whole screen") : ScreenPicture::LineOf(screens, i, number, true),
                MenuIconPath("share-screen"), [this, area]() { BeginScreenShare(area); });
        // As the monitor, the laptop or the tablet it is; its number on it
        // where there are several.
        const int tallest = std::max({1, screen.width, screen.height});
        const int across = shareIcon * screen.width / tallest;
        const int height = shareIcon * screen.height / tallest;
        item.iconImage = ScreenPicture::Make(ScreenPicture::ShapeOf(screen), across, height,
                                             [&](const Size2Di& glass) {
            std::string shown = ScreenPicture::Wallpaper(glass);
            if (screens.size() > 1)
                shown += ScreenPicture::Caption(Rect2Di(0, 0, glass.width, glass.height), std::to_string(number), "");
            return shown;
        });
        shareMenu_->AddItem(item);
    }
    shareMenu_->AddItem(MenuItemData::Action(Tr("A window or an area\xE2\x80\xA6"), MenuIconPath("share-area"),
                                             [this]() { TakeScreenshot(true); }));
    if (OpenAsSheet(*shareMenu_)) return;
    PopupElementSettings settings;
    const Rect2Df at = callShare_->GetBoundsInWindow();
    shareMenu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height) + 4), *window_, settings);
}

void ChatCubeWindow::BeginScreenShare(const Rect2Di& area, uint64_t windowId, const Rect2Di& desktop) {
    if (callId_.empty() || callState_ != UltraIMCallState::Active || sharingScreen_) return;
    if (area.width < 2 || area.height < 2) return;
    const UltraIMResult r = UltraIM_SetCallScreenShare(providerId_, callId_, true, area.width, area.height);
    if (!r) {
        SetStatus(TrF("The screen cannot be shared: {0}", r.message));
        return;
    }
    if (!screenShare_) screenShare_ = std::make_unique<ChatCubeScreenShare>();
    // The self view shows what goes out; the window outlives the capture thread
    // (it is stopped in the destructor and when the call ends).
    UltraCanvasVideoTile* self = selfVideo_.get();
    self->ClearFrame();
    self->SetCaption("");
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    std::weak_ptr<bool> alive = alive_;
    const std::string callId = callId_;
    // A window followed: moved, the capture goes with it (on its thread);
    // another size, the call sends that size, from here.
    if (windowId != 0) screenShare_->Follow(windowId, desktop, [this, app, alive, callId](int width, int height) {
        if (!app) return;
        app->PostToUIThread([this, alive, callId, width, height]() {
            if (auto a = alive.lock(); !a || !*a) return;
            if (callId != callId_ || !sharingScreen_) return;
            UltraIM_SetCallScreenShare(providerId_, callId_, true, width, height);
        });
    });
    const bool started = screenShare_->Start(providerId_, callId_, area,
        [self](const uint8_t* rgba, int width, int height) { self->PushFrame(rgba, width, height); },
        [this, app, alive, callId](const std::string& reason) {
            if (!app) return;
            app->PostToUIThread([this, alive, callId, reason]() {
                if (auto a = alive.lock(); !a || !*a) return;
                if (callId != callId_ || !sharingScreen_) return;
                StopScreenShare(TrF("Sharing the screen stopped: {0}", reason));
            });
        });
    if (!started) {
        UltraIM_SetCallScreenShare(providerId_, callId_, false, 0, 0);
        SetStatus(Tr("The screen cannot be shared."));
        return;
    }
    sharingScreen_ = true;
    ShowCallPictures();
    UpdateCallBar();
    SetStatus(TrF("{0} sees your screen. Stop sharing ends it.", ContactName(callContact_)));
}

void ChatCubeWindow::StopScreenShare(const std::string& why) {
    if (screenShare_) screenShare_->Stop();     // no picture follows once this returns
    if (!sharingScreen_) return;
    sharingScreen_ = false;
    if (!callId_.empty()) UltraIM_SetCallScreenShare(providerId_, callId_, false, 0, 0);
    selfVideo_->ClearFrame();
    selfVideo_->SetCaption(!callVideo_ ? std::string()
                           : cameraOn_ ? Tr("Starting camera\xE2\x80\xA6") : Tr("Camera off"));
    ShowCallPictures();
    UpdateCallBar();
    SetStatus(why.empty() ? Tr("You stopped sharing the screen.") : why);
}

void ChatCubeWindow::SetCallFullWindow(bool on) {
    if (on && (!remotePictures_ || callId_.empty())) on = false;
    if (on == callFullWindow_) return;
    callFullWindow_ = on;
    ShowCallPictures();
    SetStatus(on ? Tr("A double-click on the picture, or Escape, shows the chat again.") : std::string());
}

void ChatCubeWindow::ShowCallPictures() {
    if (!videoPanel_) return;
    // Across the whole window only while there is a picture to show.
    if (callFullWindow_ && (!remotePictures_ || callId_.empty())) callFullWindow_ = false;
    if (chatBody_) chatBody_->SetVisible(!callFullWindow_);
    remoteVideo_->SetTooltip(!remotePictures_   ? std::string()
                             : callFullWindow_ ? Tr("Double-click: the chat again (Escape)")
                                               : Tr("Double-click: across the whole window"));
    // The self view: a mirror of the camera, or the shared screen as it is.
    selfVideo_->SetMirrored(!sharingScreen_);
    selfVideo_->SetFit(sharingScreen_ ? VideoTileFit::Contain : VideoTileFit::Cover);
    // The other side's screen gets most of the window, to be read; a camera
    // keeps its strip over the chat.
    // (Both start from nothing and share what is left 3 : 1, the panel never
    // under its usual height.)
    if (callFullWindow_) {
        videoPanel_->size.height = CSSLayout::Dimension::Auto();
        videoPanel_->boxConstraints.reset();
        videoPanel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    } else if (remoteScreen_) {
        videoPanel_->size.height = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints atLeast;
        atLeast.minHeight = CSSLayout::Dimension::Px(kVideoPanelHeight);
        videoPanel_->boxConstraints = atLeast;
        videoPanel_->layoutItem.SetFlexGrow(3).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(0));
        if (chatBody_) chatBody_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    } else {
        videoPanel_->size.height = CSSLayout::Dimension::Px(kVideoPanelHeight);
        videoPanel_->boxConstraints.reset();
        videoPanel_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(kVideoPanelHeight));
        if (chatBody_) chatBody_->layoutItem.SetFlexBasis(CSSLayout::Dimension::Auto());
    }
    // Our own picture: the camera's in a video call, the shared screen's -
    // out of the way while the other side's has the window.
    selfVideo_->SetVisible((callVideo_ || sharingScreen_) && !callFullWindow_);
    // Our screen goes out in a voice call: the other side's tile says so.
    if (sharingScreen_ && !remotePictures_)
        remoteVideo_->SetCaption(TrF("{0} sees your screen", ContactName(callContact_)));
    if (window_) window_->InvalidateLayout();
}

void ChatCubeWindow::OnCallEvent(const UltraIMEvent& e) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (e.type == UltraIMEventType::CallReceive) {
        if (!callId_.empty() && callId_ != e.callId) return;     // the provider answers "busy" itself
        callId_ = e.callId;
        callContact_ = e.contactId;
        callIncoming_ = true;
        callMuted_ = false;
        callVideo_ = e.isVideo;
        cameraOn_ = e.isVideo;
        callState_ = UltraIMCallState::Ringing;
        ConnectVideo();             // a voice call too: a screen may be shared in it
        SetStatus(callVideo_ ? TrF("Incoming video call from {0}", ContactName(e.contactId))
                             : TrF("Incoming call from {0}", ContactName(e.contactId)));
        if (activeConversation_.empty() && conversations_->Find(e.contactId)) OpenConversation(e.contactId);
        SetVideoFullScreen(false);      // Accept and Decline are under it
        UpdateCallBar();
        UpdateHeader();
        AnnounceCall(e);
        return;
    }
    if (e.callId != callId_) return;
    if (e.type == UltraIMEventType::CallMediaChange) {
        // The other side's camera or screen: off shows a caption, not a frozen picture.
        const std::string name = ContactName(callContact_);
        const bool wasScreen = remoteScreen_;
        remotePictures_ = e.isVideo;
        remoteScreen_ = e.isVideo && e.isScreenShare;
        if (!e.isVideo) {
            remoteVideo_->ClearFrame();
            remoteVideo_->SetCaption(wasScreen ? TrF("{0} stopped sharing the screen", name)
                                               : TrF("{0} turned the camera off", name));
        } else {
            remoteVideo_->SetCaption("");
        }
        if (remoteScreen_ && !wasScreen) SetStatus(TrF("{0} is sharing the screen", name));
        if (wasScreen && !remoteScreen_) SetStatus(TrF("{0} stopped sharing the screen", name));
        ShowCallPictures();
        UpdateCallBar();
        return;
    }
    const bool becameActive = e.callState == UltraIMCallState::Active && callState_ != UltraIMCallState::Active;
    // A video call answered by a ChatCube that cannot show video goes on as
    // a voice call: no camera here, no picture there.
    if (callVideo_ && !e.isVideo && (e.callState == UltraIMCallState::Connecting ||
                                     e.callState == UltraIMCallState::Active)) {
        callVideo_ = false;
        cameraOn_ = false;
        remotePictures_ = false;
        remoteVideo_->ClearFrame();
        remoteVideo_->SetCaption("");
        if (!sharingScreen_) {
            selfVideo_->ClearFrame();
            selfVideo_->SetCaption("");
        }
        SetStatus(callIncoming_ ? Tr("This ChatCube cannot show video: the call goes on as a voice call.")
                                : TrF("{0}'s ChatCube cannot show video: the call goes on as a voice call.",
                                      ContactName(callContact_)));
        ShowCallPictures();
    }
    callState_ = e.callState;
    // Answered, connecting or over: nothing rings any more.
    if (e.callState != UltraIMCallState::Ringing) QuietCall();
    if (e.callState == UltraIMCallState::Active) {
        // Active comes again with a notice (no camera) - the clock runs on.
        if (becameActive) callActiveSinceMs_ = NowMs();
        if (!e.errorText.empty()) SetStatus(e.errorText);           // e.g. no microphone
        // The provider's words are English: matched as such.
        if (becameActive) {
            callNoMicrophone_ = e.errorText.find("No microphone") != std::string::npos;
            callNoSpeaker_ = e.errorText.find("No speaker") != std::string::npos;
            callMicrophoneSilent_ = callSpeakerSilent_ = false;
        }
        if (e.errorText.rfind("No camera", 0) == 0 && !sharingScreen_) selfVideo_->SetCaption(Tr("No camera"));
        if (app && !callTimer_) callTimer_ = app->StartTimer(1000, true, [this](TimerId) { WatchCallDevices(); });
    }
    if (e.callState == UltraIMCallState::Ended && e.errorText == "crossed") {
        // We called each other at once: the CallReceive for the other side's
        // call, answered by the provider, follows at once.
        callId_.clear();
        return;
    }
    if (e.callState == UltraIMCallState::Ended || e.callState == UltraIMCallState::Failed) {
        const std::string name = ContactName(callContact_);
        std::string why;
        if (e.errorText == "declined")       why = TrF("{0} declined the call", name);
        else if (e.errorText == "busy")      why = TrF("{0} is in another call", name);
        else if (e.errorText == "no answer") why = TrF("{0} did not answer", name);
        else if (e.errorText == "missed")    why = TrF("Missed call from {0}", name);
        else if (e.errorText == "answered elsewhere") why = TrF("The call from {0} was answered on another device", name);
        else if (e.errorText == "declined elsewhere") why = TrF("The call from {0} was declined on another device", name);
        else if (e.errorText == "offline")   why = TrF("{0} is offline", name);
        else if (!e.errorText.empty())       why = TrF("Call ended: {0}", e.errorText);
        else                                 why = Tr("Call ended");
        if (!why.empty()) SetStatus(why);
        // Heard, unless another of the person's devices took the call.
        if (e.errorText != "answered elsewhere" && e.errorText != "declined elsewhere")
            sounds_->Play(SoundEvent::CallEnded);
        // A call nobody answered here leaves a notification while ChatCube
        // is not in front, as a message would.
        if (e.errorText == "missed" && window_ && !window_->IsWindowFocused() && settings_.alertDesktop) {
            const UltraIMConversation* chat = conversations_ ? conversations_->Find(callContact_) : nullptr;
            alerts_->Notify(callContact_, name, why, chat ? chat->avatarPath : std::string());
            if (settings_.alertTaskbar) window_->RequestAttention(true);
        }
        // The share ends with the call; then no picture reaches the tiles.
        if (screenShare_) screenShare_->Stop();
        sharingScreen_ = false;
        remoteScreen_ = false;
        remotePictures_ = false;
        if (screenPicker_ && screenPickForShare_) screenPickForShare_ = false;     // picked too late: not shared
        UltraIM_SetCallVideoSinks(providerId_, callId_, nullptr, nullptr);
        remoteVideo_->ClearFrame();
        selfVideo_->ClearFrame();
        ShowCallPictures();
        callVideo_ = false;
        callId_.clear();
        callContact_.clear();
        if (app && callTimer_) app->StopTimer(callTimer_);
        callTimer_ = 0;
    }
    UpdateCallBar();
    UpdateHeader();
}

// ================================================================== settings

void ChatCubeWindow::OpenSettings(const std::string& page) {
    if (!settingsWindow_) {
        ChatCubeSettingsWindow::Hooks hooks;
        hooks.applied = [this]() { ApplySettings(); };
        hooks.cloud = cloud_;
        hooks.accounts = [this]() { return Accounts(); };
        hooks.myId = [this]() {
            UltraIMProviderInfo info;
            return UltraIM_GetProviderInfo(providerId_, info) ? info.localUserId : std::string();
        };
        hooks.copyMyId = [this]() { CopyMyId(); };
        hooks.sounds = sounds_.get();
        hooks.inCall = [this]() { return !callId_.empty(); };
        hooks.deviceNote = [this]() { return callDeviceNote_; };
        hooks.mediaPermission = [this](bool camera, std::function<void()> retry) {
            return HaveMediaPermission(camera, std::move(retry));
        };
        hooks.signOut = [this](const std::string& providerId) { SignOutOf(providerId); };
        hooks.fetchLastSeen = [this](std::function<void(bool, bool, bool)> onAnswer) {
            UltraIMProviderInfo info;
            if (!UltraIM_GetProviderInfo(providerId_, info) || info.connectionState != UltraIMConnectionState::Connected)
                return onAnswer(false, false, true);
            UltraIM_FetchAccountProfile(providerId_, [onAnswer](const UltraIMResult& r, const UltraIMAccountProfile& p) {
                onAnswer(r, p.lastSeenSupported, p.lastSeenShared);
            });
        };
        hooks.shareLastSeen = [this](bool shared, std::function<void(const std::string&)> onAnswer) {
            UltraIM_SetLastSeenShared(providerId_, shared, [onAnswer](const UltraIMResult& r) {
                onAnswer(r ? std::string() : r.message);
            });
        };
        hooks.blocked = [this](std::function<void(const std::string&, std::vector<ChatCubeSettingsWindow::Person>)> show) {
            UltraIM_FetchBlockedContacts(providerId_, [show](const UltraIMResult& r, const std::vector<UltraIMContact>& list) {
                std::vector<ChatCubeSettingsWindow::Person> people;
                for (const UltraIMContact& c : list) people.push_back({c.contactId, c.displayName});
                show(r ? std::string() : r.message, std::move(people));
            });
        };
        hooks.unblock = [this](const std::string& contactId, std::function<void(const std::string&)> done) {
            UltraIM_UnblockContact(providerId_, contactId,
                                   [done](const UltraIMResult& r) { done(r ? std::string() : r.message); });
        };
        // Networks > Devices: the ID's devices, and one more linked.
        hooks.devices = [this](std::function<void(const std::string&, std::vector<ChatCubeSettingsWindow::Device>,
                                                  UltraIMSignInProtection)> show) {
            UltraIMProviderInfo info;
            if (!UltraIM_GetProviderInfo(providerId_, info) || info.localUserId.empty())
                return show(Tr("Sign in to ChatCube first."), {}, UltraIMSignInProtection::DeviceKey);
            // (What it knows of the ID's devices is not the ID's list.)
            if (ownNotListed_) return show(NotListedText(), {}, UltraIMSignInProtection::DeviceKey);
            UltraIM_FetchDevices(providerId_, [this, show](const UltraIMResult& r, const std::vector<UltraIMDevice>& all) {
                std::vector<ChatCubeSettingsWindow::Device> devices;
                for (const UltraIMDevice& d : all)
                    devices.push_back({d.deviceId, d.name, d.isMain, d.isThisDevice, d.isOnline, d.addedMs,
                                       d.lastOnlineMs, d.isLoggedOut, d.keepsSpareKey});
                show(r ? std::string() : r.message, std::move(devices), UltraIM_GetSignInProtection(providerId_));
            });
        };
        hooks.renameDevice = [this](const std::string& deviceId, const std::string& name,
                                    std::function<void(const std::string&)> done) {
            UltraIM_RenameDevice(providerId_, deviceId, name,
                                 [done](const UltraIMResult& r) { done(r ? std::string() : r.message); });
        };
        hooks.joinDeviceLink = [this](const std::string& code, const std::string& password, const std::string& otpCode,
                                      std::function<void(const std::string&)> done) {
            UltraIMDeviceLinkRequest request;
            request.code = code;
            request.password = password;
            request.otpCode = otpCode;
            UltraIM_JoinDeviceLink(providerId_, request, [done](const UltraIMResult& r, const UltraIMDeviceLink&) {
                done(r ? std::string() : r.message);
            });
        };
        hooks.confirmDeviceLink = [this](bool yes, std::function<void(const std::string&)> done) {
            UltraIM_ConfirmDeviceLink(providerId_, yes,
                                      [done](const UltraIMResult& r) { done(r ? std::string() : r.message); });
        };
        hooks.deviceLink = [this]() { return UltraIM_GetDeviceLink(providerId_); };
        // A device taken out, and the spare key.
        const auto told = [](std::function<void(const std::string&)> done) {
            return [done](const UltraIMResult& r) { done(r ? std::string() : r.message); };
        };
        hooks.deviceSafety = [this]() { return UltraIM_GetDeviceSafety(providerId_); };
        hooks.historyState = [this]() { return UltraIM_GetHistoryState(providerId_); };
        hooks.requestHistory = [this, told](UltraIMHistoryScope scope, std::function<void(const std::string&)> done) {
            UltraIM_RequestHistory(providerId_, scope, told(done));
        };
        hooks.answerHistoryAsk = [this, told](const std::string& deviceId, bool allow,
                                              std::function<void(const std::string&)> done) {
            UltraIM_AnswerHistoryAsk(providerId_, deviceId, allow, told(done));
        };
        hooks.removeDevice = [this, told](const std::string& deviceId, bool erase,
                                          std::function<void(const std::string&)> done) {
            UltraIM_RemoveDevice(providerId_, deviceId, erase, told(done));
        };
        hooks.leaveDevice = [this, told](bool erase, std::function<void(const std::string&)> done) {
            UltraIM_LeaveDevice(providerId_, erase, told(done));
        };
        hooks.logOutDevice = [this](const std::string& deviceId, const std::string& code, UltraIMResultCallback done) {
            UltraIM_LogOutDevice(providerId_, deviceId, code, std::move(done));
        };
        hooks.startLogOutCode = [this](std::string& link) {
            const UltraIMResult r = UltraIM_StartLogOutCodeSetup(providerId_, link);
            return r ? std::string() : r.message;
        };
        hooks.finishLogOutCode = [this, told](const std::string& code, std::function<void(const std::string&)> done) {
            UltraIM_FinishLogOutCodeSetup(providerId_, code, told(done));
        };
        hooks.removeLogOutCode = [this, told](std::function<void(const std::string&)> done) {
            UltraIM_RemoveLogOutCode(providerId_, told(done));
        };
        hooks.letDeviceBackIn = [this, told](const std::string& deviceId,
                                             std::function<void(const std::string&)> done) {
            UltraIM_LetDeviceBackIn(providerId_, deviceId, told(done));
        };
        hooks.askBackIn = [this](const std::string& code, UltraIMResultCallback done) {
            UltraIM_AskBackIn(providerId_, code, std::move(done));
        };
        hooks.makeSpareKey = [this](const std::string& deviceId,
                                    std::function<void(const std::string&, std::vector<std::string>)> done) {
            UltraIM_MakeSpareKey(providerId_, deviceId,
                                 [done](const UltraIMResult& r, const std::vector<std::string>& words) {
                done(r ? std::string() : r.message, words);
            });
        };
        hooks.giveSpareKey = [this, told](const std::string& typed, std::function<void(const std::string&)> done) {
            UltraIM_GiveSpareKey(providerId_, typed, told(done));
        };
        hooks.becomeMainDevice = [this, told](const std::string& typed, std::function<void(const std::string&)> done) {
            UltraIM_BecomeMainDevice(providerId_, typed, told(done));
        };
        hooks.deleteSpareKey = [this, told](std::function<void(const std::string&)> done) {
            UltraIM_DeleteSpareKey(providerId_, told(done));
        };
        hooks.deleteId = [this](const std::string& code, UltraIMResultCallback done) {
            // Done, it is OnAccountGone that says so (the first page again).
            deletingId_ = true;
            UltraIM_DeleteAccount(providerId_, code, [this, done](const UltraIMResult& r) {
                if (!r) deletingId_ = false;
                if (done) done(r);
            });
        };
        hooks.openLink = [this](const std::string& url) { OpenLink(url); };
        hooks.translation = translation_.get();
        settingsWindow_ = std::make_unique<ChatCubeSettingsWindow>(settings_, version_, dataFolder_, std::move(hooks));
    }
    settingsWindow_->Show(window_.get(), page);
}

void ChatCubeWindow::ApplyLook() {
    RestyleForLook();
    UpdateHeader();
    ColourNetworkRows();
    if (conversationList_) conversationList_->RequestRedraw();
    if (messageList_) messageList_->RequestRedraw();
    if (window_) window_->RequestRedraw();
}

void ChatCubeWindow::UpdateComposerPlaceholder() {
    if (!input_) return;
    if (!activeConversation_.empty() && !WhyNoChat(activeProvider_).empty()) {
        input_->SetPlaceholder(Tr("Confirm your e-mail address to write"));
        return;
    }
    // A phone's keyboard has no Shift+Enter to tell of: the button sends.
    if (compact_) input_->SetPlaceholder(Tr("Message"));
    else input_->SetPlaceholder(settings_.ctrlEnterSends
                                    ? Tr("Message\xE2\x80\xA6  (Ctrl+Enter sends, Enter for a new line)")
                                    : Tr("Message\xE2\x80\xA6  (Enter sends, Shift+Enter for a new line)"));
}

void ChatCubeWindow::ApplySettings() {
    // The look: built again when the Settings window changed it.
    if (SetLookChoice(settings_.look))
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->ApplyThemePolicy();
    // The send key, in the field's hint and on the send button.
    UpdateComposerPlaceholder();
    if (send_) UpdateAttachmentStrip();     // the button's tooltip names the key
    ApplyFeatureIcons();                    // Display > Feature icons
    if (cloud_) cloud_->SetChoices({settings_.cloudFiles, settings_.cloudDeleteAfterDays});     // Networks > Cloud storage
    // Messages > Formatting: the bubbles measured and painted again.
    if (bubbles_) {
        bubbles_->SetMarkdown(settings_.showMarkdown);
        if (messageList_) messageList_->RequestRedraw();
    }
    // Handling > Translation: off, or into another language now - what is
    // shown goes, and off the models leave the memory.
    const std::string into = settings_.translateMessages ? Translation::Target(settings_.translateInto) : "";
    if (translation_ && into != translatedInto_) {
        translation_->HideAll();
        if (into.empty()) translation_->Rest();
    }
    translatedInto_ = into;
    // Typing: nothing more goes out, and what was shown goes.
    if (!settings_.sendTyping && !activeConversation_.empty() && lastTypingSentMs_ != 0) {
        lastTypingSentMs_ = 0;
        UltraIM_SetTyping(activeProvider_, activeConversation_, false);
    }
    if (!settings_.showTyping && !typing_.empty()) {
        const auto shown = typing_;
        typing_.clear();
        for (const auto& conversation : shown) conversations_->SetTyping(conversation.first, std::string());
        UpdateHeader();
    }
    // The people on this network: listed again, or put away.
    if (nearbyBox_) {
        if (settings_.showNearby) {
            if (!nearbyShown_ && chatView_ && chatView_->IsVisible()) RefreshNearby();
        } else {
            nearbyShown_ = false;
            ApplySidebarPage();
        }
    }
    // Calls and sounds: the devices and each event's sound, from now on.
    ApplyCallSettings();
    // Times and dates: the lists written again, the date lines of the open
    // conversation with them.
    SetDateTimeStyle(settings_.clock24, settings_.dateStyle);
    if (messages_ && !activeConversation_.empty()) {
        std::vector<UltraIMMessage> shown;
        for (const MessageRow& row : messages_->Rows()) {
            if (row.kind == MessageRow::Kind::Message) shown.push_back(row.message);
        }
        messages_->SetMessages(shown);
        if (messageList_) {
            messageList_->InvalidateRowHeights();
            messageList_->RequestRedraw();
        }
    }
    if (conversationList_) conversationList_->RequestRedraw();
    // Handling > Video previews: the open chat's videos without a picture
    // asked for again under the new choice (those already asked stay so).
    if (messages_ && !activeConversation_.empty() && settings_.videoPreviews != VideoPreviews::Off) {
        std::vector<UltraIMMessage> videos;
        for (const MessageRow& row : messages_->Rows()) {
            if (row.kind == MessageRow::Kind::Message && row.message.type == UltraIMMessageType::Video)
                videos.push_back(row.message);
        }
        for (const UltraIMMessage& m : videos) EnsureVideoPreview(m);
    }
    // The taskbar's number, on or off (Messages > New messages).
    UpdateUnreadSignals();
    if (window_) window_->RequestRedraw();
}

std::vector<ChatCubeSettingsWindow::Account> ChatCubeWindow::Accounts() const {
    std::vector<ChatCubeSettingsWindow::Account> accounts;
    const std::pair<std::string, const char*> networks[] = {
        {providerId_, "ChatCube Direct"}, {matrixProviderId_, "Matrix"}, {telegramProviderId_, "Telegram"},
        {mastodonProviderId_, "Mastodon"}, {mattermost_.providerId, "Mattermost"}, {zulip_.providerId, "Zulip"},
        {signalProviderId_, "Signal"}, {xmpp_.providerId, "XMPP"}, {irc_.providerId, "IRC"}};
    for (const auto& [id, name] : networks) {
        ChatCubeSettingsWindow::Account account;
        account.providerId = id;
        account.name = name;
        UltraIMProviderInfo info;
        if (!UltraIM_GetProviderInfo(id, info)) {
            account.state = Tr("Not in this ChatCube: its module was not found (Plugins/UltraIM).");
            accounts.push_back(account);
            continue;
        }
        const bool direct = id == providerId_;
        switch (info.connectionState) {
            case UltraIMConnectionState::Connected:
                account.state = direct ? Tr("Connected.") : TrF("Signed in as {0}.", info.localUserId);
                account.canSignOut = !direct;
                break;
            case UltraIMConnectionState::Connecting:
                account.state = Tr("Signing in\xE2\x80\xA6");
                account.canSignOut = !direct;
                break;
            case UltraIMConnectionState::Reconnecting:
                account.state = Tr("The connection was lost - reconnecting\xE2\x80\xA6");
                account.canSignOut = !direct && !info.localUserId.empty();
                break;
            case UltraIMConnectionState::Error:
                account.state = Tr("Not connected: the last attempt failed.");
                account.canSignOut = !direct && info.hasStoredSession;
                break;
            case UltraIMConnectionState::Disconnected:
                account.state = direct ? Tr("Not connected.") : Tr("Not signed in.");
                break;
        }
        if (!info.version.empty()) account.state += "  " + TrF("Module {0}.", info.version);
        accounts.push_back(account);
    }
    return accounts;
}

void ChatCubeWindow::SignOutOf(const std::string& providerId) {
    if (providerId == providerId_) return;      // a ChatCube ID has nothing to sign out of
    // Its chats leave the disk with it (ProviderOf still knows them here).
    ForgetKeptOf(providerId);
    UltraIM_SignOut(providerId);
    // Its conversations leave the list, the open one with them.
    std::vector<std::string> gone;
    for (const UltraIMConversation& c : conversations_->Conversations()) {
        if (c.providerId == providerId) gone.push_back(c.conversationId);
    }
    for (const std::string& id : gone) conversations_->Remove(id);
    if (activeProvider_ == providerId && !activeConversation_.empty()) CloseConversationView();
    for (const std::string& id : gone) DropDraft(id);
    // Its sign-in, if that was open, and its row go too; "Add messenger"
    // has it again.
    HideAccountForm(providerId);
    SetProviderStatus(providerId, Tr("signed out"));
    UpdateNetworkRows();
    if (conversationList_) conversationList_->RequestRedraw();
    if (window_) window_->RequestRedraw();
}

// =================================================================== UltraIM

void ChatCubeWindow::OnEvent(const UltraIMEvent& e) {
    if (e.providerId != providerId_ && e.providerId != matrixProviderId_ && e.providerId != telegramProviderId_ &&
        e.providerId != mastodonProviderId_ && e.providerId != signalProviderId_ && !AccountFormOf(e.providerId))
        return;
    // A network connected or gone: its row above the chat list, and what
    // "Add messenger" still offers.
    if (e.type == UltraIMEventType::ConnectionStateChange) {
        UpdateNetworkRows();
        // Edit profile, when open, reads again what the relay says.
        if (e.providerId == providerId_) profileWindow_->ConnectionChanged();
        // Another messenger is there while ChatCube still connects: its
        // chats are not kept waiting.
        else if (e.connectionState == UltraIMConnectionState::Connected && ownOpen_ && connectingPage_->IsVisible())
            ShowChatsMeanwhile();
    }
    if (OnAccountEvent(e) || OnSignalEvent(e)) return;
    const bool matrix = e.providerId == matrixProviderId_;
    const bool mastodon = e.providerId == mastodonProviderId_;
    const bool telegram = e.providerId == telegramProviderId_;
    UpdateKept(e);
    switch (e.type) {
        case UltraIMEventType::MessageReceive:
            // The chime and the notification once the message is on the
            // screen, never before it: posted, they come in the loop's next
            // turn - after this turn has drawn the window, with the message
            // in it and whatever else the network brought with it.
            OnUI([this, e]() { AlertNewMessage(e); });
            // Their message is here: they are no longer typing it.
            SetTyping(e.conversationId, e.message.senderId.empty() ? e.contactId : e.message.senderId, false);
            if (e.conversationId == activeConversation_) {
                // While a search shows its matches, only what matches joins them.
                UltraIMMessageSearch shown;
                shown.text = searchText_;
                shown.kind = shownKind_;
                const int rowsBefore = messages_->GetRowCount();
                if ((searchText_.empty() && shownKind_ == UltraIMSearchKind::AnyKind) ||
                    UltraIM_MessageMatchesSearch(e.message, shown))
                    messages_->Upsert(e.message);
                if (!e.message.replyTo.messageId.empty()) FindQuoted();
                EnsureVideoPreview(e.message);
                FollowNewMessage(messages_->GetRowCount() > rowsBefore);
                // Read only when it is in sight: not while a compact window
                // shows the list (opening it again marks it read), nor while
                // the chat is scrolled up (scrolling down to it marks it read).
                if ((!compact_ || compactShowsChat_) && followEnd_) UltraIM_MarkRead(e.providerId, activeConversation_);
                UpdateHeader();
            }
            break;
        case UltraIMEventType::MessageDelivered:
            if (e.conversationId == activeConversation_) {
                messages_->UpdateStatus(e.message.clientMessageId, e.deliveryStatus);
                // A bar that never moved (a network that reports no progress)
                // goes once the message has gone; one that moves stays until 100 %.
                const MessageListModel::Transfer* transfer = messages_->TransferOf(e.message.clientMessageId);
                if (transfer && transfer->done == 0 && e.deliveryStatus != UltraIMDeliveryStatus::Sending)
                    messages_->ClearTransfer(e.message.clientMessageId);
            }
            if (e.deliveryStatus == UltraIMDeliveryStatus::Failed) {
                NoteSendFailure(e.message.clientMessageId, e.providerId, e.conversationId, e.errorText);
                SetStatus(e.errorText.empty() ? Tr("A message could not be sent - click it for the details.")
                                              : TrF("Not sent: {0} - click the message for the details.", e.errorText));
            }
            break;
        case UltraIMEventType::ConversationUpdate: {
            fillingList_ = true;
            UltraIMConversation c = e.conversation;
            // Open and at its newest message: read as it arrives. Scrolled
            // up, what came meanwhile stays unread until scrolled down to.
            if (c.conversationId == activeConversation_ && followEnd_) c.unreadCount = 0;
            conversations_->Upsert(c);
            SelectActiveRow();
            fillingList_ = false;
            if (c.conversationId == activeConversation_) UpdateHeader();
            // Someone's picture may have changed: the group open shows it
            // beside their messages (senderPicture).
            if (!c.isGroup && messageList_ && messages_->IsGroup()) messageList_->RequestRedraw();
            if (c.isGroup) {
                UltraIMConversation shown = c;
                if (shown.providerId.empty()) shown.providerId = e.providerId;
                groupWindow_->Update(shown);
            } else if (const UltraIMConversation* known = conversations_->Find(c.conversationId)) {
                // As the list has it: an update without a presence keeps the one known.
                userWindow_->Update(*known);
            }
            break;
        }
        case UltraIMEventType::ConversationRemove: {
            conversations_->Remove(e.conversationId);
            groupWindow_->Removed(e.conversationId);
            userWindow_->Removed(e.conversationId);
            if (e.conversationId != activeConversation_) DropDraft(e.conversationId);    // the open one's: CloseConversationView
            // A public group left is one to join again.
            if (e.providerId == providerId_ && e.conversationId.rfind("group:", 0) == 0) RefreshPublicGroups();
            // Its marks go with it.
            const std::string key = e.providerId + "/" + e.conversationId;
            if (marks_.pinned.erase(key) + marks_.unread.erase(key) + marks_.muted.erase(key) > 0) {
                marks_.Save();
                ApplyMarks();
            }
            if (e.conversationId == activeConversation_) CloseConversationView();
            break;
        }
        case UltraIMEventType::PresenceChange:
            conversations_->SetPresence(e.contactId, e.presence, e.lastSeenMs);
            if (const UltraIMConversation* known = conversations_->Find(e.conversationId)) userWindow_->Update(*known);
            if (e.conversationId == activeConversation_) UpdateHeader();
            break;
        case UltraIMEventType::TypingChange:
            if (!settings_.showTyping) break;
            SetTyping(e.conversationId, e.contactId, e.isTyping);
            break;
        case UltraIMEventType::MessageUpdate:
            // An edit, or an attachment's picture that has arrived - of a
            // message that is shown (one further back than the history
            // fetched is not appended to the end).
            if (e.conversationId == activeConversation_ && messages_->Contains(e.message.clientMessageId)) {
                // The provider's copy has no picture we made for it: keep ours.
                UltraIMMessage update = e.message;
                const UltraIMMessage* shown = messages_->FindMessage(update.clientMessageId);
                if (shown && update.attachment.thumbnailPath.empty() && !shown->attachment.thumbnailPath.empty()) {
                    update.attachment.thumbnailPath = shown->attachment.thumbnailPath;
                    if (update.attachment.width <= 0) update.attachment.width = shown->attachment.width;
                    if (update.attachment.height <= 0) update.attachment.height = shown->attachment.height;
                    if (update.attachment.durationSeconds <= 0)
                        update.attachment.durationSeconds = shown->attachment.durationSeconds;
                }
                // Our own picture stays the size it is shown in: a provider may know only its preview's.
                if (shown && shown->isOwn && update.type == UltraIMMessageType::Image &&
                    !shown->attachment.localPath.empty() &&
                    update.attachment.localPath == shown->attachment.localPath) {
                    update.attachment.width = shown->attachment.width;
                    update.attachment.height = shown->attachment.height;
                }
                messages_->Upsert(update);
                EnsureVideoPreview(update);
                messageWindow_->Update(update);
            }
            break;
        case UltraIMEventType::MessageEditFailed:
            // New words that did not get there: the ones the others have, again.
            if (e.conversationId == activeConversation_) {
                const UltraIMMessage* shown = messages_->FindMessage(e.message.clientMessageId);
                if (!shown) shown = messages_->FindMessage(e.message.messageId);
                if (shown) {
                    UltraIMMessage before = *shown;
                    before.text = e.message.text;
                    before.isEdited = e.message.isEdited;
                    messages_->Upsert(before);
                    messageWindow_->Update(before);
                }
            }
            SetStatus(TrF("Could not change the message: {0}", e.errorText));
            break;
        case UltraIMEventType::TransferProgress:
            // A file on its way: its bubble's bar, gone once it is all there.
            if (e.conversationId != activeConversation_) break;
            if (e.totalBytes <= 0 || e.transferredBytes >= e.totalBytes)
                messages_->ClearTransfer(e.message.clientMessageId);
            else
                messages_->SetTransfer(e.message.clientMessageId, {e.transferredBytes, e.totalBytes, e.isUpload});
            break;
        case UltraIMEventType::MessageDelete:
            if (e.conversationId == activeConversation_) messages_->Remove(e.message.messageId);
            messageWindow_->Removed(e.message.messageId);
            break;
        case UltraIMEventType::ConnectionStateChange:
            if (settingsWindow_) settingsWindow_->RefreshAccounts();
            if (telegram) {
                if (e.connectionState == UltraIMConnectionState::Connected) {
                    SetProviderStatus(telegramProviderId_, Tr("signed in"));
                    // Signed in - also by the phone that scanned the QR
                    // code, which answers no SignIn of ours (the one that
                    // asked for the code was answered with it): the form has
                    // done its work, and the link, which held the sign-in
                    // token, goes.
                    telegramQr_->SetContent(std::string());
                    telegramCode_->SetText("");
                    telegramPassword_->SetText("");
                    UpdateTelegramForm();
                    HideAccountForm(telegramProviderId_);
                    RefreshConversations();
                } else if (e.connectionState == UltraIMConnectionState::Error) {
                    SetProviderStatus(telegramProviderId_, e.errorText);
                    telegramNext_->SetDisabled(false);
                    telegramQrButton_->SetDisabled(false);
                } else if (e.connectionState == UltraIMConnectionState::Reconnecting) {
                    SetProviderStatus(telegramProviderId_, e.errorText.empty() ? Tr("reconnecting\xE2\x80\xA6") : e.errorText);
                } else if (e.connectionState == UltraIMConnectionState::Connecting) {
                    // What TDLib is doing while the sign-in waits on it.
                    SetProviderStatus(telegramProviderId_, (e.errorText.empty() ? Tr("signing in") : e.errorText) + "\xE2\x80\xA6");
                } else if (e.connectionState == UltraIMConnectionState::Disconnected) {
                    SetProviderStatus(telegramProviderId_, Tr("signed out"));
                }
                break;
            }
            if (mastodon) {
                if (e.connectionState == UltraIMConnectionState::Connected) {
                    UltraIMProviderInfo info;
                    UltraIM_GetProviderInfo(mastodonProviderId_, info);
                    SetProviderStatus(mastodonProviderId_, TrF("signed in as {0}", info.localUserId));
                    RefreshConversations();
                } else if (e.connectionState == UltraIMConnectionState::Error) {
                    SetProviderStatus(mastodonProviderId_, e.errorText);
                    mastodonSignIn_->SetDisabled(false);
                } else if (e.connectionState == UltraIMConnectionState::Connecting) {
                    SetProviderStatus(mastodonProviderId_, Tr("signing in\xE2\x80\xA6"));
                } else if (e.connectionState == UltraIMConnectionState::Disconnected) {
                    SetProviderStatus(mastodonProviderId_, Tr("signed out"));
                }
                break;
            }
            if (matrix) {
                // Matrix speaks for itself on the status line, Direct below.
                if (e.connectionState == UltraIMConnectionState::Connected) {
                    UltraIMProviderInfo info;
                    UltraIM_GetProviderInfo(matrixProviderId_, info);
                    SetProviderStatus(matrixProviderId_, TrF("signed in as {0}", info.localUserId));
                    RefreshConversations();
                } else if (e.connectionState == UltraIMConnectionState::Error) {
                    SetProviderStatus(matrixProviderId_, e.errorText);
                } else if (e.connectionState == UltraIMConnectionState::Reconnecting) {
                    SetProviderStatus(matrixProviderId_, Tr("connection lost - reconnecting\xE2\x80\xA6"));
                } else if (e.connectionState == UltraIMConnectionState::Connecting) {
                    SetProviderStatus(matrixProviderId_, Tr("signing in\xE2\x80\xA6"));
                } else if (e.connectionState == UltraIMConnectionState::Disconnected) {
                    SetProviderStatus(matrixProviderId_, Tr("signed out"));
                }
                break;
            }
            switch (e.connectionState) {
                case UltraIMConnectionState::Connected:
                    SetProviderStatus(providerId_, Tr("connected"));
                    // Not by a sign-in of ours, which says so itself: let in
                    // again after it was not (a device that was logged out).
                    if (ownOpen_ && !signingIn_) OnOwnConnected();
                    break;
                case UltraIMConnectionState::Connecting:
                    SetProviderStatus(providerId_, Tr("connecting\xE2\x80\xA6"));
                    if (hasIdentity_ && signingIn_) OnOwnOpened();
                    break;
                case UltraIMConnectionState::Reconnecting:
                    ownProblem_.clear();
                    SetProviderStatus(providerId_, Tr("connection lost - reconnecting\xE2\x80\xA6"));
                    break;
                case UltraIMConnectionState::Error:
                    SetProviderStatus(providerId_, TrF("error: {0}", e.errorText));
                    SetSignInStatus(e.errorText);
                    // The provider's own word, no sign-in of ours failed: it
                    // goes on asking by itself.
                    if (ownOpen_ && !signingIn_) OnOwnFailed(e.errorText);
                    break;
                case UltraIMConnectionState::Disconnected:
                    // (A sign-in under way is answered no more.)
                    signingIn_ = false;
                    ownOnline_ = false;
                    SetProviderStatus(providerId_, Tr("signed out"));
                    break;
            }
            UpdateHeader();         // whether a call can be placed follows the connection
            // (Connected, on a device that was linked just now: whether its chats are to be copied to it.)
            if (e.connectionState == UltraIMConnectionState::Connected) AskForHistory();
            break;
        case UltraIMEventType::CallReceive:
        case UltraIMEventType::CallStateChange:
        case UltraIMEventType::CallMediaChange:
            OnCallEvent(e);
            break;
        case UltraIMEventType::NearbyChange:
            RefreshNearby();
            break;
        case UltraIMEventType::DeviceLinkChange:
            if (e.providerId == providerId_) OnDeviceLink(e.deviceLink);
            break;
        case UltraIMEventType::DevicesChange:
            if (e.providerId == providerId_) OnDevicesChanged(e.contactId, e.errorText);
            break;
        case UltraIMEventType::HistoryChange:
            if (e.providerId == providerId_) OnHistoryChanged(e.conversationId);
            break;
        case UltraIMEventType::AccountGone:
            if (e.providerId == providerId_) OnAccountGone(e.errorText);
            break;
        case UltraIMEventType::ProfileChange:
            if (e.providerId == providerId_) OnProfileChanged();
            break;
        case UltraIMEventType::AuthStepChange:
            if (telegram) UpdateTelegramForm();
            if (mastodon && e.authStep == UltraIMAuthStep::Browser && !e.errorText.empty()) {
                // The server's own page: the password is typed there, not here.
                OpenURL(e.errorText);
                SetProviderStatus(mastodonProviderId_, Tr("continue in the browser\xE2\x80\xA6"));
            }
            break;
        case UltraIMEventType::AuthRequire:
            // Another messenger's session: the status line says so, and
            // "Add messenger" has the network again.
            if (telegram || mastodon || matrix) {
                SetProviderStatus(e.providerId, Tr("the session ended - sign in again"));
                if (telegram) UpdateTelegramForm();
                UpdateNetworkRows();
                break;
            }
            SetSignInStatus(Tr("The connection ended - sign in again."));
            if (ownOpen_) {
                OnOwnFailed(Tr("The connection ended - sign in again."));
                ScheduleOwnRetry();
            } else if (hasIdentity_) {
                ShowConnectingPage(true);
            } else if (!WithoutId()) {
                ShowSignInPage();
            }
            break;
        default:
            break;
    }
    // The chat list changed: the messengers' rows count their new messages again.
    if (e.type == UltraIMEventType::MessageReceive || e.type == UltraIMEventType::ConversationUpdate ||
        e.type == UltraIMEventType::ConversationRemove) {
        UpdateNetworkStats();
        UpdateUnreadSignals();
    }
}

void ChatCubeWindow::AlertNewMessage(const UltraIMEvent& e) {
    const UltraIMMessage& m = e.message;
    if (!window_ || m.isOwn || m.type == UltraIMMessageType::SystemEvent) return;
    // Only what is new now: catching up at the start brings older messages
    // this way too, and those the chat list counts without a sound.
    constexpr int64_t kNewForMs = 5 * 60 * 1000;
    if (m.timestampMs > 0 && NowMs() - m.timestampMs > kNewForMs) return;
    // Once per message: a network may tell of it twice.
    const std::string id = e.providerId + "/" + (m.messageId.empty() ? m.clientMessageId : m.messageId);
    if (!alerted_.insert(id).second) return;
    if (alerted_.size() > 500) alerted_.clear();
    // A muted chat announces nothing; nor does anything during a call (one
    // ringing too) - no chime in the headset, no notification over the
    // video. The list and the count still show it.
    if (marks_.muted.count(e.providerId + "/" + e.conversationId)) return;
    if (!callId_.empty()) return;
    const bool inFront = window_->IsWindowFocused();
    // In front, in that chat: the person sees it come.
    if (inFront && e.conversationId == activeConversation_) return;
    sounds_->Play(SoundEvent::MessageIn);   // nothing when it is set to no sound
    if (inFront) return;
    if (settings_.alertTaskbar) window_->RequestAttention(true);
    if (!settings_.alertDesktop) return;
    // Who, and where: the person, or the person in the group.
    const UltraIMConversation* chat = conversations_ ? conversations_->Find(e.conversationId) : nullptr;
    const std::string sender = !m.senderName.empty() ? m.senderName
                               : chat && !chat->isGroup && !chat->title.empty() ? chat->title
                                                                                : m.senderId;
    std::string summary = sender;
    if (chat && chat->isGroup && !chat->title.empty()) summary = TrF("{0} in {1}", sender, chat->title);
    std::string body = m.text;
    if (body.empty()) {
        switch (m.type) {
            case UltraIMMessageType::Image:   body = Tr("A picture"); break;
            case UltraIMMessageType::Video:   body = Tr("A video"); break;
            case UltraIMMessageType::Sticker: body = Tr("A sticker"); break;
            case UltraIMMessageType::Audio:
                body = m.attachment.fileName.empty() ? Tr("A voice message") : TrF("A song: {0}", m.attachment.fileName);
                break;
            case UltraIMMessageType::File:    body = TrF("A file: {0}", m.attachment.fileName); break;
            default: break;
        }
    }
    // A long message: its start, cut between characters.
    constexpr size_t kBodyBytes = 240;
    if (body.size() > kBodyBytes) {
        size_t cut = kBodyBytes;
        while (cut > 0 && (static_cast<unsigned char>(body[cut]) & 0xC0) == 0x80) --cut;
        body = body.substr(0, cut) + "\xE2\x80\xA6";
    }
    const std::string icon = !m.senderAvatarPath.empty() ? m.senderAvatarPath
                             : chat ? chat->avatarPath : std::string();
    alerts_->Notify(e.conversationId, summary, body, icon);
}

void ChatCubeWindow::UpdateUnreadSignals() {
    if (!window_ || !conversations_) return;
    int unread = 0;
    if (settings_.alertTaskbar)
        for (const UltraIMConversation& c : conversations_->All())
            if (!conversations_->IsMuted(c)) unread += std::max(0, c.unreadCount);
    if (unread == unreadShown_) return;
    unreadShown_ = unread;
    window_->SetBadgeCount(unread);
    // Nothing left to read: the taskbar stops asking.
    if (unread == 0) window_->RequestAttention(false);
    // The title too: every panel shows it, and a Linux panel without the
    // launcher API (SetBadgeCount there) shows no number on the icon.
    const std::string title = "ChatCube " + version_;
    window_->SetWindowTitle(unread > 0 ? "(" + std::to_string(unread) + ") " + title : title);
    // And for UltraDesktop, on every system: its Chat item on the info
    // panel and ChatCube's buttons on the taskbar read it.
    UltraCanvasDesktopShell::PublishNotice(kDesktopNoticeName, unread);
}

} // namespace ChatCube
