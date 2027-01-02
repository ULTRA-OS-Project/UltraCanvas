#### 2027-01-01 *0.1.12*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.1.11*
- **The fields are readable in a dark look.** The fields of *Create password
  vault*, *New password*, the search and the master-password dialogs stayed
  white, with white text in them. They are dark now, with a border that shows,
  as are the notes; the buttons' and the badges' text reads on their colour,
  and the key and the open folder in the group list are light.
- **An open window follows the look.** After the *Theme* button, or a change of
  the desktop's look, the window's texts kept the earlier colours, unreadable
  on the new ground, until the next start.
- The password's strength stands beside its bar in words ("Good", "Strong"),
  and the introductions of *Create password vault* and *Export* are no longer
  cut off.
- ***Show* works in every language.** On a password's card, *Show* did nothing
  unless UltraPassword ran in English: the password stayed masked. It shows the
  password now, becomes *Hide*, and masks it again.
- **UltraPassword speaks the language it is set to throughout.** Captions such
  as "Vault name", "User name" and "Confirm", the ways to sign in with their
  reasons, the ratings ("Weak" to "Very Strong"), the questions before
  deleting, the messages in the status line and what went wrong with a vault or
  a CSV file were always English. They are translated into all 29 languages.
- Longer languages fit. The captions of a card and of the dialogs are as wide
  as they need; the toolbar goes into a second line where one is too short (in
  Greek *Lock*, and *Copy* and *Delete* on the cards, were outside the window,
  and in German the search field was too narrow to type in); and in *Export*
  each choice's explanation stands whole under its button - the warning that a
  plain CSV is not encrypted lost its first words in some languages.

#### 2026-12-29 *0.1.10*
- **Groups and passwords with an accent are with their letter.** "Übersetzer" stood
  after "Zoom"; both lists are now in the order of the interface's language.
- **The search ignores capitals in every script, and accents may be left out**:
  "über" and "uber" both find "Übersetzer".

#### 2026-12-25 *0.1.9*
- **Scripts of other applications stay out.** UltraScripts can control the
  UltraCanvas applications whose user allows it; UltraPassword, whose window shows
  secrets, does not ask and does not answer them.

#### 2026-12-12 *0.1.8*
- **A theme of its own: System, Light or Dark.** A Theme button in the toolbar opens the choice. System follows the desktop, Light and Dark hold for UltraPassword alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-26 *0.1.7*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-15 *0.1.6*
- **The vault tree no longer jumps back to its first row when it is rebuilt.**
  Every change - a rename, a move, an entry added or deleted, a group opened -
  lists the tree again from the vault, and the view fell back to the top each
  time, however far down the user had scrolled. The rebuild now holds the view
  (the framework's `TreeRebuildScope`): the scroll position comes back as it
  was and the selected row keeps its place on screen. The rows that were open
  are restored as before.

#### 2026-11-12 *0.1.5*
- **The desktop's look, and every text translatable.** UltraPassword is
  light or dark as the desktop is - or as *Look* on UOS-Settings' Appearance
  page says - in the desktop's font and size: the colours and text sizes of
  `ui/Theme.h` are the framework theme's roles now, read when a window is
  built. Every text the windows and dialogs show goes through `Tr`, the
  sentences built from pieces rewritten with placeholders and plurals, and
  UltraPassword's own English set (`media/locale/en/UltraPassword.json`,
  over the Security base set) is extracted from them; UOS-Settings'
  Translations page edits it.

#### 2026-10-13 *0.1.4*
- **The vault lives in `~/Library/Application Support/UltraPassword` on
  macOS.** macOS was treated like Linux, so the default vault went to
  `~/.local/share/UltraPassword` - while UltraMail, UltraSocial and the
  desktop's clipboard history keep their data in Application Support, the
  place the platform means for it. The rule is now the framework's one rule
  (`UltraCanvasDataFolder.h`, shared with UltraMail, UltraAuthenticator,
  UltraSocial and EmailCleaner), which `core/VaultLocation.h` applies:
  `%APPDATA%\UltraPassword` on Windows,
  Application Support on macOS, `$XDG_DATA_HOME` or `~/.local/share`
  elsewhere, and `$XDG_DATA_HOME` wins everywhere when it is set. On the
  first start a vault folder an earlier version left in `~/.local/share` on
  macOS is moved into place whole and opens with its master password as
  before. `--vault PATH` is unaffected, as are Linux and Windows.

#### 2026-10-12 *0.1.3*
- **One UltraPassword at a time.** Starting UltraPassword while it is already
  running brings the open window forward (restored if minimised; an open
  dialog comes forward with it) instead of opening a second copy. Two starts
  at the same moment cannot both stay, and a copy that does not answer is
  reported with *"UltraPassword is already running"*. One copy per user
  whatever the vault: a second start with `--vault` brings the running copy
  forward, on the vault it already has open. Command-line modes (`--version`,
  `--help`) are unaffected. Framework: `UltraCanvasSingleInstance` (framework
  changelog: `instance-lock`).

#### 2026-10-06 *0.1.2*
- **A copied password stays out of clipboard histories.** It goes to the
  clipboard marked secret, so the ULTRA OS desktop's clipboard history,
  KDE's Klipper and Windows' `Win+V` history leave it out. Clearing the
  clipboard after 30 seconds emptied the clipboard, but not a history that
  had already recorded the password: the desktop's clipboard menu kept
  showing it. User names are copied as before (framework changelog:
  `clipboard-secret-hint`).

#### 2026-10-05 *0.1.1*
- **The vault is found in a Windows profile named in any script.** The
  default vault folder and the folder the open and save dialogs start in
  were read through the narrow `getenv` (`APPDATA`, `USERPROFILE`), which
  answers in the ANSI code page; for a user name outside it the vault was
  looked for in a folder that does not exist. Both are read with the
  framework's `GetEnvUtf8` now (framework changelog: `env-narrow`).

#### 2026-10-03 *0.1.0*
- **First release of UltraPassword, the password vault.** Passwords live in
  one encrypted file (`vault.upwvault`): Argon2id key derivation from the
  master password at 1 GiB / 4 passes by default (256 MiB optional), and
  XChaCha20-Poly1305 over the whole vault with the header — cost included —
  authenticated. No plaintext fallback, atomic owner-only writes, the key
  wiped on lock.
- **First run looks like UltraMail's**: a start page with the logo, the name
  and one "Create password vault" button that opens a short wizard (vault
  name, master password twice, a strength meter, the key-protection profile).
  An existing vault opens to the same page with a password field instead.
- **Groups in a tree.** The left pane is a tree of groups; a group holds
  sub-groups and passwords at the same time. The right pane shows a card per
  password in the selected group, or the search results.
- **Every card says how the site signs you in** — password only, password
  plus an authenticator app / SMS / e-mail code / security key, passkey,
  passkey with a password fallback, single sign-on (with the provider) or an
  e-mail link — with a security rating from Weak to Very strong and one
  sentence on why.
- **Export is the vault file itself**: *Export vault…* writes a copy that
  opens with the master password, or under a separate export password.
  *Import…* reads such a file, or a CSV from Chrome, Edge, Firefox or
  Bitwarden, into a new group. A plain CSV export exists for moving to
  another manager and asks for confirmation first.
- Password generator (OS CSPRNG, every character class, no look-alikes),
  copy to the clipboard with automatic clearing after 30 seconds, auto-lock
  after 5 minutes without input and on minimise, and a growing wait after
  repeated wrong master passwords.
