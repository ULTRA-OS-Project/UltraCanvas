# UltraAuthenticator

## Overview

UltraAuthenticator generates the six- or eight-digit sign-in codes (TOTP and
HOTP, the same codes Google Authenticator, Aegis and 2FAS produce) for
accounts you enrol by scanning a QR code or typing a setup key. It ships as
`Apps/UltraAuthenticator`, is built from UltraCanvas elements, works fully
offline, and keeps every account in one encrypted file that only your master
password opens.

This page is for the person using it. It says what the app protects, how,
and — at least as important — what it cannot protect against, so that nobody
relies on it for something it does not do. The engineering behind each
statement is in the
[feasibility investigation](UltraAuthenticator-Investigation.md); the
cryptography is [UltraCrypt](../Modules/UltraCrypt/README.md).

- Version: its own, from the first line of
  [`Docs/UltraAuthenticator/CHANGELOG.md`](CHANGELOG.md). `--version`
  prints it.
- Files: `accounts.vault` and `settings.ini` under
  `$XDG_DATA_HOME/UltraAuthenticator/` when `$XDG_DATA_HOME` is set, else
  `%APPDATA%\UltraAuthenticator\` on Windows,
  `~/Library/Application Support/UltraAuthenticator/` on macOS and
  `~/.local/share/UltraAuthenticator/` elsewhere (the framework's rule,
  `UltraCanvasDataFolder.h`; up to 0.2.6 macOS and a Windows profile with
  `HOME` set used `~/.local/share`, and the first start of a newer version
  moves that folder into place, whole). `--vault PATH` uses another vault
  file; its settings live beside it.

## The window

- **The band at the top** names the app and how many accounts it holds, with
  *Recovery* (below), *Settings* (the sliders) and **Lock** at its right.
- **Under it**, the ways to add an account — **Scan QR code**, then *Enter
  key* — and after them, in a second line where the window is too narrow for
  both, what acts on the whole vault: *Password…* (change the master
  password), *Back up…* and *Restore…*.
- **One card per account**: a coloured circle with the service's first
  letter — in the service's own brand colour for about eighty well-known
  services (the colour only: their logos are trademarks and are not shown;
  Google's is a blue G on white, as Google shows it),
  otherwise a colour picked from the name, so a service keeps its colour — the
  service and account name, and the current code in large digits. A ring
  beside it empties as the code's 30 seconds run out, with the seconds left
  in its centre; it turns amber at 10 and red at 5. A counter-based (HOTP)
  card has a *Next code* button instead. The copy button right after the
  code puts it on the clipboard (see *Copying a code* below). The pencil
  (*Edit*), the eye (*Show key*) and the bin (*Remove*) are the card's
  actions; hover over one for its name.
- **The line at the foot** reports what the last action did, or what went
  wrong.
- **Light or dark** as the desktop is, or as *Settings > Theme* says for
  UltraAuthenticator alone; an open window changes at once. A dark or a
  high-contrast look takes the framework theme's colours (`Theme.h`).

- **In your language.** Every text - the window, the dialogs, what is wrong
  with a code, a file or a password - is shown in the language ULTRA OS is
  set to, in thirty of them; the buttons and the dialogs are as large as their
  texts need.

## What the secret is

When a service shows you a QR code to enrol, the QR contains a **seed**: a
random key the service also keeps. Every code the app ever shows is computed
from that seed and the current time (or, for HOTP, a counter). That makes the
seed *the second factor itself*: anyone who copies it once can produce your
codes forever, without your phone, your password or your machine. Everything
below follows from treating the seed as the thing to protect, not the codes.

## How the app protects it

**On disk.** All accounts sit in one file, encrypted with
XChaCha20-Poly1305. The key is derived from your master password with
Argon2id, whose cost parameters and salt are stored in the file header — and
the header is authenticated along with the data, so a downgraded cost
parameter or an edited header is detected, not obeyed. The file is written
with owner-only permissions (`0600`) and replaced atomically, so a crash
mid-save leaves the previous vault, never a half-written one. Nothing about
the accounts — not the seeds, not the names, not the services — is readable
without the password; the file is one opaque block.

A wrong password and a tampered file are reported with the *same* message,
on purpose. Telling them apart would tell an attacker which of the two they
had achieved.

**There is no unprotected mode.** The app refuses to start without a crypto
backend and refuses to open a vault without a password. It never falls back
to storing seeds in the clear. When the vault is first created the password
is asked for twice and the two must match, because a typo in the one password
that cannot be recovered would otherwise become it; a strength bar under the
field shows what the vault will rest on while it is still cheap to change.

**In memory.** A seed is read out of the vault, used to compute one code, and
wiped, inside a single call; it does not sit in memory while the window is
open. Secrets live in buffers that are zeroed on release and, where the
platform allows, locked against being paged to swap. The window that shows
codes never holds a seed at all, with one deliberate exception (*Show key*,
below).

**Locking.** The vault locks — every code disappears from the screen and the
decrypted vault is dropped from memory — when you press **Lock**, after a
period without input to the window (5 minutes by default, or never; see
*Settings*), and when the window is minimised. The lock screen accepts only
the master password, *Forgot password* (*Recovery*, below) or *Quit*; it
cannot be closed or escaped. After three
wrong passwords each further attempt waits twice as long as the last, up to
five minutes, and the wait is enforced by the vault code, not by the
dialog. The same screen, with the same back-off, is what opens the app: a
mistyped password at launch is retried there, not punished with a restart.

**Showing a code only on request.** *Settings → Hide codes until a card is
clicked* replaces every code with dots; clicking a card shows its code for
15 seconds. Hidden cards are not even computed. This is for working where
someone may be looking over your shoulder.

**Copying a code.** The copy button beside a code puts that code on the
clipboard, and the button shows a tick for a moment. The app takes it off
the clipboard again **30 seconds later** — one time step, after which the
code is no longer valid anyway — and at once when the app locks or closes;
in each case only if the clipboard still holds that code, so something you
copied since is never touched. The copy is marked as a secret (the marker
KDE, Windows and macOS clipboard histories honour, as does UltraClipboard),
so those histories do not keep it. With *Hide codes* on, copying works
without showing the code. On a counter-based (HOTP) card it copies the code
*Next code* last produced and never spends a new one. The setup key is never
offered for copying.

**Getting a seed back out.** Moving to a new phone means reading the seed
again, and an app that could never do that would push people into keeping
the original QR code in a photo album — far worse than this vault. So *Show
key* (the eye on a card) exists, and it is fenced: it asks for the master password again even
though the vault is open, shows the key and the `otpauth://` URI as text on
screen only, renders no QR code and writes nothing to disk, and wipes its
own widgets when closed.

**Backups.** *Back up…* writes every account to one encrypted file, sealed
with a passphrase that **must differ from the master password** — a backup
is the file most likely to reach a USB stick or a cloud folder, and one that
opened with your device password would make finding it as good as having
the machine. Export asks for the master password first. *Restore…* never
overwrites: an account already in the vault is kept and reported as skipped,
because a restore that replaced a re-enrolled seed or a newer HOTP counter
would destroy a working second factor.

**Untrusted input.** Scanned QR codes and typed keys go through the same
strict parser; a malformed seed is refused rather than silently turned into
a different one. Camera frames are decoded in memory and never written to
disk as images, and so is a capture of the screen when you read the code
off a browser window: no screenshot is saved. An image file you open is
only read; it is not copied and not added to your recent files. Delete it
once the account is in, because that file *is* the seed.

## What it does not protect against

Be clear-eyed about these. None of them is a defect the app can fix on its
own; each is stated here so the app is not credited with more than it does.

- **Anyone who can see your screen.** Under X11, any program running in
  your session can capture window contents and read keystrokes. Codes are
  visible for up to 30 seconds while shown; the setup key is visible for as
  long as *Show key* is open. Screenshot tools, screen recorders and malware
  in the same session see what you see. Prefer Wayland or a native ULTRA OS
  build, keep *Show key* open only as long as the other device needs, and
  use *Hide codes* on a shared screen.
- **Programs reading the clipboard.** For the 30 seconds a copied code is
  on the clipboard, any program in your session can read it, and a
  clipboard history that ignores the secret marker keeps it after the app
  has cleared the clipboard. A code is only good for its 30 seconds and
  only together with your password, which is why copying it is offered at
  all; the setup key never is.
- **Other programs running as you.** On a standard Linux host, a process
  running under your user account can read your files and, unless the
  kernel restricts `ptrace`, your programs' memory. The encryption defends
  the vault file against theft, backups and disk forensics; it does **not**
  defeat malware already running as you while the vault is unlocked. That
  needs the per-application isolation ULTRA OS is built for, which this app
  is designed to take advantage of but cannot provide by itself.
- **A compromised machine in general.** A keylogger captures the master
  password. A modified copy of the app can do anything. Verify the build you
  run.
- **Phishing.** A one-time code typed into a fake sign-in page is relayed
  to the real one in seconds. Time-based codes do not resist this; only
  phishing-resistant methods (hardware keys, passkeys) do. Check the address
  bar before you type a code.
- **A lost master password, without Recovery.** The password is not stored
  anywhere. Unless *Recovery* was turned on (below), without it the vault is
  unreadable — by you and by everyone else. Keep a backup (encrypted, with
  its own passphrase) somewhere safe.
- **Someone with your vault file *and* your mailbox.** With Recovery kept
  with your UltraAccount, the vault file plus a code mailed to the account's
  address opens the vault. That is the trade Recovery makes; the account
  tells you by mail every time a recovery key is released, and *Remove* in UltraAccount, or *Turn off*
  here, withdraws it. The same goes for the vault file plus the paper with
  the recovery code.
- **A wrong clock.** Time-based codes are computed from the system clock. If
  the clock is minutes off, every code is rejected by the service and the
  app cannot tell. Keep the system time synchronised.
- **Text you type into a password field.** The framework's text field keeps
  its own copy of what was typed until it is cleared; the app clears its
  fields after every use, but that copy is the widget's, not the app's.

## Recovery from a forgotten master password

*Recovery*, in the top band, gives the vault a second way in for the day the
master password is gone. Turning it on asks for the master password, then:

- draws a random **recovery key** in two halves: one is kept in the vault
  file's header, the other leaves the vault;
- with *Keep the recovery key with my UltraAccount* (offered when the
  UltraAccount app is signed in on this machine - signing in is done there,
  in the browser, not in this dialog), that other half is left with your
  [UltraAccount](../UltraAccount/README.md), which releases it only for a
  code sent to the account's verified email;
- and shows that half once as a **recovery code** - thirteen groups of four
  letters and digits - to write down and keep away from the computer. It
  works without the account and without a network.

On the lock screen, **Forgot password** opens the recovery: choose where the
code goes (the masked address is shown), type the code - or the
recovery code - and a new master password, twice. The vault opens with it.

What holds it together: neither half opens anything alone. The account
service never sees the vault file, and the file never holds the service's
half, so a stolen file is no more use than before, and neither is a breach
of the service. A recovery **spends** the key - the slot is removed from the
vault and, when this machine is signed in to the account, the account's copy
too - so turn Recovery on again afterwards. *Renew* replaces the key (and
the recovery code); *Turn off* removes it. Changing the master password
keeps Recovery as it is.

How the vault carries it: since container version 2 the accounts are
sealed with a random data key, and the header holds that key twice - sealed
with the key derived from the master password, and sealed with the recovery
key (HKDF-SHA-256 over both halves) - plus where the account half is kept:
the service and the recovery key's id. Those two are readable without the
password, because the person who forgot it needs them; every byte of the
header is authenticated with the accounts. A version 1 vault (up to 0.2)
still opens and becomes version 2 at its first write.

## Settings

Three options, in *Settings…*, kept in `settings.ini` beside the vault. The
file is plain `key = value` text and contains nothing secret; hand-edited
values are clamped, never trusted.

| Setting | Default | Meaning |
|---|---|---|
| Lock after no input for | 5 minutes | Lock when the window has had no mouse or keyboard input for this long. *Never* disables it; the Lock button and the minimise lock still work. |
| Lock when the window is minimised | on | Lock the moment the window is minimised, so nothing is on the cards when it comes back. |
| Hide codes until a card is clicked | off | Show dots instead of codes; a click shows one code for 15 seconds. |

## Everyday advice

- Enrol by scanning where you can: with the camera, from the screen when
  the code is in a browser window on the same machine, or from an image.
  Typing a 32-character key is the fallback.
- Take a backup after enrolling anything important, with a passphrase you
  will still know in a year. Keep it off cloud folders unless you accept
  that the passphrase is then the only thing protecting it.
- Use *Show key* only to enrol another device, and close it as soon as that
  device shows the same code.
- Lock the app when you leave the desk. The button is at the top right for
  exactly that moment.

## Building and testing

`Apps/UltraAuthenticator` builds three targets: `UltraAuthenticatorCore`
(vault, accounts, backup, settings, the wait after wrong passwords; no GUI),
`UltraAuthenticatorUi` (the window and its dialogs) and the program, which is
`main.cpp` alone. The dialogs lay themselves out with `FormDialog.h`: columns
and rows, buttons as wide as their text (`Theme::FitToLabel`), and a dialog
that is as tall as what it holds. A new text goes through `Tr`, whole
sentences with `{0}` for what is filled in, and into every language.

`-DBUILD_TESTS=ON` adds `UltraAuthenticatorStoreTests`,
`UltraAuthenticatorExportTests`, `UltraAuthenticatorAccountTests`,
`UltraAuthenticatorLockTests` and `UltraAuthenticatorBrandColorTests`, which
need no display, and `UltraAuthenticatorWindowTest`, which opens the window
and every dialog in every language and fails on a text that is cut off, on two
elements that overlap, and on a text that is still English in German. Two
variables help while working on a page:

```bash
AUTHENTICATOR_TEST_LANGUAGES="de el" AUTHENTICATOR_TEST_SHOTS=/tmp/shots \
    xvfb-run -a -s "-screen 0 1280x800x24" ./UltraAuthenticatorWindowTest
```

The first names the languages to look at, the second a folder for a picture
of each page (ImageMagick's `import` takes them).
