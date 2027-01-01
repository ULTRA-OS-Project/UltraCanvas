// Apps/ChatCube/ui/ChatCubeSettingsWindow.cpp
// ChatCube's settings window: a tree of sections and pages on the left, the
// chosen page on the right, the page's "Restore defaults" and Close at the
// foot - the layout of UltraFiler's settings window, in ChatCube's colours.
//
// Pages: General > Startup (ChatCube started by hand, or when the computer
// starts - an entry in the computer's own startup list, UltraCanvasLaunchAtLogin),
// Appearance > Look (system, light or dark, at once), Appearance >
// Time & date (a 24- or 12-hour clock; the date as day.month.year,
// year-month-day or month/day/year), Display > Mouse pointer magnification
// glass (the glass of the screenshot's selection: shown or not, 2x to 6x,
// its size), Messages > Sending (Enter or Ctrl+Enter
// sends), Messages > Typing (whether the other side is told I am typing, and
// whether I see when they are), Handling > Transfer images (a picture sent as
// an optimized copy without asking, after asking with both sizes shown, or
// always as the original file), Handling > Video previews (a video without
// a preview picture fetched in the background for one: never, up to 10 MB,
// up to 50 MB or always), Handling > Translation (messages translated on this
// device, and the languages for it), Networks > Accounts (each network's state,
// my ChatCube ID to copy, signing out of Matrix and Telegram), Networks >
// Local network (whether the people found on this network are listed in the
// sidebar), Networks > Relay (the relay server ChatCube Direct signs in
// through, ULTRA OS's own by default), Extras > Data folder (where ChatCube keeps its identity, its
// history and its settings, to open or copy) and Extras > About.
//
// Version: 0.21.0 - Networks > Devices: a device that asks for the earlier chats says so in its row, and its menu
//                   takes the owner's word; the history line says when another device asks its owner, or said no
// Version: 0.20.2 - Handling > Translation: a long language name takes two lines
// Version: 0.20.1 - Handling > Translation: English is in the list too, as Loaded; the switch says Translate messages,
//                   and Download turns it on
// Version: 0.20.0 - Extras > Delete my ID; Extras > About opens the terms of service and the privacy declaration
// Version: 0.19.1 - Calls and sounds > Devices says when a call going on could not open a device chosen, and
//                   what it uses instead (ShowDeviceNote); the tests find a device by its name once its id changed
// Version: 0.19.0 - Calls and sounds: Devices (the microphone, the speaker, where the ring plays, the camera),
//                   Test (five seconds of the microphone played back, the speaker, the camera's picture),
//                   Incoming calls (to the front, a notification) and Sounds (each event's: ChatCube's, none,
//                   or a file); Messages > New messages' sound switch is the Sounds page's choice
// Version: 0.18.1 - Networks > Devices: says when the e-mail whose link logs a device out, or lets this one back
//                   in, could not be sent, and that it is being sent
// Version: 0.18.0 - Networks > Cloud storage: signing in to the ULTRA OS Cloud, what ChatCube keeps there, and
//                   whether files over 64 MB go through it
// Version: 0.17.0 - Networks > Devices: this device's menu copies the earlier chats from another device, and a
//                   line says where that stands
// Version: 0.16.0 - Handling > Translation: Translate in a message's menu, off until turned on; the language
//                   it translates into; the languages on this device, each downloaded or removed by a click
// Version: 0.15.0 - Networks > Devices: what confirms a logout - the e-mailed link, or the code of an authenticator
//                   the main device sets up there; Log out now and Ask to be let back in ask for the code then
// Version: 0.14.1 - Networks > Devices: a linked device calls and makes groups now, and the note says so
// Version: 0.14.0 - Handling > Copy messages: whether Copy chooses several messages before it copies - from
//                   the bar over a message, from its menu
// Version: 0.13.0 - Networks > Devices: each device has a menu - rename, remove, sign out of this device, log
//                   out now, let back in, keep a spare key, make this the main device; this device's name is
//                   asked for in a dialog
// Version: 0.12.0 - Networks > Devices: the devices of the ChatCube ID, this device's name, and one more
//                   linked by its pairing code and the number both show
// Version: 0.12.0 - Messages > Formatting: messages written in Markdown shown formatted, or as written
// Version: 0.11.0 - Messages > Blocked people: who is blocked, each with Unblock
// Version: 0.10.0 - Messages > Last online: whether others see when the owner was last online - the relay's to
//                  keep, so asked of it when the page is shown and changed there (FillLastSeen, ShareLastSeen)
// Version: 0.9.0 - Handling > Video previews: a video that came without a preview picture fetched in
//                  the background for one - never, up to 10 MB, up to 50 MB or always
// Version: 0.8.1 - Messages > New messages: on Linux the number is on ChatCube's icon in the panel or dock
// Version: 0.8.0 - a narrow window (a phone): the pages' list fills it, a page opens in its place
//                   under a way back, the texts and controls as wide as the window has room for;
//                   General > Startup and the magnification glass not offered on a phone
// Version: 0.7.0 - Handling > Transfer images: optimize without asking, ask with the sizes, or always
//                  the original file
// Version: 0.6.1 - Messages > New messages says that a call and a muted chat announce nothing
// Version: 0.6.0 - Messages > New messages: the chime, the notification on the desktop, the taskbar
// Version: 0.5.2 - Display > Mouse pointer magnification glass: the glass of the screenshot's
//                  selection - shown or not, 2x to 6x, its size
//                  (the tree is 280 wide for the page's name, the window 820); the overview
//                  names it under Display
// Version: 0.5.1 - General > Startup: manually, or when the computer starts (in the background)
// Version: 0.4.8 - the XMPP note: TLS on its own, WebSocket only where that is all
// Version: 0.4.7 - a note on the IRC account
// Version: 0.4.6 - a note on the XMPP account
// Version: 0.4.5 - a note on the Signal account (signal-cli)
// Version: 0.4.4 - a note on the Mattermost and Zulip accounts
// Version: 0.4.3 - Mastodon in the notes on accounts, the data folder and the networks
// Version: 0.5.0 - Display > Feature icons: where each icon around the message field is - in the
//                  field, behind the + button, or not shown
// Version: 0.4.2 - the look follows a change while open (OnLook): a choice on the Look page shows at once
// Version: 0.4.1 - every text a person reads through Tr (UltraLocalisation)
// Version: 0.4.0 - Networks > Relay: the relay server, no longer asked on the sign-in page
// Version: 0.3.0 - Appearance > Look: System beside Light and Dark
// Version: 0.2.0 - Networks > Proxy: the proxy Matrix and the relay are
//                  reached through, shared by every ULTRA OS application
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeSettingsWindow.h"
#include "ChatCubeCallDevices.h"
#include "ChatCubeControls.h"         // the checkbox, a choice
#include "ChatCubeFit.h"
#include "ChatCubeLegalWindow.h"      // the terms, the privacy declaration
#include "ChatCubeSounds.h"
#include "ChatCubeTheme.h"
#include "ChatCubeTranslation.h"
#include "ChatCubeViews.h"      // GroupUserId, FormatSize

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"       // the microphone test reports on the UI thread
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"        // a sound file chosen
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasLaunchAtLogin.h"     // General > Startup
#include "UltraCanvasMenu.h"              // a device's actions
#include "UltraCanvasModalDialog.h"       // a name, a passphrase typed
#include "UltraCanvasProxySettingsDialog.h"   // the shared Proxy page
#include "UltraCanvasRadio.h"
#include "UltraCanvasScreenAreaPicker.h"      // the magnification glass's limits
#include "UltraCanvasSlider.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVideoTile.h"         // the camera's picture
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"   // how loud the microphone is
#include "Plugins/QRCode/UltraCanvasQRCode.h"   // the authenticator that confirms a logout

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <utility>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

// ----- one type scale for the whole window, as in UltraFiler's -----
constexpr float kTitleFontSize = 15.0f;   // the page's title (bold)
constexpr float kTextFontSize  = 10.0f;   // captions, choices, buttons
constexpr float kNoteFontSize  = 9.0f;    // the notes at the foot
constexpr float kTreeFontSize  = 9.5f;

// The window is 820 wide and the tree takes 280 (its longest page name,
// "Mouse pointer magnification glass", has to fit), so a page has 540; with
// its padding that leaves 500 for content. Texts wrap at a fixed width:
// content measuring needs a render context, which the window does not have
// while it is first laid out.
constexpr int kWindowWidth   = 820;
constexpr int kWindowHeight  = 540;
constexpr int kTreeWidth     = 280;
constexpr int kPagePadding   = 20;
constexpr int kTextWidth     = 460;
constexpr int kNoteWidth     = 440;
constexpr int kControlHeight = 24;
// Narrower than this (a phone, a window made narrow): the list of pages and
// a page take turns, each across the window (ApplyNarrow).
constexpr int kNarrowWidth   = 640;
constexpr int kNarrowRow     = 44;      // a page's row in the list there, a finger's
constexpr float kNarrowTreeFont = 11.5f;
// Only what was built wider than this shrinks to the room there is: a
// slider, a logo keep their size.
constexpr int kFitsAnyway    = 300;

// Page ids double as tree node ids.
constexpr const char* kPageStart       = "start";
constexpr const char* kPageGeneral     = "general";
constexpr const char* kPageStartup     = "general/startup";
constexpr const char* kPageAppearance  = "appearance";
constexpr const char* kPageLook        = "appearance/look";
constexpr const char* kPageTime        = "appearance/time";
constexpr const char* kPageDisplay     = "display";
constexpr const char* kPageFeatures    = "display/features";
constexpr const char* kPageMagnifier   = "display/magnifier";
constexpr const char* kPageMessages    = "messages";
constexpr const char* kPageSending     = "messages/sending";
constexpr const char* kPageTyping      = "messages/typing";
constexpr const char* kPageFormatting  = "messages/formatting";
constexpr const char* kPageLastSeen    = "messages/last-online";
constexpr const char* kPageAlerts      = "messages/alerts";
constexpr const char* kPageBlocked     = "messages/blocked";
constexpr const char* kPageCalls       = "calls";
constexpr const char* kPageCallDevices = "calls/devices";
constexpr const char* kPageCallTest    = "calls/test";
constexpr const char* kPageIncoming    = "calls/incoming";
constexpr const char* kPageSounds      = "calls/sounds";
constexpr const char* kPageHandling    = "handling";
constexpr const char* kPageTransfer    = "handling/transfer-images";
constexpr const char* kPageVideoPreviews = "handling/video-previews";
constexpr const char* kPageCopyMessages = "handling/copy-messages";
constexpr const char* kPageTranslation = ChatCubeSettingsWindow::kTranslationPage;
constexpr const char* kPageNetworks    = "networks";
constexpr const char* kPageAccounts    = "networks/accounts";
constexpr const char* kPageLocal       = "networks/local";
constexpr const char* kPageProxy       = "networks/proxy";
constexpr const char* kPageRelay       = "networks/relay";
constexpr const char* kPageDevices     = "networks/devices";
constexpr const char* kPageCloud       = ChatCubeSettingsWindow::kCloudPage;
constexpr const char* kPageExtras      = "extras";
constexpr const char* kPageDataFolder  = "extras/data";
constexpr const char* kPageDeleteId    = ChatCubeSettingsWindow::kDeleteIdPage;
constexpr const char* kPageAbout       = "extras/about";

} // namespace

// The open window and its controls. The controls' callbacks hold a raw
// pointer to it: it owns the window, so it is there for as long as they can run.
struct ChatCubeSettingsWindow::State : std::enable_shared_from_this<ChatCubeSettingsWindow::State> {
    Settings*   settings = nullptr;
    Hooks*      hooks = nullptr;
    std::string version;
    std::string dataFolder;

    std::shared_ptr<UltraCanvasWindow>    window;
    bool                                  closed = false;
    // Set while the controls are given the settings' values: the handlers
    // that fires must not save or apply them once more.
    bool                                  syncing = false;
    std::shared_ptr<UltraCanvasContainer> blockedBox;       // Messages > Blocked people
    std::shared_ptr<UltraCanvasTreeView>  tree;
    std::shared_ptr<UltraCanvasContainer> pageArea;
    std::map<std::string, std::shared_ptr<UltraCanvasContainer>> pages;
    std::map<std::string, std::function<void()>> resets;   // the page's Restore defaults
    std::shared_ptr<UltraCanvasButton>    restoreButton;
    std::string                           shownPage;
    std::map<std::string, std::string>    pageNames;        // the tree's names of the pages
    // Narrow: the list and a page take turns; the way back over the page.
    bool                                  narrow = false;
    std::shared_ptr<UltraCanvasContainer> narrowHeader;
    std::shared_ptr<UltraCanvasLabel>     narrowTitle;
    // The fixed widths as built, of what is shrunk to fit (FitWidths, ChatCubeFit.h).
    std::map<CSSLayout::Element*, float>  builtWidths;

    // General > Startup: read from the computer's startup list each time
    // the page is shown (FillStartup)
    std::shared_ptr<UltraCanvasRadio> manualStartRadio, bootStartRadio;
    UltraCanvasRadioGroup             startupGroup;
    std::shared_ptr<UltraCanvasLabel> startupStatus;
    // Appearance > Look
    std::shared_ptr<UltraCanvasRadio> systemRadio, lightRadio, darkRadio;
    UltraCanvasRadioGroup             lookGroup;
    // Appearance > Time & date
    std::shared_ptr<UltraCanvasRadio> clock24Radio, clock12Radio;
    UltraCanvasRadioGroup             clockGroup;
    std::vector<std::pair<DateStyle, std::shared_ptr<UltraCanvasRadio>>> dateRadios;
    UltraCanvasRadioGroup             dateGroup;
    // Display > Feature icons: one dropdown a feature, kAllFeatures' order
    std::vector<std::shared_ptr<UltraCanvasDropdown>> featureDrops;
    // Display > Mouse pointer magnification glass
    std::shared_ptr<UltraCanvasSwitch> magnifierSwitch;
    std::vector<std::pair<int, std::shared_ptr<UltraCanvasRadio>>> magnifierFactorRadios;
    UltraCanvasRadioGroup              magnifierFactorGroup;
    std::shared_ptr<UltraCanvasSlider> magnifierSizeSlider;
    std::shared_ptr<UltraCanvasLabel>  magnifierSizeValue;
    // Messages > Sending
    std::shared_ptr<UltraCanvasRadio> enterRadio, ctrlEnterRadio;
    UltraCanvasRadioGroup             sendKeyGroup;
    std::shared_ptr<UltraCanvasRadio> transferOptimize, transferAsk, transferOriginal;
    UltraCanvasRadioGroup             transferGroup;
    std::shared_ptr<UltraCanvasRadio> videoNever, video10, video50, videoAlways;
    UltraCanvasRadioGroup             videoGroup;
    // Messages > Typing
    std::shared_ptr<UltraCanvasSwitch> sendTypingSwitch, showTypingSwitch;
    // Messages > Formatting
    std::shared_ptr<UltraCanvasSwitch> markdownSwitch;
    // Handling > Copy messages
    std::shared_ptr<UltraCanvasSwitch> copyBarSwitch, copyMenuSwitch;
    // Handling > Translation: a row a language, brought up to date in place
    // (FillLanguages) - a download reports four times a second, and a button
    // built anew under the pointer would lose its click.
    struct LanguageRow {
        std::string                        language;
        std::shared_ptr<UltraCanvasLabel>  state;
        std::shared_ptr<UltraCanvasButton> button;      // null: English, which there is nothing to do about
    };
    std::shared_ptr<UltraCanvasSwitch>   translateSwitch;
    std::shared_ptr<UltraCanvasDropdown> translateInto;
    std::vector<LanguageRow>             languageRows;
    // Messages > Last online: the relay's to say (FillLastSeen)
    std::shared_ptr<UltraCanvasSwitch> lastSeenSwitch;
    std::shared_ptr<UltraCanvasLabel>  lastSeenStatus;
    int                                lastSeenAsked = 0;   // the newest question: an older one's answer is dropped
    std::shared_ptr<UltraCanvasSwitch> alertSoundSwitch, alertDesktopSwitch, alertTaskbarSwitch;
    // Calls and sounds > Devices: the devices as read last (FillCallDevices)
    std::shared_ptr<UltraCanvasDropdown> microphoneDrop, speakerDrop, ringerDrop, cameraDrop;
    std::vector<DeviceEntry>             microphones, speakers, cameras;
    std::shared_ptr<UltraCanvasLabel>    deviceStatus;      // what a call could not open (ShowDeviceNote)
    // Calls and sounds > Test. The picture's tile outlives the preview that
    // pushes into it: the preview is declared after it, so it goes first.
    std::shared_ptr<UltraCanvasButton>   micTestButton, cameraTestButton;
    std::shared_ptr<UltraCanvasGaugeDiagramElement> micLevel;
    std::shared_ptr<UltraCanvasLabel>    micTestStatus, cameraTestStatus;
    std::shared_ptr<UltraCanvasVideoTile> cameraTile;
    std::unique_ptr<MicrophoneTest>      microphoneTest;
    std::unique_ptr<CameraPreview>       cameraPreview;
    // Calls and sounds > Incoming calls
    std::shared_ptr<UltraCanvasSwitch>   callToFrontSwitch, callNotifySwitch;
    // Calls and sounds > Sounds: a dropdown an event, kAllSoundEvents' order
    std::vector<std::shared_ptr<UltraCanvasDropdown>> soundDrops;
    // Networks > Accounts: filled again by RefreshAccounts
    std::shared_ptr<UltraCanvasContainer> accountsBox;
    // Networks > Devices: the list filled again by FillDevices; "Link a
    // device" on the main device, with what the pairing asks of the owner
    std::shared_ptr<UltraCanvasContainer> devicesBox;
    std::shared_ptr<UltraCanvasContainer> linkBox;
    std::shared_ptr<UltraCanvasTextInput> linkCodeInput, linkPasswordInput, linkOtpInput;
    std::shared_ptr<UltraCanvasMenu>      deviceMenu;       // what can be done about one device
    std::shared_ptr<UltraCanvasLabel>     linkStatus, linkNumber, linkQuestion, linkOnlyMain;
    std::shared_ptr<UltraCanvasContainer> linkAskBox;
    // What confirms logging a device out - the e-mailed link, or the code of
    // an authenticator - and, on the main device, choosing it: the
    // authenticator to add (its QR code and key) and its first code.
    // (Chosen from the main device's own "Manage" menu: the page has no
    // room for one more button.)
    std::shared_ptr<UltraCanvasContainer> logoutSetup, devicesNotes;
    std::shared_ptr<UltraCanvasLabel>     logoutHow, logoutKey, logoutStatus;
    // Where the copying of the earlier chats stands, while it is going
    // (asked for in this device's own "Manage" menu).
    std::shared_ptr<UltraCanvasLabel>     historyLine;
    bool                                  historyShown = false;
    std::shared_ptr<UltraCanvasQRCode>    logoutQr;
    std::shared_ptr<UltraCanvasTextInput> logoutCodeInput;
    bool                                  logoutByCode = false;
    bool                                  linkShown = false, linkOnlyMainShown = false;
    // What gives way while a pairing asks its question: the page has room
    // for the list and the question, not for everything at once.
    std::vector<std::shared_ptr<UltraCanvasUIElement>> linkGivesWay;
    UltraIMSignInProtection               linkProtection = UltraIMSignInProtection::DeviceKey;
    // Networks > Local network
    std::shared_ptr<UltraCanvasSwitch> showNearbySwitch;
    // Networks > Relay
    std::shared_ptr<UltraCanvasTextInput> relayInput;
    // Networks > Cloud storage: the account filled again by FillCloud
    std::shared_ptr<UltraCanvasContainer> cloudBox;
    std::shared_ptr<UltraCanvasSwitch>    cloudSwitch;
    std::shared_ptr<UltraCanvasDropdown>  cloudKeepDrop;
    std::string                           cloudProblem;     // what the last question came to
    // Extras > Data folder
    std::shared_ptr<UltraCanvasLabel>  dataStatus;
    // Extras > Delete my ID: what this device can do about it (FillDeleteId)
    std::shared_ptr<UltraCanvasContainer> deleteBox;
    std::shared_ptr<UltraCanvasLabel>     deleteText, deleteCodeCaption, deleteStatus;
    std::shared_ptr<UltraCanvasCheckbox>  deleteSure;
    std::shared_ptr<UltraCanvasTextInput> deleteCode;
    std::shared_ptr<UltraCanvasButton>    deleteButton;
    bool                                  deleting = false;
    // The terms and the privacy declaration, over this window (Extras > About)
    ChatCubeLegalWindow                   legal;
};

namespace {

using State = ChatCubeSettingsWindow::State;

void ApplyAndSave(State* d) {
    if (d->syncing) return;
    d->settings->Save();
    if (d->hooks->applied) d->hooks->applied();
}

// ===== TEXT =====

// A paragraph: word-wrapped at `width`, as tall as its lines.
std::shared_ptr<UltraCanvasLabel> MakeText(const std::string& id, const std::string& text, int width = kTextWidth,
                                           float fontSize = kTextFontSize, LookRole role = &Look::ink) {
    auto l = MakeLabel(id, text, fontSize, role);
    l->SetWrap(TextWrap::WrapWord);
    l->size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
    return l;
}

// ===== PAGE SKELETON =====
// Title, caption, the controls, and the notes at the foot - the same order
// and spacing on every page, as in UltraFiler's settings.
struct PageParts {
    std::shared_ptr<UltraCanvasContainer> page;
    std::shared_ptr<UltraCanvasContainer> body;    // the controls
    std::shared_ptr<UltraCanvasContainer> notes;   // what they are about
};

PageParts MakePage(const std::string& id, const std::string& title, const std::string& caption) {
    PageParts parts;
    parts.page = std::make_shared<UltraCanvasContainer>(id);
    parts.page->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    parts.page->SetPadding(kPagePadding, kPagePadding, kPagePadding, kPagePadding);

    auto titleLabel = MakeLabel(id + "-title", title, kTitleFontSize);
    titleLabel->SetFontWeight(FontWeight::Bold);
    parts.page->AddChild(titleLabel);
    auto captionLabel = MakeText(id + "-caption", caption, kTextWidth, kTextFontSize, &Look::inkMuted);
    captionLabel->SetMargin(6, 0, 0, 0);
    parts.page->AddChild(captionLabel);

    parts.body = std::make_shared<UltraCanvasContainer>(id + "-body");
    parts.body->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    parts.body->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    parts.body->SetMargin(14, 0, 0, 0);
    parts.page->AddChild(parts.body);

    // The spacer pushes the notes to the foot of the page, and gives way
    // when the window is made small.
    auto spacer = std::make_shared<UltraCanvasContainer>(id + "-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    spacer->size.height = CSSLayout::Dimension::Px(24);
    parts.page->AddChild(spacer);

    parts.notes = std::make_shared<UltraCanvasContainer>(id + "-notes");
    parts.notes->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    parts.notes->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    OnLook(parts.notes, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().well);
        c.SetBorderLeft(3, L().accent);
    });
    parts.notes->SetPadding(10, 12, 10, 12);
    parts.page->AddChild(parts.notes);
    return parts;
}

void AddNote(PageParts& parts, const std::string& id, const std::string& text) {
    parts.notes->AddChild(MakeText(id, text, kNoteWidth, kNoteFontSize, &Look::inkMuted));
}

// A caption inside the body, introducing a second group of controls.
void AddBodyCaption(PageParts& parts, const std::string& id, const std::string& text) {
    auto l = MakeText(id, text);
    l->SetMargin(10, 0, 0, 0);
    parts.body->AddChild(l);
}

// ===== CONTROLS =====

// A button in ChatCube's look: rounded, a hairline border; an icon from
// media/icons/chatcube beside the words when `icon` is given.
std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id, const std::string& text, int width,
                                              std::function<void()> onClick, const std::string& icon = "") {
    auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 30, text);
    ButtonStyle shape = b->GetStyle();
    shape.cornerRadius = 8.0f;
    shape.fontSize = kTextFontSize;
    shape.borderWidth = 1.0f;
    b->SetStyle(shape);
    OnLook(b, [](UltraCanvasButton& button) {
        ButtonStyle st = button.GetStyle();
        st.borderColor = L().line;
        st.normalColor = L().panel;
        st.hoverColor = L().hover;
        st.pressedColor = L().pressed;
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = L().ink;
        st.disabledColor = L().well;
        st.disabledTextColor = L().inkFaint;
        button.SetStyle(st);
    });
    if (!icon.empty()) {
        b->SetIcon(IconPath(icon));
        b->SetIconSize(16, 16);
        b->SetUseIconAsMask(true);
        b->SetIconSpacing(6);
    }
    if (onClick) b->SetOnClick(std::move(onClick));
    b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return b;
}

std::shared_ptr<UltraCanvasContainer> MakeButtonRow(const std::string& id) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->size.width = CSSLayout::Dimension::Px(kTextWidth);
    row->size.height = CSSLayout::Dimension::Px(36);
    return row;
}

// One choice of a radio group, in the window's text size and colours.
std::shared_ptr<UltraCanvasRadio> MakeChoice(const std::string& id, const std::string& text, bool checked) {
    auto radio = ChatCube::MakeChoice(id, text, checked, static_cast<int>(kTextWidth), kTextFontSize);
    radio->boxConstraints->minHeight = CSSLayout::Dimension::Px(kControlHeight);
    return radio;
}

// An on-off switch with its words, in the theme's colours (ChatCube's).
std::shared_ptr<UltraCanvasSwitch> MakeSwitch(const std::string& id, const std::string& text, bool checked,
                                              std::function<void(bool)> onChange) {
    auto sw = UltraCanvasSwitch::Create(id, 0, 0, text, checked);
    OnLook(sw, [](UltraCanvasSwitch& toggle) {
        SwitchVisualStyle style = SwitchVisualStyle::FromTheme(UltraCanvasTheme::Current(), toggle.GetVisualStyle());
        style.base.fontSize = kTextFontSize;
        style.base.textColor = L().ink;
        style.base.textHoverColor = L().ink;
        toggle.SetVisualStyle(style);
    });
    // A longer translation wraps onto a second line instead of being cut off.
    sw->SetLabelWrap(true);
    sw->size.width = CSSLayout::Dimension::Px(kTextWidth);
    sw->size.height = CSSLayout::Dimension::Auto();
    sw->boxConstraints = CSSLayout::BoxConstraints{};
    sw->boxConstraints->minHeight = CSSLayout::Dimension::Px(kControlHeight);
    sw->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    sw->onStateChanged = [onChange](CheckedState, CheckedState now) {
        if (onChange) onChange(now == CheckedState::Checked);
    };
    return sw;
}

// A one-line text field in ChatCube's look.
std::shared_ptr<UltraCanvasTextInput> MakeTextField(const std::string& id, const std::string& placeholder,
                                                    int width) {
    auto t = std::make_shared<UltraCanvasTextInput>(id, 0, 0, width, 28);
    t->SetPlaceholder(placeholder);
    t->SetFontSize(kTextFontSize);
    t->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    TextInputStyle shape = t->GetStyle();
    shape.borderRadius = 8;
    shape.paddingLeft = shape.paddingRight = 10;
    t->SetStyle(shape);
    OnLook(t, [](UltraCanvasTextInput& field) {
        TextInputStyle st = field.GetStyle();
        st.backgroundColor = L().panel;
        st.borderColor = L().line;
        st.focusBorderColor = L().accent;
        st.textColor = L().ink;
        st.placeholderColor = L().inkFaint;
        st.caretColor = L().ink;
        st.selectionColor = Color(L().accent.r, L().accent.g, L().accent.b, 90);
        field.SetStyle(st);
    });
    return t;
}

// ===== GENERAL > STARTUP =====
// Not a key in settings.json: the computer's own list of what starts at
// sign-in is the record, so an entry switched off there (the Task Manager's
// Startup tab, Login Items, the desktop's autostart settings) reads as
// Manually here.

LaunchAtLoginEntry StartupEntry() {
    LaunchAtLoginEntry entry;
    entry.id = "org.ultraos.ChatCube";
    entry.displayName = "ChatCube";
    entry.comment = Tr("Chat directly with the people you know");
    entry.iconName = "ChatCube";
    entry.arguments = {"--minimized"};      // messages arrive; the window waits
    return entry;
}

// The page shows what the startup list says now, with the handlers quiet.
void FillStartup(State* d) {
    if (!d->manualStartRadio) return;
    const bool atBoot = IsLaunchAtLoginEnabled(StartupEntry().id);
    const bool wasSyncing = d->syncing;
    d->syncing = true;
    d->startupGroup.SelectButton(atBoot ? d->bootStartRadio : d->manualStartRadio);
    d->syncing = wasSyncing;
    if (!LaunchAtLoginAvailable()) {
        d->startupStatus->SetText(Tr("This copy of ChatCube cannot add itself to the programs that start with the "
                                     "computer (a Flatpak, a Snap or an MSIX package, or a system without such a "
                                     "list). Add it there by hand to start it with the computer."));
    } else if (atBoot) {
        d->startupStatus->SetText(TrF("Started as: {0}", LaunchAtLoginCommand(StartupEntry())));
    } else {
        d->startupStatus->SetText(std::string());
    }
}

// Puts ChatCube in the startup list or takes it out; on failure the page
// goes back to what the list says, and says why.
void ApplyStartup(State* d, bool atBoot) {
    std::string error;
    const bool done = SetLaunchAtLogin(StartupEntry(), atBoot, error);
    FillStartup(d);
    if (!done) d->startupStatus->SetText(error);    // "The startup list could not be changed: ..."
    if (d->window) d->window->RequestRedraw();
}

std::shared_ptr<UltraCanvasContainer> BuildStartupPage(State* d) {
    PageParts parts = MakePage("cc-set-page-startup", Tr("Startup"), Tr("When ChatCube starts:"));
    d->manualStartRadio = MakeChoice("cc-set-startup-manual", Tr("Manually - when you open it"), true);
    d->bootStartRadio = MakeChoice("cc-set-startup-boot",
                                   Tr("When the computer starts - in the background, as you sign in"), false);
    d->startupGroup.AddRadioButton(d->manualStartRadio);
    d->startupGroup.AddRadioButton(d->bootStartRadio);
    d->startupGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected || d->syncing) return;
        ApplyStartup(d, selected.get() == d->bootStartRadio.get());
    };
    parts.body->AddChild(d->manualStartRadio);
    parts.body->AddChild(d->bootStartRadio);
    d->startupStatus = MakeText("cc-set-startup-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    d->startupStatus->SetSelectable(true);
    parts.body->AddChild(d->startupStatus);
    if (!LaunchAtLoginAvailable()) {
        d->manualStartRadio->SetDisabled(true);
        d->bootStartRadio->SetDisabled(true);
    }
    FillStartup(d);
    d->resets[kPageStartup] = [d]() { ApplyStartup(d, false); };

    AddNote(parts, "cc-set-startup-note1",
            Tr("Started with the computer, ChatCube opens with its window minimized: messages and calls arrive "
               "from the moment you sign in, and the window is there when you want it."));
    AddNote(parts, "cc-set-startup-note2",
            Tr("The choice is kept in the computer's own list of programs that start when you sign in - the "
               "Startup tab of the Task Manager on Windows, Login Items on macOS, the desktop's autostart "
               "settings on Linux. Switched off there, it reads Manually here."));
    return parts.page;
}

// ===== APPEARANCE > LOOK =====

std::shared_ptr<UltraCanvasContainer> BuildLookPage(State* d) {
    PageParts parts = MakePage("cc-set-page-look", Tr("Look"), Tr("The colours of the ChatCube window:"));
    d->systemRadio = MakeChoice("cc-set-look-system", Tr("System - the computer's look, light or dark"),
                                d->settings->look == "system");
    d->lightRadio = MakeChoice("cc-set-look-light", Tr("Light - dark text on warm white"), d->settings->look == "light");
    d->darkRadio = MakeChoice("cc-set-look-dark", Tr("Dark - light text on a dark ground"), d->settings->look == "dark");
    d->lookGroup.AddRadioButton(d->systemRadio);
    d->lookGroup.AddRadioButton(d->lightRadio);
    d->lookGroup.AddRadioButton(d->darkRadio);
    d->lookGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected) return;
        d->settings->look = selected.get() == d->darkRadio.get() ? "dark"
                          : selected.get() == d->lightRadio.get() ? "light" : "system";
        ApplyAndSave(d);
    };
    parts.body->AddChild(d->systemRadio);
    parts.body->AddChild(d->lightRadio);
    parts.body->AddChild(d->darkRadio);
    d->resets[kPageLook] = [d]() {
        d->settings->look = "system";
        d->lookGroup.SelectButton(d->systemRadio);
    };

    AddNote(parts, "cc-set-look-note1",
            Tr("A change here shows at once, in every ChatCube window. Under System, ChatCube turns light or "
            "dark with the computer: its own light or dark mode, and the Look page of UOS-Settings over it."));
    AddNote(parts, "cc-set-look-note2",
            Tr("Started with --dark, ChatCube is dark whatever is chosen here."));
    return parts.page;
}

// ===== APPEARANCE > TIME & DATE =====

std::shared_ptr<UltraCanvasContainer> BuildTimePage(State* d) {
    PageParts parts = MakePage("cc-set-page-time", Tr("Time & date"),
                               Tr("How a message's time is written, in the bubbles and the list of conversations:"));
    d->clock24Radio = MakeChoice("cc-set-clock-24", Tr("14:05  (24-hour clock)"), d->settings->clock24);
    d->clock12Radio = MakeChoice("cc-set-clock-12", Tr("2:05 PM  (12-hour clock)"), !d->settings->clock24);
    d->clockGroup.AddRadioButton(d->clock24Radio);
    d->clockGroup.AddRadioButton(d->clock12Radio);
    d->clockGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected) return;
        d->settings->clock24 = selected.get() == d->clock24Radio.get();
        ApplyAndSave(d);
    };
    parts.body->AddChild(d->clock24Radio);
    parts.body->AddChild(d->clock12Radio);

    AddBodyCaption(parts, "cc-set-date-caption", Tr("How a date is written, over the messages of each day:"));
    const DateStyle styles[] = {DateStyle::DayMonthYear, DateStyle::YearMonthDay, DateStyle::MonthDayYear};
    int n = 0;
    for (DateStyle style : styles) {
        auto radio = MakeChoice("cc-set-date-" + std::to_string(n++), DateStyleExample(style),
                                d->settings->dateStyle == style);
        d->dateRadios.emplace_back(style, radio);
        d->dateGroup.AddRadioButton(radio);
        parts.body->AddChild(radio);
    }
    d->dateGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        for (const auto& [style, radio] : d->dateRadios) {
            if (radio == selected) d->settings->dateStyle = style;
        }
        ApplyAndSave(d);
    };
    d->resets[kPageTime] = [d]() {
        d->settings->clock24 = true;
        d->settings->dateStyle = DateStyle::DayMonthYear;
        d->clockGroup.SelectButton(d->clock24Radio);
        d->dateGroup.SelectButton(d->dateRadios.front().second);
    };

    AddNote(parts, "cc-set-time-note1",
            Tr("Times are this computer's local time. A change shows at once, in the open conversation too."));
    return parts.page;
}

// ===== DISPLAY > FEATURE ICONS =====

std::shared_ptr<UltraCanvasContainer> BuildFeaturesPage(State* d) {
    PageParts parts = MakePage("cc-set-page-features", Tr("Feature icons"),
                               Tr("Where each icon beside the message field is:"));
    const FeaturePlace places[] = {FeaturePlace::Field, FeaturePlace::Menu, FeaturePlace::Off};
    d->featureDrops.clear();
    for (Feature feature : kAllFeatures) {
        const std::string key = FeatureKey(feature);
        auto row = std::make_shared<UltraCanvasContainer>("cc-set-feature-" + key);
        row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.width = CSSLayout::Dimension::Px(kTextWidth);
        row->SetPadding(4, 0, 4, 0);
        auto icon = std::make_shared<UltraCanvasImageElement>("cc-set-feature-icon-" + key, 0, 0, 20, 20);
        icon->LoadFromFile(IconPath(FeatureIcon(feature)));
        icon->SetFitMode(ImageFitMode::Contain);
        icon->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->AddChild(icon);
        auto words = std::make_shared<UltraCanvasContainer>("cc-set-feature-words-" + key);
        words->layout.SetFlexColumn().SetFlexGap(1);
        words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        words->AddChild(MakeLabel("cc-set-feature-name-" + key, FeatureName(feature)));
        words->AddChild(MakeText("cc-set-feature-text-" + key, FeatureDescription(feature), 230, kNoteFontSize,
                                 &Look::inkMuted));
        row->AddChild(words);
        auto drop = std::make_shared<UltraCanvasDropdown>("cc-set-feature-place-" + key, 0, 0, 180, kControlHeight);
        drop->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        OnLook(drop, [](UltraCanvasDropdown& dd) {
            DropdownStyle st = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), dd.GetStyle());
            st.fontSize = kTextFontSize;
            st.cornerRadius = 6.0f;
            dd.SetStyle(st);
        });
        int selected = 0;
        for (int i = 0; i < 3; ++i) {
            drop->AddItem(PlaceName(places[i]), PlaceKey(places[i]));
            if (d->settings->features.Get(feature) == places[i]) selected = i;
        }
        drop->SetSelectedIndex(selected, false);
        drop->onSelectionChanged = [d, feature](int, const DropdownItem& item) {
            d->settings->features.Set(feature, PlaceFromKey(item.value, DefaultPlace(feature)));
            ApplyAndSave(d);
        };
        d->featureDrops.push_back(drop);
        row->AddChild(drop);
        parts.body->AddChild(row);
    }
    d->resets[kPageFeatures] = [d]() {
        d->settings->features = FeaturePlaces();
        size_t i = 0;
        for (Feature feature : kAllFeatures) {
            const FeaturePlace p = d->settings->features.Get(feature);
            d->featureDrops[i++]->SetSelectedIndex(p == FeaturePlace::Field ? 0 : p == FeaturePlace::Menu ? 1 : 2, false);
        }
    };
    AddNote(parts, "cc-set-features-note1",
            Tr("Behind the + button: the + beside the field opens a menu of these; it is shown only while "
               "something is behind it. A change shows at once."));
    return parts.page;
}

// ===== DISPLAY > MOUSE POINTER MAGNIFICATION GLASS =====

void UpdateMagnifierSizeLabel(State* d) {
    if (!d->magnifierSizeValue) return;
    d->magnifierSizeValue->SetText(std::to_string(d->settings->magnifierSize) + " px");
    d->magnifierSizeValue->RequestRedraw();
}

std::shared_ptr<UltraCanvasContainer> BuildMagnifierPage(State* d) {
    PageParts parts = MakePage("cc-set-page-magnifier", Tr("Mouse pointer magnification glass"),
                               Tr("While you choose an area of the screen, a small view in a corner shows the "
                                  "pixels around the pointer enlarged, with a crosshair on the pointer's own pixel:"));
    d->magnifierSwitch = MakeSwitch("cc-set-magnifier", Tr("Show the magnification glass"),
                                    d->settings->magnifierEnabled, [d](bool on) {
        d->settings->magnifierEnabled = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->magnifierSwitch);

    AddBodyCaption(parts, "cc-set-magnifier-factor-caption", Tr("Magnification:"));
    // One choice for every factor the picker takes
    const std::vector<std::string> factorTexts = {Tr("2x - twice the size"), Tr("3x - three times the size"),
                                                  Tr("4x - four times the size"), Tr("5x - five times the size"),
                                                  Tr("6x - six times the size")};
    d->magnifierFactorRadios.clear();
    for (int factor = ScreenArea::kMinMagnifierFactor; factor <= ScreenArea::kMaxMagnifierFactor; ++factor) {
        const size_t index = static_cast<size_t>(factor - ScreenArea::kMinMagnifierFactor);
        if (index >= factorTexts.size()) break;
        auto radio = MakeChoice("cc-set-magnifier-factor-" + std::to_string(factor), factorTexts[index],
                                d->settings->magnifierFactor == factor);
        d->magnifierFactorRadios.emplace_back(factor, radio);
        d->magnifierFactorGroup.AddRadioButton(radio);
        parts.body->AddChild(radio);
    }
    d->magnifierFactorGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        for (const auto& [factor, radio] : d->magnifierFactorRadios) {
            if (radio == selected) d->settings->magnifierFactor = factor;
        }
        ApplyAndSave(d);
    };

    // "Window size:  ----o------  180 px"
    auto sizeRow = std::make_shared<UltraCanvasContainer>("cc-set-magnifier-size-row");
    sizeRow->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    sizeRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    sizeRow->size.width = CSSLayout::Dimension::Px(kTextWidth);
    sizeRow->size.height = CSSLayout::Dimension::Px(32);
    sizeRow->SetMargin(10, 0, 0, 0);
    auto sizeLabel = MakeLabel("cc-set-magnifier-size-label", Tr("Window size:"));
    // Wider for a longer caption in another language; the slider gives way
    {
        CSSLayout::BoxConstraints limits = sizeLabel->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(110.0f);
        sizeLabel->boxConstraints = limits;
    }
    sizeRow->AddChild(sizeLabel);
    d->magnifierSizeSlider = CreateSlider("cc-set-magnifier-size", 0, 0, 200, 24);
    d->magnifierSizeSlider->SetRange(static_cast<float>(ScreenArea::kMinMagnifierSize),
                                     static_cast<float>(ScreenArea::kMaxMagnifierSize));
    d->magnifierSizeSlider->SetStep(10.0f);
    d->magnifierSizeSlider->SetValue(static_cast<float>(d->settings->magnifierSize));
    d->magnifierSizeSlider->size.width = CSSLayout::Dimension::Px(200);
    d->magnifierSizeSlider->size.height = CSSLayout::Dimension::Px(24);
    d->magnifierSizeSlider->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    auto sizeChanged = [d](float value) {
        d->settings->magnifierSize = static_cast<int>(value + 0.5f);
        UpdateMagnifierSizeLabel(d);
        ApplyAndSave(d);
    };
    d->magnifierSizeSlider->onValueChanging = sizeChanged;
    d->magnifierSizeSlider->onValueChanged = sizeChanged;
    sizeRow->AddChild(d->magnifierSizeSlider);
    d->magnifierSizeValue = MakeLabel("cc-set-magnifier-size-value", "");
    sizeRow->AddChild(d->magnifierSizeValue);
    parts.body->AddChild(sizeRow);
    UpdateMagnifierSizeLabel(d);

    d->resets[kPageMagnifier] = [d]() {
        const Settings defaults;
        d->settings->magnifierEnabled = defaults.magnifierEnabled;
        d->settings->magnifierFactor = defaults.magnifierFactor;
        d->settings->magnifierSize = defaults.magnifierSize;
        d->magnifierSwitch->SetChecked(defaults.magnifierEnabled);
        for (const auto& [factor, radio] : d->magnifierFactorRadios) {
            if (factor == defaults.magnifierFactor) d->magnifierFactorGroup.SelectButton(radio);
        }
        d->magnifierSizeSlider->SetValue(static_cast<float>(defaults.magnifierSize));
        UpdateMagnifierSizeLabel(d);
    };

    AddNote(parts, "cc-set-magnifier-note1",
            Tr("The glass shows while you drag an area; a window is taken with a click, without it."));
    AddNote(parts, "cc-set-magnifier-note2",
            Tr("It keeps out of the pointer's way: when the pointer comes near, the glass moves to another "
               "corner of the screen. A drag passes beneath it."));
    return parts.page;
}

// ===== MESSAGES > SENDING =====

std::shared_ptr<UltraCanvasContainer> BuildSendingPage(State* d) {
    PageParts parts = MakePage("cc-set-page-sending", Tr("Sending"), Tr("The key that sends what is typed in the message field:"));
    d->enterRadio = MakeChoice("cc-set-send-enter", Tr("Enter sends - Shift+Enter starts a new line"),
                               !d->settings->ctrlEnterSends);
    d->ctrlEnterRadio = MakeChoice("cc-set-send-ctrl", Tr("Ctrl+Enter sends - Enter starts a new line"),
                                   d->settings->ctrlEnterSends);
    d->sendKeyGroup.AddRadioButton(d->enterRadio);
    d->sendKeyGroup.AddRadioButton(d->ctrlEnterRadio);
    d->sendKeyGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected) return;
        d->settings->ctrlEnterSends = selected.get() == d->ctrlEnterRadio.get();
        ApplyAndSave(d);
    };
    parts.body->AddChild(d->enterRadio);
    parts.body->AddChild(d->ctrlEnterRadio);
    d->resets[kPageSending] = [d]() {
        d->settings->ctrlEnterSends = false;
        d->sendKeyGroup.SelectButton(d->enterRadio);
    };

    AddNote(parts, "cc-set-send-note1",
            Tr("Ctrl+Enter suits long messages of several paragraphs: Enter then breaks the line, as in a "
            "text editor, and nothing goes before it is finished."));
    AddNote(parts, "cc-set-send-note2",
            Tr("The send button beside the field sends either way, with the pictures and files waiting above it."));
    return parts.page;
}

// ===== HANDLING > TRANSFER IMAGES =====

std::shared_ptr<UltraCanvasContainer> BuildTransferPage(State* d) {
    PageParts parts = MakePage("cc-set-page-transfer", Tr("Transfer images"),
                               Tr("What ChatCube does with a picture before it sends it:"));
    const PictureTransfer now = d->settings->pictureTransfer;
    d->transferOptimize = MakeChoice("cc-set-transfer-optimize", Tr("Optimize without asking - a smaller copy goes"),
                                     now == PictureTransfer::Optimize);
    d->transferAsk = MakeChoice("cc-set-transfer-ask",
                                Tr("Ask each time - with the size of the original and of the optimized copy"),
                                now == PictureTransfer::Ask);
    d->transferOriginal = MakeChoice("cc-set-transfer-original", Tr("Always send the original file"),
                                     now == PictureTransfer::Original);
    for (const auto& choice : {d->transferOptimize, d->transferAsk, d->transferOriginal}) {
        d->transferGroup.AddRadioButton(choice);
        parts.body->AddChild(choice);
    }
    d->transferGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected) return;
        d->settings->pictureTransfer = selected.get() == d->transferAsk.get()        ? PictureTransfer::Ask
                                       : selected.get() == d->transferOriginal.get() ? PictureTransfer::Original
                                                                                     : PictureTransfer::Optimize;
        ApplyAndSave(d);
    };
    d->resets[kPageTransfer] = [d]() {
        d->settings->pictureTransfer = PictureTransfer::Optimize;
        d->transferGroup.SelectButton(d->transferOptimize);
    };

    AddNote(parts, "cc-set-transfer-note1",
            Tr("The optimized copy is a JPEG of at most 2560 pixels a side: a camera's picture of 14 MB becomes "
               "less than 1 MB and arrives in a moment. Your own file is never changed, and a picture the copy "
               "would not make smaller goes as it is."));
    AddNote(parts, "cc-set-transfer-note2",
            Tr("The original goes byte for byte - every pixel, and whatever the camera wrote into the file. To "
               "Telegram it then goes as a file, not as a photo: Telegram compresses every photo again."));
    AddNote(parts, "cc-set-transfer-note3",
            Tr("Videos, animations (GIF), drawings (SVG) and other files always go as they are."));
    return parts.page;
}

// ===== HANDLING > VIDEO PREVIEWS =====

std::shared_ptr<UltraCanvasContainer> BuildVideoPreviewsPage(State* d) {
    PageParts parts = MakePage("cc-set-page-video-previews", Tr("Video previews"),
                               Tr("Which videos that come without a preview picture ChatCube fetches in the "
                                  "background, to show a picture from them:"));
    const VideoPreviews now = d->settings->videoPreviews;
    d->videoNever = MakeChoice("cc-set-video-never", Tr("Never - the video comes only when you play it"),
                               now == VideoPreviews::Off);
    d->video10 = MakeChoice("cc-set-video-10", Tr("Videos up to 10 MB"), now == VideoPreviews::UpTo10MB);
    d->video50 = MakeChoice("cc-set-video-50", Tr("Videos up to 50 MB"), now == VideoPreviews::UpTo50MB);
    d->videoAlways = MakeChoice("cc-set-video-always", Tr("Every video, whatever its size"),
                                now == VideoPreviews::AnySize);
    for (const auto& choice : {d->videoNever, d->video10, d->video50, d->videoAlways}) {
        d->videoGroup.AddRadioButton(choice);
        parts.body->AddChild(choice);
    }
    d->videoGroup.onSelectionChanged = [d](std::shared_ptr<UltraCanvasRadio> selected) {
        if (!selected) return;
        d->settings->videoPreviews = selected.get() == d->videoNever.get()  ? VideoPreviews::Off
                                     : selected.get() == d->video50.get()   ? VideoPreviews::UpTo50MB
                                     : selected.get() == d->videoAlways.get() ? VideoPreviews::AnySize
                                                                              : VideoPreviews::UpTo10MB;
        ApplyAndSave(d);
    };
    d->resets[kPageVideoPreviews] = [d]() {
        d->settings->videoPreviews = VideoPreviews::UpTo10MB;
        d->videoGroup.SelectButton(d->video10);
    };

    AddNote(parts, "cc-set-video-note1",
            Tr("Most networks send a preview picture with a video: Telegram, Matrix and Mastodon make one "
               "on the server or the sender's device, and ChatCube Direct sends the one the sender's ChatCube "
               "made. This is for the videos that come without one."));
    AddNote(parts, "cc-set-video-note2",
            Tr("A video fetched for its picture is kept: playing it later starts at once. A video already on "
               "this computer - one you sent, or played - gets its picture either way, at no cost."));
    AddNote(parts, "cc-set-video-note3",
            Tr("A video whose size the network does not say counts as a large one: it is fetched only with "
               "\"Every video\"."));
    return parts.page;
}

// ===== MESSAGES > TYPING =====

std::shared_ptr<UltraCanvasContainer> BuildTypingPage(State* d) {
    PageParts parts = MakePage("cc-set-page-typing", Tr("Typing"), Tr("What \"typing\xE2\x80\xA6\" tells, either way:"));
    d->sendTypingSwitch = MakeSwitch("cc-set-typing-send", Tr("Tell the other side while I am typing"),
                                     d->settings->sendTyping, [d](bool on) {
        d->settings->sendTyping = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->sendTypingSwitch);
    d->showTypingSwitch = MakeSwitch("cc-set-typing-show", Tr("Show when the other side is typing"),
                                     d->settings->showTyping, [d](bool on) {
        d->settings->showTyping = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->showTypingSwitch);
    d->resets[kPageTyping] = [d]() {
        d->settings->sendTyping = true;
        d->settings->showTyping = true;
        d->sendTypingSwitch->SetChecked(true);
        d->showTypingSwitch->SetChecked(true);
    };

    AddNote(parts, "cc-set-typing-note1",
            Tr("Off, the other side sees nothing of your typing - only the message once it is sent. Every "
            "network passes it on: ChatCube Direct, Matrix and Telegram."));
    AddNote(parts, "cc-set-typing-note2",
            Tr("\"typing\xE2\x80\xA6\" shows under the name in the conversation's header, for a few seconds after "
            "the other side's last key."));
    return parts.page;
}

// ===== HANDLING > COPY MESSAGES =====
// Copy on a message either copies that one message at once, or chooses it
// and waits for more to be ticked - as Forward does - and copies them
// together. Which, for each of the two places Copy is in.

std::shared_ptr<UltraCanvasContainer> BuildCopyMessagesPage(State* d) {
    PageParts parts = MakePage("cc-set-page-copy-messages", Tr("Copy messages"),
                               Tr("Copy with the option to select several messages - where Copy offers it:"));
    d->copyBarSwitch = MakeSwitch("cc-set-copy-bar", Tr("The Copy icon in the bar over a message"),
                                  d->settings->copyChoosesFromBar, [d](bool on) {
        d->settings->copyChoosesFromBar = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->copyBarSwitch);
    d->copyMenuSwitch = MakeSwitch("cc-set-copy-menu", Tr("\"Copy text\" in a message's menu"),
                                   d->settings->copyChoosesFromMenu, [d](bool on) {
        d->settings->copyChoosesFromMenu = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->copyMenuSwitch);
    d->resets[kPageCopyMessages] = [d]() {
        d->settings->copyChoosesFromBar = true;
        d->settings->copyChoosesFromMenu = true;
        d->copyBarSwitch->SetChecked(true);
        d->copyMenuSwitch->SetChecked(true);
    };

    AddNote(parts, "cc-set-copy-note1",
            Tr("On, Copy ticks the message and every message gets a box, as for forwarding: click the others you "
               "want, then Copy where the message field was - or press Enter. Escape or the x ends it with "
               "nothing copied."));
    AddNote(parts, "cc-set-copy-note2",
            Tr("One message is copied as its words. Several are copied in the chat's order, each with its time "
               "and who wrote it."));
    AddNote(parts, "cc-set-copy-note3",
            Tr("Off, Copy copies that one message at once. Part of a message's words selected with the mouse is "
               "always copied at once, and a picture's Copy copies the picture."));
    return parts.page;
}

// ===== HANDLING > TRANSLATION =====

void FillLanguages(State* d) {
    Translation* translation = d->hooks->translation;
    if (!translation) return;
    for (const State::LanguageRow& row : d->languageRows) {
        const Translation::LanguageState now = translation->StateOf(row.language);
        const std::string size = FormatSize(now.bytes);
        switch (now.stage) {
            case Translation::Stage::Here:
                if (!row.button) {
                    row.state->SetText(Tr("Loaded, nothing to download"));
                    break;
                }
                row.state->SetText(TrF("Loaded, {0}", size));
                row.button->SetText(Tr("Remove"));
                break;
            case Translation::Stage::Waiting:
                row.state->SetText(Tr("Waiting for the other download"));
                row.button->SetText(Tr("Cancel"));
                break;
            case Translation::Stage::Fetching:
                row.state->SetText(TrF("Downloading: {0} of {1}", UltraLocalisation::FormatPercent(now.done, 0), size));
                row.button->SetText(Tr("Cancel"));
                break;
            case Translation::Stage::Missing:
                row.state->SetText(now.error.empty() ? TrF("Not loaded, {0}", size)
                                                     : TrF("Not downloaded: {0}", now.error));
                row.button->SetText(Tr("Download"));
                break;
        }
    }
    if (d->window) d->window->RequestRedraw();
}

// What a click on a language's button does is what it says at that moment.
void PressLanguage(State* d, const std::string& language) {
    Translation* translation = d->hooks->translation;
    if (!translation) return;
    switch (translation->StateOf(language).stage) {
        case Translation::Stage::Here:
            translation->Remove(language, [state = d->weak_from_this(), language](bool gone) {
                const std::shared_ptr<State> d = state.lock();
                if (gone || !d || d->closed) return;
                UltraCanvasAlert::Error(TrF("{0} could not be removed.", Translation::NameOf(language)),
                                        Tr("Translation"), nullptr, d->window.get());
            });
            break;
        case Translation::Stage::Waiting:
        case Translation::Stage::Fetching: translation->StopFetching(language); break;
        case Translation::Stage::Missing:
            translation->Fetch(language);
            // Who loads a language wants messages translated.
            d->translateSwitch->SetChecked(true);
            break;
    }
}

std::shared_ptr<UltraCanvasContainer> BuildTranslationPage(State* d) {
    PageParts parts = MakePage("cc-set-page-translation", Tr("Translation"),
                               Tr("Messages translated on this device, one at a time, when you ask for it:"));
    // More than the window is tall where the words are longer than English,
    // or an error stands beside a language: it scrolls then.
    ContainerStyle scrolls = parts.page->GetContainerStyle();
    scrolls.autoShowScrollbars = true;
    scrolls.autoShowHorizontalScrollbar = false;
    parts.page->SetContainerStyle(scrolls);
    d->translateSwitch = MakeSwitch("cc-set-translate", Tr("Translate messages"),
                                    d->settings->translateMessages, [d](bool on) {
        d->settings->translateMessages = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->translateSwitch);

    auto into = std::make_shared<UltraCanvasContainer>("cc-set-translate-into-row");
    into->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    into->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    into->size.width = CSSLayout::Dimension::Px(kTextWidth);
    into->SetPadding(4, 0, 4, 0);
    auto intoWords = MakeText("cc-set-translate-into-words", Tr("Translate into"), 230);
    intoWords->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    into->AddChild(intoWords);
    d->translateInto = std::make_shared<UltraCanvasDropdown>("cc-set-translate-into", 0, 0, 180, kControlHeight);
    d->translateInto->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(d->translateInto, [](UltraCanvasDropdown& dd) {
        DropdownStyle st = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), dd.GetStyle());
        st.fontSize = kTextFontSize;
        st.cornerRadius = 6.0f;
        dd.SetStyle(st);
    });
    const auto select = [d]() {
        const std::vector<std::string> languages = Translation::Languages();
        const auto it = std::find(languages.begin(), languages.end(), Translation::Target(d->settings->translateInto));
        d->translateInto->SetSelectedIndex(static_cast<int>(it - languages.begin()), false);
    };
    for (const std::string& language : Translation::Languages())
        d->translateInto->AddItem(Translation::NameOf(language), language);
    select();
    d->translateInto->onSelectionChanged = [d](int, const DropdownItem& item) {
        d->settings->translateInto = item.value;
        ApplyAndSave(d);
    };
    into->AddChild(d->translateInto);
    parts.body->AddChild(into);

    AddBodyCaption(parts, "cc-set-languages-caption", Tr("The languages, each downloaded once:"));
    d->languageRows.clear();
    auto rows = std::make_shared<UltraCanvasContainer>("cc-set-languages");
    rows->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    rows->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    rows->SetMargin(0, 0, 10, 0);
    for (const std::string& language : Translation::Languages()) {
        const std::string id = "cc-set-language-" + language;
        auto row = std::make_shared<UltraCanvasContainer>(id);
        row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        row->size.width = CSSLayout::Dimension::Px(kTextWidth);
        // The name and how it stands, side by side; one over the other where
        // the window is a phone's.
        auto words = std::make_shared<UltraCanvasContainer>(id + "-words");
        words->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(1, 10)
            .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        words->size.width = CSSLayout::Dimension::Px(330);
        auto name = MakeText(id + "-name", Translation::NameOf(language), 120);      // "Chinesisch (traditionell)"
        name->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        words->AddChild(name);
        State::LanguageRow entry;
        entry.language = language;
        entry.state = MakeText(id + "-state", std::string(), 200, kNoteFontSize, &Look::inkMuted);
        entry.state->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        words->AddChild(entry.state);
        row->AddChild(words);
        // English is in each of the others: always here, with nothing to download or remove.
        if (d->hooks->translation->StateOf(language).bytes > 0) {
            entry.button = MakeButton(id + "-button", Tr("Download"), 120,
                                      [d, language]() { PressLanguage(d, language); });
            row->AddChild(entry.button);
        } else {
            row->size.height = CSSLayout::Dimension::Px(30);        // as the rows with a button
        }
        d->languageRows.push_back(entry);
        rows->AddChild(row);
    }
    parts.body->AddChild(rows);
    FillLanguages(d);

    d->resets[kPageTranslation] = [d, select]() {
        d->settings->translateMessages = false;
        d->settings->translateInto.clear();
        d->translateSwitch->SetChecked(false);
        select();
    };
    AddNote(parts, "cc-set-translation-note1",
            Tr("A message's words never leave this device: only a language is downloaded, when you say so. After "
               "that it works without the internet."));
    AddNote(parts, "cc-set-translation-note2",
            Tr("English comes with every language, and two others are translated through it. A machine makes "
               "mistakes: the message itself always stays above its translation."));
    AddNote(parts, "cc-set-translation-note3",
            TrF("The languages are Mozilla's, as in Firefox (MPL 2.0). They come from {0}; the ULTRA OS applications "
                "on this device share them.", Translation::FetchHost()));
    return parts.page;
}

// ===== MESSAGES > FORMATTING =====

std::shared_ptr<UltraCanvasContainer> BuildFormattingPage(State* d) {
    PageParts parts = MakePage("cc-set-page-formatting", Tr("Formatting"),
                               Tr("Messages written in Markdown - pasted from a document, a note or an assistant's "
                                  "answer:"));
    d->markdownSwitch = MakeSwitch("cc-set-markdown", Tr("Show them formatted"), d->settings->showMarkdown,
                                   [d](bool on) {
        d->settings->showMarkdown = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->markdownSwitch);
    d->resets[kPageFormatting] = [d]() {
        d->settings->showMarkdown = true;
        d->markdownSwitch->SetChecked(true);
    };

    AddNote(parts, "cc-set-markdown-note1",
            Tr("On, headings, bold and italic words, lists, quotes, code and tables show as they are meant to, "
               "without their marks (#, **, `, |). Off, every message shows as it was written."));
    AddNote(parts, "cc-set-markdown-note2",
            Tr("A formatted message too long for its bubble ends with \"Show the whole message\", which opens it "
               "in a window of its own. Its menu saves it as a Markdown file, and Copy copies it as it was "
               "written, marks and all."));
    return parts.page;
}

// ===== MESSAGES > NEW MESSAGES =====

// ===== MESSAGES > LAST ONLINE =====
// Not a key in settings.json: the relay keeps it, for the account, so it is
// the same on every device and the relay can hold to it.

void ShowLastSeen(State* d, bool usable, bool shared, const std::string& status) {
    d->syncing = true;
    d->lastSeenSwitch->SetChecked(shared);
    d->syncing = false;
    d->lastSeenSwitch->SetDisabled(!usable);
    d->lastSeenStatus->SetText(status);
    d->lastSeenStatus->SetVisible(!status.empty());
    if (d->window) d->window->RequestRedraw();
}

void FillLastSeen(State* d) {
    if (!d->lastSeenSwitch || !d->hooks->fetchLastSeen) return;
    const int asked = ++d->lastSeenAsked;
    d->lastSeenSwitch->SetDisabled(true);
    d->hooks->fetchLastSeen([weak = d->weak_from_this(), asked](bool reached, bool supported, bool shared) {
        auto open = weak.lock();
        if (!open || open->closed || asked != open->lastSeenAsked) return;
        // Not reached: as it was last known, not as if it had been turned on.
        ShowLastSeen(open.get(), reached && supported, reached ? shared : open->lastSeenSwitch->IsChecked(),
                     !reached     ? Tr("ChatCube is not connected to its relay, which keeps this choice.")
                     : !supported ? Tr("Your relay does not keep when anyone was last online, so there is nothing to "
                                       "show or hide.")
                                  : std::string());
    });
}

void ShareLastSeen(State* d, bool shared) {
    if (d->syncing || !d->hooks->shareLastSeen) return;
    const int asked = ++d->lastSeenAsked;
    d->lastSeenSwitch->SetDisabled(true);
    d->hooks->shareLastSeen(shared, [weak = d->weak_from_this(), asked, shared](const std::string& error) {
        auto open = weak.lock();
        if (!open || open->closed || asked != open->lastSeenAsked) return;
        // Not done: the switch goes back to what still holds.
        ShowLastSeen(open.get(), true, error.empty() ? shared : !shared,
                     error.empty() ? std::string() : TrF("Not changed: {0}", error));
    });
}

std::shared_ptr<UltraCanvasContainer> BuildLastSeenPage(State* d) {
    PageParts parts = MakePage("cc-set-page-last-online", Tr("Last online"),
                               Tr("What others see in your user info while you are offline:"));
    d->lastSeenSwitch = MakeSwitch("cc-set-last-online", Tr("Show when I was last online"), true,
                                   [d](bool on) { ShareLastSeen(d, on); });
    d->lastSeenSwitch->SetDisabled(true);
    parts.body->AddChild(d->lastSeenSwitch);
    d->lastSeenStatus = MakeText("cc-set-last-online-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    d->lastSeenStatus->SetVisible(false);
    parts.body->AddChild(d->lastSeenStatus);
    AddNote(parts, "cc-set-last-online-note-1",
            Tr("On, everyone who has you as a contact and everyone in a group with you, public groups included, can "
               "see it. Off, the relay deletes the time it kept and keeps none."));
    AddNote(parts, "cc-set-last-online-note-2",
            Tr("Whether you are online at the moment is shown either way. The choice goes with your ChatCube ID, on "
               "every device; Telegram and the other networks have a setting of their own."));
    return parts.page;
}

std::shared_ptr<UltraCanvasContainer> BuildAlertsPage(State* d) {
    PageParts parts = MakePage("cc-set-page-alerts", Tr("New messages"),
                               Tr("How ChatCube tells you a message came while you look elsewhere:"));
    d->alertSoundSwitch = MakeSwitch("cc-set-alert-sound", Tr("Play a sound"), d->settings->AlertSound(),
                                     [d](bool on) {
        d->settings->SetAlertSound(on);     // which sound: Calls and sounds > Sounds
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->alertSoundSwitch);
    d->alertDesktopSwitch = MakeSwitch("cc-set-alert-desktop", Tr("Show a notification on the desktop"),
                                       d->settings->alertDesktop, [d](bool on) {
        d->settings->alertDesktop = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->alertDesktopSwitch);
    d->alertTaskbarSwitch = MakeSwitch("cc-set-alert-taskbar",
                                       Tr("Flash the taskbar button, and show the number of new messages on it and in the title"),
                                       d->settings->alertTaskbar, [d](bool on) {
        d->settings->alertTaskbar = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->alertTaskbarSwitch);
    d->resets[kPageAlerts] = [d]() {
        d->settings->SetAlertSound(true);
        d->settings->alertDesktop = true;
        d->settings->alertTaskbar = true;
        d->alertSoundSwitch->SetChecked(true);
        d->alertDesktopSwitch->SetChecked(true);
        d->alertTaskbarSwitch->SetChecked(true);
    };

    AddNote(parts, "cc-set-alert-note1",
            Tr("The sound plays for a message in another chat, or while ChatCube is not in front. The "
            "notification and the taskbar button only while ChatCube is not in front; a click on the "
            "notification opens the chat."));
    AddNote(parts, "cc-set-alert-note2",
            Tr("The number shows on the taskbar button on Windows, on the Dock icon on macOS, and on Linux on "
            "ChatCube's icon in a panel or dock that shows numbers (KDE Plasma, Dash to Dock); the title says it "
            "too, \"(3) ChatCube\"."));
    AddNote(parts, "cc-set-alert-note3",
            Tr("Nothing is announced during a call, nor for a chat muted with Mute in its menu (a right-click "
            "in the list); a muted chat's messages are not counted on the taskbar either."));
    return parts.page;
}

// ===== CALLS AND SOUNDS =====

// A dropdown in the window's look.
std::shared_ptr<UltraCanvasDropdown> MakeDropdown(const std::string& id, int width) {
    auto drop = std::make_shared<UltraCanvasDropdown>(id, 0, 0, width, kControlHeight);
    drop->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(drop, [](UltraCanvasDropdown& dd) {
        DropdownStyle st = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), dd.GetStyle());
        st.fontSize = kTextFontSize;
        st.cornerRadius = 6.0f;
        dd.SetStyle(st);
    });
    return drop;
}

// What a control is, then the control: one line of a page.
std::shared_ptr<UltraCanvasContainer> MakeFieldRow(const std::string& id, const std::string& name,
                                                   const std::shared_ptr<UltraCanvasUIElement>& control) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->size.width = CSSLayout::Dimension::Px(kTextWidth);
    row->SetPadding(4, 0, 4, 0);
    auto label = MakeText(id + "-name", name, 150);
    label->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(label);
    row->AddChild(control);
    return row;
}

// ----- Devices -----

// The dropdown of one kind of device: the system's own choice first, then
// the devices there are, then - chosen but not there - the one unplugged.
// True when the choice was found under another id (by its name) and was
// brought up to date.
bool FillDeviceDrop(const std::shared_ptr<UltraCanvasDropdown>& drop, const std::vector<DeviceEntry>& list,
                    DeviceChoice& choice) {
    if (!drop) return false;
    bool renamed = false;
    drop->ClearItems();
    drop->AddItem(Tr("The system's choice"), "");
    for (const DeviceEntry& entry : list) drop->AddItem(entry.name, entry.id);
    int selected = 0;
    if (!choice.IsDefault()) {
        const int at = FindDevice(choice, list);
        if (at >= 0) {
            const DeviceEntry& entry = list[static_cast<size_t>(at)];
            renamed = entry.id != choice.id;
            choice.id = entry.id;
            choice.name = entry.name;
            selected = at + 1;
        } else {
            drop->AddItem(TrF("{0} (not connected)", choice.name.empty() ? choice.id : choice.name), choice.id);
            selected = static_cast<int>(list.size()) + 1;
        }
    }
    drop->SetSelectedIndex(selected, false);
    return renamed;
}

// Under the four choices: what a call going on could not open of them, and
// what it uses instead ("": nothing to say).
void ShowDeviceNote(State* d, const std::string& note) {
    if (!d->deviceStatus) return;
    d->deviceStatus->SetText(note);
    if (d->window) {
        d->window->InvalidateLayout();
        d->window->RequestRedraw();
    }
}

// The devices as chosen now, applied and saved, and what came of it.
void ApplyCallDeviceChoice(State* d) {
    ApplyAndSave(d);
    ShowDeviceNote(d, d->hooks->deviceNote ? d->hooks->deviceNote() : std::string());
}

// The devices read again, and the four dropdowns with them. `apply`: the
// choices handed on again also when they are the same - a call that found no
// microphone tries once more.
void FillCallDevices(State* d, bool apply = false) {
    if (!d->microphoneDrop) return;
    d->microphones = ListMicrophones();
    d->speakers = ListSpeakers();
    d->cameras = ListCameras();
    CallDevices& chosen = d->settings->devices;
    bool renamed = FillDeviceDrop(d->microphoneDrop, d->microphones, chosen.microphone);
    renamed = FillDeviceDrop(d->speakerDrop, d->speakers, chosen.speaker) || renamed;
    renamed = FillDeviceDrop(d->ringerDrop, d->speakers, chosen.ringer) || renamed;
    renamed = FillDeviceDrop(d->cameraDrop, d->cameras, chosen.camera) || renamed;
    // A device the system gave another id since: the calls get the new one.
    if (renamed || apply) ApplyCallDeviceChoice(d);
    else ShowDeviceNote(d, std::string());
}

std::shared_ptr<UltraCanvasContainer> BuildCallDevicesPage(State* d) {
    PageParts parts = MakePage("cc-set-page-call-devices", Tr("Devices"),
                               Tr("The microphone, the speaker and the camera ChatCube uses:"));
    // One kind of device: its dropdown, and the choice it sets.
    auto add = [d, &parts](const char* key, const std::string& name, std::shared_ptr<UltraCanvasDropdown>& drop,
                           DeviceChoice CallDevices::*which, std::vector<DeviceEntry> State::*list) {
        drop = MakeDropdown(std::string("cc-set-device-") + key, 280);
        drop->onSelectionChanged = [d, which, list](int, const DropdownItem& item) {
            DeviceChoice choice;
            choice.id = item.value;
            for (const DeviceEntry& entry : d->*list)
                if (entry.id == choice.id) choice.name = entry.name;
            // Chosen again while unplugged: its name stays.
            if (!choice.id.empty() && choice.name.empty() && (d->settings->devices.*which).id == choice.id)
                choice.name = (d->settings->devices.*which).name;
            d->settings->devices.*which = choice;
            ApplyCallDeviceChoice(d);
        };
        parts.body->AddChild(MakeFieldRow(std::string("cc-set-device-row-") + key, name, drop));
    };
    add("microphone", Tr("Microphone"), d->microphoneDrop, &CallDevices::microphone, &State::microphones);
    add("speaker", Tr("Speaker or headphones"), d->speakerDrop, &CallDevices::speaker, &State::speakers);
    add("ringer", Tr("The ring and other sounds"), d->ringerDrop, &CallDevices::ringer, &State::speakers);
    add("camera", Tr("Camera"), d->cameraDrop, &CallDevices::camera, &State::cameras);
    auto row = MakeButtonRow("cc-set-device-buttons");
    row->AddChild(MakeButton("cc-set-device-refresh", Tr("Look for devices again"), 200,
                             [d]() { FillCallDevices(d, true); }));
    parts.body->AddChild(row);
    d->deviceStatus = MakeText("cc-set-device-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    parts.body->AddChild(d->deviceStatus);
    d->resets[kPageCallDevices] = [d]() {
        d->settings->devices = CallDevices();
        FillCallDevices(d);
    };
    AddNote(parts, "cc-set-device-note1",
            Tr("The system's choice is whatever the computer uses by itself; it changes when headphones are "
               "plugged in. A change here applies at once, in a call that is going on too."));
    AddNote(parts, "cc-set-device-note2",
            Tr("A device that is not connected stays chosen: the system's own is used until it is back. Try "
               "what you chose on the Test page."));
    return parts.page;
}

// ----- Test -----

void ShowMicrophoneTest(State* d, const MicrophoneTest::Progress& p) {
    if (!d->micTestStatus) return;
    using Phase = MicrophoneTest::Phase;
    const bool running = p.phase == Phase::Recording || p.phase == Phase::Playing;
    d->micTestButton->SetText(running ? Tr("Stop") : Tr("Test the microphone"));
    d->micLevel->SetValue(p.phase == Phase::Recording ? static_cast<double>(p.level) * 100.0 : 0.0);
    std::string text;
    switch (p.phase) {
        case Phase::Idle:
            text = Tr("Five seconds of what the microphone hears, played back to you.");
            break;
        case Phase::Recording:
            text = Tr("Speak now\xE2\x80\xA6");
            break;
        case Phase::Playing:
            text = Tr("Listen: this is what the microphone heard.");
            break;
        case Phase::Done:
            text = p.loudest < MicrophoneTest::kSilence
                       ? Tr("The microphone heard nothing. Is it switched off, or is another one the right one? "
                            "Choose it under Devices.")
                       : Tr("Did you hear yourself? Then the microphone and the speaker work. If not, choose "
                            "another speaker under Devices.");
            break;
        case Phase::Failed:
            if (p.noMicrophone)
                text = p.error.empty() ? Tr("The microphone could not be opened.")
                                       : TrF("The microphone could not be opened: {0}", p.error);
            else
                text = p.error.empty() ? Tr("The speaker could not be opened.")
                                       : TrF("The speaker could not be opened: {0}", p.error);
            break;
    }
    d->micTestStatus->SetText(text);
    if (d->window) {
        d->window->InvalidateLayout();
        d->window->RequestRedraw();
    }
}

void HideCamera(State* d) {
    if (d->cameraPreview) d->cameraPreview->Stop();
    if (d->cameraTile) {
        d->cameraTile->ClearFrame();
        d->cameraTile->SetVisible(false);
    }
    if (d->cameraTestButton) d->cameraTestButton->SetText(Tr("Show the camera's picture"));
    if (d->window) {
        d->window->InvalidateLayout();
        d->window->RequestRedraw();
    }
}

// Leaving the page, closing the window: no device stays open.
void StopDeviceTests(State* d) {
    if (d->microphoneTest && d->microphoneTest->IsRunning()) d->microphoneTest->Stop();
    if (d->cameraPreview && d->cameraPreview->IsRunning()) {
        HideCamera(d);
        if (d->cameraTestStatus) d->cameraTestStatus->SetText("");
    }
}

void ToggleMicrophoneTest(State* d) {
    if (!d->microphoneTest) return;
    if (d->microphoneTest->IsRunning()) {
        d->microphoneTest->Stop();
        return;
    }
    if (d->hooks->inCall && d->hooks->inCall()) {
        d->micTestStatus->SetText(Tr("Not during a call: the microphone is the call's."));
        if (d->window) d->window->RequestRedraw();
        return;
    }
    if (d->hooks->mediaPermission && !d->hooks->mediaPermission(false, [d]() { ToggleMicrophoneTest(d); })) return;
    MicrophoneTest::Progress first;
    first.phase = MicrophoneTest::Phase::Recording;
    ShowMicrophoneTest(d, first);
    d->microphoneTest->Start(d->settings->devices.microphone, d->settings->devices.speaker);
}

void ToggleCamera(State* d) {
    if (!d->cameraPreview) return;
    if (d->cameraPreview->IsRunning()) {
        HideCamera(d);
        d->cameraTestStatus->SetText("");
        return;
    }
    if (d->hooks->inCall && d->hooks->inCall()) {
        d->cameraTestStatus->SetText(Tr("Not during a call: the camera is the call's."));
        if (d->window) d->window->RequestRedraw();
        return;
    }
    if (d->hooks->mediaPermission && !d->hooks->mediaPermission(true, [d]() { ToggleCamera(d); })) return;
    // The tile takes pictures from any thread, and is there for as long as
    // the preview runs (StopDeviceTests, and the order they are destroyed in).
    UltraCanvasVideoTile* tile = d->cameraTile.get();
    std::string error;
    const bool started = d->cameraPreview->Start(d->settings->devices.camera,
        [tile](const uint8_t* rgba, int width, int height) { tile->PushFrame(rgba, width, height); }, error);
    if (!started) {
        d->cameraTestStatus->SetText(error.empty() ? Tr("The camera could not be opened.")
                                                   : TrF("The camera could not be opened: {0}", error));
        if (d->window) d->window->RequestRedraw();
        return;
    }
    d->cameraTile->SetVisible(true);
    d->cameraTestButton->SetText(Tr("Hide the camera's picture"));
    d->cameraTestStatus->SetText("");
    if (d->window) {
        d->window->InvalidateLayout();
        d->window->RequestRedraw();
    }
}

std::shared_ptr<UltraCanvasContainer> BuildCallTestPage(State* d) {
    PageParts parts = MakePage("cc-set-page-call-test", Tr("Test"),
                               Tr("Try the devices chosen under Devices before a call:"));
    d->microphoneTest = std::make_unique<MicrophoneTest>([](std::function<void()> run) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(run));
    });
    d->microphoneTest->onProgress = [d](const MicrophoneTest::Progress& p) { ShowMicrophoneTest(d, p); };
    d->cameraPreview = std::make_unique<CameraPreview>();

    // ----- the microphone, and the speaker with it -----
    auto micRow = MakeButtonRow("cc-set-test-mic-row");
    d->micTestButton = MakeButton("cc-set-test-mic", Tr("Test the microphone"), 200, [d]() { ToggleMicrophoneTest(d); },
                                  "mic");
    micRow->AddChild(d->micTestButton);
    // How loud the microphone is while it listens. A display, not a control.
    d->micLevel = std::make_shared<UltraCanvasGaugeDiagramElement>("cc-set-test-mic-level", 0, 0, 220, 10);
    d->micLevel->SetMode(GaugeMode::LinearBar);
    d->micLevel->SetOrientation(GaugeOrientation::Horizontal);
    d->micLevel->SetMinValue(0.0);
    d->micLevel->SetMaxValue(100.0);
    d->micLevel->SetValue(0.0);
    d->micLevel->SetTitle("");
    d->micLevel->SetUnit("");
    d->micLevel->SetShowLabels(false);
    d->micLevel->SetDisabled(true);
    d->micLevel->size.width = CSSLayout::Dimension::Px(220);
    d->micLevel->size.height = CSSLayout::Dimension::Px(10);
    d->micLevel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(d->micLevel, [](UltraCanvasGaugeDiagramElement& g) {
        g.SetGaugeColor(L().accent);
        g.SetTrackColor(L().line);
        g.SetBackgroundColor(L().panel);
    });
    micRow->AddChild(d->micLevel);
    parts.body->AddChild(micRow);
    d->micTestStatus = MakeText("cc-set-test-mic-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    parts.body->AddChild(d->micTestStatus);
    ShowMicrophoneTest(d, MicrophoneTest::Progress());

    // ----- the speaker alone -----
    if (d->hooks->sounds) {
        auto speakerRow = MakeButtonRow("cc-set-test-speaker-row");
        speakerRow->SetMargin(8, 0, 0, 0);
        speakerRow->AddChild(MakeButton("cc-set-test-speaker", Tr("Test the speaker"), 200, [d]() {
            // The ring, once, on the device the other side's voice comes from.
            const DeviceChoice& speaker = d->settings->devices.speaker;
            d->hooks->sounds->Preview(SoundEvent::Ring, SoundChoice(), speaker.id, speaker.name);
        }));
        parts.body->AddChild(speakerRow);
    }

    // ----- the camera -----
    auto cameraRow = MakeButtonRow("cc-set-test-camera-row");
    cameraRow->SetMargin(8, 0, 0, 0);
    d->cameraTestButton = MakeButton("cc-set-test-camera", Tr("Show the camera's picture"), 240,
                                     [d]() { ToggleCamera(d); }, "video");
    cameraRow->AddChild(d->cameraTestButton);
    parts.body->AddChild(cameraRow);
    d->cameraTile = std::make_shared<UltraCanvasVideoTile>("cc-set-test-camera-picture", 0, 0, 240, 180);
    d->cameraTile->SetMirrored(true);       // as a call's self view
    d->cameraTile->SetCaption(Tr("Starting camera\xE2\x80\xA6"));
    d->cameraTile->size.width = CSSLayout::Dimension::Px(240);
    d->cameraTile->size.height = CSSLayout::Dimension::Px(180);
    d->cameraTile->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->cameraTile->SetVisible(false);
    parts.body->AddChild(d->cameraTile);
    d->cameraTestStatus = MakeText("cc-set-test-camera-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    parts.body->AddChild(d->cameraTestStatus);

    AddNote(parts, "cc-set-test-note1",
            Tr("The microphone's test records five seconds and plays them back on the speaker chosen for calls. "
               "With loudspeakers, not headphones, keep quiet while it plays."));
    AddNote(parts, "cc-set-test-note2",
            Tr("During a call the microphone and the camera are the call's, and nothing is tried here."));
    return parts.page;
}

// ----- Incoming calls -----

std::shared_ptr<UltraCanvasContainer> BuildIncomingCallsPage(State* d) {
    PageParts parts = MakePage("cc-set-page-incoming", Tr("Incoming calls"),
                               Tr("What ChatCube does when someone calls you, besides ringing:"));
    d->callToFrontSwitch = MakeSwitch("cc-set-call-front", Tr("Bring ChatCube to the front"),
                                      d->settings->callToFront, [d](bool on) {
        d->settings->callToFront = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->callToFrontSwitch);
    d->callNotifySwitch = MakeSwitch("cc-set-call-notify",
                                     Tr("Show a notification on the desktop, with Accept and Decline"),
                                     d->settings->callNotify, [d](bool on) {
        d->settings->callNotify = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->callNotifySwitch);
    d->resets[kPageIncoming] = [d]() {
        d->settings->callToFront = true;
        d->settings->callNotify = true;
        d->callToFrontSwitch->SetChecked(true);
        d->callNotifySwitch->SetChecked(true);
    };
    AddNote(parts, "cc-set-incoming-note1",
            Tr("Some systems let no window come to the front by itself. ChatCube's button on the taskbar "
               "flashes there, and the notification says who is calling."));
    AddNote(parts, "cc-set-incoming-note2",
            Tr("The notification shows only while ChatCube is not in front, and goes when the call is answered "
               "or over. The ring is chosen on the Sounds page."));
    return parts.page;
}

// ----- Sounds -----

constexpr const char* kSoundChooseFile = "choose-file";

// An event's dropdown: ChatCube's own sound, none, the file chosen (when
// one is), and the way to choose one.
void FillSoundDrop(State* d, size_t index) {
    const SoundEvent event = kAllSoundEvents[index];
    const SoundChoice& choice = d->settings->sounds.Get(event);
    auto& drop = d->soundDrops[index];
    drop->ClearItems();
    drop->AddItem(Tr("ChatCube's sound"), "default");
    drop->AddItem(Tr("No sound"), "none");
    int selected = choice.kind == SoundChoice::Kind::Silent ? 1 : 0;
    if (choice.kind == SoundChoice::Kind::File) {
        // The file's name; its folder is in the tooltip.
        drop->AddItem(PathToUtf8(PathFromUtf8(choice.file).filename()), choice.file);
        selected = 2;
    }
    drop->AddItem(Tr("Choose a sound file\xE2\x80\xA6"), kSoundChooseFile);
    drop->SetSelectedIndex(selected, false);
    drop->SetTooltip(choice.kind == SoundChoice::Kind::File ? choice.file : std::string());
}

void ChooseSoundFile(State* d, size_t index) {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Choose a sound file")).SetParentWindow(d->window.get());
    UltraCanvasFileLoader::AddLoadTypes(opts, Tr("Sound files"), {MediaFormatCategory::Audio});
    opts.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    std::weak_ptr<State> weak = d->weak_from_this();
    UltraCanvasFileLoader::OpenFileDialog(opts, [weak, index](DialogResult result, const std::string& path) {
        auto state = weak.lock();
        if (!state || state->closed) return;
        State* d = state.get();
        if (result == DialogResult::OK && !path.empty()) {
            SoundChoice choice;
            choice.kind = SoundChoice::Kind::File;
            choice.file = path;
            d->settings->sounds.Set(kAllSoundEvents[index], choice);
            ApplyAndSave(d);
        }
        // Chosen, or given up: the dropdown says what is set.
        FillSoundDrop(d, index);
        if (d->window) d->window->RequestRedraw();
    });
}

std::shared_ptr<UltraCanvasContainer> BuildSoundsPage(State* d) {
    PageParts parts = MakePage("cc-set-page-sounds", Tr("Sounds"), Tr("What you hear, and when:"));
    d->soundDrops.clear();
    for (size_t index = 0; index < kAllSoundEvents.size(); ++index) {
        const SoundEvent event = kAllSoundEvents[index];
        const std::string key = SoundEventKey(event);
        auto controls = std::make_shared<UltraCanvasContainer>("cc-set-sound-controls-" + key);
        controls->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        controls->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        auto drop = MakeDropdown("cc-set-sound-" + key, 200);
        drop->onSelectionChanged = [d, index](int, const DropdownItem& item) {
            if (item.value == kSoundChooseFile) {
                ChooseSoundFile(d, index);
                return;
            }
            d->settings->sounds.Set(kAllSoundEvents[index], SoundChoice::FromSetting(item.value));
            ApplyAndSave(d);
            d->soundDrops[index]->SetTooltip(item.value != "default" && item.value != "none" ? item.value
                                                                                               : std::string());
        };
        d->soundDrops.push_back(drop);
        controls->AddChild(drop);
        if (d->hooks->sounds) {
            controls->AddChild(MakeButton("cc-set-sound-play-" + key, Tr("Play"), 70, [d, event]() {
                d->hooks->sounds->Preview(event, d->settings->sounds.Get(event));
            }));
        }
        parts.body->AddChild(MakeFieldRow("cc-set-sound-row-" + key, SoundEventName(event), controls));
        FillSoundDrop(d, index);
    }
    d->resets[kPageSounds] = [d]() {
        d->settings->sounds = SoundChoices();
        for (size_t index = 0; index < d->soundDrops.size(); ++index) FillSoundDrop(d, index);
    };
    AddNote(parts, "cc-set-sounds-note1",
            Tr("The ring and the calling tone go on until the call is answered or over. A sound file that "
               "cannot be played gives way to ChatCube's own sound."));
    AddNote(parts, "cc-set-sounds-note2",
            Tr("A message that came is heard while it is in another chat or ChatCube is not in front - never "
               "during a call, and never for a muted chat. The sounds play on the device chosen for them on the "
               "Devices page."));
    return parts.page;
}

// ===== MESSAGES > BLOCKED PEOPLE =====

void FillBlocked(State* d) {
    if (!d->blockedBox || !d->hooks->blocked) return;
    d->hooks->blocked([d](const std::string& error, std::vector<ChatCubeSettingsWindow::Person> people) {
        if (d->closed) return;
        d->blockedBox->ClearChildren();
        if (!error.empty() || people.empty()) {
            d->blockedBox->AddChild(MakeText("cc-set-blocked-none", error.empty() ? Tr("Nobody is blocked.") : error,
                                             kTextWidth, kTextFontSize, &Look::inkMuted));
        }
        int n = 0;
        for (const ChatCubeSettingsWindow::Person& person : people) {
            const std::string id = "cc-set-blocked-" + std::to_string(n++);
            auto block = std::make_shared<UltraCanvasContainer>(id);
            block->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Start);
            block->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            block->size.width = CSSLayout::Dimension::Px(kTextWidth);
            OnLook(block, [](UltraCanvasContainer& c) {
                c.SetBackgroundColor(L().panel);
                c.SetBorders(1.0f, L().line, 8.0f);
            });
            block->SetPadding(8, 12, 8, 12);
            auto name = MakeLabel(id + "-name", person.name, 11.0f);
            name->SetFontWeight(FontWeight::Bold);
            block->AddChild(name);
            block->AddChild(MakeText(id + "-id", GroupUserId(person.id), kTextWidth - 26, kTextFontSize, &Look::inkMuted));
            auto row = MakeButtonRow(id + "-row");
            row->size.width = CSSLayout::Dimension::Px(kTextWidth - 26);
            row->AddChild(MakeButton(id + "-unblock", Tr("Unblock"), 110, [d, person]() {
                if (!d->hooks->unblock) return;
                d->hooks->unblock(person.id, [d, person](const std::string& why) {
                    if (d->closed) return;
                    if (!why.empty())
                        UltraCanvasAlert::Error(TrF("Could not unblock {0}: {1}", person.name, why), Tr("Blocked people"),
                                                nullptr, d->window.get());
                    FillBlocked(d);
                });
            }));
            block->AddChild(row);
            d->blockedBox->AddChild(block);
        }
        if (d->window) d->window->RequestRedraw();
    });
}

std::shared_ptr<UltraCanvasContainer> BuildBlockedPage(State* d) {
    PageParts parts = MakePage("cc-set-page-blocked", Tr("Blocked people"), Tr("Nothing these people send reaches you:"));
    d->blockedBox = std::make_shared<UltraCanvasContainer>("cc-set-blocked");
    d->blockedBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->blockedBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    parts.body->AddChild(d->blockedBox);
    AddNote(parts, "cc-set-blocked-note",
            Tr("You block someone in the menu of their chat, or when they first write to you. They are not told. "
            "Once unblocked, they have to ask again."));
    return parts.page;
}

// ===== NETWORKS > ACCOUNTS =====

void FillAccounts(State* d) {
    if (!d->accountsBox) return;
    d->accountsBox->ClearChildren();
    const std::vector<ChatCubeSettingsWindow::Account> accounts =
        d->hooks->accounts ? d->hooks->accounts() : std::vector<ChatCubeSettingsWindow::Account>();
    int n = 0;
    for (const auto& account : accounts) {
        const std::string id = "cc-set-account-" + std::to_string(n++);
        auto block = std::make_shared<UltraCanvasContainer>(id);
        block->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        block->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        block->size.width = CSSLayout::Dimension::Px(kTextWidth);
        OnLook(block, [](UltraCanvasContainer& c) {
            c.SetBackgroundColor(L().panel);
            c.SetBorders(1.0f, L().line, 8.0f);
        });
        block->SetPadding(8, 12, 8, 12);
        auto name = MakeLabel(id + "-name", account.name, 11.0f);
        name->SetFontWeight(FontWeight::Bold);
        block->AddChild(name);
        block->AddChild(MakeText(id + "-state", account.state, kTextWidth - 26, kTextFontSize, &Look::inkMuted));
        if (account.providerId == "direct") {
            const std::string myId = d->hooks->myId ? d->hooks->myId() : std::string();
            if (!myId.empty()) {
                auto idText = MakeText(id + "-id", TrF("My ChatCube ID: {0}", GroupUserId(myId)), kTextWidth - 26);
                idText->SetSelectable(true);
                block->AddChild(idText);
                auto row = MakeButtonRow(id + "-row");
                row->size.width = CSSLayout::Dimension::Px(kTextWidth - 26);
                row->AddChild(MakeButton(id + "-copy", Tr("Copy my ID"), 130, [d]() {
                    if (d->hooks->copyMyId) d->hooks->copyMyId();
                }, "copy"));
                block->AddChild(row);
            }
        } else if (account.canSignOut) {
            auto row = MakeButtonRow(id + "-row");
            row->size.width = CSSLayout::Dimension::Px(kTextWidth - 26);
            const std::string providerId = account.providerId;
            const std::string networkName = account.name;
            row->AddChild(MakeButton(id + "-signout", Tr("Sign out"), 110, [d, providerId, networkName]() {
                UltraCanvasAlert::Confirm(
                    TrF("Sign out of {0}? Its conversations leave the list, and signing in again "
                        "asks for the password or the code once more.", networkName),
                    Tr("ChatCube - Sign out"),
                    [d, providerId](bool yes) {
                        if (!yes || d->closed) return;
                        if (d->hooks->signOut) d->hooks->signOut(providerId);
                        FillAccounts(d);
                    },
                    d->window.get());
            }));
            block->AddChild(row);
        }
        d->accountsBox->AddChild(block);
    }
    if (d->window) d->window->RequestRedraw();
}

std::shared_ptr<UltraCanvasContainer> BuildAccountsPage(State* d) {
    PageParts parts = MakePage("cc-set-page-accounts", Tr("Accounts"), Tr("The networks ChatCube talks through, and where each stands:"));
    d->accountsBox = std::make_shared<UltraCanvasContainer>("cc-set-accounts");
    d->accountsBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->accountsBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    parts.body->AddChild(d->accountsBox);
    FillAccounts(d);

    AddNote(parts, "cc-set-accounts-note1",
            Tr("Signing in to Matrix, Telegram or Mastodon is done from the sidebar, with the Matrix, Telegram "
            "and Mastodon buttons under your ChatCube ID."));
    AddNote(parts, "cc-set-accounts-note-teams",
            Tr("Mattermost and Zulip, the team chats, have their buttons in the row below: your server, "
            "your user name or e-mail and your password - and the code from your authenticator app when your "
            "account asks for one."));
    AddNote(parts, "cc-set-accounts-note-signal",
            Tr("Signal links this computer to the Signal account on your phone, as Signal Desktop does: a QR "
            "code to scan in Signal's Linked devices. ChatCube talks to Signal through signal-cli, which must "
            "be installed (it needs Java 21), or through a signal-cli daemon whose address you give."));
    AddNote(parts, "cc-set-accounts-note-xmpp",
            Tr("XMPP (Jabber), beside Signal, signs in with your address and password; ChatCube finds your "
            "server from the address and connects over TLS, or through WebSocket where the server offers only that."));
    AddNote(parts, "cc-set-accounts-note-irc",
            Tr("IRC, in the last row, connects to a server with your nickname - over TLS unless the address "
            "starts with irc:// - and signs in with your password when the nickname is registered. Type a "
            "#channel in Add to join it."));
    AddNote(parts, "cc-set-accounts-note2",
            Tr("Your ChatCube ID is a key made on this computer and has no password; there is nothing to sign "
            "out of. Send the ID to the people who should reach you."));
    return parts.page;
}

// ===== NETWORKS > DEVICES =====
// One ChatCube ID on several devices. The list is what the ID signed (the
// provider's), with what the relay tells its owner of each device. A device
// is linked from the main one: the new device shows a pairing code, which is
// typed here; the two then show a number the owner compares, and each asks.

void ShowLinkStep(State* d, const UltraIMDeviceLink& link);
void FillDevices(State* d);
void AskForHistory(State* d, UltraIMHistoryScope scope);
void ChangeLogoutHow(State* d);

using DeviceRow = ChatCubeSettingsWindow::Device;

std::string DeviceTitle() { return TrC("account", "Devices"); }

std::string NameOf(const DeviceRow& device) {
    if (!device.name.empty()) return device.name;
    return device.isMain ? Tr("Main device") : Tr("Linked device");
}

// What came of something asked of the provider: said when it failed, and the
// list read again either way.
std::function<void(const std::string&)> AfterDeviceAction(State* d, std::function<void()> then = nullptr) {
    return [d, then](const std::string& why) {
        if (d->closed) return;
        if (!why.empty()) UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
        else if (then) then();
        FillDevices(d);
    };
}

// The same for what the owner confirms by a link e-mailed to them. The relay
// answers once its mail server took the e-mail, which may take a while: the
// line under the list says so meanwhile. `notSent`: what to say when no e-mail
// went out, and so no link comes.
UltraIMResultCallback AfterMailedLink(State* d, const std::string& notSent, std::function<void()> then) {
    if (d->logoutHow) {
        d->logoutHow->SetText(Tr("Sending\xE2\x80\xA6"));
        d->logoutHow->SetVisible(true);
        if (d->window) d->window->RequestRedraw();
    }
    return [after = AfterDeviceAction(d, std::move(then)), notSent](const UltraIMResult& r) {
        after(r ? std::string() : r.code == UltraIMResultCode::PluginError ? notSent : r.message);
    };
}

// And for what an authenticator's code confirms at once.
UltraIMResultCallback AfterLogoutCode(State* d, std::function<void()> then) {
    return [after = AfterDeviceAction(d, std::move(then))](const UltraIMResult& r) {
        after(r ? std::string() : r.message);
    };
}

// A question with a heading, answered yes or no.
void AskDevice(State* d, const std::string& heading, const std::string& message, std::function<void(bool)> answer) {
    AlertOptions ask;
    ask.severity = AlertSeverity::Question;
    ask.title = DeviceTitle();
    ask.heading = heading;
    ask.message = message;
    ask.buttons = DialogButtons::YesNo;
    ask.defaultButton = DialogButton::No;
    ask.parent = d->window.get();
    ask.onResult = [d, answer](DialogResult r) {
        if (!d->closed) answer(r == DialogResult::Yes);
    };
    UltraCanvasAlert::Show(ask);
}

void TypeForDevice(State* d, const std::string& prompt, const std::string& value, int maxLength,
                   std::function<void(const std::string&)> typed) {
    InputDialogConfig input;
    input.title = DeviceTitle();
    input.inputLabel = prompt;
    input.defaultValue = value;
    input.maxLength = maxLength;
    input.width = 460;
    UltraCanvasDialogManager::ShowInputDialog(input, [d, typed](DialogResult r, const std::string& text) {
        if (!d->closed && r == DialogResult::OK) typed(text);
    }, d->window.get());
}

void RenameDevice(State* d, const DeviceRow& device) {
    if (!d->hooks->renameDevice) return;
    const std::string id = device.id;
    TypeForDevice(d, Tr("The name of this device, as you see it in this list:"), device.name, 40,
                  [d, id](const std::string& name) {
        d->hooks->renameDevice(id, name, [d](const std::string& why) {
            if (d->closed) return;
            if (!why.empty())
                UltraCanvasAlert::Error(TrF("The name could not be saved: {0}", why), DeviceTitle(), nullptr,
                                        d->window.get());
            FillDevices(d);
        });
    });
}

// Removed on the main device - and whether the device is to delete its chats too.
void RemoveDevice(State* d, const DeviceRow& device) {
    if (!d->hooks->removeDevice) return;
    const std::string id = device.id, name = NameOf(device);
    std::string what = Tr("It receives nothing more, and cannot come back with the key it has - to use it again, "
                          "link it again. What is on it now stays readable to whoever holds it.");
    if (device.keepsSpareKey)
        what += " " + Tr("It keeps your spare key: give another device one afterwards.");
    AskDevice(d, TrF("Remove \"{0}\" from your ChatCube ID?", name), what, [d, id, name](bool yes) {
        if (!yes) return;
        AskDevice(d, TrF("Should \"{0}\" also delete the chats kept on it?", name),
                  Tr("It does so the next time it connects; a device in somebody else's hands will not. Either "
                     "way it is removed now."),
                  [d, id](bool erase) { d->hooks->removeDevice(id, erase, AfterDeviceAction(d)); });
    });
}

void SignOutOfThisDevice(State* d, bool keepsSpareKey) {
    if (!d->hooks->leaveDevice) return;
    std::string what = Tr("It receives nothing more. To use it again, link it again from your main device.");
    if (keepsSpareKey) what += " " + Tr("The spare key kept on this device is deleted with it.");
    AskDevice(d, Tr("Sign this device out of your ChatCube ID?"), what, [d](bool yes) {
        if (!yes) return;
        AskDevice(d, Tr("Also delete the chats kept on this device?"),
                  Tr("Kept, they are there again when this device is linked to your ChatCube ID again. Either "
                     "way it is signed out now."),
                  [d](bool erase) {
            // (Signed out, the window's owner closes it: the ID is gone from here.)
            d->hooks->leaveDevice(erase, [d](const std::string& why) {
                if (!d->closed && !why.empty())
                    UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
            });
        });
    });
}

// Logged out at the relay, at once - which the owner confirms by e-mail.
void LogOutDevice(State* d, const DeviceRow& device, const UltraIMDeviceSafety& safety) {
    if (!d->hooks->logOutDevice) return;
    const std::string id = device.id, name = NameOf(device), address = safety.logOutAddress;
    // Confirmed by the code of the authenticator the owner set up for it:
    // typed here, and the device is logged out at once.
    if (safety.logOutByCode) {
        AskDevice(d, TrF("Log \"{0}\" out now?", name),
                  device.isMain
                      ? Tr("Do this when your main device is lost or stolen. It is let in no more and is sent "
                           "nothing; a device that keeps a spare key can then take its place. You confirm it with "
                           "the code of your authenticator.")
                      : Tr("Do this when the device is lost or stolen. It is let in no more and is sent nothing, "
                           "until your main device lets it back in or removes it. You confirm it with the code of "
                           "your authenticator."),
                  [d, id, name](bool yes) {
            if (!yes) return;
            TypeForDevice(d, Tr("The 6-digit code your authenticator shows for \"ChatCube logout\":"), std::string(), 12,
                          [d, id, name](const std::string& code) {
                d->hooks->logOutDevice(id, code, AfterLogoutCode(d, [d, name]() {
                    UltraCanvasAlert::Info(TrF("\"{0}\" is logged out.", name), DeviceTitle(), nullptr,
                                           d->window.get());
                }));
            });
        });
        return;
    }
    AskDevice(d, TrF("Log \"{0}\" out now?", name),
              device.isMain
                  ? Tr("Do this when your main device is lost or stolen. It is let in no more and is sent nothing; a "
                       "device that keeps a spare key can then take its place. You confirm it by a link that is "
                       "e-mailed to you - nothing is logged out before.")
                  : Tr("Do this when the device is lost or stolen. It is let in no more and is sent nothing, until "
                       "your main device lets it back in or removes it. You confirm it by a link that is e-mailed "
                       "to you - nothing is logged out before."),
              [d, id, name, address, isMain = device.isMain](bool yes) {
        if (!yes) return;
        // (Removing, on the main device, needs no e-mail - unless the main device is the one that is gone.)
        const std::string notSent =
            isMain ? TrF("The e-mail with the link could not be sent, so \"{0}\" is not logged out. Try again later.",
                         name)
                   : TrF("The e-mail with the link could not be sent, so \"{0}\" is not logged out. Try again later, "
                         "or remove the device on your main device.", name);
        d->hooks->logOutDevice(id, std::string(), AfterMailedLink(d, notSent, [d, name, address]() {
            UltraCanvasAlert::Info(
                address.empty() ? TrF("A link was e-mailed to you. Open it and confirm there: \"{0}\" is logged out "
                                      "at once then.", name)
                                : TrF("A link was e-mailed to {1}. Open it and confirm there: \"{0}\" is logged out "
                                      "at once then.", name, address),
                DeviceTitle(), nullptr, d->window.get());
        }));
    });
}

// The words typed back - again while they are not the ones shown.
void TypeSpareKeyBack(State* d, const std::string& name) {
    TypeForDevice(d, Tr("Type the six words you wrote down, in their order:"), std::string(), 200,
                  [d, name](const std::string& typed) {
        d->hooks->giveSpareKey(typed, [d, name](const std::string& why) {
            if (d->closed) return;
            if (!why.empty()) {
                UltraCanvasAlert::Error(why, DeviceTitle(), [d, name](DialogResult) {
                    if (!d->closed) TypeSpareKeyBack(d, name);
                }, d->window.get());
                return;
            }
            UltraCanvasAlert::Info(TrF("The spare key is on its way to \"{0}\", which keeps it from the moment it is "
                                       "online. Keep the six words on paper, and not with that device.", name),
                                   DeviceTitle(), nullptr, d->window.get());
            FillDevices(d);
        });
    });
}

void KeepSpareKeyOn(State* d, const DeviceRow& device) {
    if (!d->hooks->makeSpareKey || !d->hooks->giveSpareKey) return;
    const std::string id = device.id, name = NameOf(device);
    AskDevice(d, TrF("Keep a spare key on \"{0}\"?", name),
              TrF("Should this main device be lost, \"{0}\" becomes the main device with the spare key - a copy of "
                  "your ChatCube ID's key that only a passphrase opens. ChatCube draws the passphrase: six words, "
                  "shown once. Write them down on paper and keep them away from \"{0}\" - whoever has both has "
                  "your ChatCube ID.", name),
              [d, id, name](bool yes) {
        if (!yes) return;
        d->hooks->makeSpareKey(id, [d, name](const std::string& why, std::vector<std::string> words) {
            if (d->closed) return;
            if (!why.empty()) return UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
            std::string shown;
            int place = 0;
            for (const std::string& word : words)
                shown += (shown.empty() ? "" : "    ") + std::to_string(++place) + ". " + word;
            AlertOptions show;
            show.severity = AlertSeverity::Info;
            show.showIcon = false;
            show.title = DeviceTitle();
            show.heading = shown;
            show.message = Tr("Write these six words down now, in this order. They are not shown again and are kept "
                              "nowhere - next you type them back.");
            show.parent = d->window.get();
            show.onResult = [d, name](DialogResult) {
                if (!d->closed) TypeSpareKeyBack(d, name);
            };
            UltraCanvasAlert::Show(show);
        });
    });
}

void TypeSpareKeyToBecomeMain(State* d) {
    TypeForDevice(d, Tr("The six words of the spare key:"), std::string(), 200, [d](const std::string& typed) {
        d->hooks->becomeMainDevice(typed, [d](const std::string& why) {
            if (d->closed) return;
            if (!why.empty()) {
                UltraCanvasAlert::Error(why, DeviceTitle(), [d](DialogResult) {
                    if (!d->closed) TypeSpareKeyToBecomeMain(d);
                }, d->window.get());
                return;
            }
            UltraCanvasAlert::Info(Tr("This device is now the main device of your ChatCube ID. Give another device "
                                      "a spare key soon - the one used here is gone."),
                                   DeviceTitle(), nullptr, d->window.get());
            FillDevices(d);
        });
    });
}

void MakeThisTheMainDevice(State* d) {
    if (!d->hooks->becomeMainDevice) return;
    AskDevice(d, Tr("Make this the main device of your ChatCube ID?"),
              Tr("Do this when your main device is lost or broken. The device that is the main one now is a "
                 "device of your ChatCube ID no more. You need the six words of the spare key."),
              [d](bool yes) {
        if (yes) TypeSpareKeyToBecomeMain(d);
    });
}

void DeleteSpareKeyHere(State* d) {
    if (!d->hooks->deleteSpareKey) return;
    AskDevice(d, Tr("Delete the spare key kept on this device?"),
              Tr("Without it this device cannot become the main device, should your main device be lost."),
              [d](bool yes) {
        if (yes) d->hooks->deleteSpareKey(AfterDeviceAction(d));
    });
}

// What can be done about one device, from this one.
void OpenDeviceMenu(State* d, const DeviceRow& device, const UltraIMDeviceSafety& safety,
                    UltraCanvasUIElement& button) {
    if (!d->window) return;
    if (d->deviceMenu) d->deviceMenu->CloseMenu();
    d->deviceMenu = std::make_shared<UltraCanvasMenu>("cc-set-device-menu", 0, 0, 280, 0);
    d->deviceMenu->SetMenuType(MenuType::PopupMenu);
    // (After the menu has gone: a dialog opened from inside its click would
    // open under it.)
    const auto item = [d](const std::string& text, std::function<void()> act) {
        d->deviceMenu->AddItem(MenuItemData::Action(text, [d, act]() {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread([d, act]() {
                    if (!d->closed) act();
                });
            }
        }));
    };
    if (device.isThisDevice) {
        // Logged out from another device: the main device asks for its way
        // back itself (a linked one is let back in on the main device).
        if (safety.isLoggedOutHere && safety.isMainDevice && d->hooks->askBackIn) {
            item(Tr("Ask to be let back in\xE2\x80\xA6"), [d, safety]() {
                // As the logout was confirmed: by the authenticator's code, at once - or by a link.
                if (safety.logOutByCode) {
                    TypeForDevice(d, Tr("The 6-digit code your authenticator shows for \"ChatCube logout\":"),
                                  std::string(), 12, [d](const std::string& code) {
                        d->hooks->askBackIn(code, AfterLogoutCode(d, [d]() {
                            UltraCanvasAlert::Info(Tr("This device is let back in, and connects by itself."),
                                                   DeviceTitle(), nullptr, d->window.get());
                        }));
                    });
                    return;
                }
                const std::string notSent = Tr("The e-mail with the link could not be sent, so this device is still "
                                               "logged out. Try again later.");
                d->hooks->askBackIn(std::string(), AfterMailedLink(d, notSent, [d]() {
                    UltraCanvasAlert::Info(
                        Tr("A link was e-mailed to your ChatCube ID's address. Open it and confirm there: this "
                           "device is let back in then, and connects by itself."),
                        DeviceTitle(), nullptr, d->window.get());
                }));
            });
        }
        item(Tr("Rename\xE2\x80\xA6"), [d, device]() { RenameDevice(d, device); });
        // The chats from before this device was linked: copied from another
        // of the owner's devices - all of them, or the last 30 days first.
        if (d->hooks->historyState && d->hooks->requestHistory && !safety.isLoggedOutHere) {
            const UltraIMHistoryState history = d->hooks->historyState();
            const bool asked = history.scope != UltraIMHistoryScope::Nothing;
            if (asked && !history.finished)
                item(Tr("Stop copying my chats"), [d]() { AskForHistory(d, UltraIMHistoryScope::Nothing); });
            if (history.supported && history.scope != UltraIMHistoryScope::Everything)
                item(Tr("Copy all my chats to this device"), [d]() { AskForHistory(d, UltraIMHistoryScope::Everything); });
            if (history.supported && !asked)
                item(Tr("Copy my chats of the last 30 days to this device"),
                     [d]() { AskForHistory(d, UltraIMHistoryScope::Recent); });
        }
        // What confirms logging a device out is the main device's to choose.
        if (safety.canSetLogOutCode && d->hooks->startLogOutCode) {
            item(safety.logOutByCode ? Tr("Confirm device logouts by e-mail again\xE2\x80\xA6")
                                     : Tr("Confirm device logouts with an authenticator\xE2\x80\xA6"),
                 [d]() { ChangeLogoutHow(d); });
        }
        if (safety.isLinkedDevice) {
            const bool keeps = safety.keepsSpareKey;
            if (keeps) {
                item(Tr("Make this the main device\xE2\x80\xA6"), [d]() { MakeThisTheMainDevice(d); });
                item(Tr("Delete the spare key\xE2\x80\xA6"), [d]() { DeleteSpareKeyHere(d); });
            }
            item(Tr("Sign out of this device\xE2\x80\xA6"), [d, keeps]() { SignOutOfThisDevice(d, keeps); });
        }
    } else {
        // It asks for the chats from before it was linked, and waits: the
        // owner's word (the main window asked the same when it began).
        if (d->hooks->historyState && d->hooks->answerHistoryAsk && !device.isLoggedOut) {
            bool asks = false;
            for (const UltraIMHistoryAsk& ask : d->hooks->historyState().asks) asks = asks || ask.deviceId == device.id;
            if (asks) {
                const auto answer = [d, device](bool allow) {
                    d->hooks->answerHistoryAsk(device.id, allow, [d](const std::string& why) {
                        if (d->closed) return;
                        if (!why.empty()) UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
                        FillDevices(d);
                    });
                };
                item(Tr("Let it copy my earlier chats"), [answer]() { answer(true); });
                item(Tr("Do not let it copy my chats"), [answer]() { answer(false); });
            }
        }
        if (device.isLoggedOut && safety.isMainDevice && d->hooks->letDeviceBackIn) {
            item(Tr("Let it back in"), [d, device]() { d->hooks->letDeviceBackIn(device.id, AfterDeviceAction(d)); });
        } else if (!device.isLoggedOut) {
            item(Tr("Log out now\xE2\x80\xA6"), [d, device, safety]() { LogOutDevice(d, device, safety); });
        }
        if (safety.isMainDevice) {
            // One device keeps the spare key: to move it, it is deleted there first.
            if (safety.spareKeyDeviceId.empty() && safety.spareKeyPendingId.empty())
                item(Tr("Keep a spare key on it\xE2\x80\xA6"), [d, device]() { KeepSpareKeyOn(d, device); });
            item(Tr("Remove\xE2\x80\xA6"), [d, device]() { RemoveDevice(d, device); });
        }
    }
    PopupElementSettings settings;
    settings.popupOwner = button.weak_from_this();
    const Rect2Df at = button.GetBoundsInWindow();
    d->deviceMenu->OpenMenuAnchored(Rect2Di(static_cast<int>(at.x), static_cast<int>(at.y), static_cast<int>(at.width),
                                            static_cast<int>(at.height)),
                                    *d->window, settings, 2, MenuAnchorAlign::Right);
}

// ---- what confirms logging a device out ----

// The Base32 key out of an otpauth:// link, in groups of four, for an
// authenticator that has no camera: typed by hand.
std::string KeyOfAuthenticatorLink(const std::string& link) {
    const size_t at = link.find("secret=");
    if (at == std::string::npos) return std::string();
    const size_t end = link.find('&', at);
    const std::string key = link.substr(at + 7, end == std::string::npos ? std::string::npos : end - at - 7);
    std::string grouped;
    for (size_t i = 0; i < key.size(); ++i) {
        if (i && i % 4 == 0) grouped += ' ';
        grouped += key[i];
    }
    return grouped;
}

// The page has room for the list and one more thing: an authenticator being
// set up takes the place of "Link a device" and the notes.
void PlaceDevicesPage(State* d) {
    const bool setup = d->logoutSetup && d->logoutSetup->IsVisible();
    if (d->historyLine) d->historyLine->SetVisible(d->historyShown && !setup);
    if (d->linkBox) d->linkBox->SetVisible(d->linkShown && !setup);
    if (d->linkOnlyMain) d->linkOnlyMain->SetVisible(d->linkOnlyMainShown && !setup);
    if (d->devicesNotes) d->devicesNotes->SetVisible(!setup);
    if (d->window) d->window->RequestRedraw();
}

void CloseLogoutSetup(State* d) {
    if (!d->logoutSetup) return;
    d->logoutQr->SetContent(std::string());     // the link holds the authenticator's secret
    d->logoutKey->SetText(std::string());
    d->logoutCodeInput->SetText(std::string());
    d->logoutStatus->SetText(std::string());
    d->logoutSetup->SetVisible(false);
    PlaceDevicesPage(d);
}

// Where the copying of the earlier chats stands: said while it is going -
// when it is done, the main window said so.
void ShowHistory(State* d) {
    if (!d->historyLine || !d->hooks->historyState) return;
    const UltraIMHistoryState state = d->hooks->historyState();
    const std::string text = state.finished && !state.waiting && !state.awaitsApproval
                                 ? std::string() : ChatCubeSettingsWindow::HistoryText(state);
    if (d->historyLine->GetText() != text) d->historyLine->SetText(text);
    d->historyShown = !text.empty();
    PlaceDevicesPage(d);
}

void AskForHistory(State* d, UltraIMHistoryScope scope) {
    if (!d->hooks->requestHistory) return;
    d->hooks->requestHistory(scope, [d](const std::string& why) {
        if (d->closed) return;
        if (!why.empty()) UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
        ShowHistory(d);
    });
}

void ShowLogoutHow(State* d, const UltraIMDeviceSafety& safety, bool listed) {
    if (!d->logoutHow) return;
    d->logoutByCode = safety.logOutByCode;
    std::string how;
    if (safety.logOutByCode) how = Tr("Logging a device out is confirmed by the code of your authenticator.");
    else if (!safety.logOutAddress.empty())
        how = TrF("Logging a device out is confirmed by a link e-mailed to {0}.", safety.logOutAddress);
    else if (safety.canLogOutDevices) how = Tr("Logging a device out is confirmed by a link e-mailed to you.");
    else how = Tr("To log a device out from another one, confirm your e-mail address in Edit profile first.");
    d->logoutHow->SetText(how);
    d->logoutHow->SetVisible(listed && !safety.isLoggedOutHere);
    if (d->logoutSetup->IsVisible() && (!listed || !safety.canSetLogOutCode)) CloseLogoutSetup(d);
    PlaceDevicesPage(d);
}

void ChangeLogoutHow(State* d) {
    if (d->logoutByCode) {
        if (!d->hooks->removeLogOutCode) return;
        AskDevice(d, Tr("Confirm device logouts by the e-mailed link again?"),
                  Tr("The authenticator is not asked for any more. Whoever has one of your devices and can read "
                     "your e-mail can then log the others out."),
                  [d](bool yes) {
            if (yes) d->hooks->removeLogOutCode(AfterDeviceAction(d));
        });
        return;
    }
    if (!d->hooks->startLogOutCode) return;
    std::string link;
    const std::string why = d->hooks->startLogOutCode(link);
    if (!why.empty()) {
        UltraCanvasAlert::Error(why, DeviceTitle(), nullptr, d->window.get());
        return;
    }
    d->logoutQr->SetContent(link);
    d->logoutKey->SetText(TrF("Key: {0}", KeyOfAuthenticatorLink(link)));
    d->logoutCodeInput->SetText(std::string());
    d->logoutStatus->SetText(Tr("From then on no link is e-mailed: logging a device out takes the code."));
    d->logoutSetup->SetVisible(true);
    PlaceDevicesPage(d);
}

void FinishLogoutCode(State* d) {
    if (!d->hooks->finishLogOutCode) return;
    const std::string code = d->logoutCodeInput->GetText();
    if (code.find_first_not_of(" \t") == std::string::npos) {
        d->logoutStatus->SetText(Tr("Type the code the authenticator shows."));
        if (d->window) d->window->RequestRedraw();
        return;
    }
    d->logoutStatus->SetText(Tr("Asking the relay\xE2\x80\xA6"));
    d->hooks->finishLogOutCode(code, [d](const std::string& why) {
        if (d->closed) return;
        if (!why.empty()) {
            d->logoutStatus->SetText(why);
            if (d->window) d->window->RequestRedraw();
            return;
        }
        CloseLogoutSetup(d);
        FillDevices(d);
    });
}

void FillDevices(State* d) {
    if (!d->devicesBox || !d->hooks->devices) return;
    d->hooks->devices([d](const std::string& error, std::vector<ChatCubeSettingsWindow::Device> devices,
                          UltraIMSignInProtection protection) {
        if (d->closed) return;
        d->devicesBox->ClearChildren();
        if (!error.empty() || devices.empty()) {
            d->devicesBox->AddChild(MakeText("cc-set-devices-none",
                                             error.empty() ? Tr("This ChatCube ID has no device list yet.") : error,
                                             kTextWidth, kTextFontSize, &Look::inkMuted));
        }
        // (Asked after the list: the list's answer says what the relay offers.)
        const UltraIMDeviceSafety safety = d->hooks->deviceSafety ? d->hooks->deviceSafety() : UltraIMDeviceSafety();
        constexpr int kManageWidth = 116;       // "Manage" is longer in other languages
        // (The devices that ask this one for the earlier chats and wait for the owner's word.)
        std::set<std::string> asksForChats;
        if (d->hooks->historyState && d->hooks->answerHistoryAsk) {
            for (const UltraIMHistoryAsk& ask : d->hooks->historyState().asks) asksForChats.insert(ask.deviceId);
        }
        bool onMain = false;
        int n = 0;
        for (const ChatCubeSettingsWindow::Device& device : devices) {
            const std::string id = "cc-set-device-" + std::to_string(n++);
            auto block = std::make_shared<UltraCanvasContainer>(id);
            block->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
            block->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            block->size.width = CSSLayout::Dimension::Px(kTextWidth);
            OnLook(block, [](UltraCanvasContainer& c) {
                c.SetBackgroundColor(L().panel);
                c.SetBorders(1.0f, L().line, 8.0f);
            });
            block->SetPadding(8, 12, 8, 12);
            const int textWidth = kTextWidth - 26 - kManageWidth - 8;
            auto texts = std::make_shared<UltraCanvasContainer>(id + "-texts");
            texts->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Start);
            texts->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
            texts->size.width = CSSLayout::Dimension::Px(textWidth);
            const std::string kind = device.isMain ? Tr("Main device") : Tr("Linked device");
            auto name = MakeLabel(id + "-name", device.name.empty() ? kind : device.name, 11.0f);
            name->SetFontWeight(FontWeight::Bold);
            texts->AddChild(name);
            // What it is, whether it is this one, and when it was there.
            std::string about = kind;
            if (device.isThisDevice) about += " \xC2\xB7 " + Tr("this device");
            if (device.isLoggedOut) about += " \xC2\xB7 " + Tr("locked out");
            else if (device.isOnline) about += " \xC2\xB7 " + Tr("online now");
            else if (device.lastOnlineMs > 0)
                about += " \xC2\xB7 " + TrF("last online {0}, {1}", FormatDate(device.lastOnlineMs),
                                           FormatTime(device.lastOnlineMs));
            if (!device.isMain && device.addedMs > 0) about += " \xC2\xB7 " + TrF("linked {0}", FormatDate(device.addedMs));
            if (asksForChats.count(device.id) != 0) about += " \xC2\xB7 " + Tr("asks for your earlier chats");
            if (device.keepsSpareKey) about += " \xC2\xB7 " + Tr("keeps the spare key");
            else if (safety.isMainDevice && !safety.spareKeyPendingId.empty() && safety.spareKeyPendingId == device.id)
                about += " \xC2\xB7 " + Tr("a spare key is on its way");
            texts->AddChild(MakeText(id + "-about", about, textWidth, kTextFontSize, &Look::inkMuted));
            block->AddChild(texts);
            // What can be done about it, from this device.
            auto manage = MakeButton(id + "-manage", Tr("Manage"), kManageWidth, nullptr);
            UltraCanvasButton* raw = manage.get();
            manage->onClick = [d, device, safety, raw]() { OpenDeviceMenu(d, device, safety, *raw); };
            block->AddChild(manage);
            d->devicesBox->AddChild(block);
            if (device.isThisDevice) onMain = device.isMain;
        }
        // A device is linked from the main one - and what protects signing
        // in here is asked for again first.
        d->linkShown = error.empty() && onMain;
        d->linkOnlyMainShown = error.empty() && !onMain && !devices.empty();
        ShowLogoutHow(d, safety, error.empty() && !devices.empty());
        ShowHistory(d);
        d->linkProtection = protection;
        if (d->linkPasswordInput) d->linkPasswordInput->SetVisible(UltraIM_ProtectionHasPassword(protection));
        if (d->linkOtpInput) d->linkOtpInput->SetVisible(UltraIM_ProtectionHasCode(protection));
        if (d->hooks->deviceLink) ShowLinkStep(d, d->hooks->deviceLink());
        if (d->window) d->window->RequestRedraw();
    });
}

// Where a pairing joined from here stands: what the owner is told, and asked.
void ShowLinkStep(State* d, const UltraIMDeviceLink& link) {
    if (!d->linkStatus || link.isNewDevice) return;
    const std::string name = link.deviceName.empty() ? Tr("the new device") : link.deviceName;
    const bool asks = link.step == UltraIMDeviceLinkStep::Compare || link.step == UltraIMDeviceLinkStep::Approve;
    d->linkAskBox->SetVisible(asks);
    for (const auto& element : d->linkGivesWay) element->SetVisible(!asks);
    d->linkPasswordInput->SetVisible(!asks && UltraIM_ProtectionHasPassword(d->linkProtection));
    d->linkOtpInput->SetVisible(!asks && UltraIM_ProtectionHasCode(d->linkProtection));
    d->linkNumber->SetVisible(link.step == UltraIMDeviceLinkStep::Compare);
    d->linkNumber->SetText(link.number);
    switch (link.step) {
        case UltraIMDeviceLinkStep::Waiting:
            d->linkStatus->SetText(Tr("Talking to the new device\xE2\x80\xA6"));
            break;
        case UltraIMDeviceLinkStep::Compare:
            d->linkStatus->SetText(std::string());
            d->linkQuestion->SetText(TrF("Does \"{0}\" show this number? If it does, link it: \"{0}\" will receive all "
                                         "your messages from now on. If it shows another number, do not link it.",
                                         name));
            break;
        case UltraIMDeviceLinkStep::Approve:
            d->linkStatus->SetText(std::string());
            d->linkQuestion->SetText(TrF("Link \"{0}\"? It will receive all your messages from now on.", name));
            break;
        case UltraIMDeviceLinkStep::Linking:
            d->linkStatus->SetText(Tr("Linking\xE2\x80\xA6"));
            break;
        case UltraIMDeviceLinkStep::Done:
            d->linkStatus->SetText(TrF("\"{0}\" is linked. It receives your messages from now on.", name));
            d->linkCodeInput->SetText(std::string());
            d->linkPasswordInput->SetText(std::string());
            d->linkOtpInput->SetText(std::string());
            break;
        case UltraIMDeviceLinkStep::Failed:
            d->linkStatus->SetText(link.errorText);
            break;
        case UltraIMDeviceLinkStep::Idle:
            break;
    }
    if (d->window) d->window->RequestRedraw();
}

void JoinDeviceLink(State* d) {
    if (!d->hooks->joinDeviceLink) return;
    const std::string code = d->linkCodeInput->GetText();
    if (code.find_first_not_of(" \t") == std::string::npos) {
        d->linkStatus->SetText(Tr("Type the pairing code the new device shows."));
        return;
    }
    d->linkStatus->SetText(Tr("Asking the relay\xE2\x80\xA6"));
    d->hooks->joinDeviceLink(code, d->linkPasswordInput->GetText(), d->linkOtpInput->GetText(),
                             [d](const std::string& error) {
        if (d->closed) return;
        d->linkStatus->SetText(error.empty() ? Tr("Talking to the new device\xE2\x80\xA6") : error);
        if (d->window) d->window->RequestRedraw();
    });
}

void AnswerDeviceLink(State* d, bool yes) {
    if (!d->hooks->confirmDeviceLink) return;
    d->linkAskBox->SetVisible(false);
    d->linkStatus->SetText(yes ? Tr("Linking\xE2\x80\xA6")
                               : Tr("Nothing was linked. If the numbers were not the same, somebody may be between the "
                                    "two devices: start again on the new device."));
    d->hooks->confirmDeviceLink(yes, [d](const std::string& error) {
        if (d->closed || error.empty()) return;
        d->linkStatus->SetText(error);
        if (d->window) d->window->RequestRedraw();
    });
}

std::shared_ptr<UltraCanvasContainer> BuildDevicesPage(State* d) {
    PageParts parts = MakePage("cc-set-page-devices", TrC("account", "Devices"), Tr("The devices your ChatCube ID is used on:"));
    d->devicesBox = std::make_shared<UltraCanvasContainer>("cc-set-devices");
    d->devicesBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->devicesBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    parts.body->AddChild(d->devicesBox);

    // What confirms logging a device out (chosen in the main device's menu).
    d->logoutHow = MakeText("cc-set-logout-how", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    d->logoutHow->SetVisible(false);
    parts.body->AddChild(d->logoutHow);
    d->historyLine = MakeText("cc-set-history", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    d->historyLine->SetVisible(false);
    parts.body->AddChild(d->historyLine);
    // The authenticator to add: its QR code, the key for one that types it,
    // and the first code it shows. (It takes the place of what is below it.)
    constexpr int kLogoutQrSide = 150;
    d->logoutSetup = std::make_shared<UltraCanvasContainer>("cc-set-logout-setup");
    d->logoutSetup->layout.SetFlexRow().SetFlexGap(14).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->logoutSetup->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->logoutSetup->size.width = CSSLayout::Dimension::Px(kTextWidth);
    d->logoutSetup->SetVisible(false);
    d->logoutQr = std::make_shared<UltraCanvasQRCode>("cc-set-logout-qr", 0, 0, kLogoutQrSide, kLogoutQrSide);
    d->logoutQr->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->logoutQr->size.width = CSSLayout::Dimension::Px(static_cast<float>(kLogoutQrSide));
    d->logoutQr->size.height = CSSLayout::Dimension::Px(static_cast<float>(kLogoutQrSide));
    d->logoutQr->SetForegroundColor(Colors::Black);
    d->logoutQr->SetBackgroundColor(Colors::White);
    d->logoutQr->SetQuietZoneModules(2);
    d->logoutSetup->AddChild(d->logoutQr);
    const int stepsWidth = kTextWidth - kLogoutQrSide - 14;
    auto steps = std::make_shared<UltraCanvasContainer>("cc-set-logout-steps");
    steps->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    steps->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    steps->AddChild(MakeText("cc-set-logout-step1",
                             Tr("1. In UltraAuthenticator choose Add account and scan this code - from the screen, "
                                "or with your phone's authenticator app. Without a camera, type the key below."),
                             stepsWidth, kNoteFontSize));
    d->logoutKey = MakeText("cc-set-logout-key", "", stepsWidth, kNoteFontSize);
    steps->AddChild(d->logoutKey);
    steps->AddChild(MakeText("cc-set-logout-step2",
                             Tr("2. Keep that authenticator on a device you would still have if another one were "
                                "lost. Then type the 6-digit code it shows for \"ChatCube logout\":"),
                             stepsWidth, kNoteFontSize));
    d->logoutCodeInput = MakeTextField("cc-set-logout-code", "123 456", 140);
    d->logoutCodeInput->onEnterPressed = [d](const std::string&) { FinishLogoutCode(d); return true; };
    steps->AddChild(d->logoutCodeInput);
    auto setupRow = MakeButtonRow("cc-set-logout-row");
    setupRow->AddChild(MakeButton("cc-set-logout-on", Tr("Turn it on"), 140, [d]() { FinishLogoutCode(d); }));
    setupRow->AddChild(MakeButton("cc-set-logout-cancel", Tr("Cancel"), 110, [d]() {
        CloseLogoutSetup(d);
        FillDevices(d);
    }));
    steps->AddChild(setupRow);
    d->logoutStatus = MakeText("cc-set-logout-status", "", stepsWidth, kNoteFontSize, &Look::inkMuted);
    steps->AddChild(d->logoutStatus);
    d->logoutSetup->AddChild(steps);
    parts.body->AddChild(d->logoutSetup);

    d->linkGivesWay.clear();

    // Linking one more, on the main device.
    d->linkOnlyMain = MakeText("cc-set-link-only-main",
                               Tr("A device is linked from your main device. This one is a linked device."),
                               kTextWidth, kTextFontSize, &Look::inkMuted);
    d->linkOnlyMain->SetMargin(10, 0, 0, 0);
    d->linkOnlyMain->SetVisible(false);
    parts.body->AddChild(d->linkOnlyMain);
    d->linkBox = std::make_shared<UltraCanvasContainer>("cc-set-link");
    d->linkBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->linkBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->linkBox->SetMargin(10, 0, 0, 0);
    d->linkBox->SetVisible(false);
    auto how = MakeText("cc-set-link-how",
                        Tr("To link a device: on the new device, choose \"Link this device to my ChatCube ID\" "
                           "on ChatCube's first page. It shows a pairing code - type it here."));
    d->linkBox->AddChild(how);
    d->linkGivesWay.push_back(how);
    d->linkCodeInput = MakeTextField("cc-set-link-code", Tr("Pairing code, like ABCD-EFGH"), 300);
    d->linkCodeInput->onEnterPressed = [d](const std::string&) { JoinDeviceLink(d); return true; };
    d->linkBox->AddChild(d->linkCodeInput);
    d->linkPasswordInput = MakeTextField("cc-set-link-password", Tr("Your ChatCube password"), 300);
    d->linkPasswordInput->SetInputType(TextInputType::Password);
    d->linkPasswordInput->SetVisible(false);
    d->linkBox->AddChild(d->linkPasswordInput);
    d->linkOtpInput = MakeTextField("cc-set-link-otp", Tr("The 6-digit code UltraAuthenticator shows"), 300);
    d->linkOtpInput->SetVisible(false);
    d->linkBox->AddChild(d->linkOtpInput);
    auto linkRow = MakeButtonRow("cc-set-link-row");
    linkRow->AddChild(MakeButton("cc-set-link-go", Tr("Link a device"), 160, [d]() { JoinDeviceLink(d); }));
    d->linkBox->AddChild(linkRow);
    d->linkGivesWay.push_back(d->linkCodeInput);
    d->linkGivesWay.push_back(linkRow);
    // The number both devices show, and the question.
    d->linkAskBox = std::make_shared<UltraCanvasContainer>("cc-set-link-ask");
    d->linkAskBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->linkAskBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->linkAskBox->size.width = CSSLayout::Dimension::Px(kTextWidth);
    OnLook(d->linkAskBox, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().well);
        c.SetBorders(1.0f, L().line, 8.0f);
    });
    d->linkAskBox->SetPadding(10, 12, 10, 12);
    d->linkNumber = MakeLabel("cc-set-link-number", "", 22.0f);
    d->linkNumber->SetFontWeight(FontWeight::Bold);
    d->linkAskBox->AddChild(d->linkNumber);
    d->linkQuestion = MakeText("cc-set-link-question", "", kTextWidth - 26);
    d->linkAskBox->AddChild(d->linkQuestion);
    auto askRow = MakeButtonRow("cc-set-link-ask-row");
    askRow->size.width = CSSLayout::Dimension::Px(kTextWidth - 26);
    askRow->AddChild(MakeButton("cc-set-link-yes", Tr("Link it"), 140, [d]() { AnswerDeviceLink(d, true); }));
    askRow->AddChild(MakeButton("cc-set-link-no", Tr("Do not link it"), 160, [d]() { AnswerDeviceLink(d, false); }));
    d->linkAskBox->AddChild(askRow);
    d->linkAskBox->SetVisible(false);
    d->linkBox->AddChild(d->linkAskBox);
    d->linkStatus = MakeText("cc-set-link-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    d->linkBox->AddChild(d->linkStatus);
    parts.body->AddChild(d->linkBox);

    AddNote(parts, "cc-set-devices-note1",
            Tr("Your ChatCube ID's key stays on the main device, which links and removes the others. Every device "
               "has a key of its own."));
    AddNote(parts, "cc-set-devices-note2",
            Tr("A linked device receives your messages from when it is linked, and copies the earlier ones from "
               "another of your devices when you ask it to (\"Manage\"). Otherwise it does what the main device "
               "does: it calls, and makes groups and changes them."));
    AddNote(parts, "cc-set-devices-note3",
            Tr("If the main device is lost, a linked device that keeps a spare key takes its place. Any device has "
               "another logged out at once."));
    d->devicesNotes = parts.notes;
    return parts.page;
}

// ===== NETWORKS > CLOUD STORAGE =====
// The ULTRA OS Cloud, which files larger than the relay takes go through
// (ChatCubeCloud.h). The page shows what ChatCube heard last and asks again
// each time it is opened.

void FillCloud(State* d);
void ApplyNarrow(State* d);

// The answer of a question asked from the page: the page may be gone.
CloudStorage::Answer CloudAnswer(State* d) {
    std::weak_ptr<State> weak = d->weak_from_this();
    return [weak](const std::string& error) {
        const auto state = weak.lock();
        if (!state || state->closed) return;
        state->cloudProblem = error;
        FillCloud(state.get());
    };
}

void FillCloud(State* d) {
    const std::shared_ptr<CloudStorage>& cloud = d->hooks->cloud;
    if (!d->cloudBox || !cloud) return;
    d->cloudBox->ClearChildren();
    const CloudStorage::Info info = cloud->GetInfo();
    const bool waiting = cloud->IsSigningIn();
    const auto line = [d](const char* id, const std::string& text) {
        d->cloudBox->AddChild(MakeText(std::string("cc-set-cloud-") + id, text, kTextWidth - 26, kTextFontSize,
                                       &Look::inkMuted));
    };
    // "5 GB" as the store writes it: units of 1024.
    const auto size = [](int64_t bytes) { return UltraLocalisation::FormatFileSize(static_cast<uint64_t>(bytes)); };
    auto name = MakeLabel("cc-set-cloud-name", "ULTRA OS Cloud", 11.0f);
    name->SetFontWeight(FontWeight::Bold);
    d->cloudBox->AddChild(name);
    if (waiting) line("state", Tr("Waiting for the sign-in in your browser\xE2\x80\xA6"));
    else if (!info.signedIn) line("state", Tr("Not signed in."));
    else line("state", TrF("Signed in as {0}.", info.account));
    if (info.signedIn && !waiting) {
        if (info.usedBytes >= 0) {
            std::string used = info.limitBytes >= 0
                                   ? TrF("{0} of {1} used.", size(info.usedBytes), size(info.limitBytes))
                                   : TrF("{0} used.", size(info.usedBytes));
            if (info.ownFiles > 0)
                used += " " + TrF("By ChatCube: {0} in {1}.", size(info.ownBytes),
                                  TrN("{n} file", "{n} files", info.ownFiles));
            line("used", used);
            line("largest", info.largestFile > 0
                                ? TrF("ChatCube can send files up to {0} through it.", size(info.largestFile))
                                : Tr("It does not take files over 64 MB for ChatCube: that comes with a storage plan."));
        }
    }
    if (!d->cloudProblem.empty() && !waiting) {
        auto problem = MakeText("cc-set-cloud-problem", d->cloudProblem, kTextWidth - 26);
        d->cloudBox->AddChild(problem);
    }
    auto row = MakeButtonRow("cc-set-cloud-row");
    row->size.width = CSSLayout::Dimension::Px(kTextWidth - 26);
    if (waiting) {
        row->AddChild(MakeButton("cc-set-cloud-cancel", Tr("Cancel"), 110, [cloud]() { cloud->CancelSignIn(); }));
    } else {
        if (!info.signedIn || info.signInAgain) {
            row->AddChild(MakeButton("cc-set-cloud-sign-in", Tr("Sign in"), 130, [d, cloud]() {
                d->cloudProblem.clear();
                cloud->SignIn([](const std::string& url) { OpenURL(url); }, CloudAnswer(d));
                FillCloud(d);
            }, "sign-in"));
        }
        if (info.signedIn && info.moreUrl.rfind("http", 0) == 0) {
            row->AddChild(MakeButton("cc-set-cloud-more", Tr("Get more storage"), 160,
                                     [url = info.moreUrl]() { OpenURL(url); }));
        }
        if (info.signedIn) {
            row->AddChild(MakeButton("cc-set-cloud-sign-out", Tr("Sign out"), 110, [d, cloud]() {
                UltraCanvasAlert::Confirm(
                    Tr("Sign out of your ULTRA OS Cloud? What ChatCube stored there stays, and can still be fetched; "
                       "files over 64 MB are not sent any more."),
                    Tr("ChatCube - Sign out"),
                    [weak = d->weak_from_this(), cloud](bool yes) {
                        const auto state = weak.lock();
                        if (yes && state && !state->closed) cloud->SignOut(CloudAnswer(state.get()));
                    },
                    d->window.get());
            }));
        }
    }
    d->cloudBox->AddChild(row);
    if (d->window) {
        ApplyNarrow(d);         // the new texts fit the room there is
        d->window->RequestRedraw();
    }
}

void RefreshCloud(State* d) {
    d->cloudProblem.clear();
    FillCloud(d);
    if (d->hooks->cloud && d->hooks->cloud->GetInfo().signedIn) d->hooks->cloud->Refresh(CloudAnswer(d));
}

constexpr int kCloudKeepDays[] = {0, 30, 90, 180, 365};

std::string CloudKeepName(int days) {
    switch (days) {
        case 30:  return Tr("After 30 days");
        case 90:  return Tr("After 90 days");
        case 180: return Tr("After half a year");
        case 365: return Tr("After a year");
        default:  return Tr("Never by itself");
    }
}

std::shared_ptr<UltraCanvasContainer> BuildCloudPage(State* d) {
    PageParts parts = MakePage("cc-set-page-cloud", Tr("Cloud storage"),
                               Tr("ChatCube sends files up to 64 MB by itself. Larger ones go through your ULTRA OS "
                                  "Cloud:"));
    d->cloudBox = std::make_shared<UltraCanvasContainer>("cc-set-cloud");
    d->cloudBox->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->cloudBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->cloudBox->size.width = CSSLayout::Dimension::Px(kTextWidth);
    OnLook(d->cloudBox, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 8.0f);
    });
    d->cloudBox->SetPadding(8, 12, 8, 12);
    parts.body->AddChild(d->cloudBox);

    d->cloudSwitch = MakeSwitch("cc-set-cloud-switch", Tr("Send files over 64 MB through it"), d->settings->cloudFiles,
                                [d](bool on) {
        d->settings->cloudFiles = on;
        ApplyAndSave(d);
    });
    d->cloudSwitch->SetMargin(6, 0, 0, 0);
    parts.body->AddChild(d->cloudSwitch);

    auto row = std::make_shared<UltraCanvasContainer>("cc-set-cloud-keep");
    row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    row->size.width = CSSLayout::Dimension::Px(kTextWidth);
    auto words = MakeText("cc-set-cloud-keep-text", Tr("Delete the files ChatCube stored there:"), 250);
    row->AddChild(words);
    d->cloudKeepDrop = std::make_shared<UltraCanvasDropdown>("cc-set-cloud-keep-drop", 0, 0, 180, kControlHeight);
    d->cloudKeepDrop->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(d->cloudKeepDrop, [](UltraCanvasDropdown& dd) {
        DropdownStyle st = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), dd.GetStyle());
        st.fontSize = kTextFontSize;
        st.cornerRadius = 6.0f;
        dd.SetStyle(st);
    });
    int selected = 0, n = 0;
    for (int days : kCloudKeepDays) {
        d->cloudKeepDrop->AddItem(CloudKeepName(days), std::to_string(days));
        if (d->settings->cloudDeleteAfterDays >= days) selected = n;
        ++n;
    }
    d->cloudKeepDrop->SetSelectedIndex(selected, false);
    d->cloudKeepDrop->onSelectionChanged = [d](int index, const DropdownItem&) {
        if (index < 0 || index >= static_cast<int>(std::size(kCloudKeepDays))) return;
        d->settings->cloudDeleteAfterDays = kCloudKeepDays[index];
        ApplyAndSave(d);
    };
    row->AddChild(d->cloudKeepDrop);
    parts.body->AddChild(row);
    d->resets[kPageCloud] = [d]() {
        d->settings->cloudFiles = true;
        d->settings->cloudDeleteAfterDays = 0;
        d->cloudSwitch->SetChecked(true);
        d->cloudKeepDrop->SetSelectedIndex(0, false);
    };

    AddNote(parts, "cc-set-cloud-note1",
            Tr("A file is encrypted on this computer before it leaves, and its key goes to the chat alone: neither "
               "the storage nor ULTRA OS can open it or see its name."));
    AddNote(parts, "cc-set-cloud-note2",
            Tr("Whoever receives a file needs no account. The file stays in your storage, and counts there, until "
               "you delete its message for everyone or its time is over; then it can no longer be fetched."));
    return parts.page;
}

// ===== NETWORKS > RELAY =====

std::shared_ptr<UltraCanvasContainer> BuildRelayPage(State* d) {
    PageParts parts = MakePage("cc-set-page-relay", Tr("Relay"),
                               Tr("The relay server ChatCube Direct signs in through:"));
    d->relayInput = MakeTextField("cc-set-relay", Tr("e.g. https://relay.example.org"), kTextWidth);
    d->relayInput->SetText(d->settings->relayServer);
    // Saved as it is typed; used from the next sign-in.
    d->relayInput->onTextChanged = [d](const std::string& text) {
        std::string url = text;
        while (!url.empty() && std::isspace(static_cast<unsigned char>(url.front()))) url.erase(url.begin());
        while (!url.empty() && std::isspace(static_cast<unsigned char>(url.back()))) url.pop_back();
        if (url == d->settings->relayServer) return;
        d->settings->relayServer = url;
        ApplyAndSave(d);
    };
    parts.body->AddChild(d->relayInput);
    d->resets[kPageRelay] = [d]() {
        d->settings->relayServer = Settings::kDefaultRelay;
        d->relayInput->SetText(d->settings->relayServer);
    };

    AddNote(parts, "cc-set-relay-note1",
            TrF("The relay connects you with your contacts, keeps messages for the people who are "
                "offline and sends the links that bring an ID back. Messages are end-to-end encrypted: "
                "the relay cannot read them. ULTRA OS's own relay is {0}.", Settings::kDefaultRelay));
    AddNote(parts, "cc-set-relay-note2",
            Tr("A change is used from the next sign-in - the next start of ChatCube. Empty: the relay this "
            "computer used last, or, when there was none, the local network only."));
    return parts.page;
}

// ===== NETWORKS > LOCAL NETWORK =====

std::shared_ptr<UltraCanvasContainer> BuildLocalNetworkPage(State* d) {
    PageParts parts = MakePage("cc-set-page-local", Tr("Local network"),
                               Tr("The ChatCubes on this network that are not your contacts yet:"));
    d->showNearbySwitch = MakeSwitch("cc-set-nearby", Tr("List them in the sidebar, under \"On this network\""),
                                     d->settings->showNearby, [d](bool on) {
        d->settings->showNearby = on;
        ApplyAndSave(d);
    });
    parts.body->AddChild(d->showNearbySwitch);
    d->resets[kPageLocal] = [d]() {
        d->settings->showNearby = true;
        d->showNearbySwitch->SetChecked(true);
    };

    AddNote(parts, "cc-set-local-note1",
            Tr("Each one listed has an Add button, so a person in the same room or office becomes a contact "
            "without typing their ID."));
    AddNote(parts, "cc-set-local-note2",
            Tr("Whether ChatCube looks for the people on this network at all is chosen when your ChatCube ID is "
            "made (\"Also find people on this network\"); without a relay (Networks > Relay) it always does. Off here, they "
            "are still found - only not listed."));
    return parts.page;
}

// ===== EXTRAS > DATA FOLDER =====

std::shared_ptr<UltraCanvasContainer> BuildDataFolderPage(State* d) {
    PageParts parts = MakePage("cc-set-page-data", Tr("Data folder"), Tr("Where ChatCube keeps what is yours:"));
    auto path = MakeText("cc-set-data-path", d->dataFolder);
    path->SetFontWeight(FontWeight::Bold);
    path->SetSelectable(true);
    parts.body->AddChild(path);
    auto row = MakeButtonRow("cc-set-data-row");
    row->AddChild(MakeButton("cc-set-data-open", Tr("Open the folder"), 150, [d]() {
        std::string error;
        const bool opened = FileAssociations::OpenWithDefaultApplication({d->dataFolder}, error);
        d->dataStatus->SetText(opened ? std::string() : TrF("The folder could not be opened: {0}", error));
        if (d->window) d->window->RequestRedraw();
    }));
    row->AddChild(MakeButton("cc-set-data-copy", Tr("Copy the path"), 140, [d]() {
        d->dataStatus->SetText(SetClipboardText(d->dataFolder) ? Tr("The path is on the clipboard.")
                                                               : Tr("The clipboard could not be written."));
        if (d->window) d->window->RequestRedraw();
    }, "copy"));
    parts.body->AddChild(row);
    d->dataStatus = MakeText("cc-set-data-status", "", kTextWidth, kTextFontSize, &Look::inkMuted);
    parts.body->AddChild(d->dataStatus);

    const std::string settingsFile = Settings::File();
    if (!settingsFile.empty()) {
        AddBodyCaption(parts, "cc-set-data-settings-caption", Tr("These settings are kept in:"));
        auto file = MakeText("cc-set-data-settings", settingsFile);
        file->SetSelectable(true);
        parts.body->AddChild(file);
    }

    AddNote(parts, "cc-set-data-note1",
            Tr("The data folder holds your ChatCube ID's key vault, your contacts and the history of your "
            "conversations, the Matrix, Telegram and Mastodon sessions, and in cache/ the pictures and files of the "
            "messages."));
    AddNote(parts, "cc-set-data-note2",
            Tr("Keep it safe: the key vault is your ChatCube ID. Copied to another computer with the folder, "
            "the ID moves with it."));
    return parts.page;
}

// ===== EXTRAS > ABOUT =====

std::shared_ptr<UltraCanvasContainer> BuildAboutPage(State* d) {
    PageParts parts = MakePage("cc-set-page-about", Tr("About"), Tr("ChatCube - the ULTRA OS messenger"));
    auto row = std::make_shared<UltraCanvasContainer>("cc-set-about-row");
    row->layout.SetFlexRow().SetFlexGap(14).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    auto logo = std::make_shared<UltraCanvasImageElement>("cc-set-about-logo", 0, 0, 56, 56);
    logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    logo->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    logo->size.width = CSSLayout::Dimension::Px(56);
    logo->size.height = CSSLayout::Dimension::Px(56);
    row->AddChild(logo);
    auto column = std::make_shared<UltraCanvasContainer>("cc-set-about-column");
    column->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    column->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    auto name = MakeLabel("cc-set-about-name", "ChatCube " + d->version, 13.0f);
    name->SetFontWeight(FontWeight::Bold);
    column->AddChild(name);
    column->AddChild(MakeLabel("cc-set-about-line", "UltraCanvas Framework / ULTRA OS", kTextFontSize, &Look::inkMuted));
    row->AddChild(column);
    parts.body->AddChild(row);

    // What the owner of an ID accepted, and what is kept about them.
    AddBodyCaption(parts, "cc-set-about-texts-caption",
                   TrF("What you and we agree on, and what is kept about you (version {0}):", LegalVersion()));
    auto texts = MakeButtonRow("cc-set-about-texts");
    // One under the other on a phone, which is as high as both.
    texts->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    texts->size.height = CSSLayout::Dimension::Auto();
    texts->AddChild(MakeButton("cc-set-about-terms", Tr("Terms of service"), 180,
                               [d]() { d->legal.Show(d->window.get(), LegalText::Terms); }, "terms"));
    texts->AddChild(MakeButton("cc-set-about-privacy", Tr("Privacy declaration"), 200,
                               [d]() { d->legal.Show(d->window.get(), LegalText::Privacy); }, "privacy"));
    parts.body->AddChild(texts);

    AddNote(parts, "cc-set-about-note1",
            Tr("Chat directly with the people you know - end-to-end encrypted, peer to peer when both of you "
            "are online, through a relay when the other person is not. Your ChatCube ID is a key made on this "
            "computer, not an account somebody gives you."));
    AddNote(parts, "cc-set-about-note2",
            Tr("Matrix, Telegram and Mastodon join the same list. Each network is an UltraIM module beside the "
            "program (Plugins/UltraIM)."));
    return parts.page;
}

// ===== EXTRAS > DELETE MY ID =====

void UpdateDeleteButton(State* d) {
    d->deleteButton->SetDisabled(d->deleting || !d->deleteSure->IsChecked());
    d->deleteSure->SetDisabled(d->deleting);
    if (d->window) d->window->RequestRedraw();
}

// What this device can do about it, now: the main device deletes the ID, a
// linked one says where; an ID that is gone at the relay goes here too.
void FillDeleteId(State* d) {
    if (d->deleting) return;
    const std::string id = d->hooks->myId ? d->hooks->myId() : std::string();
    const UltraIMDeviceSafety safety = d->hooks->deviceSafety ? d->hooks->deviceSafety() : UltraIMDeviceSafety();
    const bool can = !id.empty() && d->hooks->deleteId && (!safety.isLinkedDevice || safety.isDeletedAtService);
    d->deleteText->SetText(
        id.empty() ? Tr("There is no ChatCube ID on this device.")
        : safety.isDeletedAtService
            ? Tr("Your ChatCube ID was deleted at the relay already. What is left is on this device: your key, your "
                 "contacts and your chats.")
        : safety.isLinkedDevice
            ? Tr("Your ChatCube ID is deleted on your main device: open Settings > Extras > Delete my ID there. To "
                 "take only this device out, sign it out in Networks > Accounts.")
            : Tr("Deleted at the relay: your ID, your name and picture, your e-mail address and phone number, your "
                 "places in groups, and what waits there to be delivered.\n\nDeleted on your devices: your key, your "
                 "contacts and all your ChatCube chats."));
    d->deleteBox->SetVisible(can);
    // The code of the authenticator that confirms logouts: a stolen device
    // alone ends no ID.
    const bool code = can && safety.logOutByCode && !safety.isDeletedAtService;
    d->deleteCodeCaption->SetVisible(code);
    d->deleteCode->SetVisible(code);
    d->deleteCode->SetText(std::string());
    d->deleteSure->SetChecked(false);
    d->deleteStatus->SetText(std::string());
    UpdateDeleteButton(d);
}

void DeleteId(State* d) {
    if (d->deleting || !d->deleteSure->IsChecked() || !d->hooks->deleteId) return;
    std::string code = d->deleteCode->GetText();
    code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
    if (d->deleteCode->IsVisible() && code.empty()) {
        d->deleteStatus->SetText(Tr("Type the code your authenticator shows."));
        d->deleteCode->SetFocus(true);
        return;
    }
    d->deleting = true;
    d->deleteStatus->SetText(Tr("Deleting your ChatCube ID\xE2\x80\xA6"));
    UpdateDeleteButton(d);
    d->hooks->deleteId(code, [weak = d->weak_from_this()](const UltraIMResult& r) {
        const std::shared_ptr<State> state = weak.lock();
        if (!state) return;
        State* d = state.get();
        d->deleting = false;
        if (r || d->closed) return;             // the ID is gone, and this window with it
        d->deleteStatus->SetText(r.message);
        // It is confirmed by a code since: asked for here.
        if (r.code == UltraIMResultCode::NeedsInput) {
            d->deleteCodeCaption->SetVisible(true);
            d->deleteCode->SetVisible(true);
            d->deleteStatus->SetText(Tr("Type the code your authenticator shows."));
        }
        UpdateDeleteButton(d);
    });
}

std::shared_ptr<UltraCanvasContainer> BuildDeleteIdPage(State* d) {
    PageParts parts = MakePage("cc-set-page-delete-id", Tr("Delete my ID"),
                               Tr("Your ChatCube ID, and what is kept for it, gone for good:"));
    d->deleteText = MakeText("cc-set-delete-text", "");
    parts.body->AddChild(d->deleteText);
    d->deleteBox = std::make_shared<UltraCanvasContainer>("cc-set-delete-box");
    d->deleteBox->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    d->deleteBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    d->deleteBox->SetMargin(6, 0, 0, 0);
    d->deleteCodeCaption = MakeText("cc-set-delete-code-caption",
                                    Tr("The 6-digit code your authenticator shows for \"ChatCube logout\":"));
    d->deleteBox->AddChild(d->deleteCodeCaption);
    d->deleteCode = MakeTextField("cc-set-delete-code", "123 456", 140);
    d->deleteBox->AddChild(d->deleteCode);
    d->deleteSure = MakeCheckbox("cc-set-delete-sure", Tr("I understand that nobody can undo this, not even ChatCube's "
                                                          "makers"), kTextWidth);
    d->deleteSure->onStateChanged = [d](CheckedState, CheckedState) { UpdateDeleteButton(d); };
    d->deleteBox->AddChild(d->deleteSure);
    d->deleteButton = MakeButton("cc-set-delete-go", Tr("Delete my ID"), 180, [d]() { DeleteId(d); });
    // Red, as what deletes is in ChatCube's menus.
    OnLook(d->deleteButton, [](UltraCanvasButton& button) {
        ButtonStyle st = button.GetStyle();
        st.normalColor = L().danger;
        st.hoverColor = Darker(L().danger, 14);
        st.pressedColor = Darker(L().danger, 28);
        st.normalTextColor = st.hoverTextColor = st.pressedTextColor = InkOn(L().danger);
        st.disabledColor = L().well;
        st.disabledTextColor = L().inkFaint;
        button.SetStyle(st);
    });
    d->deleteBox->AddChild(d->deleteButton);
    parts.body->AddChild(d->deleteBox);
    d->deleteStatus = MakeText("cc-set-delete-status", "", kTextWidth, kTextFontSize, &Look::danger);
    parts.body->AddChild(d->deleteStatus);

    AddNote(parts, "cc-set-delete-note1",
            Tr("Messages that were delivered stay with the people who got them. The other networks you signed in to, "
               "and your ULTRA OS Cloud, are accounts of their own: they stay."));
    AddNote(parts, "cc-set-delete-note2",
            Tr("The relay keeps the number of a deleted ID, so that nobody can ever take it."));
    return parts.page;
}

// ===== START PAGE =====

std::shared_ptr<UltraCanvasContainer> BuildStartPage() {
    PageParts parts = MakePage("cc-set-page-start", Tr("Settings"), Tr("Open a section on the left and choose the page to set:"));
    AddNote(parts, "cc-set-start-note-general",
            Tr("General - whether ChatCube starts when the computer does, or only when you open it."));
    AddNote(parts, "cc-set-start-note1",
            Tr("Appearance - the light or the dark look, and how times and dates are written."));
    AddNote(parts, "cc-set-start-note-display",
            Tr("Display - which feature icons are beside the message field and which behind its + button, "
               "and the magnification glass for a screenshot's area."));
    AddNote(parts, "cc-set-start-note2",
            Tr("Messages - the key that sends, and whether typing is shown, to the other side and to you."));
    AddNote(parts, "cc-set-start-note-calls",
            Tr("Calls and sounds - the microphone, the speaker and the camera of a call, and what you hear when "
               "someone calls or writes."));
    AddNote(parts, "cc-set-start-note-handling",
            Tr("Handling - whether a picture is sent as a smaller, optimized copy or as the original file, "
               "and which videos are fetched to show their preview picture."));
    AddNote(parts, "cc-set-start-note3",
            Tr("Networks - your ChatCube ID, the Matrix, Telegram and Mastodon accounts and signing out of them, the "
            "people on this network, the proxy and the relay server."));
    AddNote(parts, "cc-set-start-note4",
            Tr("Extras - the folder ChatCube keeps your identity, contacts and history in, deleting your ID, the "
               "terms and the version."));
    AddNote(parts, "cc-set-start-note5",
            Tr("Every change applies straight away and is saved; there is nothing to confirm."));
    return parts.page;
}

// ===== PAGE SWITCHING =====

void UpdateRestoreButton(State* d) {
    if (!d->restoreButton) return;
    d->restoreButton->SetVisible(d->resets.count(d->shownPage) > 0);
    d->restoreButton->RequestRedraw();
}

// The list of pages and the page shown for the window's width: side by
// side, or - narrow - one at a time across the window, the page under a
// way back to the list.
void ApplyNarrow(State* d) {
    if (!d->window || !d->tree || !d->pageArea) return;
    const bool pageShown = d->shownPage != kPageStart;
    d->tree->SetVisible(!d->narrow || !pageShown);
    d->tree->size.width = d->narrow ? CSSLayout::Dimension::Auto() : CSSLayout::Dimension::Px(kTreeWidth);
    d->tree->layoutItem.SetFlexGrow(d->narrow ? 1 : 0).SetFlexShrink(d->narrow ? 1 : 0);
    d->tree->SetRowHeight(d->narrow ? kNarrowRow : 26);
    d->tree->SetFontSize(d->narrow ? kNarrowTreeFont : kTreeFontSize);
    // Every page in sight in the list, as a phone's settings are.
    if (d->narrow) d->tree->ExpandAll();
    d->pageArea->SetVisible(!d->narrow || pageShown);
    if (d->narrowHeader) {
        d->narrowHeader->SetVisible(d->narrow && pageShown);
        auto name = d->pageNames.find(d->shownPage);
        if (d->narrowTitle) d->narrowTitle->SetText(name == d->pageNames.end() ? std::string() : name->second);
    }
    // The page's room: the window's width (narrow) or what the list leaves.
    const int width = d->window->GetWidth();
    const int room = (d->narrow ? width : width - kTreeWidth) - 2 * kPagePadding;
    FitRule rule;
    rule.column = static_cast<float>(kTextWidth);
    rule.wideFrom = static_cast<float>(kFitsAnyway);
    FitWidths(*d->pageArea, static_cast<float>(std::max(0, kTextWidth - room)), rule, d->builtWidths);
    d->window->InvalidateLayout();
    d->window->RequestRedraw();
}

void ShowPage(State* d, const std::string& nodeId) {
    if (!d->pages.count(nodeId)) return;
    d->shownPage = nodeId;
    for (auto& [id, page] : d->pages) page->SetVisible(id == nodeId);
    if (nodeId == kPageAccounts) FillAccounts(d);     // where each network stands now
    if (nodeId == kPageCloud) RefreshCloud(d);        // how full it is now
    if (nodeId == kPageStartup) FillStartup(d);       // what the startup list says now
    if (nodeId == kPageLastSeen) FillLastSeen(d);     // what the relay says now
    if (nodeId == kPageBlocked) FillBlocked(d);       // who is blocked now
    if (nodeId == kPageDevices) FillDevices(d);       // the ID's devices now
    if (nodeId == kPageTranslation) FillLanguages(d); // the languages here now
    if (nodeId == kPageDeleteId) FillDeleteId(d);     // what this device can do about it now
    if (nodeId == kPageCallDevices) FillCallDevices(d);   // the devices there are now
    if (nodeId != kPageCallTest) StopDeviceTests(d);      // no device open behind another page
    // The sound of a message that came is set on two pages: each shows what the other set.
    if (nodeId == kPageAlerts && d->alertSoundSwitch) {
        d->syncing = true;
        d->alertSoundSwitch->SetChecked(d->settings->AlertSound());
        d->syncing = false;
    }
    if (nodeId == kPageSounds)
        for (size_t index = 0; index < d->soundDrops.size(); ++index) FillSoundDrop(d, index);
    UpdateRestoreButton(d);
    ApplyNarrow(d);
    if (d->window) d->window->RequestRedraw();
}

void AddPage(State* d, const char* pageId, const std::shared_ptr<UltraCanvasContainer>& page) {
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    d->pages[pageId] = page;
    d->pageArea->AddChild(page);
}

void AddTreeNode(State* d, const char* parentId, const char* id, const std::string& text) {
    TreeNodeData data;
    data.nodeId = id;
    data.text = text;
    d->tree->AddNode(parentId, data);
    d->pageNames[id] = text;
}

void BuildWindow(State* d, UltraCanvasWindowBase* parent) {
    WindowConfig wc;
    wc.title = Tr("ChatCube - Settings");
    wc.width = kWindowWidth;
    wc.height = kWindowHeight;
    wc.resizable = true;
    wc.type = WindowType::Dialog;
    wc.parentWindow = parent;
    d->window = CreateWindow(wc);
    if (!d->window || !d->window->IsCreated()) {
        d->window.reset();
        return;
    }
    d->window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    OnLook(d->window, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });

    // ----- narrow: over a page, the way back to the list and the page's name -----
    d->narrowHeader = std::make_shared<UltraCanvasContainer>("cc-set-narrow-header");
    d->narrowHeader->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    d->narrowHeader->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    d->narrowHeader->SetPadding(6, 8, 6, 8);
    OnLook(d->narrowHeader, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().ground);
        c.SetBorderBottom(1, L().line);
    });
    // Back to the list; the page chosen there again opens again.
    auto back = MakeButton("cc-set-back", Tr("Settings"), 110, [d]() {
        d->tree->ClearSelection();
        ShowPage(d, kPageStart);
    }, "back");
    back->size.height = CSSLayout::Dimension::Px(40);
    d->narrowHeader->AddChild(back);
    d->narrowTitle = MakeLabel("cc-set-narrow-title", "", 12.5f);
    d->narrowTitle->SetFontWeight(FontWeight::Bold);
    d->narrowTitle->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    d->narrowHeader->AddChild(d->narrowTitle);
    d->narrowHeader->SetVisible(false);
    d->window->AddChild(d->narrowHeader);

    // ----- the tree of pages | the page -----
    auto content = std::make_shared<UltraCanvasContainer>("cc-set-content");
    content->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    content->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    d->tree = std::make_shared<UltraCanvasTreeView>("cc-set-tree");
    d->tree->SetRowHeight(26);
    d->tree->SetSelectionMode(TreeSelectionMode::Single);
    d->tree->SetLineStyle(TreeLineStyle::NoLine);
    // The tree follows the theme (its scroll bar, the expanders) and is
    // given ChatCube's colours and size over it, now and after every change.
    OnLook(d->tree, [d](UltraCanvasTreeView& tree) {
        tree.SetFontSize(d->narrow ? kNarrowTreeFont : kTreeFontSize);
        tree.SetSelectionTextColor(L().ink);
        tree.SetBackgroundColor(L().sidebar);
        tree.SetTextColor(L().ink);
        tree.SetSelectionColor(L().accentSoft);
        tree.SetHoverColor(L().hover);
        // The +/- boxes of UltraFiler's tree, in the look's colours.
        tree.SetExpandButtonColors(L().well, L().lineStrong, L().inkMuted);
        tree.SetFocusRingColor(L().accent);
        tree.SetBorderRight(1, L().line);
    });
    // A section has no page of its own: opening one moves on to its first page.
    d->tree->SetShowFirstChildOnExpand(true);
    d->tree->SetAutoExpandSelectedNode(true);
    d->tree->size.width = CSSLayout::Dimension::Px(kTreeWidth);
    d->tree->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    TreeNodeData rootData;
    rootData.nodeId = "settings";
    rootData.text = Tr("Settings");
    d->tree->SetRootNode(rootData);
    // A phone starts nothing with the system, and has no pointer to magnify.
#if !defined(__ANDROID__) && !defined(ULTRACANVAS_IOS)
    AddTreeNode(d, "settings", kPageGeneral, Tr("General"));
    AddTreeNode(d, kPageGeneral, kPageStartup, Tr("Startup"));
    constexpr bool kPhone = false;
#else
    constexpr bool kPhone = true;
#endif
    AddTreeNode(d, "settings", kPageAppearance, Tr("Appearance"));
    AddTreeNode(d, kPageAppearance, kPageLook, Tr("Look"));
    AddTreeNode(d, kPageAppearance, kPageTime, Tr("Time & date"));
    AddTreeNode(d, "settings", kPageDisplay, Tr("Display"));
    AddTreeNode(d, kPageDisplay, kPageFeatures, Tr("Feature icons"));
    if (!kPhone) AddTreeNode(d, kPageDisplay, kPageMagnifier, Tr("Mouse pointer magnification glass"));
    AddTreeNode(d, "settings", kPageMessages, Tr("Messages"));
    AddTreeNode(d, kPageMessages, kPageSending, Tr("Sending"));
    AddTreeNode(d, kPageMessages, kPageTyping, Tr("Typing"));
    AddTreeNode(d, kPageMessages, kPageFormatting, Tr("Formatting"));
    AddTreeNode(d, kPageMessages, kPageLastSeen, Tr("Last online"));
    AddTreeNode(d, kPageMessages, kPageAlerts, Tr("New messages"));
    AddTreeNode(d, kPageMessages, kPageBlocked, Tr("Blocked people"));
    AddTreeNode(d, "settings", kPageCalls, Tr("Calls and sounds"));
    AddTreeNode(d, kPageCalls, kPageCallDevices, Tr("Devices"));
    AddTreeNode(d, kPageCalls, kPageCallTest, Tr("Test"));
    // A phone has one window, in front already, and its own notifications.
    if (!kPhone) AddTreeNode(d, kPageCalls, kPageIncoming, Tr("Incoming calls"));
    AddTreeNode(d, kPageCalls, kPageSounds, Tr("Sounds"));
    AddTreeNode(d, "settings", kPageHandling, Tr("Handling"));
    AddTreeNode(d, kPageHandling, kPageTransfer, Tr("Transfer images"));
    AddTreeNode(d, kPageHandling, kPageVideoPreviews, Tr("Video previews"));
    AddTreeNode(d, kPageHandling, kPageCopyMessages, Tr("Copy messages"));
    if (d->hooks->translation) AddTreeNode(d, kPageHandling, kPageTranslation, Tr("Translation"));
    AddTreeNode(d, "settings", kPageNetworks, Tr("Networks"));
    AddTreeNode(d, kPageNetworks, kPageAccounts, Tr("Accounts"));
    AddTreeNode(d, kPageNetworks, kPageDevices, TrC("account", "Devices"));
    AddTreeNode(d, kPageNetworks, kPageLocal, Tr("Local network"));
    AddTreeNode(d, kPageNetworks, kPageProxy, Tr("Proxy"));
    AddTreeNode(d, kPageNetworks, kPageRelay, Tr("Relay"));
    const bool hasCloud = d->hooks->cloud && d->hooks->cloud->GetInfo().canSignIn;
    if (hasCloud) AddTreeNode(d, kPageNetworks, kPageCloud, Tr("Cloud storage"));
    AddTreeNode(d, "settings", kPageExtras, Tr("Extras"));
    AddTreeNode(d, kPageExtras, kPageDataFolder, Tr("Data folder"));
    AddTreeNode(d, kPageExtras, kPageDeleteId, Tr("Delete my ID"));
    AddTreeNode(d, kPageExtras, kPageAbout, Tr("About"));
    // After the nodes: hiding the root makes the sections the top level.
    d->tree->SetRootVisible(false);
    content->AddChild(d->tree);

    d->pageArea = std::make_shared<UltraCanvasContainer>("cc-set-pages");
    d->pageArea->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    d->pageArea->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    OnLook(d->pageArea, [](UltraCanvasContainer& c) { c.SetBackgroundColor(L().panel); });
    content->AddChild(d->pageArea);

    AddPage(d, kPageStartup, BuildStartupPage(d));
    AddPage(d, kPageLook, BuildLookPage(d));
    AddPage(d, kPageTime, BuildTimePage(d));
    AddPage(d, kPageFeatures, BuildFeaturesPage(d));
    AddPage(d, kPageMagnifier, BuildMagnifierPage(d));
    AddPage(d, kPageSending, BuildSendingPage(d));
    AddPage(d, kPageTyping, BuildTypingPage(d));
    AddPage(d, kPageFormatting, BuildFormattingPage(d));
    AddPage(d, kPageLastSeen, BuildLastSeenPage(d));
    AddPage(d, kPageAlerts, BuildAlertsPage(d));
    AddPage(d, kPageBlocked, BuildBlockedPage(d));
    AddPage(d, kPageCallDevices, BuildCallDevicesPage(d));
    AddPage(d, kPageCallTest, BuildCallTestPage(d));
    AddPage(d, kPageIncoming, BuildIncomingCallsPage(d));
    AddPage(d, kPageSounds, BuildSoundsPage(d));
    AddPage(d, kPageTransfer, BuildTransferPage(d));
    AddPage(d, kPageVideoPreviews, BuildVideoPreviewsPage(d));
    AddPage(d, kPageCopyMessages, BuildCopyMessagesPage(d));
    if (d->hooks->translation) AddPage(d, kPageTranslation, BuildTranslationPage(d));
    AddPage(d, kPageAccounts, BuildAccountsPage(d));
    AddPage(d, kPageDevices, BuildDevicesPage(d));
    AddPage(d, kPageLocal, BuildLocalNetworkPage(d));
    AddPage(d, kPageProxy, MakeProxySettingsPage("cc-set-proxy", d->window.get()));
    AddPage(d, kPageRelay, BuildRelayPage(d));
    if (hasCloud) AddPage(d, kPageCloud, BuildCloudPage(d));
    AddPage(d, kPageDataFolder, BuildDataFolderPage(d));
    AddPage(d, kPageDeleteId, BuildDeleteIdPage(d));
    AddPage(d, kPageAbout, BuildAboutPage(d));
    AddPage(d, kPageStart, BuildStartPage());
    d->window->AddChild(content);

    // ----- the bar at the foot: [Restore defaults]            [Close] -----
    auto bottom = std::make_shared<UltraCanvasContainer>("cc-set-bottom");
    bottom->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bottom->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    bottom->SetPadding(8, 12, 8, 12);
    OnLook(bottom, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().ground);
        c.SetBorderTop(1, L().line);
    });
    // The left part takes the room Close leaves, so Close keeps its place
    // whether or not the page has defaults to restore.
    auto bottomLeft = std::make_shared<UltraCanvasContainer>("cc-set-bottom-left");
    bottomLeft->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bottomLeft->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    d->restoreButton = MakeButton("cc-set-restore", Tr("Restore defaults"), 150, [d]() {
        auto it = d->resets.find(d->shownPage);
        if (it == d->resets.end()) return;
        // The controls are set with the handlers quiet, then saved and
        // applied once.
        d->syncing = true;
        it->second();
        d->syncing = false;
        if (d->shownPage == kPageCallDevices) ApplyCallDeviceChoice(d);     // a call may be using them
        else ApplyAndSave(d);
        if (d->window) d->window->RequestRedraw();
    });
    d->restoreButton->SetVisible(false);
    bottomLeft->AddChild(d->restoreButton);
    bottom->AddChild(bottomLeft);
    bottom->AddChild(MakeButton("cc-set-close", Tr("Close"), 90, [d]() {
        if (d->window) d->window->Close();
    }));
    d->window->AddChild(bottom);

    d->tree->onNodeSelected = [d](TreeNode* node) {
        if (!node) return;
        // A section moves on to its first page.
        TreeNode* leaf = node;
        while (leaf && leaf->HasChildren()) leaf = leaf->FirstChild();
        if (leaf && leaf != node) {
            d->tree->SelectNode(leaf);
            return;
        }
        ShowPage(d, node->data.nodeId);
    };
    // A phone, a window made narrow: the list and the page take turns.
    d->window->onWindowResize = [d](int width, int) {
        d->narrow = width < kNarrowWidth;
        ApplyNarrow(d);
    };
    d->narrow = d->window->GetWidth() < kNarrowWidth;
    // Every section is closed at first, so the window opens on the start page.
    ShowPage(d, kPageStart);

    // Escape closes, as every dialog of the framework does.
    d->window->SetEventCallback([](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
            if (auto tw = event.targetWindow.lock()) static_cast<UltraCanvasWindow*>(tw.get())->Close();
            return true;
        }
        return false;
    });
    d->window->onWindowClosed = [d]() {
        d->closed = true;
        d->legal.Close();
        StopDeviceTests(d);         // the microphone and the camera are let go
    };
    d->legal.onOpenLink = [d](const std::string& url) {
        if (d->hooks->openLink) d->hooks->openLink(url);
    };
    d->window->Show();
}

} // namespace

ChatCubeSettingsWindow::ChatCubeSettingsWindow(Settings& settings, std::string version, std::string dataFolder,
                                               Hooks hooks)
    : settings_(settings), version_(std::move(version)), dataFolder_(std::move(dataFolder)),
      hooks_(std::move(hooks)) {}

ChatCubeSettingsWindow::~ChatCubeSettingsWindow() {
    Close();
}

void ChatCubeSettingsWindow::Show(UltraCanvasWindowBase* parent, const std::string& page) {
    // The page's place in the list, which opens the page.
    const auto showPage = [&page](State* d) {
        TreeNode* node = page.empty() ? nullptr : d->tree->FindNode(page);
        if (!node) return;
        if (TreeNode* section = node->parent) d->tree->ExpandNode(section);
        d->tree->SelectNode(node);
    };
    // Raise the open one instead of opening a second.
    if (state_ && state_->window && !state_->closed) {
        state_->window->Show();
        showPage(state_.get());
        return;
    }
    auto state = std::make_shared<State>();
    state->settings = &settings_;
    state->hooks = &hooks_;
    state->version = version_;
    state->dataFolder = dataFolder_;
    BuildWindow(state.get(), parent);
    if (!state->window) return;
    state_ = std::move(state);      // keeps the widgets alive, the last closed one's going now
    showPage(state_.get());
}

void ChatCubeSettingsWindow::Close() {
    if (state_ && state_->window && !state_->closed) state_->window->Close();
}

void ChatCubeSettingsWindow::RefreshHistory() {
    if (!state_ || !state_->window || state_->closed) return;
    if (state_->shownPage == kPageDevices) ShowHistory(state_.get());
}

std::string ChatCubeSettingsWindow::HistoryText(const UltraIMHistoryState& state) {
    // Nobody is there to give them - the chats that were asked for, or what
    // this device missed while it was away for long: said, so that the
    // owner can do something about it.
    if (state.waiting) return Tr("Open ChatCube on another of your devices to bring your earlier messages here.");
    // The device that has them asks its owner first - or was told no.
    if (state.refused) return Tr("Copying your chats to this device was not allowed on your other device.");
    if (state.awaitsApproval) return Tr("Your other device asks whether this one may copy your chats: allow it there.");
    if (state.scope == UltraIMHistoryScope::Nothing) return std::string();
    if (state.finished)
        return state.scope == UltraIMHistoryScope::Everything
                   ? Tr("Your chats were copied to this device.")
                   : Tr("Your chats of the last 30 days were copied to this device.");
    if (state.chatsTotal > 0)
        return TrF("Copying your chats to this device: chat {0} of {1}\xE2\x80\xA6",
                   std::to_string(std::min(state.chatsDone + 1, state.chatsTotal)), std::to_string(state.chatsTotal));
    return Tr("Copying your chats to this device\xE2\x80\xA6");
}

void ChatCubeSettingsWindow::RefreshDevices() {
    if (!state_ || !state_->window || state_->closed) return;
    if (state_->shownPage == kPageDevices) FillDevices(state_.get());
}

void ChatCubeSettingsWindow::RefreshLanguages() {
    if (!state_ || !state_->window || state_->closed) return;
    if (state_->shownPage == kPageTranslation) FillLanguages(state_.get());
}

void ChatCubeSettingsWindow::DeviceLinkChanged(const UltraIMDeviceLink& link) {
    if (!state_ || !state_->window || state_->closed) return;
    ShowLinkStep(state_.get(), link);
    // Linked: the list has one more.
    if (link.step == UltraIMDeviceLinkStep::Done && state_->shownPage == kPageDevices) FillDevices(state_.get());
}

void ChatCubeSettingsWindow::RefreshAccounts() {
    if (!state_ || !state_->window || state_->closed) return;
    FillAccounts(state_.get());
    // The relay reached, or lost, while its page is shown.
    if (state_->shownPage == kPageLastSeen) FillLastSeen(state_.get());
}

} // namespace ChatCube
