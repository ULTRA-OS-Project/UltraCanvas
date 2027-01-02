#### 2027-01-01 *0.2.17*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.2.16*
- **UltraAuthenticator has a dark look.** Its own colours were made for a white
  window: on a dark desktop the heading and what is typed in *Choose a master
  password* could hardly be seen, and neither could the other dialogs' texts.
  Under a dark or a high-contrast look every colour is the theme's now - the
  window, the cards, the fields, the buttons, the codes and the countdown; the
  light look is as it was. The window follows a change of the look while it is
  open.
- **Settings:** the *Theme* choice stands in its row; it was drawn over the
  first heading.
- *Choose a master password*, *Change password* and *Scan QR code* are a little
  larger, so their introductions and the password advice are no longer cut off.
- **UltraAuthenticator speaks the language it is set to throughout.** Only a
  few texts were translated: *Choose a master password*, *Scan QR code*,
  *Lock* and nearly every dialog, hint and message were English in all other
  languages. The window, the dialogs, and what is wrong with a setup key, a
  QR code, a backup or the vault are translated into all 29 languages.
- **Longer languages fit.** The text of *Recovery* ran into the settings icon
  in German. Every button is as wide as its text now, the toolbar goes into a
  second line where one is too short, and each dialog grows with what it says,
  an error of two lines included.
- The number of accounts, codes and minutes is said in the right form in every
  language ("1 account", "2 accounts").
- **Scan QR code no longer ends the program now and then on a computer whose
  camera cannot be opened.** The camera reports its failure on a thread of its
  own, and the dialog changed its status line from there. It says so in the
  person's language now, not in the camera system's English words, and a
  camera the person refused is reported as refused.

#### 2026-12-25 *0.2.15*
- **Scripts of other applications stay out.** UltraScripts can control the
  UltraCanvas applications whose user allows it; UltraAuthenticator, whose window shows
  secrets, does not ask and does not answer them.

#### 2026-12-12 *0.2.14*
- **A theme of its own: System, Light or Dark.** A Theme row under Display in Settings. System follows the desktop, Light and Dark hold for UltraAuthenticator alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-02 *0.2.13*
- **Recovery uses the machine's UltraAccount sign-in.** The account moved to
  the UltraStore portal (`Docs/UltraAccount/CHANGELOG.md`, 0.2.0), where
  signing in is the browser's, so the *Recovery* dialog no longer asks for
  the account's email, password and authenticator code: it says who is
  signed in with the UltraAccount app, or to sign in there first, and *Keep
  the recovery key with my UltraAccount* is offered when someone is.
  Turning recovery on and off and removing the account's copy after a
  recovery take the shared session (`UltraAccount::CurrentSession()`,
  renewed when it has run out).
  - **A code goes to the account's email only**: the portal has no phone
    numbers, so the texted code (UltraAccount Plus) is gone from the texts.
  - **A recovery key left with the earlier account service is not in the
    portal.** *Forgot password* then finds no key at the account; the
    printed recovery code opens the vault as before. Turn *Recovery* off and
    on again to leave a new key with the account.
  - The two changed texts in all 29 languages (machine drafts, reviewed
    by -).

#### 2026-11-26 *0.2.12*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-22 *0.2.11*
- **Recovery from a forgotten master password.** *Recovery* in the top band
  turns it on: the vault gets a second way in, a recovery key in two halves -
  one kept in the vault file, the other left with your **UltraAccount**
  (`Apps/UltraAccount`) and shown once as a **recovery code** to write down.
  On the lock screen, **Forgot password** sends a code to the account's
  verified email - or, with UltraAccount Plus, by text message to its
  verified phone - and with it, or with the recovery code, opens the vault
  and sets a new master password. Neither half opens anything alone: the
  account service never sees the vault file. A recovery spends the key, and
  the account's copy is removed; turn recovery on again afterwards.
  - Turning recovery on or off asks for the master password, like *Show key*.
  - Without an UltraAccount, the recovery code alone works, offline.
- **The vault file is container version 2**: the accounts are sealed with a
  random data key, which the master password - and the recovery key, when
  on - each seal in a slot of the header. Changing the master password
  rewrites only its slot. A version 1 vault still opens, and becomes version
  2 the first time it is written; 0.2 cannot open a version 2 vault.

#### 2026-10-24 *0.2.10*
- **The copy button sits right after the code on every platform.** Its place
  was worked out from a character width measured for one Linux font, so with
  another monospaced face - Consolas on Windows is narrower - it stood off
  from the digits, and after the dots of a hidden code it could crowd them.
  It is placed from the code label's own measurement now
  (`UltraCanvasLabel::GetNaturalTextWidth`, framework changelog:
  `label-natural-text-width`), and follows the text whenever it changes
  between digits, dots and the dashes before a counter-based card's first
  code.

#### 2026-10-23 *0.2.9*
- **Copy a code with one click, and it leaves the clipboard by itself.** A
  copy button right after each card's code puts it on the clipboard; the
  button shows a tick for a moment and the status line says how long the
  code stays valid. The app clears the clipboard again 30 seconds later
  (one time step) and at once when it locks or closes - each time only if
  the clipboard still holds that code, so anything copied since is left
  alone. The copy is marked secret (`ClipboardHint::Secret`: KDE's
  password-manager hint, Windows' clipboard-history exclusion, macOS'
  concealed type), so clipboard histories that honour the marker never
  record it.
  - With *Hide codes* on, the copy works without showing the code.
  - A counter-based (HOTP) card copies the code *Next code* last made and
    never spends a new one; before the first *Next code* it says so instead.
  - The setup key is still never offered for copying.
- **A redesigned main window.** A white band at the top carries the logo,
  the app's name and how many accounts it holds, with Settings and Lock at
  its right; under it, *Scan QR code* (the main action, in the accent
  colour) and *Enter key*, and to the right, quieter, *Password…* (change
  the master password), *Back up…* and *Restore…* - each with an icon.
  What the last action did is reported in a status line at the foot of the
  window instead of between the buttons and the list.
- **Cards are easier to read at a glance.** Each is a rounded panel with a
  coloured monogram for the service, the code
  in large digits, and a ring that empties as the code's time step runs out,
  with the seconds left in its centre and the same green / amber / red as
  before (`UltraCanvasGaugeDiagramElement`, `CircularRing`). *Edit*, *Show
  key* and *Remove* are icon buttons with tooltips, so twenty accounts are
  no longer a wall of buttons; *Remove* turns red under the pointer. The
  empty list says how to add the first account.
- **A well-known service's monogram is in its own brand colour** - GitHub's
  near-black, Dropbox's blue, AWS's orange, and about eighty more
  (`BrandColors.h`). Only the colour and the first letter, never the logo,
  which is a trademark. The letter turns dark on a light brand colour
  (Snapchat's yellow, AWS's orange) so it stays readable. Google is the
  one shown the other way round, as its own blue G on a white circle. Any other service
  gets a colour picked from its name, the same one at every launch.
- **The dialogs match.** Every dialog's main button is the accent colour and
  the other is plain; text fields and drop-downs have rounded corners and
  the accent border while focused; the switches in Settings are the accent
  blue when on instead of the framework's green. *Add account* had kept the framework's
  default look, and is styled like the rest now.
- The icons are new, in `media/icons/authenticator/`; the colours, sizes and
  button styles stay in one place, `Theme.h`.

#### 2026-10-13 *0.2.8*
- **The vault lives in the platform's application data folder.** The default
  folder was `~/.local/share/UltraAuthenticator` wherever `HOME` was set -
  on macOS always, and on Windows even ahead of `%APPDATA%`, so a profile
  with `HOME` set kept its second factors in a folder no other application
  uses. It is `%APPDATA%\UltraAuthenticator` on Windows,
  `~/Library/Application Support/UltraAuthenticator` on macOS and
  `$XDG_DATA_HOME` or `~/.local/share` elsewhere now, `$XDG_DATA_HOME`
  winning everywhere when it is set: the framework's one rule
  (`UltraCanvasDataFolder.h`), shared with UltraMail, UltraPassword and
  UltraSocial, through the new `VaultLocation.h` in the core. On the first
  start a folder 0.2.6 left in `~/.local/share` on those platforms is moved
  into place whole - the vault opens with its password as before and
  `settings.ini` comes along. `--vault PATH` and Linux are unaffected.

#### 2026-10-12 *0.2.7*
- **One UltraAuthenticator at a time.** Starting UltraAuthenticator while it
  is already running brings the open window forward (restored if minimised;
  the unlock or new-vault dialog comes forward with it) instead of opening a
  second copy on the same vault. Two starts at the same moment cannot both
  stay, and a copy that does not answer is reported with *"UltraAuthenticator
  is already running"*. Command-line modes (`--help`, `--version`) are
  unaffected. Framework: `UltraCanvasSingleInstance` (framework changelog:
  `instance-lock`).

#### 2026-10-04 *0.2.6*
- **The owner-only permission is set on the store and export files in a
  folder named in any script.** `fs::permissions` on the temporary file was
  handed its UTF-8 path as a plain string, which Windows reads in the ANSI
  code page; in a folder the code page cannot spell, the permission was set
  on no file at all. It goes through `PathFromUtf8` now, like the rename
  beside it (framework changelog: `check_path_string` sees what a header
  declares).
- **The vault is found in a Windows profile named in any script.** Its
  folder came from the narrow `getenv("APPDATA")`, which answers in the ANSI
  code page, so for a user name outside it the vault was looked for in a
  folder that does not exist. It is read with the framework's `GetEnvUtf8`
  now (framework changelog: `env-narrow`).

#### 2026-09-30 *0.2.5*
- **A QR code can be read from an image file or from the screen.** The scan
  dialog has two buttons beside Cancel. *From image…* opens a picture — the
  QR the site offered to download, a photo copied off a phone — and decodes
  it; the file is read by the scanner only, never copied, thumbnailed or
  added to the recent-files list. *From screen* decodes whatever a browser
  window on this same machine is showing, which is the common desktop case:
  the enrolment page and the authenticator share one display and no camera
  can see either. The capture stays in memory (the framework's new
  `UltraCanvasDesktopShell::CaptureScreenImage`; the PNG-writing
  `CaptureScreen` would have put the seed in the Pictures folder) and is
  wiped as soon as it has been decoded. All three sources hand the URI to
  the same handler as before, so nothing bypasses the parser, and both new
  ones work when there is no camera or its access was refused — the status
  line now says so instead of sending the user to the setup key. A rejected
  code re-opens the camera only if one had opened in the first place.

#### 2026-09-29 *0.2.4*
- **Ctrl-C and SIGTERM exit in order.** The signal handler called
  `RequestExit()` (which logs and runs a callback) and then `std::exit`,
  running the static destructors under live threads. It now makes the one
  call a handler may, `UltraCanvasApplicationBase::RequestExitFromSignal()`,
  and the main loop turns it into the same shutdown as a closed window.

#### 2026-09-28 *0.2.3*
- **The version is in the window title** — `UltraAuthenticator 0.2.3` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`).

#### 2026-09-24 *0.2.2*
- **The start screens show the app's logo.** The first-launch password screen
  and the lock screen now open with the UltraAuthenticator logo, centred, and
  the name "UltraAuthenticator" in small type beneath it (`BrandHeader.h`), so
  the first password prompt is recognisably this app's.
  The lock screen is also the sign-in popup that appears after 5 minutes
  without input (or on minimise, or the Lock button), so it carries the logo
  in every case.
- **The password screens say what makes a password safe.** Under the new
  password on the first-launch screen and in *Change master password*, a
  checklist ticks off as it is typed: 12 or more characters, an uppercase
  letter, a lowercase letter, a number, a symbol (`PasswordAdvice.h`, built
  from the catalogue's `UltraCanvasPasswordRuleLegend`). It is advice only:
  Create and Change never check it, an unmet rule is a grey circle rather
  than a red cross, and the heading says "recommended, not required" - a
  long passphrase of plain words is a good password that fails half of them.
- **Smaller fine print.** The explanation under "Choose a master password"
  and the lock screen's reason line are set in the small size (11 pt), so
  they read as notes under the title rather than competing with it.
- **Password fields have an eye button.** Every master-password, backup
  passphrase and setup-key field can now show what was typed, through the
  framework's password reveal button — which is now on by default for every
  password input (framework changelog, TextInput 1.6.0).

#### 2026-09-23 *0.2.1*
- **The launch unlock is the lock screen.** Opening an existing vault used a
  separate password prompt that quit the app on a wrong password — a typo
  cost a restart, and a guesser paid nothing more than that. The window now
  comes up locked over the attached vault (`AccountStore::Attach`) and the
  same `LockScreenDialog` as after an idle or minimise lock unlocks it, with
  the same back-off: three wrong passwords are free, then the wait doubles.
  Nothing about the accounts is rendered before the password, as before.
- **A new vault asks for its password twice.** The first-launch prompt was
  the framework's one-line input dialog, which took the password once - so a
  typo there silently became the master password, the one that cannot be
  recovered, and the user found out at the next launch. `NewVaultDialog`
  now has a confirmation field that must match, a strength meter that
  follows the first field as it is typed (advice, not a gate), and Quit as
  the only other way out.

#### 2026-09-22 *0.2.0*
- **The vault locks itself.** A new **Lock** button, a lock after a period
  without input to the window (Settings → *Lock after no input for*, default
  5 minutes, or *Never*), and a lock when the window is minimised (on by
  default) all do the same thing: clear every card and drop the decrypted
  vault from memory, then show a lock screen that only the master password or
  *Quit* gets past. Wrong passwords are throttled — three are free, then each
  one doubles the wait, up to five minutes — and the throttle lives in the
  account store, so it holds whatever the UI does.
- **Codes can be hidden until clicked** (Settings → *Hide codes until a card
  is clicked*, off by default). A hidden card shows "••• •••"; a click shows
  its code for 15 seconds. Hidden cards are not even computed, so this also
  stops the once-a-second decryption of every seed.
- **Settings dialog and settings file.** The three options above are kept in
  `settings.ini` beside the vault, in plain `key = value` lines — nothing in
  it is secret. Hand-edited values are clamped, never trusted.
- `--version` now reports the version from this file instead of a hard-coded
  string.
- **A user-facing page**, [`README.md`](README.md): what the app protects
  and how, and — stated plainly — what it cannot protect against (screen
  capture under X11, other programs running as the same user, phishing, a
  lost master password, a wrong clock).
- Needs UltraCanvas 0.9.26 or later: the minimise lock relies on the
  framework's new `onWindowMinimize` / `onWindowRestore` notifications for
  window-manager-initiated minimises (see the framework changelog).
- The two gaps 0.1.1's README named — no auto-lock, `--version` printing a
  literal — are the ones closed above.

#### 2026-09-22 *0.1.1*
- **UltraAuthenticator has an app icon.** The uploaded artwork — the ULTRA
  wordmark in five code tiles — is `media/appicon/UltraAuthenticator.svg`, and
  `media/appicon/UltraAuthenticator.png` is its 256 px render. The Xara export
  was a page, not an icon: a 2:1 `viewBox` in pt, a Times New Roman
  declaration no glyph in the file uses, an empty `<defs>` and an SVG 1.1 DTD
  reference a parser may try to fetch off the network. The drawing is kept
  verbatim; only the root element was rewritten, onto a square canvas with the
  mark centred — `share/icons/hicolor/256x256/apps` means 256x256, and a
  landscape render is not that.
- **It is drawn everywhere the app is shown.** `main.cpp` hands the PNG to
  `SetDefaultWindowIcon` for the window and the taskbar entry that follows it;
  `UCAPP_ICON_PATH` names the same file as the core's fallback, so a window
  never comes up unbranded; `ultracanvas_embed_app_icon` builds the `.exe`
  icon Explorer and the Windows taskbar read off the binary itself. A
  freedesktop entry (`Apps/UltraAuthenticator/UltraAuthenticator.desktop`)
  puts the authenticator in the application menu, and the install rules place
  the PNG in `share/icons/hicolor/256x256/apps` and the SVG in
  `share/icons/hicolor/scalable/apps` so `Icon=UltraAuthenticator` resolves —
  the route UltraFiler takes to show an application's own icon. The app now
  takes the build's asset copy as a dependency, so the PNG is in its resources
  dir when it runs out of the build tree. The entry claims no `MimeType`: an
  `otpauth://` URI is pasted into the Add-account dialog, and making this the
  system's handler for secrets it cannot vet is not something a desktop file
  should do quietly.
- **The app has a README** (`Apps/UltraAuthenticator/README.md`), which every
  other application under `Apps/` had and this one did not. It maps the
  directory, says where the vault lives and what protects it, walks the two
  ways in (camera, typed key) and the three ways out (reveal, back up,
  restore), and — because the investigation (§3.6) asks for it in so many
  words — states plainly what the app does *not* defend against: a live
  same-user attacker, X11 screen and input capture, relay phishing, and a
  forgotten master password. The two real gaps are named rather than left to
  be discovered: there is no auto-lock, and `--version` prints a literal
  instead of the changelog's number.

#### 2026-08-31 *0.1.0*
- **UltraAuthenticator keeps its own changelog from here.** Everything up to
  and including this version shipped as part of a framework release and is
  recorded in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) —
  nothing was rewritten or moved, so that history stays where it was published.
  From now on a change to the TOTP/HOTP authenticator
  (`Apps/UltraAuthenticator`) is described here and carries this file's
  version, and UltraAuthenticator no longer moves when the framework releases.
- A framework change UltraAuthenticator needs still belongs in the framework
  changelog. Cross-reference it from here when a release depends on it; never
  describe one change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->
