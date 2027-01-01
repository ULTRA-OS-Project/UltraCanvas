// Apps/UltraMail/ui/UltraMailApp.h
// The UltraMail application manager: owns the local store, the account list and
// the main window, and wires the start page, the account bar, the mail view
// (inbox table + message details) and the account-setup wizard together.
// Texter-style app-composition class.
// Version: 0.21.0 - VaultOpened: what removed accounts left behind goes before mail is checked
// Version: 0.20.0 - RunMailboxAction and RunMessagesAction take the whole failure sentence
// Version: 0.19.0 - AskFolderDownload: once an account just added is connected, whether its other
//                  folders are downloaded in the background too (ContinueFolders);
//                  StopDownloads for the program's end
// Version: 0.18.0 - PrefetchBodies: the messages around the one being read are downloaded before
//                  they are opened; ContinueHistory: a folder's older mail in the background,
//                  beside the checks for new mail
// Version: 0.17.0 - messages kept instead of sent (drafts.db): KeepDraft, EditLocalDraft,
//                  DeleteLocalDrafts; the compose window's spelling settings
// Version: 0.16.0 - RunMailboxAction's onStart / onFailure and RunMessagesAction's eachDone: a
//                  deletion shows in the list from its start and row by row as it is done
// Version: 0.15.0 - RunMessagesAction and the Handle...Messages of a selection of several
// Version: 0.14.0 - ApplyLook and the theme change handler: every open window follows a
//                  change of the desktop's look
// Version: 0.13.0 - the stored mail is encrypted at rest with the storage key in the
//                  vault (UltraMailStorage.h); the vault opens first (OpenVault / UnlockVault): with a
//                  Primary Password it is asked for before any stored mail is read;
//                  Settings > Privacy > Primary Password sets, changes and removes it
// Version: 0.12.10 - SwitchToAccount with a filter: the account bar's counters
// Version: 0.12.9 - CollectServices / CollectServiceOf: a known service collected
//                  once a later-downloaded body proves its domain
// Version: 0.12.8 - OpenFromActivation: a notification's click that reaches
//                   UltraMail outside the bus (a Windows toast clicked after the
//                   broker host quit, or with UltraMail not running) opens the
//                   mail its launch string names; a click arriving both ways
//                   opens it once (OpenNotificationTarget)
// Version: 0.12.7 - GuardQuitDuringTransfers: the last window asks before it
//                   ends a cloud upload or download
// Version: 0.12.6 - the cloud stores and service are shared (shared_ptr), so
//                   the cloud link picker's uploads and sign-ins can hold them
// Version: 0.12.5 - after the computer was switched on (the last connection to
//                   a mail server more than ten minutes old), alerts about
//                   failed background checks wait (SwitchOnQuiet, Settings >
//                   Mail > Connection); the last connection is remembered in
//                   the data folder (RememberConnected)
// Version: 0.12.4 - HandleAddFolder / HandleDeleteFolder (the folder tree's
//                   menu), the tree's content (Settings > Display > Treeview),
//                   LoadAccounts / HandleReorderAccounts (the account order the
//                   tiles were dragged into)
// Version: 0.12.3 - HandleSenderListChange, ApplySenderLists: the sender menu's
//                   trusted and blocked senders saved, and their mail judged again
// Version: 0.12.2 - FinishStartup: the window and the stored mail first, the
//                   plug-ins, the vault and the first check after it is shown
// Version: 0.12.1 - the timing trace: the stages of the start and of an
//                   account switch, and the frames that follow, with their
//                   times (TraceFrame, UltraMailTrace.h)
// Version: 0.12.0 - new mail on screen: a notification through UltraMessage
//                   after a sync brings mail (BeginNewMail / AnnounceNewMail),
//                   and its click opens the mail (OpenFromNotification)
// Version: 0.11.0 - SwitchToAccount (the account's stored mail at once, its
//                   inbox refreshed in the background); FetchMissingBody;
//                   ForgetDownloadedMail on a change of incoming server
// Version: 0.10.3 - ApplyLinkDisplay: a link's address in the status line or as a
//                   tooltip (Settings > Display > Links)
// Version: 0.10.2 - the links segment of the status line (ShowMessageLinks /
//                   ShowHoveredLink)
// Version: 0.10.1 - Edit / Delete wait for a running send (WhenOutboxIdle)
// Version: 0.10.0 - the Outbox window (OpenOutbox), outbox work in one queue
//                   (RunOutboxJob)
// Version: 0.9.0 - server settings per account (provider table, autoconfig
//                  lookup, manual page with a login check); stored on the account.
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasBadge.h"
#include "UltraCanvasBusyIndicator.h"
#include "UltraCanvasMediaViewerWindow.h"
#include "UltraMailStartPage.h"
#include "UltraMailAccountBar.h"
#include "UltraMailMailView.h"
#include "UltraMailAccountWizard.h"
#include "UltraMailContactsView.h"
#include "UltraMailOutboxView.h"
#include "UltraMailComposeWindow.h"
#include "UltraMailSignature.h"
#include "UltraMailPassphraseDialog.h"
#include "UltraMailServerSettingsDialog.h"

#include "UltraMailPreferences.h"

#include "UltraMailLocalStore.h"
#include "UltraMailSyncEngine.h"
#include "UltraMailMimeCodec.h"
#include "UltraMailContactStore.h"
#include "UltraMailSenderIconCache.h"
#include "UltraMailSenderTrust.h"
#include "UltraMailOutbox.h"
#include "UltraMailAccountRemoval.h"
#include "UltraMailDraftStore.h"
#include "UltraMailSyncScheduler.h"
#include "UltraMailFeedPublisher.h"
#include "UltraMailNewMail.h"
#include "UltraMailPrefetch.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraMailCredentialVault.h"
#include "UltraMailOAuth.h"

#include <UltraCloud/UltraCloud.h>

#include "UltraCanvasWindow.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasButton.h"
#include <atomic>
#include "UltraCanvasLabel.h"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <functional>
#include <map>
#include <optional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraMail {

class UltraMailApp {
public:
    // Open the local store under `dataDir` (created if absent) and load the
    // account list. Returns false if the store cannot be opened; `outError`,
    // when given, receives the database diagnostic so main() can show it
    // instead of exiting silently.
    bool Initialize(const std::string& dataDir, std::string* outError = nullptr);

    // The credential vault under `dataDir`, opened before anything stored is
    // read: with the device key when there is one. Ok when it is open;
    // Locked (or WrongPassphrase, a device key that no longer opens it) when
    // it has a Primary Password, which main() then asks for and hands to
    // UnlockVault; Unavailable / IoError when no vault can be opened here -
    // UltraMail starts without one and says so when a password is needed.
    VaultStatus OpenVault(const std::string& dataDir);
    // The vault opened with the Primary Password typed at the start; a stale
    // device key beside it (a change interrupted) is forgotten.
    VaultStatus UnlockVault(const std::string& passphrase);

    // Wipes the vault's derived key from memory when the app goes away.
    ~UltraMailApp();

    // Create the main window: the start page (no account yet) or the account
    // view (actions · account bar · inbox table | message details).
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> CreateMainWindow();
    // The look changed (UltraCanvasTheme): every element UltraMail styled
    // itself is styled again from the new theme, in every open window.
    void ApplyLook();

    // Reload accounts + status, rebuild the account bar and the mail view, and
    // switch between the start page and the account view.
    void Refresh();
    // A click on an account's tile: its mail as stored, at once - the list,
    // then the reading pane after the list has been painted - and its inbox
    // refreshed from the server in the background (throttled like opening a
    // folder). None of the work Refresh() does for every account (counting
    // every account's mail, re-reading the address book) runs here: nothing
    // it reads changed by looking at another account.
    // By value: the id a tile's click hands over lives in that tile.
    // With `filter`, a counter of the account bar was clicked: the account's
    // inbox under that filter (an empty filter shows all of it).
    void SwitchToAccount(std::string accountId,
                         std::optional<MessageFilter> filter = std::nullopt);
    // The unread total, published for the desktop's mail badge on every Refresh.
    void PublishUnreadNotice();
    // Re-count the account bar (unread, waiting for reply) from the store and
    // redraw it, without rebuilding the mail list - after a message is read.
    void RefreshAccountCounts();
    // Hand the Settings' waiting-for-reply rules to the store; true when they
    // changed (the counts and the list's reply marks then need a refresh).
    bool ApplyNeedsAnswerRules();

    // UltraMail is ending: the downloads of older mail and of folders stop
    // where they are (they go on after the next start).
    void StopDownloads();

private:
    // The start page, built the first time there is no account to show.
    void EnsureStartPage();
    // The rest of the start, once the window is on screen with the stored
    // mail: the cloud accounts, the mail plug-ins, the vault, the cache
    // pruning (on a thread), the sync timer and the first check. Idempotent;
    // an action that needs any of it before then runs it first.
    void FinishStartup();
    // The timing trace (UltraMailTrace.h): every main-window frame that is
    // slow, and the next few in full after the start or an account switch,
    // with how long after it each came.
    void TraceFrame(const UltraCanvas::WindowFrameTiming& timing);
    void TraceNextFrames(const std::string& after, double sinceSeconds);
    // Build the account view (everything shown once an account exists).
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildAccountView(float width, float height);
    // Size the start page and the account view to the window's client area.
    void ResizeViews(float width, float height);

    void HandleAddAccount();
    // The account's incoming server now reaches another mailbox (another host
    // or user name, IncomingMailboxChanged): drop the mail downloaded from the
    // old one - store rows, folders, cached bodies - so the next sync fetches
    // the new mailbox whole. Its UIDs mean nothing on the new server, and an
    // incremental fetch would skip every new message below the old highest UID.
    void ForgetDownloadedMail(const std::string& accountId);
    // Confirm, then remove an account entirely: its background-sync entry, its
    // vault credentials, its store rows (messages + folders + account) and its
    // downloaded mail under mailDir_/<accountId>. Mail on the server is not
    // touched. Falls back to the start page when the last account is removed.
    void HandleDeleteAccount(const std::string& accountId);
    // The wizard's identity step is done: find the servers (provider table,
    // stored settings of an account with the same address, then the autoconfig
    // lookup on a worker thread, then the manual page) and complete the setup.
    void HandleWizardSubmit(const AccountDraft& draft);
    // The autoconfig lookup with a cancellable wait dialog; falls through to
    // the manual settings page when nothing was found.
    void LookupServerSettings(const AccountDraft& draft);
    // Store the account with its servers, seed the inbox, report the settings,
    // and store the password / run the browser sign-in.
    void CompleteAccountSetup(const AccountDraft& draft, const DiscoveryResult& settings);
    // The manual settings page for an existing account whose servers are not
    // known (or to correct them); checks the sign-in with the account's stored
    // credentials, saves, then syncs the account.
    void EditServerSettings(const std::string& accountId);
    // The full account settings page (toolbar "Settings"): edit the display
    // name, the IMAP/SMTP servers and the password — or re-run the browser
    // sign-in for an OAuth account — checking the sign-in before saving.
    void HandleAccountSettings(const std::string& accountId);
    // The Settings window (the toolbar's gear): app-wide options.
    void OpenSettings();
    // Settings > Privacy > Primary Password: whether one is set, and setting,
    // changing and removing it - each asks for the current one first, and
    // runs `done` when it is over, whatever came of it.
    bool HasPrimaryPassword() const;
    void SetPrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done);
    void ChangePrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done);
    void RemovePrimaryPassword(UltraCanvas::UltraCanvasWindowBase* parent, std::function<void()> done);
    // The settings page's login check: resolves the credentials through
    // `credentials` (on the worker) and lists the incoming server once with
    // the plug-in for the protocol the page chose (IMAP or JMAP); the outcome
    // is delivered on the UI thread. A missing
    // plug-in is a failed check (the page then offers "Save anyway"). The
    // candidate carries a typed new password when the user changed it.
    ServerSettingsDialog::Verifier LoginVerifier(
        std::function<UltraNetResult(const ServerSettingsDialog::Result& candidate,
                                     const std::string& username, UltraNetCredentials&)> credentials);
    // The servers an account uses: stored on the account, else the provider
    // table (AutoDiscovery::ForAccount).
    static DiscoveryResult SettingsFor(const Account& account);
    // Same, by address — for the composer's From address; the provider table
    // when no account carries it.
    DiscoveryResult SettingsForEmail(const std::string& email) const;
    // Each account's address and servers, copied on the UI thread for a
    // worker that sends mail: accounts_ belongs to the UI thread (Refresh()
    // replaces it), so a worker reads this snapshot instead.
    struct SmtpAccount {
        std::string     email;
        DiscoveryResult settings;
        // The plug-in that sends for it (SendPlugin), kept loaded for the
        // worker; null when it is not loaded.
        std::shared_ptr<IUltraNetPlugin> plugin;
    };
    std::map<std::string, SmtpAccount> SmtpAccounts() const;
    // Fill a send session's options for an account from the snapshot:
    // username, TLS mode and sign-in method of its outgoing server - or of
    // its JMAP server, for an account that sends through JMAP - and the
    // credentials (see ResolveCredentials). Runs on the send worker.
    UltraNetResult PrepareSmtp(const std::map<std::string, SmtpAccount>& accounts,
                               const std::string& accountId, UltraNetMailOptions& options);
    // The server an account sends through: its outgoing (SMTP) server, or
    // its JMAP server when it has no outgoing one (Account::SendsThroughJmap);
    // "" when it has neither.
    static std::string SendServerUrl(const DiscoveryResult& settings);
    // The plug-in that sends for those settings: SMTP (plain or implicit
    // TLS, by the outgoing server's security), or the JMAP plug-in for an
    // account that sends through JMAP. Null when it is not loaded.
    static std::shared_ptr<IUltraNetPlugin> SendPlugin(const DiscoveryResult& settings);
    // A null `plugin` (no plug-in can send) only saves the Drafts copies;
    // otherwise each account sends through its own plug-in (SmtpAccount),
    // `plugin` standing in for an account whose own is not loaded.
    // Flush the outbox on a worker and call `onDone` on the UI thread. SMTP to
    // a slow or failing server - connect and operation timeouts per queued
    // message, an OAuth2 token refresh - used to run on the UI thread and hold
    // the whole window. One flush at a time: two would pick up the same queued
    // message and send it twice; a flush asked for meanwhile runs next.
    void FlushOutboxInBackground(std::shared_ptr<IUltraNetPlugin> plugin,
                                 std::function<void(const Outbox::FlushStats&)> onDone);
    // Work on the outbox - a send pass, deleting a message - runs here: on a
    // worker, one job at a time (a job asked for meanwhile runs next, in
    // order), with the server copies snapshotted on the UI thread as it
    // starts. `onDone` runs on the UI thread afterwards.
    using OutboxJob = std::function<void(Outbox&, const ServerCopies*)>;
    void RunOutboxJob(OutboxJob job, const std::string& status, std::function<void()> onDone);
    // Browser sign-in for an OAuth2 provider ("google"): opens the consent page,
    // waits (with a cancellable dialog) for the redirect on a worker thread,
    // stores the tokens in the vault — which must be open — and runs the first
    // sync. Failures are reported with the provider's reason. `onReauthed`, when
    // given, runs after a successful sign-in (used to retry the action that hit
    // an expired sign-in).
    void StartOAuthSignIn(const std::string& accountId, const std::string& email,
                          const std::string& providerId,
                          std::function<void()> onReauthed = nullptr);
    // The out-of-band variant (Yahoo): opens the browser, prompts for the code
    // the provider shows, then exchanges it. Used by StartOAuthSignIn when the
    // provider's redirect is "oob".
    void StartOAuthOobSignIn(const std::string& accountId, const std::string& email,
                             const std::string& providerId,
                             std::function<void()> onReauthed);
    // Warn that "Sign in with <provider>" cannot run because no OAuth client id
    // is configured, naming oauth.ini / the env var that would supply it.
    void ReportMissingOAuthClient(const std::string& providerId);
    // The address of an account, or "" when unknown.
    std::string EmailForAccount(const std::string& accountId) const;
    // Resolve the IMAP/SMTP credentials of an account from the vault: its
    // password, or a fresh OAuth2 bearer token (refreshing through the provider
    // when expired — one HTTPS request, so call it off the UI thread where the
    // caller can). The vault must be open. Takes the username and the OAuth
    // provider rather than looking them up, so a worker thread never reads the
    // UI-owned account list.
    UltraNetResult ResolveCredentials(const std::string& accountId, const std::string& username,
                                      const std::string& providerId, UltraNetCredentials& out);
    // "Reload email": sync the selected account now (when the IMAP plug-in is
    // present) and re-read the store. Only the selected account, so Reload never
    // fetches — or opens a settings dialog for — an account not in view.
    void HandleReload();
    // Set the bottom status-line text (UI thread). Empty resets to "Ready".
    void SetStatus(const std::string& text);
    // The status line's links segment: how many links the shown message has
    // and where they go (each one, text and target, in its tooltip), and while
    // the pointer is on a link, that link's real target.
    void ShowMessageLinks(const std::vector<MessageLink>& links);
    void ShowHoveredLink(const std::string& href);
    // Settings > Display > Links: the status line's links segment (status
    // bar), or a tooltip over the link under the pointer and no segment.
    void ApplyLinkDisplay();
    // Runs the status-line ring while a sync, send or mailbox action is in flight.
    void UpdateBusyIndicator();
    // The connection pill at the right end of the status line: the selected
    // account's last contact with its mail server, with the details (server,
    // last contact, reason) in its tooltip.
    enum class ConnectionState { Unknown, Checking, Connected, Unreachable, Failed };
    void NoteConnection(const std::string& accountId, ConnectionState state,
                        const std::string& reason = "");
    void UpdateConnectionIndicator();
    static std::string SlugFromEmail(const std::string& email);
    static std::string LocalPart(const std::string& email);

    // Materialise an attachment to the cache and hand it to the OS default
    // application; when no application is associated, offer to save it instead.
    // A program or script (FileAssociations::RunsCodeWhenOpened) is never
    // opened - not even cached; it is offered to be saved.
    void OpenAttachment(const Attachment& attachment);
    // Import: pick .eml / .emlx / Outlook .msg files (UltraCanvasFileLoader's
    // Open dialog) and upload them into the folder on show of the account on
    // screen (AppendMessage, through the account's ServerCopies), then sync
    // that folder so they appear. Failures are listed per file.
    void ImportMessages();
    void ImportMessageFiles(const std::string& accountId, const std::string& folder,
                            const std::vector<std::string>& paths);
    // Save an attachment to a location the user picks, through the framework's
    // file dialog (UltraCanvasFileLoader::SaveFileDialog).
    void SaveAttachment(const Attachment& attachment);
    // Where the Save-As dialog starts: Downloads, else home, else ".".
    static std::string DefaultSaveDirectory();

    // Point the sender-icon cache at its folder under the cache directory, give
    // it the HTTPS fetcher it downloads a known service's icon with, and apply
    // the user's "download icons of known senders" preference. Called once at
    // startup and again whenever that preference changes.
    void ConfigureSenderIcons();
    // Re-read the address book into the index the sender badge classifies with,
    // and hand it to the mail view. Cheap enough to run on every Refresh(), and
    // that is what keeps a newly added contact's mail turning green.
    void RefreshContactIndex();

    // Open the contact manager in its own window.
    void OpenContacts();
    // Seed a few contacts across sections (demo only).
    void SeedDemoContacts();

    // Seed a few messages + cached .eml bodies (demo only).
    void SeedDemoMail();
    // Add an in-memory demo cloud account with a few files (demo only).
    void SeedDemoCloud();
    void MigrateCloudSecrets();
    // What waited for the vault to open: MigrateCloudSecrets, and what the
    // accounts removed before left behind (UltraMailAccountRemoval.h).
    void VaultOpened();
    AccountHoldings Holdings();   // where an account's data is kept

    // Open a compose window for the given draft (new / reply / forward). Every
    // window has its own ComposeView, so several can be open at once; the
    // returned view lives until its window closes.
    // `replacesOutboxId`: the window corrects that waiting message (the
    // outbox window's Edit), held meanwhile; once the new version is queued
    // the old one is deleted, and closing the window unsent lets it go again.
    // `localDraftId`: the window writes on that kept draft - keeping it again
    // replaces it, sending it takes it out of the Drafts folder.
    ComposeView* OpenComposer(const Draft& draft, int64_t replacesOutboxId = 0,
                              int64_t localDraftId = 0);
    // The message in a compose window kept in the Drafts folder instead of
    // sent ("Save this email into the Draft folder?" - Yes). False, after
    // saying why, when it could not be: the window then stays open. One that
    // was taken from the outbox leaves it: it is a draft now, not sent.
    bool KeepDraft(const Draft& draft, UltraCanvas::UltraCanvasWindow* window);
    // A kept draft in a compose window, to write on: the one that has it open
    // already, or a new one.
    void EditLocalDraft(const MessageEnvelope& env);
    // Deletes kept drafts, after asking.
    void DeleteLocalDrafts(const std::vector<MessageEnvelope>& mail);
    // The account that sends from `address`; for one no account has, the id an
    // account with it would get.
    std::string AccountIdForSender(const std::string& address) const;
    // Forgets a compose window once it has closed (on the next UI turn, never
    // inside the window's own close callback).
    void RetireComposer(UltraCanvas::UltraCanvasWindow* window);
    // The last window closing ends UltraMail, and with it an upload or a
    // download the cloud link picker is running: the file does not arrive.
    // Every window UltraMail opens gets this guard: a close that would end the
    // application while the cloud service has a transfer under way
    // (CloudService::TransfersInProgress) asks first - "An upload is still
    // running — quit anyway?" - and only "Quit anyway" lets it through. A
    // window that is not the last closes as it always did; the transfer
    // carries on behind the ones still open.
    void GuardQuitDuringTransfers(const std::shared_ptr<UltraCanvas::UltraCanvasWindow>& window);
    void AskQuitDuringTransfers(const std::shared_ptr<UltraCanvas::UltraCanvasWindow>& window,
                                const std::vector<UltraCloud::CloudService::Transfer>& transfers);
    // `draft` with the signature of the account it is sent from (its fromAddr)
    // put in - as account settings define it.
    Draft WithSignature(Draft draft, DraftPurpose purpose) const;
    // Saves an account's signature (from the signature editor) and keeps the
    // in-memory account list in step.
    void SaveSignature(const std::string& accountId, const Signature& signature);

    // Message actions from the reading pane, mirrored to the IMAP server on a
    // background worker and then refreshed. Delete moves to Trash (fallback:
    // \Deleted flag + local removal); Junk moves to the Junk mailbox; Mark-Unread
    // clears \Seen. All non-blocking; failures surface an alert.
    void HandleDeleteMessage(const MessageEnvelope& env);
    void HandleJunkMessage(const MessageEnvelope& env);
    // The sender menu's "Always trust this sender" / "Block this sender" /
    // "Block everything from <domain>" and their undoing: the lists saved,
    // and the sender's stored verdicts judged again.
    void HandleSenderListChange(const std::string& entry, bool blockList, bool add);
    // New lists in effect for the scan (Settings, or the menu): only the
    // senders whose entry changed have their mail judged again.
    void ApplySenderLists();
    void HandleMarkUnread(const MessageEnvelope& env);
    // Opening a message marks it read: updates the local store and the list row
    // immediately (optimistic), then pushes \Seen to the server in the
    // background when the vault is already open (a passive click never prompts
    // for the master password, and staying offline is fine — the next folder
    // reconcile agrees the server later).
    void HandleMarkRead(const MessageEnvelope& env);
    // Run one IMAP mailbox op on a worker (credentials resolved off the UI
    // thread), then Refresh() on success or alert on failure, headed `failure` (a
    // whole sentence: "The message could not be deleted.").
    // `onStart` runs on the UI thread as the op is handed to the worker (not
    // when it could not be started - no server, no sign-in); `onFailure` when
    // the op failed, before the alert - so what `onStart` showed is undone.
    void RunMailboxAction(const std::string& accountId,
                          std::function<SyncOutcome(SyncEngine&, const std::string& serverUrl,
                                                    const UltraNetMailOptions&)> op,
                          const std::string& failure,
                          std::function<void()> onSuccess = nullptr,
                          std::function<void()> onStart = nullptr,
                          std::function<void()> onFailure = nullptr);
    // The folder tree's menu. Add folder asks for the name (`typed` fills the
    // box again after a name that cannot be used) and makes the folder below
    // `parent` - the account's top level when empty; Delete folder asks first
    // and removes the folder with its mail from the server.
    void HandleAddFolder(const std::string& accountId, const std::string& parent,
                         const std::string& typed = std::string());
    void HandleDeleteFolder(const std::string& accountId, const std::string& folder);
    // The accounts from the store, in the order the reader dragged the tiles
    // into (Preferences::accountOrder).
    void LoadAccounts();
    // The tiles were dragged into `order` (account ids): kept, and the tree
    // follows.
    void HandleReorderAccounts(const std::vector<std::string>& order);
    // Message-list menu actions.
    void HandleMoveMessage(const MessageEnvelope& env, const std::string& folder);
    void HandleNotJunk(const MessageEnvelope& env);
    // The same for several messages selected in the list (all of one account
    // and folder): one connection does them in turn, and the list is
    // refreshed once. `each` is the server step for one message; the first
    // that fails ends the run and is reported under `failure`. `eachDone`
    // runs on the UI thread for every message the server has done, as it is
    // done; `onStart` and `onFailure` as for RunMailboxAction.
    void RunMessagesAction(const std::vector<MessageEnvelope>& mail,
                           std::function<SyncOutcome(SyncEngine&, const MessageEnvelope&,
                                                     const std::string& serverUrl,
                                                     const UltraNetMailOptions&)> each,
                           const std::string& failure,
                           std::function<void(const MessageEnvelope&)> eachDone = nullptr,
                           std::function<void()> onStart = nullptr,
                           std::function<void()> onFailure = nullptr);
    // Deleting several asks first when there is no trash to take them (or
    // they are in it already): they are then gone for good.
    void HandleDeleteMessages(const std::vector<MessageEnvelope>& mail);
    void HandleJunkMessages(const std::vector<MessageEnvelope>& mail);
    void HandleNotJunkMessages(const std::vector<MessageEnvelope>& mail);
    void HandleMoveMessages(const std::vector<MessageEnvelope>& mail, const std::string& folder);
    void HandleMarkMessages(const std::vector<MessageEnvelope>& mail, bool read);
    void HandleSetNeedsAnswer(const MessageEnvelope& env, bool needsAnswer);
    // Leave the mailing list a message came from, the way its List-Unsubscribe
    // header asks (one-click POST, web page or a message to send); the body is
    // downloaded first when it is not cached yet.
    void HandleUnsubscribe(const MessageEnvelope& env);
    void UnsubscribeWith(const MessageEnvelope& env, const std::string& raw);
    // Like RunMailboxAction, but for a passive, best-effort op: it does not
    // Refresh() on success (so the list selection is not bounced to the top) and
    // it stays silent on failure. Used by mark-read-on-open.
    // `onDone`, when given, runs on the UI thread with the outcome (a failed
    // sign-in included). False when the op could not be started (no server, no
    // sign-in, no plug-in): `onDone` does not run then.
    bool RunMailboxActionQuiet(const std::string& accountId,
                               std::function<SyncOutcome(SyncEngine&, const std::string& serverUrl,
                                                         const UltraNetMailOptions&)> op,
                               std::function<void(const SyncOutcome&)> onDone = nullptr);
    // When a mailbox/sync op failed because an OAuth account's stored sign-in is
    // dead (the refresh token was expired or revoked — Google's invalid_grant),
    // show a "sign in again" prompt whose Retry re-runs the browser consent and
    // then `onReauthed`, and return true. Returns false for any other failure so
    // the caller shows its normal error. `provider` is "" for password accounts.
    bool MaybeOfferReauth(const std::string& accountId, UltraNetResultCode code,
                          const std::string& provider,
                          std::function<void()> onReauthed);
    // The name of the account's folder with the given special-use role, or "".
    std::string FolderWithRole(const std::string& accountId, FolderRole role) const;
    // How a folder of the account reads ("Drafts" for "INBOX.Drafts"), by the
    // separator its server lists (UltraMailFolderNames).
    std::string FolderLabel(const std::string& accountId, const std::string& folder) const;
    // Open the raw .eml source of a message in a read-only window.
    void OpenSourceViewer(const std::string& subject, const std::string& raw);
    // Queue a draft in the outbox (UltraMail's local store, which survives a
    // crash or a restart), then send it in the background - saving a copy to
    // the account's Drafts folder first, kept there until it has gone out -
    // and report the outcome. True once the message is safely in the outbox,
    // so its compose window can close; false when it was not queued (no
    // recipient, no outbox) and the draft would be lost with the window.
    // `replacesOutboxId`: the waiting message this one corrects, deleted
    // from the outbox (and from Drafts) once this one is queued.
    bool HandleSendDraft(const Draft& draft, int64_t replacesOutboxId = 0);
    // The Outbox window (toolbar "Outbox (N)"): the waiting messages, with
    // Send now, Edit and Delete. One at a time.
    void OpenOutbox();
    // The toolbar button's count (hidden when nothing waits) and the open
    // Outbox window's list, after anything that changes the outbox.
    void RefreshOutbox();
    // Delete asks first; the message and its Drafts copy go on a worker.
    void ConfirmDeleteFromOutbox(int64_t id);
    // `quiet`: no word on the outcome (Edit's replacement). A Drafts copy the
    // server cannot be reached for now is deleted by a later pass.
    void DeleteFromOutbox(int64_t id, bool quiet);
    // Runs `action` once no outbox job runs or waits (now, when idle).
    void WhenOutboxIdle(std::function<void()> action);
    // A waiting message in a compose window, to correct and send again.
    void EditFromOutbox(int64_t id);
    // Send what waits in the outbox (the Retry button's action), opening the
    // vault first. `recipients` names the message in the report ("" = the
    // outbox as a whole).
    void RetryOutbox(const std::string& fromAddr, const std::string& recipients = "");
    // "Add to contacts" / "Edit contact" from the message list's menu: the
    // contact editor for the message's sender, prefilled from the message
    // when new, loaded from the address book by address when not.
    void EditSenderContact(const MessageEnvelope& m, bool isNew);
    // File a message's sender in a section or group (adding it first when new).
    void AddSenderToContactGroup(const MessageEnvelope& m, const ContactPlace& place);
    // With the vault open: send the outbox in the background and report. When
    // nothing can be sent now (no SMTP plug-in, no outgoing server), the Drafts
    // copies are still saved and the reason is reported. Split out of
    // HandleSendDraft because unlocking is answered through a dialog.
    void SendQueued(const std::string& fromAddr, const std::string& recipients);
    // A message was not sent: a warning with Retry, saying why and where the
    // message is kept (the Drafts folder and the outbox, or the outbox only).
    void ReportNotSent(const std::string& fromAddr, const std::string& recipients,
                       const UltraNetResult& why, const Outbox::FlushStats& stats);
    // Automatic retry of the outbox: a light timer runs a silent pass when
    // OutboxRetryClock says one is due (nothing else sending, the vault open).
    void StartOutboxRetryTimer();
    void AutoRetryOutbox();
    // After a pass: the next automatic one is scheduled, or the retries end
    // when nothing waits any more.
    void NoteOutboxPass();
    int OutboxPending() const;
    // Deleted messages whose Drafts copies are still to be removed.
    int OutboxWithdrawn() const;
    // The IMAP side of the server copies for a send worker: the IMAP plug-in
    // (null without it) and, from a snapshot of the accounts taken here on the
    // UI thread, each account's server, Drafts and Sent folders and sign-in.
    ServerCopies MakeServerCopies();

    // The keys for signed and encrypted mail (UltraMailSecureMime.h): the
    // accounts' S/MIME identities in the vault, correspondents' certificates
    // in the address book. OpenPGP's are GnuPG's own.
    SecureKeys MakeSecureKeys();
    // The account's S/MIME certificate in a few words ("" for none), and
    // importing one from a PKCS #12 file (Account Settings).
    std::string SmimeSummary(const std::string& accountId) const;
    // The account's mail security: in a few words (Account Settings' row),
    // saved (and the keys the reading pane and the outbox use refreshed), and
    // the dialog that edits it - from Account Settings and at the end of
    // adding an account (`intro`, `cancelLabel`). `done` gets the new summary
    // after a save; `closed` runs once the dialog is gone, whichever way.
    std::string SecuritySummary(const std::string& accountId) const;
    void SaveSecurity(const std::string& accountId, const AccountSecurity& security);
    void ShowSecurityDialog(const std::string& accountId, UltraCanvas::UltraCanvasWindowBase* parent,
                            const std::string& intro, const std::string& cancelLabel,
                            std::function<void(const std::string& summary)> done,
                            std::function<void()> closed = nullptr);
    void ImportSmimeCertificate(const std::string& accountId, UltraCanvas::UltraCanvasWindowBase* parent,
                                std::function<void(const std::string& summary)> done);
    // A certificate from a good, vouched-for signature of `address`: kept.
    void LearnCertificate(const std::string& address, const std::string& certificatePem);

    // Run `onUnlocked` with the credential vault open, prompting for the Primary
    // Password first when it is still locked (and re-prompting on a wrong one).
    // `onUnlocked` does not run if the user cancels or the vault cannot open.
    void EnsureVaultUnlocked(std::function<void()> onUnlocked,
                             const std::string& errorText = {});

    // Auto-collect senders of a folder's messages into the address book.
    void CollectContacts(const std::string& accountId, const std::string& folder);
    // File the known services among `mail`'s senders whose domain the stored
    // scan verdict proves (ContactCollector::CollectSenders). Run after each
    // sync over its new mail and the newest held, whose bodies may have come
    // only now.
    void CollectServices(const std::string& accountId, const std::string& folder,
                         const std::vector<MessageEnvelope>& mail);
    // The same for one message whose body was just downloaded (opened, or
    // fetched to unsubscribe).
    void CollectServiceOf(const MessageEnvelope& m);
    // How many of the newest inbox messages CollectServices looks at after a
    // sync: the window SyncEngine::FetchMissingBodies fills.
    static constexpr int kCollectNewest = 100;
    // Register every account with the scheduler and start the periodic
    // background sync timer (only when the IMAP plug-in is available). Safe to
    // call again after an account was added: accounts already registered keep
    // their last-sync time and the timer is started once.
    void StartBackgroundSync();
    // Every account's check interval from the preferences (Settings > Mail >
    // New mail): the next tick of the sync timer follows it.
    void ApplyCheckMailInterval();
    // Sync the accounts the scheduler reports as due (called from the timer),
    // or every account when `force` is set (the Reload button).
    void RunSyncs(bool force);
    // A background sync could not reach the server: sync the accounts whose
    // grace period is running again after kOfflineRetrySec (see OfflineGrace).
    void ScheduleOfflineRetry();
    void RetryUnreachableAccounts();
    // The computer woke from sleep (WakeDetector): forget the offline grace
    // from before the sleep and check every account shortly after, once the
    // network has had a moment to come back.
    void OnWokeFromSleep();
    // At start and after a wake: when the last connection to a mail server
    // is more than ten minutes old, the computer was most likely switched off,
    // and alerts about failed background checks wait for the period chosen in
    // Settings > Mail > Connection (SwitchOnQuiet). `when` names the moment in
    // the timing trace.
    void BeginSwitchOnQuiet(const std::string& when);
    // A background check of the account failed: true when its alert is held
    // back because that period is running (the account is checked again when
    // it ends, and reported then if it still fails).
    bool HoldForSwitchOn(const std::string& accountId);
    // When the period ends, the accounts held back are checked once more, as
    // a background sync.
    void ScheduleSwitchOnRecheck();
    void RecheckHeldAccounts();
    // A mail server was reached: remember when, in the data folder too
    // (kLastConnectedFileName), at most once every kLastConnectedWriteSec.
    void RememberConnected();
    // Check every account now, as a background sync (no alerts for a network
    // that is not up yet - the offline grace applies).
    void SyncAllInBackground();
    // Sync one account now — the first sync right after it was added.
    void SyncAccount(const std::string& accountId);
    // Fetch one folder's messages now (envelopes + bodies), on a worker. Backs
    // the lazy load when a non-inbox folder is first opened and the Reload of a
    // folder other than the inbox. No-op without the IMAP plug-in / an unlocked
    // vault / known servers. False when it was not started.
    enum class FolderFetch {
        Asked,       // Reload: a failure is reported at once
        Opened,      // the folder was opened: a server that cannot be reached
                     // gets the grace period of a background sync
        Background   // nobody waits for it (ContinueFolders): no alert, and
                     // the status line only once there is something to fetch
    };
    bool SyncFolder(const std::string& accountId, const std::string& folder, FolderFetch cause);
    // Download the bodies of `folder` that are not here yet, on a worker of
    // its own: those the check just finished left (`bodiesLeft`), and what an
    // earlier run was closed or cut off from. Checks for new mail go on
    // beside it. Once per folder at a time, and not again in this run when
    // everything is here; called after every check, so one that broke off
    // goes on after the next.
    void ContinueHistory(const std::string& accountId, const std::string& folder, int bodiesLeft);
    // The account was removed, or has another server: its downloads end.
    void StopHistory(const std::string& accountId);
    // An account just added (FolderDownload::Ask) is connected and its inbox
    // is on its way: ask whether the other folders are to be downloaded as
    // well. Beside the window, not over it: the account can be used, and the
    // question answered later. Closed without an answer it is a no; UltraMail
    // quit before that asks again after its next check.
    void AskFolderDownload(const std::string& accountId);
    // Saves the choice; a "no" ends a download of the folders that is running.
    // It does not start one: ContinueFolders.
    void SetFolderDownload(const std::string& accountId, FolderDownload choice);
    // Goes on with the folders beside the inbox of an account that wants them
    // all (FoldersToDownload), one at a time and after the inbox: the list of
    // messages with the newest texts (SyncFolder), then the older texts
    // (ContinueHistory). Once per run each, so mail sorted into a folder
    // elsewhere is there after a start too. Called after every check and
    // whenever a folder is through; does nothing while one is running.
    void ContinueFolders(const std::string& accountId);
    // The list of a folder ContinueFolders fetched is back.
    void FolderListed(const std::string& accountId, const std::string& folder,
                      const SyncOutcome& outcome);
    // A folder's download has ended, one way or the other: on to the next.
    void FolderEnded(const std::string& accountId, const std::string& folder,
                     const SyncOutcome& outcome);
    // The folder of the account ContinueFolders is at; null while it is at none.
    struct FolderPass;
    FolderPass* PassAt(const std::string& accountId, const std::string& folder);
    // How many messages of the account its downloads still have to bring.
    int HistoryLeft(const std::string& accountId) const;
    // The throttle in front of SyncFolder for a passive refresh (a folder
    // opened, an account switched to): skipped while that folder is being
    // fetched or was fetched less than kFolderResyncSec ago. The inbox is also
    // being fetched while the account's own check runs.
    void RefreshFolderSoon(const std::string& accountId, const std::string& folder);
    // The reading pane shows a message whose body is not downloaded (its
    // download failed, or the sync has not got to it): fetch it now, on a
    // worker, and show it when it arrives. Quiet - no prompt, no alert.
    void FetchMissingBody(const MessageEnvelope& env);
    std::set<std::string> bodyFetchInFlight_;   // MessageKey
    // The messages around the one being read that are not downloaded
    // (MailView::onPrefetchBodies): downloaded one after another, on one
    // connection beside whatever sync is running. A message opened meanwhile
    // does not wait for them: FetchMissingBody has its own.
    void PrefetchBodies(std::vector<MessageEnvelope> messages);
    void PrefetchNext();
    PrefetchQueue prefetch_;
    // Run the given accounts through the SyncService on worker threads and
    // report the outcome on the UI thread. `userInitiated` syncs (Reload, a new
    // account) always say why nothing was fetched; timer syncs say so once.
    void SyncAccounts(const std::vector<ScheduledAccount>& targets, bool userInitiated);
    // Before a sync of the account's inbox: what it already holds, so the
    // mail above that is news (NewMailTracker).
    void BeginNewMail(const std::string& accountId);
    // After it, done or failed: put a notification on screen for the new
    // mail it stored (Settings > Display > Notifications), through
    // UltraMessage, which hands it to the desktop's notification server.
    void AnnounceNewMail(const std::string& accountId, const SyncOutcome& outcome);
    // A click on one of those notifications: the window to the front and the
    // mail it announced on screen - the message, or the account's inbox when
    // it announced several.
    void OpenFromNotification(const std::string& notificationId);
    // The same click when Windows hands it to UltraMail's notification
    // activator (UltraCanvasNotificationActivation.h): the mail the
    // notification's launch string names, else the one its id is known for.
    void OpenFromActivation(const UltraCanvas::NotificationActivation& click);
    // The window to the front and the target on screen; the same target asked
    // for again within a few seconds (one click by the bus and by the
    // activator) is shown once.
    void OpenNotificationTarget(const NewMailTarget& target);
    // The IMAP plug-in as the mailbox interface, or null when it is not loaded.
    IMailboxProtocolPlugin* ImapPlugin() const;
    // The JMAP plug-in as the mailbox interface, or null when it is not loaded.
    IMailboxProtocolPlugin* JmapPlugin() const;
    // The plug-in an incoming server of that protocol is read with: the IMAP
    // one for IMAP, the JMAP one for JMAP; null when it is not loaded.
    IMailboxProtocolPlugin* MailboxPluginFor(MailProtocol protocol) const;
    // Whether any mailbox plug-in is loaded at all (the live sync loop and
    // the passive body fetch need one; which one is decided per account).
    bool AnyMailboxPlugin() const;
    // Explain that no mail can be fetched because the plug-in for that
    // protocol was not found, naming the directory that was searched.
    void ReportMissingMailboxPlugin(MailProtocol protocol);
    // Where the UltraNet plug-in DSOs are: ULTRAMAIL_PLUGIN_DIR, else
    // UltraNet's own default - the first Plugins/UltraNet directory next to
    // (or up to two levels above) the executable - so the app finds its
    // plug-ins wherever it is started from, not only from the build directory.
    static std::string ResolvePluginDirectory();

    // Session-lifetime: the master password is entered once, and the derived
    // key lives only while the app runs.
    CredentialVault vault_{""};
    // The key the stored mail is encrypted with (UltraMailStorage.h); nullptr
    // while there is no vault to keep it in.
    std::shared_ptr<const UltraCryptSecureBuffer> storageKey_;
    // Cleared when the app goes: the thread sealing an earlier version's
    // message files stops at the next one.
    std::shared_ptr<std::atomic<bool>> bodiesAlive_ = std::make_shared<std::atomic<bool>>(true);
    // OAuth2 sign-in + token refresh for providers that need it (Gmail).
    MailOAuth       oauth_;

    LocalStore store_;
    // The same mail.db on a connection of its own, for the worker threads
    // (sync, folder fetch, mailbox actions). A connection runs one statement
    // at a time, so with one shared connection the UI thread queued behind
    // every row a sync wrote: switching accounts mid-sync took 10-20 seconds.
    // Under WAL (LocalStore::Open) the UI's reads never wait for these writes.
    LocalStore workerStore_;
    ContactStore contacts_;
    // Sender icons (the registry's services, and other senders' websites),
    // under <cacheDir>/sender-icons. Read by the badge on the UI thread,
    // filled by the cache's own loader threads when the list asks for a row
    // it paints; the class is internally locked for exactly that.
    SenderIconCache senderIcons_;
    OutboxStore outbox_;
    // The messages kept instead of sent, on this computer only (drafts.db).
    DraftStore  drafts_;
    // Cloud storage (UltraCloud): accounts + secrets behind the composer's
    // "Attach cloud link". The secrets live in the mail vault (vault_) under
    // "cloud.<accountId>.*"; MigrateCloudSecrets() carries the obfuscated
    // cloud-vault/ files of earlier releases into it once it is unlocked.
    // Shared rather than owned: the service keeps the two stores alive, and
    // the cloud link picker's uploads, listings and add-account sign-ins hold
    // the service until they end - which can be after the compose window, or
    // the application, has closed.
    std::shared_ptr<UltraCloud::AccountStore> cloudAccounts_ =
            std::make_shared<UltraCloud::AccountStore>();
    std::shared_ptr<UltraCloud::VaultSecretStore> cloudSecrets_;
    std::shared_ptr<UltraCloud::CloudService> cloud_;
    std::vector<Account> accounts_;
    std::vector<AccountStatus> status_;
    // Non-empty when a store the app needs could not be opened; the matching
    // entry point alerts instead of returning silently.
    std::string contactsError_;
    std::string outboxError_;
    std::string draftsError_;
    // Accounts whose failing sync has been alerted, so a broken server does not
    // raise an alert on every timer tick - per account: one shared flag used to
    // silence every other account's failures (and this account's, after
    // another's) until some sync succeeded.
    std::set<std::string> syncErrorReported_;
    // Holds back the alert for a background sync that could not reach the
    // server until the account has stayed unreachable for the grace period:
    // right after the computer starts the network is often not up yet, and
    // that first failure is a false alarm. Keyed on NowMonotonicSec().
    OfflineGrace offline_;
    bool         offlineRetryPending_ = false;
    // How soon an unreachable account is tried again while its grace period
    // runs, so mail arrives soon after the network does.
    static constexpr int64_t kOfflineRetrySec = 60;
    // After the computer was switched on, the alerts of failed background
    // checks wait for Settings > Mail > Connection's period (see
    // SwitchOnQuiet). Keyed on NowMonotonicSec().
    SwitchOnQuiet switchOn_;
    bool          switchOnRecheckPending_ = false;
    // When a mail server was last reached (wall clock, epoch seconds; 0 =
    // never on record), kept in <data>/last-connected for the next start,
    // and when that file was last written.
    std::string lastConnectedPath_;
    int64_t     lastConnected_        = 0;
    int64_t     lastConnectedWritten_ = 0;
    static constexpr int64_t kLastConnectedWriteSec = 60;
    // The locked-vault warning, once per run of locked rounds.
    bool vaultLockReported_ = false;
    // The last sync failure per account ("Could not fetch mail for …: reason"),
    // shown on the status line whenever that account is the selected one;
    // cleared by its next successful sync.
    std::map<std::string, std::string> accountError_;
    // The status line for the selected account: its last failure if it has
    // one, else "Up to date".
    void ShowAccountStatus();
    // Outbox work (RunOutboxJob): true while a job runs on its worker.
    bool outboxFlushInFlight_ = false;
    OutboxRetryClock outboxRetry_;          // when the outbox tries again by itself
    bool outboxRetryTimerStarted_ = false;
    struct PendingOutboxJob {
        OutboxJob             job;
        std::string           status;
        std::function<void()> onDone;
    };
    std::vector<PendingOutboxJob> pendingOutboxJobs_;
    // Messages a queued DeleteFromOutbox will delete: a pass that fails to
    // send one of them does not warn about it.
    std::set<int64_t> outboxDeleting_;
    // Run once the queue is empty (WhenOutboxIdle).
    std::vector<std::function<void()>> whenOutboxIdle_;

    // App-wide view preferences (reading pane on/off), remembered between runs
    // in preferences.ini under the data directory.
    Preferences prefs_;
    // The warning-strip kinds the reading pane was last given, so a settings
    // change re-shows the message only when they changed.
    WarningStripOptions shownWarningStrip_;
    std::string prefsPath_;
    // Per-folder resync bookkeeping, keyed by (accountId + "\n" + folder).
    // Opening a folder always refreshes it from the server, but throttled: a
    // repeat open within kFolderResyncSec of the last one is skipped, and a
    // folder already being fetched is not fetched again.
    std::map<std::string, int64_t> folderSyncedAt_;      // key -> monotonic seconds
    std::set<std::string>          folderSyncInFlight_;  // key currently fetching
    // The older mail of a folder being downloaded (ContinueHistory), and the
    // folders whose mail is all here, for this run; keyed like the above.
    struct HistoryDownload {
        std::atomic<bool> stop{false};   // set on the UI thread, asked on the worker
        int  left  = 0;                  // messages still to come; 0 = none, or not known yet
        bool again = false;              // a check left more meanwhile
    };
    std::map<std::string, std::shared_ptr<HistoryDownload>> history_;
    std::set<std::string>                                   historyComplete_;
    // Where ContinueFolders is, per account.
    struct FolderPass {
        std::string           current;          // the folder being downloaded; "" = none
        std::string           label;            // its name as a person reads it
        bool                  working = false;  // something was fetched: the status line says so
        std::set<std::string> failed;           // not tried again before the next check
    };
    std::map<std::string, FolderPass> folderPass_;
    std::set<std::string>             folderQuestionOpen_;   // accounts being asked about
    // Do not re-hit the server for a folder opened again within this window.
    static constexpr int64_t kFolderResyncSec = 15;
    // Seconds on a steady clock (wall-clock jumps must not affect the throttle).
    static int64_t NowMonotonicSec() {
        return std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    std::string dataDir_;
    std::string cacheDir_;
    std::string attachmentDir_;   // <cache>/attachments: copies for the viewer, pruned
    std::string mailDir_;
    // The plug-in directory the registry was pointed at (for diagnostics).
    std::string pluginDir_;
    // True once the periodic sync timer runs, so StartBackgroundSync() can be
    // called again (after an account is added) without starting a second one.
    bool        syncTimerStarted_ = false;

    // ---- Push (a JMAP account's event source) ---------------------------
    // One watch per JMAP account (IMailboxProtocolPlugin::WatchMailbox): the
    // server reports a change and the account is checked at once, next to
    // the regular interval, which stays as the safety net. Kept on the sync
    // tick (MaintainPushWatches): opened once the vault is usable, reopened a
    // minute after one ended, ended for an account that is gone or no
    // longer JMAP. All on the UI thread; the plug-in's callbacks post here.
    struct PushWatch {
        UltraNetHandle handle = UltraNetInvalidHandle;
        std::string    serverUrl;
    };
    std::map<std::string, PushWatch>  pushWatches_;
    std::set<std::string>             pushStarting_;   // a worker is opening one
    std::map<std::string, int64_t>    pushRetryAt_;    // steady seconds; not before
    // False once the app is going: a callback that arrives later does nothing.
    std::shared_ptr<std::atomic<bool>> pushAlive_ = std::make_shared<std::atomic<bool>>(true);
    void MaintainPushWatches();
    void StartPushWatch(const Account& account, const DiscoveryResult& settings,
                        const std::string& serverUrl, IMailboxProtocolPlugin& mailbox);
    void StopPushWatch(const std::string& accountId);
    // A change the server announced: the account is checked now, quietly
    // (a failure goes the way of a timer check, never an alert of its own).
    void SyncAccountFromPush(const std::string& accountId);
    // Notices a wake from sleep from a short periodic timer (started with the
    // sync timer), so mail is checked right after the computer wakes.
    WakeDetector wake_;
    bool         wakeCheckPending_ = false;   // a post-wake sync is scheduled

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    // The answer to GuardQuitDuringTransfers' question: "Quit anyway" lets the
    // close it repeats go through. While the question is open, a second close
    // does not ask it again.
    bool quitConfirmed_ = false;
    int themeHandler_ = 0;   // UltraCanvasTheme::AddChangeHandler, removed in the destructor
    bool quitQuestionOpen_ = false;
    // The account view root; hidden while the start page is up (no account
    // configured) and shown once the first account exists.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> accountView_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    reloadButton_;
    // A one-line status at the bottom of the account view saying what the app is
    // doing ("Checking <account>…", "Receiving messages… (N)", "Up to date").
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     statusLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     linksLabel_;
    std::string                                        linksSummary_;
    std::shared_ptr<UltraCanvas::UltraCanvasBusyIndicator> busyIndicator_;
    std::shared_ptr<UltraCanvas::UltraCanvasBadge>     connectionBadge_;
    // What the last contact with each account's mail server came to, for the
    // connection pill. Wall-clock times, since they are shown to the user.
    struct ConnectionInfo {
        ConnectionState state = ConnectionState::Unknown;
        std::string     reason;         // the last failure's message
        std::time_t     lastOk = 0;     // last successful contact, 0 = none this run
        std::time_t     lastTry = 0;    // last attempt, 0 = none this run
        int             failures = 0;   // in a row, since the last success
        // How many messages the server's inbox held at the last contact (its
        // STATUS), -1 when not known: set beside what the list shows, it
        // tells mail that never reached this server from mail not fetched.
        int             serverInbox = -1;
    };
    std::map<std::string, ConnectionInfo> connection_;
    int                                                mailboxActionsInFlight_ = 0;
    // Cumulative messages streamed in during the current run of syncs (for the
    // "Receiving messages… (N)" status); reset when the last sync ends.
    int                                                statusReceived_ = 0;
    std::string     selectedAccount_;   // the account the mail view shows
    int             syncsInFlight_ = 0;
    // The accounts whose sync (SyncAccounts) is running: a check that falls
    // due while the last one has not finished - a short interval, a slow
    // server, a first download - is skipped, not run a second time beside it.
    std::set<std::string> accountSyncsInFlight_;
    StartPage       startPage_;
    AccountBar      accountBar_;
    MailView        mailView_;
    ContactsView    contactsView_;
    // One per open compose window - its window and its own view. The view is
    // a shared_ptr because the dialogs it opens hold it weakly.
    struct ComposeSession {
        std::shared_ptr<UltraCanvas::UltraCanvasWindow> window;
        std::shared_ptr<ComposeView>                    view;
        int64_t editsOutboxId = 0;   // held while this window corrects it
        int64_t localDraftId = 0;    // the kept draft it writes on; 0 = none yet
    };
    std::vector<ComposeSession> composers_;
    SyncScheduler   scheduler_;
    // New mail to the desktop feed (UltraMessage mail.message); fed from the
    // sync workers' progress callbacks. Also posts the new-mail notification.
    FeedPublisher   feed_;
    // Which of the stored messages are news, per account, until its sync ends.
    NewMailTracker  newMail_;
    // What a click on a notification opens, by the notification's bus id
    // (UI thread only).
    using NotificationTarget = NewMailTarget;
    std::map<std::string, NotificationTarget> notificationTargets_;
    // The target last opened from a notification, and when: one click can
    // arrive by the bus and by the activator.
    NotificationTarget lastOpenedTarget_;
    std::chrono::steady_clock::time_point lastOpenedAt_{};
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasWindow>> viewerWindows_;
    // The Contacts window while it is open (one at a time).
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> contactsWindow_;
    // The Outbox window while it is open (one at a time), and the toolbar
    // button that opens it - shown while messages wait.
    OutboxView      outboxView_;
    std::shared_ptr<UltraCanvas::UltraCanvasWindow> outboxWindow_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> outboxButton_;
    // Attachments open in the framework's media viewer (images, PDF, office
    // sheets, text, audio, video, fonts, …); one window, reused per attachment.
    std::unique_ptr<UltraCanvas::UltraCanvasMediaViewerWindow> attachmentViewer_;
    bool            startupFinished_ = false;
    // A body the message shown at start lacks, fetched by FinishStartup.
    std::optional<MessageEnvelope> pendingBodyFetch_;
    // TraceFrame: frames still to report in full, what they are timed from
    // ("the click on work") and when that was (Trace::NowSeconds).
    int             traceFramesLeft_ = 0;
    int             traceFrameCount_ = 0;
    std::string     traceAfter_;
    double          traceSince_ = 0;
};

} // namespace UltraMail
