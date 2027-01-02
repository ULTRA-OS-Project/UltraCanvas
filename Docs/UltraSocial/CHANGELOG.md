#### 2027-01-02 *0.2.8*
- **UltraSocial speaks the system's language**: the start page, the compose
  view, the account form with its hints for each network, the post-later
  dialog, the Settings dialog, and what a failed sign-in or post says. The
  texts are translated in all 31 languages (machine drafts, not yet read by a
  native speaker).
- **Dates and times are written as the person writes them** in *Recent posts*
  and *Scheduled*, and a size limit as well.
- **A warning names the network by its name** ("Facebook Page", no longer
  "facebook"), and a lost connection is explained in plain words instead of the
  network library's English.

#### 2027-01-01 *0.2.7*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.2.6*
- **Any picture, drawing or 3D model in a post.** *Add image...* offered PNG, JPEG, GIF and WebP only. It now offers everything FileLoader makes a picture of. What the networks do not take is attached as a PNG or JPEG made of it, within Bluesky's 1 MB, and kept in the data folder (`pictures/`) as long as a scheduled post needs it.

#### 2026-12-13 *0.2.5*
- **A dark look.** Under a dark desktop, or with Settings > Display > Theme
  set to Dark, UltraSocial kept its near-white window and white cards, and
  its dialogs were dark with white fields, white buttons and headings in
  dark ink. The start page, the compose view (cards, the text area, the
  account rows with their counters, the status pills, the media chips, the
  queue), the add-account form, Settings and the Post later dialog now take
  the theme's colours under a dark look, and everything changes at once when
  the look does - also the Settings dialog in which Theme is being chosen.
  Picking a Theme no longer turns the secondary and muted texts black. The
  light look is unchanged.

#### 2026-12-12 *0.2.4*
- **A theme of its own: System, Light or Dark.** Display > Theme in the Settings dialog. System follows the desktop, Light and Dark hold for UltraSocial alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-14 *0.2.3*
- **Discord.** UltraSocial posts to a Discord channel through a channel
  webhook: create one under the channel's settings → Integrations → Webhooks
  and paste its URL into *Add social account* → *Discord channel*. Nothing
  else to sign in or register - the webhook is checked when it is added, and
  a deleted one is reported as Discord's *Unknown Webhook*. Text (up to 2,000
  characters) and up to ten images, with their alt text, go out as one
  message, and Recent posts links to it. Posts show the webhook's name and
  avatar: Discord allows no posting as a user
  (`engine/connectors/UltraSocialDiscordConnector.h`).
- **Sign-in setup comes set as standard, and is changed in Settings.** The
  add-account form asked for the same setup data with every account: the
  Mastodon instance and Bluesky server, and the app registration Reddit, X
  and LinkedIn sign in through (client id, and LinkedIn's client secret).
  These are now Settings, shared by every account: standard values are built
  in (`mastodon.social`, `bsky.social`; a build can ship its own app
  registrations with `-DULTRASOCIAL_REDDIT_CLIENT_ID=…`,
  `ULTRASOCIAL_X_CLIENT_ID`, `ULTRASOCIAL_LINKEDIN_CLIENT_ID` and
  `ULTRASOCIAL_LINKEDIN_CLIENT_SECRET`), and a **gear in the top-right
  corner of the start page** - and in the compose toolbar once an account
  exists - opens a Settings dialog to change them, with *Reset to standard*.
  The add-account form drops the client-id fields for a network whose
  registration is set, leaves the server empty to use the default it shows,
  and asks for a client id only while Settings have none - once: the id from
  a successful sign-in is kept in Settings. Settings are kept in the
  credential vault, as LinkedIn's client secret is a secret
  (`engine/UltraSocialSettings.h`, `ui/UltraSocialSettingsDialog.h`).

#### 2026-10-12 *0.2.2*
- **One UltraSocial at a time.** Starting UltraSocial while it is already running brings
  the open window forward (restored if minimised; an open dialog comes forward
  with it) instead of opening a second copy. Two starts at the same moment
  cannot both stay, and a copy that does not answer is reported with
  *"UltraSocial is already running"*. Command-line modes are unaffected.
  Framework: `UltraCanvasSingleInstance` (framework changelog: `instance-lock`).

#### 2026-10-07 *0.2.1*
- **An attachment in a folder outside the Windows code page is found.** The
  composer checked each attachment's size with its `std::string` path handed
  straight to `fs::file_size`, which Windows converts in its ANSI code page;
  it goes through `PathFromUtf8` now (found by the path check's member
  lookup, framework changelog).

#### 2026-10-07 *0.2.0*
- **UltraSocial looks like UltraMail.** The window was a column of default
  controls at fixed positions on a grey page. It now uses UltraMail's
  near-white page, white cards, blue primary button and type scale
  (`ui/UltraSocialTheme.h`, a copy of UltraMail's values), and its cards
  follow the window as it is resized.
- **A start page while no account is connected**, as in UltraMail: the app
  icon, "UltraSocial", one line on what it does and an "Add social account"
  button, centred, with the seven networks it can post to underneath. The
  compose view appears once the first account exists.
- **The compose view in cards.** A toolbar with the logo and "Add account";
  "New post" (a framed text area with a placeholder, the character count,
  the adaptation warnings in orange, image chips, then Post later… and the
  blue Post button with icons); "Post to" (the network's initial in its own
  colour beside each account, a checkbox and a counter pill that turns
  orange over that network's limit, the network named in the tooltip);
  "Scheduled" (one row per queued post with the time, a "retry n" pill
  whose tooltip says why the last try failed, and a Cancel button); and
  "Recent posts" (Posted / Failed, the account, an excerpt or the error, the
  time or day, and an Open button for the post's link).
- **An app icon**: three people in three colours - pink, blue and amber -
  inside a circle with a cyan-to-violet ring (`media/appicon/UltraSocial.svg`
  and its 256 px PNG). It is the window and taskbar icon, the start page and
  toolbar logo, embedded in the Windows `.exe`, and installed with the new
  `UltraSocial.desktop` entry on Linux. New button glyphs
  `media/icons/user-plus.svg` and `media/icons/send.svg`.
- **The data lives in the platform's application data folder.** UltraSocial
  looked only at `XDG_DATA_HOME` and `HOME`, and Windows sets neither, so the
  database and the credential vault went to `UltraSocial` in whatever folder
  the app was started from - accounts seemed to vanish when it was started
  from somewhere else - and on macOS they went to `~/.local/share`. The
  folder is now `%APPDATA%\UltraSocial` on Windows,
  `~/Library/Application Support/UltraSocial` on macOS and, unchanged,
  `$XDG_DATA_HOME/UltraSocial` or `~/.local/share/UltraSocial` elsewhere
  (`$XDG_DATA_HOME` still wins everywhere, as in UltraMail). The variables are
  read as UTF-8, so a profile folder named in any script works. On the first
  start a folder an earlier version left in one of those places is moved
  there whole, vault included, and the vault opens as before; outside Windows
  the folder is now readable by its owner alone. Logins stay where they were:
  in UltraVault (the device-key vault, `vault/ultrasocial.vault`), never in the
  database.
- **The database is called `ultrasocial.db`.** `social.db` said too little
  next to other applications' files; an existing one is renamed on the first
  start, with any SQLite journal beside it.
- **Reddit, X and LinkedIn accounts can be added.** The account wizard asked
  for the app's client id but never passed it to the sign-in, so all three
  stopped at "sign-in needs your app's client id" however the form was
  filled in.
- **The wizard's hint is readable.** The per-network instructions sat in a
  grid row that cut them to one line from the middle of the text; they are
  in a tinted box under the fields now, as tall as the text. Captions,
  inputs and buttons use the theme (primary Connect, secondary Cancel), as
  does the "Post later" dialog.
- **A recent post's excerpt is cut on a character**, not on a byte: the
  history strip took the first 60 bytes of the text, which could split an
  emoji or an accented letter and leave invalid UTF-8 on screen.

#### 2026-10-04 *0.1.4*
- **The credential-vault warning says why the vault did not open** - "this
  build has no encryption library (UltraCrypt was built without libsodium)",
  a folder that cannot be written, or a vault made with a master password -
  instead of only that it did not (framework changelog:
  `DeviceKeyVault::DescribeUnlockStatus`).

#### 2026-09-28 *0.1.3*
- **The version is in the window title** — `UltraSocial 0.1.3` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`).

#### 2026-09-22 *0.1.2*
- **Account credentials are encrypted at rest.** UltraSocial's vault was a copy
  of UltraMail's original 0.1 format — secrets XOR-ed against a `vault.key`
  beside them, "better than plaintext" — and it stayed there when UltraMail
  moved to UltraVault. It is now a profile of the framework's
  `UltraVault::DeviceKeyVault` (framework 0.9.23): `ultrasocial.vault`,
  Argon2id-derived key and XChaCha20-Poly1305 via UltraCrypt, unlocked at
  start-up by a random passphrase in owner-only `device.key` so nothing
  prompts. An existing `vault.key` + `creds.dat` is carried into the new vault
  on the first start and the weak files are removed. Keys are
  `social.ultrasocial.<accountId>`. When the vault cannot be opened (a build
  without libsodium) the app says so on stderr and a sign-in reports that the
  credentials could not be saved, instead of writing them weakly.
  `UltraSocialCredentialVault.cpp` is gone; the header names the profile.
- The engine tests unlock the vault first and cover the migration of the old
  format (`Tests/UltraSocial/test_store_vault.cpp`).

#### 2026-09-22 *0.1.1*
- **The account wizard's captions size themselves to the network's wording.**
  The form was a flex container per field with every caption pinned to 120 px,
  and the captions are rewritten each time the network dropdown changes -
  "Access token" becomes "Page access token" becomes "(not used)" - so that one
  width had to be wide enough for the longest wording of all seven networks and
  would cut off the first one to grow past it. The form is a
  `UltraCanvasFormLayout` grid now: the caption column measures its own text and
  follows the wording, every input starts where that column ends, and the grid
  is `flex-shrink: 0` and does not scroll, so a field can no longer be squeezed
  below the input inside it and raise a scrollbar pair across its own caption -
  the defect fixed in UltraCloud's add-account dialog in framework 0.9.20, which
  this wizard was one short dialog away from showing too.
- **A field the network has no use for leaves the form.** Every network was
  shown all four fields, and the ones it does not take were captioned
  "(not used)" over an input that did nothing - two of them for Mastodon and
  for X. An empty caption in the per-network table now means "no such field",
  and the row drops out of the grid entirely (`display: none`, so no gap is
  left where it was). Its input is emptied on the way out, which is not
  tidiness: a Bluesky app password typed before switching to Reddit was still
  in the box at submit time and would have been sent as Reddit's secret -
  visibly wrong before, invisibly wrong once the row was hidden.

#### 2026-08-31 *0.1.0*
- **UltraSocial keeps its own changelog from here.** Everything up to and
  including this version shipped as part of a framework release and is recorded
  in [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) — nothing
  was rewritten or moved, so that history stays where it was published. From
  now on a change to the social-posting client (`Apps/UltraSocial`) is
  described here and carries this file's version, and UltraSocial no longer
  moves when the framework releases.
- A framework change UltraSocial needs still belongs in the framework
  changelog. Cross-reference it from here when a release depends on it; never
  describe one change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->
