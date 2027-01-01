// Apps/UltraMail/ui/UltraMailApp.cpp
// Version: 0.18.0 - a removed account takes its outbox messages and its S/MIME identity with
//                  it, and what could not go at once goes at the next start
//                  (UltraMailAccountRemoval.h)
// Version: 0.17.0 - every text goes through Tr; a failed check says why in the reader's language
//                  (ReasonOf), with the network's own words under the connection details
// Version: 0.16.0 - an account just added asks, once it is connected, whether all its folders
//                  are to be downloaded in the background (AskFolderDownload), and does so
//                  one after the other behind the inbox (ContinueFolders); its threads
//                  are counted, and end before the program does (StartWorker, StopDownloads)
// Version: 0.15.0 - an account just added can be used while its mail comes in: the folder tree
//                  shows its folders at once, a check brings the newest messages' text only
//                  and the older mail follows in the background (ContinueHistory), and
//                  clicking its tile or inbox does not start the download a second time;
//                  the messages around the one being read are fetched ahead (PrefetchBodies)
// Version: 0.14.1 - the sender icons are fetched by UltraNet (UltraNetSiteIcon.h)
// Version: 0.14.0 - an unsent message is kept in the Drafts folder on this computer when its
//                   window is closed with Yes (KeepDraft), and opened from there again; the
//                   compose window's spelling settings are remembered; a new folder of a JMAP
//                   account keeps its name as typed
// Version: 0.13.1 - the compose, message source, Contacts and Outbox windows open over the window
//                   they were opened from, on its monitor
// Version: 0.13.0 - a message being deleted shows it in the list at once (red, MarkDeleting) and
//                   leaves it as the server confirms it: RunMailboxAction's onStart / onFailure,
//                   RunMessagesAction's eachDone
// Version: 0.12.0 - several messages selected in the list deleted, moved, marked as spam or
//                   as read together (RunMessagesAction): one connection, one refresh
// Version: 0.11.2 - the quit-during-transfers dialog in whole translated sentences
// Version: 0.11.1 - "Always from this sender" (pictures) keeps a no-reply address with a
//                   code per message as one sender (SenderLists::Normalize)
// Version: 0.11.0 - the look follows a change of the theme while UltraMail is open: a theme
//                   change handler (ApplyLook) styles every open window again
// Version: 0.10.1 - Settings > Display > Email warnings reach the reading pane's warning strip
// Version: 0.10.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.9.44 - an earlier version's body directories moved to the case-safe layout at start
// Version: 0.9.43 - a sent message is reported in a popup window or in the status
//                  bar (Settings > Handling > Email send notification)
// Version: 0.9.42 - Import: .eml, .emlx and Outlook .msg files into the folder on show
//                  (uploaded to the server, synced back); an attachment that is a
//                  program or script is never opened, only offered to be saved
// Version: 0.9.41 - Mail security per account (the security dialog: Account Settings and
//                  after adding an account); new messages start as it says
// Version: 0.9.40 - the account bar's counters filter the list (New today, all
//                  unread mail, Waiting for reply); a click on the rest of the
//                  card, or "Show all emails" under it, shows all mail again
// Version: 0.9.39 - the compose window opens wide enough for its toolbar in
//                  one row; Settings > Reading > Attachments reaches the reading
//                  pane and the compose windows
// Version: 0.9.38 - a recipient suggestion's menu: Edit contact, Delete address,
//                  Set as SPAM; blocked senders are not suggested; Edit contact
//                  (here and for a message's sender) edits that address; a
//                  deleted address is forgotten; a known service is collected
//                  only with its domain proven; Contacts > Other > Remove
//                  collected contacts; services collected also from bodies
//                  downloaded later (CollectServices, CollectServiceOf)
// Version: 0.9.37 - the new-mail notification carries where its click leads
//                   (launch), and UltraMail is the activator of its Windows
//                   toasts, so a click opens the mail after the broker host
//                   quit or with UltraMail closed
// Version: 0.9.36 - the quit question says that what an upload to an FTP or
//                   SFTP account sent is removed the next time it is used
// Version: 0.9.35 - the last-window test is the framework's
//                   (UltraCanvasApplicationBase::ClosingEndsApplication)
// Version: 0.9.34 - quitting while a cloud upload or download runs asks first
//                   ("An upload is still running — quit anyway?")
// Version: 0.9.33 - the cloud stores and service are shared, and the compose
//                   window gets the shared service for the cloud link picker
// Version: 0.9.32 - after the computer was switched on (the last connection to a
//                   mail server more than ten minutes old), the alerts of failed
//                   background checks wait for Settings > Mail > Connection's
//                   period, and the accounts held back are checked again after it
// Version: 0.9.31 - a password typed on the server settings page drops stored
//                   OAuth tokens, so the account switches to it
// Version: 0.9.30 - trusted and blocked senders: set at start, changed from the
//                   sender menus or Settings, the changed senders' mail judged
//                   again; a trusted sender's pictures load like a contact's
// Version: 0.9.29 - Settings > Spam/scam warnings: the scan's options set at start
//                   and on a change, which has the stored verdicts judged again
// Version: 0.9.28 - the window first: only what the first frame shows is done
//                   before it (the mail list and the selected message);
//                   the mail plug-ins, the vault, the cloud accounts, the
//                   cache pruning and the first check follow (FinishStartup)
// Version: 0.9.27 - the timing trace: the stages of the start and of an account
//                   switch, the mail checks, and the frames that follow, with
//                   their times, on the console and in trace.log
// Version: 0.9.26 - new mail puts a notification on screen through UltraMessage
//                   (Settings > Display > Notifications); a click on it opens
//                   the mail
// Version: 0.9.25 - sender icons are fetched by the icon cache's loader when the list
//                   paints a row that lacks one (no longer on the sync worker);
//                   website icons (Settings > Privacy > Sender icons)
// Version: 0.9.24 - how often new mail is checked comes from Settings > Mail > New
//                   mail (20 seconds to 10 minutes); an account still syncing is
//                   not synced a second time beside it
// Version: 0.9.23 - the senders of a sync's new mail go into the address book in one
//                   transaction (CollectSenders), not a search and a commit each
// Version: 0.9.22 - recipient suggestions ranked by how often - and how lately - each
//                   address is written to
// Version: 0.9.21 - the compose window's To / Cc / Bcc complete from the address book
// Version: 0.9.20 - a mailto: link's cc and bcc go into the new message
// Version: 0.9.19 - a clicked mail address in a message opens a new message to it
// Version: 0.9.18 - Settings > Display > Links: a link's address in the status line or
//                   as a tooltip (ApplyLinkDisplay)
// Version: 0.9.17 - the status line lists a message's links (summary, every link in
//                   its tooltip) and shows where the link under the pointer goes
// Version: 0.9.16 - Edit and Delete in the Outbox window wait for a running
//                   send instead of refusing; a Drafts copy that cannot be
//                   deleted now is deleted by a later pass
// Version: 0.9.15 - the Outbox window: the waiting messages with Send now,
//                   Edit and Delete (toolbar "Outbox (N)"); a sent message
//                   is filed in the Sent folder; outbox work runs in one queue
// Version: 0.9.14 - Send queues the message, closes the compose window and sends
//                   in the background, keeping a copy in Drafts until it has
//                   gone out; a message not sent is reported with Retry and
//                   tried again by itself (OutboxRetryClock)
// Version: 0.9.13 - a compose window per message: each has its own view, so a
//                   second one no longer takes over the first one's buttons
// Version: 0.9.12 - a signature per account (Account Settings > Signature): put
//                   into new mail, replies and forwards
// Version: 0.9.11 - and right after the computer wakes from sleep (WakeDetector)
// Version: 0.9.10 - new mail is fetched right after start, not five minutes later
// Version: 0.9.9 - a Settings window (gear at the right end of the toolbar, as in
//                  UltraFiler): layout, HTML / plain text, text size, remote-image
//                  policy with trusted websites, sender icons
// Version: 0.9.8 - replies and forwards of HTML mail keep the formatting
// Version: 0.9.7 - the vault auto-unlocks with a local device key (Thunderbird-
//                  style, no master-password prompt); old vaults migrate once
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailApp.h"
#include "UltraMailHeaderText.h"

#include "UltraMailAlerts.h"
#include "UltraMailStorage.h"
#include "UltraMailSecureKeys.h"
#include "UltraMailSettingsDialog.h"
#include "UltraMailTheme.h"

#include "UltraMailAttachmentCache.h"
#include "UltraMailDiscovery.h"
#include "UltraMailFolderNames.h"
#include "UltraMailCredentialVault.h"
#include "UltraMailComposer.h"
#include "UltraMailRichComposer.h"
#include "UltraMailSecurityDialog.h"
#include "UltraMailSignatureDialog.h"
#include "UltraMailSender.h"
#include "UltraMailContactCollector.h"
#include "UltraMailSyncService.h"
#include "UltraMailUnsubscribe.h"
#include "UltraMailOAuth.h"
#include "UltraMailLoginCheck.h"
#include "UltraMailWaitDialog.h"
#include "UltraMailOAuthCodeDialog.h"
#include "UltraMailTrace.h"
#include "UltraMailWorkers.h"
#include "UltraMailMessageImport.h"

#include <UltraCloud/UltraCloudMemory.h>

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasDataFolder.h"     // DataFolderHome

#include <UltraNet/UltraNetCore.h>
#include <UltraNet/UltraNetHttp.h>
#include <UltraNet/UltraNetPlugins.h>
#include <UltraNet/UltraNetMime.h>
#include <UltraNet/UltraNetSiteIcon.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <atomic>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include "UltraCanvasPathUtf8.h"
#include "UltraMailSenderBrands.h"   // RegistrableDomain
#include "UltraLocalisation/UltraLocalisation.h"
#include <map>
#include <set>

// ULTRAMAIL_VERSION comes from the build alone: CMake reads the first line of
// Docs/UltraMail/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it as a
// compile definition. No fallback, so a build that lost it fails instead of
// showing a wrong number in the window title.
#ifndef ULTRAMAIL_VERSION
#error "ULTRAMAIL_VERSION is not defined: build through CMake, which reads it from Docs/UltraMail/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraMail {

namespace {
constexpr int   kWindowWidth   = 1180;
constexpr int   kWindowHeight  = 760;
constexpr int   kActionIcon    = 12;
// The first fetch after start waits this long, so the main window is painted
// (with the cached mail) before the network work begins.
constexpr unsigned int kStartupSyncDelayMs = 400;
// How often the background sync asks the scheduler which accounts are due:
// the shortest interval offered is 20 seconds, so a tick of a few seconds
// keeps every choice on time without a timer per account.
constexpr unsigned int kSyncTickMs = 5000;
// A push watch that ended, or could not be opened, is tried again after this.
constexpr int64_t kPushRetrySec = 60;
// After a wake from sleep, the check waits this long: Wi-Fi usually needs a few
// seconds to reconnect, and a check before that would only report "offline".
constexpr unsigned int kWakeSyncDelayMs = 5000;

std::string IconPath(const std::string& name) {
    return UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/icons/" + name);
}

} // namespace

std::string UltraMailApp::LocalPart(const std::string& email) {
    auto at = email.find('@');
    return at == std::string::npos ? email : email.substr(0, at);
}

std::string UltraMailApp::SlugFromEmail(const std::string& email) {
    std::string slug;
    for (char c : email) {
        if (std::isalnum(static_cast<unsigned char>(c)))
            slug.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        else
            slug.push_back('-');
    }
    return slug;
}

UltraMailApp::~UltraMailApp() {
    if (themeHandler_) UltraCanvas::UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    ComposeSpelling::SetSettings(ComposeSpelling::Settings(), nullptr);
    feed_.SetOnNotificationAction(nullptr);   // a late click finds no app
    pushAlive_->store(false);                 // a late push callback finds no app
    bodiesAlive_->store(false);               // the message files' encryption stops
    if (IMailboxProtocolPlugin* jmap = JmapPlugin())
        for (const auto& [accountId, watch] : pushWatches_) jmap->StopWatching(watch.handle);
    pushWatches_.clear();
    vault_.Lock();   // wipe the derived key and decrypted secrets
}

bool UltraMailApp::Initialize(const std::string& dataDir, std::string* outError) {
    // Only what the window's first frame needs: the stored mail, the settings,
    // the address book (the sender badges) and the outbox (its button). The
    // rest - the mail plug-ins, the vault, the cloud accounts, the cache
    // pruning - waits until the window is on screen (FinishStartup).
    // Each step on a line of its own in the timing trace: a slow start on one
    // computer is one of these, and which one is the whole question.
    std::optional<Trace::Stage> step;
    step.emplace("Data folder", 0);
    std::error_code ec;
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dataDir), ec);
    if (ec && outError) *outError = ec.message();
    const std::string dbPath = dataDir + "/mail.db";

    // The mail kept here is encrypted at rest with the storage key in the
    // vault (UltraMailStorage.h), so the vault comes first: opened by main()
    // (OpenVault, with the Primary Password when one is set), or here with
    // the device key. A plain database from an earlier version is encrypted
    // in place, once; the message files follow in the background
    // (FinishStartup). Without a vault (a build with no crypto backend) the
    // mail stays as it is.
    step.emplace("Storage key; encrypt an earlier version's databases", 0);
    if (vault_.GetDirectory().empty()) vault_ = CredentialVault(dataDir + "/vault");
    if (!vault_.IsUnlocked()) vault_.TryAutoUnlock();
    if (vault_.IsUnlocked()) {
        std::string why;
        storageKey_ = LoadStorageKey(vault_, /*create=*/true, why);
        if (!storageKey_) Trace::Line("The stored mail stays unencrypted: " + why);
    } else {
        Trace::Line("The vault is locked: the stored mail is opened unencrypted");
    }
    SetBodyKey(BodyKey(storageKey_));
    if (storageKey_) {
        for (const char* file : { "mail.db", "contacts.db", "outbox.db", "drafts.db", "cloud.db" }) {
            const UltraDbResult converted = EncryptDatabaseFile(dataDir + "/" + file, DatabaseKey(storageKey_, file));
            if (converted)
                continue;
            Trace::Line(std::string("Could not encrypt ") + file + ": " + DetailLine(converted));
            if (std::string(file) == "mail.db") {
                if (outError) *outError = TrF("The mailbox could not be encrypted: {0}", DetailLine(converted));
                return false;
            }
        }
    }

    step.emplace("Open the mail database (mail.db, two connections)", 0);
    UltraDbResult opened = store_.Open("ultramail", dbPath, DatabaseKey(storageKey_, "mail.db"));
    if (opened) opened = workerStore_.Open("ultramail-worker", dbPath, DatabaseKey(storageKey_, "mail.db"));
    if (!opened) {
        if (outError) *outError = DetailLine(opened);
        return false;
    }

    dataDir_  = dataDir;
    cacheDir_ = dataDir + "/cache";
    attachmentDir_ = cacheDir_ + "/attachments";   // pruned by FinishStartup
    mailDir_  = dataDir + "/mail";
    // An earlier version's body directories to their present names (once):
    // before anything reads or writes a body.
    step.emplace("Body cache layout", 0);
    if (const int moved = MigrateBodyCache(mailDir_, store_); moved > 0)
        Trace::Line(std::to_string(moved) + " folder(s) of cached mail moved to the new layout");
    // App-wide view preferences (e.g. the reading pane). A missing file keeps
    // the defaults; it is written the first time the user changes a setting.
    prefsPath_ = dataDir + "/preferences.ini";
    step.emplace("Preferences", 0);
    prefs_.Load(prefsPath_);
    // When a mail server was last reached, in this run or an earlier one: long
    // enough ago, and the computer was most likely just switched on - the
    // first check's failure is then no alert (SwitchOnQuiet).
    lastConnectedPath_ = dataDir + "/" + kLastConnectedFileName;
    lastConnected_ = lastConnectedWritten_ = ReadLastConnected(lastConnectedPath_);
    BeginSwitchOnQuiet("Start");
    // Which spam/scam warnings the content scan gives - before anything is
    // scanned, on the sync's threads or in the reading pane.
    SetThreatScanOptions(prefs_.scamWarnings);
    SetSenderLists(prefs_.senderLists);
    ComposeSpelling::SetSettings({ prefs_.spellCheck, prefs_.spellLanguage, prefs_.spellAutoLanguage,
                                   prefs_.spellAutoCorrect },
                                 [this](const SpellSettings& spelling) {
        prefs_.spellCheck        = spelling.enabled;
        prefs_.spellLanguage     = spelling.language;
        prefs_.spellAutoLanguage = spelling.autoLanguage;
        prefs_.spellAutoCorrect  = spelling.autoCorrect;
        prefs_.Save(prefsPath_);
    });
    ApplyNeedsAnswerRules();
    // The sender-icon cache (the badge left of every subject line) lives under
    // the cache directory; it is safe to point at it before the folder exists.
    step.emplace("Sender icon cache", 0);
    ConfigureSenderIcons();
    // The credential vault was opened by main() before this (OpenVault, with
    // the Primary Password when one is set); a caller that did not gets one
    // that stays locked until FinishStartup tries the device key.
    step.emplace("Credential vault and OAuth clients", 0);
    if (vault_.GetDirectory().empty()) vault_ = CredentialVault(dataDir + "/vault");
    // The browser sign-in runs through the ULTRA OS sign-in service by default
    // (README, "OAuth2 sign-in"); oauth.ini in the data folder may name another
    // service ([service] url) or a client of this installation's own.
    OAuthApps::LoadFile(dataDir + "/oauth.ini");

    // The address book + outbox are global (account-independent) stores. A
    // failure here is not fatal — the rest of the client still works — but it
    // must not be silent: remember it so the feature that needs the store can
    // say what went wrong instead of doing nothing.
    step.emplace("Open the address book, the outbox and the drafts (contacts.db, outbox.db, drafts.db)", 0);
    if (UltraDbResult c = contacts_.Open("ultramail-contacts", dataDir + "/contacts.db",
                                         DatabaseKey(storageKey_, "contacts.db")); !c)
        contactsError_ = DetailLine(c);
    if (UltraDbResult o = outbox_.Open("ultramail-outbox", dataDir + "/outbox.db",
                                       DatabaseKey(storageKey_, "outbox.db")); !o)
        outboxError_ = DetailLine(o);
    if (UltraDbResult d = drafts_.Open("ultramail-drafts", dataDir + "/drafts.db",
                                       DatabaseKey(storageKey_, "drafts.db")); !d)
        draftsError_ = DetailLine(d);

    // The networking library itself (curl's global setup), not its plug-ins:
    // the list's first paint asks for sender icons, which are fetched on the
    // icon cache's threads. The mail plug-ins load in FinishStartup.
    step.emplace("Networking library (UltraNet)", 0);
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    // A mailbox sync over JMAP is a long run of calls to one server: keep the
    // connection between them (UltraNetConfig::reuseHttpConnections, off by
    // default for the devices a pooled connection surprises).
    {
        UltraNetConfig net = UltraNet_GetConfig();
        net.reuseHttpConnections = true;
        UltraNet_SetConfig(net);
    }

    step.emplace("Accounts", 0);
    LoadAccounts();
    step.emplace("Count every account's mail (unread, today, waiting for reply)", 0);
    store_.GetAccountStatus(status_);
    step.reset();
    Trace::Line(std::to_string(accounts_.size()) + " account(s)");
    for (const auto& a : accounts_) feed_.SetAccount(a.accountId, a.email, a.displayName);
    // A click on UltraMail's new-mail notification arrives on the bus thread.
    feed_.SetOnNotificationAction([this](const std::string& notificationId, const std::string&) {
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, notificationId]() { OpenFromNotification(notificationId); });
    });
    // On Windows a click on a toast in the Action Center after the broker
    // host quit - or with UltraMail closed, which Windows then starts - comes
    // to UltraMail's own activator (on the UI thread). Elsewhere a no-op.
    UltraCanvas::RegisterNotificationActivator(
        kUltraMailAppId, [this](const UltraCanvas::NotificationActivation& click) { OpenFromActivation(click); });
    return true;
}

std::shared_ptr<UltraCanvasWindow> UltraMailApp::CreateMainWindow() {
    WindowConfig config;
    config.title  = "UltraMail " ULTRAMAIL_VERSION;
    config.width  = kWindowWidth;
    config.height = kWindowHeight;
    config.backgroundColor = Theme::PageBackground();
    std::optional<Trace::Stage> step;
    step.emplace("Create the window", 0);
    window_ = CreateWindow(config);
    Theme::SetFill(window_, Theme::PageBackground);
    GuardQuitDuringTransfers(window_);
    // The timing trace hears of every frame; the first few after the start
    // are reported in full, timed from the start of the process.
    if (Trace::Enabled()) {
        window_->onFrameRendered = [this](const WindowFrameTiming& timing) { TraceFrame(timing); };
        TraceNextFrames("the process started", 0);
    }

    const float w = static_cast<float>(config.width);
    const float h = static_cast<float>(config.height);

    // The start page (logo, title, "Add email account") is built by Refresh
    // when there is no account - not at every start: its logo is a large
    // picture to decode, for a page that is hidden once an account exists.

    // Account view — actions column + account bar on top, inbox | message below.
    step.emplace("Account view: toolbar, account bar, folder tree, list, reading pane");
    window_->AddChild(BuildAccountView(w, h));
    step.reset();

    // Both views are sized to the client area so their layouts follow the window.
    ResizeViews(w, h);
    window_->onWindowResize = [this](int cw, int ch) {
        ResizeViews(static_cast<float>(cw), static_cast<float>(ch));
    };

    // The look follows the theme from here: the elements that follow it by
    // themselves re-style as it changes, and ApplyLook brings UltraMail's own
    // colours after them (the handler runs after the application's, which
    // was installed first) - in this window and in every other one open.
    if (!themeHandler_)
        themeHandler_ = UltraCanvas::UltraCanvasTheme::AddChangeHandler(
            [this](const UltraCanvas::UltraCanvasTheme&) { ApplyLook(); });

    step.emplace("Fill it: the accounts, the address book, the selected inbox (Refresh)");
    Refresh();
    step.reset();

    // The message selected in the list is shown now, not after the first
    // paint: the window appears with it (main() shows the window, and the
    // framework draws its first frame before it is on screen).
    step.emplace("Show the selected message", 0);
    mailView_.ShowPendingPreviewNow();
    // The outbox button, when messages wait.
    step.emplace("Outbox count", 0);
    RefreshOutbox();
    step.reset();

    // Everything else once the window is on screen: two turns of the event
    // loop, so the first frame and its own follow-ups are done first.
    if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([this, app]() {
            app->PostToUIThread([this]() { FinishStartup(); });
        });
    } else {
        FinishStartup();
    }

    return window_;
}

void UltraMailApp::ApplyLook() {
    Theme::ReapplyLook();
    if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent())
        for (const auto& window : app->GetWindows())
            if (window) window->RequestRedraw();
}

void UltraMailApp::FinishStartup() {
    if (startupFinished_) return;
    startupFinished_ = true;
    Trace::Stage trace("After the window is on screen: the rest of the start");
    std::optional<Trace::Stage> step;

    // Attachments opened in the viewer are copies of what the message already
    // holds, so their folder is pruned at every start: what was not opened
    // for a week goes, then the oldest until the rest fits in 256 MB. Earlier
    // versions wrote them straight into the cache folder, where nothing else
    // keeps files (the sender icons have a folder of their own); those loose
    // files are cleared once. Files only, on a thread of its own: a large
    // cache on a slow disk does not hold the window.
    // With the stored mail encrypted (UltraMailStorage.h) these copies are
    // the one place an attachment lies on disk in the clear - the viewer it
    // was handed to needs a plain file - so they do not outlive the run they
    // were opened in: emptied at every start.
    StartWorker([cacheDir = cacheDir_, attachmentDir = attachmentDir_, sealed = GetBodyKey() != nullptr]() {
        Trace::Stage prune("Prune the attachment cache", 0);
        AttachmentCache(cacheDir).Prune(/*maxAgeSeconds=*/-1, /*maxBytes=*/0);
        AttachmentCache(attachmentDir).Prune(/*maxAgeSeconds=*/sealed ? -1 : 7 * 24 * 3600,
                                             /*maxBytes=*/256ull * 1024 * 1024);
    });

    // Messages downloaded by an earlier version are plain files: sealed with
    // the body key on a thread of their own, a file at a time, until UltraMail
    // closes. Reading takes either kind meanwhile (and after an interruption).
    if (GetBodyKey()) {
        StartWorker([mailDir = mailDir_, alive = bodiesAlive_]() {
            Trace::Stage seal("Encrypt the message files of an earlier version", 0);
            const size_t sealed = EncryptStoredBodies(mailDir, [alive]() { return !alive->load(); });
            if (sealed > 0) Trace::Line(std::to_string(sealed) + " message file(s) encrypted");
        });
    }

    // Cloud storage accounts (UltraCloud) for "Attach cloud link".
    step.emplace("Cloud storage accounts (cloud.db)", 0);
    UltraCloud::RegisterBuiltInProviders();
    cloudAccounts_->Open("ultramail-cloud", dataDir_ + "/cloud.db", DatabaseKey(storageKey_, "cloud.db"));
    cloudSecrets_ = std::make_shared<UltraCloud::VaultSecretStore>();   // in vault_
    cloud_ = std::make_shared<UltraCloud::CloudService>(cloudAccounts_, cloudSecrets_);

    // The UltraNet plug-in registry, so the SMTP / IMAP DSOs load. The
    // registry's default directory is relative to the working directory, which
    // only matches the build tree when the app is started from there; resolve
    // it against the executable instead (ULTRAMAIL_PLUGIN_DIR overrides).
    step.emplace("Mail plug-ins (IMAP, JMAP, SMTP)", 0);
    pluginDir_ = ResolvePluginDirectory();
    UltraNet_SetPluginDirectory(pluginDir_);
    UltraNet_RefreshPlugins();

    // The credential vault is open since the start (OpenVault, before the
    // stored mail was read): this only confirms it, and opens it with the
    // device key for a caller that did not open it first. A vault with a
    // Primary Password nobody typed stays locked until an action asks.
    step.emplace("Unlock the credential vault with the device key", 0);
    if (vault_.TryAutoUnlock()) VaultOpened();
    step.reset();
    Trace::Line("vault " + std::string(vault_.IsUnlocked() ? "unlocked" : "locked") +
                "; IMAP plug-in " + (ImapPlugin() ? "loaded" : "missing") +
                ", JMAP plug-in " + (JmapPlugin() ? "loaded" : "missing") + " (" + pluginDir_ + ")");

    // Register accounts for background sync (the live loop starts only when a
    // mailbox plug-in is present).
    step.emplace("Background sync timer, outbox retries", 0);
    StartBackgroundSync();
    // Messages left in the outbox by an earlier run go out by themselves,
    // shortly after start (once the window is up and the network had a moment).
    StartOutboxRetryTimer();
    // (and Drafts copies of deleted messages still to be removed)
    if (OutboxPending() > 0 || OutboxWithdrawn() > 0)
        outboxRetry_.RetryAt(NowMonotonicSec() + 20);
    step.reset();

    // A vault with a Primary Password that is still locked here (main() was
    // not the one that started this app): ask for it now, so mail syncs.
    if (!accounts_.empty() && !vault_.IsUnlocked()) {
        EnsureVaultUnlocked([this]() { RunSyncs(/*force=*/false); Refresh(); });
    } else if (!accounts_.empty() && AnyMailboxPlugin()) {
        // Fetch new mail right after start. The periodic timer's first tick is
        // five minutes out, so without this the inbox showed only what was
        // cached until Update was pressed - and the status line never said it
        // was checking. Every account is due (never synced in this run). A
        // background sync, not a user one: a network that is not up yet right
        // after boot takes the offline grace period instead of an alert. A
        // moment after the window is shown, so it paints first.
        if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent()) {
            app->StartTimer(kStartupSyncDelayMs, /*periodic=*/false, [this](UltraCanvas::TimerId) {
                Trace::Stage stage("Startup: the first mail check (start it)");
                RunSyncs(/*force=*/false);
            });
        }
    }

    // The message on screen since the start, if its body was not downloaded.
    if (pendingBodyFetch_) {
        const MessageEnvelope env = *pendingBodyFetch_;
        pendingBodyFetch_.reset();
        FetchMissingBody(env);
    }

    // Demo path: seed mail and auto-collect its senders; the main window shows
    // the mail. "contacts" also opens the contact manager on the collected
    // senders — on request only, since it lands on top of the main window.
    if (const char* dcol = std::getenv("ULTRAMAIL_DEMO_COLLECT"); dcol && *dcol) {
        SeedDemoMail();
        Refresh();
        if (std::string(dcol) == "contacts") OpenContacts();
    }
    // Demo path: seed contacts and open the contact manager.
    if (const char* dc = std::getenv("ULTRAMAIL_DEMO_CONTACTS"); dc && *dc == '1') {
        SeedDemoContacts();
        OpenContacts();
    }
    // Demo path: run the add-account flow for a given address (exercises
    // discovery + the credential vault + the result dialog).
    if (const char* addEmail = std::getenv("ULTRAMAIL_DEMO_ADD"); addEmail && *addEmail) {
        AccountDraft d;
        d.email = addEmail;
        d.password = "demo-password";
        HandleWizardSubmit(d);
    }
    // Demo path: seed messages + bodies (the main window shows them).
    if (const char* dm = std::getenv("ULTRAMAIL_DEMO_MAIL"); dm && *dm == '1') {
        SeedDemoMail();
        Refresh();
    }
    // Demo path: send a draft (exercises the outbox queue + result dialog).
    if (const char* ds = std::getenv("ULTRAMAIL_DEMO_SEND"); ds && *ds == '1') {
        Draft d = Composer::NewMessage("Erika Example", "erika@gmail.com");
        d.to = {"bob@example.com"};
        d.subject = "Hello from UltraMail";
        d.body = Tr("This message was queued through the persistent outbox.");
        HandleSendDraft(d);
    }
    // Demo path: an in-memory cloud account with files, then a compose window
    // (exercises Attach file / Attach cloud link without a server).
    if (const char* dcl = std::getenv("ULTRAMAIL_DEMO_CLOUD"); dcl && *dcl) {
        SeedDemoCloud();
        ComposeView* view = OpenComposer(Composer::NewMessage("Erika Example", "erika@example.com"));
        if (*dcl == '2' && view) view->OpenCloudLinkPicker();   // =2: picker open too
    }
    // Demo path: open a reply-prefilled compose window.
    if (const char* dcomp = std::getenv("ULTRAMAIL_DEMO_COMPOSE"); dcomp && *dcomp == '1') {
        SourceMessage src;
        src.messageId = "<orig@example.com>";
        src.fromName = "Anna Schmidt"; src.fromAddr = "anna@example.com";
        src.to = {"erika@example.com"};
        src.subject = "Meeting notes";
        src.body = "Hi Erika,\n\nHere are the notes from our meeting.\n\nBest,\nAnna";
        src.date = "Tue, 14 Jan 2026 14:02:00 +0000";
        OpenComposer(Composer::Reply(src, "Erika Example", "erika@example.com", false));
    }
    // Demo path: one dialog on its own, to look at it (wizard, password,
    // password-new, oauth, wait, account - the last one on the demo account
    // seeded by ULTRAMAIL_DEMO_MAIL=1 - security and security-new, that
    // account's Mail security as from Account Settings and as at the end of
    // adding an account, outbox, settings, and compose: a formatted message with two
    // attachments).
    if (const char* dd = std::getenv("ULTRAMAIL_DEMO_DIALOG"); dd && *dd) {
        const std::string which = dd;
        UltraCanvas::UltraCanvasWindowBase* parent = window_.get();
        if (which == "wizard") AccountWizard::Show(parent, [](const AccountDraft&) {});
        else if (which == "password" || which == "password-new")
            PassphraseDialog::Show(parent, which == "password-new", "",
                                   [](const std::string&) {});
        else if (which == "oauth")
            OAuthCodeDialog::Show(parent, "Google", "erika@gmail.com",
                                  [](const std::string&) {});
        else if (which == "wait")
            WaitDialog::Show(parent, "Looking up server settings",
                "UltraMail is asking example.com and the Thunderbird provider database "
                "for the mail servers of erika@example.com\xE2\x80\xA6", nullptr, "server");
        else if (which == "account" && !accounts_.empty())
            HandleAccountSettings(accounts_.front().accountId);
        else if (which == "security" && !accounts_.empty())
            ShowSecurityDialog(accounts_.front().accountId, parent, std::string(), Tr("Cancel"), nullptr);
        else if (which == "security-new" && !accounts_.empty())   // as at the end of adding an account
            ShowSecurityDialog(accounts_.front().accountId, parent,
                               Tr("Optional: sign and encrypt mail from this account. You can do this later in "
                                  "Account Settings \xE2\x80\xBA Security."),
                               Tr("Skip"), nullptr);
        else if (which == "outbox") OpenOutbox();
        else if (which == "settings") OpenSettings();
        else if (which == "compose") {
            // A formatted message with two attachments: where they are shown.
            Draft d = Composer::NewMessage("Erika Example", "erika@example.com");
            d.to = {"anna@example.com"};
            d.subject = "Quarterly figures";
            d.richBody = PlainBodyToRichDocument("Hi Anna,\n\nthe figures are attached.\n\nErika");
            for (const char* name : {"Q3-figures.pdf", "Notes.txt"}) {
                Attachment a;
                a.filename = name;
                a.mediaType = "application/octet-stream";
                a.data.assign(2048, 'x');
                d.attachments.push_back(std::move(a));
            }
            OpenComposer(d);
        }
    }
    // Demo path: the account signature. =1 opens the signature editor on a
    // designed HTML signature; =2 a new message from the demo account (seeded
    // by ULTRAMAIL_DEMO_MAIL=1) signed with it.
    if (const char* dsig = std::getenv("ULTRAMAIL_DEMO_SIGNATURE"); dsig && *dsig) {
        Signature sig;
        sig.kind = SignatureKind::Html;
        sig.text = Tr("Erika Example\nSales, ACME Ltd.");
        sig.html = "<p><b><span style=\"color:#1E3A8A\">Erika Example</span></b><br>"
                   "<i>Sales</i>, ACME Ltd.<br>"
                   "<a href=\"https://acme.example\">acme.example</a></p>";
        if (*dsig == '1') {
            SignatureDialog::Show(window_.get(), "erika@example.com", sig,
                                  [](const Signature&) {});
        } else {
            SaveSignature("erika", sig);
            OpenComposer(WithSignature(Composer::NewMessage("Erika Example", "erika@example.com"),
                                       DraftPurpose::NewMessage));
        }
    }

}

std::shared_ptr<UltraCanvasContainer> UltraMailApp::BuildAccountView(float width, float height) {
    std::optional<Trace::Stage> step;
    step.emplace("Toolbar", 0);
    accountView_ = CreateContainer("accountView", 0, 0, width, height);
    accountView_->SetPadding(Theme::kPagePadding);
    accountView_->layout.SetFlexColumn()
                        .SetFlexGap(Theme::kGap)
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // ----- Toolbar: one compact row of actions, the primary one first -----
    auto toolbar = CreateContainer("umToolbar", 0, 0, 0, Theme::kToolbarHeight);
    toolbar->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto makeAction = [&](const std::string& id, const std::string& text, float width,
                          const std::string& icon, bool primary,
                          std::function<void()> onClick) {
        auto button = CreateButton(id, 0, 0, width, Theme::kControlHeight, text);
        Theme::FitToLabel(button, width);
        if (primary) Theme::StylePrimary(button); else Theme::StyleSecondary(button);
        if (!icon.empty()) {
            button->SetIcon(IconPath(icon));
            button->SetIconPosition(ButtonIconPosition::Left);
            button->SetIconSize(kActionIcon, kActionIcon);
            button->SetIconSpacing(6);
            button->SetUseIconAsMask(true);
        }
        button->onClick = std::move(onClick);
        toolbar->AddChild(button);
        return button;
    };
    makeAction("umNewEmail", Tr("New email"), 96, "envelope.svg", true, [this]() {
        std::string name, addr;
        for (const auto& a : accounts_)
            if (a.accountId == selectedAccount_) { name = a.displayName; addr = a.email; }
        if (addr.empty() && !accounts_.empty()) {
            name = accounts_.front().displayName; addr = accounts_.front().email;
        }
        OpenComposer(WithSignature(Composer::NewMessage(name, addr), DraftPurpose::NewMessage));
    });
    // Update: download new mail for the account on screen now, rather than
    // waiting for the background check.
    reloadButton_ = makeAction("umReload", Tr("Update"), 80, "mail-download.svg", false,
                               [this]() { HandleReload(); });
    reloadButton_->SetTooltip(Tr("Download new mail for this account now"));
    makeAction("umContacts", Tr("Contacts"), 76, "", false, [this]() { OpenContacts(); });
    // Shown while messages wait to be sent (RefreshOutbox keeps the count).
    outboxButton_ = makeAction("umOutbox", Tr("Outbox"), 76, "", false, [this]() { OpenOutbox(); });
    outboxButton_->SetTooltip(Tr("Messages waiting to be sent"));
    outboxButton_->SetVisible(false);
    // Import: .eml / .emlx / Outlook .msg files into the folder on show.
    makeAction("umImport", Tr("Import"), 70, "", false, [this]() { ImportMessages(); })
        ->SetTooltip(Tr("Add messages saved as .eml, .emlx or Outlook .msg files to the folder on show"));
    toolbar->AddStretchSpacer(1);
    makeAction("umSettings", Tr("Account Settings"), 0, "", false, [this]() {
        if (!selectedAccount_.empty()) HandleAccountSettings(selectedAccount_);
    });
    makeAction("umAddAccount", Tr("Add account"), 0, "", false,
               [this]() { HandleAddAccount(); });
    // The gear at the far right opens the settings window (UltraFiler's gear).
    toolbar->AddChild(SettingsDialog::MakeGearButton("umAppSettings", Theme::kControlHeight,
                                                     [this]() { OpenSettings(); }));
    // "Delete account" moved to the account settings dialog's bottom row
    // (ServerSettingsDialog, red button) — see HandleAccountSettings.
    accountView_->AddChild(toolbar);
    // Freeze the chrome rows: grow 0, shrink 0. Without shrink 0 (the flex
    // default is 1) a tall inbox list pushes the column past the window and the
    // engine crushes the toolbar and account bar toward zero height.
    toolbar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                       .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // ----- Account bar: one summary card, or a tile per account -----
    step.emplace("Account bar", 0);
    auto bar = accountBar_.Build();
    // A click on an account's card: all of its mail - the filter goes.
    accountBar_.onSelectAccount = [this](const std::string& accountId) {
        SwitchToAccount(accountId, MessageFilter{});
    };
    // A click on one of its counters: its inbox, only what the counter counts.
    accountBar_.onFilterAccount = [this](const std::string& accountId, MessageFilterKind kind) {
        SwitchToAccount(accountId, MessageFilter{kind, ""});
    };
    accountBar_.onShowAll = [this]() { mailView_.SetFilter(MessageFilter{}); };
    accountBar_.onReorderAccounts = [this](const std::vector<std::string>& order) {
        HandleReorderAccounts(order);
    };
    accountView_->AddChild(bar);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                   .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // These rows are single-row chrome; they must never show a scrollbar (which
    // otherwise paints over them when space is tight). The mail area below keeps
    // its scrollbar — the inbox list must scroll.
    auto noScroll = [](const std::shared_ptr<UltraCanvasContainer>& c) {
        auto s = c->GetContainerStyle();
        s.autoShowScrollbars = false;
        c->SetContainerStyle(s);
    };
    noScroll(toolbar);
    noScroll(bar);

    // ----- Mail area: inbox table | message details -----
    mailView_.SetStore(&store_);
    mailView_.SetDraftStore(&drafts_);
    mailView_.onEditDraft = [this](const MessageEnvelope& e) { EditLocalDraft(e); };
    mailView_.onDeleteDrafts = [this](const std::vector<MessageEnvelope>& mail) { DeleteLocalDrafts(mail); };
    mailView_.SetMailDir(mailDir_);
    mailView_.onOpenAttachment = [this](const Attachment& a) { OpenAttachment(a); };
    mailView_.onCertificateLearnt = [this](const std::string& address, const std::string& pem) {
        LearnCertificate(address, pem);
    };
    mailView_.onSaveAttachment = [this](const Attachment& a) { SaveAttachment(a); };
    // An HTML message is answered and forwarded with its formatting; a
    // plain-text one with "> "-quoted text.
    mailView_.onReply = [this](const SourceMessage& src, const std::string& selfName,
                               const std::string& selfAddr) {
        Draft draft = Composer::Reply(src, selfName, selfAddr, /*replyAll=*/false);
        MakeRichReply(draft, src);
        OpenComposer(WithSignature(std::move(draft), DraftPurpose::ReplyOrForward));
    };
    mailView_.onForward = [this](const SourceMessage& src, const std::string& selfName,
                                 const std::string& selfAddr) {
        Draft draft = Composer::Forward(src, selfName, selfAddr);
        MakeRichForward(draft, src);
        OpenComposer(WithSignature(std::move(draft), DraftPurpose::ReplyOrForward));
    };
    mailView_.onDelete     = [this](const MessageEnvelope& e) { HandleDeleteMessage(e); };
    mailView_.onJunk       = [this](const MessageEnvelope& e) { HandleJunkMessage(e); };
    mailView_.onMarkUnread = [this](const MessageEnvelope& e) { HandleMarkUnread(e); };
    mailView_.onMarkRead   = [this](const MessageEnvelope& e) { HandleMarkRead(e); };
    auto lowerAddr = [](std::string a) {
        for (char& c : a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return a;
    };
    // Settings > Privacy > Images: whether a message's pictures on the web load
    // by themselves. Junk and suspicious mail never ask here (the preview
    // decides that first).
    mailView_.remoteImagesAllowed = [this, lowerAddr](const std::string& addr) {
        switch (prefs_.remoteImages) {
            case RemoteImagePolicy::LoadAlways: return true;
            case RemoteImagePolicy::LoadNever:  return false;
            case RemoteImagePolicy::LoadTrusted: break;
        }
        const std::string a = lowerAddr(addr);
        // "no-reply-<code>@...": allowed once, for every message of the sender
        if (prefs_.remoteImageSenders.count(a) ||
            prefs_.remoteImageSenders.count(SenderLists::Normalize(a)) ||
            prefs_.senderLists.Trusts(a))
            return true;
        if (const auto at = a.rfind('@'); at != std::string::npos &&
            prefs_.IsTrustedDomain(a.substr(at + 1)))
            return true;
        Contact contact;
        bool found = false;
        return contacts_.FindByEmail(a, contact, found) && found;
    };
    // ... and, for any other message, the pictures hosted on a trusted website.
    mailView_.remoteImageHostTrusted = [this](const std::string& url) {
        return prefs_.remoteImages == RemoteImagePolicy::LoadTrusted && prefs_.IsTrustedDomain(url);
    };
    mailView_.onAlwaysAllowRemoteImages = [this, lowerAddr](const std::string& addr) {
        if (prefs_.remoteImageSenders.insert(SenderLists::Normalize(lowerAddr(addr))).second) {
            prefs_.Save(prefsPath_);
            SettingsDialog::SyncWithPreferences();
        }
    };
    mailView_.onAddToContactGroup = [this](const MessageEnvelope& e, const ContactPlace& p) {
        AddSenderToContactGroup(e, p);
    };
    mailView_.contactGroups = [this]() {
        std::vector<GroupCount> groups;
        if (contacts_.IsOpen()) contacts_.ListGroups(groups);
        return groups;
    };
    mailView_.onNotJunk    = [this](const MessageEnvelope& e) { HandleNotJunk(e); };
    mailView_.senderLists  = [this]() { return prefs_.senderLists; };
    mailView_.onSenderListChange = [this](const std::string& entry, bool blockList, bool add) {
        HandleSenderListChange(entry, blockList, add);
    };
    mailView_.onUnsubscribe = [this](const MessageEnvelope& e) { HandleUnsubscribe(e); };
    mailView_.onMoveTo     = [this](const MessageEnvelope& e, const std::string& folder) {
        HandleMoveMessage(e, folder);
    };
    // Several messages selected in the list, acted on together.
    mailView_.onDeleteMany  = [this](const std::vector<MessageEnvelope>& mail) { HandleDeleteMessages(mail); };
    mailView_.onJunkMany    = [this](const std::vector<MessageEnvelope>& mail) { HandleJunkMessages(mail); };
    mailView_.onNotJunkMany = [this](const std::vector<MessageEnvelope>& mail) { HandleNotJunkMessages(mail); };
    mailView_.onMarkMany    = [this](const std::vector<MessageEnvelope>& mail, bool read) {
        HandleMarkMessages(mail, read);
    };
    mailView_.onMoveManyTo  = [this](const std::vector<MessageEnvelope>& mail, const std::string& folder) {
        HandleMoveMessages(mail, folder);
    };
    mailView_.onAddFolder = [this](const std::string& accountId, const std::string& parent) {
        HandleAddFolder(accountId, parent);
    };
    mailView_.onDeleteFolder = [this](const std::string& accountId, const std::string& folder) {
        HandleDeleteFolder(accountId, folder);
    };
    mailView_.onSetNeedsAnswer = [this](const MessageEnvelope& e, bool needs) {
        HandleSetNeedsAnswer(e, needs);
    };
    // The list's right-click menu: add the sender to the address book, or edit
    // the contact that already holds its address. Either way the badges and the
    // "known sender" state follow as soon as it is saved.
    mailView_.onAddContact  = [this](const MessageEnvelope& e) { EditSenderContact(e, /*isNew=*/true); };
    mailView_.onEditContact = [this](const MessageEnvelope& e) { EditSenderContact(e, /*isNew=*/false); };
    mailView_.onViewSource = [this](const std::string& subject, const std::string& raw) {
        OpenSourceViewer(subject, raw);
    };
    mailView_.onLinksShown = [this](const std::vector<MessageLink>& links) { ShowMessageLinks(links); };
    mailView_.onLinkHovered = [this](const std::string& href) { ShowHoveredLink(href); };
    // A mail address clicked in a message (mailto: or written in plain text):
    // a new message to it, with the copies, subject and text the link carries.
    // A blind copy is shown in the composer's Bcc row, never sent unseen.
    mailView_.onComposeTo = [this](const std::string& selfName, const std::string& selfAddr,
                                   const std::string& href) {
        const MailtoTarget target = ParseMailto(href);
        if (target.to.empty() && target.cc.empty() && target.bcc.empty()) return;
        Draft draft = Composer::NewMessage(selfName, selfAddr);
        draft.to  = target.to;
        draft.cc  = target.cc;
        draft.bcc = target.bcc;
        draft.subject = target.subject;
        draft.body    = target.body;
        OpenComposer(WithSignature(std::move(draft), DraftPurpose::NewMessage));
    };
    // The folder tree switched to a folder under a different account: adopt that
    // account (and highlight its tile) without re-showing its inbox, so the
    // tree's chosen folder stays open.
    // However the list's filter changed - a counter, the list's own menu, a
    // switch of folder - the account bar's filter card follows it.
    mailView_.onFilterChanged = [this](const std::string& accountId, const MessageFilter& filter) {
        accountBar_.ShowFilter(accountId, filter);
    };
    mailView_.onSelectAccount = [this](const std::string& accountId) {
        selectedAccount_ = accountId;
        ShowAccountStatus();
        UpdateConnectionIndicator();
        accountBar_.SetSelected(selectedAccount_);   // the counts did not change
    };
    // A folder was opened: its cached mail is already on screen (RebuildList ran
    // before this fires), so refresh it from the server — new mail plus a flag
    // reconcile — but throttled, so switching folders back and forth does not
    // re-hit the server on every click.
    mailView_.onOpenFolder = [this](const std::string& accountId, const std::string& folder) {
        RefreshFolderSoon(accountId, folder);
    };
    // A message shown before its body was downloaded: fetch it now.
    mailView_.onBodyMissing = [this](const MessageEnvelope& e) { FetchMissingBody(e); };
    // The messages around the one being read: downloaded before they are opened.
    mailView_.onPrefetchBodies = [this](std::vector<MessageEnvelope> mail) {
        PrefetchBodies(std::move(mail));
    };
    // The order chosen in the list's column headers is kept for the next run.
    mailView_.onSortChanged = [this](const MessageSort& sort) {
        prefs_.listSort = sort;
        prefs_.Save(prefsPath_);
    };
    mailView_.SetSort(prefs_.listSort);
    mailView_.SetTreeCurrentAccountOnly(prefs_.folderTreeContent ==
                                        FolderTreeContent::CurrentAccount);
    step.emplace("Mail view: folder tree, message list, reading pane", 0);
    auto mail = mailView_.Build();
    accountView_->AddChild(mail);
    mail->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // Apply the remembered reading-pane choice (default on; a rebuild only when off).
    mailView_.SetReadingPane(prefs_.showReadingPane);
    mailView_.SetBodyOptions(prefs_.showHtml, static_cast<float>(prefs_.messageTextSize));
    mailView_.SetAttachmentsRight(prefs_.AttachmentsRight());
    mailView_.SetWarningStrip(prefs_.warningStrip);
    shownWarningStrip_ = prefs_.warningStrip;
    mailView_.SetFolderTreeWidth(prefs_.folderTreeWidthMode == FolderTreeWidthMode::FitToText,
                                 prefs_.folderTreeWidth);

    // ----- Status line: what the app is currently doing -----
    // A turning ring left of the text while anything runs in the background
    // (sync, send, mailbox action); blank when the app is idle.
    step.emplace("Status line", 0);
    const float statusHeight = Theme::kToolbarHeight * 0.75f;
    auto statusRow = CreateContainer("umStatusRow", 0, 0, 0, statusHeight);
    statusRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kGap * 0.5f)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    if (auto style = statusRow->GetContainerStyle(); true) {
        style.autoShowScrollbars = false;
        statusRow->SetContainerStyle(style);
    }
    accountView_->AddChild(statusRow);
    statusRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    busyIndicator_ = CreateBusyIndicator("umBusy", 0, 0, statusHeight * 0.6f);
    Theme::Follow(busyIndicator_, "style", [](UltraCanvasBusyIndicator& b) {
        BusyIndicatorStyle busyStyle = b.GetStyle();
        busyStyle.arcColor = Theme::Accent();
        b.SetStyle(busyStyle);
    });
    busyIndicator_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    statusRow->AddChild(busyIndicator_);

    statusLabel_ = Theme::MakeLine("umStatus", Tr("Ready"), statusHeight,
                                   Theme::SizeSecondary(), Theme::TextSecondary);
    statusRow->AddChild(statusLabel_);
    statusLabel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);

    // The links of the message being read, so the reader can check where they
    // go before clicking: a summary, every link in its tooltip, and the target
    // of the link under the pointer while it is on one.
    linksLabel_ = Theme::MakeLine("umLinks", "", statusHeight,
                                  Theme::SizeSecondary(), Theme::TextSecondary);
    linksLabel_->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
    statusRow->AddChild(linksLabel_);
    ApplyLinkDisplay();

    // The connection pill, right-aligned: the selected account's last contact
    // with its mail server. Hovering it tells the server, when it was last
    // reached and why it was not.
    connectionBadge_ = CreateBadge("umConnection", 0, 0, Tr("Not checked"),
                                   BadgeVariant::Neutral);
    BadgeStyle badgeStyle = connectionBadge_->GetStyle();
    badgeStyle.height   = statusHeight * 0.7f;
    badgeStyle.fontSize = Theme::SizeSmall();
    badgeStyle.paddingH = Theme::kGap;
    connectionBadge_->SetStyle(badgeStyle);
    connectionBadge_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    statusRow->AddChild(connectionBadge_);
    statusRow->SetPadding(0, Theme::kGap, 0, 0);   // the pill clear of the edge
    UpdateBusyIndicator();
    UpdateConnectionIndicator();

    return accountView_;
}

void UltraMailApp::NoteConnection(const std::string& accountId, ConnectionState state,
                                  const std::string& reason) {
    ConnectionInfo& c = connection_[accountId];
    const std::time_t now = std::time(nullptr);
    switch (state) {
        case ConnectionState::Checking:
            c.lastTry = now;
            break;
        case ConnectionState::Connected:
            c.lastOk = now;
            c.failures = 0;
            c.reason.clear();
            switchOn_.Reached(accountId);   // nothing left to check again
            RememberConnected();
            break;
        case ConnectionState::Unreachable:
        case ConnectionState::Failed:
            ++c.failures;
            c.reason = reason;
            break;
        case ConnectionState::Unknown:
            break;
    }
    c.state = state;
    if (accountId == selectedAccount_) UpdateConnectionIndicator();
}

namespace {
// Why a check or a download failed, as a sentence in the reader's language: the
// one for the network's result, or the reason the engine gave.
std::string ReasonOf(const SyncOutcome& outcome) {
    if (outcome.code == UltraNetResultCode::Unknown || outcome.code == UltraNetResultCode::Ok)
        return AsSentence(outcome.message);
    UltraNetResult result;
    result.code = outcome.code;
    result.message = outcome.message;
    return AsSentence(FriendlyMessage(result));
}

// For an alert: that sentence, and under "Connection details" the network's own
// words and the connection chain - what a provider's support asks for.
std::string FailureDetails(const SyncOutcome& outcome) {
    const std::string reason = ReasonOf(outcome);
    std::string technical = outcome.diagnostics;
    if (!outcome.message.empty() && AsSentence(outcome.message) != reason)
        technical = outcome.message + (technical.empty() ? "" : "\n" + technical);
    return WithDiagnostics(reason, technical);
}

std::string ClockTime(std::time_t t) {
    return t == 0 ? Tr("not yet") : UltraCanvas::UltraLocalisation::FormatTime(t);
}
} // namespace

void UltraMailApp::UpdateConnectionIndicator() {
    if (!connectionBadge_) return;
    const Account* account = nullptr;
    for (const auto& a : accounts_) if (a.accountId == selectedAccount_) account = &a;
    if (!account) {
        connectionBadge_->SetVisible(false);
        return;
    }
    connectionBadge_->SetVisible(true);
    auto it = connection_.find(account->accountId);
    const ConnectionInfo info = it != connection_.end() ? it->second : ConnectionInfo{};

    // The pill: one word and a colour.
    std::string label, stateText;
    BadgeVariant variant = BadgeVariant::Neutral;
    switch (info.state) {
        case ConnectionState::Unknown:
            label = Tr("Not checked"); variant = BadgeVariant::Neutral;
            stateText = Tr("Not contacted yet in this session");
            break;
        case ConnectionState::Checking:
            label = Tr("Checking…"); variant = BadgeVariant::Primary;
            stateText = Tr("Contacting the server");
            break;
        case ConnectionState::Connected:
            label = Tr("Connected"); variant = BadgeVariant::Successful;
            stateText = Tr("The server answered and the mailbox was read");
            break;
        case ConnectionState::Unreachable:
            label = Tr("Offline"); variant = BadgeVariant::Warning;
            stateText = Tr("The server could not be reached");
            break;
        case ConnectionState::Failed:
            label = Tr("Failed"); variant = BadgeVariant::Danger;
            stateText = Tr("The server answered but refused the request");
            break;
    }
    connectionBadge_->SetText(label);
    connectionBadge_->SetVariant(variant);

    // The tooltip: where, when, and why not.
    const DiscoveryResult settings = SettingsFor(*account);
    std::string server = settings.found ? AutoDiscovery::IncomingServerUrl(settings.imap) : "";
    if (server.empty()) server = Tr("no server known");
    TooltipContent tip;
    tip.AddTitle(Tr("Mail server connection"))
       .AddRow(Tr("Account"), account->email)
       .AddRow(Tr("Server"), server)
       .AddRow(Tr("State"), stateText)
       .AddRow(Tr("Last contact"), ClockTime(info.lastOk))
       .AddRow(Tr("Last attempt"), ClockTime(info.lastTry));
    // What the server's inbox holds: when the list here shows fewer or older
    // messages than another computer does, this says whether the mail is on
    // this server at all - or whether the other computer reads another one.
    if (info.serverInbox >= 0)
        tip.AddRow(Tr("Inbox on the server"),
                   TrNC("mail", "{n} message", "{n} messages", info.serverInbox));
    if (!info.reason.empty()) tip.AddRow(Tr("Reason"), info.reason);
    if (info.failures > 1) tip.AddRow(Tr("Failed attempts"), std::to_string(info.failures));
    tip.AddSeparator();
    if (switchOn_.Held(account->accountId) &&
        (info.state == ConnectionState::Unreachable || info.state == ConnectionState::Failed)) {
        tip.AddText(Tr("The computer was probably just switched on, and the network may "
                    "not be up yet. UltraMail checks again shortly and alerts only if "
                    "the check still fails."));
        connectionBadge_->SetTooltipContent(tip);
        return;
    }
    switch (info.state) {
        case ConnectionState::Unreachable:
            tip.AddText(offline_.InGrace(account->accountId, NowMonotonicSec())
                        ? Tr("Probably the network is not up yet. UltraMail tries again "
                             "every minute and alerts after ten minutes offline.")
                        : Tr("Check the network connection, or the server name and "
                             "port on the account's settings page."));
            break;
        case ConnectionState::Failed:
            tip.AddText(Tr("Update tries again; the account's settings page lets you "
                        "correct the sign-in."));
            break;
        case ConnectionState::Unknown:
            tip.AddText(Tr("Update contacts the server now."));
            break;
        default:
            tip.AddText(prefs_.checkMailEverySec % 60 == 0
                            ? TrN("Mail is checked every {n} minute; Update checks now.",
                                  "Mail is checked every {n} minutes; Update checks now.",
                                  prefs_.checkMailEverySec / 60)
                            : TrN("Mail is checked every {n} second; Update checks now.",
                                  "Mail is checked every {n} seconds; Update checks now.",
                                  prefs_.checkMailEverySec));
            break;
    }
    connectionBadge_->SetTooltipContent(tip);
}

void UltraMailApp::SetStatus(const std::string& text) {
    if (statusLabel_) statusLabel_->SetText(text.empty() ? Tr("Ready") : text);
    UpdateBusyIndicator();
}

void UltraMailApp::ShowMessageLinks(const std::vector<MessageLink>& links) {
    if (!linksLabel_) return;
    // Sites by registrable domain, most links first.
    std::map<std::string, int> perSite;
    for (const auto& link : links) {
        if (link.host.empty()) continue;
        ++perSite[RegistrableDomain(link.host)];
    }
    std::vector<std::pair<std::string, int>> sites(perSite.begin(), perSite.end());
    std::stable_sort(sites.begin(), sites.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    if (links.empty()) {
        linksSummary_ = Tr("No links");
    } else {
        linksSummary_ = TrN("{n} link", "{n} links", static_cast<int64_t>(links.size())) + " \xE2\x86\x92 ";
        if (sites.empty()) linksSummary_ += Tr("no web site");
        for (std::size_t i = 0; i < sites.size() && i < 3; ++i) {
            if (i) linksSummary_ += ", ";
            linksSummary_ += sites[i].first;
        }
        if (sites.size() > 3) linksSummary_ += " +" + std::to_string(sites.size() - 3);
    }
    linksLabel_->SetText(linksSummary_);
    // Every link: what it shows, and where it really goes.
    std::string list;
    const std::size_t shown = std::min<std::size_t>(links.size(), 40);
    for (std::size_t i = 0; i < shown; ++i) {
        std::string text = links[i].text;
        for (char& c : text) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (text.size() > 50) text = text.substr(0, 47) + "...";
        std::string href = links[i].href;
        if (href.size() > 90) href = href.substr(0, 87) + "...";
        if (!list.empty()) list += "\n";
        list += (text.empty() ? Tr("(no text)") : Quoted(text)) + "  \xE2\x86\x92  " + href;
    }
    if (links.size() > shown)
        list += "\n" + TrN("… and {n} more", "… and {n} more", static_cast<int64_t>(links.size() - shown));
    linksLabel_->SetTooltip(list);
}

void UltraMailApp::ApplyLinkDisplay() {
    const bool tooltip = prefs_.linkDisplay == LinkDisplay::Tooltip;
    mailView_.SetLinkTooltips(tooltip);
    if (!linksLabel_) return;
    linksLabel_->SetText(linksSummary_);
    linksLabel_->SetVisible(!tooltip);
    linksLabel_->RequestRedraw();
}

void UltraMailApp::ShowHoveredLink(const std::string& href) {
    if (!linksLabel_ || prefs_.linkDisplay == LinkDisplay::Tooltip) return;
    linksLabel_->SetText(href.empty() ? linksSummary_ : "\xE2\x86\x92 " + href);
}

void UltraMailApp::UpdateBusyIndicator() {
    if (!busyIndicator_) return;
    const bool history = std::any_of(history_.begin(), history_.end(),
                                     [](const auto& h) { return h.second->left > 0; });
    const bool folders = std::any_of(folderPass_.begin(), folderPass_.end(), [](const auto& p) {
        return p.second.working && !p.second.current.empty();
    });
    busyIndicator_->SetRunning(syncsInFlight_ > 0 || outboxFlushInFlight_ ||
                               mailboxActionsInFlight_ > 0 || history || folders);
}

void UltraMailApp::RefreshAccountCounts() {
    Trace::Stage trace("Re-count the account bar", 50);
    store_.GetAccountStatus(status_);
    accountBar_.Rebuild(accounts_, status_, selectedAccount_);
    PublishUnreadNotice();
}

bool UltraMailApp::ApplyNeedsAnswerRules() {
    NeedsAnswerRules rules;
    rules.maxAgeDays    = prefs_.needsAnswerMaxAgeDays;
    rules.onlyWrittenTo = prefs_.needsAnswerOnlyWrittenTo;
    const NeedsAnswerRules& current = store_.GetNeedsAnswerRules();
    if (current.maxAgeDays == rules.maxAgeDays && current.onlyWrittenTo == rules.onlyWrittenTo)
        return false;
    store_.SetNeedsAnswerRules(rules);
    return true;
}

void UltraMailApp::ShowAccountStatus() {
    // While something is still running its own progress text stays.
    if (syncsInFlight_ > 0 || outboxFlushInFlight_) return;
    auto it = accountError_.find(selectedAccount_);
    if (it != accountError_.end()) { SetStatus(it->second); return; }
    const int left = HistoryLeft(selectedAccount_);
    if (const auto pass = folderPass_.find(selectedAccount_);
        pass != folderPass_.end() && pass->second.working && !pass->second.current.empty()) {
        SetStatus(left > 0 ? TrF("Downloading the folder {0} ({1} to go)", pass->second.label,
                                 std::to_string(left))
                           : TrF("Downloading the folder {0}\xE2\x80\xA6", pass->second.label));
        return;
    }
    SetStatus(left > 0 ? TrF("Downloading older messages ({0} to go)", std::to_string(left))
                       : Tr("Up to date"));
}

void UltraMailApp::ResizeViews(float width, float height) {
    startPage_.Resize(width, height);
    if (accountView_) accountView_->SetElementSize(Size2Df(width, height));
}

void UltraMailApp::HandleReload() {
    FinishStartup();   // pressed before the start had finished: finish it now
    if (accounts_.empty()) return;
    // Say what is missing before asking for a master password that would
    // then unlock nothing useful. The plug-in each account needs (IMAP or
    // JMAP) is checked when it is synced.
    if (!AnyMailboxPlugin()) { ReportMissingMailboxPlugin(MailProtocol::Imap); return; }
    // Reload acts on the account whose tile is selected (the one whose inbox is
    // shown), not every account: it must not fetch — or pop a settings dialog
    // for — an account the user is not looking at. The periodic background sync
    // still covers the rest. Fall back to the first account if nothing is
    // selected (should not happen once accounts exist).
    std::string target = selectedAccount_;
    if (target.empty()) target = accounts_.front().accountId;
    // Reload is a foreground action, so unlike the timer it may ask for the
    // master password; the sync runs once the vault is open (not on Cancel).
    EnsureVaultUnlocked([this, target]() {
        SyncAccount(target);
        // Reload also refreshes the folder in view when it is not the inbox (the
        // account sync covers the inbox); other folders are lazily fetched.
        const std::string folder = mailView_.CurrentFolder();
        if (!folder.empty() && folder != "INBOX" && !mailView_.CurrentFolderIsLocal() &&
            !folderSyncInFlight_.count(target + "\n" + folder))
            SyncFolder(target, folder, FolderFetch::Asked);
        Refresh();
    });
}

std::string UltraMailApp::ResolvePluginDirectory() {
    // ULTRAMAIL_PLUGIN_DIR names another folder. Otherwise UltraNet's own
    // default, which this function used to work out itself: Plugins/UltraNet
    // beside the executable or one or two folders above it, whichever holds a
    // plug-in, and the one beside the executable when none does - a concrete
    // place for the diagnostic to name.
    if (const std::string dir = GetEnvUtf8("ULTRAMAIL_PLUGIN_DIR"); !dir.empty()) return dir;
    return UltraNet_GetPluginDirectory();
}

IMailboxProtocolPlugin* UltraMailApp::ImapPlugin() const {
    auto plugin = UltraNet_GetPlugin("imaps");
    // The registry keeps the plug-in alive; the raw interface pointer stays
    // valid until UltraNet shuts down.
    return plugin ? dynamic_cast<IMailboxProtocolPlugin*>(plugin.get()) : nullptr;
}

IMailboxProtocolPlugin* UltraMailApp::JmapPlugin() const {
    auto plugin = UltraNet_GetPlugin("jmap");
    return plugin ? dynamic_cast<IMailboxProtocolPlugin*>(plugin.get()) : nullptr;
}

IMailboxProtocolPlugin* UltraMailApp::MailboxPluginFor(MailProtocol protocol) const {
    return protocol == MailProtocol::Jmap ? JmapPlugin() : ImapPlugin();
}

bool UltraMailApp::AnyMailboxPlugin() const {
    return ImapPlugin() != nullptr || JmapPlugin() != nullptr;
}

void UltraMailApp::ReportMissingMailboxPlugin(MailProtocol protocol) {
    const bool jmap = protocol == MailProtocol::Jmap;
    const std::string name   = jmap ? "JMAP" : "IMAP";
    const std::string dso    = jmap ? "ultranet_jmap" : "ultranet_imap";
    const std::string option = jmap ? "ULTRACANVAS_PLUGIN_JMAP" : "ULTRACANVAS_PLUGIN_IMAP";
    AlertError(window_ ? window_.get() : nullptr,
               TrF("Mail cannot be fetched: the {0} plug-in was not found.", name),
               TrF("UltraMail looked for {0} in {1}. Build the UltraNet {2} plug-in ({3}) "
                   "and keep it there, or point ULTRAMAIL_PLUGIN_DIR at the folder "
                   "that holds it, then restart UltraMail.", dso, pluginDir_, name, option));
}

Draft UltraMailApp::WithSignature(Draft draft, DraftPurpose purpose) const {
    const std::string from = ToLowerCase(draft.fromAddr);
    for (const Account& account : accounts_) {
        if (ToLowerCase(account.email) != from) continue;
        ApplySignature(draft, account.signature, purpose);
        break;
    }
    return draft;
}

void UltraMailApp::SaveSignature(const std::string& accountId, const Signature& signature) {
    if (UltraDbResult up = store_.SetAccountSignature(accountId, signature); !up) {
        AlertError(window_ ? window_.get() : nullptr,
                   Tr("The signature could not be saved."), DetailLine(up));
        return;
    }
    for (Account& account : accounts_)
        if (account.accountId == accountId) account.signature = signature;
}

ComposeView* UltraMailApp::OpenComposer(const Draft& draft, int64_t replacesOutboxId,
                                        int64_t localDraftId) {
    FinishStartup();   // the cloud accounts and the vault, before the first frame was done
    WindowConfig cfg;
    cfg.title  = draft.subject.empty() ? Tr("New message") : draft.subject;
    // Wide enough for every formatting tool in one row.
    cfg.width  = ComposeView::kPreferredWidth;
    cfg.height = 600;
    cfg.backgroundColor = Theme::CardBackground();
    auto win = CreateWindow(cfg);
    // Over the window it was opened from, on that window's monitor
    if (win) win->CenterOnActiveWindow();
    Theme::SetFill(win, Theme::CardBackground);
    GuardQuitDuringTransfers(win);

    // Its own view: the buttons, the toolbar and Send act on this window's
    // message, whatever other compose windows are open.
    auto view = std::make_shared<ComposeView>();
    // Signing and encrypting: S/MIME once the account has a certificate,
    // OpenPGP wherever GnuPG is. A new message, reply or forward starts as
    // the account's Mail security says, where that method is offered; one
    // that already chose (a reply to encrypted mail, a draft resumed) keeps
    // its own.
    std::vector<std::string> methods;
    const Account* from = nullptr;
    for (const Account& a : accounts_)
        if (ToLowerCase(a.email) == ToLowerCase(draft.fromAddr)) from = &a;
    {
        SmimeIdentity identity;
        if (SmimeAvailable() && from && LoadSmimeIdentity(vault_, from->accountId, identity))
            methods.push_back("S/MIME");
        if (OpenPgpAvailable()) methods.push_back("OpenPGP");
    }
    Draft starting = draft;
    if (from && starting.secureMethod.empty() && replacesOutboxId <= 0 && localDraftId <= 0 && !from->security.method.empty() &&
        std::find(methods.begin(), methods.end(), from->security.method) != methods.end()) {
        starting.secureMethod = from->security.method;
        starting.sign = from->security.sign;
        starting.encrypt = from->security.encrypt;
    }
    view->SetDraft(starting);
    view->SetParentWindow(win.get());
    view->SetCloud(cloud_);
    view->SetAttachmentsRight(prefs_.AttachmentsRight());
    view->SetSecureMethods(std::move(methods));
    // To / Cc / Bcc complete from the address book as it is when the window
    // opens (one read, then matched in memory as the writer types), the
    // addresses written to most - by the mail in the Sent folders, recent
    // mail weighing more than old - first.
    auto book = std::make_shared<std::vector<Contact>>();
    if (contacts_.IsOpen()) contacts_.ListAll(*book);
    auto written = std::make_shared<std::map<std::string, double>>();
    store_.WeighSentRecipients(*written, static_cast<int64_t>(std::time(nullptr)));
    // A blocked sender ("Set as SPAM", "Block this sender") is not offered:
    // the lists as they are at each keystroke.
    view->suggestRecipients = [book, written](const std::string& query,
                                              const std::string& fieldText) {
        const SenderLists lists = GetSenderLists();
        return SuggestRecipients(*book, query, fieldText, 8, written.get(),
                                 [&lists](const std::string& address) {
                                     return !lists.BlockedBy(address).empty();
                                 });
    };
    UltraCanvasWindow* raw = win.get();
    // A suggestion's right-click menu. Each change re-reads the address book
    // into `book`, so the field's next suggestions follow it.
    view->editRecipientContact = [this, raw, book](const std::string& address,
                                                   std::function<void()> done) {
        Contact contact;
        bool found = false;
        if (!contacts_.IsOpen() || !contacts_.FindByEmail(address, contact, found) || !found)
            return;
        contactsView_.SetStore(&contacts_);
        contactsView_.EditContact(contact, /*isNew=*/false, raw,
            [this, book, done](const Contact&) {
                book->clear();
                contacts_.ListAll(*book);
                RefreshContactIndex();
                Refresh();   // badges
                done();
            },
            address);   // the address right-clicked, whichever of the contact's it is
    };
    view->deleteRecipientAddress = [this, raw, book](const std::string& address,
                                                     std::function<void()> done) {
        Contact contact;
        bool found = false;
        if (!contacts_.IsOpen() || !contacts_.FindByEmail(address, contact, found) || !found)
            return;
        // Only this address: a contact with others keeps them, one without is
        // deleted.
        const std::string lower = ToLowerCase(address);
        const bool others = std::any_of(contact.emails.begin(), contact.emails.end(),
            [&lower](const ContactEmail& e) { return ToLowerCase(e.address) != lower; });
        const std::string name = contact.displayName.empty() ? address : contact.displayName;
        const std::string question = others
            ? TrF("Delete {0} from the contact \"{1}\"?", address, name)
            : TrF("Delete \"{0}\" <{1}> from the address book?", name, address);
        UltraCanvasAlert::Confirm(question, Tr("Delete address"),
            [this, raw, book, contact, lower, others, done](bool yes) mutable {
                if (!yes) return;
                UltraDbResult r;
                if (others) {
                    auto& emails = contact.emails;
                    emails.erase(std::remove_if(emails.begin(), emails.end(),
                        [&lower](const ContactEmail& e) { return ToLowerCase(e.address) == lower; }),
                        emails.end());
                    if (std::none_of(emails.begin(), emails.end(),
                                     [](const ContactEmail& e) { return e.primary; }))
                        emails.front().primary = true;
                    r = contacts_.Save(contact);
                } else {
                    r = contacts_.Remove(contact.id);
                }
                if (!r) {
                    AlertError(raw, Tr("The address could not be deleted."), DetailLine(r));
                    return;
                }
                contacts_.Forget({lower});   // incoming mail does not add it back
                book->clear();
                contacts_.ListAll(*book);
                RefreshContactIndex();
                contactsView_.Refresh();   // no-op unless the Contacts window is open
                Refresh();                 // badges
                done();
            },
            raw);
    };
    // Spam: the sender goes on the blocked list, as the sender menu's "Block
    // this sender" does - its mail is judged again, and it is not suggested.
    view->markRecipientSpam = [this](const std::string& address, std::function<void()> done) {
        const std::string entry = SenderLists::Entry(address, /*blockList=*/true);
        if (entry.empty()) return;
        HandleSenderListChange(entry, /*blockList=*/true, /*add=*/true);
        done();
    };
    // Sent, or safely queued in the outbox: the window has done its job. It
    // stays open when the message was not queued (no recipient, no outbox),
    // so nothing typed is lost. The send's own result (sent / waiting in the
    // outbox / failed) is reported over the main window.
    view->onSend   = [this, raw, replacesOutboxId](const Draft& d) {
        if (!HandleSendDraft(d, replacesOutboxId)) return;
        for (auto& s : composers_) {
            if (s.window.get() != raw) continue;
            // The old version is being deleted now: closing must not let it go.
            s.editsOutboxId = 0;
            // On its way: no longer a draft.
            if (s.localDraftId != 0) {
                drafts_.Remove(s.localDraftId);
                s.localDraftId = 0;
                mailView_.LocalDraftsChanged(AccountIdForSender(d.fromAddr));
            }
            s.view->MarkSaved();   // nothing left to ask about
            const auto view = s.view;   // closing takes `s` out of the list
            view->CloseWithoutAsking();
            return;
        }
    };
    // Closed unsent, with something written: kept as a draft, if wanted.
    view->onSaveDraft = [this, raw](const Draft& d) { return KeepDraft(d, raw); };
    if (replacesOutboxId != 0)
        view->SetCloseHint(Tr("Yes keeps it in the Drafts folder and does not send it. No leaves the "
                              "message in the outbox as it was, to be sent."));
    win->onWindowClosing = [mayClose = win->onWindowClosing, weak = std::weak_ptr<ComposeView>(view)]() {
        if (mayClose && !mayClose()) return false;   // a transfer to be asked about first
        const auto composer = weak.lock();
        return !composer || composer->AllowClose();
    };
    view->onCancel = [raw]() { raw->Close(); };
    win->AddChild(view->Build());
    view->Resize(static_cast<float>(cfg.width), static_cast<float>(cfg.height));
    // Raw: the window owns these callbacks, and the view lives as long as the
    // window's entry in composers_.
    ComposeView* rawView = view.get();
    win->onWindowResize = [rawView](int cw, int ch) {
        rawView->Resize(static_cast<float>(cw), static_cast<float>(ch));
    };
    win->onWindowClosed = [this, raw]() { RetireComposer(raw); };
    win->Show();
    composers_.push_back({win, view, replacesOutboxId, localDraftId});
    return rawView;
}

std::string UltraMailApp::AccountIdForSender(const std::string& address) const {
    for (const Account& a : accounts_)
        if (ToLowerCase(a.email) == ToLowerCase(address)) return a.accountId;
    return SlugFromEmail(address);
}

bool UltraMailApp::KeepDraft(const Draft& draft, UltraCanvasWindow* window) {
    for (auto& s : composers_) {
        if (s.window.get() != window) continue;
        SavedDraft saved;
        saved.id = s.localDraftId;
        saved.accountId = AccountIdForSender(draft.fromAddr);
        saved.draft = draft;
        if (!drafts_.IsOpen()) {
            AlertError(window, Tr("The message could not be saved in the Drafts folder."), draftsError_);
            return false;
        }
        if (UltraDbResult r = drafts_.Save(saved); !r) {
            AlertError(window, Tr("The message could not be saved in the Drafts folder."), DetailLine(r));
            return false;
        }
        s.localDraftId = saved.id;
        // Taken from the outbox: it is a draft now, and must not go out.
        if (s.editsOutboxId != 0) {
            DeleteFromOutbox(s.editsOutboxId, /*quiet=*/true);
            s.editsOutboxId = 0;
            RefreshOutbox();
        }
        mailView_.LocalDraftsChanged(saved.accountId);
        return true;
    }
    return false;
}

void UltraMailApp::EditLocalDraft(const MessageEnvelope& env) {
    const int64_t id = LocalDraftId(env.uid);
    for (const auto& s : composers_) {
        if (s.localDraftId != id) continue;
        s.window->RaiseAndFocus();
        return;
    }
    SavedDraft saved;
    bool found = false;
    const UltraDbResult r = drafts_.Load(id, saved, found);
    if (!r) {
        AlertError(window_ ? window_.get() : nullptr, Tr("The draft could not be opened."), DetailLine(r));
        return;
    }
    if (!found) { mailView_.LocalDraftsChanged(env.accountId); return; }
    MakeRichEdit(saved.draft);   // an HTML message opens formatted
    OpenComposer(saved.draft, /*replacesOutboxId=*/0, id);
}

void UltraMailApp::DeleteLocalDrafts(const std::vector<MessageEnvelope>& mail) {
    if (mail.empty()) return;
    UltraCanvasAlert::Confirm(
        TrN("Delete {n} message for good?", "Delete {n} messages for good?",
            static_cast<long long>(mail.size())) + "\n\n" + Tr("This cannot be undone."),
        Tr("Delete"),
        [this, mail](bool yes) {
            if (!yes) return;
            std::set<std::string> accounts;
            for (const MessageEnvelope& m : mail) {
                if (UltraDbResult r = drafts_.Remove(LocalDraftId(m.uid)); !r) {
                    AlertError(window_ ? window_.get() : nullptr, Tr("The draft could not be deleted."),
                               DetailLine(r));
                    break;
                }
                accounts.insert(m.accountId);
            }
            for (const std::string& accountId : accounts) mailView_.LocalDraftsChanged(accountId);
        },
        window_ ? window_.get() : nullptr);
}

void UltraMailApp::RetireComposer(UltraCanvasWindow* window) {
    // Closed without sending the correction: the waiting message it was made
    // from is sent as it is after all.
    for (auto& s : composers_) {
        if (s.window.get() != window || s.editsOutboxId == 0) continue;
        outbox_.SetHeld(s.editsOutboxId, false);
        s.editsOutboxId = 0;
        RefreshOutbox();
    }
    // Deferred: dropping the last reference to a window from inside its own
    // close callback would destroy it while it is still running.
    auto drop = [this, window]() {
        composers_.erase(std::remove_if(composers_.begin(), composers_.end(),
                                        [window](const ComposeSession& s) {
                                            return s.window.get() == window;
                                        }),
                         composers_.end());
    };
    if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(drop);
    else drop();
}

void UltraMailApp::GuardQuitDuringTransfers(const std::shared_ptr<UltraCanvasWindow>& window) {
    if (!window) return;
    std::weak_ptr<UltraCanvasWindow> weak = window;
    window->onWindowClosing = [this, weak]() {
        auto self = weak.lock();
        if (!self || quitConfirmed_ || !cloud_) return true;
        // Asked already, and not answered yet: the question stays the one on
        // screen.
        if (quitQuestionOpen_) return false;
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (app && !app->ClosingEndsApplication(self.get())) return true;
        const std::vector<UltraCloud::CloudService::Transfer> transfers =
                cloud_->TransfersInProgress();
        if (transfers.empty()) return true;
        AskQuitDuringTransfers(self, transfers);
        return false;
    };
}

void UltraMailApp::AskQuitDuringTransfers(
        const std::shared_ptr<UltraCanvasWindow>& window,
        const std::vector<UltraCloud::CloudService::Transfer>& transfers) {
    using Transfer = UltraCloud::CloudService::Transfer;
    std::size_t uploads = 0;
    for (const Transfer& t : transfers) if (t.kind == Transfer::Kind::Upload) ++uploads;
    const std::size_t downloads = transfers.size() - uploads;
    // Whole sentences, so a language words them its own way: the opener used
    // to be translated and the rest ("still running — quit anyway?") not.
    std::string question;
    if (transfers.size() == 1)
        question = uploads ? Tr("An upload is still running — quit anyway?")
                           : Tr("A download is still running — quit anyway?");
    else if (downloads == 0)
        question = TrN("{n} upload is still running — quit anyway?",
                       "{n} uploads are still running — quit anyway?", static_cast<long long>(uploads));
    else if (uploads == 0)
        question = TrN("{n} download is still running — quit anyway?",
                       "{n} downloads are still running — quit anyway?", static_cast<long long>(downloads));
    else
        question = TrN("{n} transfer is still running — quit anyway?",
                       "{n} transfers are still running — quit anyway?",
                       static_cast<long long>(transfers.size()));

    // Which files, and where to or from: the file name and the account's name.
    std::string details;
    for (std::size_t i = 0; i < transfers.size() && i < 4; ++i) {
        const Transfer& t = transfers[i];
        std::string name = PathToUtf8(PathFromUtf8(t.localPath).filename());
        if (name.empty()) name = t.remotePath;
        UltraCloud::Account account;
        const std::string place = cloud_->Accounts().Get(t.accountId, account)
                                          ? account.displayName : t.accountId;
        details += (t.kind == Transfer::Kind::Upload
                            ? TrF("\"{0}\" is still being uploaded to {1}.", name, place)
                            : TrF("\"{0}\" is still being downloaded from {1}.", name, place)) + "\n";
    }
    if (transfers.size() > 4)
        details += TrN("... and {n} more.", "... and {n} more.",
                       static_cast<long long>(transfers.size() - 4)) + "\n";
    details += transfers.size() == 1
                       ? Tr("Quitting stops it, and the file does not arrive.")
                       : Tr("Quitting stops them, and the files do not arrive.");
    // An upload to an FTP or SFTP account leaves what it sent on the server,
    // which UltraCloud removes the next time UltraMail uses that account.
    for (const Transfer& t : transfers) {
        if (t.kind != Transfer::Kind::Upload) continue;
        UltraCloud::Account account;
        if (!cloud_->Accounts().Get(t.accountId, account)) continue;
        std::shared_ptr<UltraCloud::ICloudProvider> provider = cloud_->ProviderFor(account);
        if (!provider || !provider->Capabilities().partialUploadsRemain) continue;
        details += " " + TrF("What was sent is removed from {0} the next time UltraMail uses it.",
                             account.displayName);
        break;
    }

    DialogConfig cfg;
    cfg.title = Tr("Quit UltraMail?");
    cfg.dialogType = DialogType::Warning;
    cfg.message = question;
    cfg.details = details;
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 500;
    cfg.height = 200;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: the window stays, and so does the transfer
    // The safe answer is the one Return and Escape give: UltraMail stays.
    dialog->AddCustomButton(Tr("Keep UltraMail open"), DialogResult::Cancel,
                            DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Quit anyway"), DialogResult::Yes, DialogButtonRole::Destructive);
    std::weak_ptr<UltraCanvasWindow> weak = window;
    dialog->onResult = [this, weak](DialogResult result) {
        quitQuestionOpen_ = false;
        if (result != DialogResult::Yes) return;
        quitConfirmed_ = true;
        // The close the question held back, once the dialog has finished
        // closing - not from inside it.
        auto close = [weak]() { if (auto w = weak.lock()) w->Close(); };
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(close);
        else close();
    };
    quitQuestionOpen_ = true;
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window.get());
}

std::string UltraMailApp::FolderLabel(const std::string& accountId, const std::string& folder) const {
    std::vector<Folder> folders;
    store_.ListFolders(accountId, folders);
    for (const auto& f : folders)
        if (f.name == folder) return FolderDisplayName(folder, FolderDelimiter(f, folders));
    return FolderDisplayName(folder, AccountFolderDelimiter(folders));
}

std::string UltraMailApp::FolderWithRole(const std::string& accountId, FolderRole role) const {
    std::vector<Folder> folders;
    store_.ListFolders(accountId, folders);
    for (const auto& f : folders) if (f.role == role) return f.name;
    return {};
}

void UltraMailApp::RunMailboxAction(
    const std::string& accountId,
    std::function<SyncOutcome(SyncEngine&, const std::string&, const UltraNetMailOptions&)> op,
    const std::string& failure, std::function<void()> onSuccess,
    std::function<void()> onStart, std::function<void()> onFailure) {
    FinishStartup();   // a click before the start had finished
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    // The plug-in for the account's protocol (IMAP or JMAP), before the vault
    // is opened for nothing.
    IMailboxProtocolPlugin* mailbox = nullptr;
    for (const auto& a : accounts_) {
        if (a.accountId != accountId) continue;
        const MailProtocol protocol = SettingsFor(a).imap.protocol;
        mailbox = MailboxPluginFor(protocol);
        if (!mailbox) { ReportMissingMailboxPlugin(protocol); return; }
    }
    if (!mailbox) return;

    // The mailbox action needs the account password / OAuth token, so unlock
    // first (silently with the device key, or a single prompt for an old vault).
    EnsureVaultUnlocked([this, accountId, op, failure, parent, mailbox, onSuccess, onStart,
                         onFailure]() {
        const Account* account = nullptr;
        for (const auto& a : accounts_) if (a.accountId == accountId) account = &a;
        if (!account) return;

        const DiscoveryResult settings = SettingsFor(*account);
        const std::string serverUrl =
            settings.found ? AutoDiscovery::IncomingServerUrl(settings.imap) : "";
        if (serverUrl.empty() || !settings.found) {
            AlertWarning(parent, failure,
                         Tr("No incoming mail server is known for this account."));
            return;
        }
        if (vault_.MethodFor(accountId) == SignInMethod::NoSignIn) {
            AlertWarning(parent, failure,
                         Tr("No password or sign-in is stored for this account in the "
                         "credential vault."));
            return;
        }

        UltraNetMailOptions opts;
        ApplyConnection(settings.imap, opts);
        const std::string email    = account->email;
        const std::string username = settings.imap.username.empty() ? email
                                                                    : settings.imap.username;
        const std::string provider = OAuthProviderFor(settings);
        opts.credentials.username  = username;

        // The server op + local-store update run off the UI thread (a credential
        // refresh can make an HTTPS request); the result is marshalled back.
        ++mailboxActionsInFlight_;
        UpdateBusyIndicator();
        if (onStart) onStart();
        StartWorker([this, accountId, serverUrl, opts, op, failure,
                     username, provider, mailbox, onSuccess, onStart, onFailure]() mutable {
            UltraNetResult cred = ResolveCredentials(accountId, username, provider,
                                                     opts.credentials);
            SyncOutcome outcome;
            // Default Success: only a credential failure carries an auth code the
            // UI thread can turn into a re-sign-in offer; a mailbox-op failure
            // keeps Success here and falls through to the plain error alert.
            UltraNetResultCode credCode = UltraNetResultCode::Ok;
            if (!cred) {
                outcome = SyncOutcome::Fail(cred);
                credCode = cred.code;
            } else {
                SyncEngine engine(workerStore_, *mailbox, mailDir_);
                outcome = op(engine, serverUrl, opts);
            }
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            app->PostToUIThread([this, accountId, provider, outcome, failure, credCode, op,
                                 onSuccess, onStart, onFailure]() {
                --mailboxActionsInFlight_;
                UpdateBusyIndicator();
                if (!outcome) {
                    if (onFailure) onFailure();
                    // A dead OAuth sign-in offers Retry → re-sign-in → re-run the
                    // action. Anything else is the usual dead-end error.
                    if (!MaybeOfferReauth(accountId, credCode, provider,
                            [this, accountId, op, failure, onSuccess, onStart, onFailure]() {
                                RunMailboxAction(accountId, op, failure, onSuccess,
                                                 onStart, onFailure);
                            }))
                        AlertError(window_ ? window_.get() : nullptr,
                                   failure,
                                   FailureDetails(outcome));
                    return;
                }
                Refresh();
                if (onSuccess) onSuccess();
            });
        });
    });
}

bool UltraMailApp::RunMailboxActionQuiet(
    const std::string& accountId,
    std::function<SyncOutcome(SyncEngine&, const std::string&, const UltraNetMailOptions&)> op,
    std::function<void(const SyncOutcome&)> onDone) {
    const Account* account = nullptr;
    for (const auto& a : accounts_) if (a.accountId == accountId) account = &a;
    if (!account) return false;

    const DiscoveryResult settings = SettingsFor(*account);
    const std::string serverUrl =
        settings.found ? AutoDiscovery::IncomingServerUrl(settings.imap) : "";
    if (serverUrl.empty() || !settings.found) return false;
    IMailboxProtocolPlugin* mailbox = MailboxPluginFor(settings.imap.protocol);
    if (!mailbox) return false;              // quiet: no plug-in, nothing to push
    if (vault_.MethodFor(accountId) == SignInMethod::NoSignIn) return false;

    UltraNetMailOptions opts;
    ApplyConnection(settings.imap, opts);
    const std::string email    = account->email;
    const std::string username = settings.imap.username.empty() ? email
                                                                : settings.imap.username;
    const std::string provider = OAuthProviderFor(settings);
    opts.credentials.username  = username;

    // Best-effort, off the UI thread: no alert, no Refresh() — the local store
    // and the list row already reflect the change, and the next folder
    // reconcile fixes any drift if this push fails. Only `onDone`, when given,
    // hears the outcome (on the UI thread).
    StartWorker([this, accountId, serverUrl, opts, op, username, provider, mailbox,
                 onDone]() mutable {
        UltraNetResult cred = ResolveCredentials(accountId, username, provider,
                                                 opts.credentials);
        SyncOutcome outcome = SyncOutcome::Fail(cred);
        if (cred) {
            SyncEngine engine(workerStore_, *mailbox, mailDir_);
            outcome = op(engine, serverUrl, opts);
        }
        if (!onDone) return;
        if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([onDone, outcome]() { onDone(outcome); });
    });
    return true;
}

void UltraMailApp::FetchMissingBody(const MessageEnvelope& env) {
    // The message shown at start, before the plug-ins and the vault are up:
    // FinishStartup fetches it.
    if (!startupFinished_) { pendingBodyFetch_ = env; return; }
    if (!AnyMailboxPlugin() || !vault_.IsUnlocked()) return;   // passive: never prompts
    const std::string key = MessageKey(env);
    const std::string note = Tr("(downloading the message\xE2\x80\xA6)");
    if (!bodyFetchInFlight_.insert(key).second) {
        mailView_.ShowBodyNote(env, note);   // on its way already (prefetched)
        return;
    }
    const bool started = RunMailboxActionQuiet(env.accountId,
        [env](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            if (engine.FetchBody(env.accountId, env.folder, env.uid, url, opts).empty())
                return SyncOutcome::Fail(Tr("the server did not send it"));
            return SyncOutcome{};
        },
        [this, env, key](const SyncOutcome& outcome) {
            bodyFetchInFlight_.erase(key);
            if (outcome) {
                CollectServiceOf(env);        // its sender's domain may be proven now
                mailView_.BodyArrived(env);   // shown, if it is still the one being read
                return;
            }
            mailView_.ShowBodyNote(env, TrF("(the message could not be downloaded: {0}. Update tries again.)",
                                                 WithoutFullStop(ReasonOf(outcome))));
        });
    if (started) mailView_.ShowBodyNote(env, note);
    else bodyFetchInFlight_.erase(key);
}

void UltraMailApp::PrefetchBodies(std::vector<MessageEnvelope> messages) {
    if (!startupFinished_ || !AnyMailboxPlugin() || !vault_.IsUnlocked()) return;   // never prompts
    prefetch_.Want(std::move(messages), NowMonotonicSec());
    PrefetchNext();
}

void UltraMailApp::PrefetchNext() {
    MessageEnvelope env;
    while (prefetch_.Begin(env)) {
        const std::string key = MessageKey(env);
        if (!bodyFetchInFlight_.insert(key).second) {
            prefetch_.End(true, NowMonotonicSec());   // opened meanwhile: it is on its way
            continue;
        }
        const std::string path = CachedBodyPath(mailDir_, env.accountId, env.folder, env.uid);
        const bool started = RunMailboxActionQuiet(env.accountId,
            [env, path](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
                // The sync got to it first.
                if (BodyStamp stamp; StampOf(path, stamp)) return SyncOutcome{};
                if (engine.FetchBody(env.accountId, env.folder, env.uid, url, opts).empty())
                    return SyncOutcome::Fail(Tr("the server did not send it"));
                return SyncOutcome{};
            },
            [this, env, key](const SyncOutcome& outcome) {
                bodyFetchInFlight_.erase(key);
                if (outcome) {
                    CollectServiceOf(env);        // as for one opened by the reader
                    mailView_.BodyArrived(env);   // shown, if it was opened meanwhile
                } else {
                    mailView_.ShowBodyNote(env, TrF("(the message could not be downloaded: {0}. Update tries again.)",
                                                 WithoutFullStop(ReasonOf(outcome))));
                }
                prefetch_.End(static_cast<bool>(outcome), NowMonotonicSec());
                PrefetchNext();
            });
        if (started) return;
        bodyFetchInFlight_.erase(key);
        prefetch_.End(false, NowMonotonicSec());
    }
}

void UltraMailApp::RefreshFolderSoon(const std::string& accountId, const std::string& folder) {
    // Can't fetch right now (no plug-in / vault locked): leave it unstamped so
    // opening it again retries once the prerequisites are met.
    if (!AnyMailboxPlugin() || !vault_.IsUnlocked()) return;
    const std::string key = accountId + "\n" + folder;
    if (folderSyncInFlight_.count(key)) return;   // already fetching this folder
    // The account's check fetches the inbox. A second fetch beside it - the
    // tile of an account just added clicked, while its mail was coming in -
    // read the same mailbox from the start again and downloaded it twice.
    if (folder == "INBOX" && accountSyncsInFlight_.count(accountId)) return;
    const int64_t now = NowMonotonicSec();
    auto last = folderSyncedAt_.find(key);
    if (last != folderSyncedAt_.end() && now - last->second < kFolderResyncSec)
        return;                                   // opened again too soon; throttle
    // Not started (no sign-in stored yet): nothing is in flight, and the next
    // visit tries again.
    if (!SyncFolder(accountId, folder, FolderFetch::Opened)) return;
    folderSyncInFlight_.insert(key);
    folderSyncedAt_[key] = now;
}

void UltraMailApp::ContinueHistory(const std::string& accountId, const std::string& folder,
                                   int bodiesLeft) {
    const std::string key = accountId + "\n" + folder;
    if (bodiesLeft > 0) historyComplete_.erase(key);
    if (historyComplete_.count(key)) return;
    if (auto running = history_.find(key); running != history_.end()) {
        // Its list of what is missing was made when it started.
        if (bodiesLeft > 0) running->second->again = true;
        return;
    }
    auto run = std::make_shared<HistoryDownload>();
    run->left = bodiesLeft;
    // On the worker: a portion is here.
    auto onPortion = [this, run, accountId, folder](const std::vector<int64_t>& uids, int left) {
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, run, accountId, folder, uids, left]() {
            if (run->stop) return;
            run->left = left;
            if (FolderPass* pass = PassAt(accountId, folder)) pass->working = true;
            mailView_.BodiesArrived(accountId, folder, uids);
            UpdateBusyIndicator();
            if (accountId == selectedAccount_) ShowAccountStatus();
        });
    };
    const bool started = RunMailboxActionQuiet(accountId,
        [accountId, folder, run, onPortion](SyncEngine& engine, const std::string& url,
                                            const UltraNetMailOptions& opts) {
            Trace::Stage trace("Download of the older mail in " + folder + " of " + accountId, 50);
            const SyncOutcome outcome = engine.DownloadHistory(
                accountId, folder, url, opts, onPortion, [run]() { return run->stop.load(); });
            Trace::Line((outcome ? std::string() : "FAILED: " + outcome.message + "; so far: ") +
                        std::to_string(outcome.stats.bodies) + " message(s) downloaded");
            return outcome;
        },
        [this, accountId, folder, key, run](const SyncOutcome& outcome) {
            const auto it = history_.find(key);
            if (it == history_.end() || it->second != run) return;   // stopped
            const bool again = run->again;
            history_.erase(it);
            if (outcome && !again) historyComplete_.insert(key);
            UpdateBusyIndicator();
            if (outcome.stats.bodies > 0) {
                // The senders whose domain these messages prove, and what the
                // verdicts decide elsewhere - as at the end of a check.
                if (folder == "INBOX") CollectContacts(accountId, folder);
                Refresh();
            }
            if (accountId == selectedAccount_) ShowAccountStatus();
            if (outcome && again) ContinueHistory(accountId, folder, 0);
            if (!history_.count(key)) FolderEnded(accountId, folder, outcome);
        });
    if (!started) return;
    history_[key] = run;
    UpdateBusyIndicator();
}

void UltraMailApp::StopDownloads() {
    for (auto& [key, run] : history_) run->stop = true;
    history_.clear();
    folderPass_.clear();
}

void UltraMailApp::StopHistory(const std::string& accountId) {
    const std::string prefix = accountId + "\n";
    for (auto it = history_.begin(); it != history_.end();) {
        if (it->first.rfind(prefix, 0) != 0) { ++it; continue; }
        it->second->stop = true;
        it = history_.erase(it);
    }
    for (auto it = historyComplete_.begin(); it != historyComplete_.end();)
        it = it->rfind(prefix, 0) == 0 ? historyComplete_.erase(it) : std::next(it);
    folderPass_.erase(accountId);
    UpdateBusyIndicator();
}

void UltraMailApp::AskFolderDownload(const std::string& accountId) {
    const auto account = std::find_if(accounts_.begin(), accounts_.end(),
                                      [&](const Account& a) { return a.accountId == accountId; });
    if (account == accounts_.end() || account->folderDownload != FolderDownload::Ask) return;
    std::vector<Folder> folders;
    store_.ListFolders(accountId, folders);
    if (FoldersToDownload(folders).empty()) {   // an inbox and nothing else
        SetFolderDownload(accountId, FolderDownload::InboxOnly);
        return;
    }
    if (!folderQuestionOpen_.insert(accountId).second) return;

    DialogConfig cfg;
    cfg.title = Tr("Download all folders?");
    cfg.dialogType = DialogType::Question;
    cfg.message = TrF("The inbox of {0} is being downloaded. Should the messages in its other folders "
                      "be downloaded in the background too?", account->email);
    cfg.details = Tr("They then open at once and can be read offline, but take up space on this computer. "
                     "Otherwise a folder's messages are fetched when you open it. You can change this "
                     "later in Account Settings.");
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 520;
    cfg.height = 220;
    cfg.modal = false;   // the account can be used while the question stands
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) { folderQuestionOpen_.erase(accountId); return; }
    // It appears by itself, maybe under somebody's typing: Return and Escape
    // give the answer that downloads nothing.
    dialog->AddCustomButton(Tr("Only the inbox"), DialogResult::Cancel, DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Download all folders"), DialogResult::Yes);
    dialog->onResult = [this, accountId](DialogResult result) {
        folderQuestionOpen_.erase(accountId);
        const bool all = result == DialogResult::Yes;
        // Closed along with UltraMail is no answer: asked again next time.
        const auto* app = UltraCanvasApplicationBase::GetCurrent();
        const WindowState state = window_ ? window_->GetState() : WindowState::Closed;
        if (!all && (!app || !app->IsRunning() || state == WindowState::Closing || state == WindowState::Closed))
            return;
        SetFolderDownload(accountId, all ? FolderDownload::AllFolders : FolderDownload::InboxOnly);
        if (all) ContinueFolders(accountId);
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
}

void UltraMailApp::SetFolderDownload(const std::string& accountId, FolderDownload choice) {
    if (UltraDbResult up = store_.SetAccountFolderDownload(accountId, choice); !up) {
        AlertError(window_ ? window_.get() : nullptr,
                   Tr("The account settings could not be saved."), DetailLine(up));
        return;
    }
    for (Account& account : accounts_)
        if (account.accountId == accountId) account.folderDownload = choice;
    if (choice == FolderDownload::AllFolders) return;
    const auto pass = folderPass_.find(accountId);
    if (pass == folderPass_.end()) return;
    if (const auto run = history_.find(accountId + "\n" + pass->second.current); run != history_.end()) {
        run->second->stop = true;
        history_.erase(run);
    }
    folderPass_.erase(pass);
    UpdateBusyIndicator();
    if (accountId == selectedAccount_) ShowAccountStatus();
}

UltraMailApp::FolderPass* UltraMailApp::PassAt(const std::string& accountId, const std::string& folder) {
    const auto pass = folderPass_.find(accountId);
    return pass != folderPass_.end() && pass->second.current == folder ? &pass->second : nullptr;
}

void UltraMailApp::ContinueFolders(const std::string& accountId) {
    const auto account = std::find_if(accounts_.begin(), accounts_.end(),
                                      [&](const Account& a) { return a.accountId == accountId; });
    if (account == accounts_.end() || account->folderDownload != FolderDownload::AllFolders) return;
    // The inbox first: its check, and its older mail. Both come back here.
    if (accountSyncsInFlight_.count(accountId) || history_.count(accountId + "\nINBOX")) return;
    FolderPass& pass = folderPass_[accountId];
    if (!pass.current.empty()) return;
    std::vector<Folder> folders;
    store_.ListFolders(accountId, folders);
    for (const std::string& folder : FoldersToDownload(folders)) {
        const std::string key = accountId + "\n" + folder;
        // Through already, or opened by the reader and on its way.
        if (historyComplete_.count(key) || pass.failed.count(folder) ||
            folderSyncInFlight_.count(key) || history_.count(key))
            continue;
        if (!SyncFolder(accountId, folder, FolderFetch::Background)) break;   // no sign-in stored
        folderSyncInFlight_.insert(key);
        folderSyncedAt_[key] = NowMonotonicSec();
        pass.current = folder;
        pass.label = FolderLabel(accountId, folder);
        break;
    }
    if (pass.current.empty()) pass.working = false;
    UpdateBusyIndicator();
    if (accountId == selectedAccount_) ShowAccountStatus();
}

void UltraMailApp::FolderListed(const std::string& accountId, const std::string& folder,
                                const SyncOutcome& outcome) {
    FolderPass* pass = PassAt(accountId, folder);
    if (!pass) return;   // stopped meanwhile
    if (!outcome || outcome.stats.folderGone) { FolderEnded(accountId, folder, outcome); return; }
    const SyncStats& s = outcome.stats;
    if (s.messages > 0 || s.bodies > 0 || s.bodiesLeft > 0) pass->working = true;
    // The tree's counts, and the list if the folder was opened meanwhile.
    if (s.messages > 0 || s.bodies > 0 || s.repaired > 0 || s.reconciled > 0 || s.expunged > 0) Refresh();
    ContinueHistory(accountId, folder, s.bodiesLeft);
    if (!history_.count(accountId + "\n" + folder)) FolderEnded(accountId, folder, outcome);
    else if (accountId == selectedAccount_) ShowAccountStatus();
}

void UltraMailApp::FolderEnded(const std::string& accountId, const std::string& folder,
                               const SyncOutcome& outcome) {
    const bool here = historyComplete_.count(accountId + "\n" + folder) > 0;
    if (FolderPass* pass = PassAt(accountId, folder)) {
        pass->current.clear();
        if (!here) pass->failed.insert(folder);
        if (!outcome)
            Trace::Line("Download of the folder " + folder + " of " + accountId + " failed: " + outcome.message);
        UpdateBusyIndicator();
        if (accountId == selectedAccount_) ShowAccountStatus();
    }
    // Without the server the others would fail as well: after the next check.
    if (!outcome && outcome.NetworkUnreachable()) return;
    ContinueFolders(accountId);
}

int UltraMailApp::HistoryLeft(const std::string& accountId) const {
    const std::string prefix = accountId + "\n";
    int left = 0;
    for (const auto& [key, run] : history_)
        if (key.rfind(prefix, 0) == 0) left += run->left;
    return left;
}

void UltraMailApp::SwitchToAccount(std::string accountId, std::optional<MessageFilter> filter) {
    // The timing trace: every step below, then the frames that put it on
    // screen and the inbox update, each timed from this click.
    Trace::Stage trace("Switch to account " + accountId);
    TraceNextFrames("the click on account " + accountId, Trace::NowSeconds());
    std::optional<Trace::Stage> step;
    const std::string selectedAccountBefore = selectedAccount_;
    selectedAccount_ = accountId;
    // Its last failure, if any - replaced by "Opening …" while its inbox is
    // fetched below.
    step.emplace("Status line", 0);
    ShowAccountStatus();
    step.emplace("Connection indicator", 0);
    UpdateConnectionIndicator();
    // The tile's highlight, in place (the counts as they are: nothing changed
    // them). Not a rebuild: this runs inside the click of the tile.
    step.emplace("Account bar highlight", 0);
    accountBar_.SetSelected(selectedAccount_);
    // The stored mail now; the reading pane fills in after the list is painted.
    step.emplace("Show its stored mail (MailView::ShowAccount)");
    if (!filter) {
        mailView_.ShowAccount(accountId);
    } else if (filter->Active() || accountId != selectedAccountBefore) {
        // A counter: the inbox under its filter. Another account's card: its
        // inbox, all of it.
        mailView_.ShowInbox(accountId, *filter);
    } else {
        // The card of the account on screen: the folder open stays, its
        // filter goes (a no-op without one).
        if (mailView_.Filter().Active()) mailView_.SetFilter(MessageFilter{});
        else mailView_.ShowAccount(accountId);
    }
    // The update from the server runs in the background; when it brings
    // something, the list takes it in place (Refresh -> the list's diff).
    step.emplace("Start the inbox update from the server", 0);
    RefreshFolderSoon(accountId, "INBOX");
}

void UltraMailApp::TraceNextFrames(const std::string& after, double sinceSeconds) {
    traceAfter_ = after;
    traceSince_ = sinceSeconds;
    traceFramesLeft_ = 4;
}

void UltraMailApp::TraceFrame(const WindowFrameTiming& timing) {
    ++traceFrameCount_;
    const double total = timing.layoutMs + timing.paintMs + timing.compositeMs;
    const bool slow = total >= 100;
    if (traceFramesLeft_ <= 0 && !slow) return;
    std::string line = std::string(slow ? "Slow frame " : "Frame ") + std::to_string(traceFrameCount_) +
        " of the main window: " + Trace::FormatMs(total) +
        " (layout " + (timing.laidOut ? Trace::FormatMs(timing.layoutMs) : std::string("none")) +
        ", painting " + Trace::FormatMs(timing.paintMs) + " in " +
        std::to_string(timing.dirtyRects) + " area(s), compositing " +
        Trace::FormatMs(timing.compositeMs) + ")";
    if (traceFramesLeft_ > 0) {
        --traceFramesLeft_;
        line += " - on screen " + Trace::FormatMs((Trace::NowSeconds() - traceSince_) * 1000.0) +
                " after " + traceAfter_;
    }
    Trace::Line(line);
}

void UltraMailApp::HandleMarkUnread(const MessageEnvelope& env) {
    RunMailboxAction(env.accountId,
        [env](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            return engine.SetFlag(env.accountId, env.folder, env.uid, Flag_Seen, false, url, opts);
        },
        Tr("The message could not be marked as unread."));
}

void UltraMailApp::HandleMarkRead(const MessageEnvelope& env) {
    if (env.flags & Flag_Seen) return;                  // already read
    // Optimistic: reflect it locally now so the row updates instantly and a
    // rebuild keeps it read even if the server push below is slow or offline.
    store_.SetFlags(env.accountId, env.folder, env.uid, Flag_Seen, true);
    mailView_.MarkRead(env.accountId, env.folder, env.uid);
    RefreshAccountCounts();   // the account's unread number goes down with it
    // Only reach for the server when the vault is already open — a passive click
    // must never pop the master-password dialog.
    if (!AnyMailboxPlugin() || !vault_.IsUnlocked()) return;
    RunMailboxActionQuiet(env.accountId,
        [env](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            return engine.SetFlag(env.accountId, env.folder, env.uid, Flag_Seen, true, url, opts);
        });
}

void UltraMailApp::HandleDeleteMessage(const MessageEnvelope& env) {
    const std::string trash = FolderWithRole(env.accountId, FolderRole::Trash);
    RunMailboxAction(env.accountId,
        [this, env, trash](SyncEngine& engine, const std::string& url,
                           const UltraNetMailOptions& opts) -> SyncOutcome {
            if (!trash.empty() && trash != env.folder)
                return engine.MoveMessage(env.accountId, env.folder, env.uid, trash, url, opts);
            // No Trash mailbox (or already in it): flag \Deleted on the server and
            // drop the local row and its cached body so it leaves the list.
            SyncOutcome o = engine.SetFlag(env.accountId, env.folder, env.uid,
                                           Flag_Deleted, true, url, opts);
            if (o) engine.ForgetMessage(env.accountId, env.folder, env.uid);
            return o;
        },
            Tr("The message could not be deleted."),
            // Red in the list from the key press until the server has answered.
        [this, env]() { mailView_.MessageDeleted(env); },
        [this, env]() { mailView_.MarkDeleting({env}, true); },
        [this, env]() { mailView_.MarkDeleting({env}, false); });
}

void UltraMailApp::HandleJunkMessage(const MessageEnvelope& env) {
    const std::string junk = FolderWithRole(env.accountId, FolderRole::Junk);
    if (junk.empty()) {
        AlertWarning(window_ ? window_.get() : nullptr,
                     Tr("This account has no Junk (Spam) folder."),
                     Tr("UltraMail could not find a mailbox marked as Junk on this "
                     "account, so the message was not moved."));
        return;
    }
    RunMailboxAction(env.accountId,
        [env, junk](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            return engine.MoveMessage(env.accountId, env.folder, env.uid, junk, url, opts);
        },
        Tr("The message could not be moved to the junk folder."));
}

void UltraMailApp::HandleMoveMessage(const MessageEnvelope& env, const std::string& folder) {
    if (folder.empty() || folder == env.folder) return;
    RunMailboxAction(env.accountId,
        [env, folder](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            return engine.MoveMessage(env.accountId, env.folder, env.uid, folder, url, opts);
        },
        TrF("The message could not be moved to {0}.", FolderLabel(env.accountId, folder)));
}

void UltraMailApp::RunMessagesAction(
    const std::vector<MessageEnvelope>& mail,
    std::function<SyncOutcome(SyncEngine&, const MessageEnvelope&, const std::string&,
                              const UltraNetMailOptions&)> each,
    const std::string& failure,
    std::function<void(const MessageEnvelope&)> eachDone,
    std::function<void()> onStart, std::function<void()> onFailure) {
    if (mail.empty()) return;
    RunMailboxAction(mail.front().accountId,
        [mail, each, eachDone](SyncEngine& engine, const std::string& url,
                               const UltraNetMailOptions& opts) -> SyncOutcome {
            // In turn; what was done before a failure stays done, and the
            // refresh that follows shows what is left.
            for (const MessageEnvelope& env : mail) {
                SyncOutcome outcome = each(engine, env, url, opts);
                if (!outcome) return outcome;
                // Each one done is said at once (the list takes its row out).
                if (eachDone)
                    if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent())
                        app->PostToUIThread([eachDone, env]() { eachDone(env); });
            }
            return SyncOutcome{};
        },
        failure, nullptr, onStart, onFailure);
}

void UltraMailApp::HandleDeleteMessages(const std::vector<MessageEnvelope>& mail) {
    if (mail.empty()) return;
    if (mail.size() == 1) { HandleDeleteMessage(mail.front()); return; }
    const std::string trash = FolderWithRole(mail.front().accountId, FolderRole::Trash);
    const bool toTrash = !trash.empty() && trash != mail.front().folder;
    auto run = [this, mail, trash, toTrash]() {
        RunMessagesAction(mail,
            [trash, toTrash](SyncEngine& engine, const MessageEnvelope& env, const std::string& url,
                             const UltraNetMailOptions& opts) -> SyncOutcome {
                if (toTrash)
                    return engine.MoveMessage(env.accountId, env.folder, env.uid, trash, url, opts);
                // No Trash mailbox (or already in it): as HandleDeleteMessage.
                SyncOutcome o = engine.SetFlag(env.accountId, env.folder, env.uid,
                                               Flag_Deleted, true, url, opts);
                if (o) engine.ForgetMessage(env.accountId, env.folder, env.uid);
                return o;
            },
            Tr("The messages could not be deleted."),
            // Red in the list from the start, each row gone as the server
            // confirms it; what the server did not get to looks as before.
            [this](const MessageEnvelope& env) { mailView_.MessageDeleted(env); },
            [this, mail]() { mailView_.MarkDeleting(mail, true); },
            [this, mail]() { mailView_.MarkDeleting(mail, false); });
    };
    // To the trash they can be taken back from; without one they are gone.
    if (toTrash) { run(); return; }
    UltraCanvasAlert::Confirm(
        TrN("Delete {n} message for good?", "Delete {n} messages for good?",
            static_cast<long long>(mail.size())) + "\n\n" + Tr("This cannot be undone."),
        Tr("Delete"),
        [run](bool yes) { if (yes) run(); },
        window_ ? window_.get() : nullptr);
}

void UltraMailApp::HandleJunkMessages(const std::vector<MessageEnvelope>& mail) {
    if (mail.empty()) return;
    if (mail.size() == 1) { HandleJunkMessage(mail.front()); return; }
    const std::string junk = FolderWithRole(mail.front().accountId, FolderRole::Junk);
    if (junk.empty()) {
        AlertWarning(window_ ? window_.get() : nullptr,
                     Tr("This account has no Junk (Spam) folder."),
                     Tr("UltraMail could not find a mailbox marked as Junk on this "
                     "account, so the messages were not moved."));
        return;
    }
    HandleMoveMessages(mail, junk);
}

void UltraMailApp::HandleNotJunkMessages(const std::vector<MessageEnvelope>& mail) {
    if (mail.empty()) return;
    std::string inbox = FolderWithRole(mail.front().accountId, FolderRole::Inbox);
    if (inbox.empty()) inbox = "INBOX";
    HandleMoveMessages(mail, inbox);
}

void UltraMailApp::HandleMoveMessages(const std::vector<MessageEnvelope>& mail,
                                      const std::string& folder) {
    if (mail.empty() || folder.empty() || folder == mail.front().folder) return;
    if (mail.size() == 1) { HandleMoveMessage(mail.front(), folder); return; }
    RunMessagesAction(mail,
        [folder](SyncEngine& engine, const MessageEnvelope& env, const std::string& url,
                 const UltraNetMailOptions& opts) {
            return engine.MoveMessage(env.accountId, env.folder, env.uid, folder, url, opts);
        },
        TrF("The messages could not be moved to {0}.", FolderLabel(mail.front().accountId, folder)));
}

void UltraMailApp::HandleMarkMessages(const std::vector<MessageEnvelope>& mail, bool read) {
    // Only the ones it changes anything for.
    std::vector<MessageEnvelope> change;
    for (const MessageEnvelope& env : mail)
        if (((env.flags & Flag_Seen) != 0) != read) change.push_back(env);
    if (change.empty()) return;
    RunMessagesAction(change,
        [read](SyncEngine& engine, const MessageEnvelope& env, const std::string& url,
               const UltraNetMailOptions& opts) {
            return engine.SetFlag(env.accountId, env.folder, env.uid, Flag_Seen, read, url, opts);
        },
        read ? Tr("The messages could not be marked as read.")
             : Tr("The messages could not be marked as unread."));
}

void UltraMailApp::HandleAddFolder(const std::string& accountId, const std::string& parent,
                                   const std::string& typed) {
    UltraCanvas::UltraCanvasWindowBase* window = window_ ? window_.get() : nullptr;
    const std::string where = parent.empty()
        ? Tr("Name of the new folder:")
        : TrF("Name of the new folder in \"{0}\":", FolderLabel(accountId, parent));
    UltraCanvasDialogManager::ShowInputDialog(where, Tr("Add folder"), typed, InputType::Text,
        [this, accountId, parent, window](DialogResult result, const std::string& text) {
            if (result != DialogResult::OK) return;
            std::vector<Folder> folders;
            store_.ListFolders(accountId, folders);
            std::string error;
            // How the server spells a name (IMAP's own encoding, or as typed)
            // is the protocol's.
            MailProtocol protocol = MailProtocol::Imap;
            for (const Account& a : accounts_)
                if (a.accountId == accountId) protocol = SettingsFor(a).imap.protocol;
            const std::string name = NewFolderName(text, parent, folders, error, protocol);
            if (name.empty()) {
                // The box again, with what was typed, once the reason is read.
                AlertWarning(window, Tr("The folder could not be added."), error,
                             [this, accountId, parent, text]() {
                                 HandleAddFolder(accountId, parent, text);
                             });
                return;
            }
            RunMailboxAction(accountId,
                [accountId, name](SyncEngine& engine, const std::string& url,
                                  const UltraNetMailOptions& opts) {
                    return engine.CreateFolder(accountId, name, url, opts);
                },
                Tr("The folder could not be added."));
        },
        window);
}

void UltraMailApp::HandleDeleteFolder(const std::string& accountId, const std::string& folder) {
    UltraCanvas::UltraCanvasWindowBase* window = window_ ? window_.get() : nullptr;
    std::vector<Folder> folders;
    store_.ListFolders(accountId, folders);
    const Folder* target = nullptr;
    for (const auto& f : folders) if (f.name == folder) target = &f;
    std::string why = Tr("The folder is not in the list.");
    if (!target || !CanDeleteFolder(*target, folders, &why)) {
        AlertWarning(window, Tr("The folder cannot be deleted."), why);
        return;
    }
    const std::string label = FolderDisplayPath(folder, FolderDelimiter(*target, folders));
    UltraCanvasAlert::Confirm(
        TrF("Delete the folder \"{0}\" and all the mail in it from the server?", label) + "\n\n"
        + Tr("This cannot be undone."),
        Tr("Delete folder"),
        [this, accountId, folder](bool yes) {
            if (!yes) return;
            RunMailboxAction(accountId,
                [accountId, folder](SyncEngine& engine, const std::string& url,
                                    const UltraNetMailOptions& opts) {
                    return engine.DeleteFolder(accountId, folder, url, opts);
                },
                Tr("The folder could not be deleted."));
        },
        window);
}

void UltraMailApp::LoadAccounts() {
    store_.ListAccounts(accounts_);
    prefs_.OrderAccounts(accounts_);
    // The keys for signed and encrypted mail follow the accounts: an
    // account's S/MIME identity is found by its address.
    mailView_.SetSecureKeys(MakeSecureKeys());
}

std::string UltraMailApp::SecuritySummary(const std::string& accountId) const {
    for (const Account& a : accounts_)
        if (a.accountId == accountId) {
            SmimeIdentity identity;
            return SecurityDialog::Describe(a.security, LoadSmimeIdentity(vault_, accountId, identity));
        }
    return std::string();
}

void UltraMailApp::SaveSecurity(const std::string& accountId, const AccountSecurity& security) {
    if (UltraDbResult up = store_.SetAccountSecurity(accountId, security); !up) {
        AlertError(window_ ? window_.get() : nullptr,
                   Tr("The mail security settings could not be saved."), DetailLine(up));
        return;
    }
    for (Account& account : accounts_)
        if (account.accountId == accountId) account.security = security;
    // The OpenPGP key an account signs with is in the keys' snapshot.
    mailView_.SetSecureKeys(MakeSecureKeys());
}

void UltraMailApp::ShowSecurityDialog(const std::string& accountId, UltraCanvas::UltraCanvasWindowBase* parent,
                                      const std::string& intro, const std::string& cancelLabel,
                                      std::function<void(const std::string& summary)> done,
                                      std::function<void()> closed) {
    const Account* account = nullptr;
    for (const Account& a : accounts_)
        if (a.accountId == accountId) account = &a;
    if (!account) {
        if (closed) closed();
        return;
    }
    SecurityDialog::Options options;
    options.email = account->email;
    options.current = account->security;
    options.intro = intro;
    options.cancelLabel = cancelLabel;
    options.smimeBuilt = SmimeAvailable();
    if (options.smimeBuilt) {
        options.smimeSummary = SmimeSummary(accountId);
        options.onImportSmime = [this, accountId](UltraCanvas::UltraCanvasWindowBase* page,
                                                  std::function<void(const std::string&)> imported) {
            ImportSmimeCertificate(accountId, page, std::move(imported));
        };
        options.onRemoveSmime = [this, accountId]() {
            RemoveSmimeIdentity(vault_, accountId);
            mailView_.SetSecureKeys(MakeSecureKeys());
            return SmimeSummary(accountId);
        };
    }
    options.openPgpBuilt = OpenPgpAvailable();
    if (options.openPgpBuilt) {
        // How a key reads in the list: its name and address, and the end of
        // its fingerprint in groups of four, as GnuPG shows it.
        for (const OpenPgpKey& key : OpenPgpSecretKeys()) {
            std::string label = key.name.empty() ? TrC("cryptography", "Key") : key.name;
            if (!key.emails.empty()) label += " <" + key.emails.front() + ">";
            const std::string tail = key.fingerprint.size() > 16 ? key.fingerprint.substr(key.fingerprint.size() - 16)
                                                                 : key.fingerprint;
            label += " \xC2\xB7";
            for (size_t i = 0; i < tail.size(); i += 4) label += " " + tail.substr(i, 4);
            options.openPgpKeys.emplace_back(key.fingerprint, label);
        }
    }
    options.onSave = [this, accountId, done](const AccountSecurity& security) {
        SaveSecurity(accountId, security);
        if (done) done(SecuritySummary(accountId));
    };
    options.onClosed = std::move(closed);
    SecurityDialog::Show(parent, std::move(options));
}

std::string UltraMailApp::SmimeSummary(const std::string& accountId) const {
    SmimeIdentity identity;
    CertificateInfo info;
    if (!LoadSmimeIdentity(vault_, accountId, identity) || !ReadCertificate(identity.certificatePem, info))
        return std::string();
    std::string text = info.name.empty() ? Tr("Certificate") : info.name;
    if (!info.issuer.empty()) text += TrF(", from {0}", info.issuer);
    if (info.validUntil > 0) {
        const std::time_t until = static_cast<std::time_t>(info.validUntil);
        std::tm parts{};
#if defined(_WIN32)
        gmtime_s(&parts, &until);
#else
        gmtime_r(&until, &parts);
#endif
        text += TrF(", valid until {0}", UltraCanvas::UltraLocalisation::FormatDate(
                                             parts, UltraCanvas::UltraLocalisation::DateStyle::Medium));
    }
    return text;
}

void UltraMailApp::ImportSmimeCertificate(const std::string& accountId, UltraCanvas::UltraCanvasWindowBase* parent,
                                          std::function<void(const std::string&)> done) {
    std::string email;
    for (const Account& a : accounts_)
        if (a.accountId == accountId) email = ToLowerCase(a.email);
    UltraCanvas::FileDialogOptions options;
    options.title = Tr("Import your S/MIME certificate");
    options.parentWindow = parent;
    options.filters = { UltraCanvas::FileFilter(Tr("Certificate with its key (PKCS #12)"),
                                               std::vector<std::string>{ "p12", "pfx" }) };
    UltraCanvas::UltraCanvasFileLoader::OpenFileDialog(options,
        [this, accountId, email, parent, done](UltraCanvas::DialogResult result, const std::string& path) {
            if (result != UltraCanvas::DialogResult::OK || path.empty()) return;
            auto loaded = UltraCanvas::UltraCanvasFileLoader::LoadFile(path);
            if (!loaded.success) {
                AlertError(parent, Tr("The certificate file could not be read."), loaded.error);
                return;
            }
            auto bytes = std::make_shared<std::vector<uint8_t>>(loaded.bytes.begin(), loaded.bytes.end());
            // Its password, asked for in place again when it is wrong.
            auto ask = std::make_shared<std::function<void(const std::string&)>>();
            *ask = [this, accountId, email, parent, done, bytes, ask](const std::string& errorText) {
                PassphrasePrompt prompt;
                prompt.title       = Tr("Import your S/MIME certificate");
                prompt.heading     = Tr("The certificate file's password");
                prompt.text        = Tr("The password the .p12 file was saved with. The certificate and "
                                        "its key are kept in UltraMail's vault; the file is not needed again.");
                prompt.placeholder = Tr("Password of the file");
                prompt.okLabel     = Tr("Import");
                prompt.okIcon      = "check";
                prompt.errorText   = errorText;
                prompt.onCancel    = [ask]() { *ask = nullptr; };
                PassphraseDialog::Show(parent, std::move(prompt),
                    [this, accountId, email, parent, done, bytes, ask](const std::string& password) {
                        SmimeIdentity identity;
                        std::string error;
                        if (!ImportPkcs12(*bytes, password, identity, error)) {
                            if (error.find("password") != std::string::npos) {
                                (*ask)(Tr("That password does not open the file."));
                                return;
                            }
                            *ask = nullptr;
                            AlertError(parent, Tr("The certificate could not be imported."), error);
                            return;
                        }
                        *ask = nullptr;
                        CertificateInfo info;
                        ReadCertificate(identity.certificatePem, info);
                        if (!email.empty() &&
                            std::find(info.emails.begin(), info.emails.end(), email) == info.emails.end()) {
                            AlertWarning(parent, TrF("This certificate is not for {0}.", email),
                                         TrF("It is for {0}. Mail from {1} cannot be signed with it, and readers "
                                             "would see a signature by someone else. It was not imported.",
                                             info.emails.empty() ? Tr("no address") : info.emails.front(), email));
                            return;
                        }
                        if (!vault_.IsUnlocked() || !StoreSmimeIdentity(vault_, accountId, identity)) {
                            AlertError(parent, Tr("The certificate could not be kept."),
                                       Tr("UltraMail's vault could not be written."));
                            return;
                        }
                        Trace::Line("S/MIME certificate imported for " + accountId);
                        mailView_.SetSecureKeys(MakeSecureKeys());
                        if (done) done(SmimeSummary(accountId));
                    });
            };
            (*ask)("");
        });
}

SecureKeys UltraMailApp::MakeSecureKeys() {
    // A snapshot of the accounts: the hooks run on the reading pane's thread.
    std::vector<std::pair<std::string, std::string>> accounts;
    for (const Account& a : accounts_) {
        std::string email = a.email;
        std::transform(email.begin(), email.end(), email.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        accounts.emplace_back(a.accountId, email);
    }
    SecureKeys keys;
    keys.smimeIdentities = [this, accounts]() {
        std::vector<SmimeIdentity> out;
        for (const auto& [id, email] : accounts) {
            SmimeIdentity identity;
            if (LoadSmimeIdentity(vault_, id, identity)) out.push_back(std::move(identity));
        }
        return out;
    };
    keys.smimeIdentityFor = [this, accounts](const std::string& address, SmimeIdentity& out) {
        for (const auto& [id, email] : accounts)
            if (email == address && LoadSmimeIdentity(vault_, id, out)) return true;
        return false;
    };
    keys.smimeCertificateFor = [this](const std::string& address, std::string& pem) {
        bool found = false;
        return contacts_.IsOpen() && contacts_.FindCertificate(address, pem, found) && found;
    };
    // The OpenPGP key each account chose to sign with (Mail security).
    std::map<std::string, std::string> pgpKeys;
    for (const Account& a : accounts_) {
        if (a.security.openPgpKey.empty()) continue;
        std::string email = a.email;
        std::transform(email.begin(), email.end(), email.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        pgpKeys[email] = a.security.openPgpKey;
    }
    keys.openPgpSigningKeyFor = [pgpKeys](const std::string& address) {
        const auto found = pgpKeys.find(address);
        return found == pgpKeys.end() ? std::string() : found->second;
    };
    return keys;
}

void UltraMailApp::LearnCertificate(const std::string& address, const std::string& certificatePem) {
    CertificateInfo info;
    if (!contacts_.IsOpen() || !ReadCertificate(certificatePem, info)) return;
    if (UltraDbResult saved = contacts_.SaveCertificate(address, certificatePem, info.fingerprint, info.validUntil); !saved)
        Trace::Line("S/MIME certificate of " + address + " not kept: " + DetailLine(saved));
}

void UltraMailApp::HandleReorderAccounts(const std::vector<std::string>& order) {
    if (order.empty() || order == prefs_.accountOrder) return;
    prefs_.accountOrder = order;
    prefs_.Save(prefsPath_);
    prefs_.OrderAccounts(accounts_);
    // The bar has its tiles in this order already (the drag moved them); the
    // tree lists the accounts in it.
    mailView_.SetAccounts(accounts_);
    mailView_.ShowAccount(selectedAccount_);
}

void UltraMailApp::HandleNotJunk(const MessageEnvelope& env) {
    std::string inbox = FolderWithRole(env.accountId, FolderRole::Inbox);
    if (inbox.empty()) inbox = "INBOX";
    RunMailboxAction(env.accountId,
        [env, inbox](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            return engine.MoveMessage(env.accountId, env.folder, env.uid, inbox, url, opts);
        },
        Tr("The message could not be moved to the inbox."));
}

void UltraMailApp::HandleSenderListChange(const std::string& entry, bool blockList, bool add) {
    SenderLists& lists = prefs_.senderLists;
    std::set<std::string>& list  = blockList ? lists.blocked : lists.trusted;
    std::set<std::string>& other = blockList ? lists.trusted : lists.blocked;
    if (add) {
        list.insert(entry);
        // An address is trusted or blocked, not both. (A trusted address under
        // a blocked domain stays trusted: the exception to the block.)
        other.erase(entry);
    } else {
        list.erase(entry);
    }
    prefs_.Save(prefsPath_);
    SettingsDialog::SyncWithPreferences();
    ApplySenderLists();
}

void UltraMailApp::ApplySenderLists() {
    const SenderLists before = GetSenderLists();
    const SenderLists& after = prefs_.senderLists;
    if (before == after) return;
    SetSenderLists(after);
    // The entries on one list and not the other, before or after.
    std::set<std::string> changed;
    auto diff = [&changed](const std::set<std::string>& a, const std::set<std::string>& b) {
        for (const auto& e : a) if (!b.count(e)) changed.insert(e);
    };
    diff(before.trusted, after.trusted);
    diff(after.trusted, before.trusted);
    diff(before.blocked, after.blocked);
    diff(after.blocked, before.blocked);
    // Their mail in the list on screen at once, the rest as the mail check
    // re-scans stale verdicts.
    for (const auto& entry : changed) {
        store_.MarkSenderVerdictsStale(entry);
        mailView_.RescanSender(entry);
    }
    mailView_.RecheckShownMessage();
}

void UltraMailApp::HandleSetNeedsAnswer(const MessageEnvelope& env, bool needsAnswer) {
    // Local only: IMAP has no standard flag for it (see LocalStore::SetNeedsAnswer).
    if (UltraDbResult r = store_.SetNeedsAnswer(env.accountId, env.folder, env.uid, needsAnswer);
        !r) {
        AlertError(window_ ? window_.get() : nullptr,
                   Tr("The message could not be marked."), r.message);
        return;
    }
    Refresh();
}

void UltraMailApp::HandleUnsubscribe(const MessageEnvelope& env) {
    // The List-Unsubscribe header is in the message itself: use the cached
    // body, or download it first.
    const std::string path = CachedBodyPath(mailDir_, env.accountId, env.folder, env.uid);
    std::error_code ec;
    if (std::filesystem::exists(PathFromUtf8(path), ec)) {
        std::string raw;
        if (ReadBodyFile(path, raw)) {
            UnsubscribeWith(env, raw);
            return;
        }
    }
    RunMailboxAction(env.accountId,
        [env](SyncEngine& engine, const std::string& url, const UltraNetMailOptions& opts) {
            if (engine.FetchBody(env.accountId, env.folder, env.uid, url, opts).empty())
                return SyncOutcome::Fail(Tr("the message could not be downloaded"));
            return SyncOutcome{};
        },
        Tr("The message could not be read to unsubscribe."),
        [this, env, path]() {
            CollectServiceOf(env);   // its sender's domain may be proven now
            std::string raw;
            UnsubscribeWith(env, ReadBodyFile(path, raw) ? raw : std::string());
        });
}

void UltraMailApp::UnsubscribeWith(const MessageEnvelope& env, const std::string& raw) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const UnsubscribeInfo info = ReadUnsubscribe(raw);
    const std::string sender = env.fromName.empty() ? env.fromAddr
                                                    : DisplayHeader(env.fromName);
    if (!info.Any()) {
        AlertWarning(parent, Tr("This message offers no way to unsubscribe."),
                     Tr("It has no List-Unsubscribe header, so UltraMail cannot leave the "
                     "list for you. Look for an unsubscribe link in the message, or use "
                     "Mark as spam."));
        return;
    }

    // Unsubscribing tells the sender the address is read. For a list you
    // signed up to that is the point; for spam it invites more.
    const bool inJunk = FolderWithRole(env.accountId, FolderRole::Junk) == env.folder;
    std::string how;
    if (!info.oneClickUrl.empty())
        how = Tr("UltraMail will ask the sender's server to remove you from the list "
                 "(no browser needed).");
    else if (!info.webUrl.empty())
        how = Tr("The unsubscribe page will open in your browser.");
    else
        how = TrF("A message to {0} will be prepared for you to send.", info.mailtoAddress);
    std::string question = TrF("Unsubscribe from mail sent by {0}?", sender) + "\n\n" + how;
    if (inJunk)
        question += "\n\n" + Tr("This message is in your spam folder. Unsubscribing from real "
                                 "spam confirms to the sender that your address is read; leaving it "
                                 "in spam is safer.");

    UltraCanvasAlert::Confirm(question, Tr("Unsubscribe"),
        [this, env, info, sender](bool yes) {
            if (!yes) return;
            if (!info.oneClickUrl.empty()) {
                // RFC 8058 one-click: a POST with this exact body, off the UI thread.
                ++mailboxActionsInFlight_;
                SetStatus(TrF("Unsubscribing from {0}…", sender));
                StartWorker([this, info, sender]() {
                    UltraNetHttpOptions options;
                    options.headers.Set("Content-Type", "application/x-www-form-urlencoded");
                    const std::string form = "List-Unsubscribe=One-Click";
                    UltraNetResponse response;
                    UltraNetResult r = UltraNet_HttpPost(
                        info.oneClickUrl, std::vector<uint8_t>(form.begin(), form.end()),
                        response, options);
                    const bool ok = r && response.statusCode >= 200 && response.statusCode < 300;
                    // The list's own web server answered, or did not: say so
                    // in those words - no mail server was involved.
                    const std::string kListServer = Tr("the sender's unsubscribe server");
                    std::string why;
                    if (!r) {
                        why = FriendlyMessage(r, kListServer);
                        const std::string detail = DetailLine(r, kListServer);
                        if (!detail.empty()) why += " (" + detail + ")";
                    } else {
                        why = TrF("The sender's unsubscribe server answered {0} {1}.",
                                  std::to_string(response.statusCode), response.statusMessage);
                    }
                    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
                    if (!app) return;
                    app->PostToUIThread([this, info, sender, ok, why]() {
                        --mailboxActionsInFlight_;
                        UpdateBusyIndicator();
                        ShowAccountStatus();
                        UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
                        if (ok) {
                            AlertSuccess(parent, TrF("Unsubscribed from {0}.", sender),
                                         Tr("The list may take a few days to stop sending."));
                        } else if (!info.webUrl.empty()) {
                            AlertError(parent, Tr("The one-click unsubscribe did not work."),
                                       why + "\n" + Tr("The unsubscribe page opens in your browser instead."),
                                       [url = info.webUrl]() { UltraCanvas::OpenURL(url); });
                        } else {
                            AlertError(parent, Tr("The one-click unsubscribe did not work."), why);
                        }
                    });
                });
            } else if (!info.webUrl.empty()) {
                UltraCanvas::OpenURL(info.webUrl);
            } else {
                // A message to the list's unsubscribe address, from this account.
                std::string name, addr;
                for (const auto& a : accounts_)
                    if (a.accountId == env.accountId) { name = a.displayName; addr = a.email; }
                Draft d = Composer::NewMessage(name, addr);
                d.to = { info.mailtoAddress };
                d.subject = info.mailtoSubject.empty() ? std::string("unsubscribe")
                                                       : info.mailtoSubject;
                d.body = info.mailtoBody;
                OpenComposer(d);
            }
        },
        parent);
}

void UltraMailApp::OpenSourceViewer(const std::string& subject, const std::string& raw) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    if (raw.empty()) {
        AlertWarning(parent, Tr("There is no source to show."),
                     Tr("This message's body has not been downloaded yet."));
        return;
    }
    WindowConfig cfg;
    cfg.title  = subject.empty() ? Tr("Message source") : TrF("Source: {0}", subject);
    cfg.width  = 720;
    cfg.height = 640;
    cfg.backgroundColor = Theme::CardBackground();
    auto win = CreateWindow(cfg);
    // Over the window it was opened from, on that window's monitor
    if (win) win->CenterOnActiveWindow();
    Theme::SetFill(win, Theme::CardBackground);
    GuardQuitDuringTransfers(win);

    auto root = CreateContainer("mailSourceRoot", 0, 0,
                                static_cast<float>(cfg.width), static_cast<float>(cfg.height));
    root->SetPadding(Theme::kPagePadding);
    root->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto text = std::make_shared<UltraCanvasTextArea>("mailSource", 0, 0, 0, 0);
    text->SetReadOnly(true);
    text->SetEditingMode(TextAreaEditingMode::PlainText);
    text->SetWordWrap(false);
    Theme::StyleTextArea(text, /*bordered=*/true);
    // Coloured as HTML: tags, attributes and values stand out in an HTML
    // mail's source, and the headers above it stay plain text.
    text->SetHighlightSyntax(true);
    text->SetProgrammingLanguage("HTML");
    text->SetText(raw);
    root->AddChild(text);
    text->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    win->AddChild(root);
    UltraCanvasContainer* rootRaw = root.get();
    win->onWindowResize = [rootRaw](int cw, int ch) {
        rootRaw->SetElementSize(Size2Df(static_cast<float>(cw), static_cast<float>(ch)));
    };
    win->Show();
    viewerWindows_.push_back(win);
}

bool UltraMailApp::HandleSendDraft(const Draft& draft, int64_t replacesOutboxId) {
    FinishStartup();   // the plug-ins and the vault the send needs
    auto join = [](const std::vector<std::string>& v) {
        std::string s;
        for (std::size_t i = 0; i < v.size(); ++i) { if (i) s += ", "; s += v[i]; }
        return s;
    };

    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    // ---- Validation before anything is queued -----------------------------
    if (draft.to.empty() && draft.cc.empty() && draft.bcc.empty()) {
        AlertWarning(parent, Tr("This message has no recipient."),
                     Tr("Add at least one address in To, Cc or Bcc before sending."));
        return false;
    }
    if (!outbox_.IsOpen()) {
        AlertError(parent, Tr("The message could not be queued for sending."),
                   outboxError_.empty()
                       ? Tr("UltraMail's outbox database is not available.")
                       : outboxError_);
        return false;
    }

    // Signed or encrypted: whether it can be made, said now - before it is
    // queued - rather than as a failed send later.
    if (IsSecureDraft(draft)) {
        const SecureMethod method = draft.secureMethod == "OpenPGP" ? SecureMethod::OpenPgp : SecureMethod::Smime;
        const SecureKeys keys = MakeSecureKeys();
        if (draft.sign && !CanSignAs(method, draft.fromAddr, keys)) {
            AlertWarning(parent, Tr("This message cannot be signed."),
                         method == SecureMethod::Smime
                             ? TrF("There is no S/MIME certificate for {0}. Import yours in Account Settings, "
                                   "or switch Sign off.", draft.fromAddr)
                             : TrF("There is no OpenPGP secret key for {0} in your GnuPG keyring. Create or "
                                   "import one there, or switch Sign off.", draft.fromAddr));
            return false;
        }
        if (draft.encrypt) {
            SecureSendOptions options;
            options.method = method;
            options.from = draft.fromAddr;
            for (const auto* list : { &draft.to, &draft.cc, &draft.bcc })
                options.recipients.insert(options.recipients.end(), list->begin(), list->end());
            const std::vector<std::string> missing = MissingRecipientKeys(options, keys);
            if (!missing.empty()) {
                AlertWarning(parent, Tr("This message cannot be encrypted to everyone."),
                             (method == SecureMethod::Smime
                                  ? TrF("No S/MIME certificate is known for {0}. UltraMail learns a certificate "
                                        "from a signed message its owner sends you.", join(missing))
                                  : TrF("Your GnuPG keyring has no OpenPGP key for {0}. Import their public key "
                                        "into GnuPG.", join(missing)))
                             + " " + Tr("Remove them, or switch Encrypt off."));
                return false;
            }
        }
    }

    DiscoveryResult disc = SettingsForEmail(draft.fromAddr);
    const std::string smtpUrl = disc.found ? AutoDiscovery::SmtpServerUrl(disc.smtp) : "";

    // Always queue to the persistent outbox first (survives restarts / offline).
    int64_t id = 0;
    // Filed under the account that owns the From address: its sign-in and
    // servers send it and keep its Drafts copy.
    const std::string accountId = AccountIdForSender(draft.fromAddr);
    if (UltraDbResult q = outbox_.Enqueue(accountId, smtpUrl, draft, id); !q) {
        AlertError(parent, Tr("The message could not be queued for sending, so it "
                           "has not been saved."),
                   DetailLine(q));
        return false;
    }

    // A corrected message replaces the one it was made from: that one goes
    // (with its Drafts copy) before the pass below can pick it up - it is
    // held until then.
    if (replacesOutboxId != 0) DeleteFromOutbox(replacesOutboxId, /*quiet=*/true);
    RefreshOutbox();

    // Remember the people we write to.
    for (const auto& addr : draft.to) ContactCollector::Collect(contacts_, "", addr);
    for (const auto& addr : draft.cc) ContactCollector::Collect(contacts_, "", addr);

    // Sending, and the copy in Drafts, need the account's sign-in: open the
    // vault first. The message is already safe in the outbox; a cancelled
    // unlock leaves it there.
    const std::string from = draft.fromAddr;
    const std::string recipients =
        join(!draft.to.empty() ? draft.to : !draft.cc.empty() ? draft.cc : draft.bcc);
    EnsureVaultUnlocked([this, from, recipients]() { SendQueued(from, recipients); });
    return true;
}

void UltraMailApp::SendQueued(const std::string& fromAddr, const std::string& recipients) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    DiscoveryResult disc = SettingsForEmail(fromAddr);
    auto plugin = SendPlugin(disc);
    auto* smtp = plugin ? dynamic_cast<IMailProtocolPlugin*>(plugin.get()) : nullptr;

    UltraNetResult cannotSend = UltraNetResult::Ok();
    if (!smtp)
        cannotSend = UltraNetResult::Error(UltraNetResultCode::UnsupportedScheme,
            TrF("The {0} plug-in is not loaded, so UltraMail cannot reach a mail server. "
                "Put it on the plug-in path ({1}) and choose Retry.",
                disc.SendsThroughJmap() ? "JMAP" : "SMTP", pluginDir_));
    else if (!disc.found || SendServerUrl(disc).empty())
        cannotSend = UltraNetResult::Error(UltraNetResultCode::InvalidState,
            TrF("No outgoing (SMTP) server is known for {0}. Enter it in Account Settings and choose Retry.", fromAddr));
    if (!cannotSend) {
        // Nothing can be sent now: keep the copy in Drafts all the same.
        FlushOutboxInBackground(nullptr,
            [this, fromAddr, recipients, cannotSend](const Outbox::FlushStats& stats) {
                NoteOutboxPass();
                ReportNotSent(fromAddr, recipients, cannotSend, stats);
            });
        return;
    }
    FlushOutboxInBackground(plugin,
        [this, parent, fromAddr, recipients](const Outbox::FlushStats& stats) {
            NoteOutboxPass();
            if (stats.failed == 0) {
                const std::string sent = recipients.empty()
                    ? TrN("The outbox was sent ({n} message).", "The outbox was sent ({n} messages).", stats.sent)
                    : TrF("Message sent to {0}.", recipients);
                // Settings > Handling > Email send notification.
                if (prefs_.sendNotification == SendNotification::StatusBar)
                    SetStatus(sent);
                else
                    AlertSuccess(parent, sent);
                return;
            }
            ReportNotSent(fromAddr, recipients, stats.lastFailure, stats);
        });
}

void UltraMailApp::ReportNotSent(const std::string& fromAddr, const std::string& recipients,
                                 const UltraNetResult& why, const Outbox::FlushStats& stats) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    // Where the waiting messages are now: each has a copy in Drafts, or only
    // the outbox holds them.
    std::vector<OutboxItem> pending;
    outbox_.ListPending(pending);
    // A message the user is deleting (queued behind this pass) is not one
    // to warn about; with nothing else left, there is nothing to say.
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [this](const OutboxItem& item) {
                                     return outboxDeleting_.count(item.id) != 0;
                                 }),
                  pending.end());
    if (pending.empty()) return;
    bool allInDrafts = !pending.empty();
    for (const auto& item : pending) if (!item.HasDraftCopy()) allInDrafts = false;

    
    std::string where = allInDrafts
        ? Tr("It is kept in your Drafts folder and in UltraMail's outbox until it has been sent.")
        : Tr("It is kept in UltraMail's outbox until it has been sent.");
    if (!allInDrafts && stats.draftFailures > 0)
        where += " " + TrF("It could not be saved to the Drafts folder: {0}",
                           AsSentence(FriendlyMessage(stats.lastDraftFailure)));
    const std::string detail = WithDiagnostics(
        AsSentence(FriendlyMessage(why)) + "\n\n" + where
            + "\n\n" + Tr("UltraMail tries again by itself - in a minute, then less often, and "
                          "as soon as the connection is back. Choose Retry to send it now."),
        why.diagnostics);
    AlertWarningRetry(parent,
        recipients.empty() ? Tr("The message could not be sent yet.")
                           : TrF("The message to {0} could not be sent yet.", recipients),
        detail,
        [this, fromAddr, recipients]() { RetryOutbox(fromAddr, recipients); });
}

void UltraMailApp::RetryOutbox(const std::string& fromAddr, const std::string& recipients) {
    EnsureVaultUnlocked([this, fromAddr, recipients]() { SendQueued(fromAddr, recipients); });
}

int UltraMailApp::OutboxPending() const {
    int n = 0;
    if (outbox_.IsOpen()) outbox_.PendingCount(n);
    return n;
}

int UltraMailApp::OutboxWithdrawn() const {
    int n = 0;
    if (outbox_.IsOpen()) outbox_.WithdrawnCount(n);
    return n;
}

void UltraMailApp::NoteOutboxPass() {
    // A message held for correcting is not one the pass failed to send; a
    // deleted message's Drafts copy still on the server is work left over.
    if (OutboxPending() - outbox_.HeldCount() <= 0 && OutboxWithdrawn() == 0)
        outboxRetry_.Succeeded();
    else
        outboxRetry_.Failed(NowMonotonicSec());
}

void UltraMailApp::StartOutboxRetryTimer() {
    if (outboxRetryTimerStarted_) return;
    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    outboxRetryTimerStarted_ = true;
    app->StartTimer(30000, /*periodic=*/true, [this](UltraCanvas::TimerId) {
        if (outboxRetry_.Due(NowMonotonicSec())) AutoRetryOutbox();
    });
}

void UltraMailApp::AutoRetryOutbox() {
    // A pass the user started is running, or the vault is locked: an
    // automatic pass never prompts for a password. It stays due and runs on
    // a later tick.
    if (outboxFlushInFlight_ || !vault_.IsUnlocked()) return;
    std::vector<OutboxItem> pending;
    outbox_.ListPending(pending);
    if (pending.empty()) {
        if (OutboxWithdrawn() == 0) { outboxRetry_.Succeeded(); return; }
        // Only Drafts copies of deleted messages to remove: no send.
        FlushOutboxInBackground(nullptr, [this](const Outbox::FlushStats&) { NoteOutboxPass(); });
        return;
    }

    const std::string from = pending.front().draft.fromAddr;
    DiscoveryResult disc = SettingsForEmail(from);
    auto plugin = SendPlugin(disc);
    const bool canSend = plugin && dynamic_cast<IMailProtocolPlugin*>(plugin.get())
                      && disc.found && !SendServerUrl(disc).empty();
    // Silent: the warning was shown when the message first failed. A pass
    // that cannot send still saves the Drafts copies.
    FlushOutboxInBackground(canSend ? plugin : nullptr,
        [this](const Outbox::FlushStats& stats) {
            NoteOutboxPass();
            if (stats.sent > 0)
                SetStatus(TrN("A waiting message was sent.", "{n} waiting messages were sent.", stats.sent));
        });
}

ServerCopies UltraMailApp::MakeServerCopies() {
    ServerCopies copies;
    // The IMAP plug-in serves every IMAP account; a JMAP account's copies go
    // through the JMAP plug-in, named per account below. Without either there
    // are no copies at all.
    copies.imap = ImapPlugin();
    IMailboxProtocolPlugin* jmap = JmapPlugin();
    if (!copies.imap && !jmap) return copies;
    if (!copies.imap) copies.imap = jmap;   // MailboxFor falls back to it
    // Copied here, on the UI thread: the worker must not read accounts_.
    struct Target {
        DiscoveryResult settings;
        std::string     email;
        std::string     draftsFolder;
        std::string     sentFolder;
        IMailboxProtocolPlugin* mailbox = nullptr;   // the plug-in for its protocol
    };
    auto targets = std::make_shared<std::map<std::string, Target>>();
    for (const auto& a : accounts_) {
        Target t;
        t.settings = SettingsFor(a);
        t.email = a.email;
        t.mailbox = MailboxPluginFor(t.settings.imap.protocol);
        // The folders the server marks as Drafts and Sent (known once the
        // folders were synced), else the usual names.
        t.draftsFolder = FolderWithRole(a.accountId, FolderRole::Drafts);
        if (t.draftsFolder.empty()) t.draftsFolder = "Drafts";
        // No Sent copy where the server files sent mail itself (a second one).
        if (!ServerFilesSentMail(t.settings.imap.host)) {
            t.sentFolder = FolderWithRole(a.accountId, FolderRole::Sent);
            if (t.sentFolder.empty()) t.sentFolder = "Sent";
        }
        (*targets)[a.accountId] = std::move(t);
    }
    copies.prepare = [this, targets](const std::string& accountId, ServerFolders& out) {
        auto it = targets->find(accountId);
        if (it == targets->end())
            return UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                         Tr("the account of this message no longer exists"));
        const Target& t = it->second;
        out.serverUrl = t.settings.found ? AutoDiscovery::IncomingServerUrl(t.settings.imap) : "";
        if (out.serverUrl.empty())
            return UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                         TrF("no incoming mail server is known for {0}", t.email));
        if (!t.mailbox)
            return UltraNetResult::Error(UltraNetResultCode::PluginNotFound,
                                         TrF("the {0} plug-in is not loaded, so no copy can be kept for {1}",
                                             ToString(t.settings.imap.protocol), t.email));
        out.mailbox = t.mailbox;
        out.draftsFolder = t.draftsFolder;
        out.sentFolder = t.sentFolder;
        ApplyConnection(t.settings.imap, out.options);
        const std::string username =
            t.settings.imap.username.empty() ? t.email : t.settings.imap.username;
        out.options.credentials.username = username;
        return ResolveCredentials(accountId, username, OAuthProviderFor(t.settings),
                                  out.options.credentials);
    };
    return copies;
}

void UltraMailApp::FlushOutboxInBackground(std::shared_ptr<IUltraNetPlugin> plugin,
                                           std::function<void(const Outbox::FlushStats&)> onDone) {
    auto* smtp = plugin ? dynamic_cast<IMailProtocolPlugin*>(plugin.get()) : nullptr;
    // Copied here, on the UI thread: the worker must not read accounts_.
    auto accounts = std::make_shared<std::map<std::string, SmtpAccount>>(SmtpAccounts());
    auto stats = std::make_shared<Outbox::FlushStats>();
    RunOutboxJob(
        // `plugin` rides along: it keeps the plug-in loaded while it sends
        // (each account's own is held by the snapshot).
        [this, plugin, smtp, accounts, stats](Outbox& ob, const ServerCopies* copies) {
            if (smtp) {
                *stats = ob.Flush(
                    // Each account through its own plug-in - SMTP, or JMAP for
                    // an account that sends through its JMAP server.
                    [accounts, smtp](const std::string& acc) -> IMailProtocolPlugin* {
                        auto it = accounts->find(acc);
                        if (it == accounts->end() || !it->second.plugin) return smtp;
                        auto* own = dynamic_cast<IMailProtocolPlugin*>(it->second.plugin.get());
                        return own ? own : smtp;
                    },
                    [this, accounts](const std::string& acc, UltraNetMailOptions& o) {
                        return PrepareSmtp(*accounts, acc, o);
                    },
                    copies);
            } else if (copies) {
                *stats = ob.SaveDraftCopies(*copies);
            }
        },
        smtp ? Tr("Sending…") : Tr("Saving to Drafts…"),
        [stats, onDone]() { if (onDone) onDone(*stats); });
}

void UltraMailApp::RunOutboxJob(OutboxJob job, const std::string& status,
                                std::function<void()> onDone) {
    if (outboxFlushInFlight_) {
        // One job at a time: two passes would pick up the same queued message
        // and send it twice. This one runs when the current one ends.
        pendingOutboxJobs_.push_back({std::move(job), status, std::move(onDone)});
        return;
    }
    outboxFlushInFlight_ = true;
    SetStatus(status);
    RefreshOutbox();   // the Outbox window says it is busy
    // Copied here, on the UI thread: the worker must not read accounts_.
    auto copies = std::make_shared<ServerCopies>(MakeServerCopies());
    SecureKeys secureKeys = MakeSecureKeys();   // its account snapshot, taken here too
    StartWorker([this, job = std::move(job), copies, onDone = std::move(onDone),
                 secureKeys = std::move(secureKeys)]() {
        Outbox ob(outbox_);
        ob.SetSecureKeys(secureKeys);
        job(ob, copies->imap ? copies.get() : nullptr);
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, onDone]() {
            outboxFlushInFlight_ = false;
            UpdateBusyIndicator();
            ShowAccountStatus();
            if (onDone) onDone();
            RefreshOutbox();
            if (!pendingOutboxJobs_.empty()) {
                PendingOutboxJob next = std::move(pendingOutboxJobs_.front());
                pendingOutboxJobs_.erase(pendingOutboxJobs_.begin());
                RunOutboxJob(std::move(next.job), next.status, std::move(next.onDone));
                return;
            }
            // The queue is empty: what waited for it (Edit) runs now.
            std::vector<std::function<void()>> waiting;
            waiting.swap(whenOutboxIdle_);
            if (outboxWindow_) outboxView_.SetNote("");
            for (auto& action : waiting) action();
        });
    });
}

void UltraMailApp::SeedDemoMail() {
    namespace fs = std::filesystem;

    Account a; a.accountId = "erika"; a.email = "erika@example.com";
    a.shortName = "erika"; a.displayName = "Erika Example";
    store_.UpsertAccount(a);
    Folder inbox; inbox.accountId = "erika"; inbox.name = "INBOX"; inbox.role = FolderRole::Inbox;
    store_.UpsertFolder(inbox);
    Folder sent; sent.accountId = "erika"; sent.name = "Sent"; sent.role = FolderRole::Sent;
    store_.UpsertFolder(sent);

    auto seed = [&](int64_t uid, const std::string& fromName, const std::string& fromAddr,
                    const std::string& subject, const std::string& body, uint32_t flags,
                    bool withAttachment, bool isHtml = false) {
        UltraNetMimeBuildInput in;
        in.from = fromName + " <" + fromAddr + ">";
        in.to = {"erika@example.com"};
        in.subject = subject;
        in.body = body;
        in.bodyMediaType = isHtml ? "text/html" : "text/plain";
        in.date = "Wed, 14 Jan 2026 1" + std::to_string(uid) + ":00:00 +0000";
        in.messageId = "<demo" + std::to_string(uid) + "@example.com>";
        if (withAttachment) {
            UltraNetMimeBuildAttachment att;
            att.filename = "meeting-notes.txt"; att.mediaType = "text/plain";
            std::string t = "Meeting notes\n\n- ship UltraMail\n- review the reading view\n";
            att.data.assign(t.begin(), t.end());
            in.attachments.push_back(att);
        }
        const std::string raw = UltraNet_MimeBuild(in);

        fs::path p = PathFromUtf8(mailDir_) / "erika" / "INBOX" / (std::to_string(uid) + ".eml");
        std::error_code ec; fs::create_directories(p.parent_path(), ec);
        WriteBodyFile(PathToUtf8(p), raw);   // sealed as downloaded mail is

        MessageEnvelope m;
        m.accountId = "erika"; m.folder = "INBOX"; m.uid = uid;
        m.fromName = fromName; m.fromAddr = fromAddr; m.subject = subject;
        m.to = {"erika@example.com"}; m.messageId = in.messageId; m.flags = flags;
        m.date = uid >= 5 ? static_cast<int64_t>(std::time(nullptr)) - (10 - uid) * 600
                          : 1736852400 + uid * 3600;   // uid ≥ 5: today; else ~Jan 2026
        store_.UpsertMessage(m);
    };

    seed(6, "Carol Boss", "carol@acme.com", "Budget review this afternoon",
         "Hi Erika,\n\ncan we go through the Q3 numbers at 15:00?\n\nCarol",
         Flag_None, /*withAttachment=*/false);
    seed(5, "ULTRA Store", "orders@ultra.store", "Your invoice is ready",
         "Your invoice for order #4711 is attached to your account page.", Flag_None, false);

    seed(4, "UltraCanvas News", "news@ultracanvas.dev", "UltraMail now renders HTML",
         "<html><body style=\"font-family:sans-serif;color:#222\">"
         "<h2 style=\"color:#1a4d8f\">HTML mail, rendered natively</h2>"
         "<p>UltraMail now draws HTML message bodies with the "
         "<b>UltraCanvas CSSLayout engine</b> &mdash; no browser, no web view.</p>"
         "<ul><li>Block &amp; inline layout from HTMLReader</li>"
         "<li><i>Bold</i>, <i>italic</i> and <a href=\"https://ultracanvas.dev\">links</a></li>"
         "<li>Lists, headings and colors</li></ul>"
         "<p>Welcome to the reading view.</p></body></html>",
         Flag_None, /*withAttachment=*/false, /*isHtml=*/true);
    seed(3, "Anna Schmidt", "anna@example.com", "Re: Meeting notes",
         "Hi Erika,\n\nHere are the notes from our meeting — see the attachment.\n\nBest,\nAnna",
         Flag_None, /*withAttachment=*/true);
    seed(2, "ULTRA Store", "orders@ultra.store", "Your order shipped",
         "Good news! Your order has shipped and is on its way.", Flag_Seen, false);
    seed(1, "Max Weber", "max@example.com", "Lunch on Friday?",
         "Are you free for lunch on Friday around noon?", Flag_None, false);

    // Auto-collect the senders into the address book.
    CollectContacts("erika", "INBOX");
}

void UltraMailApp::SeedDemoCloud() {
    if (!cloud_) return;
    UltraCloud::Account a;
    a.providerId  = "memory";
    a.username    = "erika";
    a.displayName = "Erika's demo cloud";
    a.isDefault   = true;
    if (!cloud_->AddAccount(a, {}, /*verify=*/false)) return;
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Documents", -1);
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Documents/Q3 report.pdf", 482'113, "Sep 02, 2026");
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Documents/Meeting notes.md", 3'201, "Sep 03, 2026");
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Photos", -1);
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Photos/team.jpg", 1'904'774, "Aug 28, 2026");
    UltraCloud::MemoryProvider::Seed(a.accountId, "/Shared from ULTRA OS", -1);
    UltraCloud::MemoryProvider::Seed(a.accountId, "/invoice-4711.pdf", 88'320, "Aug 30, 2026");
}

void UltraMailApp::CollectContacts(const std::string& accountId, const std::string& folder) {
    if (!contacts_.IsOpen()) return;
    std::vector<MessageEnvelope> msgs;
    store_.ListMessages(accountId, folder, 0, msgs);
    // Only the known services whose domain the scan proved, as after a sync.
    CollectServices(accountId, folder, msgs);
}

void UltraMailApp::CollectServices(const std::string& accountId, const std::string& folder,
                                   const std::vector<MessageEnvelope>& mail) {
    if (!contacts_.IsOpen() || mail.empty()) return;
    // A known service is filed only when the server proved its domain: the
    // verdict stored with the body when it was downloaded and scanned.
    std::map<int64_t, MessageSecurity> verdicts;
    store_.ListSecurity(accountId, folder, verdicts);
    std::vector<SenderSeen> senders;
    senders.reserve(mail.size());
    for (const MessageEnvelope& m : mail) {
        const auto v = verdicts.find(m.uid);
        if (v == verdicts.end() || v->second.verifiedDomain.empty()) continue;
        senders.push_back({m.fromName, m.fromAddr, v->second.verifiedDomain});
    }
    ContactCollector::CollectSenders(contacts_, senders);
}

void UltraMailApp::CollectServiceOf(const MessageEnvelope& m) {
    if (!contacts_.IsOpen() || m.folder != "INBOX") return;
    MessageSecurity sec;
    if (!store_.GetSecurity(m.accountId, m.folder, m.uid, sec) || sec.verifiedDomain.empty())
        return;
    if (ContactCollector::CollectSender(contacts_, m.fromName, m.fromAddr, sec.verifiedDomain))
        RefreshContactIndex();
}

void UltraMailApp::StartBackgroundSync() {
    // Register every account's sync cadence with the scheduler. SetAccount
    // keeps the last-sync time of an account that is already registered, so
    // this is safe to repeat after an account was added.
    for (const auto& a : accounts_) {
        DiscoveryResult d = SettingsFor(a);
        std::string url = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        scheduler_.SetAccount(a.accountId, url, prefs_.checkMailEverySec);
    }
    // Only run the live loop when a mailbox plug-in (IMAP or JMAP) is present
    // (otherwise a timer would just fire against nothing), and only one of it.
    // It ticks every few seconds; the scheduler says which accounts are due at
    // the interval chosen in Settings, so a new choice applies at the next tick.
    if (syncTimerStarted_ || !AnyMailboxPlugin()) return;
    if (auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent()) {
        app->StartTimer(kSyncTickMs, /*periodic=*/true,
                        [this](UltraCanvas::TimerId) { RunSyncs(/*force=*/false); });
        syncTimerStarted_ = true;
        // The sync timer cannot tell a wake from sleep: due accounts look the
        // same either way. This one can (see WakeDetector).
        wake_.Tick(static_cast<int64_t>(std::time(nullptr)));   // start its clock
        app->StartTimer(static_cast<unsigned int>(wake_.TickSec() * 1000), /*periodic=*/true,
                        [this](UltraCanvas::TimerId) {
                            if (wake_.Tick(static_cast<int64_t>(std::time(nullptr))))
                                OnWokeFromSleep();
                        });
    }
}

void UltraMailApp::ApplyCheckMailInterval() {
    // SetAccount keeps each account's last-sync time: a shorter interval makes
    // an account due at once if it has waited that long already.
    for (const auto& a : accounts_) {
        DiscoveryResult d = SettingsFor(a);
        std::string url = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        scheduler_.SetAccount(a.accountId, url, prefs_.checkMailEverySec);
    }
    UpdateConnectionIndicator();   // its tooltip says how often
}

void UltraMailApp::OnWokeFromSleep() {
    if (accounts_.empty() || wakeCheckPending_) return;
    // Whatever was unreachable before the sleep is a fresh question now: a
    // first failure after the wake is held back like one right after boot.
    offline_.Clear();
    // A long sleep is a switch-off as far as the network is concerned.
    BeginSwitchOnQuiet("Wake from sleep");
    // Waiting messages too: the connection is probably back after the wake.
    if (OutboxPending() > 0)
        outboxRetry_.RetryAt(NowMonotonicSec() + kWakeSyncDelayMs / 1000 + 5);
    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    wakeCheckPending_ = true;
    app->StartTimer(kWakeSyncDelayMs, /*periodic=*/false, [this](UltraCanvas::TimerId) {
        wakeCheckPending_ = false;
        SyncAllInBackground();
    });
}

void UltraMailApp::SyncAllInBackground() {
    std::vector<ScheduledAccount> targets;
    for (const auto& a : accounts_) {
        DiscoveryResult d = SettingsFor(a);
        ScheduledAccount sa;
        sa.accountId = a.accountId;
        sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        targets.push_back(sa);
    }
    SyncAccounts(targets, /*userInitiated=*/false);
}

void UltraMailApp::RunSyncs(bool force) {
    // The JMAP accounts' watches, on every tick: cheap when they are open.
    MaintainPushWatches();
    // Which accounts: the due ones, or all of them for a forced reload.
    std::vector<ScheduledAccount> targets;
    if (force) {
        for (const auto& a : accounts_) {
            DiscoveryResult d = SettingsFor(a);
            ScheduledAccount sa;
            sa.accountId = a.accountId;
            sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
            targets.push_back(sa);
        }
    } else {
        targets = scheduler_.DueAccounts(static_cast<int64_t>(std::time(nullptr)));
    }
    SyncAccounts(targets, /*userInitiated=*/force);
}

void UltraMailApp::MaintainPushWatches() {
    if (!vault_.IsUnlocked()) return;   // a watch signs in like a sync does
    IMailboxProtocolPlugin* jmap = JmapPlugin();
    const int64_t now = NowMonotonicSec();
    std::set<std::string> wanted;
    for (const auto& a : accounts_) {
        if (!jmap) break;
        const DiscoveryResult d = SettingsFor(a);
        if (!d.found || d.imap.protocol != MailProtocol::Jmap) continue;
        if (vault_.MethodFor(a.accountId) == SignInMethod::NoSignIn) continue;
        const std::string url = AutoDiscovery::IncomingServerUrl(d.imap);
        if (url.empty()) continue;
        wanted.insert(a.accountId);
        auto have = pushWatches_.find(a.accountId);
        if (have != pushWatches_.end()) {
            if (have->second.serverUrl == url) continue;   // open, and still right
            StopPushWatch(a.accountId);                    // another server now
        }
        if (pushStarting_.count(a.accountId)) continue;
        auto retry = pushRetryAt_.find(a.accountId);
        if (retry != pushRetryAt_.end() && retry->second > now) continue;
        StartPushWatch(a, d, url, *jmap);
    }
    // Watches of accounts that are gone, or no longer JMAP, end.
    std::vector<std::string> gone;
    for (const auto& [accountId, watch] : pushWatches_)
        if (!wanted.count(accountId)) gone.push_back(accountId);
    for (const auto& accountId : gone) StopPushWatch(accountId);
}

void UltraMailApp::StartPushWatch(const Account& account, const DiscoveryResult& settings,
                                  const std::string& serverUrl, IMailboxProtocolPlugin& mailbox) {
    const std::string accountId = account.accountId;
    pushStarting_.insert(accountId);
    UltraNetMailOptions opts;
    ApplyConnection(settings.imap, opts);
    const std::string username =
        settings.imap.username.empty() ? account.email : settings.imap.username;
    opts.credentials.username = username;
    const std::string provider = OAuthProviderFor(settings);
    auto alive = pushAlive_;
    IMailboxProtocolPlugin* plugin = &mailbox;   // the registry keeps it loaded
    // The credentials (an OAuth2 refresh, perhaps) and the session fetch the
    // watch starts with talk to the network: off the UI thread.
    StartWorker([this, alive, accountId, username, provider, opts, serverUrl, plugin]() mutable {
        UltraNetResult r = ResolveCredentials(accountId, username, provider, opts.credentials);
        UltraNetHandle handle = UltraNetInvalidHandle;
        if (r) {
            r = plugin->WatchMailbox(serverUrl, opts,
                [this, alive, accountId](const UltraNetMailChange&) {
                    if (!alive->load()) return;
                    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
                    if (!app) return;
                    app->PostToUIThread([this, alive, accountId]() {
                        if (!alive->load()) return;
                        Trace::Line("JMAP push: " + accountId + " changed on the server - checking it");
                        SyncAccountFromPush(accountId);
                    });
                },
                [this, alive, accountId, serverUrl](const UltraNetResult& why) {
                    if (!alive->load()) return;
                    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
                    if (!app) return;
                    app->PostToUIThread([this, alive, accountId, serverUrl, why]() {
                        if (!alive->load()) return;
                        auto it = pushWatches_.find(accountId);
                        if (it != pushWatches_.end() && it->second.serverUrl == serverUrl)
                            pushWatches_.erase(it);
                        // Ended by StopPushWatch: the next tick decides; by the
                        // server or the network: a minute's pause first.
                        pushRetryAt_[accountId] = NowMonotonicSec()
                            + (why.code == UltraNetResultCode::Cancelled ? 0 : kPushRetrySec);
                        Trace::Line("JMAP push for " + accountId + " ended: "
                                    + (why.message.empty() ? std::string("the stream closed")
                                                           : why.message));
                    });
                },
                handle);
        }
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, accountId, serverUrl, handle, r]() {
            if (!alive->load()) return;
            pushStarting_.erase(accountId);
            // A stream that ended before this ran is not one to keep.
            if (r && UltraNet_IsRequestActive(handle)) {
                pushWatches_[accountId] = PushWatch{handle, serverUrl};
                Trace::Line("JMAP push for " + accountId + ": watching " + serverUrl);
                return;
            }
            pushRetryAt_[accountId] = NowMonotonicSec() + kPushRetrySec;
            if (!r) Trace::Line("JMAP push for " + accountId + " not started: " + r.message);
        });
    });
}

void UltraMailApp::StopPushWatch(const std::string& accountId) {
    auto it = pushWatches_.find(accountId);
    if (it == pushWatches_.end()) return;
    const UltraNetHandle handle = it->second.handle;
    pushWatches_.erase(it);
    if (IMailboxProtocolPlugin* jmap = JmapPlugin()) jmap->StopWatching(handle);
}

void UltraMailApp::SyncAccountFromPush(const std::string& accountId) {
    for (const auto& a : accounts_) {
        if (a.accountId != accountId) continue;
        DiscoveryResult d = SettingsFor(a);
        ScheduledAccount sa;
        sa.accountId = a.accountId;
        sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        SyncAccounts({sa}, /*userInitiated=*/false);
        return;
    }
}

void UltraMailApp::ScheduleOfflineRetry() {
    // One pending retry at a time; it fires only for the accounts whose grace
    // period is still running, and re-arms itself from their next failure —
    // never from a success, and never past the grace period, after which the
    // regular cadence takes over.
    if (offlineRetryPending_) return;
    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    offlineRetryPending_ = true;
    app->StartTimer(static_cast<unsigned int>(kOfflineRetrySec * 1000), /*periodic=*/false,
                    [this](UltraCanvas::TimerId) {
                        offlineRetryPending_ = false;
                        RetryUnreachableAccounts();
                    });
}

void UltraMailApp::RetryUnreachableAccounts() {
    const std::vector<std::string> ids = offline_.AccountsInGrace(NowMonotonicSec());
    if (ids.empty()) return;
    std::vector<ScheduledAccount> targets;
    for (const auto& a : accounts_) {
        if (std::find(ids.begin(), ids.end(), a.accountId) == ids.end()) continue;
        DiscoveryResult d = SettingsFor(a);
        ScheduledAccount sa;
        sa.accountId = a.accountId;
        sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        targets.push_back(sa);
    }
    SyncAccounts(targets, /*userInitiated=*/false);
}

void UltraMailApp::BeginSwitchOnQuiet(const std::string& when) {
    const int64_t wallNow = static_cast<int64_t>(std::time(nullptr));
    if (!switchOn_.Begin(lastConnected_, wallNow, NowMonotonicSec(), prefs_.switchOnQuietSec))
        return;
    const std::string last =
        lastConnected_ <= 0     ? std::string("no connection to a mail server on record")
        : wallNow < lastConnected_ ? std::string("the clock is behind the last connection")
        : "the last connection to a mail server was " +
              std::to_string((wallNow - lastConnected_) / 60) + " min ago";
    Trace::Line(when + ": " + last + ", so the computer was probably switched off - "
                "alerts about failed mail checks wait " +
                Preferences::SwitchOnQuietLabel(prefs_.switchOnQuietSec));
}

bool UltraMailApp::HoldForSwitchOn(const std::string& accountId) {
    if (!switchOn_.Quiet(NowMonotonicSec())) return false;
    switchOn_.Hold(accountId);
    ScheduleSwitchOnRecheck();
    if (accountId == selectedAccount_) UpdateConnectionIndicator();   // says why no alert
    return true;
}

void UltraMailApp::ScheduleSwitchOnRecheck() {
    // One pending check, a second after the period ends, so that it is
    // surely over when the check runs.
    if (switchOnRecheckPending_) return;
    auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    const int64_t wait = switchOn_.RemainingSec(NowMonotonicSec()) + 1;
    switchOnRecheckPending_ = true;
    app->StartTimer(static_cast<unsigned int>(wait * 1000), /*periodic=*/false,
                    [this](UltraCanvas::TimerId) {
                        switchOnRecheckPending_ = false;
                        // A wake from sleep began a longer period meanwhile:
                        // wait for its end instead.
                        if (switchOn_.Quiet(NowMonotonicSec())) {
                            ScheduleSwitchOnRecheck();
                            return;
                        }
                        RecheckHeldAccounts();
                    });
}

void UltraMailApp::RecheckHeldAccounts() {
    // A background sync again: the period is over, so what fails now is
    // reported - after the offline grace, when the server cannot be reached.
    const std::vector<std::string> ids = switchOn_.TakeHeld();
    if (ids.empty()) return;
    std::vector<ScheduledAccount> targets;
    for (const auto& a : accounts_) {
        if (std::find(ids.begin(), ids.end(), a.accountId) == ids.end()) continue;
        DiscoveryResult d = SettingsFor(a);
        ScheduledAccount sa;
        sa.accountId = a.accountId;
        sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        targets.push_back(sa);
    }
    SyncAccounts(targets, /*userInitiated=*/false);
}

void UltraMailApp::RememberConnected() {
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    lastConnected_ = now;
    // The file is only read at the next start, against a ten-minute
    // threshold: a minute out of date is close enough, and spares the disk a
    // write on every check of every account.
    if (lastConnectedPath_.empty()) return;
    if (now >= lastConnectedWritten_ && now - lastConnectedWritten_ < kLastConnectedWriteSec)
        return;
    if (WriteLastConnected(lastConnectedPath_, now)) lastConnectedWritten_ = now;
}

void UltraMailApp::SyncAccount(const std::string& accountId) {
    for (const auto& a : accounts_) {
        if (a.accountId != accountId) continue;
        DiscoveryResult d = SettingsFor(a);
        ScheduledAccount sa;
        sa.accountId = a.accountId;
        sa.serverUrl = d.found ? AutoDiscovery::IncomingServerUrl(d.imap) : "";
        SyncAccounts({sa}, /*userInitiated=*/true);
        return;
    }
}

bool UltraMailApp::SyncFolder(const std::string& accountId, const std::string& folder,
                              FolderFetch cause) {
    const bool userInitiated = cause == FolderFetch::Asked;
    const bool background    = cause == FolderFetch::Background;
    if (!vault_.IsUnlocked()) return false;

    const Account* account = nullptr;
    for (const auto& a : accounts_) if (a.accountId == accountId) account = &a;
    if (!account) return false;

    const DiscoveryResult settings = SettingsFor(*account);
    const std::string serverUrl =
        settings.found ? AutoDiscovery::IncomingServerUrl(settings.imap) : "";
    if (serverUrl.empty() || !settings.found) return false;
    IMailboxProtocolPlugin* mailbox = MailboxPluginFor(settings.imap.protocol);
    if (!mailbox) return false;
    if (vault_.MethodFor(accountId) == SignInMethod::NoSignIn) return false;

    UltraNetMailOptions opts;
    ApplyConnection(settings.imap, opts);
    const std::string email    = account->email;
    const std::string who      = email.empty() ? accountId : email;
    const std::string username = settings.imap.username.empty() ? email : settings.imap.username;
    const std::string provider = OAuthProviderFor(settings);
    opts.credentials.username  = username;

    auto svc = std::make_shared<SyncService>(workerStore_, *mailbox, mailDir_);
    if (!background && ++syncsInFlight_ == 1 && reloadButton_) reloadButton_->SetText(Tr("Updating…"));
    // Read while the folder is still stored: a folder gone from the server
    // is dropped by the time the fetch reports back.
    const std::string label = FolderLabel(accountId, folder);
    if (!background) {
        SetStatus(TrF("Opening {0}…", label));
        NoteConnection(accountId, ConnectionState::Checking);
    }
    const bool inbox = folder == "INBOX";
    if (inbox) BeginNewMail(accountId);
    auto progressBuf = std::make_shared<std::vector<MessageEnvelope>>();
    svc->SyncFolderInBackground(accountId, folder, serverUrl, opts,
        [this, accountId, username, provider](UltraNetMailOptions& o) {
            return ResolveCredentials(accountId, username, provider, o.credentials);
        },
        [this, svc, accountId, folder, label, who, userInitiated, background, inbox](SyncOutcome outcome) {
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            app->PostToUIThread([this, accountId, folder, label, who, userInitiated, background, inbox,
                                 outcome]() {
                // Opening a folder or an account ends here: always in the
                // trace, with its steps.
                Trace::Stage trace("Update of " + folder + " of " + accountId +
                                   " is back: show it", background ? 50 : 0);
                if (inbox) AnnounceNewMail(accountId, outcome);
                // Clear the in-flight guard first — even on failure — so the next
                // open can retry once the throttle window passes. (Harmless no-op
                // for callers that never set it, e.g. HandleReload.)
                folderSyncInFlight_.erase(accountId + "\n" + folder);
                if (background) { FolderListed(accountId, folder, outcome); return; }
                const bool last = (--syncsInFlight_ <= 0);
                if (last) {
                    syncsInFlight_ = 0;
                    statusReceived_ = 0;
                    if (reloadButton_) reloadButton_->SetText(Tr("Update"));
                    UpdateBusyIndicator();
                }
                if (!outcome) {
                    accountError_[accountId] = TrF("Could not fetch mail for {0}: {1}", who, ReasonOf(outcome));
                    NoteConnection(accountId, outcome.NetworkUnreachable()
                                                  ? ConnectionState::Unreachable
                                                  : ConnectionState::Failed,
                                   ReasonOf(outcome));
                    if (last || accountId == selectedAccount_) ShowAccountStatus();
                    // Opening a folder is a passive refresh: a server it cannot
                    // reach right after boot is the network not being up yet,
                    // so it takes the same grace period as a background sync
                    // (status line, a retry in a minute, the alert after ten
                    // minutes offline). Reload reports as before.
                    if (!userInitiated && outcome.NetworkUnreachable()) {
                        if (!offline_.Unreachable(accountId, NowMonotonicSec())) {
                            ScheduleOfflineRetry();
                            return;
                        }
                    } else {
                        offline_.Reached(accountId);
                    }
                    // Just switched on: no alert while the network comes up,
                    // whatever the failure; checked again afterwards.
                    if (!userInitiated && HoldForSwitchOn(accountId)) return;
                    // Once per run of failures, on Reload too: its account sync
                    // reports the same server in its own alert.
                    if (syncErrorReported_.insert(accountId).second) {
                        AlertError(window_ ? window_.get() : nullptr,
                                   TrF("That folder could not be fetched for {0}.", who),
                                   FailureDetails(outcome));
                    }
                    return;
                }
                syncErrorReported_.erase(accountId);
                offline_.Reached(accountId);
                accountError_.erase(accountId);
                if (folder == "INBOX" && outcome.stats.serverMessages >= 0)
                    connection_[accountId].serverInbox = outcome.stats.serverMessages;
                NoteConnection(accountId, ConnectionState::Connected);
                if (!outcome.stats.folderGone)
                    ContinueHistory(accountId, folder, outcome.stats.bodiesLeft);
                if (last) ShowAccountStatus();
                Refresh();   // re-query the store; the open folder now shows its mail
                // Deleted or renamed on the server: it has left the tree (the
                // view went back to the inbox), and the status line says why.
                if (outcome.stats.folderGone)
                    SetStatus(TrF("The folder {0} is no longer on the server", label));
            });
        },
        [this, accountId, folder, background, progressBuf](const MessageEnvelope& m) {
            if (!background) {      // a folder's history is no news
                feed_.Publish(m);   // worker thread; the publisher filters and rate-limits
                newMail_.Note(m);
            }
            progressBuf->push_back(m);
            if (progressBuf->size() < 20) return;
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) { progressBuf->clear(); return; }
            auto batch = std::make_shared<std::vector<MessageEnvelope>>();
            batch->swap(*progressBuf);
            app->PostToUIThread([this, accountId, folder, background, batch]() {
                Trace::Stage trace("New mail into the list (" + std::to_string(batch->size()) + ")", 50);
                if (background) {
                    FolderPass* pass = PassAt(accountId, folder);
                    if (!pass) return;   // stopped meanwhile
                    if (!pass->working) {
                        pass->working = true;
                        UpdateBusyIndicator();
                        if (accountId == selectedAccount_) ShowAccountStatus();
                    }
                } else {
                    statusReceived_ += static_cast<int>(batch->size());
                    SetStatus(TrF("Receiving messages… ({0})", std::to_string(statusReceived_)));
                }
                if (accountId == selectedAccount_) mailView_.AppendMessages(accountId, *batch);
            });
        });
    return true;
}

void UltraMailApp::SyncAccounts(const std::vector<ScheduledAccount>& targets,
                                bool userInitiated) {
    if (targets.empty()) return;
    Trace::Stage trace("Start the mail check of " + std::to_string(targets.size()) +
                       " account(s)", 50);
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    // Without a mailbox plug-in nothing can be fetched. The user asked (Reload,
    // a new account), so say so every time; the timer never runs without one.
    // Which plug-in an account needs (IMAP or JMAP) is checked per account.
    if (!AnyMailboxPlugin()) {
        if (userInitiated) ReportMissingMailboxPlugin(MailProtocol::Imap);
        return;
    }

    // A background timer must never raise a modal password prompt over whatever
    // the user is doing. If the vault is still locked, skip this round and say
    // so once — the next send or account change prompts in the foreground.
    if (!vault_.IsUnlocked()) {
        if (userInitiated || !vaultLockReported_) {
            vaultLockReported_ = true;
            AlertWarning(parent, Tr("New mail is not being fetched yet."),
                         Tr("Your mail account passwords are locked. Enter your "
                         "Primary Password — sending a message or adding an "
                         "account will ask for it — and syncing resumes."));
        }
        return;
    }

    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    for (const auto& acc : targets) {
        // Still syncing from the last check: it brings what this one would.
        if (accountSyncsInFlight_.count(acc.accountId)) continue;
        // Its inbox is being fetched on its own (RefreshFolderSoon): the next
        // tick of the timer checks the account again.
        if (folderSyncInFlight_.count(acc.accountId + "\nINBOX")) continue;
        const Account* account = nullptr;
        for (const auto& a : accounts_) if (a.accountId == acc.accountId) account = &a;
        const std::string email = account ? account->email : "";
        const std::string who = email.empty() ? acc.accountId : email;
        const DiscoveryResult settings = account ? SettingsFor(*account) : DiscoveryResult{};

        // No server is known for the account (neither stored nor in the
        // provider table). On a user action open the settings page so it can
        // be fixed right here; the timer just skips it.
        if (acc.serverUrl.empty() || !settings.found) {
            if (userInitiated && account) EditServerSettings(acc.accountId);
            continue;
        }

        // The password — or the Google sign-in — lives in the vault. Without
        // either the login would be rejected anyway, so report the real reason
        // instead of a bad-password error from the server.
        if (vault_.MethodFor(acc.accountId) == SignInMethod::NoSignIn) {
            if (userInitiated)
                AlertWarning(parent, TrF("New mail cannot be fetched for {0}.", who),
                             Tr("No password or sign-in is stored for this account "
                             "in the credential vault. Add the account again; "
                             "the existing entry is updated."));
            continue;
        }

        // The plug-in for the account's protocol: an IMAP account needs the
        // IMAP plug-in, a JMAP account the JMAP one.
        IMailboxProtocolPlugin* mailbox = MailboxPluginFor(settings.imap.protocol);
        if (!mailbox) {
            if (userInitiated) ReportMissingMailboxPlugin(settings.imap.protocol);
            continue;
        }

        UltraNetMailOptions opts;
        ApplyConnection(settings.imap, opts);
        const std::string username =
            settings.imap.username.empty() ? email : settings.imap.username;
        const std::string provider = OAuthProviderFor(settings);
        opts.credentials.username = username;

        auto svc = std::make_shared<SyncService>(workerStore_, *mailbox, mailDir_);
        const std::string aid = acc.accountId;
        accountSyncsInFlight_.insert(aid);
        if (++syncsInFlight_ == 1 && reloadButton_) reloadButton_->SetText(Tr("Updating…"));
        SetStatus(TrF("Checking {0}…", who));
        NoteConnection(aid, ConnectionState::Checking);
        BeginNewMail(aid);
        // onDone keeps `svc` alive until the worker thread finishes; it marshals
        // the follow-up work back to the UI thread.
        // The outcome carries the reason a sync failed (bad password, untrusted
        // certificate, unreachable host). Marshal it to the UI thread and say
        // so — once per run of failures, so a broken server does not raise an
        // alert on every timer tick; always when the user asked for the sync.
        // The in-flight count unwinds either way, so the Reload button is
        // restored even when the sync failed.
        // The credentials are resolved on the worker: an expired OAuth2 token
        // is refreshed through the provider first, which must not block the UI.
        // onProgress streams each new header off the worker thread; we batch a
        // few before marshalling to the UI so a large mailbox's list fills in as
        // it downloads instead of appearing frozen until the whole sync ends.
        auto progressBuf = std::make_shared<std::vector<MessageEnvelope>>();
        // The senders of the mail this sync brought, for the address book's
        // collector on the UI thread afterwards. Filled on the worker, read
        // once it has finished (onDone runs after the last progress call).
        // Only their identity: what the scan proved of each sender is read from
        // the store then, once its body has been downloaded and scanned.
        auto arrived = std::make_shared<std::vector<MessageEnvelope>>();
        // Stash the credential-resolve code so the UI thread can tell an expired
        // OAuth sign-in (offer re-sign-in) from an ordinary sync failure.
        auto credCode = std::make_shared<UltraNetResultCode>(UltraNetResultCode::Ok);
        svc->SyncInBackground(aid, acc.serverUrl, opts,
                              [this, aid, username, provider, credCode](UltraNetMailOptions& o) {
                                  UltraNetResult r = ResolveCredentials(aid, username, provider,
                                                                        o.credentials);
                                  if (!r) *credCode = r.code;
                                  return r;
                              },
                              [this, svc, aid, who, provider, userInitiated, credCode,
                               arrived](SyncOutcome outcome) {
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            app->PostToUIThread([this, aid, who, provider, userInitiated, outcome, credCode,
                                 arrived]() {
                // After every check: quiet unless slow, then with its steps.
                Trace::Stage trace("Mail check of " + aid + " is back: show it", 50);
                accountSyncsInFlight_.erase(aid);
                const bool last = (--syncsInFlight_ <= 0);
                if (last) {
                    syncsInFlight_ = 0;
                    statusReceived_ = 0;
                    if (reloadButton_) reloadButton_->SetText(Tr("Update"));
                    UpdateBusyIndicator();
                }
                // Before the failure is reported: mail stored before a sync
                // broke off has arrived all the same.
                AnnounceNewMail(aid, outcome);
                if (!outcome) {
                    accountError_[aid] = TrF("Could not fetch mail for {0}: {1}", who, ReasonOf(outcome));
                    NoteConnection(aid, outcome.NetworkUnreachable()
                                            ? ConnectionState::Unreachable
                                            : ConnectionState::Failed,
                                   ReasonOf(outcome));
                    if (last || aid == selectedAccount_) ShowAccountStatus();
                    // A dead OAuth sign-in offers Retry → re-sign-in (which
                    // re-syncs the account), but only when the user asked — a
                    // background timer must never pop a dialog.
                    if (userInitiated &&
                        MaybeOfferReauth(aid, *credCode, provider, nullptr)) {
                        syncErrorReported_.insert(aid);
                        return;
                    }
                    // The server could not be reached at all. On a background
                    // sync that is most often the network not being up yet —
                    // right after the computer starts, or between two Wi-Fi
                    // networks — so the status line carries it, the account is
                    // retried sooner than the regular cadence, and the alert
                    // waits until the account has stayed unreachable for the
                    // whole grace period. The user's own Reload always reports.
                    if (!userInitiated && outcome.NetworkUnreachable()) {
                        const int64_t now = NowMonotonicSec();
                        const bool persisted = offline_.Unreachable(aid, now);
                        if (!persisted) { ScheduleOfflineRetry(); return; }
                    } else {
                        offline_.Reached(aid);   // the server answered: not a network gap
                    }
                    // The computer was just switched on (SwitchOnQuiet): a
                    // network only half up also breaks a connection off in
                    // the TLS handshake or mid-read, so for that period no
                    // failure of a background check raises an alert. The
                    // account is checked again when it ends.
                    if (!userInitiated && HoldForSwitchOn(aid)) return;
                    const bool firstReport = syncErrorReported_.insert(aid).second;
                    if (userInitiated || firstReport) {
                        AlertError(window_ ? window_.get() : nullptr,
                                   TrF("New mail could not be fetched for {0}.", who),
                                   FailureDetails(outcome));
                    }
                    return;
                }
                syncErrorReported_.erase(aid);   // recovered: arm the next report
                offline_.Reached(aid);
                // The server answered, so the connection is up: messages that
                // failed to go out are worth another try now.
                if (outboxRetry_.Failures() > 0) outboxRetry_.RetryAt(NowMonotonicSec());
                accountError_.erase(aid);
                if (outcome.stats.serverMessages >= 0)
                    connection_[aid].serverInbox = outcome.stats.serverMessages;
                NoteConnection(aid, ConnectionState::Connected);
                vaultLockReported_ = false;
                // The mail older than what the check brought itself.
                ContinueHistory(aid, "INBOX", outcome.stats.bodiesLeft);
                // ... and the other folders, when they are wanted; a question
                // left without an answer in an earlier run is asked again.
                AskFolderDownload(aid);
                if (const auto pass = folderPass_.find(aid); pass != folderPass_.end())
                    pass->second.failed.clear();
                ContinueFolders(aid);
                if (last) ShowAccountStatus();
                // The senders of the new mail only, and all of them at once:
                // one by one, each was a search of the address book and a
                // commit of its own on the UI thread - after a large sync (a
                // new account, a cache refetched) the window did not answer
                // for tens of seconds on Windows.
                if (contacts_.IsOpen()) {
                    Trace::Stage step("Address book: the senders of " +
                                      std::to_string(arrived->size()) + " new message(s)", 0);
                    // With the newest mail held already: a body an earlier
                    // sync did not get may have come now (the sync fetches
                    // those for the newest 100), and with it the proof of
                    // its sender's domain.
                    std::vector<MessageEnvelope> mail = *arrived;
                    std::vector<MessageEnvelope> newest;
                    store_.ListMessages(aid, "INBOX", kCollectNewest, newest);
                    mail.insert(mail.end(), newest.begin(), newest.end());
                    CollectServices(aid, "INBOX", mail);
                }
                Refresh();   // authoritative, correctly sorted final list
            });
        },
                              // onProgress — runs on the worker thread. Only this
                              // one worker touches progressBuf, so no lock is
                              // needed; each flush hands a fresh batch to the UI.
                              [this, aid, progressBuf, arrived](const MessageEnvelope& m) {
            // Sender icons are not fetched here: a download held the sync
            // for its whole round trip. The list asks for the icons of the
            // rows it paints, and the icon cache's own threads fetch them.
            if (m.folder == "INBOX") arrived->push_back(m);
            feed_.Publish(m);   // the desktop feed learns of new mail as it arrives
            newMail_.Note(m);   // and the notification on screen, when the sync ends
            progressBuf->push_back(m);
            if (progressBuf->size() < 20) return;   // bound UI churn on big syncs
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) { progressBuf->clear(); return; }
            auto batch = std::make_shared<std::vector<MessageEnvelope>>();
            batch->swap(*progressBuf);
            app->PostToUIThread([this, aid, batch]() {
                Trace::Stage trace("New mail into the list (" + std::to_string(batch->size()) + ")", 50);
                statusReceived_ += static_cast<int>(batch->size());
                SetStatus(TrF("Receiving messages… ({0})", std::to_string(statusReceived_)));
                if (aid == selectedAccount_) mailView_.AppendMessages(aid, *batch);
            });
            // The trailing partial batch (< 20) is left for the final Refresh(),
            // which re-queries the store and shows every message anyway.
        },
                              // onFolders - on the worker too: an account just
                              // added has its folders in the tree before its
                              // inbox is fetched, not after.
                              [this, aid]() {
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            app->PostToUIThread([this, aid]() {
                mailView_.FoldersChanged();
                AskFolderDownload(aid);   // connected, and the inbox comes next
            });
        });
        scheduler_.MarkSynced(acc.accountId, now);
    }
}

void UltraMailApp::ConfigureSenderIcons() {
    senderIcons_.SetRoot(cacheDir_ + "/sender-icons");
    senderIcons_.SetNetworkEnabled(prefs_.fetchSenderIcons);
    senderIcons_.SetSiteIconsEnabled(prefs_.fetchSiteIcons);
    // HTTPS GETs, TLS verified, with a short timeout, on the icon cache's own
    // loader threads - never the sync's or the UI's.
    const UltraNetSiteIconFetchers fetchers = UltraNet_SiteIconFetchers("Mozilla/5.0 (compatible; UltraMail)");
    senderIcons_.SetFetcher(fetchers.image);
    senderIcons_.SetPageFetcher(fetchers.page);
    // An icon arrived (on a loader thread): the rows and the reading pane
    // waiting for it show it.
    senderIcons_.SetReadyHandler([this](const std::string& key) {
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, key]() {
            Trace::Stage trace("Sender icon " + key + " arrived: repaint its rows", 50);
            mailView_.IconCached(key);
        });
    });
    mailView_.SetIconCache(&senderIcons_);
    mailView_.SetIconRequester([this](const std::string& key) { senderIcons_.Request(key); });
}

void UltraMailApp::RefreshContactIndex() {
    ContactIndex index;
    if (contacts_.IsOpen()) BuildContactIndex(contacts_, index);
    mailView_.SetContacts(std::move(index));
}

void UltraMailApp::EditSenderContact(const MessageEnvelope& m, bool isNew) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    if (!contacts_.IsOpen()) {
        AlertError(parent, Tr("The address book could not be opened."),
                   contactsError_.empty() ? Tr("UltraMail's contacts database is not available.")
                                          : contactsError_);
        return;
    }
    Contact contact;
    bool found = false;
    if (!isNew) {
        if (UltraDbResult r = contacts_.FindByEmail(m.fromAddr, contact, found); !r) {
            AlertError(parent, Tr("The contact could not be loaded."), DetailLine(r));
            return;
        }
    }
    if (!found) {
        // New - or the index said "known" but the store no longer has it.
        contact = Contact{};
        contact.displayName = DisplayHeader(m.fromName);
        ContactEmail e; e.address = m.fromAddr; e.primary = true;
        contact.emails.push_back(e);
    }
    contactsView_.SetStore(&contacts_);
    contactsView_.EditContact(contact, /*isNew=*/!found, parent, [this](const Contact&) {
        RefreshContactIndex();
        Refresh();   // badges: the sender is (still) in the address book
    }, m.fromAddr);   // the sender's address, whichever of the contact's it is
}

void UltraMailApp::AddSenderToContactGroup(const MessageEnvelope& m,
                                           const ContactPlace& place) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    if (!contacts_.IsOpen() || m.fromAddr.empty()) return;
    Contact contact;
    bool found = false;
    UltraDbResult r = contacts_.FindByEmail(m.fromAddr, contact, found);
    if (r && found) {
        r = place.isGroup ? contacts_.MoveToGroup(contact.id, place.group)
                          : contacts_.MoveToSection(contact.id, place.section);
    } else if (r) {
        // New: the sender's name and address, filed where asked.
        contact = Contact{};
        contact.displayName = DisplayHeader(m.fromName);
        if (contact.displayName.empty()) contact.displayName = m.fromAddr;
        if (place.isGroup) contact.group = place.group;
        else               contact.section = place.section;
        ContactEmail e; e.address = m.fromAddr; e.primary = true;
        contact.emails.push_back(e);
        r = contacts_.Save(contact);
    }
    if (!r) {
        AlertError(parent, TrF("{0} could not be added to {1}.", m.fromAddr, place.Title()),
                   DetailLine(r));
        return;
    }
    SetStatus(found ? TrF("{0} moved to {1}", m.fromAddr, place.Title())
                    : TrF("{0} added to {1}", m.fromAddr, place.Title()));
    contactsView_.Refresh();   // no-op unless the Contacts window is open
    Refresh();                 // re-reads the address book: the sender's badge
}

void UltraMailApp::OpenContacts() {
    if (!contacts_.IsOpen()) {
        AlertError(window_ ? window_.get() : nullptr,
                   Tr("The address book could not be opened."),
                   contactsError_.empty()
                       ? Tr("UltraMail's contacts database is not available.")
                       : contactsError_);
        return;
    }
    // One Contacts window: asking again brings the open one forward instead of
    // building a second panel over the same ContactsView.
    if (contactsWindow_) {
        contactsWindow_->RaiseAndFocus();
        return;
    }
    WindowConfig cfg;
    cfg.title  = Tr("Contacts");
    cfg.width  = 720;
    cfg.height = 520;
    cfg.backgroundColor = Theme::PageBackground();
    auto win = CreateWindow(cfg);
    // Over the window it was opened from, on that window's monitor
    if (win) win->CenterOnActiveWindow();
    Theme::SetFill(win, Theme::PageBackground);
    GuardQuitDuringTransfers(win);

    contactsView_.SetStore(&contacts_);
    contactsView_.onChanged = [this]() { RefreshContactIndex(); Refresh(); };
    // Who the user writes to (the Sent folders), for "Remove collected
    // contacts…": read when asked, so it is as current as the mail.
    contactsView_.writtenTo = [this]() {
        std::map<std::string, double> written;
        store_.WeighSentRecipients(written, static_cast<int64_t>(std::time(nullptr)));
        return written;
    };
    win->AddChild(contactsView_.Build());
    contactsView_.Resize(static_cast<float>(cfg.width), static_cast<float>(cfg.height));
    win->onWindowResize = [this](int cw, int ch) {
        contactsView_.Resize(static_cast<float>(cw), static_cast<float>(ch));
    };
    // Closed (by any means): drop the panel and the window, after the close
    // has finished with them, so the next Contacts opens a fresh one.
    win->onWindowClosed = [this]() {
        contactsView_.Release();
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        auto drop = [this]() { contactsWindow_.reset(); };
        if (app) app->PostToUIThread(drop); else drop();
    };
    contactsWindow_ = win;
    win->Show();
}

void UltraMailApp::OpenOutbox() {
    if (!outbox_.IsOpen()) {
        AlertError(window_ ? window_.get() : nullptr, Tr("The outbox could not be opened."),
                   outboxError_.empty() ? Tr("UltraMail's outbox database is not available.")
                                        : outboxError_);
        return;
    }
    if (outboxWindow_) {
        outboxWindow_->RaiseAndFocus();
        return;
    }
    WindowConfig cfg;
    cfg.title  = Tr("Outbox");
    cfg.width  = 760;
    cfg.height = 380;
    cfg.backgroundColor = Theme::PageBackground();
    auto win = CreateWindow(cfg);
    // Over the window it was opened from, on that window's monitor
    if (win) win->CenterOnActiveWindow();
    Theme::SetFill(win, Theme::PageBackground);
    GuardQuitDuringTransfers(win);
    UltraCanvasWindow* raw = win.get();

    outboxView_.onSendNow = [this]() {
        std::vector<OutboxItem> pending;
        outbox_.ListPending(pending);
        for (const auto& item : pending) {
            if (outbox_.IsHeld(item.id)) continue;
            RetryOutbox(item.draft.fromAddr);
            return;
        }
    };
    outboxView_.onEdit   = [this](int64_t id) { EditFromOutbox(id); };
    outboxView_.onDelete = [this](int64_t id) { ConfirmDeleteFromOutbox(id); };
    outboxView_.onClose  = [raw]() { raw->Close(); };
    win->AddChild(outboxView_.Build());
    outboxView_.Resize(static_cast<float>(cfg.width), static_cast<float>(cfg.height));
    win->onWindowResize = [this](int cw, int ch) {
        outboxView_.Resize(static_cast<float>(cw), static_cast<float>(ch));
    };
    // Closed (by any means): drop the panel and the window after the close
    // has finished with them, so the next Outbox opens a fresh one.
    win->onWindowClosed = [this]() {
        outboxView_.Release();
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        auto drop = [this]() { outboxWindow_.reset(); };
        if (app) app->PostToUIThread(drop); else drop();
    };
    outboxWindow_ = win;
    RefreshOutbox();
    win->Show();
}

void UltraMailApp::RefreshOutbox() {
    std::vector<OutboxItem> pending;
    if (outbox_.IsOpen()) outbox_.ListPending(pending);
    if (outboxButton_) {
        outboxButton_->SetText(TrF("Outbox ({0})", std::to_string(pending.size())));
        outboxButton_->SetVisible(!pending.empty());
    }
    if (outboxWindow_) {
        std::set<int64_t> held;
        for (const auto& item : pending) if (outbox_.IsHeld(item.id)) held.insert(item.id);
        outboxView_.SetItems(pending, outboxFlushInFlight_, held);
    }
}

void UltraMailApp::ConfirmDeleteFromOutbox(int64_t id) {
    std::vector<OutboxItem> pending;
    outbox_.ListPending(pending);
    const OutboxItem* item = nullptr;
    for (const auto& p : pending) if (p.id == id) item = &p;
    if (!item) { RefreshOutbox(); return; }   // sent meanwhile
    std::string to;
    for (const auto& list : {item->draft.to, item->draft.cc, item->draft.bcc})
        for (const auto& a : list) to += (to.empty() ? "" : ", ") + a;
    const std::string subject = item->draft.subject.empty() ? Tr("(no subject)") : item->draft.subject;
    const std::string where = item->HasDraftCopy()
        ? " " + TrF("Its copy in {0} is deleted too.", item->draftsFolder) : std::string();
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete \"{0}\" to {1}? It will not be sent.", subject, to) + where,
        Tr("Delete message"),
        [this, id](bool confirmed) {
            if (!confirmed) return;
            // The Drafts copy is deleted on the server: that needs the sign-in.
            // Queued behind a send that is running now: it may be sending
            // this very message, and says so if it did.
            EnsureVaultUnlocked([this, id]() { DeleteFromOutbox(id, /*quiet=*/false); });
        },
        outboxWindow_ ? outboxWindow_.get()
                      : (window_ ? static_cast<UltraCanvas::UltraCanvasWindowBase*>(window_.get())
                                 : nullptr));
}

void UltraMailApp::DeleteFromOutbox(int64_t id, bool quiet) {
    auto result = std::make_shared<UltraDbResult>(UltraDbResult::Ok());
    auto outcome = std::make_shared<Outbox::DeleteOutcome>(Outbox::DeleteOutcome::Deleted);
    outboxDeleting_.insert(id);
    RunOutboxJob(
        [id, result, outcome](Outbox& ob, const ServerCopies* copies) {
            *result = ob.DeleteMessage(id, copies, outcome.get());
        },
        Tr("Deleting from the outbox…"),
        [this, id, quiet, result, outcome]() {
            outbox_.SetHeld(id, false);
            outboxDeleting_.erase(id);
            UltraCanvas::UltraCanvasWindowBase* parent =
                outboxWindow_ ? outboxWindow_.get() : (window_ ? window_.get() : nullptr);
            if (!*result) {
                AlertError(parent, Tr("The message could not be deleted from the outbox."),
                           DetailLine(*result));
                return;
            }
            // Nothing left to do: the automatic retries end. A Drafts copy
            // still on the server: a pass comes back for it.
            if (OutboxPending() - outbox_.HeldCount() <= 0 && OutboxWithdrawn() == 0)
                outboxRetry_.Succeeded();
            else if (!outboxRetry_.Scheduled())
                outboxRetry_.Failed(NowMonotonicSec());
            if (quiet) return;
            if (*outcome == Outbox::DeleteOutcome::AlreadyGone)
                AlertSuccess(parent, Tr("This message had been sent before it could be deleted."));
            else if (*outcome == Outbox::DeleteOutcome::CopyLeftForLater)
                AlertSuccess(parent, Tr("The message was deleted from the outbox and will not be sent."),
                             Tr("Its copy in the Drafts folder could not be deleted yet - the "
                             "server could not be reached. UltraMail deletes it the next time "
                             "it does."));
        });
}

void UltraMailApp::WhenOutboxIdle(std::function<void()> action) {
    if (!outboxFlushInFlight_) { action(); return; }
    whenOutboxIdle_.push_back(std::move(action));
}

void UltraMailApp::EditFromOutbox(int64_t id) {
    // Already open for correcting: that window, not a second one.
    for (const auto& s : composers_) {
        if (s.editsOutboxId != id) continue;
        s.window->RaiseAndFocus();
        return;
    }
    UltraCanvas::UltraCanvasWindowBase* parent =
        outboxWindow_ ? outboxWindow_.get() : (window_ ? window_.get() : nullptr);
    if (outboxFlushInFlight_) {
        // A send is running, maybe of this very message: the window opens
        // once it has finished (or says the message has gone out).
        if (outboxWindow_)
            outboxView_.SetNote(Tr("The message opens for correcting once the current attempt "
                                   "to send has finished."));
        WhenOutboxIdle([this, id]() { EditFromOutbox(id); });
        return;
    }
    std::vector<OutboxItem> pending;
    outbox_.ListPending(pending);
    for (const auto& item : pending) {
        if (item.id != id) continue;
        // Held from now on: no pass sends the old version while it is corrected.
        outbox_.SetHeld(id, true);
        Draft draft = item.draft;
        draft.messageId.clear();   // the corrected message is a new one
        MakeRichEdit(draft);       // an HTML message opens formatted
        OpenComposer(draft, id);
        RefreshOutbox();
        return;
    }
    AlertSuccess(parent, Tr("This message has been sent meanwhile."));
    RefreshOutbox();
}

AccountHoldings UltraMailApp::Holdings() { return { store_, drafts_, outbox_, vault_, mailDir_ }; }

void UltraMailApp::VaultOpened() {
    MigrateCloudSecrets();
    // No mail check has run yet that could write something back: each needs
    // the vault.
    for (const std::string& left : FinishAccountRemovals(Holdings()))
        Trace::Line("Of a removed account there is still: " + left);
}

// Earlier releases kept the cloud account secrets in obfuscated files under
// <data dir>/cloud-vault (UltraCloud's old FileSecretStore). They belong in
// the mail vault; carry them across once it is open and drop the files.
void UltraMailApp::MigrateCloudSecrets() {
    if (!cloudSecrets_ || !vault_.IsUnlocked() || dataDir_.empty()) return;
    std::vector<UltraCloud::Account> known;
    cloudAccounts_->List(known);
    UltraCloud::MigrateLegacyFileSecrets(dataDir_ + "/cloud-vault", known, *cloudSecrets_);
}

void UltraMailApp::SeedDemoContacts() {
    std::vector<SectionCount> counts;
    if (contacts_.GetSectionCounts(counts)) {
        int total = 0;
        for (auto& c : counts) total += c.count;
        // Contacts filed in the user's own groups count too.
        std::vector<GroupCount> groups;
        if (contacts_.ListGroups(groups))
            for (auto& g : groups) total += g.count;
        if (total > 0) return;   // already seeded
    }
    auto add = [&](const std::string& name, ContactSection section,
                   const std::string& email, const std::string& phone,
                   const std::string& org) {
        Contact c; c.displayName = name; c.section = section; c.organization = org;
        if (!email.empty()) { ContactEmail e; e.address = email; e.primary = true; c.emails.push_back(e); }
        if (!phone.empty()) { ContactPhone p; p.number = phone; p.label = "mobile"; c.phones.push_back(p); }
        contacts_.Save(c);
    };
    add("Mum",          ContactSection::Family,   "mum@example.com",   "+49 170 1112222", "");
    add("Brother Tom",  ContactSection::Family,   "tom@example.com",   "+49 151 3334444", "");
    add("Anna Schmidt", ContactSection::Friends,  "anna@example.com",  "+49 160 5556666", "");
    add("Max Weber",    ContactSection::Friends,  "max@example.com",   "",                "");
    add("Carol Boss",   ContactSection::Work,     "carol@acme.com",    "+49 30 1234567",  "Acme GmbH");
    add("IT Helpdesk",  ContactSection::Work,     "help@acme.com",     "",                "Acme GmbH");
    add("Chess Club",   ContactSection::Leisure,  "info@chessclub.org","",                "");
    add("Plumber",      ContactSection::Services, "service@plumb.example", "+49 40 7654321", "Plumb & Co");
    add("Electricity",  ContactSection::Services, "billing@power.example", "",             "PowerCo");
}

void UltraMailApp::ImportMessages() {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    if (selectedAccount_.empty()) {
        AlertError(parent, Tr("There is no account to import into."), Tr("Add an account first."));
        return;
    }
    const std::string accountId = selectedAccount_;
    std::string folder = mailView_.CurrentFolder();
    if (folder.empty() || mailView_.CurrentFolderIsLocal()) folder = "INBOX";

    UltraCanvas::FileDialogOptions options;
    options.title = TrF("Import messages into {0}", FolderLabel(accountId, folder));
    options.parentWindow = parent;
    options.filters = { UltraCanvas::FileFilter(Tr("E-mail messages (.eml, .emlx, Outlook .msg)"),
                                                ImportableMessageExtensions()) };
    UltraCanvas::UltraCanvasFileLoader::OpenMultipleFilesDialog(
        options, [this, accountId, folder](UltraCanvas::DialogResult result, const std::vector<std::string>& paths) {
            if (result != UltraCanvas::DialogResult::OK || paths.empty()) return;
            ImportMessageFiles(accountId, folder, paths);
        });
}

void UltraMailApp::ImportMessageFiles(const std::string& accountId, const std::string& folder,
                                      const std::vector<std::string>& paths) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    // The account's server, sign-in and plug-in - the ones its Drafts and
    // Sent copies go through - taken here, on the UI thread.
    auto copies = std::make_shared<ServerCopies>(MakeServerCopies());
    if (!copies->imap || !copies->prepare) {
        AlertError(parent, Tr("The messages could not be imported."), Tr("No mail plug-in is loaded."));
        return;
    }
    const std::string label = FolderLabel(accountId, folder);
    SetStatus(TrF(TrN("Importing {n} message into {0}…", "Importing {n} messages into {0}…",
                      static_cast<int64_t>(paths.size())), label));
    StartWorker([this, copies, accountId, folder, paths, label, parent]() {
        int imported = 0;
        std::vector<std::string> failures;
        ServerFolders where;
        const UltraNetResult ready = copies->prepare(accountId, where);
        for (const auto& path : paths) {
            const std::string name = PathToUtf8(PathFromUtf8(path).filename());
            if (!ready) { failures.push_back(name + ": " + FriendlyMessage(ready)); continue; }
            // Read through the file loader, as every file the user picks is.
            auto loaded = UltraCanvas::UltraCanvasFileLoader::LoadFile(path, /*autoDecompress=*/false);
            if (!loaded.success) { failures.push_back(name + ": " + loaded.error); continue; }
            std::string raw, why;
            if (!MessageFileToRfc822(name, loaded.bytes, raw, why)) { failures.push_back(name + ": " + why); continue; }
            // Uploaded as read: it was read where it came from.
            const UltraNetResult added = copies->MailboxFor(where).AppendMessage(
                where.serverUrl, folder, raw, UltraNetMailFlags::Seen, where.options);
            if (added) ++imported;
            else failures.push_back(name + ": " + FriendlyMessage(added));
        }
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, accountId, folder, label, parent, imported, failures]() {
            if (imported > 0) {
                SetStatus(TrF(TrN("{n} message imported into {0}", "{n} messages imported into {0}",
                                  imported), label));
                // The folder's next sync brings them into the list.
                SyncFolder(accountId, folder, FolderFetch::Asked);
            } else {
                SetStatus("");
            }
            if (!failures.empty()) {
                std::string details;
                for (const auto& f : failures) details += (details.empty() ? "" : "\n") + f;
                AlertError(parent,
                           TrN("A message could not be imported.", "{n} messages could not be imported.",
                               static_cast<long long>(failures.size())),
                           details);
            }
        });
    });
}

void UltraMailApp::OpenAttachment(const Attachment& attachment) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    // Someone's OpenPGP public key (application/pgp-keys, or a .asc that
    // holds one): offered to GnuPG, where encrypting to them looks for it.
    const std::string text(attachment.data.begin(), attachment.data.end());
    const bool isKey = text.find("-----BEGIN PGP PUBLIC KEY BLOCK-----") != std::string::npos &&
                       (ToLowerCase(attachment.mediaType) == "application/pgp-keys" ||
                        ToLowerCase(attachment.filename).find(".asc") != std::string::npos ||
                        ToLowerCase(attachment.filename).find(".gpg") != std::string::npos ||
                        ToLowerCase(attachment.filename).find(".pgp") != std::string::npos);
    if (isKey && OpenPgpAvailable()) {
        UltraCanvasDialogManager::ShowConfirmation(
            TrF("\"{0}\" is an OpenPGP public key. Add it to your GnuPG keyring, so "
                "mail to its owner can be encrypted? Compare its fingerprint with them before you rely on it.",
                attachment.filename),
            Tr("Import OpenPGP key"),
            [this, text, parent](bool confirmed) {
                if (!confirmed) return;
                std::string error;
                const int imported = ImportOpenPgpKeys(text, error);
                if (imported > 0)
                    AlertSuccess(parent, TrN("The key is in your GnuPG keyring.", "{n} keys are in your GnuPG keyring.", imported));
                else
                    AlertError(parent, Tr("The key could not be imported."), error);
            },
            parent);
        return;
    }

    // A program, script, installer, shortcut or disk image would run if it
    // were opened - the commonest way mail carries malware. It is never
    // opened from here, not even written to the cache; it can be saved and
    // looked at on purpose. Its own name decides, and so does the name the
    // cache would give it (an unnamed part gets one from its media type).
    const std::string cacheName = AttachmentCache::SanitizeFilename(attachment.filename, attachment.mediaType);
    if (UltraCanvas::FileAssociations::RunsCodeWhenOpened(attachment.filename) ||
        UltraCanvas::FileAssociations::RunsCodeWhenOpened(cacheName)) {
        const std::string name = attachment.filename.empty() ? cacheName : attachment.filename;
        UltraCanvasAlert::Confirm(
            TrF("\"{0}\" is a program or a script, which would run if it were opened. "
                "UltraMail does not open it.", name) + "\n\n" + Tr("Would you like to save it instead?"),
            Tr("Open attachment"),
            [this, attachment](bool save) { if (save) SaveAttachment(attachment); },
            parent);
        return;
    }

    AttachmentCache cache(attachmentDir_);
    const std::string path = cache.Write(attachment);
    if (path.empty()) {
        AlertError(parent,
                   Tr("The attachment could not be opened."),
                   TrF("\"{0}\" could not be written to the attachment cache in {1}. "
                       "Check that the folder exists and is writable.",
                       attachment.filename.empty() ? Tr("(unnamed)") : attachment.filename, attachmentDir_));
        return;
    }

    // Show it in UltraCanvas's own media viewer when it knows the kind: no
    // other application needed, and it looks the same on every platform.
    if (UltraCanvas::UltraCanvasMediaViewer::IsSupportedMedia(path)) {
        if (!attachmentViewer_)
            attachmentViewer_ = std::make_unique<UltraCanvas::UltraCanvasMediaViewerWindow>();
        UltraCanvas::MediaViewerWindowOptions options;
        options.title = attachment.filename.empty() ? Tr("Attachment")
                                                    : attachment.filename;
        // The cache folder holds every attachment ever opened: show this one only.
        options.browseFolder = false;
        if (attachmentViewer_->Show(path, parent, options)) return;
    }

    // Anything else goes to the operating system's default application — the
    // same behaviour as double-clicking it in a file manager. When nothing is
    // associated with the type, offer to save it instead.
    if (UltraCanvas::FileAssociations::HasDefaultApplication(path)) {
        std::string err;
        if (!UltraCanvas::FileAssociations::OpenWithDefaultApplication({path}, err)) {
            AlertError(parent, Tr("The attachment could not be opened."),
                       err.empty() ? TrF("The system could not open {0}.", path) : err);
        }
        return;
    }

    UltraCanvasAlert::Confirm(
        (attachment.filename.empty()
             ? Tr("There is no application associated with this attachment.")
             : TrF("There is no application associated with \"{0}\".", attachment.filename))
            + "\n\n" + Tr("Would you like to save it instead?"),
        Tr("Open attachment"),
        [this, attachment](bool save) { if (save) SaveAttachment(attachment); },
        parent);
}

void UltraMailApp::SaveAttachment(const Attachment& attachment) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const std::string suggested =
        AttachmentCache::SanitizeFilename(attachment.filename, attachment.mediaType);
    const std::string name = attachment.filename.empty() ? Tr("The attachment")
                                                         : Quoted(attachment.filename);

    // Let the user choose where it goes, through the framework's file dialog.
    UltraCanvas::FileDialogOptions opts;
    opts.SetTitle(Tr("Save attachment as…"))
        .SetInitialDirectory(DefaultSaveDirectory())
        .SetDefaultFileName(suggested)
        .SetParentWindow(parent);
    // Offer the attachment's own type first, then an unrestricted choice.
    if (const std::string ext = PathToUtf8(PathFromUtf8(suggested).extension());
        ext.size() > 1)
        opts.AddFilter(attachment.mediaType.empty() ? ("*" + ext) : attachment.mediaType,
                       ext.substr(1));
    opts.AddFilter(Tr("All files"), "*");

    const std::string cacheDir = attachmentDir_;
    UltraCanvas::UltraCanvasFileLoader::SaveFileDialog(
        opts,
        [attachment, cacheDir, parent, name](UltraCanvas::DialogResult result,
                                             const std::string& destPath) {
            if (result != UltraCanvas::DialogResult::OK || destPath.empty())
                return;   // the user cancelled — nothing to report
            AttachmentCache cache(cacheDir);
            if (cache.SaveAs(attachment, destPath)) {
                UltraCanvas::UltraCanvasFileLoader::NotifyRecentFile(destPath);
                AlertSuccess(parent, TrF("{0} was saved.", name), destPath);
            } else {
                AlertError(parent, TrF("{0} could not be saved.", name),
                           TrF("It could not be written to {0}. Check that the folder exists and is writable.",
                               destPath));
            }
        });
}

std::string UltraMailApp::DefaultSaveDirectory() {
    // The user's Downloads folder when it exists, else their home, else the
    // working directory — the same order a browser's save dialog uses. The
    // Downloads folder as the platform names it (on Windows the known folder,
    // wherever it was moved or redirected to), the home from HOME or, on
    // Windows, where HOME is not set, USERPROFILE - all as UTF-8. Reading
    // HOME alone, narrowly, found neither on Windows.
    for (const UserFolderInfo& folder : GetWellKnownUserFolders())
        if (folder.kind == UserFolderKind::Downloads) return folder.path;
    if (const std::string home = DataFolderHome(); !home.empty()) return home;
    return ".";
}

void UltraMailApp::Refresh() {
    // Runs after every mail check too: quiet unless it was slow, and then
    // with its steps.
    Trace::Stage trace("Refresh", 50);
    std::optional<Trace::Stage> step;
    step.emplace("Accounts", 0);
    LoadAccounts();
    step.emplace("Count every account's mail (unread, today, waiting for reply)", 0);
    store_.GetAccountStatus(status_);
    step.reset();
    for (const auto& a : accounts_) feed_.SetAccount(a.accountId, a.email, a.displayName);

    // Keep the selection on an existing account (default: the first one).
    bool selectedExists = false;
    for (const auto& a : accounts_) if (a.accountId == selectedAccount_) selectedExists = true;
    if (!selectedExists) selectedAccount_ = accounts_.empty() ? "" : accounts_.front().accountId;

    // The badge's colours come from the address book, which the auto-collector
    // and the contact manager both write to — so re-read it here, where every
    // path that can have changed it ends up.
    step.emplace("Read the address book (sender badges)", 0);
    RefreshContactIndex();

    step.emplace("Account bar", 0);
    accountBar_.Rebuild(accounts_, status_, selectedAccount_);
    step.emplace("Connection indicator", 0);
    UpdateConnectionIndicator();   // follows the selection settled above
    step.emplace("Mail view: folder tree and list of " + selectedAccount_, 0);
    mailView_.SetAccounts(accounts_);
    mailView_.ShowAccount(selectedAccount_);
    step.emplace("Unread count for the desktop", 0);
    PublishUnreadNotice();
    step.reset();

    // No account yet → only the start page; otherwise only the account view.
    const bool firstRun = accounts_.empty();
    if (firstRun) EnsureStartPage();
    if (auto page = startPage_.Container()) page->SetVisible(firstRun);
    if (accountView_) accountView_->SetVisible(!firstRun);
}

void UltraMailApp::EnsureStartPage() {
    if (startPage_.Container() || !window_) return;
    Trace::Stage step("Start page", 0);
    // Start page — the only thing on screen until the first account exists:
    // logo, app title and the "Add email account" button.
    auto start = startPage_.Build();
    startPage_.onAddAccount = [this]() { HandleAddAccount(); };
    startPage_.onSettings   = [this]() { OpenSettings(); };
    window_->AddChild(start);
    startPage_.Resize(static_cast<float>(window_->GetWidth()), static_cast<float>(window_->GetHeight()));
}

// The desktop's mail icon shows the unread total as a badge. It reads the
// notice UltraCanvasDesktopShell keeps (one small file per application), so
// the desktop never links UltraMail and UltraMail never knows the desktop.
void UltraMailApp::PublishUnreadNotice() {
    int unread = 0;
    int today = 0;
    for (const auto& st : status_) {
        unread += st.unread;
        today += st.unreadToday;
    }
    std::string text = TrNC("mail", "{n} unread", "{n} unread", unread);
    if (today > 0) text += ", " + TrNC("mail", "{n} today", "{n} today", today);
    UltraCanvasDesktopShell::PublishNotice("UltraMail", unread, text);
}

void UltraMailApp::BeginNewMail(const std::string& accountId) {
    // Unreadable: treated as empty, which announces nothing rather than the
    // whole inbox.
    int64_t inboxMaxUid = 0;
    if (!store_.GetMaxUid(accountId, "INBOX", inboxMaxUid)) inboxMaxUid = 0;
    newMail_.Begin(accountId, inboxMaxUid);
}

void UltraMailApp::AnnounceNewMail(const std::string& accountId, const SyncOutcome& outcome) {
    // A cache reset fetched the inbox again from scratch: what it stored is
    // the mailbox, not news.
    NewMailSummary summary = newMail_.Finish(accountId, !outcome.stats.cacheReset);
    if (summary.count <= 0 || !prefs_.notifyNewMail) return;
    for (auto& m : summary.latest) {
        m.fromName = DisplayHeader(m.fromName);
        m.subject  = DisplayHeader(m.subject);
    }
    // With several accounts the notification says which one.
    std::string accountLabel;
    if (accounts_.size() > 1) {
        accountLabel = accountId;
        for (const auto& a : accounts_)
            if (a.accountId == accountId && !a.email.empty()) accountLabel = a.email;
    }
    const NewMailText text = FormatNewMail(summary, accountLabel);
    MailNotification notification;
    notification.accountId = accountId;
    notification.summary   = text.summary;
    notification.body      = text.body;
    notification.iconPath  =
        UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/UltraMail.png");
    NotificationTarget target;
    target.accountId = accountId;
    if (summary.count == 1 && !summary.latest.empty()) {
        target.folder = summary.latest.front().folder;
        target.uid    = summary.latest.front().uid;
    }
    notification.launch = NewMailLaunch(target);
    // Posted from a worker: the publisher may be connecting to the bus (or
    // hosting its broker) for a sync worker right now, and the window must
    // not wait for that.
    StartWorker([this, notification, target]() {
        const std::string id = feed_.Notify(notification);
        if (id.empty()) return;   // no bus: the account bar's counts still say it
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, id, target]() {
            notificationTargets_[id] = target;
            // Bus ids sort by time: the oldest go once enough have piled up.
            while (notificationTargets_.size() > 50) notificationTargets_.erase(notificationTargets_.begin());
        });
    });
}

void UltraMailApp::OpenFromNotification(const std::string& notificationId) {
    auto it = notificationTargets_.find(notificationId);
    if (it == notificationTargets_.end()) return;
    const NotificationTarget target = it->second;
    notificationTargets_.erase(it);
    OpenNotificationTarget(target);
}

void UltraMailApp::OpenFromActivation(const UltraCanvas::NotificationActivation& click) {
    NotificationTarget target;
    if (ParseNewMailLaunch(click.launch, target)) {
        notificationTargets_.erase(click.notificationId);
        OpenNotificationTarget(target);
        return;
    }
    if (notificationTargets_.count(click.notificationId)) {
        OpenFromNotification(click.notificationId);
        return;
    }
    // A notification of an older UltraMail, without a launch string: the
    // window at least.
    if (window_) {
        if (window_->IsMinimized()) window_->Restore();
        window_->RaiseAndFocus();
    }
}

void UltraMailApp::OpenNotificationTarget(const NewMailTarget& target) {
    const auto now = std::chrono::steady_clock::now();
    if (target == lastOpenedTarget_ && now - lastOpenedAt_ < std::chrono::seconds(5)) return;
    lastOpenedTarget_ = target;
    lastOpenedAt_ = now;
    if (window_) {
        if (window_->IsMinimized()) window_->Restore();
        window_->RaiseAndFocus();
    }
    // The account may have been removed since.
    const bool known = std::any_of(accounts_.begin(), accounts_.end(),
                                   [&](const Account& a) { return a.accountId == target.accountId; });
    if (!known) return;
    if (selectedAccount_ != target.accountId) SwitchToAccount(target.accountId);
    if (target.uid > 0 && mailView_.OpenMessage(target.accountId, target.folder, target.uid)) return;
    mailView_.ShowFolder(target.accountId, "INBOX");
}

void UltraMailApp::EnsureVaultUnlocked(std::function<void()> onUnlocked,
                                       const std::string& errorText) {
    if (vault_.IsUnlocked()) { if (onUnlocked) onUnlocked(); return; }

    // Default path: unlock silently with the local device key (no prompt). This
    // also creates a fresh vault on first run. A vault with a Primary Password
    // (no device key) falls through to the dialog below.
    if (errorText.empty() && vault_.TryAutoUnlock()) {
        VaultOpened();
        if (onUnlocked) onUnlocked();
        return;
    }

    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    // Reaching the dialog means the vault must be opened with its Primary
    // Password; ask the user to recall it (not choose one).
    const bool firstRun = false;

    PassphraseDialog::Show(parent, firstRun, errorText,
        [this, onUnlocked, parent](const std::string& passphrase) {
            switch (vault_.Unlock(passphrase)) {
                case VaultStatus::Ok:
                    // The Primary Password stays the only key: a device key
                    // still beside the vault is a stale one (a change that was
                    // interrupted), and goes.
                    if (!vault_.NeedsPassphrase()) vault_.ForgetDeviceKey();
                    VaultOpened();
                    if (onUnlocked) onUnlocked();
                    return;
                case VaultStatus::WrongPassphrase:
                    // Ask again, with the reason in the dialog itself. The
                    // vault reports a wrong password and a tampered file
                    // identically, so the text covers both without guessing.
                    EnsureVaultUnlocked(onUnlocked,
                        Tr("That Primary Password did not open the vault. If it is "
                               "correct, the vault file may have been altered."));
                    return;
                case VaultStatus::Unavailable:
                    AlertError(parent,
                        Tr("Your mail passwords cannot be unlocked on this build."),
                        Tr("UltraMail encrypts them with UltraCrypt, which needs "
                        "libsodium. This build was made without it, so the "
                        "credential vault cannot be opened."));
                    return;
                case VaultStatus::IoError:
                    AlertError(parent, Tr("The credential vault could not be opened."),
                               TrF("UltraMail could not read or write {0}. Check that the folder exists "
                                   "and is writable.", vault_.VaultPath()));
                    return;
                case VaultStatus::Locked:
                    AlertError(parent, Tr("The credential vault could not be opened."),
                               Tr("The vault reported that it is not open."));
                    return;
            }
        });
}

VaultStatus UltraMailApp::OpenVault(const std::string& dataDir) {
    vault_ = CredentialVault(dataDir + "/vault");
    if (vault_.TryAutoUnlock()) return VaultStatus::Ok;
    const VaultStatus why = vault_.GetLastUnlockStatus();
    Trace::Line("Credential vault not opened with the device key: " +
                CredentialVault::DescribeUnlockStatus(why));
    return why;
}

VaultStatus UltraMailApp::UnlockVault(const std::string& passphrase) {
    const VaultStatus status = vault_.Unlock(passphrase);
    // Opened by the typed password, so a device key beside it is a stale one.
    if (status == VaultStatus::Ok && !vault_.NeedsPassphrase()) vault_.ForgetDeviceKey();
    return status;
}

bool UltraMailApp::HasPrimaryPassword() const { return vault_.NeedsPassphrase(); }

namespace {

// What ChangePassphrase's answer means for the one who asked.
void SayVaultFailure(UltraCanvas::UltraCanvasWindowBase* parent, VaultStatus status,
                     const std::string& what, const std::string& vaultPath) {
    AlertError(parent, what,
               status == VaultStatus::IoError
                   ? TrF("UltraMail could not write {0}. Nothing was changed: the password that opened "
                         "the vault still does.", vaultPath)
                   : TrF("Nothing was changed: {0}.", CredentialVault::DescribeUnlockStatus(status)));
}

} // namespace

void UltraMailApp::SetPrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
    if (!vault_.IsUnlocked() && !vault_.TryAutoUnlock()) {
        SayVaultFailure(parent, vault_.GetLastUnlockStatus(), Tr("The Primary Password could not be set."),
                        vault_.VaultPath());
        if (done) done();
        return;
    }
    PassphrasePrompt prompt;
    prompt.title       = Tr("Set a Primary Password");
    prompt.heading     = Tr("Set a Primary Password");
    prompt.text        = Tr("UltraMail will ask for it at every start. It protects your mail "
                            "passwords and the key your stored mail is encrypted with. It is "
                            "not stored anywhere: forgotten, the mail kept on this computer "
                            "has to be downloaded again and your mail passwords entered again.");
    prompt.fieldLabel  = Tr("New password");
    prompt.placeholder = Tr("Choose a Primary Password");
    prompt.okLabel     = Tr("Set password");
    prompt.okIcon      = "check";
    prompt.confirm     = true;
    prompt.onCancel    = done;
    PassphraseDialog::Show(parent, std::move(prompt), [this, parent, done](const std::string& chosen) {
        const VaultStatus status = vault_.ChangePassphrase("", chosen, /*keepAsDeviceKey=*/false);
        if (status == VaultStatus::Ok) {
            Trace::Line("Primary Password set");
            AlertSuccess(parent, Tr("The Primary Password is set."),
                      Tr("UltraMail asks for it from the next start on."));
        } else {
            SayVaultFailure(parent, status, Tr("The Primary Password could not be set."), vault_.VaultPath());
        }
        if (done) done();
    });
}

void UltraMailApp::ChangePrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
    // The current one first; asked again in place when it is wrong.
    auto askCurrent = std::make_shared<std::function<void(const std::string&)>>();
    *askCurrent = [this, parent, done, askCurrent](const std::string& errorText) {
        PassphrasePrompt prompt;
        prompt.title     = Tr("Change the Primary Password");
        prompt.heading   = Tr("Change the Primary Password");
        prompt.text      = Tr("Enter the Primary Password you use now.");
        prompt.okLabel   = Tr("Next");
        prompt.okIcon    = "unlock";
        prompt.errorText = errorText;
        prompt.onCancel  = [askCurrent, done]() { *askCurrent = nullptr; if (done) done(); };
        PassphraseDialog::Show(parent, std::move(prompt), [this, parent, done, askCurrent](const std::string& current) {
            if (vault_.Unlock(current) != VaultStatus::Ok) {
                (*askCurrent)(Tr("That is not the Primary Password."));
                return;
            }
            *askCurrent = nullptr;
            PassphrasePrompt next;
            next.title       = Tr("Change the Primary Password");
            next.heading     = Tr("Choose the new Primary Password");
            next.text        = Tr("From the next start on UltraMail asks for this one.");
            next.fieldLabel  = Tr("New password");
            next.placeholder = Tr("Choose a Primary Password");
            next.okLabel     = Tr("Change password");
            next.okIcon      = "check";
            next.confirm     = true;
            next.onCancel    = done;
            PassphraseDialog::Show(parent, std::move(next), [this, parent, done, current](const std::string& chosen) {
                const VaultStatus status = vault_.ChangePassphrase(current, chosen, /*keepAsDeviceKey=*/false);
                if (status == VaultStatus::Ok) {
                    Trace::Line("Primary Password changed");
                    AlertSuccess(parent, Tr("The Primary Password is changed."), Tr("UltraMail asks for the new one from the next start on."));
                } else {
                    SayVaultFailure(parent, status, Tr("The Primary Password could not be changed."), vault_.VaultPath());
                }
                if (done) done();
            });
        });
    };
    (*askCurrent)("");
}

void UltraMailApp::RemovePrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
    auto ask = std::make_shared<std::function<void(const std::string&)>>();
    *ask = [this, parent, done, ask](const std::string& errorText) {
        PassphrasePrompt prompt;
        prompt.title     = Tr("Remove the Primary Password");
        prompt.heading   = Tr("Remove the Primary Password");
        prompt.text      = Tr("UltraMail will start without asking. The vault is then opened with "
                              "a key kept beside it, so anyone using this computer account can "
                              "read your mail and your mail passwords. Enter the Primary Password "
                              "to remove it.");
        prompt.okLabel   = Tr("Remove password");
        prompt.okIcon    = "unlock";
        prompt.errorText = errorText;
        prompt.onCancel  = [ask, done]() { *ask = nullptr; if (done) done(); };
        PassphraseDialog::Show(parent, std::move(prompt), [this, parent, done, ask](const std::string& current) {
            const VaultStatus status =
                vault_.ChangePassphrase(current, CredentialVault::NewDeviceKey(), /*keepAsDeviceKey=*/true);
            if (status == VaultStatus::WrongPassphrase) {
                (*ask)(Tr("That is not the Primary Password."));
                return;
            }
            *ask = nullptr;
            if (status == VaultStatus::Ok) {
                Trace::Line("Primary Password removed");
                AlertSuccess(parent, Tr("The Primary Password is removed."), Tr("UltraMail starts without asking for it."));
            } else {
                SayVaultFailure(parent, status, Tr("The Primary Password could not be removed."), vault_.VaultPath());
            }
            if (done) done();
        });
    };
    (*ask)("");
}

void UltraMailApp::HandleAddAccount() {
    FinishStartup();
    AccountWizard::Show(window_.get(),
        [this](const AccountDraft& draft) { HandleWizardSubmit(draft); });
}

void UltraMailApp::ForgetDownloadedMail(const std::string& accountId) {
    // A sync still running against the old server may write a few rows after
    // this; the next sync's checks (UIDNEXT, the reconcile with the server's
    // list) drop them again.
    StopHistory(accountId);
    store_.ClearAccountMail(accountId);
    std::error_code ec;
    std::filesystem::remove_all(PathFromUtf8(mailDir_) / PathFromUtf8(accountId), ec);
    // Folders of the old mailbox are no longer "fetched a moment ago".
    const std::string prefix = accountId + "\n";
    for (auto it = folderSyncedAt_.begin(); it != folderSyncedAt_.end();)
        it = it->first.rfind(prefix, 0) == 0 ? folderSyncedAt_.erase(it) : std::next(it);
    connection_[accountId].serverInbox = -1;
}

void UltraMailApp::HandleDeleteAccount(const std::string& accountId) {
    const std::string email = EmailForAccount(accountId);
    if (email.empty()) return;   // already gone / unknown id

    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    int kept = 0, waiting = 0;
    drafts_.Count(accountId, kept);
    outbox_.PendingCount(accountId, waiting);
    UltraCanvasAlert::Confirm(
        TrF("Remove {0}?", email) + "\n\n"
        + Tr("This deletes the mail downloaded to this "
             "computer for the account. Mail on the server is not affected.")
        // Nowhere else, unlike the mail: said before it is gone.
        + (kept > 0 ? "\n\n" + Tr("Its drafts kept on this computer are deleted as well.") : std::string())
        + (waiting > 0 ? "\n\n" + Tr("Its messages waiting in the outbox are deleted as well and will not be sent.")
                       : std::string()),
        Tr("Remove account"),
        [this, accountId, email, parent](bool confirmed) {
            if (!confirmed) return;

            // Stop future background syncs for the account first. An in-flight
            // sync worker (syncsInFlight_) still holds valid workerStore_/mailDir_
            // references; at worst it re-inserts a few rows after this, which
            // the next start deletes (VaultOpened) — acceptable here.
            scheduler_.Remove(accountId);
            StopHistory(accountId);
            offline_.Reached(accountId);   // and its held-back network failure
            connection_.erase(accountId);
            accountError_.erase(accountId);

            // Its mail, drafts, outbox messages, message files and everything
            // the vault holds for it. What cannot go now (a locked vault)
            // goes the next time the vault opens.
            const AccountRemoval removal = RemoveAccountData(Holdings(), accountId);
            if (!removal.result) {
                AlertError(parent, Tr("The account could not be removed."), DetailLine(removal.result));
                return;
            }
            for (const std::string& left : removal.left)
                Trace::Line("Of the removed account " + accountId + " there is still: " + left);

            // Nothing waits any more: the automatic retries end.
            if (OutboxPending() - outbox_.HeldCount() <= 0 && OutboxWithdrawn() == 0) outboxRetry_.Succeeded();
            RefreshOutbox();

            // Its place in the account bar: the id is made from the address.
            if (std::erase(prefs_.accountOrder, accountId) > 0) prefs_.Save(prefsPath_);

            // Drop the selection; Refresh() re-selects the first account left.
            if (selectedAccount_ == accountId) selectedAccount_.clear();
            Refresh();
            ShowAccountStatus();   // of the account on screen now, not of the removed one

            AlertSuccess(parent, TrF("{0} was removed.", email));
        },
        parent);
}

void UltraMailApp::HandleWizardSubmit(const AccountDraft& draft) {
    // 1. The provider table answers instantly for the well-known providers.
    DiscoveryResult disc = AutoDiscovery::FromPresets(draft.email);
    if (disc.found) { CompleteAccountSetup(draft, disc); return; }

    // 2. Adding an address again keeps the servers it already has (found by
    //    autoconfig or entered by hand the first time).
    for (const auto& a : accounts_) {
        if (a.email == draft.email && a.HasServers()) {
            CompleteAccountSetup(draft, SettingsFor(a));
            return;
        }
    }

    // 3. Ask the network, then the user.
    LookupServerSettings(draft);
}

void UltraMailApp::LookupServerSettings(const AccountDraft& draft) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const std::string domain = EmailDomain(draft.email);

    // The lookup is a few HTTPS requests; Cancel just drops the answer.
    auto cancelled = std::make_shared<std::atomic<bool>>(false);
    std::weak_ptr<UltraCanvasModalDialog> waiting = WaitDialog::Show(parent,
        Tr("Looking up server settings"),
        TrF("UltraMail is asking {0} and the Thunderbird provider database "
            "for the mail servers of {1}…", domain, draft.email),
        [cancelled]() { cancelled->store(true); }, "server");

    StartWorker([this, draft, parent, cancelled, waiting]() {
        AutoDiscovery discovery;
        DiscoveryResult found = discovery.Discover(draft.email);

        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, draft, parent, cancelled, waiting, found]() {
            if (cancelled->load()) return;
            WaitDialog::Close(waiting);
            if (found.found) { CompleteAccountSetup(draft, found); return; }

            // Nothing published for the domain: the manual page, seeded with
            // the conventional host names so most of it is already right. The
            // password typed in the wizard prefills an editable Password field
            // on the page, so a wrong one can be fixed in place instead of
            // leaving the user stuck on a failed sign-in; the check runs with
            // whatever the field holds before the page closes.
            ServerSettingsDialog::AccountFields fields;
            fields.acceptsPassword = true;
            fields.askPassword     = true;
            fields.initialPassword = draft.password;
            ServerSettingsDialog::Verifier verify = LoginVerifier(
                [](const ServerSettingsDialog::Result& candidate,
                   const std::string& username, UltraNetCredentials& c) {
                    c.type = UltraNetAuthType::Basic;
                    c.username = username;
                    c.password = candidate.newPassword;
                    return UltraNetResult::Ok();
                });
            ServerSettingsDialog::Show(parent, draft.email,
                TrF("No mail settings are published for {0}. Enter the servers from your provider's "
                    "help page; the sign-in is checked and the account added once they are saved.",
                    EmailDomain(draft.email)),
                AutoDiscovery::GuessForDomain(draft.email),
                [this, draft](const ServerSettingsDialog::Result& r) {
                    // The Password field is the source of truth now: it was
                    // prefilled with the wizard password and may have been fixed.
                    AccountDraft d = draft;
                    d.password = r.newPassword;
                    CompleteAccountSetup(d, r.settings);
                },
                verify, fields);
        });
    });
}

void UltraMailApp::EditServerSettings(const std::string& accountId) {
    const Account* found = nullptr;
    for (const auto& a : accounts_) if (a.accountId == accountId) found = &a;
    if (!found) return;
    const Account account = *found;   // the list may change under the dialog
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    DiscoveryResult current = SettingsFor(account);
    if (!current.found) current = AutoDiscovery::GuessForDomain(account.email);

    // The check signs in with what the vault holds for the account, so the
    // vault is opened first; the sign-in method (password or OAuth2) is
    // resolved on the worker like a sync would.
    EnsureVaultUnlocked([this, account, current, parent]() {
        const std::string accountId = account.accountId;
        const std::string provider  = OAuthProviderFor(current);
        const bool hasStored = vault_.MethodFor(accountId) != SignInMethod::NoSignIn;

        // Show an editable password field so a wrong stored password can be
        // fixed here too (empty - the stored one is not revealed; "leave blank
        // to keep" when one is stored). Hidden for an OAuth-only provider.
        ServerSettingsDialog::AccountFields fields;
        fields.acceptsPassword   = ProviderAcceptsPassword(current);
        fields.askPassword       = fields.acceptsPassword;
        fields.keepExisting      = hasStored;
        fields.signedInWithOAuth = vault_.HasOAuthTokens(accountId);

        ServerSettingsDialog::Verifier verify;
        if (hasStored || fields.acceptsPassword) {
            verify = LoginVerifier([this, accountId, provider](
                    const ServerSettingsDialog::Result& r,
                    const std::string& username, UltraNetCredentials& c) {
                // A freshly typed password wins; otherwise the stored sign-in.
                if (!r.newPassword.empty()) {
                    c.type = UltraNetAuthType::Basic;
                    c.username = username;
                    c.password = r.newPassword;
                    return UltraNetResult::Ok();
                }
                return ResolveCredentials(accountId, username, provider, c);
            });
        }
        ServerSettingsDialog::Show(parent, account.email,
            TrF("New mail cannot be fetched for {0} because its mail "
            "servers are not known. Enter them from your provider's help page; the "
            "sign-in is checked before they are saved.", account.email),
            current,
            [this, account](const ServerSettingsDialog::Result& r) {
                const bool otherMailbox =
                    IncomingMailboxChanged(SettingsFor(account).imap, r.settings.imap);
                Account updated = account;
                AutoDiscovery::ApplyTo(updated, r.settings);
                if (UltraDbResult up = store_.UpsertAccount(updated); !up) {
                    AlertError(window_ ? window_.get() : nullptr,
                               Tr("The server settings could not be saved."), DetailLine(up));
                    return;
                }
                // A password typed here to fix the sign-in is stored in the vault.
                if (!r.newPassword.empty()) vault_.Store(account.accountId, r.newPassword);
                if (otherMailbox) ForgetDownloadedMail(account.accountId);
                Refresh();
                StartBackgroundSync();
                SyncAccount(account.accountId);
            },
            verify, fields);
    });
}

void UltraMailApp::OpenSettings() {
    SettingsDialog::SecurityHooks security;
    security.hasPrimaryPassword = [this]() { return HasPrimaryPassword(); };
    security.setPrimaryPassword = [this](UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
        SetPrimaryPassword(parent, std::move(done));
    };
    security.changePrimaryPassword = [this](UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
        ChangePrimaryPassword(parent, std::move(done));
    };
    security.removePrimaryPassword = [this](UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done) {
        RemovePrimaryPassword(parent, std::move(done));
    };
    SettingsDialog::SetSecurityHooks(std::move(security));
    SettingsDialog::Show(window_ ? window_.get() : nullptr, &prefs_, [this]() {
        // Every change is saved and applied at once.
        prefs_.Save(prefsPath_);
        mailView_.SetReadingPane(prefs_.showReadingPane);
        mailView_.SetBodyOptions(prefs_.showHtml, static_cast<float>(prefs_.messageTextSize));
        // Settings > Reading > Attachments: the reading pane and every open
        // compose window.
        mailView_.SetAttachmentsRight(prefs_.AttachmentsRight());
        for (auto& c : composers_)
            if (c.view) c.view->SetAttachmentsRight(prefs_.AttachmentsRight());
        mailView_.SetFolderTreeWidth(prefs_.folderTreeWidthMode == FolderTreeWidthMode::FitToText,
                                     prefs_.folderTreeWidth);
        mailView_.SetTreeCurrentAccountOnly(prefs_.folderTreeContent ==
                                            FolderTreeContent::CurrentAccount);
        if (senderIcons_.NetworkEnabled() != prefs_.fetchSenderIcons ||
            senderIcons_.SiteIconsEnabled() != prefs_.fetchSiteIcons) {
            senderIcons_.SetNetworkEnabled(prefs_.fetchSenderIcons);
            senderIcons_.SetSiteIconsEnabled(prefs_.fetchSiteIcons);
            mailView_.RefreshBadges();   // which badges may ask for an icon
        }
        ApplyLinkDisplay();
        ApplyCheckMailInterval();
        // Turned off while a quiet period after switching on runs: it ends now.
        if (prefs_.switchOnQuietSec <= 0) switchOn_.End();
        // New waiting-for-reply rules: the account bar's count and the list's
        // reply marks are worked out again.
        if (ApplyNeedsAnswerRules()) Refresh();
        // Other spam/scam warnings: every stored verdict is judged again - the
        // message on screen at once, the rest as the mail check re-scans them
        // (a batch per folder and check), starting with one now.
        // Settings > Display > Email warnings: the strip above the message.
        if (!(shownWarningStrip_ == prefs_.warningStrip)) {
            shownWarningStrip_ = prefs_.warningStrip;
            mailView_.SetWarningStrip(prefs_.warningStrip);
        }
        if (!(GetThreatScanOptions() == prefs_.scamWarnings)) {
            SetThreatScanOptions(prefs_.scamWarnings);
            store_.MarkVerdictsStale();
            mailView_.RecheckShownMessage();
            SyncAllInBackground();
        }
        // Senders taken off (or put on) Settings > Warnings > Trusted and
        // blocked senders.
        ApplySenderLists();
    });
}

void UltraMailApp::HandleAccountSettings(const std::string& accountId) {
    const Account* found = nullptr;
    for (const auto& a : accounts_) if (a.accountId == accountId) found = &a;
    if (!found) return;
    const Account account = *found;   // the list may change under the dialog
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    DiscoveryResult current = SettingsFor(account);
    if (!current.found) current = AutoDiscovery::GuessForDomain(account.email);

    // Editing signs in with either a newly typed password or the account's
    // stored credentials, so the vault is opened first (the later Store /
    // OAuth sign-in then needs no second prompt).
    EnsureVaultUnlocked([this, account, current, parent]() {
        const std::string accountId = account.accountId;
        // Capabilities come from the provider, not the current sign-in method,
        // so a Gmail account created with a password can still switch to Google
        // sign-in: Gmail offers both (app password OR OAuth), Outlook is OAuth
        // only, a generic IMAP account is password only.
        const std::string provider = OAuthProviderFor(current);   // "" for generic

        ServerSettingsDialog::AccountFields fields;
        fields.edit            = true;
        fields.displayName     = account.displayName;
        fields.acceptsPassword = ProviderAcceptsPassword(current);
        fields.canOAuth        = !provider.empty();
        fields.providerName    = provider.empty() ? std::string()
                                                   : OAuthProviderDisplayName(provider);
        // A password account must retype its password when the protocol
        // changes; one on OAuth2 tokens keeps signing in with them.
        fields.signedInWithOAuth = vault_.HasOAuthTokens(accountId);
        // The red "Delete account" button in the settings dialog's bottom row.
        // It closes the page, then HandleDeleteAccount runs the confirm-and-remove.
        fields.onDelete = [this, accountId]() { HandleDeleteAccount(accountId); };
        // The Signature row: the editor saves on its own Save.
        fields.signature       = account.signature;
        fields.onSaveSignature = [this, accountId](const Signature& signature) {
            SaveSignature(accountId, signature);
        };
        // The Security row: the S/MIME certificate, the OpenPGP key, how new
        // messages start - in the security dialog, which saves on its own Save.
        fields.securitySummary = SecuritySummary(accountId);
        fields.onEditSecurity = [this, accountId](UltraCanvas::UltraCanvasWindowBase* page,
                                                  std::function<void(const std::string&)> done) {
            // The certificate is imported and removed at once, so the row
            // reads it again however the dialog closes.
            ShowSecurityDialog(accountId, page, std::string(), Tr("Cancel"), nullptr,
                               [this, accountId, done]() { if (done) done(SecuritySummary(accountId)); });
        };

        fields.downloadAllFolders = account.folderDownload == FolderDownload::AllFolders;

        // The login check uses the typed new password when present, else the
        // account's stored credentials. It only runs on the password path; the
        // OAuth button re-signs in through the browser instead.
        ServerSettingsDialog::Verifier verify;
        if (fields.acceptsPassword) {
            verify = LoginVerifier([this, accountId, provider](
                    const ServerSettingsDialog::Result& r,
                    const std::string& username, UltraNetCredentials& c) {
                if (!r.newPassword.empty()) {
                    c.type = UltraNetAuthType::Basic;
                    c.username = username;
                    c.password = r.newPassword;
                    return UltraNetResult::Ok();
                }
                return ResolveCredentials(accountId, username, provider, c);
            });
        }

        ServerSettingsDialog::Show(parent, account.email,
            TrF("Edit the settings for {0}. The sign-in is checked "
            "before the changes are saved.", account.email),
            current,
            [this, account, provider](const ServerSettingsDialog::Result& r) {
                const bool otherMailbox =
                    IncomingMailboxChanged(SettingsFor(account).imap, r.settings.imap);
                Account updated = account;
                AutoDiscovery::ApplyTo(updated, r.settings);
                updated.displayName =
                    r.displayName.empty() ? LocalPart(account.email) : r.displayName;
                if (UltraDbResult up = store_.UpsertAccount(updated); !up) {
                    AlertError(window_ ? window_.get() : nullptr,
                               Tr("The account settings could not be saved."), DetailLine(up));
                    return;
                }
                // Another server or user: what is held came from another mailbox.
                if (otherMailbox) ForgetDownloadedMail(account.accountId);
                // The check below goes on with the folders, or no longer does.
                if (r.downloadAllFolders != (account.folderDownload == FolderDownload::AllFolders))
                    SetFolderDownload(account.accountId, r.downloadAllFolders ? FolderDownload::AllFolders
                                                                              : FolderDownload::InboxOnly);
                // A typed password replaces the stored one (the vault is open)
                // and switches the account to it: stored OAuth tokens would
                // otherwise go on being used ahead of the password.
                if (!r.newPassword.empty()) {
                    vault_.Store(account.accountId, r.newPassword);
                    if (!r.reauth) vault_.RemoveOAuthTokens(account.accountId);
                }
                Refresh();
                StartBackgroundSync();
                // The "Sign in with <provider>" button flags a re-auth: run the
                // browser sign-in (switching a password account to OAuth too).
                // Without a configured OAuth client, say what is missing rather
                // than let the sign-in fail obscurely.
                if (r.reauth) {
                    if (!OAuthApps::Has(provider)) { ReportMissingOAuthClient(provider); return; }
                    StartOAuthSignIn(account.accountId, account.email, provider);
                    return;
                }
                SyncAccount(account.accountId);
            },
            verify, fields);
    });
}

void UltraMailApp::ReportMissingOAuthClient(const std::string& providerId) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const std::string name = OAuthProviderDisplayName(providerId);
    std::string upper = providerId;
    for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    AlertWarning(parent, TrF("UltraMail cannot sign in to {0} yet.", name),
                 TrF("The sign-in service is turned off in this build and no OAuth client "
                     "is configured for {0}. Name a service in {1} "
                     "under [service] (url = …) or {2}, "
                     "or put the client id of an OAuth client registered with {0} "
                     "under [{3}] (client_id = …) or {4} — see {5}.",
                     name, dataDir_ + "/oauth.ini", "ULTRAMAIL_OAUTH_SERVICE_URL", providerId,
                     "ULTRAMAIL_" + upper + "_CLIENT_ID", "Docs/UltraMail/AccountSetup.md"));
}

ServerSettingsDialog::Verifier UltraMailApp::LoginVerifier(
        std::function<UltraNetResult(const ServerSettingsDialog::Result& candidate,
                                     const std::string& username, UltraNetCredentials&)> credentials) {
    return [this, credentials](const ServerSettingsDialog::Result& candidate,
                               std::function<void(UltraNetResult)> onResult) {
        // The plug-in for the protocol the page chose (IMAP or JMAP).
        const MailProtocol protocol = candidate.settings.imap.protocol;
        IMailboxProtocolPlugin* mailbox = MailboxPluginFor(protocol);
        if (!mailbox) {
            onResult(UltraNetResult::Error(UltraNetResultCode::PluginNotFound,
                TrF("the {0} plug-in is not loaded ({1}), so the sign-in could not be checked",
                    protocol == MailProtocol::Jmap ? "JMAP" : "IMAP", pluginDir_)));
            return;
        }
        // The check talks to the server (and may refresh an OAuth2 token
        // first), so it runs on a worker; the answer comes back on the UI.
        const DiscoveryResult settings = candidate.settings;
        StartWorker([mailbox, candidate, settings, credentials, onResult]() {
            UltraNetCredentials c;
            UltraNetResult r = credentials
                ? credentials(candidate, settings.imap.username, c) : UltraNetResult::Ok();
            if (r) r = LoginCheck::Incoming(*mailbox, settings.imap, c);
            auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            app->PostToUIThread([onResult, r]() { onResult(r); });
        });
    };
}

void UltraMailApp::CompleteAccountSetup(const AccountDraft& draft, const DiscoveryResult& disc) {
    Account a;
    a.accountId   = SlugFromEmail(draft.email);
    a.email       = draft.email;
    a.displayName = draft.displayName.empty() ? LocalPart(draft.email) : draft.displayName;
    a.shortName   = LocalPart(draft.email);
    // The servers are stored with the account, so later syncs and sends do
    // not depend on the provider table (or on the network) again.
    AutoDiscovery::ApplyTo(a, disc);

    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;

    const bool added = EmailForAccount(a.accountId).empty();   // not one added again
    if (UltraDbResult up = store_.UpsertAccount(a); !up) {
        AlertError(parent, Tr("The account could not be saved."), DetailLine(up));
        return;
    }
    // Asked once the account is connected and its folders are known.
    if (added) store_.SetAccountFolderDownload(a.accountId, FolderDownload::Ask);

    // Store the password out of the config, in the credential vault — which
    // needs the master password first. If the store fails the account still
    // works, but every later sync would be rejected for no visible reason, so
    // warn now while the user can act on it.
    const std::string accountId = a.accountId;
    const std::string email     = draft.email;
    const std::string password  = draft.password;
    // Gmail and Outlook sign in through the browser when no password was
    // typed (an app password typed at Gmail still works the classic way).
    const std::string provider  = OAuthProviderFor(disc);
    const bool useOAuth = !provider.empty() && password.empty();
    // Runs after the settings alert is dismissed, so the master-password
    // prompt is not stacked underneath it.
    // Once the password (or the sign-in) is in the vault the account is
    // complete: put it on the background schedule and fetch its inbox right
    // away, so the new tile fills instead of waiting for the next timer tick
    // or a manual Reload.
    auto storePassword = [this, accountId, email, password, provider, useOAuth, parent]() {
        if (useOAuth) {
            if (!OAuthApps::Has(provider)) {
                std::string upper = provider;
                for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                AlertWarning(parent, TrF("The account was added, but UltraMail cannot sign in to {0} yet.",
                                         OAuthProviderDisplayName(provider)),
                             TrF("The sign-in service is turned off in this build and no OAuth client "
                                 "is configured for {0}. Name a service in {1} "
                                 "under [service] (url = …) or {2}, "
                                 "or put the client id of an OAuth client registered with {0} "
                                 "under [{3}] (client_id = …) or {4} — see {5}.",
                                 OAuthProviderDisplayName(provider), dataDir_ + "/oauth.ini",
                                 "ULTRAMAIL_OAUTH_SERVICE_URL", provider,
                                 "ULTRAMAIL_" + upper + "_CLIENT_ID", "Docs/UltraMail/AccountSetup.md")
                             + " " + Tr("Alternatively add the account again with an app password."));
                return;
            }
            // The tokens go into the vault, so open it before the browser
            // round-trip rather than after — a cancelled unlock then costs
            // nothing.
            EnsureVaultUnlocked([this, accountId, email, provider]() {
                StartOAuthSignIn(accountId, email, provider);
            });
            return;
        }
        if (password.empty()) {
            AlertWarning(parent, Tr("The account was added without a password, so "
                                 "its mail cannot be fetched."),
                         Tr("Add it again (Add account) with its password; the "
                         "existing entry is updated."));
            return;
        }
        EnsureVaultUnlocked([this, accountId, password, parent]() {
            if (!vault_.Store(accountId, password)) {
                AlertWarning(parent, Tr("The account was added, but its password "
                                     "could not be saved to the credential vault."),
                             TrF("Mail for it cannot be fetched until the password is stored. Check that {0} "
                                 "is writable, then add the account again with its password; the existing "
                                 "entry is updated.", vault_.VaultPath()));
                return;
            }
            StartBackgroundSync();
            SyncAccount(accountId);
        });
    };

    // Seed the inbox so the tile + rollups have somewhere to hang; real folders
    // arrive from the first IMAP sync (SyncEngine).
    Folder inbox;
    inbox.accountId = a.accountId;
    inbox.name      = "INBOX";
    inbox.role      = FolderRole::Inbox;
    store_.UpsertFolder(inbox);

    Refresh();

    // Report the servers the account will use and where they came from.
    std::string summary;
    if (disc.source == "manual")
        summary = Tr("Account ready — server settings saved.");
    else if (disc.source == "autoconfig")
        summary = disc.displayName.empty()
                ? TrF("Account ready — settings found for {0}.", EmailDomain(draft.email))
                : TrF("Account ready — settings found for {0} ({1}).", EmailDomain(draft.email), disc.displayName);
    else if (disc.source == "jmap")
        summary = TrF("Account ready — a JMAP server was found for {0}.", EmailDomain(draft.email));
    else
        summary = disc.displayName.empty()
                ? Tr("Account ready — settings detected.")
                : TrF("Account ready — settings detected ({0}).", disc.displayName);
    std::string detail = TrF("Incoming ({0}): {1}", disc.imap.protocol == MailProtocol::Jmap ? "JMAP" : "IMAP",
                             AutoDiscovery::IncomingServerUrl(disc.imap))
                       + "\n"
                       + (disc.SendsThroughJmap()
                              ? Tr("Outgoing: through the JMAP server (no SMTP server needed)")
                              : TrF("Outgoing (SMTP): {0}", AutoDiscovery::SmtpServerUrl(disc.smtp)));
    // Providers that expect OAuth2 (Gmail, Outlook), Yahoo and iCloud
    // reject the normal account password over IMAP. Gmail and Outlook sign
    // in through the browser; a typed password there, and Yahoo / iCloud
    // always, need an app password from the provider's security settings;
    // say so here, where the user can still act on it.
    if (useOAuth)
        detail += "\n" + TrF("Sign-in: {0} account, in your browser (next step).", OAuthProviderDisplayName(provider));
    else if (!provider.empty() && !ProviderAcceptsPassword(disc))
        detail += "\n" + TrF("Sign-in: password — but {0} no longer accepts passwords in mail programs. "
                             "Add the account again with the password empty to sign in with {1} in your browser.",
                             disc.displayName, OAuthProviderDisplayName(provider));
    else if (ProviderNeedsAppPassword(disc))
        detail += "\n" + TrF("Sign-in: password. {0} needs an app password for mail programs (generated in "
                             "your account's security settings); the normal sign-in password is rejected.",
                             disc.displayName);
    // Then, where this build signs or encrypts at all, the account's mail
    // security - optional ("Skip"), and changeable later in Account Settings -
    // before the password is stored or the browser sign-in starts, so one
    // dialog is open at a time.
    if (SmimeAvailable() || OpenPgpAvailable()) {
        AlertSuccess(parent, summary, detail, [this, accountId, parent, storePassword]() {
            ShowSecurityDialog(accountId, parent,
                               Tr("Optional: sign and encrypt mail from this account. You can do this later in "
                                  "Account Settings \xE2\x80\xBA Security."),
                               Tr("Skip"), nullptr, storePassword);
        });
        return;
    }
    AlertSuccess(parent, summary, detail, storePassword);
}

std::string UltraMailApp::EmailForAccount(const std::string& accountId) const {
    for (const auto& a : accounts_) if (a.accountId == accountId) return a.email;
    return "";
}

UltraNetResult UltraMailApp::ResolveCredentials(const std::string& accountId,
                                                const std::string& username,
                                                const std::string& providerId,
                                                UltraNetCredentials& out) {
    return oauth_.CredentialsFor(vault_, accountId, username, providerId, out);
}

DiscoveryResult UltraMailApp::SettingsFor(const Account& account) {
    return AutoDiscovery::ForAccount(account);
}

DiscoveryResult UltraMailApp::SettingsForEmail(const std::string& email) const {
    for (const auto& a : accounts_) if (a.email == email) return SettingsFor(a);
    return AutoDiscovery::FromPresets(email);
}

std::map<std::string, UltraMailApp::SmtpAccount> UltraMailApp::SmtpAccounts() const {
    std::map<std::string, SmtpAccount> out;
    for (const auto& a : accounts_) {
        const DiscoveryResult settings = SettingsFor(a);
        out[a.accountId] = SmtpAccount{a.email, settings, SendPlugin(settings)};
    }
    return out;
}

std::string UltraMailApp::SendServerUrl(const DiscoveryResult& settings) {
    if (!settings.found) return "";
    if (settings.SendsThroughJmap()) return AutoDiscovery::IncomingServerUrl(settings.imap);
    return AutoDiscovery::SmtpServerUrl(settings.smtp);
}

std::shared_ptr<IUltraNetPlugin> UltraMailApp::SendPlugin(const DiscoveryResult& settings) {
    if (settings.SendsThroughJmap()) return UltraNet_GetPlugin("jmap");
    return UltraNet_GetPlugin(settings.smtp.security == MailSecurity::SslTls ? "smtps" : "smtp");
}

UltraNetResult UltraMailApp::PrepareSmtp(const std::map<std::string, SmtpAccount>& accounts,
                                         const std::string& accountId, UltraNetMailOptions& o) {
    auto it = accounts.find(accountId);
    if (it == accounts.end())
        return UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                     Tr("the account of this message no longer exists"));
    const SmtpAccount& account = it->second;
    const DiscoveryResult& settings = account.settings;
    if (!settings.found || SendServerUrl(settings).empty())
        return UltraNetResult::Error(UltraNetResultCode::InvalidState,
                                     TrF("no outgoing (SMTP) server is known for {0}", account.email));
    // An account that sends through its JMAP server signs in there as its
    // syncs do; the rest at their outgoing server.
    const MailServerSettings& sender = settings.SendsThroughJmap() ? settings.imap : settings.smtp;
    ApplyConnection(sender, o);
    // The account's server as it is now: a message queued before the server
    // was known (or before it was corrected) still goes out on Retry.
    o.serverUrl = SendServerUrl(settings);
    const std::string username = sender.username.empty() ? account.email : sender.username;
    return ResolveCredentials(accountId, username, OAuthProviderFor(settings), o.credentials);
}

bool UltraMailApp::MaybeOfferReauth(const std::string& accountId, UltraNetResultCode code,
                                    const std::string& provider,
                                    std::function<void()> onReauthed) {
    // Only an OAuth account can be re-signed-in, and only a sign-in rejection is
    // worth re-signing-in for: AuthenticationFailed (the provider refused the
    // refresh — invalid_grant) or AuthenticationRequired (the stored sign-in has
    // expired with no usable refresh token). Every other failure — no client id,
    // a bad server address, a network drop — the caller reports as usual.
    if (provider.empty()) return false;
    if (code != UltraNetResultCode::AuthenticationFailed &&
        code != UltraNetResultCode::AuthenticationRequired)
        return false;

    const std::string email = EmailForAccount(accountId);
    const std::string name  = OAuthProviderDisplayName(provider);
    AlertErrorRetry(window_ ? window_.get() : nullptr,
        TrF("Your {0} sign-in for {1} has expired.", name, email.empty() ? accountId : email),
        TrF("UltraMail could not refresh the sign-in — the token was expired or "
            "revoked. Choose Retry to sign in to {0} again.", name),
        [this, accountId, email, provider, onReauthed]() {
            StartOAuthSignIn(accountId, email, provider, onReauthed);
        });
    return true;
}

void UltraMailApp::StartOAuthSignIn(const std::string& accountId, const std::string& email,
                                    const std::string& providerId,
                                    std::function<void()> onReauthed) {
    // A provider signed in directly with a client of its own whose redirect
    // can't reach a loopback listener (Yahoo's "oob") takes a separate flow:
    // open the browser, then prompt for the code the provider shows (or the
    // https redirect address it lands on) rather than waiting on a socket.
    // Through the sign-in service every provider redirects to the service.
    if (!OAuthApps::UsesService(providerId)
        && OAuthUsesPastedCode(OAuthApps::Get(providerId).redirectUri)) {
        StartOAuthOobSignIn(accountId, email, providerId, std::move(onReauthed));
        return;
    }

    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const std::string providerName = OAuthProviderDisplayName(providerId);

    // The wait dialog's Cancel only detaches the flow: UltraNet keeps waiting
    // for the redirect (at the service, or on the loopback listener) until its
    // timeout, and whatever arrives then is dropped. (The listener sits on an
    // ephemeral port, so a retry is never blocked.)
    auto cancelled = std::make_shared<std::atomic<bool>>(false);
    std::weak_ptr<UltraCanvasModalDialog> waiting =
        OAuthWaitDialog::Show(parent, providerName, email,
                              [cancelled]() { cancelled->store(true); });

    StartWorker([this, accountId, email, providerId, providerName, parent, cancelled, waiting,
                 onReauthed]() {
        OAuthTokens tokens;
        UltraNetResult r = oauth_.SignIn(providerId, email,
            [](const std::string& url) { UltraCanvas::OpenURL(url); }, tokens);
        // The reason in the sign-in's own words (the service, the provider's
        // refusal), not the mail-server wording: no mail server was involved.
        const std::string why = r ? std::string() : OAuthSignInFailureText(providerId, r);

        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, accountId, email, providerName, parent, cancelled,
                             waiting, r, why, tokens, onReauthed]() {
            if (cancelled->load()) return;
            OAuthWaitDialog::Close(waiting);
            if (!r) {
                AlertError(parent, TrF("Signing in to {0} for {1} did not succeed, so its mail cannot be fetched.", providerName, email),
                           why + " " + Tr("Add the account again to retry."));
                return;
            }
            if (!vault_.StoreOAuthTokens(accountId, tokens)) {
                AlertWarning(parent, TrF("Signed in to {0}, but the sign-in could not be saved to the credential vault.", providerName),
                             TrF("Check that {0} is writable, then add the account again.", vault_.VaultPath()));
                return;
            }
            StartBackgroundSync();
            SyncAccount(accountId);
            // Re-sign-in recovery: retry whatever action hit the dead sign-in now
            // that a fresh token is stored.
            if (onReauthed) onReauthed();
        });
    });
}

void UltraMailApp::StartOAuthOobSignIn(const std::string& accountId, const std::string& email,
                                       const std::string& providerId,
                                       std::function<void()> onReauthed) {
    UltraCanvas::UltraCanvasWindowBase* parent = window_ ? window_.get() : nullptr;
    const std::string providerName = OAuthProviderDisplayName(providerId);

    // Build the consent URL (cheap: PKCE + string work, no network) and open it.
    std::string consentUrl, codeVerifier;
    UltraNetResult began = oauth_.BeginOob(providerId, email, consentUrl, codeVerifier);
    if (!began) {
        AlertError(parent, TrF("Signing in to {0} for {1} could not be started.", providerName, email),
                   OAuthSignInFailureText(providerId, began) + " " + Tr("Add the account again to retry."));
        return;
    }
    UltraCanvas::OpenURL(consentUrl);

    // Prompt for the code the provider showed; the exchange runs on submit.
    OAuthCodeDialog::Show(parent, providerName, email,
        [this, accountId, email, providerId, providerName, parent, codeVerifier,
         onReauthed](const std::string& code) {
            StartWorker([this, accountId, email, providerId, providerName, parent, code,
                         codeVerifier, onReauthed]() {
                OAuthTokens tokens;
                UltraNetResult r = oauth_.CompleteOob(providerId, code, codeVerifier, tokens);
                const std::string why = r ? std::string() : OAuthSignInFailureText(providerId, r);

                auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
                if (!app) return;
                app->PostToUIThread([this, accountId, email, providerName, parent, r, why, tokens,
                                     onReauthed]() {
                    if (!r) {
                        AlertError(parent, TrF("Signing in to {0} for {1} did not succeed, so its mail cannot be fetched.", providerName, email),
                                   why + " " + Tr("Add the account again to retry."));
                        return;
                    }
                    if (!vault_.StoreOAuthTokens(accountId, tokens)) {
                        AlertWarning(parent, TrF("Signed in to {0}, but the sign-in could not be saved to the credential vault.", providerName),
                                     TrF("Check that {0} is writable, then add the account again.", vault_.VaultPath()));
                        return;
                    }
                    StartBackgroundSync();
                    SyncAccount(accountId);
                    if (onReauthed) onReauthed();
                });
            });
        });
}

} // namespace UltraMail
