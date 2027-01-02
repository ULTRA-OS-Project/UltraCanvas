#### 2027-01-02 *0.10.122*
- **Removing an account deletes everything kept for it on this computer.** Its S/MIME certificate and private key stayed in the vault, and the messages waiting in its outbox stayed in the queue, where UltraMail kept trying to send them. Both now go with the account, and a message of it that is queued behind one being sent does not go out any more. *Remove account* says so beforehand when messages are waiting.
  - What a mail check that was still running writes back after the removal, and the password of an account removed while the vault was locked, is deleted at the next start. Until now it stayed for good.
  - What an account removed with an earlier version left behind - messages in the outbox, its S/MIME certificate and key, a password - is found and deleted once, at the first start after the update. Those messages are not sent.

#### 2027-01-02 *0.10.121*
- **A sign-in in the browser that fails says why in the system's language**
  (called off, declined, no answer in time, no connection).

#### 2027-01-01 *0.10.120*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.10.119*
- **Any picture, drawing or 3D model in a message.** The picture tool of the compose window and of the signature editor offered PNG, JPEG and GIF only. It now offers everything FileLoader makes a picture of - a camera's HEIC, a TIFF, a drawing, a PDF's first page, a 3D model - and what mail programs do not show goes into the message as a PNG or JPEG.

#### 2026-12-31 *0.10.118*
- The message, plain or HTML, has the message list's scrollbar.

#### 2026-12-30 *0.10.117*
- **A cloud link that ends says until when it works.** *Cloud link…* put the
  address of a file into the message without a word that it stops working -
  one to a file on Cloudflare R2 without a public address does after 7 days,
  and an administrator can have every link on Nextcloud, Dropbox or OneDrive
  end.
  The date and time now stand in front of the address, in plain and in
  formatted messages.

#### 2026-12-29 *0.10.116*
- **The contacts' filter and the suggestions under To, Cc and Bcc ignore capitals in
  every script, and accents may be left out**: "über" found no "Überall GmbH"; now
  "uber" does too.
- **The filter panel's sender and subject are found without their accents** as well.

#### 2026-12-29 *0.10.115*
- **A new account asks whether to download its other folders too.** While the inbox of an account just added comes in, UltraMail asks whether the messages in its other folders should be downloaded in the background as well. *Download all folders* fetches them after the inbox, one folder at a time (Sent and Drafts first, Gmail's All Mail last), so they open at once and can be read offline; *Only the inbox* leaves them to be fetched when a folder is opened, as before. The account can be used while the question is open, and UltraMail closed without an answer asks again.
- **Account Settings has a Folders choice.** *Download all folders in the background* turns the same thing on or off for any account, also one added earlier; turned off, a download that is running stops. The status bar names the folder being downloaded and how many messages are to go.
- **UltraMail closed while it fetches mail no longer ends in a crash.** Threads still talking to the server used the mail database and the plug-ins after the program had let go of them. UltraMail now stops the background downloads, waits up to a second and a half for what is nearly done, and then ends; downloads go on at the next start.
- **Every text of UltraMail is shown in the chosen language.** Labels such as *New email*, *Contacts* and *Display name*, the dialogs, the address book, the outbox, the alerts, the tooltips and the reasons UltraMail gives when something fails were English in every language. All of them are translated into the 29 languages UltraMail comes in. When mail cannot be fetched, the network's own words are still there, under the connection details.
- **No text is cut off in a language with longer words.** The captions in front of a dialog's fields are as wide as their widest word, a dialog grows with its title and its explanation, and choices and check boxes take the width their words need. In a narrow reading pane the message buttons go on to a second line, so *More* can always be reached.
- **Dates and times are written the way your country writes them**, such as 14.01.2025 and 14:02 in German: in the message list, over the message, in the account's status and for a certificate's validity. The months were English and the time always on the 24-hour clock.
- **An account just added can be used while its mail comes in.** The first
  download of a large mailbox took every message's text in one go, and until
  the last one was there the account counted as being checked:
  - the folder tree showed *Inbox* only; it now shows all folders as soon as
    the server has named them;
  - the status line stayed at "Receiving messages…", *Update* at "Updating…",
    and the counts on the account's tile at what they were at the start. The
    list of messages and the text of the newest 100 are now fetched first, and
    the account is up to date after that; the older messages follow in the
    background, newest first, with "Downloading older messages (11800 to go)"
    in the status line;
  - no new mail was looked for the whole time; checks now run beside the
    download;
  - clicking the account's tile, or its inbox, while the mail was coming in
    downloaded the whole mailbox a second time beside the first.
  - A download cut off (UltraMail closed, the connection lost) goes on after
    the next check instead of leaving the older messages without their text.
- **The next message is there when you open it.** While you read a message,
  the five below it in the list and the two above are fetched and made ready.
  They are not marked as read, no pictures on the web are loaded for them, and
  encrypted messages are left closed until you open them.
- **Messages with tables open three to four times faster** (newsletters,
  invoices, order lists): a table of 120 rows took a third of a second.
- **A folder opened before its account had a sign-in stored** was not fetched
  again when you opened it later in the same session.
- **The sender badge of a message listed while its account was syncing** stayed
  that of an unchecked message until the folder was opened anew; it now follows
  once the message's text is there.
- Two downloads of the same message at the same time can no longer leave a
  damaged file behind.

#### 2026-12-27 *0.10.114*
- **A space in the wrong place is corrected as you write.** "mor eintelligent"
  becomes "more intelligent", "t he" "the" and "ofthe" "of the", with *Correct
  Spelling as You Type* on; Ctrl+Z takes it back. The suggestions of a marked
  word (F7, right-click) offer both words put right.
- **The subject line is spell checked as well.** With *Check Spelling* on,
  misspelled words in the subject are marked, corrected as you type if that is
  switched on, and put right by F7 or a right-click. The subject you are
  answering ("Re: ...", "Fwd: ...") is left alone, like the quoted text.

#### 2026-12-24 *0.10.113*
- **The filter panel's date fields show the whole date.** With the message
  list at its narrowest the end of a date was cut off. The two fields have the
  row to themselves there, and *Clear* is under them; in a wider list all
  three stay in one row. The hints that were too long for the fields (Catalan,
  Dutch, Greek, Indonesian, Portuguese, Spanish, Turkish) are shorter.
- **The message list's title ends in "…" where it does not fit.** In a narrow
  list "Inbox — 81 messages, 17 unread" was cut off in the middle of a word,
  most of all in the longer languages. Pointing at it shows all of it.

#### 2026-12-23 *0.10.112*
- **Misspelled words can be corrected as you type** (*Spelling → Correct Spelling
  as You Type* in the compose window, off until you switch it on, then
  remembered): "teh" becomes "the" at the space after it, in plain and in
  formatted messages. Only where there is no doubt what was meant; Ctrl+Z right
  after it brings the word back, which is then left alone. The text a reply
  quotes is never changed.
- **A replacement list of your own** (*Spelling → Replacement List...*): "mfg"
  becomes "Mit freundlichen Grüßen" at the space after it, while *Correct
  Spelling as You Type* is on. *Add to Replacement List...* below the suggestions
  of a misspelled word adds that word. The list is shared with the other
  UltraCanvas applications.
- **F7 opens the suggestions of a misspelled word**, the one at or before the
  caret, with the closest one highlighted: Enter takes it.

#### 2026-12-23 *0.10.111*
- **The search field no longer filters the next account.** What was typed there
  stayed when another account was chosen, and that account's list showed only
  the messages matching it. The search belongs to its account now, as the
  filter does already: the next account starts with an empty field and all of
  its mail, and coming back fills the search in again and asks *Keep filter* or
  *Reset filter*.
- **Spell checking in the compose window**, with the features UltraTexter has.
  Misspelled words are marked while the message is written, plain or
  formatted; a right-click offers the suggestions, *Add to Dictionary* and
  *Ignore*, and now also Undo, Redo, Cut, Copy, Paste and Select All. The
  *Spelling: English* button opens the menu with *Check Spelling*,
  *Dictionary*, *Detect Language Automatically* and *Recheck Document*. It is
  on until switched off, for every compose window, and the text a reply quotes
  is left alone.
- **An unsent message can be kept as a draft.** Closing the compose window with
  something written asks "Save this email into the Draft folder?" Yes keeps the
  message with its attachments on this computer (`drafts.db`, encrypted like
  the rest of the mail), No discards it, Escape goes back to writing. Until now
  the text was gone without a word. The drafts are listed in the account's
  Drafts folder - one is shown for an account whose server has none - and a
  double-click or *Edit* opens one to go on writing; once sent, it leaves the
  folder. For a message corrected from the outbox, Yes takes it out of the
  outbox.
- **Folders can be added to a JMAP account, and deleted from it.** Both failed
  with "not implemented": the JMAP plug-in had never learned to. *Add folder*
  is also a button under the folder tree now; it was only in the right-click
  menu, where nothing pointed to it.

#### 2026-12-17 *0.10.110*
- **The compose, message source, Contacts and Outbox windows open over the
  window they were opened from**, on its monitor. They opened where the
  system puts a new window - on Windows and macOS the primary monitor,
  whichever monitor the mail window was on.

#### 2026-12-17 *0.10.109*
- **The "fund placement" letter is called a scam.** "A top VIP in one of the African Countries is in dire need of an entrepreneur or fund manager that can confidently receive and manage the sum of US$700M ... to any account you may deem safe" was let through: it names no dead relative, no fee and none of the usual 419 words, and it came through a hijacked mailbox whose DKIM, SPF and DMARC all pass. The advance-fee check now counts three more of its signs beside a sum in the millions: money to be received, managed or invested by the reader ("fund manager", "receive and manage", "deem safe", "modalities", "top VIP"), replies that go to another domain than the sender's (Reply-To `info@teamtrack.co.tz` on mail from `innink.co.uk` - also when the sender passed every check), and thanks for an answer never sent ("Thanks for your quick response" on a mail that answers nothing). Two of them make it a scam. The two header signs count only beside one of the letter's own, so a thank-you or a help-desk Reply-To alone is never one. Messages already stored are checked again.

#### 2026-12-16 *0.10.108*
- **The privacy declaration says what UltraMail does today** (version 1.2,
  `Docs/Legal/Privacy/UltraMail.md` and `UltraMail.de.md`). Version 1.1 was
  written before several features and no longer matched the program:
  - the stored mail is encrypted (the databases, each message file), the
    vault opens with the device key or a Primary Password, and an opened
    attachment's copy is removed at every start - it still described plain
    `.eml` files, a master password and a week's attachment cache;
  - new sections: unsubscribing from a mailing list (the one-click request
    to the sender's address), signed and encrypted mail (S/MIME, OpenPGP:
    on the device, no online certificate or key lookup), the proxy, and the
    app stores;
  - account setup asks for JMAP first (`_jmap._tcp`, `/.well-known/jmap`);
    the MX lookup it named is not made;
  - the contacts UltraMail adds by itself, the notifications on every
    system, FTP and SFTP among the cloud accounts, the crash dump Windows
    writes, the `last-connected` file;
  - the sign-in service is named as the one place where data passes through
    ULTRA OS Development GmbH's servers, also in the summary and in "What we
    do not do", which said no data reaches us at all;
  - a statement on Google user data and the Limited Use requirements, which
    Google asks for when the Gmail sign-in is verified.
  Still a draft for legal review, with the bracketed items open.

#### 2026-12-14 *0.10.107*
- **A one-time code's copy button says it has copied.** Pressed, the button turns green with a white check mark (the bar's button also says "Copied") for a moment and then is the copy button again - the same green confirmation as the copy button of UltraFiler's icon menu. Before, only the icon changed, in the button's own grey ink, and was easy to miss. A second copy turns the first button back at once.
- The tooltip of the copy button beside a one-time code ("Copy the code 473705") is in the interface language; it was English in every language.
- **Deleting shows at once.** The messages being deleted turn red in the list the moment Delete is pressed, and the list's title says "deleting 3…"; each one leaves the list as soon as the server has taken it, rather than all of them together when the last is done (a group took the server some ten seconds, with nothing on screen to say anything was happening). When the server refuses, the ones it did not get to look as before, beside the error. A message already being deleted is not handed over again by a second Delete.
- **A filter belongs to its account.** Leaving an account whose list is filtered - a *Show emails* kind such as Unread, or the conditions of the filter panel - no longer carries the panel's conditions into the next account, and does not lose the filter either: the next account's list starts unfiltered, and coming back puts the filter on again and asks: *The account erika@example.com has the filter activated "Unread, Subject: invoice".* **Keep filter** (also Return and Escape) leaves it on, **Reset filter** shows all of the account's mail again. A counter of the account bar, which sets a filter of its own, replaces the one that was kept; opening a message from the new-mail notification shows it unfiltered and keeps the filter for the next visit. A "Show emails" kind comes back in the folder it was set in.
- **A click on the new-mail notification shows its message, whatever filters the list.** The message was hidden when a filter (a *Show emails* kind, the filter panel's conditions) or the search left it out of the list - in the account on screen, or in the one the click switches to, whose filter comes back with it. Now what hides it comes off: the message is selected and opened, and the filter waits for the account's next visit, which asks whether to keep it. A filter that lets the message through stays on.

#### 2026-12-12 *0.10.106*
- **A theme of its own: System, Light or Dark.** Settings > Display > Theme, the first page under Display. System follows the desktop, Light and Dark hold for UltraMail alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-05 *0.10.105*
- The message list's title counts "messages" and "unread" in mail's own words again in every language (Chinese "封邮件", Vietnamese "thư") instead of the wording shared with chat-style applications.

#### 2026-12-05 *0.10.104*
- **The message list's new texts are translated.** The filter panel, the
  several-messages menu and questions, the *Show emails* choices, "Back to
  list", the list title's counts and the search field's hint showed in English
  in every other language; the 29 translated catalogues carry them now
  (machine drafts, like the rest of those catalogues).
- **Every UltraMail text has a translation in all 29 languages.** 113 older
  texts - the reasons a message is flagged as spam, phishing or a scam, the
  suspicious-link question and the sender-badge descriptions - existed in
  English and German only and showed in English everywhere else.
- **175 corrections in the right-to-left and non-Latin catalogues** (Arabic,
  Hebrew, Hindi, Thai, Japanese, Korean, both Chinese, Russian, Ukrainian,
  Greek) after a second read: wrong meanings (Hebrew gave "on the left" as "on
  the right"; Korean said "found" where a plug-in was looked for and not
  found; Japanese and Korean showed a literal `{0}` in one help text),
  agreement and plural forms, and terms that differed within one catalogue.
  Still machine drafts: no native speaker has read them.
- **A warning reads in one language from start to end.** The reasons for a
  scam or phishing warning still carried English: the script of look-alike
  letters ("Cyrillic", "Greek and accented"), the wallet secret a letter asks
  for (now "recovery phrase", "seed phrase" or "private key", not the letter's
  own "12-word"), and the ". ", " - " and brackets the program put between
  two translated parts - a Latin full stop in the middle of a Chinese or Hindi
  sentence. All of them go through the catalogue now.
- **"Primary Password" everywhere.** One message ("Your mail account
  passwords are locked…") still said "master password"; six translations had
  followed it with a second name for the same password.
- **One word per thing in three catalogues:** Hebrew says "דואר זבל" for spam
  throughout (as the shared menu texts do), Thai "ห้องนิรภัย" for the vault,
  Simplified Chinese "发送" for outgoing.
- **A second read of the 113 new warning texts** in the eleven reviewed
  languages: 48 corrections, mostly fragments that did not join their
  sentence (Japanese, Korean, Greek) and terms that contradicted the rest of
  the catalogue.
- **The sender-check tooltips are translated.** What the DMARC, DKIM, SPF,
  "Not checked", S/MIME and OpenPGP pills say when pointed at, and the
  "Verified sender" line of the sender's tooltip, were built from English
  words in every language. Each sentence is a catalogue entry now, with the
  domain where the language wants it, in all 29 languages. A message's stored
  verdict keeps the method ("DKIM signature") in English and it is put into
  the reader's language where it is shown, so a change of language reaches
  mail already in the store.
- **A second read of the 113 warning texts in the other seventeen
  languages:** 35 corrections, most of them fragments that did not fit the
  sentence they are put into (Finnish, Romanian, Portuguese, Dutch,
  Hungarian). The German sentence about a wallet's secret is reworded so it
  reads with each of the three secrets.
- Impersonation warnings name the agency in the reader's language ("au nom de the FBI" is now "se fait passer pour le FBI"; "the United Nations" is "les Nations unies", "ООН", "联合国") instead of inserting the English name with its article.
- The agency names in impersonation warnings carry no bracketed explanation any more, so the quoted words from the message are the only bracket in the sentence, and "the Department of Justice" is named as "the US Department of Justice" - the one the check knows the addresses of.
- A letter in the name of a "Department of Justice" is called the US one only when it says US, U.S. or United States; any other country's is "a Department of Justice".
- Catalan, Spanish, French, Italian, Portuguese, Dutch, Indonesian and Romanian name the IRS, the Bundeskriminalamt and the Bundespolizei by what they are ("le fisc américain", "la policía federal alemana") instead of the bare foreign name.
- A letter in the name of a "Ministry of Justice" from an address that is not a government's is flagged like the other agencies.

#### 2026-12-04 *0.10.103*
- **The search field finds words in the text of the messages.** It looked in
  the sender and the subject only. Now every word typed may also occur in the
  message itself - the body as it reads (an HTML body without its markup) and
  the names of the attachments - for the messages already downloaded to this
  computer; nothing is fetched for a search. The first search in a folder
  reads its bodies in the background: matches by sender and subject show at
  once, the rest as the text arrives, and the list's title says "searching
  the message text…" until it is done. The text is held in memory for that
  folder only and never written to disk. Needs `utf8_lower` of the framework
  change `utf8-lower`.
- **The dates in the message list and the reading pane are in local time.**
  They were formatted in UTC while "today" was counted from local midnight,
  so a message from late last evening could show a bare time of day as if it
  were today's (east of Greenwich), today's early mail a date (west of it),
  and every time was off by the zone's offset.
- **The message list's remaining English-only texts are translatable.** The
  *Show emails* choices, "Needs an answer" / "Doesn't need an answer", "Block
  / Unblock everything from …", "Back to list", "(no subject)", the badge
  column's tooltip, the folder tree's "Inbox" and the list title's "N
  messages, N unread" and filter name went straight to the screen; they go
  through `Tr` / `TrF` / `TrN` now.
- **The message list no longer jumps back to the selected message.** Every
  mail check updates the rows in place, and each time it scrolled the list
  until the selected message was in view again - so reading further down the
  list than the message last clicked was interrupted every few minutes. The
  list now stays where it was scrolled to: the rows in view stay in view,
  whatever arrived or was deleted above them (mail streaming in during a sync
  included). At the top it stays at the top, where new mail shows.
- **Several messages can be selected and acted on together.** Ctrl+click adds
  a message to the selection or takes it out, Shift+click and Shift with the
  arrow keys select a range, Ctrl+A selects everything; the list's title says
  how many are selected. Selecting several opens none of them and marks none
  read. The right-click menu on a selection marks them read or unread, marks
  them as spam (or not spam), moves them to a folder or deletes them - over
  one connection, with one refresh of the list at the end.
- **Delete in the message list's menu, and the Delete key.** The row menu has
  a *Delete* entry, and the Delete key deletes what is selected in the list,
  one message or many: to the Trash folder where the account has one. Without
  a trash (or inside it), deleting several at once asks first, because they
  are then gone for good. A message deleted, moved or marked as spam from the
  list or the reading pane hands the selection to the message after it, so
  the Delete key works its way down the list; before, the pane was left
  empty and nothing was selected.
- **A filter panel beside the search field.** The funnel button opens a panel
  with a sender or recipient address, a subject and a span of days (from a
  date, to a date, both included; either may be left open). The conditions
  apply together and on top of the search field and the *Show emails* kind,
  *Clear* takes them off, and the funnel stays lit - and the title says
  "filtered" - for as long as one narrows the list. Needs the list view of
  the framework change `listview-multi-selection-keys`.

#### 2026-11-29 *0.10.102*
- **An attachment's size as you write it.** An attachment chip shows its size
  in the system's regional format and the interface language's unit: "1,5 MB"
  in German, "1,5 Mo" in French.

#### 2026-11-26 *0.10.101*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).
- **Quitting during a transfer asked half in English.** The dialog joined
  a translated opener ("A download is") to an English rest ("still running
  - quit anyway?"), and its list of files was English throughout. Each line
  is now one translated sentence, with each language's plural forms.

#### 2026-11-25 *0.10.100*
- **UltraMail in German.** A first German catalogue
  (`media/locale/de/UltraMail.json`, 606 entries, marked as a machine draft
  awaiting review): the menus, settings, dialogs, the warning strip, the
  "Do you really want to open the link?" question and every reason the
  scam/phishing scan gives. Words UltraMail shares with the other programs come
  from the standard and Communication sets as before.
- **The links of a plain-text mail look like links.** A web address, a
  `mailto:` or a mail address written in a plain-text message (or an HTML
  message read as plain text) opened in the browser when clicked, but was
  drawn like the text around it, so nothing said it could be clicked - a
  Microsoft account's "verify this alias" mail showed its links as grey
  text. They are now drawn in the look's accent colour and underlined, the
  colour following a change of the look; what is drawn as a link is exactly
  what a click opens (`PlainLinkSpans`, the rules `PlainLinkAt` reads).
- **The scan's reasons are in the reader's language.** Every reason the
  scam/phishing scan gives - the warning strip's list, the sender badge's
  tooltip, the "Do you really want to open the link?" question - and the
  sender's verdict line ("New sender", "In your address book", ...) go through
  `Tr` / `TrF`, so a UltraMail catalogue translates them; a reason that lists
  several signs joins them with the language's own separators. The engine
  links UltraLocalisation (its home is the shared core, so engine and
  application share one loaded set). A message that warns has its stored
  reasons written again in the current language when it is shown, from a
  fresh scan that came to the same findings, so a change of language does not
  leave old mail in the old one.
- **A link of a suspicious message asks before it opens.** While the warning
  strip warns of the message shown (a scam, phishing, parts that do not add
  up), a click on one of its web links - in formatted or plain-text mail -
  asks "Do you really want to open the link?" and says why: the strip's
  verdict, where this link goes when that is not the sender's domain, the
  domain mismatch and the scan's reasons. "Do not open" is the answer Return
  and Escape give. A sender the reader only blocked, and the caution every
  mail about crypto gets, do not ask; a `mailto:` link opens the composer as
  before.

#### 2026-11-23 *0.10.99*
- **"Always trust" works for senders that put a code in their no-reply
  address.** Claude's sign-in mails come from
  `no-reply-REjD6rPynU0gNGG4w2exEQ@mail.anthropic.com`, the next one from
  another code - so *Always trust this sender*, *Block this sender* and
  *Show images – Always from this sender* only ever applied to the one
  message they were chosen on. Such an address is now one sender
  (`no-reply@mail.anthropic.com`): chosen once, it holds for all its mail.
  The same goes for a "+tag" on a mailbox: `orders+Q7x2Lm@shop.example` is
  `orders@shop.example`.
- **A "Re:" or "Fw:" from someone you never wrote to is flagged as likely
  fraud.** Fake invoices arrive as "WG: Rechnung 373115" forwarded by a
  stranger, and sales spam as "Re: your sales" to a mail you never answered:
  the prefix makes a first message look like part of a conversation. A
  message whose subject starts with a reply or forward prefix (Re, AW, SV, VS,
  Fw, Fwd, WG, TR, RV, ...; read past a tag such as "*** VIRUS ***" or
  "[SPAM]") gets the *Likely spam* badge and a warning strip that says
  *fraud* (`unsolicited-reply`) - more so when it names no message it
  answers, when the thread it names is another company's, and when it is
  about a bill. It counts only for strangers: everyone you write to is in
  your address book, and a contact's replies are never flagged for it. The
  warning strip has an **Add to contacts** button for a sender you do know;
  once added, the message is shown again without the warning. A mailing
  list's post (List-Id) is not flagged, nor a proven known service's help
  desk. It has its own switch in *Settings > Warnings > Spam/scam warnings*.

#### 2026-11-18 *0.10.98*
- **Spam whose links are written `https:////host` is caught.** A link with
  extra slashes after `https:` (or backslashes: `https:\\host`) still opens
  the site in the browser, but the scan read it as a link with no site, so
  none of the link checks applied to it. A "Rolex from $250" mail that did
  this everywhere showed no warning at all. Those links now keep their site,
  and writing a link that way is itself a warning (`link-disguised-address`,
  under the phishing switch).
- **Fake designer goods are told.** A mail selling a luxury watch or bag
  (Rolex, Patek Philippe, Cartier, Louis Vuitton, a Birkin ...) for less than
  any genuine one costs, or calling it a "replica", "1:1 copy" or "AAA
  quality", is marked (`counterfeit-goods`), and the reading pane says
  *counterfeit goods*, with advice not to order or pay. It has its own switch
  in *Settings > Warnings > Spam/scam warnings*. Not for the brand's own
  domain; a shop that proved its own domain, in its own bulk mail, only gets
  a hint for a low price.
- **SEO offers from strangers are marked as spam.** "I noticed a small SEO
  issue on your website ... would you like the audit report?" - an offer of
  search engine services for the reader's own website - gets the *Likely
  spam* badge and a warning strip with advice not to answer
  (`seo-solicitation`), more so from a free mailbox and as a "Re:" to a
  mail never sent. A sender in the address book is not called spam for it
  (the reader's own SEO agency), and a newsletter from a domain that proved
  itself only gets a hint. It has its own switch in *Settings > Warnings >
  Spam/scam warnings*. "SEO" counts in capitals only, so a friend called
  Seo is not taken for a sales pitch.
- **The settings window speaks your language on two more counts.** The
  switches on *Spam/scam warnings* and the "Restore default" button of every
  settings page were shown in English whatever the language; they are now
  translated like the rest of the window.
- Stored verdicts made before this change are scanned again, so mail already
  in the inbox gets the new warnings.

#### 2026-11-15 *0.10.97*
- **A folder you collapse in the tree stays collapsed.** Every folder rescan -
  one follows each mail check - rebuilds the tree and expanded it in full, so a
  mailbox closed by hand reopened a minute later by itself. What you close
  stays closed for as long as the program runs, and reopening it is enough to
  have it open again.

#### 2026-11-14 *0.10.96*
- **UltraMail follows a dark desktop everywhere, and a change of the look
  while it is open.** The folder, message-list and reading-pane cards, the
  text fields, the account settings, the composer's attachment chips, the
  contact manager's list, the outbox and the Settings window (which was a
  light window on any desktop) take the desktop's colours; buttons put the
  look's text on the accent and on the red of *Delete account*, so their
  labels read in both looks; dialog icons and the paperclip are drawn in the
  look's ink instead of black. Switching the desktop (or `Appearance.conf`)
  between light and dark restyles every open UltraMail window at once - the
  main window, the composer, the contact manager, Settings and the dialogs -
  where before the hand-set colours kept the look UltraMail was started in,
  and labels lost their sizes.
- **A message's HTML stays on its own white page.** A formatted message keeps
  the sender's colours on a white page - on a dark desktop a framed sheet
  inside the dark reading pane - instead of the sender's dark text on the
  dark pane. The composer's and the signature editor's formatted body is the
  same white page, so the colours picked in the formatting bar (made for a
  white page) stay readable while writing; the plain-text body follows the
  look.
- **A dialog's explaining text no longer runs over its title.** The text under a dialog's bold title starts at the top of its box; centred, a text that wrapped taller than the box spilled up over the title.

#### 2026-11-14 *0.10.95*
- **Folders named like a Windows device, or ending in a dot or space, can have
  their messages downloaded on Windows.** Windows refuses a directory called
  `CON`, `NUL`, `AUX`, `PRN`, `COM1`-`COM9` or `LPT1`-`LPT9` (also before a
  dot, as in "Nul.txt"), and drops a trailing dot or space, so such a folder's
  messages could not be cached there. Their cache directories now carry a
  short `~` code in that place ("Notes." is cached as `Notes~t`, "Con" as
  `C~zon`).
- **Two folders whose names are spelled in different Unicode forms no longer
  share their downloaded messages on macOS.** macOS takes "ü" written as one
  character and "u" followed by a combining "¨" as the same name. Every
  character that can give a name such a second spelling - in any script, as
  the Unicode data lists them (combining accents, Indic vowel signs, Hangul
  jamo, the Ohm and Kelvin signs, ...) - is written in the cache directory as
  `~x` and its code, so every directory name is in one normal form and each
  spelling has its own directory. The first start moves the messages of
  folders whose directory changes.

#### 2026-11-13 *0.10.94*
- **The account tiles' counters lost their coloured backgrounds.** Since the
  theme work the theme's colours are functions that return a colour, and the
  tile's `CounterTint` / `CounterText` handed back a reference to that
  temporary, which was gone before the pill used it. They return the colour
  now: blue, green and orange pills again.
- **PayPal's German receipts were marked as PayPal impersonation.** They come
  from `service@paypal.de`, and the known-sender table listed only
  `paypal.com`: a mail that says "PayPal" from a domain that is not PayPal's
  scored `brand-impersonation` and showed the phishing strip. PayPal's
  regional domains (paypal.de, .at, .ch, .co.uk, .ie, .fr, .be, .nl, .it,
  .es, .pl, .ca, .com.au) are its own now, listed one by one as the table does
  for Amazon, eBay, Google and DHL - not "paypal under any suffix", which would
  trust a squatted paypal.xyz too.
- **A proven sender's links to its own organisation under another suffix are
  its own.** A company signing its mail as `example.de` and linking to
  `example.com` (or `.net`, `.org`, a country's own, `co.uk` included) no
  longer has that link counted as a foreign domain or shown as the warning's
  "button domain". Only when the receiving server proved the From domain, and
  not for the cheap generic suffixes (`example.top`): a forged sender keeps
  every warning.
- **A reply's or forward's quote is in the font the message was shown in.** It
  took the first name of the mail's font list ("-apple-system", PayPal's web
  font), which the editor does not have and drew in a stray substitute; it
  takes the first one installed now.

#### 2026-11-13 *0.10.93*
- **The folder tree no longer scrolls back to the top while you read.** With
  more than one account the tree is taller than its pane, and every folder
  rescan - which runs after each mail check, not only when you ask for it -
  rebuilt it row by row and left the view on the first row: the folder you had
  open scrolled out of sight behind your back, moments after you had picked
  it. The rebuild now holds the view (the framework's new
  `TreeRebuildScope`): the tree comes back scrolled exactly as you left it,
  with the open folder still selected and still at the same height, even when
  the rescan found new folders above it.
- **A folder opened from outside the tree is scrolled into view.** Opening an
  account's inbox from the account bar, or a folder from a message, selected
  its row without bringing it on screen, so in a tall tree the selection was
  invisible. A row already on screen stays exactly where it is.

#### 2026-11-12 *0.10.92*
- **A folder called "a/b" and one called "a_b" no longer share - and
  overwrite - their downloaded messages.** The folder's cache directory wrote
  `/` as `_`, so both were cached in one directory, and so were names with
  `\` or `:` in that place. A literal `_`, `\` and `:` now have codes of their
  own (`a_b` is cached as `a~ub`), and so have the characters Windows does not
  allow in a file name (`* ? " < > |`): a folder called "What?" could not
  have its messages cached on Windows at all. Folders without those
  characters keep their directories. The first start moves the cached
  messages of both earlier layouts; where two folders shared a directory each
  takes its own, and a message both had under the same number is downloaded
  again when it is read.
- **Folders whose names differ only in an accented or non-Latin letter ("Über"
  and "über", "Входящие" and "входящие") no longer share their downloaded
  messages on Windows and macOS.** The code that tells such names apart knew
  only the letters a-z; it now knows the letters of the Latin, Greek,
  Cyrillic, Armenian and Georgian alphabets. A folder named in the usual way
  ("Über", "Entwürfe") keeps its directory; the first start moves the others.

#### 2026-11-12 *0.10.91*
- **The warning strip can be translated in full.** Its advice ("Do not sign
  in, pay or reply ..."), the footnotes that say what phishing, a romance
  scam, a loan scam or a cryptocurrency scam is, and the title of the caution
  on crypto mail now go through `Tr`, so they are in UltraMail's English set
  and follow the language chosen; they were English whatever the language.

#### 2026-11-12 *0.10.90*
- **The phishing warning reads as a list.** Under *Mismatch of domains* the
  sender's domain, the button's (or link's) domain and the scan's reasons are
  numbered 1, 2, 3 ..., and each mention of the two domains is bold and in the
  warning's colour, so the names to compare stand out.
- **Settings > Display > Email warnings.** One switch per warning the strip
  above a message shows: phishing, scam, love scam, loan scam, cryptocurrency
  scam, the caution on crypto mail, and other warnings. Switching one off only
  hides the strip - the message is still checked and its badge still says so.

#### 2026-11-12 *0.10.89*
- **Account settings and the other dialogs no longer stay on top of other
  programs.** They sat above every application's windows and could not be
  sent behind them; now they stay above UltraMail's own window only, as the
  Settings window always did. The change is in the framework's
  `DialogConfig`; see the framework changelog.

#### 2026-11-11 *0.10.88*
- **The desktop's look, and every text translatable.** UltraMail is light
  or dark as the desktop is - or as *Look* on UOS-Settings' Appearance page
  says - in the desktop's font and size: the colours and text sizes of
  `UltraMailTheme.h` are the framework theme's roles now, read when a
  window is built, so a dark desktop gives a dark UltraMail. Every text the
  windows and dialogs show goes through `Tr`, with the sentences built from
  pieces rewritten with placeholders and plurals; UltraMail's own English
  set (`media/locale/en/UltraMail.json`, over the Communication base set)
  is extracted from them, and *Translate UltraMail...* on the Settings page
  opens the localisation editor. The signature verdicts of the engine stay
  English for now.

#### 2026-11-11 *0.10.87*
- **Settings > Mail > Proxy.** IMAP, SMTP, JMAP and the sign-in go through
  the proxy every ULTRA OS application shares, and the page opens the Proxy
  settings dialog to choose it. An HTTP proxy carries the mail connections
  as a CONNECT tunnel; the system's web proxy is not used for mail, its
  SOCKS proxy is.

#### 2026-11-09 *0.10.86*
- **An account's card counted 0 new, 0 unread and 0 waiting although its
  inbox was full of unread mail.** The counters count the mail of the folder
  with the inbox role, and the inbox's mail is always stored under `INBOX` -
  but that row could lose the role:
  - after a change of the account's server (which drops the downloaded mail
    and folders), the next inbox sync re-created the `INBOX` row with no role;
  - a server that lists its inbox as `Inbox` (an IMAP server, in any case; a
    JMAP server, by the mailbox's display name) got a second, empty `Inbox`
    folder with the role - the second "Inbox" under Inbox in the folder tree.

  The server's inbox is now always stored as `INBOX`, the row the sync makes
  for it keeps the inbox role, the stray `Inbox` folder goes at the next folder
  list, and UltraMail repairs an affected mail store when it starts:
  the counters are right at once, "waiting for reply" included.
- **Two folders whose names differ only in case ("Work" and "work") no longer
  share - and overwrite - their downloaded messages.** On Windows and macOS
  they were cached in one directory, so a message in each with the same
  number overwrote the other's file, and deleting one folder deleted the
  other's messages too. A folder named in the usual way ("Sent Items",
  "Drafts") keeps its directory; any other casing gets one of its own, marked
  with a `~` and a short code ("work~1"). The first start moves the cached
  messages of an earlier version; where two folders shared a directory each
  takes its own, and a message both had under the same number is downloaded
  again when it is read.

#### 2026-11-04 *0.10.85*
- **The format bar's Font list shows each font in itself.** Arial, Georgia,
  Courier New and the others are drawn in their own typeface, as the text bars
  of ArtCreator, UltraPaint and UltraVideo show theirs; a font this computer
  lacks shows in a substitute.

#### 2026-11-03 *0.10.84*
- **Settings > Handling > Email send notification: a sent message is
  reported in a popup window or in the status bar.** Until now every message
  sent successfully raised a "Message sent to ..." window that had to be
  closed with OK. The new *Handling* section of the settings window chooses
  between *Show in popup window* (the default, as before) and *Display
  success in status bar*, where the same words appear at the foot of the main
  window and nothing has to be closed. A message that could not be sent is
  still reported in a window either way, since it offers Retry. Saved as
  `send_notification = popup | status-bar` in `preferences.ini`.

#### 2026-11-01 *0.10.83*
- **`UltraMail --minimized`** starts with the window minimized: mail is
  fetched and the unread count reaches the desktop's mail icon as with the
  window open - what UltraDesktop's *Start with the desktop* asks for. On
  Windows the command line now reaches the program (`WinMain` passes it on).

#### 2026-10-30 *0.10.82*
- **The threat scanner names the same attachments UltraMail refuses to
  open.** Whether an attachment is a program is now
  `FileAssociations::RunsCodeWhenOpened`, the question *Open* asks, instead of
  the scanner's own shorter, Windows-only list. Scripts (`.sh`, `.py`,
  `.ps1`), shortcuts (`.url`, `.desktop`), installers (`.pkg`, `.deb`,
  `.msix`), disk images (`.dmg`, `.vhd`) and macOS and Linux programs
  (`.app`, `.AppImage`) are now called programs too, and so is a name that
  hides its extension behind trailing dots or spaces (`setup.exe.`). As
  before, a program sent as a program is *attachment-executable*
  (suspicious) and one dressed as a document *attachment-disguised-executable*.

#### 2026-10-30 *0.10.81*
- **Import: messages saved as files come into UltraMail.** A new *Import*
  button on the toolbar picks `.eml`, Apple Mail `.emlx` and Outlook `.msg`
  files (several at once) and puts them into the folder on show of the
  account on screen. They are uploaded to the account's server, as the
  Drafts and Sent copies are, so the folder's sync brings them into the list
  and every other device sees them too. An Outlook message is built again as
  a standard message: sender, recipients, subject, date, Message-ID and
  In-Reply-To, the HTML body with its plain text, the pictures it shows and
  its attachments (an attached Outlook item is not carried over). The
  imported messages arrive marked as read. A file that is not a message is
  named in one alert with the reason, and the others are still imported.
  Reads the `.msg` through the framework's new `UltraCanvasOutlookMessage`
  (`Docs/UltraCanvas/UltraCanvasOutlookMessage.md`).
- **An attachment that is a program or a script is never opened.** *Open*
  on an `.exe`, `.bat`, `.js`, `.ps1`, `.lnk`, `.msi`, `.iso`, `.sh`,
  `.desktop`, `.appimage` and the rest
  (`FileAssociations::RunsCodeWhenOpened`) no longer hands it to the system,
  which would run it - the commonest way mail carries malware. UltraMail says
  so and offers to save it instead; it is not even written to the
  attachment cache. An unnamed part is judged by the name its media type
  gives it too.

#### 2026-10-28 *0.10.80*
- **Mail security per account.** *Account Settings > Security > Mail
  security…* - and, with *Skip*, right after an account is added - sets how
  the account signs and encrypts: its S/MIME certificate (Import / Remove,
  moved here from their own row), the OpenPGP key it signs with (the
  keyring's secret keys by name, address and fingerprint; by default the one
  whose user id is the account's address), and how its new messages, replies
  and forwards start - *Off*, *S/MIME* or *OpenPGP*, *Sign*, *Encrypt*. The
  compose window's Security row starts from that and stays changeable per
  message; a reply to encrypted mail still starts encrypted.
  - Stored with the account (`AccountSecurity`, mail.db schema 13,
    `LocalStore::SetAccountSecurity`); `OpenPgpSecretKeys`, and
    `SecureKeys::openPgpSigningKeyFor` signing with the chosen key.
  - `test_securemime`: the defaults stored and kept across a re-added
    account; the secret keys listed, a chosen key signing, an unknown
    fingerprint refused.
- **S/MIME signatures from real authorities are vouched for on Windows and
  macOS too.** The certificate check uses the operating system's trusted
  roots there (Windows' certificate stores, macOS's keychains), as it used
  Linux's; until now a signature from a public certificate authority read
  "not vouched for here" on those two systems.

#### 2026-10-28 *0.10.79*
- **S/MIME runs on UltraCrypt.** Certificates, their trust check, signing,
  checking, encrypting, decrypting and PKCS #12 import are UltraCrypt's X.509
  and CMS (`UltraCryptX509.h`); `UltraMailSmime.cpp` keeps only what each
  finding means to the reader, and UltraMail links no OpenSSL of its own. A
  certificate that holds but is not one for signing mail now says so.

#### 2026-10-28 *0.10.78*
- **The mail on the computer is encrypted.** The mailbox index (`mail.db`),
  the address book, the outbox, the cloud accounts and every downloaded
  message are ciphertext on disk, under a random storage key kept in the
  vault (`UltraMailStorage.h`): each database is an encrypted SQLite file
  with a key of its own derived from it, each message file is sealed whole
  with XChaCha20-Poly1305. Copied off the computer, or opened with the sqlite3
  shell or UltraDBAdmin, they show nothing; with a Primary Password nothing
  on the computer opens them without it.
  - An earlier version's mailbox is converted at the first start: the
    databases before the window opens (17 ms for the demo mailbox), the
    message files on a thread of their own. Reading takes a plain file as
    it is meanwhile.
  - Attachments opened for viewing are plain copies for the viewer, so they
    are deleted at every start now (they were kept for a week).
  - EmailCleaner reads UltraMail's mailbox with the same key, taken from the
    vault with the device key; with a Primary Password set it says it cannot.
  - `test_storage` checks the storage key, the derived keys, sealing and
    opening (a changed byte and another key refused, a plain file read),
    converting plain message files and the mailbox database in place.
- **The data folder is yours alone.** UltraMail makes its data folder
  owner-only at every start (`SecureDataDir`), before the instance lock is
  written into it: the folder and the folders in it `rwx------`, the files
  directly in it `rw-------`. An earlier version created it with the
  system's default, which on many Linux systems let every other user of the
  computer read the mail, the databases and the vault; that folder is
  tightened the first time. Windows' per-user `%APPDATA%` was already
  private and is left as it is.
- **A Primary Password.** *Settings > Privacy > Primary Password* sets one,
  changes it and removes it (each asks for the current one first). Once set,
  UltraMail asks for it when it starts, before it reads anything stored: a
  wrong one is asked for again in the same dialog, Cancel ends the start. It
  protects the account passwords and sign-ins in the vault, whose device key
  is then gone, so nothing on the computer opens the vault without it.
  - The vault now opens at the start, before the mailbox (about 0.1 s, the
    Argon2id key derivation), instead of after the window is up.
  - A vault from an early version that was made with a master password and
    never got a device key is now treated as having a Primary Password: it
    is asked for at the start, and *Remove* turns it off. Before, typing it
    once turned it into a device key without a word.
  - The password dialog says *Primary Password* throughout; two passwords
    that do not match, or none typed, ask again in place instead of closing
    the dialog.
- **Signed and encrypted mail: S/MIME and OpenPGP.** Mail on the computer is
  now exactly as readable as it was on its way to the server: encrypted mail
  stays encrypted on disk and is decrypted only for the reading pane.
  - Reading: S/MIME (signed, opaque-signed, encrypted) and OpenPGP (PGP/MIME
    signed and encrypted, inline and clear-signed PGP) are decrypted where a
    key here opens them and their signatures checked; pills say what holds -
    *Encrypted*, *S/MIME* / *OpenPGP* green (vouched for), amber (holds,
    nobody vouches), red (changed after signing). An encrypted message no key
    opens says why instead of showing ciphertext.
  - Sending: the compose window's *Security* row (Off, S/MIME, OpenPGP; Sign,
    Encrypt). Encrypted to every recipient and to the sender; Drafts, the send
    and Sent use the same secured bytes; a missing recipient certificate or
    key is named before anything is queued, and a message that cannot be
    secured is never sent in plain text. Replies to encrypted mail start
    encrypted.
  - Keys: an S/MIME certificate and key imported from a `.p12` / `.pfx` in
    *Account Settings* (kept in the vault; only for the account's address);
    correspondents' certificates learnt from their vouched-for signatures
    (address book schema 4); OpenPGP through the user's GnuPG keyring, with
    `application/pgp-keys` attachments offered for import.
  - Built with OpenSSL 3 (S/MIME) and GPGME (OpenPGP) where found; the
    outbox gains schema 5 (the draft's security choice).
  - `test_securemime` checks the MIME pieces, S/MIME signing (untrusted,
    tampered, LF line ends), encrypting to recipient and sender, PKCS #12
    import, the outbox filing only ciphertext, and OpenPGP signing,
    encrypting and inline messages against a throw-away keyring.
- The *S/MIME* / *OpenPGP* pill no longer says UltraMail does not check such
  signatures.
- **OpenPGP on macOS.** The macOS suite bundles GPGME (built by vcpkg for
  macOS 14, with libassuan and libgpg-error); GnuPG is the user's, from
  Homebrew (`brew install gnupg pinentry-mac`) or GPG Suite, and UltraMail
  finds it in their folders although a Finder-started app's `PATH` lacks them.
- OpenPGP is not built on Windows on Arm: there GPGME's first operation ended
  the process (CI's windows-11-arm, MSYS2 CLANGARM64), which in the app would
  quit it on opening an OpenPGP message. S/MIME is unaffected.

#### 2026-10-27 *0.10.77*
- **A JMAP sync keeps its connection.** UltraMail asks UltraNet to pool
  HTTP connections per thread (`UltraNetConfig::reuseHttpConnections`), so
  a mailbox sync reuses one connection to the server instead of a fresh
  TCP and TLS handshake for every call - what "Fix email dates in the JMAP"
  set out to do, now switched on by UltraMail alone rather than for every
  program.

#### 2026-10-27 *0.10.76*
- **The account bar's counters filter the message list.** A click on
  *New today* shows the account's inbox with only its unread mail from today,
  *Unread* all of its unread mail (today's too, though the number counts
  only the mail from before today), and *Waiting for reply* only the mail
  waiting for an answer. A click anywhere else on the account's card (tile or summary card)
  shows all of its mail again. Each counter has its own tooltip, and the one
  in use is outlined in its colour.
- **A filter card under the account.** While the list is filtered, a second
  row under the account bar holds a card in the look of the account tiles,
  placed under the account's own tile (it follows the tile when it is dragged
  to another place). It names the filter ("Showing: New today") and has a
  **Show all emails** button. It also shows a filter chosen from the list's
  *Show emails ▸* menu, and goes when switching folders clears the filter.
- `UltraMailAccountBarTest` clicks every counter and checks the filter card's
  place; `UltraMailFolderTreeTest` checks what each counter's filter shows;
  `test_messagefilter` checks the new filter.
- **A payment reminder whose "invoice" is a web page is marked as a scam.**
  A "Mahnung" with the invoice attached as `Rg-2608144_(563804).html`, sent
  in a plumbing firm's name from a music site's address, was not flagged:
  no rule looked at an `.html` attachment or at a company name over a
  foreign domain. Three new findings:
  - `attachment-web-page` - a web page attached (`.html`, `.htm`, `.xhtml`,
    `.mht`) opens in the browser, outside the mail program: Suspicious, and
    40 points when the mail or the file name speaks of an invoice, a reminder
    or a payment, since real invoices come as PDFs.
  - `attachment-active-page` - the attached page (or an SVG picture) is read
    as the browser would run it: one that loads a script from a website, has
    a form, sends the browser on or decodes a hidden page is a Scam on its
    own. The reminder's page loaded a script from a hacked site. It still
    counts for a sender you trust (their mailbox may be the one hijacked).
  - `sender-company-mismatch` - the display name names a company whose own
    domain the mail itself gives ("questions to fibu@bug-rohrreinigung.de")
    while it came from an unrelated domain. Not for a free mailbox, "… via
    …", or a sender domain carrying the company's name; a domain DKIM or
    DMARC proves (an invoicing service) gets only a hint.
- The reading pane names such a mail *phishing* and advises not to open the
  attached page. The rules revision moves to 2026-10-27, so stored mail is
  scanned again.
- **The warning strip's footnote is marked with "*".** *"Warning: This is
  likely a phishing\* email!"* and the explanation under it start with "*"
  instead of "²" - each warning has a single footnote, so a "2" read like a
  second one.

#### 2026-10-25 *0.10.75*
- **Copy link over a linked picture.** A right-click on a picture that is a
  link - a newsletter's "Buy now" or "Read more" button - offers *Copy link*
  as a text link does, above *Copy* and *Select All*, and no longer opens the
  link in the browser. `UltraMailMessagePreviewTest` checks it.

#### 2026-10-25 *0.10.74*
- **Incoming mail never adds a no-reply address to the contacts.** A known
  service was filed under Services for whatever address it wrote from, and
  some services send from a new `no-reply-<code>@...` address in every
  message - Anthropic's mail had put 77 "Anthropic" contacts in Services,
  one per message. Nobody writes to a no-reply address (it was already never
  offered as a recipient suggestion), so the collector now skips it, known
  service or not; the service still reads as a business sender without a
  contact. Writing to such an address yourself still adds it.
- **Services > right-click > *Remove no-reply contacts…*** removes what the
  old rule left behind: the no-reply contacts UltraMail filed by itself -
  one address, no phone, no group, and the "collected automatically" note -
  after a confirmation that lists the first few. A no-reply contact you
  filed yourself is kept.
- `test_contacts` checks that a no-reply sender is not collected and what
  `ContactCollector::CollectedNoReply` finds.

#### 2026-10-24 *0.10.73*
- **Copy link.** A right-click on a link in a message - formatted (HTML) or
  plain text - offers *Copy link* at the top of the menu, above *Copy* and
  *Select All*: it puts the link's address on the clipboard as the message
  wrote it, without opening it.

#### 2026-10-24 *0.10.72*
- **The compose window's toolbar is one row, with Send on top.** The window
  opens wide enough (1140 px) for every formatting tool in a single row
  above the text, and the action row - *Send*, *Attach file…*,
  *Cloud link…* and, apart on the right, *Cancel* - moved from the bottom to
  the top of the window, above the address fields.
- **Font and Size name the text at the cursor.** In place of the words
  "Font" and "Size" they show the font and the size of the text the cursor
  is in, or of the selected text: *Default* for text without a font or size
  of its own (the reader's program picks it), and a font or size the lists
  do not offer - a reply quoting Calibri 10.5 - is added to the list and
  shown. Over a selection in several fonts they keep what they showed.
- **Text or background colour.** A switch with two icons in front of the
  colour swatches picks what a swatch colours: the letters, or the
  background behind them, like a highlighter, with a palette of light
  colours (white takes the background away). It is sent as the HTML's
  `background-color`.
- **Settings > Reading > Attachments: at the bottom or on the right side.**
  A message's attachments are shown in a row under it, as before, or in a
  column at its right, which keeps the message its whole height. The
  choice is for reading (the reading pane) and for writing: the compose
  window puts the files attached in the same place, inside the editor's
  frame under the toolbar. It applies at once, to compose windows already
  open too.
- `UltraMailFormatBarTest` checks the formatting bar in a real window: one
  row, the font and size shown at the cursor, and the two colour targets.
- **The compose window looks like a mail program's.** The formatting tools
  are icons now - bold, italic, underline, strikethrough; left, centre,
  right; bulleted and numbered lists, quote in and out; a line, a link, a
  picture - flat, in groups with thin separators, each named by its tooltip.
  They sit on a tinted strip framed together with the message body, so the
  body is a clear place to write rather than an open white area. *Plain text |
  Formatted* shows a mark for each. *Send*, *Attach file…* and
  *Cloud link…* (was *Attach cloud link…*) carry icons. The signature
  editor has the same toolbar and frame.
- **Dialogs open with a header**: an icon tile, a title and the line that
  says what the dialog is for - Add an email account, the master password,
  the browser sign-in code, the wait while server settings are looked up or
  a sign-in completes (with a moving busy bar), Account settings and the
  signature editor. Their action buttons carry icons (Continue, Save,
  Unlock, Delete account, Edit signature…, Show info, Send now, Edit…,
  Add contact, Add group), and the settings window's sections (Mail,
  Reading, Privacy, Display, Warnings) have icons in its tree. The icons
  are UltraMail's own set, `media/icons/ultramail/`.
- **The signature editor's Save and Cancel are shown again.** Its button
  row was sized with a width of 0, which kept the dialog's column from
  stretching it, so the row - *HTML source*, *Cancel* and *Save* - was laid
  out zero pixels wide and never drawn.
- Demo: `ULTRAMAIL_DEMO_DIALOG=<name>` opens one dialog on its own to look
  at it (`wizard`, `password`, `password-new`, `oauth`, `wait`, `outbox`,
  `settings`, `account`).

#### 2026-10-23 *0.10.71*
- **No missing-fonts notice when writing mail.** The new notice in the
  framework's WYSIWYG editor lists the fonts a document names that the
  computer lacks. It is turned off in the compose window and in the signature
  editor. A mail often names its sender's fonts (Calibri, Arial), the text
  shows fine in a substitute, and a notice above the message being written
  would only be in the way.

#### 2026-10-23 *0.10.70*
- **Deleting a contact reports a failure instead of half-doing it.**
  `ContactStore::Remove` ran its three deletes (emails, phones, the contact)
  without looking at their results and committed anyway, so a delete that
  failed part-way could leave the contact's phones or emails behind and still
  report success. It now goes through `RemoveAll`: a failed statement rolls
  the whole delete back and is returned.

#### 2026-10-23 *0.10.69*
- **No-reply addresses are no longer suggested.** The To / Cc / Bcc fields
  offered every address in the address book, so a collected
  `noreply@...`, `no-reply@...`, `do-not-reply@...` or `noreply.billing@...`
  sender came up beside the people one writes to. An address whose local
  part reads "noreply" or "donotreply" (ignoring `-`, `_` and `.`) is now
  left out; it stays in the address book.
- **A right click on a suggestion has a menu.** *Edit contact…* opens the
  contact editor for that address; *Delete address* removes it from its
  contact, after asking (a contact left with no address is deleted); *Set as
  SPAM* puts the sender on the blocked list, as the sender menu's *Block this
  sender* does, so its mail is judged again. The field then shows its
  suggestions as they now are.
- **Blocked senders are not suggested**, whether blocked from that menu, the
  sender menu or *Settings > Warnings > Trusted & blocked*.
- **Edit contact edits the address it was opened for.** The contact editor
  always showed - and saved over - a contact's primary address, so *Edit
  contact…* on a contact's second address, from a suggestion or from a
  message that address sent, showed another one. It now shows that address
  and changes only it, keeping its label and the contact's other addresses;
  emptied, the address is removed, and changed to another of the contact's
  addresses, the two become one.
- **Incoming mail no longer fills the address book with strangers.** Every
  sender of new mail in the inbox was added, spam included - so spammers
  were offered as recipients, and their next mail read as from someone in
  the address book instead of a *New sender*. Now only senders in the
  known-sender registry (shops, platforms, services) are added from incoming
  mail, under Services; a person joins the address book when you write to
  them, or add them. Contacts collected before stay until deleted.
- **A deleted address stays deleted.** Deleting a contact, or an address
  from the suggestion menu, remembers it, and incoming mail does not add it
  back; neither is a blocked sender added. Writing to it still adds it.
- **Writing to a picked suggestion no longer makes a broken contact.** A
  recipient written as "Anna Schmidt <anna@example.com>" was remembered with
  that whole text as its address - a second contact beside the real one. Its
  name and address are now read apart.
- **A forged service is not filed as one.** A sender in the known-sender
  registry (a shop, a platform) went under Services on its From address
  alone, which anyone can write. It is added now only when the receiving
  server proved the sender's domain (DKIM or DMARC).
- **Remove what the old collector left behind.** *Contacts*, right-click
  *Other* > *Remove collected contacts…* lists the contacts there that are a
  name and an address and nothing else, never written to (no mail in the
  Sent folders went to them), and removes them all at once after asking.
- **A service's mail downloaded later still files it.** The proof of a
  sender's domain comes with the message's body, so a known service whose
  mail was first held without its body was never collected. It is now, once
  the body arrives: when the next update fetches the bodies an earlier one
  missed, when the message is opened, or when its body is fetched to
  unsubscribe.

#### 2026-10-22 *0.10.68*
- **The message list shows a tooltip only where a cell cuts its text off.**
  Resting the pointer on any row showed "sender <address> - unread" with the
  date on a second line, wherever the pointer was and however much of the row
  was readable, in a box two lines high. Now only a cell whose text did not
  fit gets one, on one line and holding what the cell lacked: the sender's
  name and address in *From*, the whole subject in *Subject*, the full date
  in *Date*. A sender, subject or date shown in full gets none. The badge
  column keeps its own tooltip (what the sender is, and why).
- **Switching an account between IMAP and JMAP asks for the password again.**
  The account settings page kept the stored password when the *Protocol*
  changed, so an account switched to JMAP - whose server often wants its own
  app password or API token - could be saved but not connect. Choosing the
  other protocol on a password account now shows a warning under the fields
  and makes the password field *Required*; *Save* and *Save anyway* wait for
  it and put the cursor there. Switching back to the saved protocol lifts the
  demand; an account signed in with OAuth2 keeps its tokens and is not asked.

#### 2026-10-22 *0.10.67*
- **Saving an attachment opens in the Downloads folder on Windows.** The save
  dialog's first folder looked for `Downloads` under `HOME`, which Windows does
  not set, and read it through the narrow `getenv`. So on Windows it fell back
  to `.` - the folder UltraMail was started from, which is System32 from the
  MSIX package. It now takes the Downloads folder Windows names, wherever it
  was moved or redirected (`GetWellKnownUserFolders`), and the home folder
  (`HOME`, or `USERPROFILE` on Windows) as UTF-8 when there is none.
- **The UltraNet plug-in folder comes from UltraNet.** UltraMail looked for
  `Plugins/UltraNet` beside its executable itself. UltraNet now does that by
  default, so UltraMail keeps only its `ULTRAMAIL_PLUGIN_DIR` override, which
  it now reads as UTF-8.

#### 2026-10-21 *0.10.66*
- **Loan and credit offers from anyone but a bank are marked as scams.**
  "My group renders loan facilities at 3% yearly", "LOAN FUNDING / FINANCING
  OFFER from $5 Million", an investor ready to "fund viable projects" - the
  new finding `loan-offer-fraud` reads the subject and text for a loan,
  credit or project funding being offered. With a rate, a repayment, a
  return or a sum named ("USD/EURO 10M - 500M", which the money check now
  reads too) it is a Scam on its own; the bare offer from an unproven sender
  is Suspicious. A bank in the brand table whose domain the receiving server
  proved (DKIM or DMARC) is never flagged; a bank's address nothing proved,
  or another sender that proved its own domain, gets only a second look, and
  such a sender's newsletters none. The reading pane names it a *loan scam*
  and says what the "lender" is after. The rules revision moves to
  2026-10-21, so stored mail is scanned again.
- **A switch of its own for it.** *Settings > Spam/scam warnings* has *A loan
  or credit offered by anyone but your bank* (`warn_loan_offers` in
  `preferences.ini`, on by default), apart from the advance-fee letters.

#### 2026-10-21 *0.10.65*
- **A click on a new-mail toast opens the mail even after the program that
  showed it has quit.** On Windows the toast is put up by whichever program
  hosts the message bus (UltraFiler, say). Once that program had quit, the
  toast still waited in the Action Center, and a click on it did nothing.
  UltraMail is now the activator of its own toasts: Windows hands the click
  to it, or starts UltraMail for it when it is closed, and the toast says
  which mail it was about - the account, and the folder and message when it
  announced one - so that mail opens. A click that reaches UltraMail both
  ways opens it once (framework changelog: `notification-activator`).

#### 2026-10-21 *0.10.64*
- **A JMAP account is checked the moment its server reports new mail.**
  UltraMail keeps a watch open on every JMAP account (the server's event
  source, through the UltraNet JMAP plug-in's new push - framework
  changelog: `jmap-push`) and checks the account at once when the server
  announces a change to its mail or folders, instead of waiting for the
  interval chosen in *Settings > Mail*, which stays as the safety net. The
  watch opens once the vault is usable, is reopened a minute after the
  server or the network ended it, follows a changed server, and ends with
  the account; `trace.log` says when one opens, ends and fires.

#### 2026-10-21 *0.10.63*
- **A JMAP account is found by itself, and sends, marks, moves and deletes
  through JMAP.** Adding an account at a domain the provider table does not
  know now asks the domain for its JMAP server before the autoconfig
  documents: the DNS SRV record `_jmap._tcp.<domain>`, else
  `https://<domain>/.well-known/jmap`; a server that answers with its
  session resource, or asks for a sign-in first (Fastmail, Stalwart), is
  taken - as the host the answer came from, after redirects - and the
  wizard says *a JMAP server was found for <domain>*. Such an account has
  no SMTP server and sends through JMAP (the UltraNet JMAP plug-in's new
  write path - framework changelog: `jmap-write-path`): the message is
  uploaded, submitted as the account's identity for the From address and
  filed in Sent by the server. On the settings page the *Outgoing (SMTP)*
  rows are optional for a JMAP account - *empty sends through JMAP* - and
  an SMTP server entered there is used instead. Marking read or flagged,
  moving to a folder, Junk and Delete (to the Trash mailbox, or gone for
  good when there is none), the reconcile of reads and deletions made
  elsewhere, and the copies in Drafts and Sent now work for a JMAP
  account; the *phase 1 is read-only* answers are gone. A message queued
  for an account whose plug-in is not loaded stays in the outbox with that
  reason while the others are sent. Also: on the settings page, typing a
  port for a JMAP server no longer flips the (disabled) security dropdown
  to STARTTLS.

#### 2026-10-21 *0.10.62*
- **An account's incoming server can be JMAP instead of IMAP.** The server
  settings page - the account's Settings, and the manual page when nothing
  is published for a domain - starts with a *Protocol* row: **IMAP**, as
  every account was, or **JMAP**, the JSON-over-HTTPS mail protocol of
  Fastmail, Stalwart, Cyrus and Apache James. Choosing JMAP renames the
  incoming rows, sets the port to 443 (an unusual port you typed stays),
  fixes the security to SSL/TLS - a JMAP server is HTTPS - and offers the
  sign-in methods JMAP has (Automatic, Normal password, OAuth2). The sign-in
  check on Save, every sync, the message actions and the Drafts and Sent
  copies of such an account go through UltraNet's JMAP plug-in
  (`ultranet_jmap`), and a missing plug-in is reported by name - *the JMAP
  plug-in was not found* - as the IMAP one was. Sending still goes through
  the outgoing (SMTP) server; what the JMAP plug-in does not yet do (flag
  changes, moves, copies) says so when tried. The choice is stored with the
  account (`incoming_protocol` in `mail.db`, schema 12) and switching an
  account between the protocols fetches its mail anew. Engine:
  `MailProtocol` on `MailServerSettings` (`UltraMailTypes.h`),
  `AutoDiscovery::IncomingServerUrl` (replaces `ImapServerUrl`: `jmap://`
  for a JMAP server), `LoginCheck::Incoming` (was `Imap`),
  `ServerFolders::mailbox` for the outbox copies; `Docs/UltraMail/AccountSetup.md`
  section 5 describes the page.

#### 2026-10-19 *0.10.61*
- **An *Attach cloud link* upload that was complete when the connection
  went is put in place, not thrown away.** To an FTP or SFTP account the
  upload goes to a hidden part name and is renamed once complete; a
  connection that died between the last byte and the rename left the whole
  file under the part name, and the next use of the account deleted it as
  an unfinished upload. Now it is given its name the next time UltraMail
  uses the account (replacing the file there only if it finished within the
  hour, otherwise kept beside it as *report (2).pdf*). UltraCloud does this
  for every application (framework changelog:
  `ftp-upload-cut-off-before-rename`).

#### 2026-10-17 *0.10.60*
- **An *Attach cloud link* upload to an FTP or SFTP account no longer leaves
  half a file behind.** Such a server writes an upload into the file as it
  arrives, so quitting UltraMail during one - or a connection that broke -
  left the part already sent on the server under the file's full name, and
  an upload that replaced a file had destroyed the old one with its first
  byte. The upload now goes to a hidden part name (`.report.pdf.part`) and
  is renamed into place once complete, and what one that did not finish
  left is removed the next time UltraMail uses that account - even when
  UltraMail was quit, or ended, during the upload. The quit question says
  so: *What was sent is removed from Studio FTP the next time UltraMail uses
  it.* UltraCloud does this for every application (framework changelog:
  `ftp-uploads-in-place`).

#### 2026-10-17 *0.10.59*
- **Closing a compose window during a cloud upload no longer risks a
  crash.** *Attach cloud link* uploads a file, lists folders and makes the
  link on threads of their own, and its *Add account…* waits for the browser
  sign-in; each of them used the application's cloud service through a
  plain pointer, so one still running when the window - or UltraMail - closed
  could use it after it was freed. UltraMail now keeps its cloud accounts,
  their secrets and the service in shared ownership, and hands the picker
  the shared service, which every one of those threads holds until it ends
  (`ShowCloudLinkPicker`'s new shared form, see the framework changelog).
- **Quitting during a cloud upload asks first.** Closing UltraMail's last
  window ended an upload *Attach cloud link* was still running - the file
  never arrived, and nothing said so. That close now asks *An upload is
  still running — quit anyway?*, naming the file and the cloud account it
  goes to; *Keep UltraMail open* (the default, and what Return gives) leaves
  everything as it was, *Quit anyway* closes. Closing a window that is not
  the last asks nothing - the upload carries on behind the windows still
  open. Downloads are asked about the same way. The framework side is
  `CloudService::TransfersInProgress` (see the framework changelog).

#### 2026-10-16 *0.10.58*
- **An unreachable sign-in service is worded like every other failure.**
  When a browser sign-in could not reach the sign-in service, the alert
  repeated UltraNet's raw message; it now leads with the same sentence
  `FriendlyMessage` gives for *the sign-in service* (*The sign-in service
  could not be found. Check your internet connection.*), then the service's
  address and its `/healthz` check. A refusal from the provider, and a
  sign-in straight to a provider with a client of its own, keep the
  framework's own reason - the service was not at fault there.

#### 2026-10-15 *0.10.57*
- **A failure names the server it talked to.** The sentence an alert leads
  with for a failed network operation (`FriendlyMessage`) said *the mail
  server* for every result code, whatever had been talked to, so a
  one-click unsubscribe that could not reach the list's web server was
  worded as a mail-server problem with advice about the account's server
  address. The caller now names what it talked to - the mail server unless
  it says otherwise - and the account advice (the password, the address and
  port on the settings page) goes with the mail server only: *The sender's
  unsubscribe server could not be found. Check your internet connection.*
  An HTTP-level refusal says its status (*… answered with an error (HTTP
  503).*). The helpers moved from the alert layer into the engine
  (`UltraMailResultText.h`), where the tests read them.

#### 2026-10-15 *0.10.56*
- **The cards and list rows are the framework's.** The page, the white cards
  and their captions (the Folders, message list and Message panes) are drawn
  from the framework's `GroupBoxVisualStyle::SectionCard()` preset and its
  `Colors::SectionPage` / `SectionCard*` colours, and the rows' hover and
  selected tints are `Colors::ListRowHover` / `ListRowSelected`, instead of
  UltraMail's own copies of the same values. UltraPaint's side panel uses
  them too, so the two keep looking alike. No visible change (framework
  changelog: `section-card-and-light-picker`).

#### 2026-10-15 *0.10.55*
- **A browser sign-in that fails before the browser opens says what
  failed.** When the sign-in service could not be reached - its name did not
  resolve, a proxy blocked it, the service was down - the alert said *The
  mail server could not be found*, the wording for an IMAP server, and
  dropped the real reason. It now gives the sign-in's own reason (*The
  sign-in service did not answer: could not resolve host …*, or the
  provider's refusal) and, for a service out of reach, the service's address
  and its `/healthz` page to try. The timing trace (`trace.log`) says which
  way every sign-in and token refresh goes - *through the sign-in service
  https://…* or *directly, with this installation's own client (oauth.ini or
  the environment)* - so an `oauth.ini` that still carries a `[google]`
  client, which makes Google sign in directly and bypass the service, is
  found in one look. Section 6 of `Docs/UltraMail/AccountSetup.md` has the
  row.

#### 2026-10-15 *0.10.54*
- **No connection alert while a computer that was just switched on is still
  getting online.** UltraMail now remembers when it last reached a mail
  server (`last-connected` in the data folder, written at most once a
  minute). When it starts, or the computer wakes, and that was more than ten
  minutes ago, the computer was most likely switched off - and right after it
  is switched on, the network is often not up yet. For the two minutes that
  follow, a background mail check (or a folder opened) that fails raises no
  alert, *whatever the reason*: the failure shows on the status line, and the
  connection pill's tooltip says the computer was probably just switched on.
  When the time is up, the accounts held back are checked once more, and only
  what still fails then is reported.
  - Until now only "the server could not be reached at all" was held back
    (for ten minutes, which stays as it was). A network that is only half up
    also breaks a connection off in the TLS handshake or in the middle of a
    read - on Windows a certificate revocation check that cannot get out yet
    can fail the handshake - and a clock not yet set after boot can make a good
    certificate look expired; each of those raised *"New mail could not be
    fetched"* at once.
  - *Settings > Mail > Connection* sets how long: not at all, 30 seconds, 1,
    2 (the default), 3, 5 or 10 minutes (`switch_on_quiet_sec` in
    `preferences.ini`). Update in the toolbar always reports at once.
  - A restart of UltraMail on a computer that was online a moment ago is not
    a switch-on: there is nothing held back then. A missing or unreadable
    `last-connected` file counts as switched off, the safe side.
  - The timing trace says when the period began, and why.

#### 2026-10-15 *0.10.53*
- **The browser sign-in goes through the ULTRA OS sign-in service, and
  UltraMail carries no OAuth secret any more.** Gmail, Outlook / Microsoft
  365 and Yahoo sign in through `https://oauth-callback.ultraos.eu`
  (`Server/OAuthCallback`, a small FastAPI application behind nginx): the
  service holds the providers' OAuth client registrations - the client id
  and the secret, which used to be baked into every build - and is the
  public https address the providers send the browser back to. UltraMail
  asks the service to start the sign-in (sending only the PKCE challenge),
  opens the consent page, collects the authorization code from the service
  once the provider has redirected there, and exchanges it - and later
  refreshes the token - through the service. The PKCE verifier never leaves
  UltraMail, so the code is useless to anyone else; the service stores
  nothing. What changes for the user:
  - **Yahoo signs in like everyone else.** Yahoo insists on an https
    redirect, which a desktop program cannot be, so the sign-in used to end
    on a code to copy out of the browser and paste into a dialog. Now
    Yahoo's page sends the browser to the service, which says *Signed in
    with Yahoo*, and the dialog is gone. (The app password stays the
    recommended way in until Yahoo grants the client its Mail permission.)
  - **The baked-in client is gone.** `ULTRAMAIL_GOOGLE_CLIENT_ID` and the
    other configure-time credentials, their XOR obfuscation and
    `scripts/generate_oauth_defaults.py` are removed; the service's address
    is built into the framework's UltraNet instead
    (`ULTRANET_OAUTH_SERVICE_URL`, default the public service,
    `cmake/oauth.local.cmake` may set it, empty = none), one setting for the
    process. `package-linux.sh` passes no credentials any more.
  - **The composer's cloud links sign in the same way.** *Attach cloud
    link…* with Google Drive, OneDrive or Dropbox goes through the service
    too (UltraCloud), so those accounts need no client of their own either;
    before, a build without a baked-in client could not sign in to them at
    all.
  - **An installation can point elsewhere, or sign in directly.**
    `[service] url = …` in `oauth.ini` or `ULTRAMAIL_OAUTH_SERVICE_URL`
    names another service, `off` turns it off; a client of the
    installation's own (`[google] client_id = …`, `ULTRAMAIL_*_CLIENT_ID`)
    still works as before and bypasses the service for that provider -
    with Yahoo's pasted code in that case. The hint that said "no OAuth
    client is configured" now says the service is off, and what to set.
  - **A sign-in from an earlier build cannot be refreshed through the
    service**, because its refresh token belongs to the old client. The
    next refresh fails with *The sign-in has expired; sign in again*, and
    *Sign in with …* on the account's settings page signs in anew.
  Framework: the client side is UltraNet's (`UltraNetOAuth2Service.h`,
  framework changelog `oauth2-sign-in-service`). The privacy notice
  (`Docs/Legal/Privacy/UltraMail.md`) names the service as a recipient of
  the sign-in's authorization code and refresh traffic.

#### 2026-10-13 *0.10.52*
- **The data folder is `~/Library/Application Support/UltraMail` on macOS.**
  macOS was treated like Linux, so the mailbox database, the credential vault
  and the preferences went to `~/.local/share/UltraMail` - while UltraSocial
  and the desktop's clipboard history already kept theirs in Application
  Support, the place the platform means for them. The rule is now the
  framework's one rule (`UltraCanvasDataFolder.h`, shared with UltraPassword,
  UltraAuthenticator, UltraSocial and EmailCleaner), which
  `engine/UltraMailPaths.h` applies: `%APPDATA%\UltraMail` on Windows,
  Application Support on macOS, `$XDG_DATA_HOME` or `~/.local/share`
  elsewhere, and `$XDG_DATA_HOME` wins everywhere when it is set. On the first
  start a folder an earlier version left in `~/.local/share` on macOS is moved
  into place whole, vault included, so the accounts, the mail and the saved
  passwords open as before; the move is noted in the timing trace. Linux and
  Windows installations are untouched.

#### 2026-10-12 *0.10.51*
- **One UltraMail at a time.** Starting UltraMail while it is already
  running no longer opens a second copy - two copies on the one mailbox
  synced the same accounts twice, wrote the database from two processes and
  could send the outbox twice. The second start brings the running window
  forward (restored if it was minimised; an open dialog comes forward with
  it) and quits. A copy that is still starting is waited for for up to ten
  seconds; one that does not answer at all is reported with *"UltraMail is
  already running"* instead of a silent exit. Decided by the framework's new
  single-instance helper (`UltraCanvasSingleInstance`) and its lock on
  `instance.lock` in the data folder (framework changelog: `instance-lock`),
  which the system releases when UltraMail ends - a crash
  never stops the next start. The request to come forward travels over
  UltraMessage (`org.ultraos.ultramail.show`); the timing trace says which
  way a start went.

#### 2026-10-11 *0.10.50*
- **An attachment's menu no longer covers the chip.** At the foot of the
  window a click on an attachment chip opens its Open / Save As menu above
  the chip. The chip worked out where from a menu height of two rows, which
  left out the menu's panel padding and border, so the menu came down over
  the top of the chip - where the second click of a double-click landed on
  *Open*. The chip now hands its bounds to the framework's new
  `OpenMenuAnchored` (framework changelog: `menu-anchors-symbolic-icons`),
  which measures the menu and ends it just above the chip; the preview's
  More menu opens the same way. The menus' line icons also follow the theme
  now: painted in the entry's text colour, light on a dark menu.

#### 2026-10-11 *0.10.49*
- **Privacy by default.** The two sender-icon downloads (*Settings → Privacy →
  Sender icons*: the icons of known services, the website icons of other
  senders) are **off** on a fresh install, and *Restore default* turns them
  off. Each download tells a third party's web server the reader's IP
  address; a new installation now contacts nobody but the reader's own mail
  server until the reader decides otherwise. An existing `preferences.ini`
  keeps whatever it says.
- **The autoconfig lookup sends the domain only.** Adding an account at a
  domain outside the preset table asked `autoconfig.<domain>` and
  `<domain>/.well-known/autoconfig/` with `?emailaddress=<the full address>`,
  as Thunderbird does. The address is not needed - a per-user value in the
  published settings is a `%EMAILADDRESS%` placeholder UltraMail fills in on
  the machine - so it is no longer sent. The Thunderbird database always
  received the domain only.
- The privacy declaration for UltraMail (English and German) lives in
  `Docs/Legal/Privacy/`; `Docs/UltraMail/AccountSetup.md`,
  `SenderBadges.md` and `Concept.md` (open question 4, resolved) describe the
  two data flows.

#### 2026-10-10 *0.10.48*
- **Attachment chips show the paperclip.** The chips under a message showed a
  type emoji (a page for a PDF, a picture for an image), which a font without
  colour emoji - the usual case on Linux and Windows - drew as a box of
  lines. They now show the paperclip the message list marks mail with
  attachments with.
- **One click on an attachment opens its menu.** A click on a chip opens
  *Open* and *Save As…* under it - above it, at the foot of the window -
  and a second click closes the menu again. A double-click still opens the
  attachment straight away, and a right-click opens the same menu at the
  pointer.
- **HTML mail keeps the spacing its sender gave it.** Receipts and invoices
  from Stripe (Anthropic's, among many others) lost every gap they make with
  spacer cells - above the header, inside the cards, between the rows - and
  their amount touched the line above it, so the text looked too large for
  the mail. The sizes were right; the space around them was missing. The
  mail is now laid out as a browser lays it out. Framework change - see
  `Docs/UltraCanvas/changelog.d/html-mail-spacer-cells.md`.

#### 2026-10-09 *0.10.47*
- **Add and delete folders from the folder tree.** A right-click on a row of
  the tree offers *Add folder…* and *Delete folder…*.
  - *Add folder…* asks for the name. On a folder, the new one goes inside
    it. On the account row or its inbox, it goes at the top of the account,
    or below `INBOX` on a server that keeps every folder there
    (Courier-style `INBOX.Drafts`). Any letter can be used: the name goes to
    the server in IMAP's modified UTF-7, so "Bücher" arrives as
    `B&APw-cher`. A name holding the server's separator, `*`, `%` or a
    control character, or one a folder there already has, is refused with
    the reason, and the box opens again with what was typed. The new folder
    is in the tree as soon as the server has made it.
  - *Delete folder…* asks first ("…and all the mail in it from the server?
    This cannot be undone."), then deletes the folder on the server and
    drops it here with its mail and downloaded bodies. It is greyed, with
    the reason as its tooltip, for the inbox, a folder with a role (Sent,
    Drafts, Trash, Junk, Archive) and a folder with folders inside it. If
    the folder was on screen, the inbox is shown instead.
  - `SyncEngine::CreateFolder` / `DeleteFolder`, and `NewFolderName` /
    `CanDeleteFolder` in `UltraMailFolderNames`. They run on IMAP `CREATE` /
    `DELETE` from the IMAP plug-in (framework changelog, "Mailbox plug-ins
    can make and delete folders").
- **Settings > Display > Treeview: the current account, or all.** *Show
  current email account* lists only the account chosen in the account bar,
  and a click on another tile shows that one's folders. *Show all email
  accounts*, the default, lists every account, one below the other, as
  before (`folder_tree_content` in `preferences.ini`).
- **Drag the account tiles into another order.** With several accounts, a
  tile of the account bar dragged sideways moves past the others, as a
  toolbar button does. The tiles are now the items of an `UltraCanvasToolbar`
  with item reordering on. The order is kept (`account_order` in
  `preferences.ini`), and the folder tree lists the accounts in it. An
  account added later comes after the others. A click still selects the
  account, and a drag never starts before the pointer has moved 6 px.
- Tests: `test_foldernames.cpp`, `test_syncengine.cpp`, `test_preferences.cpp`,
  `AccountBarClickTest.cpp` (a tile dragged past the next one), and the new
  `FolderTreeTest.cpp` (the menu's entries, and the tree with the current
  account only), which runs under Xvfb like the account bar's.

#### 2026-10-09 *0.10.46*
- **Settings > Warnings > Trusted & blocked shows every entry.** A list
  with more addresses than one row holds hid the rest: the field wrapped
  them onto a second row but stayed one row tall, so the third blocked
  address could not be seen or removed. The field grows to fit now - a fix
  in the framework's tag field (`UltraCanvasTagInput`), which also shows
  every trusted website and sender on *Privacy > Images*.
- **A settings page taller than the window scrolls.** With the lists
  growing, a long list of trusted websites and senders pushed the notes off
  the foot of *Privacy > Images* with no way to reach them. Every page now
  shows a vertical scrollbar when it needs one, as UltraFiler's long pages
  do; a page that fits looks as before.
- **The page's name fits the settings tree.** "Trusted and blocked senders"
  was cut off to "Trusted and blocked se..."; the tree says *Trusted &
  blocked*, and the page keeps its full title.

#### 2026-10-09 *0.10.45*
- **Yahoo accounts can sign in with an app password again.** The browser
  sign-in only works once Yahoo grants UltraMail's OAuth client Mail access,
  which Yahoo now does per app through a commercial application, not in the
  developer console. Until then Yahoo users had no way in, because the
  password field was hidden for Yahoo. It is back. The wizard asks for an app
  password first (Account security > Generate app password), and the browser
  sign-in stays available by leaving it empty. The server settings page has
  the password field for Yahoo too (`ProviderAcceptsPassword`). Test:
  `test_oauth.cpp`.
- **A password typed on the server settings page replaces a browser
  sign-in.** The account kept using its stored OAuth tokens, which take
  precedence over a password, so switching an account from the browser
  sign-in to an app password had no effect. Saving a new password now removes
  the tokens.
- **Yahoo sign-in checked against Thunderbird's.** Thunderbird signs in to
  Yahoo with the same endpoints, PKCE (S256) and IMAP/SMTP servers as
  UltraMail, but redirects to `https://127.0.0.1` instead of using the
  out-of-band code page. UltraMail now handles that kind of redirect too: a
  Yahoo client registered with an https redirect (`redirect_uri` in
  `oauth_clients.ini`) takes the paste-back sign-in rather than the loopback
  listener, which only speaks plain HTTP. The code dialog accepts either the
  code or the whole address the browser landed on, and takes the `code`
  parameter from it (`ExtractOAuthCode`, `OAuthUsesPastedCode`).
- **More Yahoo addresses are recognised.** `rocketmail.com`, `myyahoo.com`
  and Yahoo's country domains (`yahoo.co.uk`, `yahoo.fr`, `yahoo.it`,
  `yahoo.es`, `yahoo.ca`, `yahoo.com.au`, `yahoo.co.in`, `yahoo.com.br`,
  `yahoo.com.mx`) now get the Yahoo servers and the browser sign-in. Before,
  only `yahoo.com`, `yahoo.de` and `ymail.com` did. Tests: `test_oauth.cpp`,
  `test_discovery.cpp`.

#### 2026-10-09 *0.10.44*
- **The Date column is as wide as its dates.** It was a fixed 88 px, about
  twice what "Oct 07" needs. It is now the widest date in the list - in
  bold, as unread mail shows it, so reading a message never moves the
  column - plus the 6 px gap before the text, so the subject gets the rest.
  It is never narrower than its header needs for the caption and the sort
  triangle, measured as the caption reads, so a longer caption in another
  language fits too; the month names are measured as well, as `strftime`
  writes them in the system's language. A folder with mail from earlier
  years widens it for "Jan 14, 2025", and narrows it again once that mail
  is gone. A column border dragged by hand keeps its width, as before.
  (`UltraCanvasListView::MeasureHeaderWidth` / `MeasureColumnTextWidth`, new
  in the framework.)
- **HTML mail: pictures keep their shape** - LinkedIn's header icons were
  drawn twice as wide, its logo squeezed, and the picture in its footer hung
  out over the text below. Fixed in the framework's HTML reader and table
  layout (framework changelog, "A picture in an HTML mail is no longer
  stretched out of shape").

#### 2026-10-09 *0.10.43*
- **Trust or block a sender from their menu.** A right-click on a sender - a
  row of the message list, or the name or badge above the message - now
  offers *Always trust this sender*, *Block this sender* and *Block
  everything from example.com* beside the address book and spam items, and
  the same menu undoes each (*Stop trusting*, *Unblock*). The whole-domain
  block is not offered for a mailbox provider such as gmail.com, which would
  block everyone who writes from it.
  - **Blocked:** the sender's mail is marked as spam (`blocked-sender`, 30
    points - the orange frame), and the strip above the message says *"You
    blocked this sender"* and how to undo it. Nothing is moved or deleted;
    *Mark as spam* still moves a message to the junk folder. A blocked
    domain blocks its subdomains too.
  - **Trusted:** the guessed warnings stop for that address - romance and
    advance-fee letters, the crypto caution, spam markers, a brand's name in
    a domain - and its pictures load like a contact's. What catches a lie
    still counts: a link that hides where it goes, a forged sender address
    (`auth-failure`), a program dressed as a document, a request for a
    wallet's recovery phrase.
  - An address is on one list or the other: trusting a blocked address
    unblocks it. A trusted address under a blocked domain stays trusted.
  - The sender's mail in the list on screen is checked again at once, off
    the UI thread, with the open message; the stored verdicts elsewhere are
    marked stale (`LocalStore::MarkSenderVerdictsStale`) and follow with the
    mail check.
  - *Settings > Warnings > Trusted and blocked senders* lists both, to edit
    by hand (a domain typed as `example.com` is kept as `@example.com`);
    `preferences.ini` keeps them as `trusted_senders` and `blocked_senders`.
  - Tests: matching addresses and domains, the entries a list accepts, a
    blocked sender's verdict, a trusted sender keeping only the findings
    that catch a lie, and only that sender's stored verdicts going stale.

#### 2026-10-09 *0.10.42*
- **Romance scams are flagged.** A love letter from a stranger - "Where are
  you my dear?", a nurse from Russia who found your profile on a dating site,
  "it is destiny", two photos attached, "I shall await your earliest
  response" - passed the scan as clean: it has no links that lie and asks for
  no password. Its pattern does it now (`romance-scam`). The scan counts
  kinds of signs, each once: pet names, talk of love or attraction, an offer
  of sex or a meeting, a self-introduction (name, age, divorced, "Im lawyer",
  "I live in Russia"), how they came to write (your profile, a dating site,
  destiny, "are you real?"), a site to sign up on or be "verified" at ("they
  never charge you, they just check you have no criminal history"), guilt or
  pressure ("don't upset Shui98 or make her bored"), a pretended
  acquaintance, assurances of being real ("I am for real", a "scan
  passport"), photos, a push to write back, a request for money (Western
  Union, the rent, a laptop for the webcam, crypto) and a hardship story. A
  **photo** - attached, or in the body - counts as a sign of its own, since
  these letters nearly always carry one, and so does a **free mailbox**.
  - It needs something romantic *and* something only a stranger writes, so a
    partner's "my dear, here are the holiday photos, write back" stays
    clean; never for a proven brand's mail, a newsletter from a domain of its
    own, a job application or a mail over 60 000 characters. Three signs make
    the message suspicious, five a scam.
  - The reading pane says *"Warning: This is likely a romance scam² email!"*
    with a footnote on what romance scams are after, and that a reverse image
    search often finds the photo under another name.
  - Tests: ten letters one reader received between 2011 and 2019, as sent,
    plus the mail that must stay quiet.
- **Cryptocurrency.** Any mail about crypto (bitcoin, BTC, USDT, a wallet, a
  seed phrase …) gets an orange *"Caution: this message is about
  cryptocurrency"* strip above the body - a crypto payment cannot be called
  back, no genuine service asks for a recovery phrase, no genuine investment
  guarantees a profit - whoever sent it (`crypto-content`, 10 points, none
  from a proven exchange). Three patterns are scams outright: asking for a
  wallet's recovery phrase or private key (`crypto-wallet-secret`, 50 - not a
  sentence warning never to give it), a wallet address to pay into
  (`crypto-payment-demand`, 40: the "I recorded you through your camera"
  blackmail, fake invoices) and promised profit (`crypto-investment-lure`,
  35: "guaranteed returns", "30% daily", a "trading platform"). Apple's
  AirDrop is not a crypto airdrop, and a token inside a link is not a wallet
  address.
- **More advance-fee letters are caught.** The "abandoned baggage" letter
  from an airport's "baggage dispute" office - $7.5 million, "your own share",
  "50% by 50%", "God fearing" - matched none of the rule's ingredients and
  passed as clean; money nobody claimed, the share-and-blessing phrases and
  the FBI's "ATM card for scam victims" are ingredients now.
- **"Write to me at this other address."** A new sign, 15 points
  (`reply-elsewhere`): the text asks for answers at a free mailbox other than
  the one it came from ("Please find my contact email address for us to
  proceed: (l.byrne96@yahoo.com)") - how advance-fee and romance letters move
  to an address their provider has not closed yet.
- **A sender address dressed up as a brand's is flagged.** Yana's letter
  came from `uncollatednessi.faceebookinbox.biz` - Facebook with a doubled
  "e" - and nothing looked at the sender's domain itself, only at its display
  name and subject. Now it does (`sender-domain-lookalike`, 45-50 points, a
  scam on its own), in three ways and only on a domain that is none of the
  brand's own: the brand's name padded with the words phishing pads it with
  ("paypal-secure-login.com", "appleidverify.com": secure, login, verify,
  account, support, inbox …); the name misspelt with look-alike characters
  ("amaz0n", "paypa1", "rnicrosoft"), a doubled letter ("paypall",
  "faceebook") or, for names of eight letters or more, one letter added,
  dropped, changed or swapped ("facebok"); and a brand's own domain in front
  of a foreign one ("paypal.com.account-check.ru"). A name beside an ordinary
  word is no claim - "applewood-estates.com", "amazonas-reisen.de",
  "paypal-community.com" - and neither is a server called Hermes
  ("hermes.uni-example.de") or the bare name under another suffix
  ("paypal.xyz"), which the brand table leaves unclaimed on purpose. The
  reading pane tells it as phishing (`BrandImitatedByDomain`).
- **Brand names in the letters of another script.** "pаypal.com" with a
  Cyrillic "а" reads exactly like PayPal's domain and travels as
  `xn--pypal-4ve.com`; only links in such a domain were noticed (as a
  punycode host), never a sender. Punycode labels are decoded now
  (`DomainToUnicode`, RFC 3492) and every letter of another script that
  looks like a Latin one - Cyrillic, Greek, accented and full-width letters
  - is read as that Latin letter; a domain whose reading is a brand's own,
  or its name bare or padded with any word, is flagged as written to deceive
  (the reason says "reads \"pаypal.com\" - PayPal's name written with
  Cyrillic letters that look like Latin ones"). Real words in other scripts
  stay clean ("münchen.de", "москва.рф", "東京.jp"), and so does a mailbox
  provider's name ("gmаil.com" names no brand).
- **The links are checked the same way.** A button that goes to
  "faceebook-login.com", "paypa1.com", "paypal-secure-login.com" or the
  Cyrillic "pаypal.com" is flagged with its label and its host
  (`link-domain-lookalike`, 40-50 points, a scam on its own; once per host,
  the sender's own domain being the sender rule's). The older checks of link
  hosts stay. On a newsletter of 200 links to 60 sites the scan takes about
  2 ms longer.
- **A real name is padded with phishing words only.** The look-alike check
  read "mail", "app", "online", "care", "my" and other ordinary words as
  padding, so a brand's own second domain that the brand table does not
  list, or a business named after its trade - "zoomcare.com" (a clinic),
  "cdn.discordapp.com" - would have been called an imitation; with links
  checked, that would have reached every newsletter. Those words now pad
  only a misspelt or foreign-lettered name ("faceboookmail.com"), which no
  brand does to itself.
- **Letters in the FBI's, Interpol's or the IMF's name.** The FBI letter was
  caught only by its money story. Now a message that presents itself as a
  government agency or an international organisation - the FBI, Interpol, the
  IMF, the United Nations, the World Bank, Europol, the Department of Justice,
  the US Treasury, the Federal Reserve, the Secret Service, the IRS, the BKA,
  the Bundespolizei, Scotland Yard, the Central Bank of Nigeria … - but was
  sent from an address that is not a government one is flagged
  (`government-impersonation`): 45 when the sender's name or domain says so
  ("FBI <director@fbi-atm-center.example>"), 30 when the subject or text
  speaks in its name about your money, a case or an arrest ("we the
  International Monetary Fund … your compensation"). A government address
  (.gov, .mil, .int, gov.uk, gouv.fr, bund.de, admin.ch, europa.eu …) or an
  agency's own domain (imf.org, un.org, bka.de) never is, nor is a news item
  that mentions the FBI or a newsletter from a domain of its own; "Souza &
  Cia" is a company, not the CIA.
- **Settings > Warnings > Spam/scam warnings.** One switch per kind of
  warning: phishing, romance scams, advance-fee letters, letters in an
  agency's name, cryptocurrency scams, the caution on any mail about
  cryptocurrency, dangerous attachments, and spam as the mail server marked
  it - all on. A kind switched off is not looked for: its findings are
  dropped and add nothing to the score, so its messages are labelled as if
  the check did not exist. Mail already checked is checked again with the
  new choice - the open message at once, the rest in the background with
  each mail check, starting with one right away (`ThreatScanOptions`,
  `LocalStore::MarkVerdictsStale`; `warn_*` in `preferences.ini`). "Warn about
  all" restores the defaults.
- **A sender menu in the reading pane.** A right-click on the sender's
  name or badge above the message offered only Copy and Select All; the
  contact and spam items were in the message list's menu alone. It opens the
  sender's menu now, with the address as its title: Copy address, Show only
  mail from this sender (Show all messages while that filter is on), Add to
  contact group, Add to contacts - or Edit contact for an address already in
  the address book - and Mark as spam (Not spam in the junk folder), with
  Copy and Select All below when the click was on the name. The list's menu
  and this one share the address-book items (`MailView::SenderMenuItems`,
  `MessagePreview::senderMenuItems`). Test: `MessagePreviewLayoutTest`.
- **The Russian, Ukrainian and Belarusian mailbox providers** (i.ua,
  ukr.net, bk.ru, list.ru, inbox.ru, rambler.ru, yandex, tut.by …) and
  foxmail.com are free mailboxes, as gmail.com is.
- The verdict keeps the codes of its findings (`MessageSecurity::findings`,
  schema 11), which is how the reading pane knows which scam it is; stored
  verdicts are scanned again by the new rules (`kThreatRulesRevision`). A
  scam's badge tooltip says "scam or phishing markers" rather than phishing
  alone. Tests: `test_threatscan.cpp`, `test_localstore.cpp`,
  `test_preferences.cpp`.

#### 2026-10-08 *0.10.41*
- **The scam check's pictures come from the parsed page.** The check that
  catches a mail dressed in a well-known brand's pictures while its links go
  elsewhere found those pictures by searching the HTML for `src=`,
  `background=` and `url(`: a web font, a style rule that matches nothing,
  and an address written in a comment, a script or the text all counted as
  pictures the mail shows. They now come from the page as the framework's
  HTML reader parses it - `<img>`, `<input type="image">`, `background`
  attributes, and the background images its CSS gives each element, through
  the same cascade the message is shown with.

#### 2026-10-08 *0.10.40*
- **A fake link dressed up in formatting no longer slips past the scam
  check.** The check compares the address a link's text shows with where
  the link really goes; its own tag stripper read `www.pay<b>pal</b>.com` as
  "www.pay pal .com", which names no site, so such a link passed. Link texts,
  link targets and the body the check searches now go through the
  framework's HTML reader (`HTML::ExtractPlainText`, `HTML::DecodeEntities`):
  a word split by formatting stays whole, every entity is decoded (not only
  five), and the text of a `<style>` or `<script>` is no longer searched as
  if it were the message. The link list shows link texts as the reader sees
  them ("Click here", not "Click  here").
- **The links of a formatted mail come from the parsed page.** The scam
  check and the link list found links by searching the HTML for `<a `; a
  link written inside an HTML comment or a script counted as one, and a
  mail's "button" (a table inside a link) gave its words run together. The
  links are now the page's `<a href>`, `<area href>` and `<form action>`
  elements as the HTML reader parses them, each with the text it shows.
  Mail checked before this version is checked again, by the next sync and
  when it is opened, so a fake link the old check let through is caught in
  mail already received.

#### 2026-10-08 *0.10.39*
- **Formatted mail as plain text keeps its paragraphs.** With Settings >
  Reading set to plain text, and in the quote of a formatted mail in a reply
  or forward, the text was the HTML with its tags taken out: paragraphs ran
  into one another or kept the HTML source's line breaks, only four entities
  were decoded (`&eacute;`, `&#8211;` and the rest showed as written), and a
  newsletter's hidden preview line appeared at the top. The text now comes
  from the framework's HTML reader (`HTML::ExtractPlainText`, its new Lines
  layout): a paragraph to a line with a blank line between, `<br>` as a line
  break, table cells a tab apart, list items as `- `, every entity decoded,
  and hidden text left out.

#### 2026-10-08 *0.10.38*
- **The mail's text can be selected and copied.** In formatted (HTML) mail a
  drag selects across the whole message, from paragraph to paragraph as in a
  browser, a double-click takes a word and a triple-click a paragraph;
  Ctrl+C copies and Ctrl+A selects the whole message once it has been
  clicked. The subject, the sender, the recipients and the date can be
  selected too. A right-click on the text offers Copy and Select All, over
  formatted and plain-text mail alike. Only one part is highlighted at a
  time, as on a web page. A link still opens on a click; a drag that starts
  on a link selects instead. (The framework's selectable labels, see the
  framework changelog.)
- **A copy button on sign-in codes.** A one-time code - the code a sign-in,
  a payment or an address check sends to be typed in elsewhere - gets a copy
  button: inside the code's own box when the mail puts it in one
  (Papierkram's "Dein Anmelde-Code"), otherwise in a bar above the message
  with the code and a Copy button (plain-text mail, a code inside a
  sentence). A click copies the code - without the spaces of "649 082" - and
  the button shows a check mark for a moment.
  - Found in any language: the code by its shape (4 to 10 digits, or
    capitals and digits, alone or in groups) and the word for "code" beside
    it or in the subject - Code, código, codice, kod, kód, koodi, код,
    κωδικός, 验证码, 認証コード, 인증번호, รหัส, رمز, קוד, कोड, OTP, PIN, TAN and
    more (`UltraMailOneTimeCode.h`).
  - Numbers that only look like codes get no button: years, prices, times,
    IP addresses, phone numbers, "#order" numbers, parts of links and
    addresses, and what follows "postal code", "error code" and the like.

#### 2026-10-08 *0.10.37*
- **A click anywhere on an account tile switches to that account.** Clicking
  the other account's tile mostly did nothing: the window gave a click to
  the innermost element under the pointer and to no other, and the tile's
  name, address, avatar and counters are elements of their own that ignore a
  click. The rows holding them stretch across the tile, so only its padding
  and the strip between the two rows switched the account - on a tile in a
  real window, 1 of 14 spots (the centre of each part of the tile) answered.
  A click that missed looked like a switch that never came, or a slow one
  when a later click happened to land on the padding; 0.10.21, 0.10.30 and
  0.10.32 made the switch itself faster, which cannot help a click that never
  reaches the tile. All 14 spots switch now, twice over: the framework hands
  a press nobody under the pointer took on to the elements around it (see
  the framework changelog, "A mouse press the element under the pointer does
  not take climbs to its parents"), and the tile is one target for the
  pointer. The counters' captions moved from each counter's tooltip into the
  tile's: the address, then *New today*, *Unread (before today)* and *Waiting
  for reply* with their numbers (`ClickSurface::PassPointerThroughContent`).
  Tests:
  `Tests/UltraMail/AccountBarClickTest.cpp` (`UltraMailAccountBarTest`, a
  window under Xvfb; it skips without a display).

- **A click on a group's or list's name in the address book selects it.**
  The sidebar of the contacts window had the same dead spots as the account
  tiles: the name stretches across the row and ignored the click, so only
  the row's edges and its count answered. Fixed by the same framework change
  (a press nobody under the pointer took goes on to the row), with no change
  in UltraMail's code.

#### 2026-10-08 *0.10.36*
- **The message fills the pane.** Two things kept a message's body from
  using the space it is given:
  - **No empty band under the mail.** The attachment strip under the body
    kept its 42 px, and the pane's gap above it, for every message - with
    no attachment in it as well. It is hidden now while a message has no
    attachments, and the body reaches the bottom of the pane.
  - **No sideways scrolling by the scrollbar's width.** A newsletter whose
    body asks to be at least as wide as the window (`min-width: 100%`, as
    Reddit's digest does) was measured against the whole pane, including
    the 12 px under the vertical scrollbar, so it scrolled sideways by
    exactly that much and its centred layout sat off-centre. The body now
    sits in a page as wide as the visible pane, the way a browser's window
    works, so every width the message's CSS gives in percent is taken from
    what the reader can see. Mails that do not ask for that (most) looked
    right before and still do; content that really is wider than the pane
    (a fixed-width table, a large picture) still gets its horizontal bar.

#### 2026-10-07 *0.10.35*
- **The window first, with the mail in it.** UltraMail opens its window as
  soon as it can show the stored mail - the accounts, the folder tree, the
  list and the selected message - and does the rest of its start after it
  is on screen. Before, the mail plug-ins were loaded, the password vault
  unlocked (a deliberately slow key derivation), the cloud accounts opened
  and the attachment cache pruned before the window existed, and the
  selected message was laid out only after the window's first paint.
  - Before the window: the mail database, the settings, the address book
    (the sender badges), the outbox (its button), the list and the selected
    message - the message is in the window's first frame now, not a moment
    after it.
  - After it (`FinishStartup`): the attachment cache is pruned on a thread
    of its own; the cloud accounts, the IMAP / SMTP plug-ins, the vault, the
    sync timer, the outbox retries and the first mail check follow. A click
    that needs any of them before then (Update, a new message, Send, Delete,
    Add account) finishes the start first instead of reporting a missing
    plug-in, and a body the first message lacks is fetched once the vault
    is open.
  - **Never a black window on Windows:** the window's first frame is drawn
    before the window appears, and a window's surface starts in its
    background colour instead of black (framework changelog, "Windows: a
    window is never shown black").
  - **Nor does a cold font cache hold it:** Windows' system fonts are scanned
    in the background. When the scan takes longer than 0.4 s - every font file
    read, the first start on a computer or after Windows changed its fonts -
    the window opens with UltraMail's own fonts and Windows' symbol fonts, and
    switches to the full set when the scan ends (framework changelog,
    "Windows: the system fonts are scanned in the background"). The trace says
    which: "system fonts: scanned in the background in N ms, in use from the
    start", or "still being scanned" and later "System fonts ready after N s
    of scanning".
- **No console window on Windows.** Release builds are GUI programs now,
  like the other apps: starting UltraMail no longer opens a black console
  window beside it. The timing trace below goes to `trace.log` in the data
  folder, and into the console of a command prompt UltraMail is started from;
  Debug builds keep their console window.
- **A timing trace of the start and of every account switch.** Switching
  accounts still takes ten seconds and more on Windows, and the window stays
  black for ten to fifteen seconds after the start, while the switch measured
  on Linux for 0.10.30 took 10-55 ms - so where the time goes has to be
  measured on the machine where it is lost. UltraMail now writes each step it
  takes, with its time, to `trace.log` in the data folder, emptied at each
  start, and to the console it was started from. Every line carries the
  time of day, the seconds since the process started and the thread.
  `ULTRAMAIL_TRACE=0` turns it off.
  - **The start:** how long the process ran before `main()` (loading the
    program and its libraries); the framework's initialisation with each of
    its steps - fontconfig, the image subsystem, the windowing backend, the
    bundled and system fonts, the clipboard - (framework changelog, "Startup
    and frame timings"); opening the mail database, the preferences, the
    attachment cache, the vault and its device key, the address book, the
    outbox, the cloud accounts and the mail plug-ins; building the window and
    filling it; and the first frames with their layout, painting and
    compositing times, "on screen N s after the process started".
  - **An account switch:** each step of the click (status line, connection
    pill, the tile, the folder tree and each folder query, every query of the
    message list, the rows, the list, the reading pane's message - its body,
    its scan, its HTML), the next frames timed from the click, and the inbox
    update from the server - on its worker (sign-in, the fetch, what it
    brought) and back on the UI thread with its refresh.
  - **The mail checks:** one block per check on its worker; the work it
    causes on the UI thread (the address book, the refresh, the counts) only
    when it took 50 ms or more, and then with its steps.
  - **A watchdog** asks the UI thread to answer four times a second; when it
    does not, a line says for how long so far and in which step the UI thread
    is - or that it is in none of them, which is the framework's own work (an
    event, a timer, layout or painting). Every frame of 100 ms or more is
    reported as a slow frame.
  - `UltraMailTrace` (engine); README, "Timing trace". Tests:
    `test_trace.cpp`.

#### 2026-10-07 *0.10.34*
- **New mail shows a notification on the screen.** When a sync brings new
  mail into an inbox, UltraMail posts one notification through UltraMessage,
  the desktop's message channel, and the desktop's own notification service
  draws it - GNOME Shell, Plasma, dunst and the rest on Linux, a toast in the
  Action Center on Windows, Notification Center on macOS - with its look, its
  sound and do-not-disturb. One
  message names its sender and subject ("New mail from Ada Lovelace" / "The
  engine notes"); several are counted, with the newest three listed ("3 new
  messages": "Grace: Moth" ...). With more than one account it says which.
  A click on it brings UltraMail to the front with the message open - or the
  account's inbox, for several. Until now new mail only reached the desktop's
  message feed, where nothing showed it on screen.
  - Only news counts: unread mail the sync stored above the highest UID the
    inbox held before it. An account's first download, mail already read on
    another computer, a gap repaired in an old part of the mailbox and an inbox
    fetched again from scratch raise no notification, and overlapping syncs
    of one account (a timer sync while the inbox is opened) announce once.
  - The notification is not added to the desktop's message centre: each
    message is listed there already.
  - Settings > Display > Notifications switches it off.
  - Needs the framework's UltraMessage presenters (the changes pending in
    `Docs/UltraCanvas/changelog.d/ultramessage-presenters.md` and
    `ultramessage-macos-presenter.md`). On macOS the notification carries
    UltraMail's name and icon when UltraMail hosts the message channel and
    runs from its bundle; macOS asks once to allow it.

#### 2026-10-06 *0.10.33*
- **The account wizard explains how to set up iCloud mail.** Apple takes only
  an app-specific password in other mail programs, made on account.apple.com -
  the Apple Account password fails with "authentication failed", and the
  wizard's one-line hint said only that an app password was needed. Under the
  sign-in fields, *How to set up an iCloud mail account* now has a **Show
  info** button that opens the steps in an info area (the dialog grows to hold
  it, *Hide info* closes it): two-factor authentication and iCloud Mail turned
  on; account.apple.com, *Sign-In and Security*, *App-Specific Passwords*,
  *Generate*; what goes in the address and password fields; the servers and
  the username (the @icloud.com address) for an own domain on iCloud+; and what
  to check when the sign-in still fails. It is offered for iCloud addresses
  and for addresses at a domain no preset knows (an own iCloud+ domain looks
  like that), not for Gmail, Outlook or the other known providers. For an
  iCloud address the hint and the password field say "app-specific password".
  The servers in the guide are taken from the iCloud preset
  (`ICloudSetupGuide`, `OffersICloudSetupGuide`). Tests: `test_discovery.cpp`.

#### 2026-10-05 *0.10.32*
- **The window no longer freezes after a sync that brought much mail.**
  At the end of every sync the senders of the new mail go into the address
  book, and that ran on the window's own thread one sender at a time: a
  search of the whole address book, then - for a new address - a save in a
  transaction of its own, each flushed to disk. With a handful of new
  messages nobody noticed. After a sync that brought many - a newly added
  account, an inbox downloaded again - it held the window: on Windows,
  where every flush also meets the virus scanner, clicks went unanswered
  for twenty seconds and more (160 messages), and for minutes on a mailbox
  of a few thousand. A click on the other account's tile looked as if
  switching accounts were slow. The senders of a sync are now collected
  together: one read of the stored addresses, one transaction for every new
  contact, each address once however many messages it sent
  (`ContactCollector::CollectSenders`, `ContactStore::SaveAll`). Measured
  on Linux against the old way: 160 senders 146 ms -> 1.2 ms, 2228 senders
  2.2 s -> 10 ms; disk flushes for 160 senders 303 -> 8.
- **The address book is in WAL mode**, as the mail index has been since
  0.10.21: a saved contact no longer creates, flushes and deletes a journal
  file (`contacts.db`, synchronous=NORMAL). Tests: `test_contacts.cpp`.
- **How often new mail is checked is a setting**: *Settings > Mail > New
  mail* offers every 20, 30, 40 or 50 seconds, every 1, 2, 3, 4 or 5 minutes
  and every 10 minutes (the default stays 5 minutes). It applies as soon as it
  is chosen - the sync timer now ticks every five seconds and the scheduler
  starts the accounts that are due - and the connection's tooltip says the
  interval. An account whose last check is still running when the next falls
  due is not checked a second time beside it, which a short interval and a
  slow server or a first download would otherwise do. Stored as
  `check_mail_every_sec` in `preferences.ini`; a number edited in by hand is
  read as the nearest choice. Tests: `test_preferences.cpp`,
  `test_scheduler.cpp`.
- **A new account's mail arrives forty times faster**: the IMAP plug-in
  now fetches headers and bodies in batches instead of one message at a time
  (about a second a message on Windows before): two hundred headers to a
  request, and bodies in blocks of up to 4 MB. See the framework changelog,
  "IMAP: headers and bodies are fetched in batches".
- **Sender icons are fetched in the background, for the rows on screen.**
  The sync fetched a known service's icon as each new message's header
  arrived, and waited for the download (up to ten seconds when a site did
  not answer) before taking the next message. Now the message list asks for
  an icon when it paints a row whose sender has none yet - so only the
  senders actually shown are fetched - and the icon cache's own threads (up to
  three) download it; the row, and the reading pane, show it as it arrives.
  Neither the sync nor the window waits for a download
  (`SenderIconCache::Request`, `SetReadyHandler`).
- **Other senders show their website's icon.** A sender that is not on
  UltraMail's list of known services now gets the icon of the website it
  writes from: the home page of its domain (`mail.shop.example` ->
  `shop.example`) is read for its `<link rel="icon">`, the size that suits
  the badge first, with `/favicon.ico` as the fallback; the icon is kept in
  `cache/sender-icons/sites`, and a site without one is asked again after a
  week. Only for mail that passed the scam check - never for spam, a scam,
  the junk folder or a mailbox provider such as gmail.com - because reading
  the site tells its server that someone looked. A second switch in
  *Settings > Privacy > Sender icons*, "Show other senders' website icons"
  (on; `fetch_site_icons`). Tests: `test_senderidentity.cpp`.
- **A spam or scam badge no longer wears the brand's logo.** An icon is
  drawn without the badge's frame, so a phishing mail from a forged
  `paypal.com` address showed PayPal's logo and not the red frame. A
  dangerous message's badge now always shows its frame.
- **Genuine mail is no longer marked as a scam for its tracking links.** A
  newsletter whose link reads "www.shop.example/sale" but goes through its
  mail service's click tracker looked like a link lying about where it goes -
  the strongest scam rule - and a bank asking to update payment details, a
  help-desk Reply-To or links to many sites added to it. UltraMail now reads
  the checks the receiving server made of the sending domain (the
  `Authentication-Results` header: DKIM, SPF, DMARC). A sender is **verified**
  when DMARC passed for its From domain or a DKIM signature of that domain
  verified; for it those rules no longer count, and for a verified known
  service (PayPal from `paypal.com`, proven) neither does asking to update
  account details. Every rule that catches a lie stays: a look-alike domain
  that signs its own mail is still a scam. Only the topmost header is read -
  the user's own server's; one further down may be the sender's own forgery
  (the scan read the bottom one before). A failure counts when DMARC fails,
  or nothing passed: forwarded mail fails SPF, and a mail service's second
  signature may fail while the sender's passes - both were "possibly forged"
  before. Stored verdicts of older rules are scanned again by the sync, 300
  per folder and check, so the list's badges follow without each message
  being opened (`SyncEngine::RescanStaleVerdicts`, schema 10). Tests:
  `test_threatscan.cpp`, `test_localstore.cpp`.
- **[DMARC] [DKIM] [SPF] beside the sender.** The reading pane shows the
  sender checks as small bordered labels - green passed, red failed, grey
  no verdict - each with a tooltip saying what was checked, for which domain,
  what that proves and which server checked it; **[Not checked]** when the
  server recorded none (not a warning). A message signed with S/MIME or
  OpenPGP shows **[S/MIME]** / **[OpenPGP]** in grey: detected, not yet
  verified. The badge's and the sender's tooltips name a verified sender:
  "✓ Verified sender: paypal.com (DKIM signature and DMARC)".
- **Buttons in HTML mail show their text again.** In a newsletter whose
  template colours every link red with `!important` and whose buttons set
  their own white text the same way (Lexware, via Intercom), the buttons'
  text was painted red on the red button - "Zum Artikel", "Anmelden" looked
  like empty red boxes - and the white footer links came out red. The
  button's own colour now wins, as in a browser. See the framework
  changelog, "HTML reader: an inline `!important` beats a style sheet's".
- **Tooltips no longer cover what they explain.** A tooltip - a message
  row's, the sender badge's, a link's address - opened below and to the right
  of the pointer, over the line being read. It now opens above and to the
  right, with a gap, so the line under the pointer stays readable (below the
  pointer only at the top of the window). See the framework changelog,
  "Tooltips sit above and to the right of the pointer".
- **A mail check no longer signs in four times.** The status, the new
  messages, the read flags and the bodies each signed in to the server on a
  connection of their own; now the plug-in keeps a signed-in connection and
  every check, and every flag change, move or delete between them, runs on
  it. At a check every twenty seconds that is no sign-in at all after the
  first, instead of twelve a minute per account - which some providers limit.
  See the framework changelog, "IMAP: one sign-in serves many checks".

#### 2026-10-05 *0.10.31*
- **The mailbox opens in a Windows profile named in any script.** The data
  folder (`%APPDATA%\UltraMail`: the mail database, the credential vault,
  the preferences) was found through the narrow `getenv("APPDATA")`, which
  answers in the ANSI code page; for a user name outside it the folder came
  back with `?` in it and the store did not open. It is read with the
  framework's `GetEnvUtf8` now, as UTF-8 (framework changelog:
  `env-narrow`).

#### 2026-10-04 *0.10.30*
- **Switching accounts is immediate.** A click on an account's tile shows its
  mail as stored at once - the list first, the message beside it a moment
  later, once the list is on screen - and then fetches its inbox from the
  server in the background; new mail joins the list in place when it comes.
  On a mailbox of 5000 messages the window used to stand still for 0.4 to 1
  second per switch (measured: 420-960 ms); it now takes 10-55 ms. What made
  it slow:
  - **The waiting-for-reply count.** Its "only people you have written to"
    rule compared every waiting message with every message in the Sent
    folder, in the database, on every count - half a second each time the
    account bar or the list was redrawn. The addresses written to are now
    read once and only again when the Sent mail changes: 470 ms became 15 ms.
    The rule also missed most of them: it matched only recipients written as
    a bare address, never "Maya Bennett <maya@example.com>", the way the
    composer and most mail programs address mail. Those count now.
  - A switch no longer re-counts every account and re-reads the address
    book: nothing either depends on changed by looking at another account.
  - The list fills in one step instead of row by row, and the message in the
    reading pane is laid out once instead of twice (also on every click on a
    message, and on every sync that brought mail above it - which also sent
    the reading pane back to the top of the message).
  - After a sync only the senders of the new mail are added to the address
    book, not every sender of the inbox again.
- **The message list sorts by its column headers.** A click on *From*, on the
  sender-badge column, on *Subject* or on *Date* orders the list by it; a
  second click turns the order round, and a small triangle in the header
  shows which column and which way. Dates start newest first, the rest from A
  (contacts first for the badge column). Subjects sort without their "Re:",
  "Fwd:", "AW:" or "WG:", so a reply stays with what it answers, and accented
  letters sort with their base letter ("Ärztekammer" among the A's). The
  message being read stays selected, new mail arriving during a sync goes in
  at its place in the order, and the choice is remembered (`list_sort` in
  `preferences.ini`).
- **New mail that never showed up.** Several ways a message could be left out
  of the list for good, all repaired by the next sync:
  - Every sync now compares the inbox with the server's own list of messages,
    not only "anything above the highest message number held". A message an
    interrupted sync skipped, or one stored blank because its header could
    not be read (earlier versions did that), is fetched; mail deleted, moved
    or read on another computer is followed in the background sync too (it
    used to be only when a folder was opened by hand).
  - A cache whose message numbers the server has not handed out yet is
    dropped and fetched again - the server renumbered the mailbox, or the
    account's server changed. Before, every new message numbered below the
    old highest number was skipped, without an error.
  - **Windows only:** a server's mailbox number (UIDVALIDITY) above 2147483647
    was read as 2147483647 on Windows, so a renumbered mailbox looked
    unchanged there - and only there (framework changelog, "IMAP: numbers above
    2147483647 are read right on Windows").
  - Changing an account's incoming server or user name in *Account Settings*
    drops the mail downloaded from the old one and fetches the new mailbox.
  - **"(message body not downloaded yet)" no longer stays.** A message whose
    body download failed was never downloaded again. Opening it now downloads
    it at once (the reading pane says so meanwhile), and each sync fetches the
    bodies still missing among the newest 100 messages.
  - The newest message was downloaded again on every sync (the server always
    answers "messages from number N on" with its newest one).
- **The connection pill says how many messages the server's inbox holds**
  ("Inbox on the server: 59 messages" in its tooltip). When another computer
  shows mail this one does not, this tells whether the mail is on the server
  this account reads at all: if the numbers differ, compare the *Incoming
  server* in *Account Settings* on both computers.
- The list opens with its newest message in view; it used to open scrolled two
  rows down, the selected message hidden above the top (framework changelog,
  "ListView: EnsureRowVisible before the first layout").
- **Folders as the server names them.** On servers that put every folder
  under the inbox with a dot - Courier-style, "INBOX.Drafts" - the folder tree
  showed "INBOX.Drafts", "INBOX.Trash" and "INBOX.INBOX^Sent" as names. The
  separator the server lists is now kept with each folder (schema 9) and the
  names are read by it: Inbox › Sent, Drafts, Trash, Investor, Invoice, as on
  any other server. The same names appear in the list's title, the status line
  and *Move to folder* ("Projects / 2026" for a folder two levels down).
  - **The Sent folder is found** on such servers: "INBOX^Sent" - how a folder
    came across from a server with another separator - is the Sent folder,
    and so are the German names servers use ("Gesendete Objekte",
    "Papierkorb", "Entwürfe" …). That also makes "Waiting for reply" work
    there: its "people you have written to" rule reads the Sent folder
    (framework changelog, "IMAP: folder roles by the server's own separator").
- **Folders deleted or renamed on the server leave the tree.** The folder list
  only ever added folders; one deleted on the server, or renamed there, stayed
  in the tree with its old mail for good. Every sync now drops a folder the
  server no longer lists, with its messages and downloaded bodies (never on an
  empty list, never the inbox). A folder that is open when it goes takes the
  view back to the inbox, and pressing *Update* on it says "The folder … is no
  longer on the server" instead of a "Select failed" alert.
- **A renumbered mailbox was never noticed in the regular sync.** Reading the
  folder list wrote 0 over each folder's stored UIDVALIDITY, so the inbox sync
  that followed found nothing to compare and kept a stale cache. The folder
  list now leaves the numbering alone.
- **The highlight stays on the message being read while new mail streams
  in.** Rows inserted above it moved the message down but not the highlight,
  which sat on whatever message took its place until the sync finished
  (framework changelog, "ListView: the selection follows the rows").
- **The arrow keys go on from the selected message** after the list was
  rebuilt or re-sorted - a folder or account switch, a sync, a click on a
  column header. They started again from the top (framework changelog,
  "ListView: the arrow keys go on from a row selected in code").

#### 2026-10-04 *0.10.29*
- **The message text fits its pane.** An HTML message tall enough to scroll
  was laid out for the pane's full width, and the vertical scrollbar then took
  its strip on top: the end of every line ran under the bar and the few
  hidden pixels raised a horizontal scrollbar across the bottom as well. The
  body is now laid out at the width beside the bar, so lines wrap before it and
  a horizontal bar appears only for content that really cannot wrap (a
  fixed-width table, a large picture).
- **No dotted line or slivers after scrolling.** Scrolling a message left a
  faint dotted yellow line just left of the text and slivers of glyphs below
  it: the edges of the letters, which scrolling never painted over. Fixed in
  the framework (framework changelog, "A scrolled view no longer leaves glyph
  fringes beside and below it").
- **Resizing the window keeps your place in the message.** It sent the
  message back to its top (framework changelog, "Resizing a window keeps the
  scroll position of everything in a split pane").
- **Thin, round scrollbars in the reading pane.** The message text (HTML and
  plain text) scrolls with the same thin, rounded scrollbar as the message
  list instead of the wide square one. Plain-text mail needs the framework's
  new text-area scrollbar style (framework changelog, "TextArea: the
  scrollbar's thickness and rounding are styleable").
#### 2026-10-04 *0.10.28*
- **Mail addresses in a message open a new message.** A `mailto:` link in
  formatted mail, and a `mailto:` or plain address ("support@shop.example")
  written in plain-text mail, opens a new message in UltraMail, from the
  account the message was read in, with the subject and text the link
  carries. Before, a `mailto:` link went to the system's mail program, and
  addresses in plain text did nothing.
  - **Copies too:** the link's `cc` and `bcc` fill the message's Cc and Bcc,
    and a `to` field adds recipients. A message with blind copies opens with
    its **Bcc** row shown, so no recipient is added unseen.
- **Bcc in the compose window.** A **Bcc** toggle at the end of the Cc row
  shows a Bcc row for blind copies the other recipients don't see. Hiding the
  row again empties it, so nothing goes to an address that is out of sight.
- **To, Cc and Bcc complete from the address book.** Typing in a recipient
  field pops up the contacts whose name, organization or address matches what
  is typed after the last comma - matches at the start of a word first. Down
  and Enter, or a click, puts in "Name <address>, " and keeps the recipients
  before it; addresses already in the field are not offered again. The
  people you write to most - counted from the mail in your Sent folders -
  come first, and recent mail counts more than old: a message's weight halves
  every 90 days, so someone you wrote to often years ago does not stay on top.
- **Plain-text mail: addresses are links.** They show the pointing hand, show
  their address in the status line or as a tooltip, and are counted with the
  message's links. They are never judged as web links by the threat scan.

#### 2026-10-04 *0.10.27*
- **The phishing scan knows the brands phishing pretends to be.** The
  known-sender registry grows from about 50 services to about 400, with 600 of
  their own domains: banks and brokers (Chase, Bank of America, Barclays, HSBC,
  Revolut, Deutsche Bank, Commerzbank, ING, N26, UBS, BNP Paribas, Nordea, RBC,
  Commonwealth Bank …), payment services (Venmo, Zelle, Cash App, Wise, Western
  Union, Klarna, Visa, Mastercard …), crypto exchanges and wallets (Coinbase,
  Binance, Kraken, Crypto.com, MetaMask, Ledger, Trezor …), online shops and
  marketplaces (Walmart, AliExpress, Temu, Zalando, Vinted, Kleinanzeigen,
  Lidl, Aldi …), parcel carriers and postal services (USPS, Royal Mail, Evri,
  DPD, GLS, InPost, PostNL …), cloud, hosting and file-sharing services
  (WeTransfer, DocuSign, Cloudflare, Hetzner, IONOS, OVHcloud …), domain
  registrars (GoDaddy, Namecheap, INWX, DENIC …), tax offices and agencies (IRS,
  HMRC, ELSTER, impots.gouv.fr, CRA, ATO …), telecoms, game stores and
  security software (Norton, McAfee, LastPass …). A display name or subject
  claiming one of them from another domain is flagged as impersonation; their
  genuine mail gets their name, icon and the business-contact badge. Eight new
  categories describe them, and the **Payments** filter now also shows mail
  from banks and crypto exchanges.
- **Fewer false impersonation warnings.** Brands whose name is an ordinary
  word ("Chase", "Target", "Visa", "Steam", "Booking", "UPS") are now claimed
  only by specific phrases ("chase bank", "booking.com"), so a hotel's "your
  booking is confirmed" or a subject with "follow-ups" no longer reads as
  impersonation; Amazon is no longer claimed by "prime" alone, nor Microsoft
  by "office" or "outlook". A display name that is just the sender's own
  mailbox address (`jane@outlook.com`) claims no brand.
- **A squatted country domain no longer passes for a big brand.** Amazon,
  eBay, Google, DHL, Etsy and Pinterest were trusted under any domain ending
  - `amazon.xyz` got Amazon's name, icon and badge. They now list their real
  country sites (`amazon.de`, `ebay.co.uk`, `dhl.de`, `google.co.jp`,
  `pinterest.de`, …) one by one, and no entry is trusted that way any more.
- Brand lookups use an index instead of walking the table for every message
  in a folder. See [SenderBadges.md](SenderBadges.md#2-the-known-sender-registry)
  for the rules an entry must follow.

#### 2026-10-04 *0.10.26*
- **Unread mail stays unread.** Syncing marked every new message read on the
  server, so the list had no unread mail to show in bold, the account's unread
  counts stayed at 0, and other mail programs saw the mail as read too. The
  IMAP plug-in now puts a message's unread state back after reading it (see
  the framework changelog, "IMAP plug-in: reading a message no longer marks it
  read on the server"). Mail marked read before this fix stays read on the
  server; *Mark as unread* brings a message back.
- **The account bar's counts follow what you read.** Opening an unread message
  lowered the list's unread count, but the account tile kept the old numbers
  until the next sync. It is now re-counted at once.
- **Settings > Reading > Waiting for reply: which unanswered mail counts.**
  Every personal message in the inbox that had never been answered counted as
  waiting for a reply, however old it was: 1083 on one account. The count, the
  list's reply mark and the *Needs an answer* filter now take only mail from
  the last 14 days (or 7, 30, or any age) and, by default, only from people you
  have written to, that is the recipients of your Sent mail. That rule is left
  out while the Sent folder has not been fetched. A message you mark *Needs an
  answer* yourself always counts. The rules are applied when the mail is
  counted (`LocalStore::SetNeedsAnswerRules`), so changing them needs no
  re-sync. Saved as `needs_answer_max_age_days` / `needs_answer_only_written_to`
  in `preferences.ini`. Tests: `test_localstore.cpp`, `test_preferences.cpp`.

#### 2026-10-04 *0.10.25*
- **A server name that cannot be one is caught before the sign-in is tried.**
  Typing `mail@interkontakt.net` for the outgoing server - the address's @
  where the name has a dot - waited out a ten-second timeout and then blamed
  the server for not answering. Save on the server settings page now checks
  both names first and says what is wrong, with the likely fix: *Outgoing
  (SMTP) server "mail@interkontakt.net": A server name has no @ - did you mean
  mail.interkontakt.net?* It also catches a URL scheme (`imaps://`), a port
  after a colon, a path, spaces, characters no host name holds and empty or
  over-long parts; one-word LAN names, IP addresses and international names
  still pass. The check is `ServerNameProblem` (`UltraMailDiscovery.h`); tests
  in `test_discovery.cpp`.
- The preferences reader includes `UltraCanvasPathUtf8.h` once instead of
  twice.

#### 2026-10-04 *0.10.24*
- **Settings > Display > Links: where a link's address is shown.** Two
  choices:
  - **Show in status bar** (the default): the status line counts the open
    message's links and names the sites they go to, its tooltip lists every
    link, and pointing at a link shows its address there.
  - **Show as tooltip**: the address of the link under the pointer - a text
    link or a linked picture - appears in a tooltip beside it that follows the
    pointer along the link, and the status line's links segment is hidden.
  The choice applies at once to the message on screen and is remembered
  (`link_display` in `preferences.ini`).
- **Web addresses in plain-text mail work like links.** An address written in
  a plain-text message (or an HTML message shown as plain text) shows the
  pointing hand, reports itself as the pointer rests on it - in the status
  line or as a tooltip, as Settings > Display > Links says - and opens in the
  browser when clicked ("www." addresses as https). Dragging across one still
  selects the text.

#### 2026-10-04 *0.10.23*
- **A fake "It's a Match!" is flagged as a scam.** A phishing mail that dressed
  itself as Tinder - Tinder's name and Tinder's own pictures, sent from an
  unrelated address, every link to a third site - passed the threat scan as
  clean: Tinder was not in the brand table, and its links' texts ("FIND OUT
  WHO", "Privacy Policy") name no site. Two new signs catch it (score 70, scam):
  - **Borrowed pictures:** the mail's pictures come from a site its display
    name or subject names (`gotinder.com` for "Tinder"), but it was sent from
    elsewhere and none of its links go to that site. This needs no brand
    table, so it also catches services the table does not know.
  - **Dating services in the brand table:** Tinder, Bumble, Hinge, OkCupid and
    Parship, so a display name claiming one from a foreign domain is
    impersonation.
  - **Older verdicts are judged again.** A verdict is stored the first time a
    message is read; one stored by older rules is now re-scanned when the
    message is opened, so mail an earlier version let through is caught.
- **The status line shows a message's links.** While a message is open, the
  status line says how many links it has and which sites they go to
  ("6 links → vakantiehuiseichenbach.nl"); its tooltip lists every link with
  the text it shows and the address it really opens. Pointing at a link or a
  linked picture in the message shows that link's address there, before you
  click.
- **HTML mail renders closer to Thunderbird:** text keeps the mail's
  `line-height` and `letter-spacing`; mail without a standards doctype lays out
  its tables as browsers do in quirks mode (a centring cell centres the
  tables, not every line of text); content wider than its box is drawn instead
  of cut off; borders are drawn per side with mitred corners; images honour
  `object-fit`, borders, rounded corners and size limits, and sit side by side;
  a shrink-to-fit button keeps its caption on one line. See the framework
  changelog for the HTML reader entries.

#### 2026-10-03 *0.10.22*
- **Mailchimp mail fits a narrow reading pane, and its footer icons are
  their real size.** Newsletters and invoices built with Mailchimp (Lexware's
  among them) stayed 600px wide in a pane narrower than 480px, because their
  narrow-screen rules use CSS attribute selectors the HTML reader skipped; and
  their footer icons were drawn 5px wide instead of 25px. Fixed in the
  framework's HTML reader (see the framework changelog, "attribute selectors"
  and "a px width or height is the content box").
- **Two-column newsletters keep their columns.** Mailchimp and similar
  templates place two columns side by side as floats (`<table align="left">`),
  which the HTML reader ignored, so the columns came one under the other in
  any pane width. And rules addressing the first or last item of a list
  (`:last-child` and similar) now apply. Fixed in the framework's HTML reader
  (see the framework changelog, "floats" and "structural pseudo-classes").
- **Text runs beside a floated picture, and newsletter headers, buttons and
  lists look as in a browser.** Text after a picture or column floated to one
  side now runs beside it instead of starting below it. Patreon's and other
  MJML-built newsletters showed a 30px logo 138px wide, their button centred
  instead of on the left, and every bullet on a line of its own above its
  text. Fixed in the framework's HTML reader (see the framework changelog,
  "CSSLayout: floats in block layout" and the HTML reader entries beside it).

#### 2026-10-02 *0.10.21*
- **Switching accounts is immediate, even while mail is being fetched.**
  Clicking another account's tile sometimes took 10 to 20 seconds. The
  background sync and the window read the mail database through one shared
  connection, which runs one statement at a time, and the sync writes a row
  per message - each its own commit forced to disk. A click that came
  during a sync waited behind all of them. The workers now have a
  connection of their own, and the database runs in write-ahead-log mode,
  where reading never waits for writing and a commit no longer forces the
  disk.
- **Names and subjects written as HTML read properly.** Some senders'
  systems put HTML character references into the header - Lexware's
  messages arrived "to Stefan Fr&ouml;hling". The list, the reading pane,
  the sender badge and collected contacts now show "Fröhling", and so do
  replies and forwards - the "... wrote:" line, the forwarded From/To
  lines and the Re:/Fwd: subject, in plain and formatted mail; every named
  and numeric reference (`&auml;`, `&amp;`, `&#8211;`, `&#x20AC;`) is
  decoded, and a plain "&" (AT&T) stays as it is.

#### 2026-10-02 *0.10.20*
- **Settings > Reading > Layout sets the folder list's width.** *Auto* (the
  default) makes the folder tree on the left 10 px wider than its longest
  account address or folder name, and fits it again as folders arrive or a
  branch is opened or closed; *Fixed width* keeps it at the number of pixels
  set beside it (100 to 600, 200 to start with - typing a width chooses it).
  Dragging the divider still resizes the list for the moment. Saved as
  `folder_tree_width_mode` / `folder_tree_width` in `preferences.ini`; the
  page's *Restore default layout* puts it back to *Auto*. Measuring the rows
  is the framework's new `UltraCanvasTreeView::GetRequiredWidth` (see the
  framework changelog, "TreeView: GetRequiredWidth").

#### 2026-10-02 *0.10.19*
- **The Outbox window: what waits to be sent, and what to do about it.** While
  messages wait, the toolbar shows *Outbox (N)*; it opens a window listing
  each one - To, Subject, the account it goes from, how often it was tried
  and why it has not gone out (the full reason in the tooltip), and whether
  its copy is in Drafts. *Send now* tries them all at once. *Edit…* (or a
  double-click) opens the message in a compose window, formatting and
  pictures included, to correct it - a wrong address the server keeps
  refusing, say; the old version is held meanwhile (no automatic attempt
  sends it) and is replaced, Drafts copy and all, once the corrected one is
  sent. Closing the window without sending lets the old version go out as
  it was. *Delete* asks first, then takes the message out of the outbox for
  good and deletes its Drafts copy - so a message that can never be sent is
  no longer tried every 30 minutes for ever.
- **Edit and Delete work while a message is being sent.** They used to be
  greyed out until the attempt was over. Now *Delete* is carried out right
  after it (and says so if the message went out meanwhile), and *Edit*
  opens the message as soon as the attempt has finished - the window says
  it will. A failed attempt does not warn about a message you are deleting.
- **Deleted Drafts copies are gone for good.** A copy taken out of Drafts -
  the message was sent, deleted or replaced by a corrected version - is now
  expunged on the server (`UID EXPUNGE`, that message only) instead of being
  left flagged as deleted, which some mail apps keep showing. A server
  without UIDPLUS leaves it flagged, as before.
- **A Drafts copy that cannot be deleted now is deleted later.** When a
  message is deleted or replaced while the server cannot be reached
  (offline, or the credential vault locked), it leaves the outbox at once
  and is never sent; its Drafts copy is deleted by the next pass that
  reaches the server, after a restart too. Delete says when this happens.
- **A sent message is filed in the Sent folder.** Once a message has gone
  out, a copy is saved to the account's Sent folder (the folder the server
  marks as Sent, else "Sent"), marked read, with the same Message-ID the
  message was sent with. Not on Gmail and Outlook.com / Microsoft 365, which
  file what is sent through them by themselves - a second copy would be a
  duplicate. A copy that cannot be saved does not affect the send.
- **The Drafts copy arrives as a draft, and read.** The IMAP plug-in now sets
  the flags of an uploaded message (it ignored them), so the copy in Drafts
  carries `\Draft` and `\Seen` instead of showing up as a new, unread
  message.
- Sending, deleting and the server copies all run through one outbox queue on
  a worker, one job at a time, so a delete never races a send.

#### 2026-10-02 *0.10.18*
- **Mail in folders with non-English names is found on Windows.** Message
  bodies are cached as `mail/<account>/<folder>/<uid>.eml`, and the account
  and folder were joined onto that path as plain strings - which Windows
  converts in its ANSI code page. A folder such as "Entwürfe" or "Корзина"
  was cached under a mangled name. UltraMail read it back the same way, so
  it went unnoticed, but EmailCleaner, which reads the cache as UTF-8,
  never found that mail. The cache path, the preview's read and the
  removal of an account's mail now pass every part through `PathFromUtf8`.
  Bodies already cached under a mangled name are fetched again.
  - The sender-icon cache built its file names the same way
    (`dir / (brandId + ".png")`); they go through `PathFromUtf8` too, found
    by the extended path check (framework changelog).
  - New test `cached_body_path_keeps_a_non_ascii_folder_name`. UltraMail's
    engine tests now run on Windows CI, where two tests failed because they
    still had a file open while it was replaced or deleted; they close it
    first.

#### 2026-10-02 *0.10.17*
- **Pictures in newsletters built from mail templates are shown.** Mail whose
  images carry `height="auto"` (Kickstarter's, and most Beefree / Braze
  newsletters) showed none of them - not even after *Show images* - because
  the HTML reader drew each one zero pixels tall. The fix is in the framework's
  HTML reader (see the framework changelog, "pictures with `height="auto"` are
  shown").
- **Newsletters fit the reading pane, menus included.** A picture as wide as
  its column made the whole 600px newsletter as wide as the picture's file -
  often 2000px - so the text ran off the right of the pane and a centred menu
  (Kickstarter's ART / COMICS / DESIGN …) was off screen entirely. Fixed in the
  framework's HTML reader (see the framework changelog, "HTML mail no longer
  runs off the right of the pane").
- **In a narrow reading pane, newsletter columns stack, as on a phone.**
  Articles side by side in the newsletter come one under another when the
  pane is narrower than the newsletter's own breakpoint (620px for most
  templates), each at the full width, with its picture centred at its own
  size instead of drawn over the text below it. Fixed in the framework's HTML
  reader (see the framework changelog, "HTML mail columns stack in a narrow
  pane").

#### 2026-10-02 *0.10.16*
- **Quote + and Quote − in the compose window's formatting toolbar.** They
  are the two quote-mark buttons at the end of the first row. They move the
  paragraph at the cursor, or every selected paragraph, one quote level in
  or out.
  - Use them to place an answer between quoted lines of a reply, or to take
    a quoted line out of the quote.
  - Each click can be undone.
  - The signature editor's toolbar does not show them.

#### 2026-10-01 *0.10.15*
- **The message cache no longer only grows.** Every message body UltraMail
  downloads is kept as `mail/<account>/<folder>/<uid>.eml`, and none was ever
  deleted: a message expunged on the server, moved to Trash or Junk, deleted,
  or renumbered by a UIDVALIDITY reset lost its row in the index but kept its
  file, so the mail folder grew by every message ever received - and
  EmailCleaner, which reads the same cache, kept finding mail that was gone.
  The body now goes with the row: `SyncEngine::MoveMessage`, the expunge in
  `ReconcileFlags`, Delete without a Trash folder (`SyncEngine::ForgetMessage`)
  and a UIDVALIDITY reset (the whole folder's files) remove it. And the first
  reconcile of each folder prunes what earlier versions left behind - only
  once the server has actually listed the folder (the same guard the expunge
  has), and only up to the highest UID the index held when it started, so a
  body a sync is writing at that moment is never touched.
- **Opened attachments no longer pile up.** Opening an attachment writes a
  copy for the viewer, and those copies were never deleted - straight into the
  `cache` folder, for good. They now go to `cache/attachments`, which is pruned
  at every start (before any viewer has a file open): what was not opened for
  a week goes, then the oldest until the rest fits in 256 MB. Opening an
  attachment again marks its copy as new. The loose copies earlier versions
  left in `cache` are cleared once; the sender icons, in their own folder
  there, are untouched. `AttachmentCache` also builds its paths through
  `PathFromUtf8` now, so an attachment named in Thai or with an emoji is
  written where it should be on Windows too.

#### 2026-10-01 *0.10.14*
- **Send works in the background, and nothing is lost on the way.** *Send*
  puts the message in UltraMail's outbox - the local store, which survives a
  crash or a restart - and closes the compose window at once; the message
  goes out on a worker while you carry on. The window stays open only when
  the message could not be queued (no recipient, no outbox), so nothing typed
  is lost.
- **A copy waits in the Drafts folder until the message is sent.** Before the
  first attempt, the message is saved to the account's Drafts folder on the
  server (the folder the server marks as Drafts, else "Drafts"), so it is
  there on every device; once it has gone out, the copy is deleted from
  Drafts. A copy that cannot be saved does not hold the message back - it is
  still in the outbox, and the warning says so.
- **A message that is not sent says so, with Retry.** The warning names the
  reason (the server refused, no connection, no outgoing server known, no
  SMTP plug-in), where the message is kept (Drafts and the outbox, or the
  outbox only) and offers *Retry*. Without an SMTP plug-in or a known
  outgoing server, the Drafts copy is still saved.
- **And it is tried again by itself.** A message left unsent goes out without
  anyone pressing *Retry*: a minute later, then after 2, 5 and 10 minutes,
  then every 30 - and at once when the connection is back (a mail check
  reached the server, the computer woke from sleep, UltraMail started with
  messages waiting). These attempts are silent; the warning is shown once,
  and a message that then goes out says so on the status line. An attempt
  never asks for the master password: with the vault locked it waits.
- *Retry* sends to the account's outgoing server as it is now: a message
  queued before the server was known, or before it was corrected in Account
  Settings, goes out once it is.
- Replies keep their thread: the In-Reply-To and References headers are sent
  (and kept in the outbox and the Drafts copy); they were dropped before.
- The outbox files a message under the account that owns its From address.

#### 2026-09-30 *0.10.13*
- **Several compose windows at once work.** UltraMail had one compose view for
  every compose window, so opening a second message rebound the first window's
  Send, Cancel, attachment buttons and formatting toolbar to the second: Send
  in the first window sent the second message, Cancel closed the other window.
  Each compose window now has its own view, and its entry is dropped once the
  window has closed (the windows used to be kept until UltraMail quit).
- What answers after a compose window closed - the file or cloud picker, the
  "send as plain text?" question, a Link… or Picture… dialog - finds the
  window gone and changes nothing.

#### 2026-09-30 *0.10.12*
- **The compose window has the full formatting toolbar.** The signature
  editor's tools now sit above every message body: bold, italic, underline,
  strikethrough, font, size and text colour in one row; left / centre /
  right, bulleted and numbered lists, a horizontal line, *Link…* and
  *Picture…* in the next. The small B / I / U / list row that only formatted
  replies had is gone. Both windows share one toolbar (`UltraMailFormatBar`),
  so they cannot drift apart.
- **Plain text | Formatted.** The switch at the right end of the toolbar
  decides how the message is written and sent. A new message starts as plain
  text, with only the switch showing. *Formatted* turns what is written into
  the rich editor, `> ` quotes becoming quote bars, and shows the tools; the
  message is then sent as HTML with a plain-text version. Replies and forwards
  of HTML mail, and mail signed with an HTML signature, open formatted.
  Switching back to plain text asks first when there is something to lose,
  since formatting, links and pictures are dropped.
- The compose window is 40 px taller, for the second toolbar row.
- Fixed while building it: a toolbar row of buttons sized to their labels
  widened the whole compose window past its right edge, hiding the switch and
  *Cancel*. The rows are now capped at the window's width.

#### 2026-09-30 *0.10.11*
- **A signature per account.** *Account Settings* has a new *Signature* row,
  which shows the account's signature in a few words, and an *Edit signature…*
  button that opens the signature editor. The account signs with nothing, with
  plain text, or with HTML.
  - *Plain text* is typed into a text box. It goes into the message below a
    `-- ` line, the separator mail programs recognise as the start of a
    signature (one the user wrote themselves is not doubled).
  - *HTML* is designed in a WYSIWYG editor (`UltraCanvasRichTextEdit`) with
    two rows of tools: bold, italic, underline, strikethrough, font, size and
    text colour; left / centre / right, bulleted and numbered lists, a
    horizontal line, *Link…* (a web page or an e-mail address) and
    *Picture…* (a logo or photo, stored with the signature and sent as an
    inline part of the message). *HTML source* switches to the markup, coloured
    as HTML, for a signature made elsewhere; *Design* reads it back.
  - Both versions are kept whichever is chosen, so switching loses neither. A
    first switch to HTML starts from the plain-text signature.
  - *Add the signature to replies and forwards too* is on by default.
- **Where it goes.** New mail, replies and forwards get the signature of the
  account they are sent from, below the line the message is written on and
  above the quoted or forwarded text. An HTML signature makes the message a
  formatted one: a plain-text reply is turned into the rich editor first, its
  `> ` quotes becoming quote bars, and is sent as HTML with a plain-text
  version beside it.
- The editor saves on its own *Save*, not with the account page's, which
  checks the sign-in first: a signature can be changed while the server is
  unreachable. The signature is kept in the local store (schema 8) and is left
  alone when the account's servers are saved or the address is added again.
- Demo: `ULTRAMAIL_DEMO_SIGNATURE=1` opens the editor on a sample HTML
  signature; `=2` (with `ULTRAMAIL_DEMO_MAIL=1`) opens a new message signed
  with it.

#### 2026-09-30 *0.10.10*
- **New mail is fetched as soon as UltraMail starts.** The first check used to
  wait for the five-minute timer (it ran at start only when the vault needed a
  password), so the inbox showed what was cached until *Update* was pressed, and
  nothing on screen said a check was due. Now every account is checked right after
  the window appears: the *Update* button reads "Updating…", the status line says
  "Checking …" with its spinner and the connection pill turns "Checking…", then
  "Connected". A network that is not up yet right after boot gets the usual grace
  period - status line and a retry, no alert.
- **And right after the computer wakes from sleep.** The five-minute timer cannot
  tell that the machine slept, so after a wake the inbox could stay as it was
  before the sleep for minutes. A light 15-second check (`WakeDetector`) notices
  that far more time passed between two of its ticks than it should have, and
  every account is checked 5 seconds later, once Wi-Fi has had a moment to
  reconnect. What was offline before the sleep starts a fresh grace period, so a
  network that is still coming back shows on the status line, not in an alert.
- **A Settings window, like UltraFiler's.** The gear at the right end of the
  toolbar (UltraFiler's gear button) opens it: a page tree on the left, and
  pages with their notes and a *Restore default* button.
  - *Privacy > Images*: remote pictures load **always**, **only from trusted
    websites, trusted senders and contacts** (the default), or **never by
    themselves**. Trusted websites are new: mail from such a domain (or a
    subdomain) shows its pictures, and a picture hosted there loads in any
    message. The "Always from <sender>" list can be edited here. Junk and
    suspicious mail still never load pictures by themselves.
  - *Reading > Messages*: HTML mail formatted or as plain text, and the message
    text size (11-16 px). *Reading > Layout*: the reading pane.
    *Privacy > Sender icons*: downloading the known senders' icons.
  - The reading-pane and sender-icon switches moved here from each account's
    *Account Settings*, since they were never per account.
  - The start page (no account yet) carries the same gear in its top-right
    corner, so privacy can be set before the first account is added.
- **HTML mail is laid out for the width of the preview pane.** A newsletter's
  `@media (min-width: …)` rules (side-by-side columns from 480px up) are answered for
  the pane's width when the message is opened; resizing the pane does not re-lay the
  message out yet. The HTML rendering improvements behind it (tables, buttons,
  background pictures, rounded borderless buttons) are framework changes - see the
  pending `html-mail-table-layout` and `html-media-backgrounds` entries in
  `Docs/UltraCanvas/CHANGELOG.md`.

#### 2026-09-30 *0.10.9*
- **No "New mail could not be fetched" alert while the network is still
  coming up.** Right after the computer starts, the first background sync
  often runs before the connection is there, and the alert it raised
  ("Could not resolve host") was a false alarm. A background sync that cannot
  reach the server at all — no name resolution, no route, nobody listening,
  a timed-out connection — now shows the reason on the status line only, and
  UltraMail tries the account again every minute. The alert appears only
  when the account has stayed unreachable for ten minutes, and then once.
  - Mail arrives within a minute of the network coming up, instead of at
    the next five-minute sync.
  - Opening a folder while the server cannot be reached takes the same
    grace period; it used to raise "That folder could not be fetched" once.
  - A failure the server itself produced — a rejected password, an
    untrusted certificate — is reported at once, as before, and so is any
    failure of a sync you asked for with Update.
  - The engine's sync outcome now carries UltraNet's result code, and a
    failed inbox fetch keeps its connection details for the alert.
- **A connection pill at the right end of the status line** shows how the
  selected account's last contact with its mail server went: *Not checked*,
  *Checking…*, *Connected* (green), *Offline* (amber — the server could not
  be reached) or *Failed* (red — the server answered but refused the
  request). Hovering it shows the account, the server, the state, the time
  of the last contact and the last attempt, the reason for a failure, how
  many attempts in a row have failed, and what happens next.
- The `[UMSTREAM]` debug lines the sync engine and the progress callback
  printed to stderr on every fetch since 0.9.51 are gone.
- `ULTRAMAIL_DEMO_COLLECT=1` now leaves the main window on top of the seeded
  mail; `ULTRAMAIL_DEMO_COLLECT=contacts` opens the contact manager as it
  always did.

#### 2026-09-29 *0.10.8*
- **Replies and forwards keep an HTML message's formatting.** Answering or
  forwarding an HTML mail used to turn it into plain text with "> " in front
  of every line. Headings, bold and italic, colours, links, lists, tables and
  pictures were lost.
  - The composer now opens the message as formatted text in the rich text
    editor, with an empty line at the top to write in.
  - A reply shows the original below "On <date>, <sender> wrote:", marked
    as a quote by a bar at its left.
  - A forward shows the forwarded-message header, then the original as it
    was.
  - Pictures embedded in the message come along. Remote pictures come along
    only if the reading pane has already loaded them, so composing never
    contacts the sender's server.
  - A row above the text has Bold, Italic, Underline and the two list
    buttons.
  - To answer between two quoted lines, press Enter on an empty quoted line
    to step out of the quote, or press Backspace at the start of a quoted
    paragraph.
  - A plain-text message is still answered as before.
- **Formatted replies are sent as HTML with a plain-text version.** The
  pictures travel as parts of the message (`cid:`), so the recipient's mail
  program shows them without downloading anything.
  - The outbox keeps the plain-text version and the pictures (outbox
    migration 2), so a message queued while offline goes out complete.

#### 2026-09-28 *0.10.7*
- **A turning ring on the status line** while UltraMail works in the
  background: a sync, a send, or a move, delete or flag change on the server.
  It stops, and leaves the space blank, when the app is idle. It is the new
  framework element `UltraCanvasBusyIndicator` (see
  `Docs/UltraCanvas/changelog.d/`).
- **Japanese (and other non-Latin) mail is readable.** Sender names,
  subjects and message text in ISO-2022-JP showed as `$B3t<02q…(B`, and
  Shift_JIS, GB2312, EUC-KR or KOI8-R text was garbled the same way. They are
  now converted to UTF-8 (framework change, see `Docs/UltraCanvas/changelog.d/`).
  Subjects and names sent as raw 8-bit bytes with no charset label are now
  decoded too. They are read in the message's own charset when there is
  one; otherwise UltraMail guesses the most likely one. Contacts already
  saved with such a name are repaired the next time UltraMail starts.
- **The Contacts window is fast.** Choosing a section with a thousand
  contacts took most of a second, because each contact was built as its own
  set of widgets after two database queries per contact. The list is now a
  scrolling list view that draws only the visible rows, loaded in three
  queries per section. The sender badges' address-book read after every sync
  uses the same batched read.
- **The Contacts window no longer closes unexpectedly.** Choosing a section
  destroyed the sidebar entry that was still handling the click, and opening
  Contacts a second time built a second panel on the same view as the first.
  Choosing now only restyles the sidebar, and there is one Contacts window:
  asking for it again brings it forward, and closing it releases it.
- **Contacts window:**
  - a scrollbar, and the window is 100 px wider (720 px);
  - a filter field above the list (name, address, phone or organization);
  - a bin icon at the end of each row to delete the contact, after a
    confirmation;
  - **Add group** under the sidebar, and a right-click menu on the sidebar
    with *Add group* and *Delete group*. Deleting a group keeps its contacts:
    they go back to their sections. The built-in sections cannot be deleted.
  - a right-click menu on a contact with *Edit*, *Move to group ▸* (every
    section and group) and *Delete*. A contact filed in a group keeps its
    section, which still decides its sender-badge colour.
- **Images in HTML mail.**
  - Images carried inside the message (`cid:` parts of multipart/related
    mail, `data:` URIs) are shown. Until now every image rendered empty.
  - Images on the web are not loaded until you ask, because loading one
    tells the sender that, when and where you opened the message (a
    tracking pixel is exactly that). A bar above the body counts them and
    offers *Show images* for this message, or *Always from <sender>*, which
    is remembered in `preferences.ini` (`remote_images_from`).
  - A message in the Junk folder or flagged as spam or scam never loads
    them by itself and is never offered *Always*.
  - Images download in the background (at most 60 per message, 5 MB each),
    and the body is redrawn when they arrive.
  - Links in HTML mail open in the browser (web and `mailto:` links only).
- **Attachments open in UltraCanvas's media viewer.** Images, PDF,
  spreadsheets, text and source files, e-books, fonts, 3D models, audio and
  video open in a viewer window of UltraMail's own, the same on every
  platform. Only a kind the viewer does not know goes to the system's default
  application, or is offered for saving as before.
- **View source is colour-coded as HTML.** The message source window
  highlights tags, attributes and values, so an HTML mail's structure is
  readable. The headers stay plain text.
- **A paperclip marks mail with attachments.** It sits at the right end of
  the subject cell, and the row's tooltip says how many attachments there
  are.
  - The count is taken when the message body is downloaded, from the same
    parts the reading pane shows as attachment chips. Inline images of the
    body do not count.
  - It is stored beside the message's security verdict, so the list needs no
    extra work to show it.
  - Mail downloaded by an earlier version is counted during the next syncs
    (300 per folder per sync, newest first), or as soon as it is opened.
- **Unread mail is bold.** An unread message's subject and date are drawn
  bold in the list, besides the ● and the darker colour it already had.
- **Update button with a download icon.** *Reload* is now *Update*, with a
  download icon; it reads *Updating…* while it runs and fetches the account on
  screen now instead of waiting for the five-minute background check.
- **Right-click menu on a message:**
  - *Mark as read* or *Mark as unread*.
  - *Needs an answer* or *Doesn't need an answer*: puts the message on the ↩
    needs-an-answer list, or takes it off, whatever the automatic rule says.
    The choice is kept across syncs and ends when you answer the message (here
    or on another client). It is stored locally, because IMAP has no standard
    flag for it.
  - *Mark as spam* (moves it to the Junk folder) or, in the Junk folder,
    *Not spam* (moves it back to the inbox).
  - *Unsubscribe…*: leaves the mailing list the way its `List-Unsubscribe`
    header asks, after a confirmation. It uses a one-click request with no
    browser where the list offers one (RFC 8058), otherwise it opens the
    list's unsubscribe page, or prepares the unsubscribe email for you to send.
    A message in the spam folder gets a warning first, because unsubscribing
    from real spam tells the sender that the address is read. The message is
    downloaded first if its body is not cached yet.
  - *Move to folder ▸*: every folder of the account that holds mail.
  - *Show emails ▸* narrows the list to one kind of mail, with a check mark
    on the active choice:
    - *All messages*.
    - *Same sender*.
    - *Unread*.
    - *Needs an answer*.
    - *Spam*: the sender badge says spam or scam.
    - *Social media*: social networks and messaging services. That means
      the sender registry, about fifty more social-network domains
      (subdomains included), self-hosted networks (Mastodon, Pleroma,
      Friendica, Lemmy, `social.` hosts), and notification subjects such
      as "commented on your", "new follower" or "hat deinen Beitrag
      kommentiert", in English, German, French, Spanish, Italian, Dutch
      and Portuguese.
    - *Payments & invoices*: payment services such as PayPal and Stripe, or
      a subject about an invoice, a receipt, a bill or a payment, in
      English, German, French, Spanish, Italian, Dutch or Portuguese.

    A search field above the list narrows it further. Every word typed must
    appear in the sender's name, the address or the subject. Matching
    ignores case, including accented letters, so "ü" finds "Ü". The ×
    clears it. The search works together with the *Show emails* choice.

    The list title names the filter and the search ("Inbox · Unread ·
    “invoice” — 3 messages"). The
    filter stays through syncs and is cleared by switching folder or
    account. Right-clicking the empty area of the list offers *Show emails*
    too, so a filter that leaves nothing to click can still be cleared.
  - The menu is titled with the sender's address.
  - *Add to contact group ▸*: every section and group of the address book.
    It files the sender there, adding them to the address book first when
    they are not in it yet.
  - *Add to contacts* when the sender's address is not in the address book,
    else *Edit contact*. Both open the address book's contact editor, with the
    name and address filled in for a new contact. That editor also no longer
    drops a contact's other addresses when you change the first one: it now
    edits only the primary address.
- **A long subject no longer takes two rows in the message list.** Some
  senders (LinkedIn, for one) encode line breaks into the subject. The list
  now shows the sender and the subject on one line, with runs of spaces, tabs
  and line breaks folded into a single space.
- **Service icons without a frame.** A sender with a known service icon
  (Gmail, Outlook, …) now shows the icon alone and at the full badge size,
  in the list and in the reading pane. Senders without an icon keep the
  framed initial.
- **Buttons fit their labels.** Every button with text now sizes itself to
  its label, with its old width as the minimum, so "Reloading…" and longer
  translated labels are no longer cut off.

#### 2026-09-28 *0.10.6*
- **Sending no longer holds the window.** Send and the outbox's Retry ran
  SMTP on the UI thread, flushing every queued message - of every account -
  while the window waited: with a slow or failing outgoing server that was the
  connect and operation timeout per queued message, plus any OAuth2 token
  refresh, with no response to clicks. The flush runs on a worker now ("Sending…"
  on the status line), one at a time - two would send a queued message twice -
  and a send made meanwhile is flushed right after. Send failures show the
  connection details too.
- **A failing account is no longer silent after the first alert.** One flag
  for all accounts muted every later sync failure - this account's and any
  other's - until some sync succeeded, and the status line only said "Could
  not reach the server" (then "Up to date" once another account synced). Each
  account now has its own alert-once state, and its last failure ("Could not
  fetch mail for …: reason") shows on the status line whenever it is the
  selected account, until it syncs again.
- **Connection details for every failed sign-in or sync.** The alert for a
  failed sync, move or flag change now shows, under the reason, a
  *Connection details* block: UltraMail's and the framework's versions, the
  UltraNet plug-in and its version, server, address, TLS mode, sign-in method,
  libcurl and TLS library versions, trusted roots and the system - what a bug
  report needs, and copyable. The server settings page gets a **Details**
  button beside *Save anyway* after a failed check, showing the same.
  Needs the framework's `UltraNetResult::diagnostics` (see
  `Docs/UltraCanvas/changelog.d/`).
- **Windows: mail servers are checked against the Windows certificate
  store** (framework change, see `Docs/UltraCanvas/changelog.d/`), so a Let's
  Encrypt server no longer fails with "the certificate or certificate chain is
  based on an untrusted root".

#### 2026-09-28 *0.10.5*
- **The version is in the window title** — `UltraMail 0.10.5` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`).
- **The setup guide matches the Gmail sign-in.** Gmail has signed in through
  the browser only since 2026-09-23 (no password field in the wizard);
  `Docs/UltraMail/AccountSetup.md` still described an app password as the
  alternative and as the fallback for a build without a Google client. The
  engine test that expected Gmail to take a typed password is corrected too.

#### 2026-09-27 *0.10.4*
- **An authentication method per server, as in Thunderbird.** The server
  settings page - during setup for an unknown domain and on every account's
  Settings - has *Sign-in (IMAP)* and *Sign-in (SMTP)*: Automatic, Normal
  password, Encrypted password, OAuth2, Kerberos / GSSAPI, NTLM, and (for the
  outgoing server) No authentication. The provider table sets OAuth2 for
  Gmail, Outlook/Hotmail/Live and Yahoo; an autoconfig document sets the
  method it lists; everything else, and every existing account, starts on
  Automatic, which is what UltraMail did before. Stored per account
  (`imap_auth` / `smtp_auth`, schema step 5) and applied to every IMAP
  session, send and login check. Needs the framework's
  `UltraNetMailOptions::auth` (see `Docs/UltraCanvas/changelog.d/`).
  `Docs/UltraMail/AccountSetup.md` §5 lists what each choice sends.
- **Sign-in errors say why.** A failed login check or sync now shows the
  TLS library's own reason in brackets - "unable to get local issuer
  certificate", "certificate has expired", ... - where it used to say only
  "SSL peer certificate or SSH remote key was not OK". §6 of the setup guide
  says what each one means.

#### 2026-09-23 *0.10.3*
- **`OAuthApps` is a profile of UltraNet's shared OAuth2 app registry**
  (framework 0.9.34). Same API, same order - `Set()`, `ULTRAMAIL_*` in the
  environment, `oauth.ini`, the baked-in client - and the same behaviour for
  the wizard; what changes is where the registration lives: the Google and
  Microsoft clients UltraMail ships or reads from `oauth.ini` now also serve
  UltraCloud's Google Drive and OneDrive sign-ins in the composer's "Attach
  cloud link…" picker, and the shared `ULTRANET_OAUTH_GOOGLE_CLIENT_ID` /
  `ULTRANET_OAUTH_MICROSOFT_CLIENT_ID` names work beside the `ULTRAMAIL_`
  ones. `Docs/UltraMail/AccountSetup.md` §3 says what to add to the consent
  screen for that.

#### 2026-09-20 *0.10.2*
- **The credential vault is the framework's now.** `UltraMailCredentialVault.cpp`
  was the only implementation of the device-key vault, and UltraSocial had
  copied it; the implementation moved to `UltraVault::DeviceKeyVault`
  (framework 0.9.23) and `UltraMailCredentialVault.h` only names UltraMail's
  profile — `ultramail.vault` and `device.key` in the account folder, keys
  `mail.ultramail.<account>`. Nothing on disk changes and no existing vault
  needs migrating; `CredentialVault`, `OAuthTokens`, `SignInMethod` and
  `VaultStatus` keep their names in `namespace UltraMail` (the last three are
  aliases of the framework's types), so the app, EmailCleaner and the tests
  compile unchanged. `KeyFor` is a member now rather than static.
- **Cloud account credentials live in the mail vault too.** "Attach cloud
  link" kept its Nextcloud / Dropbox / Drive tokens in obfuscated files under
  `cloud-vault/` (UltraCloud's file store, which framework 0.9.23 removes).
  They are in `ultramail.vault` now, under `cloud.<accountId>.*`, and the old
  files are carried across and removed the first time the vault is open — at
  start-up with the device key, or after the one master-password prompt an
  older vault still needs.

#### 2026-09-19 *0.10.1*
- **Crowdfunding and creator-support platforms are known senders.** Kickstarter,
  Indiegogo, GoFundMe, Startnext, Crowd Supply, Patreon, Buy Me a Coffee, Ko-fi,
  Liberapay, Open Collective, Gumroad and Substack join the registry, along with
  Pinterest, Tumblr, Mastodon, Twitch, Vimeo and Etsy. Each carries its own
  site's favicon URL, which is exactly what the sender-icon cache fetches — one
  request per service, once, on the sync worker — so their mail arrives wearing
  the platform's own mark.
- **Registry entries now carry a category** (`BrandCategory`: social, messaging,
  crowdfunding, creator support, shopping, payment, technology, media, travel,
  delivery). The badge tooltip names it — "Kickstarter (Crowdfunding platform)" —
  and a collected contact's note records it.
- **The registry is a source of new business contacts, not only of icons.**
  A sender that belongs to a known service now reads as a **business contact**
  (blue) even before the address book has caught up, and the auto-collector
  (`ContactCollector::CollectSender`) files it under **Services** with the
  service's name as the contact's organization and a note saying what kind of
  service it is. Ordinary addresses still land in Other, a personal mailbox is
  never a service however large its provider, and **an existing contact is never
  modified or reclassified** — an address the user filed under Friends stays
  there. Bulk mail keeps its own badge: a campaign newsletter from a known
  platform is still an advertisement (dark blue), because that is what the
  dark-blue badge is for; a pledge receipt or order confirmation from the same
  service carries no bulk markers and reads blue.

#### 2026-09-19 *0.10.0*
- **A sender badge left of every subject line.** The message list gained a
  narrow column between From and Subject, and the reading pane's avatar became
  the same square: the service's own icon where the address belongs to one, the
  sender's initial where it does not, inside a frame that says who the sender
  is — filled green for an address book contact under Family/Friends/Leisure,
  filled blue for one under Work/Services, a black outline for a sender never
  seen before, dark blue for bulk mail, orange for likely spam and red for a
  likely scam. Two rules decide: known beats guessed (a contact stays a contact
  even when the mail is bulk), and danger beats known (a message whose links
  lie is a scam even from a known address — an address book entry says who an
  address belongs to, not that *this* message came from them). The colour is
  never the only place a verdict is said: the badge's tooltip spells out the
  class, the service and every reason, and the reading pane adds a warning
  strip above the body of anything suspicious. Nothing is hidden, moved or
  deleted. New: `UltraMailSenderTrust`, `UltraMailSenderBadge`, the `kTrust*`
  colours in `UltraMailTheme.h`.
- **A cache folder of known senders' icons.** `<dataDir>/cache/sender-icons`
  now holds one icon per entry of a curated registry of ~30 services —
  Facebook, Instagram, WhatsApp, LinkedIn, X, Claude, OpenAI, the Google and
  Apple services, Microsoft, GitHub, Amazon, PayPal, Stripe, eBay, Netflix,
  Spotify, Dropbox, Slack, Discord, Telegram, Reddit, TikTok, Zoom, Booking,
  Airbnb, DHL, UPS, FedEx — fetched once each, on the sync worker, over a
  TLS-verified HTTPS GET, with the file extension sniffed from the bytes and a
  failure remembered for a week rather than retried every sync. Two boundaries
  are deliberate: **only the registry is ever fetched** (UltraMail never asks
  the internet about a stranger's domain, which would tell a third party who
  writes to the user), and **the fetch is injected**, so the engine keeps no
  network dependency and the suite drives the cache with a fake. A new
  Settings checkbox, *Download icons of known senders*
  (`fetch_sender_icons` in `preferences.ini`), turns downloading off; icons
  already cached keep being shown, and a missing icon is a normal state — the
  badge falls back to the initial in the brand's own colour.
- **A brand is matched on the registrable domain, never on a name.**
  `amazon.secure-login.ru` is not Amazon and is not handed Amazon's icon, and —
  as asked — a Google *service* domain is Google while an ordinary `gmail.com`
  address is just a person (the same holds for `icloud.com`, `gmx.net` and the
  other mailbox providers). `UltraMailSenderBrands` carries the table, the
  registrable-domain reduction and the "does this domain really belong to the
  brand it claims?" test the phishing scan is built on.
- **UltraMail now says when a message's links do not go where they say.**
  `UltraMailThreatScan` reads every link and button out of an HTML or plain
  text body and weighs seventeen signals: anchor text naming one site while the
  href goes to another, `http://paypal.com@203.0.113.9/` userinfo hiding the
  real host, numeric-address and punycode targets, a brand's name worn in front
  of a foreign domain, a sender claiming a brand its address does not own,
  credential language plus a link off the sender's domain, `spf`/`dkim`/`dmarc`
  failures, a Reply-To pointing elsewhere, sign-in links over plain HTTP, URL
  shorteners, and an attachment that is a program — `Invoice_2026.pdf.exe`
  weighs more than a plainly named `setup.exe`, because the disguise *is* the
  attack. 45 points is a scam, 22 is suspicious, bulk markers alone are an
  advertisement. It is just as deliberately quiet about ordinary mail: a
  personal message, a tracking link on the sender's own domain and a genuine
  brand newsletter all come out clean.
- **Each body is scanned once, where it is downloaded.** The verdict (level,
  score, reasons) is stored by `LocalStore` in a new `message_security` table —
  schema 4 — keyed by account/folder/UID. It is a separate table rather than
  columns on `messages` because an envelope upsert runs on every header sync,
  long before a body exists to scan, and would reset the verdict each time. So
  the list colours a whole folder's badges from one query, a phishing mail is
  marked before it is ever opened, and a message cached by an older build is
  scanned the first time it is read.
- Docs: [`Docs/UltraMail/SenderBadges.md`](SenderBadges.md) — the colours, the
  registry, the cache and the full rule table. Tests:
  `Tests/UltraMail/test_senderidentity.cpp` and `test_threatscan.cpp`, plus the
  stored-verdict and scan-on-download cases in `test_localstore.cpp` and
  `test_syncengine.cpp`.

#### 2026-09-15 *0.9.5*
- **"Add email account" accepts a name like `Fröhling`.** Typing one into the
  wizard's Your name field (or a passphrase with an umlaut into Password) used
  to leave invalid UTF-8 in the field the moment the caret moved over the
  character, backspaced across it or a click landed on it — the text stopped
  drawing and the debug log filled with Pango's `Invalid UTF-8 string passed to
  pango_layout_set_text()`. The fault was in the framework's text field, not in
  UltraMail: see framework 0.8.61 for what changed. That entry also covers the
  other half of the same name's journey — the display name now goes out as an
  RFC 2047 encoded-word in `From:` instead of as a raw 8-bit header byte.

#### 2026-09-14 *0.9.4*
- **One icon for UltraMail, everywhere it is shown.** `media/appicon/UltraMail.png`
  — the coloured ring around an `@` — replaces the envelope placeholder
  (`UltraMail.svg`, now removed) as the app's single mark, and every place that
  shows one now reads that one file:
  - the **window icon**, published as `_NET_WM_ICON` from `main.cpp`, which is
    also where a Linux / ULTRA OS **taskbar** takes the button's image from;
  - the **taskbar and Explorer icon on Windows**, which read the binary rather
    than the window: `ultracanvas_embed_app_icon(UltraMail …)` converts the PNG
    to a multi-resolution `.ico` and links it into `UltraMail.exe`;
  - the **filer's app icon**, via a new `Apps/UltraMail/UltraMail.desktop`
    (`Icon=UltraMail`) installed to `share/applications` with the PNG installed
    to `share/icons/hicolor/256x256/apps` — UltraFiler resolves an application's
    icon by reading its desktop entry and looking the name up in the installed
    themes (`UltraCanvasNativeFileIcons.cpp`), so the entry is what it needs to
    find anything but a generic executable glyph;
  - the **start-page logo** (`UltraMailStartPage`);
  - and `UCAPP_ICON_PATH`, the core's build-time fallback, so a window cannot
    come up unbranded even if an icon is never set explicitly.
  The desktop entry deliberately declares no `MimeType=` and no `%U`:
  UltraMail's `main()` takes no arguments yet, so claiming the `mailto:`
  association would route mail links to a program that drops them.

#### 2026-09-14 *0.9.3*
- Implemented OAuth for Google. Fixes in layout and HTML renderer.

#### 2026-09-11 *0.9.2*
- **Type scale matched to UltraFiler.** UltraMail's text was far larger than
  the rest of the desktop (13pt body, 15pt headings, 18pt titles next to
  UltraFiler's 9pt UI font). `UltraMailTheme.h` now uses 9pt body text,
  8.5pt secondary, 8pt small, 11pt headings and 13pt titles; controls are
  24px high in a 28px toolbar, the avatar square 28px, and the paddings,
  gaps and radii shrank with them. Every view followed: the inbox list
  (22px rows and header, narrower From / Date columns), the message header
  (13pt subject, 26px avatar, HTML bodies at 12px), the account cards and
  their counters, the contact rows, the composer, the attachment chips, the
  start page, and every dialog (wizard, master password, wait, server
  settings, contact) with its fixed heights. Dropdowns get the body size
  through the new `Theme::StyleDropdown`.

#### 2026-09-10 *0.9.1*
- **The settings page checks the sign-in before it saves.** Save opens one
  IMAP session to the incoming server with the entered host, port and
  security and the account's credentials — the typed password in the
  wizard, or the stored password / OAuth2 token of an existing account
  (resolved on the worker like a sync) — and only closes on success. A
  failed check shows the reason in place and offers **Save anyway**, for a
  server that is down right now or when the IMAP plug-in is not loaded. The
  engine side is `LoginCheck::Imap` / `OptionsFor` in
  `UltraMailLoginCheck.{h,cpp}` (tested with a recording mailbox); the page
  takes a `Verifier` and runs it off the UI thread via
  `UltraMailApp::LoginVerifier`. SMTP has no sign-in-only operation in the
  plug-in interface, so the outgoing server is not checked.

#### 2026-09-10 *0.9.0*
- **Any provider: autoconfig lookup and a manual settings page.** An address
  outside the provider table no longer ends as an account that cannot fetch.
  The wizard now asks the domain's own autoconfig document, its
  `.well-known` copy and the Thunderbird ISPDB (`AutoDiscovery::Discover`,
  on a worker thread behind a cancellable "Looking up server settings"
  dialog) and, when nothing is published, opens the **server settings page**
  (`UltraMailServerSettingsDialog`: incoming / outgoing host · port ·
  security dropdown, username; prefilled with `imap.<domain>` 993 SSL/TLS
  and `smtp.<domain>` 587 STARTTLS via `AutoDiscovery::GuessForDomain`;
  validates in place). The account-ready dialog says where the settings
  came from.
- **Server settings are stored on the account.** `Account` carries
  `imap` / `smtp` (`MailServerSettings`: host, port, security, username,
  oauth flag) and `providerName`; `LocalStore` schema 2 adds the columns.
  Every sync and send resolves the servers through
  `AutoDiscovery::ForAccount` — the stored ones, else the provider table for
  accounts created before — and applies the stored security (SSL/TLS,
  STARTTLS, plain) and username instead of assuming implicit TLS and the
  address. `Outbox::Flush` takes an options resolver that sets the SMTP
  session's username and TLS mode along with the credentials.
- **Reload opens the settings page** for an account whose servers are not
  known, instead of only saying so; saving stores them and syncs at once.
  Adding an address again keeps the servers it already has.
- `MailSecurity` and `MailServerSettings` moved from `UltraMailDiscovery.h`
  to `UltraMailTypes.h`; the plaintext value is `MailSecurity::Plain` (the
  old `None` collides with the X11 macro once a UI translation unit includes
  the type). `OAuthWaitDialog` became the generic `WaitDialog`.

#### 2026-09-10 *0.8.3*
- **Account setup guide.** `Docs/UltraMail/AccountSetup.md`: how to sign in
  to each provider in the table (Gmail, Outlook / Microsoft 365, Yahoo,
  iCloud, GMX, WEB.DE, mailbox.org, Posteo) — servers, the sign-in each one
  expects, where its app password is generated, the OAuth client registration
  for the browser sign-in, what lives on the machine, and what the error
  messages mean.
- **Outlook is browser sign-in only.** Microsoft retired password
  ("basic") authentication for IMAP/SMTP on Outlook.com and in Microsoft 365,
  app passwords included. The wizard hint no longer offers an app password
  for Outlook addresses, and the account-ready dialog says a typed password
  will be refused. `ProviderAcceptsPassword` in `UltraMailOAuth` carries the
  rule.

#### 2026-09-10 *0.8.2*
- **App-password hint for Yahoo and iCloud.** The wizard's live hint under
  the password field now also covers providers that offer no OAuth2 to mail
  apps but reject the normal account password: Yahoo and iCloud get "enter an
  app password generated in your account's security settings" as the address
  is typed (placeholder "App password"), the same advice the account-ready
  dialog gives. The rule is `ProviderNeedsAppPassword` in `UltraMailOAuth`,
  shared by the wizard and the dialog.

#### 2026-09-10 *0.8.1*
- **Outlook / Microsoft 365 sign in with Microsoft.** The second entry in the
  OAuth2 provider table: `microsoft` — the Microsoft identity platform's
  `common` tenant endpoints, the `IMAP.AccessAsUser.All` + `SMTP.Send` +
  `offline_access` scopes, `prompt=select_account`, a public client (no
  secret). Outlook, Hotmail, Live and Microsoft 365 addresses get the same
  browser sign-in, wait dialog, vault token set and XOAUTH2 sessions as Gmail.
  Registration: `[microsoft]` in `oauth.ini` or `ULTRAMAIL_MICROSOFT_CLIENT_ID`
  (README, "OAuth2 sign-in").
- **Per-provider redirect default.** Microsoft matches loopback redirects on
  host and path with the port ignored, so its default is
  `http://127.0.0.1:0/` (register `http://127.0.0.1`); Google keeps
  `/callback`. `OAuthApps::Get` fills an empty `redirectUri` with
  `DefaultRedirectUri(provider)`.
- **Login hint.** The typed address goes to the consent page as `login_hint`
  for both providers, so the user is not asked to pick the account again.

#### 2026-09-10 *0.8.0*
- **Gmail signs in with Google.** Leave the password empty in the account
  wizard for a Gmail / Googlemail address and UltraMail opens Google's consent
  page in the browser (OAuth2 authorization code + PKCE over UltraNet's OAuth2
  client, redirect caught on an ephemeral loopback port). A "Sign in with
  Google" dialog waits — with Cancel — until the redirect arrives, the tokens
  go into the credential vault, and the inbox is fetched right away. Every
  IMAP and SMTP session of such an account then authenticates with XOAUTH2
  and a fresh bearer token: an expired one is refreshed through Google on the
  worker thread before the fetch, and stored again. A typed password still
  works the classic way (an app password).
- **Engine: `UltraMailOAuth.{h,cpp}`** — the provider table (`google`:
  endpoints, the `https://mail.google.com/` scope, `access_type=offline`,
  `prompt=consent`), the app registration (`OAuthApps`: `Set()`, the
  environment `ULTRAMAIL_GOOGLE_CLIENT_ID` / `_CLIENT_SECRET` /
  `_REDIRECT_URI`, or `oauth.ini` in the data folder), and `MailOAuth`
  (`SignIn`, `EnsureFresh`, `CredentialsFor`) with test seams for the
  interactive authorization and the refresh. `CredentialVault` stores an
  OAuth2 token set (access + refresh + expiry) beside the password slot — an
  account has exactly one sign-in method (`MethodFor`). `Outbox::Flush` takes
  a credentials resolver; `SyncService::SyncInBackground` takes a prepare step
  that runs on the worker. The SMTP plug-in now honours XOAUTH2 bearer
  credentials like the IMAP plug-in already did.
- **Wizard hint.** As the address is typed, the wizard says whether to leave
  the password empty for the browser sign-in, or — when no Google OAuth client
  is configured — to use an app password.

#### 2026-09-10 *0.7.1*
- **A new account fetches its inbox right away.** Adding an account only
  wrote it to the store; the first sync waited for the five-minute timer —
  which had been started before the account existed, so it never covered it —
  or for a manual Reload. Once the password is in the vault the account is
  put on the schedule and synced at once, and the timer starts if it was not
  running yet (the plug-in used to be checked only at start-up).
- **The IMAP plug-in is found wherever the app is started from.** The UltraNet
  registry looks for plug-ins in `Plugins/UltraNet` relative to the *working
  directory*, which matches the build tree only when UltraMail is run from
  there. The app now resolves the directory against the executable (up to two
  levels above it, then the working directory), `ULTRAMAIL_PLUGIN_DIR` still
  overriding.
- **Nothing fails silently any more when mail cannot be fetched.** Reload and
  the first sync of a new account used to return without a word when the IMAP
  plug-in was not loaded, when no server was known for the address, or when no
  password was stored. Each case now says what is missing and where (the
  plug-in message names the directory that was searched). Errors from a sync
  the user asked for are always shown; timer syncs still report once.
- **Passwords of the second and later accounts are saved on Windows.**
  UltraVault replaced the vault file with C's `rename()`, which on Windows
  refuses to overwrite an existing file — so the first account's password was
  stored and every later one failed with "could not be saved to the credential
  vault". It uses `std::filesystem::rename` now.
- **The data folder is `%APPDATA%\UltraMail` on Windows.** `HOME` is normally
  unset there, so the mailbox database and the vault were created in whatever
  folder the app was started from.
- **App-password hint.** The account-ready dialog tells Gmail, Outlook and
  Yahoo users that the normal sign-in password is rejected over IMAP and an app
  password from the provider's security settings is needed; the earlier
  "Sign-in: OAuth2 (browser)" line described a flow the app does not have.

#### 2026-09-09 *0.7.0*
- **Every window restyled on one theme.** `Apps/UltraMail/ui/UltraMailTheme.h`
  now holds the app's colours (near-white page, white cards with hairline
  borders, one blue accent, a primary / secondary / muted text scale), type
  sizes, metrics, and the styling helpers (`StylePrimary`, `StyleSecondary`,
  `StyleInput`, `CardGroupBox`, `MakeAvatar`, `ClickSurface`). The windows use
  it instead of styling in place, so they cannot drift apart.
- **Main window.** The 150px button column is gone; a single toolbar row
  carries **New email** (the one filled button), **Reload**, **Contacts** and,
  on the right, **Add account**. The account summary is a compact card:
  provider initial in a tinted square, the local part with the domain under it
  (full address on hover), and the three counters as tinted *count · caption*
  pills (blue = new today, green = unread before, orange = waiting for reply).
  With several accounts the tiles are the same cards, the selected one with an
  accent frame; their height follows their content instead of a fixed square.
- **Inbox and message panes** are white cards separated by an invisible
  splitter gap. The list has 30px rows, a quiet header, soft hover / selection
  tints and no expander column; the date column shortens the way mail clients
  do (time today, "Sep 09" this year, "Jan 14, 2025" older; the full date is in
  the row tooltip). The message header is one row — sender avatar, name over
  address · recipients, date, **Reply** — above a rule and the body; with no
  selection the pane shows a muted hint and no header chrome.
- **Composer** is a flex layout that follows the window (760×620 by default):
  To / Cc / Subject rows with captions, a rule, a borderless body that takes
  the remaining height, an attachment row shown only while something is
  attached, and a bottom toolbar with **Send** (primary), **Attach file…**,
  **Attach cloud link…** and, apart on the right, **Cancel** — which now closes
  the window.
- **Contacts** is a sidebar + list layout that follows the window: sections
  are selectable entries with counts in a tinted sidebar, the list is a titled
  column of contact cards (initial, name, email · phone, organisation). The
  contact dialog, the account wizard and the master-password dialog share the
  same rows, inputs and button order (Cancel, then the primary action).
- **UltraCloud dialogs** (`UltraCloud/ui/UltraCloudUiStyle.h`): the account
  dialog and the link picker use the same palette — captions, styled inputs,
  a quiet list header, secondary buttons and one primary action.

#### 2026-09-04 *0.6.0*
- **Account tiles grow with their counters.** The tile was a fixed 176×176 box,
  so a four- or five-digit unread count pushed the counter row past the rounded
  frame and the container clipped it. The tile's width is now **auto** with 176
  as a *minimum* (the height stays fixed), so the frame widens with the numbers
  while the letter, the address and the counter row stay centred on the tile's
  centre line. The counter row also centres explicitly
  (`JustifyContent::Center`) instead of relying on shrink-wrap.
- **Counters are rounded boxes, not pills.** `BadgeStyle::cornerRadius` (new,
  `-1` keeps the pill default) lets `UltraCanvasBadge` draw a rounded box; the
  account counters use an 8px radius so they echo the tile's rounded frame, as
  in the design.

#### 2026-09-03 *0.3.0*
- **Attachments in the composer.** "Attach file…" opens the file dialog and
  adds the file to the draft (media type guessed from the extension); the
  attachment strip under the body lists what is attached, and forwards carry
  the original's attachments there too. Attached files go out through the
  existing MIME builder.
- **"Attach cloud link…"** through the new **UltraCloud** module
  (`Docs/Modules/UltraCloud/README.md`): the picker lists the cloud accounts
  (default preselected), browses the chosen account, uploads a local file into
  the current folder, and puts a share link for the selected file into the
  body as "<name>: <url>". With no account yet it offers the add-account
  dialog (Nextcloud / ownCloud with password- and expiry-capable links, generic
  WebDAV, and an in-memory demo). Accounts live in `cloud.db` next to the mail
  store, secrets in `cloud-vault/`. `ULTRAMAIL_DEMO_CLOUD=1` seeds a demo
  account and opens the composer.
#### 2026-09-03 *0.5.0*
- **Mail account passwords now live in UltraVault.** The 0.1 credential vault
  XOR-ed each secret against a 32-byte key it wrote to `vault.key` **in the same
  directory as the ciphertext** — anyone who could read the vault folder could
  recover every mail password, and the file permissions were the only real
  control. Secrets now go through `UltraVault`
  (`UltraCanvas/include/UltraVault`), the framework's credential module, whose
  file backend derives its key from a passphrase with Argon2id and seals the
  store with XChaCha20-Poly1305 via UltraCrypt, authenticating the header so
  tampering with the stored cost parameters is detected rather than obeyed.
  UltraMail no longer implements a secret format of its own — the same module
  UltraNet, UltraDatabase and UltraAI resolve credentials through.
- **A master password guards the vault.** It is the passphrase the key is
  derived from and is never written to disk, so the stored secrets genuinely
  cannot be read without the user. UltraMail asks for it once per session —
  with confirmation the first time, when there is no vault yet — through the
  new `ui/UltraMailPassphraseDialog`. Cancelling leaves the vault locked rather
  than falling back to something weaker.
- Secrets under the 0.1 format are migrated on the first successful unlock and
  the old `creds.dat` / `vault.key` are deleted — but only once every secret is
  safely in the new vault, so a partial migration loses nothing.
- `CredentialVault` reports *why* an unlock failed (`VaultStatus`): a wrong
  master password re-prompts with the reason shown in the dialog, while a build
  without libsodium says so and stops instead of appearing to work. A wrong
  passphrase and a tampered vault are deliberately indistinguishable — that is
  UltraVault's no-oracle rule, and the message covers both.
- The vault is now a session-lifetime member of `UltraMailApp` (it was
  constructed per call site), and its derived key is wiped on shutdown. Sending
  and adding an account unlock in the foreground; the background sync timer
  never raises a password prompt over what the user is doing — it skips the
  round and says once that mail is not being fetched while the vault is locked.
- Alert helpers take an optional completion callback, so the add-account flow
  shows the discovery result and *then* asks for the master password instead of
  stacking one dialog under the other.
- Linking UltraVault pulls in UltraCrypt, which exposed a latent link-time
  collision in the framework's text utilities that broke the Windows build of
  both UltraMail and EmailCleaner. The fix is a framework change and is recorded
  in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) *0.3.95*;
  this release depends on it.

#### 2026-09-03 *0.4.0*
- **"Save As…" on an attachment now works.** The reading view's attachment strip
  raised its `onSaveAs` callback into nothing — the menu entry was inert — and
  `SaveAttachment()` ignored where the user wanted the file, writing blindly
  into the attachment cache instead. The strip's callback is now wired, and
  saving goes through `UltraCanvasFileLoader::SaveFileDialog`: the user picks
  the destination, the file is written there via the `AttachmentCache::SaveAs()`
  the engine already provided, the path is registered with the platform's
  recent-documents list, and the result is reported. The dialog opens on
  Downloads (falling back to home), pre-fills the sanitised attachment name, and
  offers the attachment's own media type as a filter.
- UltraMail now uses the framework's file loader at all: it previously called
  `UltraCanvasFileLoader` nowhere, while every other application in the tree
  uses it. `ULTRAMAIL_DEMO_SAVE=1` exercises the save dialog, matching the
  existing `ULTRAMAIL_DEMO_OPEN` demo path.
- Cached message bodies are read through `UltraCanvasFileLoader::LoadFile()`
  rather than a bare `ifstream`. A body that exists but cannot be read now says
  so and shows the reason, instead of being indistinguishable from one that was
  never downloaded — the "not downloaded" text now reads "not downloaded yet".
- Note on modules: plain local file and directory work continues to use
  `std::filesystem`, matching every other application in the tree. VirtualFS is
  the transparent-archive module (ZIP/7z/TAR as folders), not a filesystem
  wrapper, so it is not the right tool for writing the mail store; the file
  loader already routes through it for transparent decompression.

#### 2026-09-03 *0.3.0*
- **Failures are now reported instead of swallowed.** UltraMail used to fail
  silently almost everywhere: a rejected password, an untrusted certificate, an
  unreachable server, a database that would not open, an attachment that could
  not be written — each ended in a bare `return`, so the app simply appeared to
  do nothing. The diagnosis already existed in `UltraNetResult::message`,
  `UltraDbResult::message` and `SyncOutcome::message`; it was being dropped at
  the UI boundary. Every one of those paths now raises an alert that names the
  cause. This delivers the error-handling contract in `Concept.md`.
- Alerts are `UltraCanvasAlert` (`UltraCanvas/include/UltraCanvasAlert.h`), so a
  failure carries an Error severity and icon rather than the Information dialog
  a failed send used to show. The one-line summary goes in the alert's message
  and the underlying diagnostic in its `details` line.
- New `ui/UltraMailAlerts.{h,cpp}`: `FriendlyMessage()` maps the UltraNet result
  codes a mail client actually hits — `AuthenticationFailed`,
  `TlsCertificateInvalid`, `TlsCertificateExpired`, `HostNotFound`,
  `ConnectionRefused`, `PluginNotFound` and the rest — to text a user can act
  on, and `IsRetryable()` decides when a Retry button is offered.
- A failed send now offers **Retry**, which re-flushes the outbox, rather than
  only stating that the message was queued.
- Input is validated where it is entered: sending with no recipient, adding an
  account with an empty or malformed address, and saving a nameless contact each
  explain what is wrong instead of discarding what was typed. New pure helper
  `LooksLikeEmailAddress()` beside `EmailDomain()` / `EmailLocalPart()` in the
  discovery engine.
- Background sync failures surface. `RunDueSyncs()` discarded its `SyncOutcome`
  entirely, so a wrong password or an expired certificate meant mail silently
  never arrived. The outcome is now reported once per run of failures — not on
  every timer tick — and re-arms when a sync succeeds again.
- A startup failure shows an alert naming the data folder and the database error
  before exiting, instead of terminating with no window and no message.
- `Outbox::FlushStats` carries `lastFailure` (the `UltraNetResult` of the most
  recent failed send) so the UI can say *why* a message stayed in the queue; the
  reason was already persisted as the outbox row's `last_error` but was never
  read back. `OutboxStore::IsOpen()` added to mirror `LocalStore` /
  `ContactStore`, so "the queue is unavailable" is distinguishable from "the
  queue is empty".
- `UltraMailApp::Initialize()` takes an optional `outError` and records why the
  contacts / outbox stores failed to open, so the Contacts button reports the
  problem rather than doing nothing.

#### 2026-09-03 *0.2.0*
- **First run shows a start page, nothing else.** Until the first email account
  exists the main window holds only the UltraMail logo, the app title and an
  "Add email account" button (`UltraMailStartPage`). The old "Welcome to
  UltraMail. Add an account to begin." hint is gone. The button is a
  primary-style `UltraCanvasButton` with the envelope icon; the page is a
  centred flex column that follows the window size.
- **The main window is one screen: actions · account bar · inbox | message.**
  The Toolbox grid, the info-tile bar and the separate three-pane reading
  window are replaced by a single account view (`UltraMailApp::BuildAccountView`,
  a flex column sized to the window):
  - an **actions column** — New email, Reload email, Contacts, Add account;
  - the **account bar** (`UltraMailAccountBar`): with one account a summary
    strip showing the provider's initial (first letter of the address's domain,
    upper-case, bold), the account name (local part; full address in the
    tooltip) and three `UltraCanvasBadge` counters — New today (blue), Unread
    before today (lime), Waiting for reply (orange); with several accounts a
    row of square tiles carrying the same information, the clicked tile
    (selection-blue frame) driving the mail view;
  - the **mail view** (`UltraMailMailView`): an `UltraCanvasSplitPane` with an
    "Inbox" group box holding the selected account's inbox as an
    `UltraCanvasColumnsTreeView` (From · Subject · Date, `●` unread, `↩`
    waiting for reply, counts in the caption) and a "Message" group box holding
    the `UltraMailMessagePreview` (subject, from, to, date, Reply, the body —
    HTML through HTMLReader / CSSLayout, plain text in a read-only text area —
    and the attachment strip). The preview is the reading view's pane, moved
    into its own class; `UltraMailReadingView`, `UltraMailToolbox` and
    `UltraMailInfoTileBar` are removed.
- **Reload email** syncs every account immediately when the IMAP plug-in is
  loaded (the button reads "Reloading…" until the last sync returns) and
  re-reads the store either way.
- **Engine: `GetAccountStatus` splits unread into today / before today** and
  carries the account's email (`AccountStatus::unreadToday`, `unreadOlder`,
  `email`); an optional `todayStart` argument pins local midnight for tests.
- **UltraMail has an app icon** (`media/appicon/UltraMail.svg`): the envelope on
  the selection blue. It is the start-page logo and the window icon.
- Not used: `UltraCanvasTableView` does not compile in this tree (it is unused
  by every other target); the inbox list is a `UltraCanvasColumnsTreeView`.

#### 2026-08-31 *0.1.0*
- **UltraMail keeps its own changelog from here.** Everything up to and
  including this version shipped as part of a framework release and is recorded
  in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) — nothing
  was rewritten or moved, so that history stays where it was published. From
  now on a change to the mail client (`Apps/UltraMail`) is described here and
  carries this file's version, and UltraMail no longer moves when the framework
  releases.
- A framework change UltraMail needs still belongs in the framework changelog.
  Cross-reference it from here when a release depends on it; never describe one
  change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->
