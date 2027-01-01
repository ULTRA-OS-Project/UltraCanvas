# UltraMail

The ULTRA OS mail application. Full concept and design:
[`Docs/UltraMail/Concept.md`](../../Docs/UltraMail/Concept.md). How to sign
in to each email provider (passwords, app passwords, the browser sign-in and
its OAuth client setup): [`Docs/UltraMail/AccountSetup.md`](../../Docs/UltraMail/AccountSetup.md).

This app versions itself: [`Docs/UltraMail/CHANGELOG.md`](../../Docs/UltraMail/CHANGELOG.md).

UltraMail is built on **UltraCanvas** (UI) and the **UltraNet** (SMTP/IMAP/JMAP/POP3)
and **UltraDatabase** (local store) modules. An account's incoming server is
IMAP or JMAP - found by discovery (SRV `_jmap._tcp`, `/.well-known/jmap`)
or chosen on its settings page; both drive the same engine, and a JMAP
account without an SMTP server sends through JMAP.

> **Status (Phase 1–2, in progress):** the headless **engine** is implemented
> and tested — LocalStore, MIME codec + attachment cache, contact store,
> account auto-discovery + credential vault, and the **SyncEngine** that drives
> an IMAP mailbox into the store (folders, incremental envelopes with
> needs-answer, cached bodies, flag mirroring). The **UI** has the main window
> (a first-run **start page** — logo, title, "Add email account" — until the
> first account exists; then the **account bar** — one summary strip with the
> provider initial, the account name and the New today / Unread / Waiting for
> reply counters, or a tile per account — next to the New email / Reload email
> / Contacts / Add account buttons, and below it the **inbox list | message
> details** split), the setup wizard (with discovery), the attachment strip →
> MediaViewer, the contact manager, and the **composer** (New email / Reply,
> Send through a **persistent outbox**). On startup the app
> brings up the UltraNet plug-in registry: the SMTP/IMAP DSOs are looked for in
> `Plugins/UltraNet` next to the executable (or up to two levels above it, then
> the working directory); `ULTRAMAIL_PLUGIN_DIR` overrides. A new account fetches
> its inbox as soon as its password is in the vault, and can be used while its
> mail comes in: the folders first, then the list of messages and the text of
> the newest 100, and the **older messages in the background** beside the
> checks for new mail (`SyncEngine::DownloadHistory`). Once its inbox is coming
> in, UltraMail asks whether the **other folders** are to be downloaded in the
> background too (*Only the inbox* / *Download all folders*); it can be changed
> in Account Settings, and the folders then follow the inbox one at a time
> (`FoldersToDownload`: Sent, Drafts, the account's own, Trash, Junk, All Mail).
> A folder that is not downloaded is fetched when it is opened. A **background-sync
> scheduler** (per-account intervals) then drives the SyncService on a UI timer
> once the IMAP plug-in is present, and the address book **auto-collects** the
> people you correspond with. When mail cannot be fetched — no IMAP plug-in, no
> known server for the address, no stored password, a rejected login — Reload
> and the first sync say so instead of doing nothing. A background sync that
> cannot reach the server at all — or a folder opened while it cannot — is
> the exception: right after boot that is the network not being up yet, so it
> is retried every minute and reported
> only once the account has stayed unreachable for ten minutes
> (`OfflineGrace` in `UltraMailSyncScheduler.h`). And when UltraMail starts,
> or the computer wakes, more than ten minutes after it last reached a mail
> server (remembered in `last-connected` in the data folder), the computer was
> most likely switched off: for two minutes (*Settings > Mail > Connection*) no
> failure of a background check raises an alert, whatever its reason, and the
> accounts held back are checked again afterwards (`SwitchOnQuiet`). A **connection pill** at
> the right end of the status line shows the selected account's last contact
> with its server (Not checked / Checking… / Connected / Offline / Failed);
> its tooltip has the server, the times and the reason.
> Every message row carries a **sender badge** left of its subject — the
> service's icon for a known sender, otherwise the sender's initial, framed in
> the colour of the verdict (contact / business contact / new / advertisement /
> spam / scam) — and each downloaded body is **scanned for phishing markers**
> and for the patterns of known scams (romance scams, advance-fee letters,
> cryptocurrency scams) once, where it is cached, with the verdict kept in the
> local store; any mail about cryptocurrency gets a word of caution. See
> [`Docs/UltraMail/SenderBadges.md`](../../Docs/UltraMail/SenderBadges.md).
> HTML message bodies are **rendered natively** in the preview through the
> HTMLReader element builder over the UltraCanvas **CSSLayout** engine (block +
> inline layout, headings, lists, links, colors — no web view); plain-text
> bodies show in a read-only text area. Still to come: a live login-verify
> against a real server.

## The look and the language

UltraMail is light or dark as the desktop is - Windows' and macOS' light or
dark mode, the desktop's theme on Linux - or as *Look* on UOS-Settings'
Appearance page says, in the desktop's font and size: every colour and
text size of its own (`ui/UltraMailTheme.h`) is a role of the framework
theme, read when a window is built. The elements that follow the theme by
themselves take a change while UltraMail runs at once; the surfaces set
when a window was built take it at the next start.

Every text it shows goes through `Tr` (UltraLocalisation): its own set is
`media/locale/<lang>/UltraMail.json` over the Communication base set and
the standard set, and *Translate UltraMail...* on the Settings page opens
the localisation editor on them. The engine's signature verdicts are
English for now (the engine library stands apart from the framework).

## Layout

```
Apps/UltraMail/
  engine/                         headless — depends on UltraDatabase + UltraNet
    UltraMailTypes.{h,cpp}        Account / Folder / MessageEnvelope, flags,
                                  FolderRole, AccountStatus (info-tile rollup)
    UltraMailLocalStore.{h,cpp}   account/folder/message index on UltraDatabase:
                                  schema migrations, upserts, flag updates,
                                  the needs-answer rule, per-account rollups
    UltraMailMimeCodec.{h,cpp}    raw message -> display body + attachments
                                  (wraps UltraNet_MimeParse)
    UltraMailAttachmentCache.{h,cpp} attachment bytes -> sanitised cache file
                                  (so a path-based viewer can open it)
    UltraMailContacts.{h,cpp}     Contact / email / phone types + sections
                                  (Family / Friends / Work / Leisure / Services)
    UltraMailContactStore.{h,cpp} the address book on UltraDatabase: sectioned
                                  contacts, emails/phones, counts, search
    UltraMailSyncEngine.{h,cpp}   drives an IMailboxProtocolPlugin (IMAP or
                                  JMAP, by the account's protocol) into
                                  LocalStore: folders, incremental envelopes,
                                  .eml body cache, two-sided flag changes;
                                  RefreshFolder also reconciles with the
                                  server's list and fetches what an earlier
                                  sync missed (by UID, blank rows, bodies),
                                  the bodies of the newest 100 only;
                                  DownloadHistory brings the other bodies,
                                  newest first, beside the checks;
                                  CreateFolder / DeleteFolder (IMAP CREATE /
                                  DELETE, then the folder list again)
    UltraMailPrefetch.{h,cpp}     messages made ready before they are opened:
                                  PrefetchRows (5 below the one being read, 2
                                  above), MessagePreparer (reads, decrypts and
                                  parses them on a thread), PreparedMessages
                                  (the last 16, at most 48 MB), PrefetchQueue
                                  (downloads those not here, one at a time)
    UltraMailWorkers.{h,cpp}      StartWorker: a thread for what must not hold
                                  the window, counted; WaitForWorkers lets them
                                  end before the program lets go of the stores
    UltraMailMessageSort.{h,cpp}  the message list's order (sender, kind of
                                  sender, subject without Re:/Fwd:, date)
    UltraMailFolderNames.{h,cpp}  how a folder name reads: its levels by the
                                  server's separator ("INBOX.Drafts" -> Drafts),
                                  decoded from modified UTF-7; NewFolderName
                                  (a typed name placed and encoded, or why
                                  not), CanDeleteFolder, and
                                  FoldersToDownload (which folders the
                                  background download takes, in which order)
    UltraMailDiscovery.{h,cpp}    account auto-discovery: provider presets +
                                  Mozilla-autoconfig XML (over UltraNet HTTP);
                                  ForAccount (stored settings, else presets)
    UltraMailCredentialVault.h    per-account secrets out of the config: a
                                  password or an OAuth2 token set, in the
                                  framework's UltraVault::DeviceKeyVault with
                                  UltraMail's profile (ultramail.vault,
                                  device.key, keys mail.ultramail.<account>)
    UltraMailStorage.{h,cpp}      the stored mail encrypted at rest: the storage
                                  key in the vault, a key per database file
                                  (UltraDatabase's encrypted SQLite) and one for
                                  the message files (sealed .eml); converting an
                                  earlier version's plain files
    UltraMailSecureMime.{h,cpp}   signed and encrypted mail: OpenSecureMessage
                                  (decrypt, check signatures, S/MIME and
                                  OpenPGP, nested), SecureOutgoingMessage
                                  (sign / encrypt to recipients and sender),
                                  PKCS #12 import, the raw-MIME helpers
    UltraMailSecureBackends.h     the byte work behind it, one file per library:
    UltraMailSmime.cpp              S/MIME on UltraCrypt's X.509 and CMS
                                    (UltraCryptX509.h); the verdicts in words
    UltraMailOpenPgp.cpp            OpenPGP on GPGME (ULTRAMAIL_HAVE_OPENPGP);
                                    stubs where the library is not found
    UltraMailSecureKeys.{h,cpp}   the account's S/MIME identity in the vault
                                  (<account>.smime.cert / .smime.key);
                                  RemoveAccountSecrets
    UltraMailAccountRemoval.{h,cpp}  deleting an account: RemoveAccountData takes
                                  everything kept for it out of the three
                                  databases, the vault and the message files;
                                  FinishAccountRemovals deletes at the next
                                  start what could not go then, and once, after
                                  the update, what versions before mail.db's
                                  schema 15 left behind. A store that
                                  keeps something per account belongs in
                                  AccountHoldings
    UltraMailOAuth.{h,cpp}        OAuth2 sign-in (Gmail, Outlook, Yahoo): provider
                                  table, the sign-in service, app registration
                                  (env / oauth.ini), sign-in +
                                  token refresh, credentials for IMAP/SMTP
    UltraMailDraftStore.{h,cpp}   the messages kept instead of sent (drafts.db,
                                  encrypted): Save / Load / List / Remove, and
                                  how one stands in the message list
    UltraMailComposer.{h,cpp}     Draft model + Reply/Forward/New builders
                                  (Re:/Fwd:, quoting, threading headers)
    UltraMailSignature.{h,cpp}    the account signature in a draft: plain text
                                  below "-- ", HTML as rich blocks (a plain
                                  draft becomes a formatted one), above the quote
    UltraMailSender.{h,cpp}       send a Draft via the SMTP plug-in
                                  (IMailProtocolPlugin)
    UltraMailOutbox.{h,cpp}       persistent send queue on UltraDatabase:
                                  Enqueue + Flush (sent->remove, fail->retry);
                                  a copy in the Drafts folder (IMAP APPEND)
                                  until sent, then deleted, and a copy in the
                                  Sent folder once sent (ServerCopies; none
                                  where the server files sent mail itself);
                                  DeleteMessage (a copy the server cannot be
                                  reached for is deleted by a later pass:
                                  withdrawn messages), held messages (being
                                  corrected); OutboxRetryClock: automatic
                                  retry timing
    UltraMailSyncService.{h,cpp}  full-account sync (folders+inbox+bodies) over
                                  the SyncEngine, sync + background-thread variants
    UltraMailSyncScheduler.{h,cpp} per-account interval tracking; DueAccounts(now);
                                  OfflineGrace holds back a not-yet-online failure;
                                  SwitchOnQuiet holds back every failure alert for
                                  a while after the computer was switched on
    UltraMailContactCollector.{h,cpp} auto-add mail senders/recipients to the
                                  address book (Other section) if new
    UltraMailFeedPublisher.{h,cpp} UltraMail on UltraMessage: new mail to the
                                  desktop feed (mail.message), and Notify - the
                                  new-mail notification on screen, its click
    UltraMailNewMail.{h,cpp}      which stored mail is news (above the inbox's
                                  highest UID before the sync) and the
                                  notification's words
    UltraMailResultText.{h,cpp}   a failed network operation in words: the alert's
                                  sentence per result code, naming what was talked
                                  to (the mail server unless the caller says), and
                                  the details line (FriendlyMessage, DetailLine)
    UltraMailDateText.{h,cpp}     when a message was sent, as the message list and
                                  the reading pane say it: in the region's date and
                                  time formats, with the language's month names
    UltraMailOneTimeCode.{h,cpp}  the one-time codes in a message (a sign-in
                                  code), in any language: by their shape, and
                                  the word for "code" beside them or in the
                                  subject; the reading pane's copy buttons
  ui/                             UltraCanvas UI layer
    UltraMailApp.{h,cpp}          app manager: owns store + window, wires it up;
                                  shows the start page or the account view
                                  (actions column · account bar · mail view)
    UltraMailStartPage.{h,cpp}    first-run page: logo + app title + "Add email
                                  account" button, nothing else (no account yet)
    UltraMailAccountBar.{h,cpp}   one account: summary strip (provider initial ·
                                  name · New today / Unread / Waiting for reply
                                  badges); several: a clickable tile per account,
                                  dragged sideways into another order (the
                                  tiles are an UltraCanvasToolbar's items)
    UltraMailMailView.{h,cpp}     split pane: "Inbox" group box with the message
                                  list (From · sender badge · Subject · Date,
                                  sorted by the header clicked) | "Message"
                                  group box with the preview; the folder
                                  tree's right-click menu (Add folder…,
                                  Delete folder…) and the Add folder button
                                  under it; the kept drafts in the Drafts folder
    UltraMailMessagePreview.{h,cpp} message details: headers, Reply, body (HTML via
                                  HTMLReader/CSSLayout, text in a read-only area),
                                  attachment strip; the text selectable and
                                  copyable (header and body, right-click Copy /
                                  Select All, and Copy link over a link), a copy
                                  button on a one-time code
    UltraMailAccountWizard.{h,cpp} setup wizard dialog (identity step)
    UltraMailAttachmentStrip.{h,cpp} attachment chips (paperclip, name, size); a click
                                  opens the Open / Save As… menu, a double-click
                                  opens content in UltraCanvasMediaViewer
    UltraMailOutboxView.{h,cpp}   the Outbox window (toolbar "Outbox (N)"): the
                                  waiting messages (To · Subject · From · Tries
                                  · Status) with Send now, Edit… and Delete
    UltraMailContactsView.{h,cpp} contact manager: section sidebar (with counts) +
                                  contact list; add/edit dialog; delete via context menu
    UltraMailComposeWindow.{h,cpp} compose surface: To/Cc/Subject, the formatting
                                  toolbar with Plain text | Formatted, the body
                                  (text area or RichTextEdit), attachment strip,
                                  Send / Attach file / Attach cloud link
                                  (UltraCloud picker → share link into the body);
                                  asks about an unsent message when it closes
    UltraMailSpellCheck.{h,cpp}   spell checking in the compose window's two
                                  editors: the marks, the right-click menu, the
                                  Spelling button and its menu
    UltraMailFormatBar.{h,cpp}    the formatting toolbar for a RichTextEdit, shared
                                  by the compose window and the signature editor
                                  (the compose window's adds Quote + / Quote −)
    UltraMailWaitDialog.{h,cpp}   a step running elsewhere (browser sign-in,
                                  settings lookup): text + Cancel; closed by the app
    UltraMailServerSettingsDialog.{h,cpp} manual IMAP/SMTP settings page: host,
                                  port, security, username; validates in place;
                                  as Account Settings also name, password, Signature,
                                  Security
    UltraMailSecurityDialog.{h,cpp} an account's mail security: the S/MIME
                                  certificate (Import / Remove), the OpenPGP key
                                  it signs with, how new messages start (Off /
                                  S/MIME / OpenPGP, Sign, Encrypt); from Account
                                  Settings and after adding an account (Skip)
    UltraMailSignatureDialog.{h,cpp} the signature editor: None / Plain text /
                                  HTML (WYSIWYG RichTextEdit + FormatBar, or
                                  HTML source); also on replies and forwards
    UltraMailSettingsDialog.{h,cpp} the Settings window (toolbar gear, as in
                                  UltraFiler): Mail > New mail / Connection,
                                  Reading >
                                  Layout / Messages, Privacy > Images /
                                  Sender icons, Display > Links /
                                  Notifications / Treeview, Handling >
                                  Email send notification
    UltraMailPreferences.{h,cpp}  app-wide preferences.ini behind it
  main.cpp                        entry point: init app, open store, show window
  CMakeLists.txt                  UltraMailEngine static library
```

**Settings:** the gear at the right end of the toolbar (on the start page, in
its top-right corner) opens the Settings window, built like UltraFiler's (page tree on the left, notes at the foot of
each page, *Restore default* in the bottom bar). Changes apply and are saved
(`preferences.ini` in the data folder) at once:

- *Mail > New mail* — how often every account is checked for new mail: a
  dropdown from every 20 seconds to every 10 minutes (20, 30, 40, 50 seconds,
  1-5 minutes, 10 minutes; the default is 5 minutes). The sync timer ticks
  every few seconds and the scheduler starts the accounts that are due, so a
  new choice applies at once; an account still syncing from the last check is
  not synced a second time beside it.
- *Mail > Connection* — how long alerts about failed mail checks wait after the
  computer was switched on: not at all, 30 seconds, 1, 2 (the default), 3, 5 or
  10 minutes. It applies when UltraMail starts, or the computer wakes, and its
  last connection to a mail server is more than ten minutes old; a failed
  background check then shows on the status line and in the connection pill
  only, and the account is checked again when the time is up. Update always
  reports at once.
- *Reading > Layout* — a message opens beside the list or in its place.
- *Reading > Messages* — HTML mail formatted or as plain text (nothing
  fetched); the message text size (11 / 12 / 14 / 16 px).
- *Privacy > Images* — pictures on the web load **always**, **only from trusted
  websites, trusted senders and contacts** (the default), or **never by
  themselves**. Trusted websites are domains (`example.com` covers its
  subdomains): mail from them shows its pictures, and a picture hosted there
  loads in any mail. Trusted senders are the "Always from <sender>" list. Junk
  and suspicious mail never load pictures by themselves.
- *Privacy > Sender icons* — whether the known senders' icons are downloaded,
  and whether other senders get their website's icon (the home page of the
  domain they write from is read for its icon, only for mail that passed the
  scam check). Icons are fetched in the background for the rows on screen.
- *Display > Notifications* — whether new mail puts a notification on the
  screen (on by default).
- *Display > Treeview* — what the folder tree lists: **Show current email
  account** (the account chosen in the account bar; a click on another tile
  shows that one's folders) or **Show all email accounts** (the default),
  one below the other in the account bar's order.
- *Handling > Email send notification* — how a message sent successfully is
  reported: **Show in popup window** ("Message sent to ...", closed with OK;
  the default) or **Display success in status bar** (the same words at the
  foot of the main window, nothing to close). A message that could not be
  sent is always reported in a window, with Retry.

An account's servers and sign-in stay in its own *Account Settings*.

**Folders and accounts:** *Add folder* under the folder tree makes a folder at
the top of the account on screen, and a right-click on a row of the tree offers
*Add folder…* and *Delete folder…*. On a folder, *Add folder…* makes one
inside it; on the account row or its inbox, at the top of the account - below
`INBOX` on a server that keeps every folder there (Courier-style
`INBOX.Drafts`). The name may hold any letter (it goes to the server in
IMAP's modified UTF-7, or as typed for a JMAP account) but not the server's separator, `*`, `%` or a control
character, and not the name of a folder already there. *Delete folder…* asks
first, then removes the folder and all the mail in it from the server; it is
greyed, with the reason, for the inbox, a folder with a role (Sent, Drafts,
Trash, Junk, Archive) and a folder with folders inside it. With several
accounts, a tile of the account bar dragged sideways takes another place;
the order is kept (`account_order` in `preferences.ini`) and the folder tree
follows it.

**The account bar's counters are filters.** A click on *New today* shows the
account's inbox with only its unread mail from today, *Unread* all of its
unread mail (today's too, though the number counts only what came before
today), *Waiting for reply* only the mail waiting for an answer
(`MessageFilterKind::NewToday`, `Unread`, `NeedsAnswer`; `MailView::ShowInbox`).
The counter in use is framed in its colour, and a second row under the
account's card - a card of the same look, under the tile it belongs to -
names the filter ("Showing: Unread") with a **Show all emails** button. A
click anywhere else on the account's card shows all of its mail again. The card also shows a
filter chosen from the message list's *Show emails ▸* menu, and goes when a
folder switch clears the filter (`MailView::onFilterChanged`).

**The message list.** One click selects a message and shows it. Ctrl+click
adds a message to the selection or takes it out, Shift+click and Shift with
the arrow keys select a range, Ctrl+A everything; the list's title says how
many are selected. Several selected messages are not opened and not marked
read - they are a set to act on: the right-click menu on one of them marks
them read or unread, marks them as spam, moves them to a folder or deletes
them together, and the **Delete** key deletes what is selected (one message
or many) - to the Trash folder where the account has one; without a trash,
several at once ask first. One connection does the whole selection and the
list is refreshed once (`MailView::onDeleteMany` / `onJunkMany` /
`onMoveManyTo` / `onMarkMany`, `UltraMailApp::RunMessagesAction`). A message
deleted, moved or marked as spam from here hands the selection - and, with
the reading pane on, the pane - to the message after it, so Delete works its
way down the list; one that disappears on the server only empties the pane.

A mail check updates the rows in place and leaves the list scrolled where it
is: the rows in view stay in view whatever arrived or went above them
(`MailView::CaptureListView` / `RestoreListScroll`), and the selected message
is not brought back into view. At the top the list stays at the top, where
new mail shows.

**The filter panel.** The funnel at the right of the search field opens a
panel under it: *Sender or recipient address* (every word must occur in the
sender's name or address or in a recipient's address - `anna`,
`@example.com`), *Subject contains*, and a *From date* and a *To date* (both
days included, either may be left open). Capitals make no difference and accents
may be left out. The conditions apply together, and
together with the search field and the *Show emails ▸* kind; **Clear** takes them all off (in a
narrow list it stands under the two dates, which keep the room for a whole
date). They stay when the folder changes, as the search does. Both belong to the account they were set
in: another account starts without them, and coming back puts them on again
and asks whether to keep them (*Keep filter* / *Reset filter*). The funnel stays lit and the
list's title says "filtered" for as long as one is set, also with the panel
closed (`MessageCriteria` / `CriteriaMatch` in `UltraMailMessageFilter.h`,
`MailView::SetCriteria`).

**The search field** above the list keeps the messages in which every word
typed occurs - in the sender's name or address, the subject, or the text of
the message itself (an HTML body as the words on the page, and the names of
its attachments), whatever the case or accents' case. The text is read from
the messages already downloaded to this computer; nothing is fetched for a
search, so a message whose body has not been downloaded yet is found by its
sender and subject only. The first search in a folder reads its bodies off
the UI thread (`MailView::IndexBodyText`, `SearchableText` in
`UltraMailBodyText.h`): matches by sender and subject show at once, the
others as the text arrives, and the title says "searching the message text…"
until it is all read. The text is kept in memory for that folder only and is
never written anywhere - the stored bodies stay sealed. An encrypted message
(S/MIME, OpenPGP) has no readable text to search.

While a message is read, the ones most likely to be opened next - the five
below it in the list and the two above - are made ready
(`MailView::PrefetchAround`): downloaded when they are not here yet, and read,
decrypted and parsed off the UI thread. Stepping quickly through the list
starts nothing; the message stayed on for a moment does. A message made ready
is not marked read, here or on the server, no pictures on the web are loaded
for it (that would tell the sender it was opened), and encrypted mail is not
opened (that may ask for a passphrase). Files over 8 MB are read when opened.

The list's dates and the reading pane's are in the computer's local time.

**Attachments:** a message's MIME parts are decoded by `MimeCodec` (over
`UltraNet_MimeParse`); the attachment strip under the message body shows one
chip per part: the paperclip, the file name and its size. A click on a chip
opens its menu (**Open**, **Save As…**) under the chip - above it at the foot
of the window - and a second click closes it again; a right-click opens the
same menu at the pointer. Double-clicking a chip — or **Open** — writes the
bytes to the cache and opens them in **`UltraCanvasMediaViewer`** (images,
PDF, text, audio/video, …). Try it: run with `ULTRAMAIL_DEMO_MAIL=1`, which
seeds a demo inbox (two messages dated today, one with an attachment) so the
whole main window can be exercised without a live sync.
`ULTRAMAIL_DEMO_COLLECT=1` seeds the same inbox and auto-collects its senders
into the address book, leaving the main window on top;
`ULTRAMAIL_DEMO_COLLECT=contacts` also opens the contact manager on them.

**Contacts:** the address book (`ContactStore` on UltraDatabase) organises
contacts into **Family / Friends / Work / Leisure / Services** sections, each
contact carrying name, any number of emails and phones, an organization and
notes. Open it from the main window's **Contacts** button: a section sidebar
with live counts, the contact list for the selected section (name · email ·
phone), an add/edit dialog (name / email / phone / organization / notes), and
delete from a row's right-click menu. `ULTRAMAIL_DEMO_CONTACTS=1` seeds a few
contacts and opens the view.
It is a global (account-independent) store, so it can be promoted to a shared
`UltraContacts` module later if a dialer / calendar wants it.

The GUI executable target `UltraMail` (root CMake, `-DBUILD_ULTRAMAIL_APP=ON`)
links the full UltraCanvas UI library. The engine and its tests build without a
display; the GUI needs the UI toolkit.

**Spelling:** misspelled words are marked while a message is written, plain or
formatted; a right-click on one offers the suggestions, *Add to Dictionary* and
*Ignore*. The *Spelling: English* button in the compose window opens the menu
UltraTexter has: *Check Spelling*, *Correct Spelling as You Type*, *Replacement
List...*, *Dictionary* (the installed ones), *Detect Language Automatically* and
*Recheck Document*. Checking is on until it is switched off there, correcting is
off until it is switched on: then "teh" becomes "the" at the space after it, and
a pair of the replacement list ("mfg" → "Mit freundlichen Grüßen") is applied
the same way; Ctrl+Z brings back what was typed. F7 opens the suggestions of the
misspelled word at or before the caret. The choices hold for every compose
window and are kept in `preferences.ini` (`spell_check`, `spell_language`,
`spell_auto_language`, `spell_auto_correct`); the replacement list is the one of
all UltraCanvas applications. The text a reply quotes is neither checked nor
corrected, and the subject line is not checked. On Linux the dictionaries are
the Hunspell ones the system has (`hunspell-en-us`, `hunspell-de-de`, …).

**Drafts:** closing the compose window with something written in it asks *Save
this email into the Draft folder?* **Yes** keeps the message, attachments
included, in `drafts.db` on this computer; **No** discards it; Escape goes back
to writing. Kept messages are listed in the account's Drafts folder beside the
server's own - for an account whose server has none, the tree shows a Drafts
folder as long as there are any. A double-click, or *Edit*, opens one to go on
writing; keeping it again replaces it, sending it removes it. They are not
copied to the server. For a message opened from the outbox with *Edit…*, Yes
takes it out of the outbox and No leaves it there as it was, to be sent.

**Attaching:** "Attach file…" reads a local file into the draft (the chips
under the body show what is attached). "Attach cloud link…" goes through the
**UltraCloud** module (`Docs/Modules/UltraCloud/README.md`): pick a cloud
account (the default is preselected), browse it or upload the file into the
current folder, and the share link lands in the body. A link that ends says
so in front of its address - *plan.pdf (link works until January 3, 2027
2:05 PM): https://…* - in the sender's language and time; a link to a file on
Cloudflare R2 without a public address, for one, works for 7 days. Run with
`ULTRAMAIL_DEMO_CLOUD=1` for a demo account with files and an open composer.
An upload keeps running when the compose window closes; closing UltraMail's
last window while one runs asks *An upload is still running — quit anyway?*
first, since quitting stops it.

**Account setup:** the wizard collects name / email / password; on submit,
`AutoDiscovery` resolves the incoming (IMAP) and outgoing (SMTP) servers from
the address — instant offline provider presets (Gmail, Outlook, Yahoo, iCloud,
GMX, web.de, mailbox.org, Posteo), then a Mozilla-autoconfig / Thunderbird
ISPDB lookup over UltraNet HTTP on a worker thread (behind a cancellable wait
dialog), and finally the **manual server settings page**
(`UltraMailServerSettingsDialog`: IMAP/SMTP host · port · security, username;
prefilled with `imap.<domain>` / `smtp.<domain>`). The servers are **stored on
the account** (`Account::imap/smtp`, schema 2) and every sync and send reads
them through `AutoDiscovery::ForAccount`, which falls back to the presets for
accounts stored before. Reload opens the page for an account whose servers
are unknown. The password (or OAuth token set) is stored in the
`CredentialVault`, never in the config. Try it: run with
`ULTRAMAIL_DEMO_ADD=you@gmail.com` to exercise discovery + vault + the result
dialog.
`ULTRAMAIL_DEMO_DIALOG=<name>` opens one dialog on its own, to look at it:
`wizard`, `password`, `password-new`, `oauth`, `wait`, `outbox`, `settings`, `compose`
(a formatted message with two attachments), or `account`
(the account settings of the demo account `ULTRAMAIL_DEMO_MAIL=1` seeds).

**OAuth2 sign-in (Gmail, Outlook / Microsoft 365, Yahoo):** Google and
Microsoft reject the account password over IMAP and SMTP, so those accounts
sign in through the browser instead: leave the password empty in the wizard
and UltraMail opens the provider's consent page (OAuth2 authorization code +
PKCE, the typed address passed as `login_hint`). The tokens land in the
vault; every IMAP/SMTP session then uses XOAUTH2 with a fresh bearer token,
refreshed through the provider when the previous one expired. A typed
password still works the classic way where the provider takes one (an *app
password*, Yahoo and iCloud).

The sign-in runs through the **ULTRA OS sign-in service** at
`https://oauth-callback.ultraos.eu`
([`Server/OAuthCallback`](../../Server/OAuthCallback/README.md), a FastAPI
application): the service holds the OAuth client registrations and their
secrets, so UltraMail ships none, and it is the public https address the
providers redirect the browser to - which Yahoo insists on, so Yahoo
redirects like everyone else instead of showing a code to paste. UltraMail
asks the service to start a sign-in (sending only the PKCE challenge), opens
the consent URL it answers with, collects the authorization code from it
once the provider has redirected there, and exchanges the code - and later
refreshes the token - through the service, which adds the registration. The
PKCE verifier never leaves UltraMail (`UltraNet/UltraNetOAuth2Service.h` is
the client side). The service's address is built into UltraNet
(`ULTRANET_OAUTH_SERVICE_URL` in `UltraCanvas/CMakeLists.txt`, one setting
for the process that the composer's Google Drive, OneDrive and Dropbox
sign-ins read too) and overridden by `ULTRAMAIL_OAUTH_SERVICE_URL` in the
environment or `[service] url =` in `oauth.ini` in the data folder
(`~/.local/share/UltraMail/` on Linux, `%APPDATA%\UltraMail\` on Windows,
`~/Library/Application Support/UltraMail/` on macOS); `off` turns it off.

An installation can still sign in to a provider **directly**, with an OAuth
client of its own, which bypasses the service for that provider: `[google]`
/ `[microsoft]` / `[yahoo]` sections with `client_id` (and `client_secret`)
in `oauth.ini`, or `ULTRAMAIL_<PROVIDER>_CLIENT_ID` / `_CLIENT_SECRET` in the
environment (an optional `…_REDIRECT_URI` overrides the provider's loopback
default), or `OAuthApps::Set("google", app)` in code. The redirect is then
caught on an ephemeral loopback port (Google `http://127.0.0.1:<port>/callback`,
Microsoft `http://127.0.0.1:<port>/`), and Yahoo - which forces https
redirects - takes the out-of-band route with a code the user pastes in.
`OAuthApps` is UltraMail's profile of UltraNet's process-wide OAuth2 app
registry (`UltraNetOAuth2Apps.h`) — the `ULTRAMAIL_` prefix and the
`oauth.ini` in the data folder — so the same registration serves UltraCloud's
Google Drive and OneDrive sign-ins in the composer's cloud picker. When
neither the service nor a client is configured the wizard says so and asks
for an app password instead. The provider registrations, for the service
and for a client of your own, are described in
[`Docs/UltraMail/AccountSetup.md`](../../Docs/UltraMail/AccountSetup.md),
section 3.

## Timing trace: where the start and an account switch spend their time

UltraMail writes what it is doing, step by step and with its times, to
`trace.log` in the data folder (`%APPDATA%\UltraMail\trace.log` on Windows,
`~/.local/share/UltraMail/trace.log` on Linux,
`~/Library/Application Support/UltraMail/trace.log` on macOS), which is emptied at each
start, and to the console it was started from. Windows Release builds open no
console window of their own; started from a command prompt they write into
it, and Debug builds keep their console window. Every line carries the time of day, the seconds since the
process started and the thread (`ui`, or `w<n>` for a worker):

```
[UltraMail 17:46:02.118 +   0.412 s ui] UltraMail 0.10.35 starting; the process started 412 ms before main() ...
[UltraMail 17:46:02.118 +   0.412 s ui] > Startup: framework initialisation (fonts, images, windowing)
[UltraMail 17:46:11.630 +   9.924 s ui] < Startup: framework initialisation (fonts, images, windowing): 9.51 s
[UltraMail 17:46:11.630 +   9.924 s ui]   framework step bundled and system fonts: 9.38 s
...
[UltraMail 17:46:12.940 +  11.234 s ui] Frame 1 of the main window: 310 ms (layout 120 ms, painting 180 ms in 1 area(s), compositing 10 ms) - on screen 11.23 s after the process started
...
[UltraMail 17:47:30.004 +  88.298 s ui] > Switch to account work
[UltraMail 17:47:30.006 +  88.300 s ui]   < Status line: 0.1 ms
...
[UltraMail 17:47:40.004 +  98.298 s w2] ! UI thread blocked 1.00 s so far, in: Refresh > Read the address book (sender badges)
```

- **The start:** the time before `main()` (loading the program and its
  libraries), the framework's initialisation with each of its steps (fonts,
  images, the windowing backend, the clipboard), whether Windows' system
  fonts were ready or are still being scanned in the background (and when
  they arrive), opening the mailbox,
  building and filling the window with the list and the selected message,
  the first frames with their layout and painting times, each timed from the
  start of the process - and then what follows once the window is on screen
  ("After the window is on screen": the mail plug-ins, the vault, the cloud
  accounts, the cache pruning, the first check).
- **An account switch:** each step of the click on a tile (the folder tree,
  each query of the store, the rows, the list, the reading pane's message),
  the next frames timed from the click, and the inbox update from the server -
  on its worker (sign-in, the fetch, what it brought) and back on the UI
  thread.
- **The mail checks:** one block per check on its worker; the work it causes
  on the UI thread only when that took 50 ms or more.
- **The watchdog** asks the UI thread to answer four times a second. When it
  does not, a `!` line says for how long, and in which of the steps above the
  UI thread is - or that it is in none, which is the framework's own work: an
  event, a timer, layout or painting. Every slow frame (100 ms or more) is
  reported too.

`ULTRAMAIL_TRACE=0` turns it off.

`UltraMail --minimized` starts with the window minimized: mail is fetched
and the unread count published to the desktop's mail icon as with the
window open. UltraDesktop's *Start with the desktop* starts it so.

## What the engine provides now

- **Accounts / folders / messages** persisted through UltraDatabase (SQLite),
  schema managed by versioned migrations.
- **"Needs answer" state** — a message counts when it is addressed to the
  account owner, is not automated/bulk, sits in the inbox, and carries no
  `\Answered` flag. Sending a reply (or `MarkAnswered`) clears it. This is the
  data behind the account bar's "Waiting for reply" counter.
- **Per-account status rollup** (`GetAccountStatus`) — short name, email,
  unread (total, today, before today) and needs-answer counts across all
  accounts, in one query. Directly powers the account bar's counters.

## Building & testing

The engine is headless, so it builds and tests without a display:

```sh
cmake -S . -B build -DULTRACANVAS_BUILD_ULTRAMAIL_TESTS=ON
cmake --build build --target UltraMailEngineTests
ctest --test-dir build -R UltraMailEngine --output-on-failure
```
