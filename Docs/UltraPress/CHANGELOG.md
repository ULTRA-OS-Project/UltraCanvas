#### 2027-01-02 *0.8.23*
- **A lost connection is explained in the system's language** when publishing
  to a server or a cloud fails, no longer in the network library's English.

#### 2027-01-01 *0.8.22*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.8.21*
- **Any picture, drawing or 3D model for a page.** *Add file...* offered seven picture types. It now offers everything FileLoader makes a picture of, and a type browsers do not show (TIFF, HEIC, PSD, DXF, CorelDRAW, STL ...) comes into the media folder as a PNG or JPEG made of it. Outside *Pick...*, where the file may be meant for the downloads, UltraPress asks first.

#### 2026-12-31 *0.8.20*
- **A post's structured data names its author, picture and last change.** The `Article` had a title, a date and an address only. It now carries the author, the
  publisher, the social card's picture (or the first in the post), `dateModified`, the description and the language.
  - A post has an **Author**, in the property pane and as `author` in its file; the name stands under the post's title too. Without one the site's owner is
    named, as an organisation.
  - A page or post that is saved with a change keeps the day of it (`modified`), and the sitemap's `lastmod` says it.
  - The WordPress import takes both from the export: the author by the name readers see, not the sign-in name.

#### 2026-12-31 *0.8.19*
- The scrollbars follow the width chosen in UOS-Settings.

#### 2026-12-17 *0.8.18*
- **The editor opens where the start window is.** A site chosen in the start
  window opened the editor on the primary monitor (Windows, macOS) even when
  the start window had been moved to another; it now opens on the start
  window's monitor. Opened from the command line, the system places it as
  before.

#### 2026-12-16 *0.8.17*
- **UltraPress speaks all 30 languages.** Its 255 texts had no translation
  in any language, so the whole program was English everywhere. All are
  translated now, each language drafted against its catalogues' own terms
  and read a second time by an independent reader. The words the site
  itself writes when a field is empty - *Send*, *Read more*, *default* -
  stay English in the hints that name them, because that is what appears
  on the page.

#### 2026-12-12 *0.8.16*
- **The start window follows the text size.** Every text in it is the
  theme's size, and the window takes the page's height again when that
  changes - a larger text size while it is open, a message of more lines.
  A field's caption is never cut: its column widens for it ("Site name" at
  a large text size), and one too long for half the row - a longer wording
  in another language - is on two lines. (Framework:
  `UltraCanvasStartPage` 1.7.1, `onHeightChanged`.)

#### 2026-12-12 *0.8.15*
- **An existing website opens, and its text is edited where it stands.** A
  folder of HTML files - `UltraPress <folder>`, one of its `.html` files, or
  *Open a site folder…* in the start window - opens in the new website
  editor: the page is shown as a visitor sees it, with the site's own style
  sheets and pictures (no scripts), and the folder's pages are listed at the
  left.
  - **The site is walked by its own links.** A click on a link - the menu -
    shows the page it leads to; Back and Forward (Alt+Left, Alt+Right) work
    as in a browser; `#fragments` scroll; a link out of the folder goes to
    the system, a link to nothing is said in the status line.
  - **A click on text edits it in place.** Enter keeps the change,
    Shift+Enter starts a new line, Escape drops it. *A click on a link:
    Edits its text* makes the menu's words editable too; the page's title is
    a field in the side column.
  - **Save writes only what changed.** The words go into the file's source
    where they stand; the markup, attributes, indentation, entities,
    comments, scripts and line ends are byte for byte what they were. Undo
    and Redo per page (Ctrl+Z, Ctrl+Y), Save for all changed pages (Ctrl+S),
    a question before closing over unsaved changes, and a file changed by
    another program since it was opened is not overwritten.
  - **Charsets.** UTF-8 as it is; Windows-1252 and ISO-8859-1 pages keep
    their bytes and take new non-ASCII characters as numeric references;
    pages in other charsets are shown but not edited.
- **The whole program is translatable.** The block editor, the start window,
  the media library and the messages the engine reports (a site that cannot
  be opened, saved, published or uploaded; what a check finds; an import's
  warnings) go through `Tr` like the website editor's: 255 texts in the
  English catalogue `media/locale/en/UltraPress.json`, on the base sets
  *Web* and *Text*, so that 44 of them - Publish, Draft, Hero, Bulleted
  list, Cancel - are already translated in every language. A block type's
  title and description, a page's status and a new block's sample text are
  shown in the program's language; the names in the site's files (`hero`,
  `draft`) stay as they are.
  - The command line, the console's diagnostics, the starter site and
    everything written into a published page stay as written: they are a
    terminal's and the site's, not the window's.
- **Fixed: UltraPress never found its catalogue.** The application started
  its localisation under the path it was run by (`argv[0]`) where a name is
  expected, so `media/locale/<language>/UltraPress.json` was looked for
  under a name no file has. It starts as `UltraPress` now.

#### 2026-12-12 *0.8.14*
- **The look is chosen from three: System, Light or Dark.** The side column's button only flipped
  between light and dark, and once pressed there was no way back to following the desktop. It now
  opens the Theme choice; the look is UltraPress's own (`Appearance.UltraPress.conf`, the framework's
  `SetAppLook`), applies at once and is kept for the next start. A light or dark look kept in
  `settings.json` by 0.9 is taken over on the first start, so nobody's choice is lost.

#### 2026-12-05 *0.8.13*
- **Bold off works in a heading.** The Bold button shows a heading's text as
  bold, and turning it off sets the selected words regular.
- **A regular word in a heading stays regular in Word and ODT files.**

#### 2026-12-05 *0.8.12*
- **A regular word in a heading stays regular.** A `font-weight:normal` word
  in a heading was shown bold while editing and saved bold.

#### 2026-12-04 *0.8.11*
- **Editing a text block no longer adds `<b>` around its headings.** The
  saved page keeps `<h2>Title</h2>` as it was written.
- **A 9 px (or 13 px, 15 px ...) text keeps its size through an edit.** It
  was rounded to the half point, so 9 px came back as 7 pt.

#### 2026-12-04 *0.8.10*
- **Editing a text block keeps its line spacing.** A paragraph's CSS
  `line-height` was lost when its text block was edited: the editor showed it
  single-spaced, and *Done* saved the paragraph without it. The editor now
  shows the spacing the page has and saves it back.

#### 2026-12-02 *0.8.9*
- **A wider start window with the sites as tiles.** "UltraPress" and the
  reason the window is showing sit in a column at the left. The five sites
  opened last are tiles beside them. Each shows a picture of the site: its
  front page's social card picture, else the first picture on that page,
  else the UltraPress sign. The folder's name is under each, and the whole
  path is the tooltip.

#### 2026-11-29 *0.8.8*
- **The swap navigation.** `"navigation": "swap"` in `site.json`, or
  `UltraPress docs --navigation swap`, swaps a page in place instead of
  loading it in browsers that do not prerender pages (Firefox, Safari).
  Back, Forward, focus and scroll behave as with page loads, and anything
  it cannot swap is loaded as before.

#### 2026-11-18 *0.8.7*
- **The program is called `UltraPress`, as the app is.** The binary was
  `ultrapress`; it is now `UltraPress` (`UltraPress.exe` and its console
  companion `UltraPress.com` on Windows, `UltraPress.app` on macOS). The
  commands are the same - `UltraPress new`, `UltraPress publish` and the
  rest. On Linux the name is case-sensitive: a script that ran `ultrapress`
  runs `UltraPress` now. The folders a site keeps (`.ultrapress/`) are
  unchanged.

#### 2026-11-17 *0.8.6*
- **Documentation, the way Docusaurus publishes it.**
  - **A site's `docs/` folder.** Its Markdown is published at `/docs/` in
    the HTML + JavaScript output. Each page gets a sidebar after the
    folders, a table of contents, breadcrumbs, and previous and next.
    Code is highlighted, and `:::tip` admonitions and `:::tabs` work.
  - **Search.** A site with docs gets a search box and a search page.
  - **Translations.** `i18n/<language>/docs` publishes at
    `/<language>/docs/`, with a language switcher.
  - **The example site** has a small `docs/`, linked from its menu.
- **`ultrapress docs <folder> <out>`** publishes a folder of Markdown alone
  as a documentation site.
  - `--source-root` and `--source-url` send a link out of the folder to a
    repository's file view.
  - `--edit-url` adds *Edit this page*, and `--exclude` leaves out files
    such as the changelogs.
  - `--broken-links warn` publishes despite links that lead nowhere.
  - This repository's `Docs/` (418 pages) builds with it in 18 seconds.
- **`ultrapress serve <site>`** shows the site on this computer. It builds
  the site as HTML + JavaScript, serves it on 127.0.0.1, and builds it
  again when a file of the site changed; a built folder is served as it
  is.
- **Pictures** of the site's media are responsive: AVIF and WebP variants
  at the widths each role is shown at, with the original kept.
- **`--precompress`** on `publish` and `docs` writes a `.gz` (and `.br`)
  copy beside every page, stylesheet and script.
- **Versioned docs.** `versioned_docs/<label>/`, ordered by
  `versions.json`, is published at `/docs/<label>/` with a version
  switcher; `ultrapress docs --versions <dir>` does the same for a
  Markdown folder.
- **A blog.** Posts take `"tags"`. A site with posts gets `/blog/`, the
  posts newest first, and a page per tag.
- **A site is published as HTML + JavaScript or as WebAssembly.** The new
  `"output"` in `site.json` chooses which; it is also *Publish as* in *Site
  settings…*, and `ultrapress publish --output html|wasm` for one run.
  `html`, the default for new sites and for sites that do not say, writes
  every page through UltraSite:
  - styled pages, built from the blocks and the theme's colours, with a
    4 KB script for prefetch and the theme toggle;
  - a hashed stylesheet;
  - `feed.xml`, `sitemap.xml`, `404.html`, `.htaccess`, `_headers` and the
    media folder.

  The example site's front page is 2.3 KB compressed, with 3.0 KB of
  stylesheet and 0.8 KB of script that every page shares. A broken link,
  a missing anchor or a page over its size budget fails the publish;
  `--sizes` lists what everything weighs. `wasm` writes the HTML shadow for
  the WebAssembly renderer, as before.
  - **The dark look:** `"dark"` in `theme.json` gives a site's colours for
    it. The site then follows the visitor's system and offers a toggle that
    remembers the choice. The example site has one.
  - **Outputs per block:** a block type states which outputs can show it
    (`BlockType::htmlOutput`, `wasmOutput`), and `check` reports a block the
    site's output cannot show. Every built-in block has both.
  - **Engine:** `UltraPressSite.h` (`PublishHtml`, `Publish`, `ThemeTokens`,
    `BlockStylesheet`); `HtmlEmitter::Parts`; `HtmlOptions::styled`, which
    fetches the hero's picture first and every other picture lazily, and
    makes the FAQ an accordion that keeps one answer open. The shadow is
    unchanged.

#### 2026-11-11 *0.8.5*
- **The look follows the desktop until one is chosen.** The theme is set
  under the application's `Own` policy with `ThemeFor` as the provider: a
  dark desktop, or *Dark* on UOS-Settings' Look page, gives the dark look
  (`look=system`, the new default), and a change while the editor runs is
  taken at once; *Dark look* / *Light look* in the side column still picks
  one for good (`look=light` / `look=dark`). The fonts are the desktop's.

#### 2026-11-06 *0.8.4*
- **Host… reports the sign-in on the console.** Adding a host that refused
  - or answered nothing, as a web server does to an FTP login - showed one
  line in the dialog and nothing anywhere else. The sign-in the dialog runs
  is now written to the console as it happens: where it signs in and as
  whom, the steps and the FTP session's commands and replies, and how it
  ended with the transport's diagnostics, the way `ultrapress hosts add`
  reports one (`UltraPressWindow.cpp` 0.8.7). The dialog itself asks an FTP
  / SFTP host for its protocol, its name and its port each on its own, and
  chooses the private key with a file dialog - the framework's change of
  the same day.
- **`ultrapress hosts add --port <n>`.** An ftp host's port, when it is not
  the protocol's own, as the window's dialog asks for it; it goes into the
  stored URL, so `--port 2222` and `sftp://my.example:2222` are the same
  host. `hosts add` also refuses a server URL that is not FTP - `https://`,
  pasted from the browser - itself, so `--no-verify` stores none
  (`UltraPressCli.cpp` 0.7.2).

#### 2026-10-22 *0.8.3*
- **One settings file, the framework's.** The look, the sites opened last
  and the editor window's size live in `<settings folder>/UltraPress/
  settings.json` (`ui/UltraPressSettings.h`, a typed view over the
  framework's `UltraCanvasAppSettings`), the place for the next
  preference; the `look` file of 0.8.0 to 0.8.2 is read once and goes when
  the settings are first written. The editor window opens at the size it
  had last. The program holds one settings object: the look and the window's
  size are written together as the editor closes, the recent list as the
  start window changes it - *Dark look* / *Light look* writes no file on
  every click, and nothing reads the file back before writing it.
- **A start-up and shut-down test ends the program by itself.** With
  `ULTRACANVAS_CLOSE_AFTER_MS=<ms>` the framework closes the window after
  that long, through the same path as the close button, so the window's
  size is saved and the settings written; no X client is needed under Xvfb.
- **The engine and render tests run on macOS and Windows too**, in a CI
  step of their own, on each platform's own path rules and settings folder.
- **The site's settings in the window.** *Site settings…* in the side
  column puts the site itself into the property pane: its name, tagline,
  address (the published site's root, kept without a trailing slash),
  language and owner, each written into the model as typed and the page
  re-rendered; selecting a page or a block returns to them. Until now the
  name came from the start window or `ultrapress new --name` and the
  address stayed `https://example.org` unless `site.json` was edited.
- **The address is checked as typed.** `IsSiteAddress` in the model says
  what a site's address has to be - `https://` or `http://`, a host with a
  dot in it or `localhost`, no spaces, no trailing slash - and the Site
  settings pane says under the field, in the error colour, when the typed
  one is not that yet; `ultrapress check` and the editor's validation
  report it too, so a slip is seen before the first publish writes it into
  every page's canonical link, the sitemap and the feed. `ultrapress
  import` says when an export's `<link>` is not an address, or names none,
  instead of writing it into every page unseen.
- **Started with nothing, the program opens a start window instead of
  ending.** `ultrapress` with no argument, or with a folder that holds no
  site, used to print its usage into a console that closed before it could
  be read - from a double-click on Windows that looked like a crash. Now a
  window says why, offers the folder dialog onto an existing site, and a
  name and a folder for a new one (the starter site `ultrapress new`
  writes); the editor opens from there. The window is the framework's
  `UltraCanvasStartPage`, with UltraPress's words and its one field, laid
  out row by row by the page (`AddField`, `AddButton`, `AddNote`); the
  sites opened last are offered first as buttons (the five newest of the
  eight remembered, the whole path in a tooltip, a folder that holds no
  site any more said so and dropped). The window is built without a
  display too (`StartWindow::BuildPage`), and the render tests build it.

#### 2026-10-16 *0.8.2*
- **A file with a `\` in its name is published, deployed and listed as
  itself on Linux and macOS.** The media library, the import of a file
  already in it, the deploy and the publish's sweep of stale files turned
  every `\` in a relative path into `/` - right on Windows, where `\` joins
  the parts, but on Linux and macOS `\` is a character of a name: a file
  `a\b.html` became `b.html` in a folder `a`, which the deploy then failed to
  read (or, were there such a file, uploaded in its place), and a media file
  `x\y.png` was listed, referenced and removed under a name that is not its
  own. One helper, `SitePathText` (`UltraPressModel.h`), turns `\` into `/`
  on Windows only; the four places use it. `UltraPressEngineTests` checks a
  `\` in a deployed and in a media file name.

#### 2026-10-15 *0.8.1*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `ultrapress.exe` is a GUI program now. Beside it,
  `ultrapress.com` is its console companion, which a prompt runs for the
  bare name: `ultrapress mysite --check` starts the `.exe`, waits for it and
  returns its exit code, as before. Typed as `ultrapress.exe`, the prompt no
  longer waits (framework changelog: `windows-console-companions`).

#### 2026-10-15 *0.8.0*
- **The look follows the framework's theme, light or dark.** The window
  and its dialogs take their colours from an `UltraCanvasTheme`
  (`ui/UltraPressTheme.h`: the brand's red accent, its ink and paper on the
  framework's light preset, the red lifted on the dark one), so every
  label, button, field, drop-down and dialog that follows the theme
  re-styles itself when it switches; the side column keeps the brand's
  night blue in both looks through the theme's own roles (`press.side`,
  `press.on-side`, ...), and the page in the middle keeps the site's
  colours, since it is the site. *Dark look* / *Light look* in the side
  column switches; the choice is remembered in
  `<settings folder>/UltraPress/look` and read before the window opens.
- **The host list lives in the program's data folder.** `hosts.db` and the
  credential vault beside it are kept where the framework keeps every
  application's data (`UltraCanvasDataFolder.h`: `%APPDATA%\UltraPress`,
  `~/Library/Application Support/UltraPress`, `~/.local/share/UltraPress`
  or `$XDG_DATA_HOME/UltraPress`), not under the shared settings folder; a
  list that 0.5 to 0.7 kept there is moved over whole, vault included, the
  first time the hosts are opened (`Hosts::DataDirectory`,
  `LegacyDirectories`, `AdoptLegacy`). The settings folder keeps the
  settings - the look.
- **CI runs the UltraCloud suite on macOS and Windows too.** It always ran
  in the Linux pass; now the WebDAV verbs, the FTP options and the vault's
  key path are checked on Apple's TLS and on Schannel as well.

#### 2026-10-14 *0.7.4*
- **The rich editor's toolbar.** Bold, italic, underline, a link (its
  address asked for in a dialog), the paragraph style (body text, three
  headings), bulleted and numbered lists, a quote, undo and redo sit in
  the framework's toolbar above the editor in the block's place, following
  the caret; the buttons take no focus, so pressing one and typing on
  types into the text.

#### 2026-10-14 *0.7.3*
- **Rich text edited in place.** A `richtext` block has an *Edit text…*
  handle under it on the page; it opens the framework's rich text editor
  in the block's place with the HTML as a document (the HTMLReader's
  importer; the pictures from the site folder), **Done** writes the
  document's HTML back into the block and **Cancel** drops it. The last
  text of a page that still needed the property pane. An `html` block is
  the owner's own markup and keeps the pane.

#### 2026-10-14 *0.7.2*
- **The FAQ's questions edit in place too.** A click on a closed question
  opens it as before; a click on an open one puts the field there, like
  every other piece of text on the page.
- **A paragraph field keeps its text when it is left.** Clicking elsewhere
  commits the area the way it commits a single line; the framework's text
  area gained the focus callbacks the text input had.
- **The shadow's pictures carry their size.** Every `<img>` of a media
  picture gets `width` and `height` from the file's header, and the
  social card its `og:image:width` and `og:image:height`, so a browser
  lays the page out before the pictures arrive (`HtmlOptions::
  siteDirectory`, which the publish and `ultrapress page` pass).

#### 2026-10-14 *0.7.1*
- **A picture's pixels.** The library reads a picture's size from its
  header - PNG, JPEG, GIF, WebP, BMP - without decoding it
  (`ImageDimensions`); the list and the dialog show "1600 × 900" beside
  the file size, and a picture on the page keeps its own shape: as wide as
  its frame allows and as tall as that makes it, instead of a fixed box.
- **`ultrapress media <site> prune`** removes every file no page uses,
  the pair of the publisher's `--prune`; the dialog has **Remove unused**.
- **One convention for media names.** The WordPress importer now writes
  attachments flat into `media/` under the library's clean names
  (`media/desktop.png`, a second `desktop.png` from another month
  `desktop-2.png`), as Add file… does, instead of `media/<year>/<month>/`;
  a site imported and one built in the editor read alike in the library.
  `CleanMediaName` is the one rule.

#### 2026-10-14 *0.7.0*
- **Text edited in place.** A click on a piece of text on the page - a
  title, a kicker, a heading, a paragraph, a caption, a quote and its
  source, a feature, an answer, a download's description - selects its
  block and puts a field where the text was: a single line for a title, an
  area for a paragraph. Enter (Ctrl+Enter in the area) keeps the text,
  Escape drops the change, and so does leaving a single-line field; the
  block is written, the page re-rendered, the properties pane and the block
  list follow. One paragraph of a long text is edited on its own and the
  others are kept. Behind it: the renderer, with `RenderOptions::editable`,
  puts every piece of block text in a slot of its own and records a
  `TextBinding` (the block's path, the property, the item and key, the
  paragraph) for it; the editor swaps the label for the field in that slot.
  The engine gained `SplitParagraphs` (the one way a long text becomes
  paragraphs, the shadow's too), `TextLocation` / `SetBlockText` and
  `ResolveBlockPath`. Rich text and HTML blocks keep their property pane.
  Tests: the model (paragraphs, locations, paths) and the editor's edit,
  cancel and commit without a window.

#### 2026-10-13 *0.6.0*
- **Pictures and the media library.** The site's `media/` folder has a
  model (`engine/UltraPressMedia.h`): `ListMedia` lists every file with
  its kind (from the extension), size and how many places in the site name
  it; `MediaReferences` finds those places - every picture property of
  every block, children included, a downloads item's file, a page's social
  card picture - and `ValidateMedia` reports the ones naming a file the
  site does not have, or outside `media/`; `ImportMedia` copies a file in
  under a clean name (the name slugged, the extension lower-case, `-2`
  when taken; a file already in the folder is named, not copied twice);
  `RemoveMedia` deletes one, never a used one, never anything outside
  `media/`. The command line: `ultrapress media <site>` lists, `media
  <site> add <file>...` copies in, `media <site> remove <path>...`
  deletes; `ultrapress check` reports missing pictures. The window: a
  picture property has **Pick…** beside its path, which opens the library
  to choose from - thumbnails, kind, size, uses - with **Add file…**
  (the file dialog; the file is copied into `media/`) and **Remove**; the
  side column's **Media library…** opens the same dialog to browse. The
  preview re-renders as pictures arrive. Tests: the library model (kinds,
  naming, references, validation, removal) and the editor's calls.

#### 2026-10-13 *0.5.1*
- **Pruning.** `ultrapress publish --to ... --prune` deletes on the host
  what an earlier publish put there and the site no longer has - a removed
  page's file and its folder once it is empty, innermost first - and
  nothing else: only what the manifest remembers uploading is ever touched.
  Without `--prune` such a file stays and is remembered, so a later prune
  finds it. The window's Publish prunes. A host that cannot delete (the
  in-memory demo provider) says what is left on it; FTP, WebDAV and
  Nextcloud can, WebDAV and Nextcloud having gained the verb in the
  framework today. For that to mean anything the static output now mirrors
  the site: `PublishStatic` removes from the output folder what an earlier
  publish wrote and this one does not (a removed page's folder, a picture no
  longer in `media/`; the deploy manifest stays), `removeStale` in
  `PublishOptions` turns it off. Run end to end against the local FTP and
  WebDAV servers: a page removed from the site left both hosts.
- **SFTP with a key.** `ultrapress hosts add ftp --server sftp://... --key
  ~/.ssh/id_ed25519` signs in with that private key, the password (when
  given) as its passphrase; the dialog behind Host… has the same row. The
  key file stays where it is; its path goes into the vault with the
  password.

#### 2026-10-13 *0.5.0*
- **The publisher onto web hosts.** A site is published through UltraCloud's
  providers - FTP / FTPS / SFTP, WebDAV, Nextcloud - onto a host the
  program keeps: `ultrapress hosts add ftp --server sftp://my.example
  --user me --folder /public_html` stores the account (verified against the
  server first; the password from `--password` or `ULTRAPRESS_HOST_PASSWORD`,
  into the credential vault under the settings folder, the list into
  `hosts.db` beside it), `ultrapress hosts` lists them, `hosts remove`
  forgets one, and `hosts use <site> <host>` writes the host and the folder
  into `site.json` as `hosting`. `ultrapress publish <site> <out> --to
  site` (or `--to <host>`, `--path <folder>`) then writes the static site
  and uploads it: the root's folders are created first, only the files
  whose fingerprint changed since the last upload to that host are sent
  (`.ultrapress-deploy.json` beside the output remembers them per host;
  `--force` sends everything), a file that fails does not stop the others,
  and three failures in a row - a host that is down - end the run with the
  rest left for next time. The window has **Publish**, which writes the
  site under `<site>/.ultrapress/publish` and uploads it on a worker thread
  with the status line following file by file, and **Host…**, UltraCloud's
  add-account dialog limited to the web hosts; the host added becomes the
  site's. Engine: `UltraPressDeploy.h` (`DeployFolder`, `Uploader`,
  `Fingerprint`, `JoinRemote`), headless and free of UltraCloud; the module
  side is `hosting/UltraPressHosting.h` (`Hosts`), target
  `UltraPressHosting`, built where UltraCloud is. Tests: the deploy through
  a recording uploader (first upload, nothing the second time, a changed
  page, another host, `--force`, a refused file tried again, a host that is
  down) and through the hosts onto UltraCloud's in-memory provider; run
  here end to end against a local FTP server and a local WebDAV server.

#### 2026-10-13 *0.4.1*
- **One program.** `ultrapress` is the commands and the editor window: a
  command word first (`new`, `check`, `page`, `publish`, `import`, `help`)
  runs the command, a site folder opens the editor, `--check` after the
  folder renders every page without a window. The separate `UltraPress`
  window binary is gone: the macOS build stopped with "No rule to make
  target `ultrapress.dir/depend`" because on a case-insensitive filesystem
  the two targets' names, and their binaries' paths, are one. The desktop
  entry and the packaging scripts name `ultrapress`; on macOS the app bundle
  is built from it, with the command-line tool beside it, as UltraFIBU's
  `ultrafibu` is one program for the same reason.

#### 2026-10-13 *0.4.0*
- **The WordPress importer.** `ultrapress import <export.xml> <site-dir>`
  reads a WordPress export (Tools > Export, the WXR file) into a site: the
  site's name, address, language, tagline and owner; every page and post
  with its slug, status (published, draft, scheduled), date and excerpt as
  its description; the front page (the page named home, or `--front`);
  the menus with their nesting, the first as `main`, one named footer as
  `footer`; and the bodies as blocks. The block editor's markers map onto
  the registry - paragraphs (plain ones merged into a text block, ones
  with links or formatting kept as rich text), headings, images with their
  alt and caption, covers as heroes, quotes with their source, buttons
  (a link into the site names the page), columns, galleries, lists,
  spacers, HTML - and every other block and classic content become rich
  text, with the report naming what was kept that way and the shortcodes
  left in classic text. Attachment URLs, sized variants included, are
  rewritten to `media/<year>/<month>/<file>`; `--media` fetches them
  through UltraNet, else they are listed. A post's dated WordPress address
  is reported as a redirect to its new path. Tested against a small export
  in `Tests/UltraPress/data`.

#### 2026-10-13 *0.3.1*
- **An icon of its own, and the app packaged everywhere.**
  `media/appicon/UltraPress.svg` - a page of blocks: the dark header band,
  the red hero, lines of text and a button - with its 256 px PNG; the
  window, the taskbar and the Windows executable carry it, the Linux
  install rules place it with `UltraPress.desktop`, and `package-macos.sh`
  builds the app bundle beside the command line.
- **The page and block lists are flush left.** The framework's button drew
  its text centred whatever `SetTextAlign` said (framework fix, see its
  changelog), so short labels sat in the middle of their buttons.

#### 2026-10-13 *0.3.0*
- **Editing.** The window's left column lists the current page's blocks
  with their first words; a block is selected, moved up or down, removed,
  or added after the selection from a drop-down of every registered type,
  with defaults that validate. The right column is the property pane,
  generated from the block registry: a text input for a line, a text area
  for paragraphs and HTML, a checkbox for a flag, an integer field for a
  number, and the links, items and lists as JSON in a text area that is
  applied as soon as it parses. With no block selected it edits the page's
  title, description, status and pinning. Every change goes into the
  content model and re-renders the preview; *Save site* writes the folder.
  The status line says what is unsaved, what was added, and when JSON is
  not valid yet. The editor's model side is tested without a window.

#### 2026-10-13 *0.2.0*
- **The block renderer on real elements, and the UltraPress window.**
  `Apps/UltraPress/render/UltraPressRender.h` turns a page of the content
  model into UltraCanvas elements the way the ultraos.eu front page demo is
  built - full-width bands whose centred column is Block-laid-out, wrapping
  Flex rows for columns and buttons - for every one of the seventeen blocks:
  the hero and call to action on the night colours, the FAQ as an accordion,
  forms with real text inputs, text areas and checkboxes that hand their
  fields to a callback, the newsletter with its address field, rich text and
  HTML through the HTML reader's element builder, pictures from the site
  folder with a captioned tile where one is missing. The theme's colours and
  font reach it through `PaletteFromTheme`. Links call back with the page's
  path or the URL; the header carries the main menu with its drop-downs,
  the footer its menu and the owner. `UltraPress <site-dir>` opens the site
  in a window - the page list on the left, the rendered page on the right,
  a click on a page link or a menu item switches - and `--check` renders
  every page without a window. The same renderer is what the Emscripten
  build will publish. Tests: `UltraPressRenderTests` (every block, the
  accordion, a form's fields, the theme, the example site). No editing yet.

#### 2026-10-13 *0.1.0*
- **The headless engine and the `ultrapress` command line: Phase 1 of the
  UltraPress proposal begins** (`Docs/Research/UltraPressDesignProposal.md`).
  A site is a folder of JSON files - `site.json`, `theme.json`, `menus.json`,
  `pages/<slug>.json` - and a page an ordered tree of blocks from a registry
  of seventeen predefined types (`heading`, `text`, `richtext`, `hero`,
  `picture`, `columns`, `card`, `features`, `cta`, `faq`, `quote`,
  `buttons`, `form`, `newsletter`, `downloads`, `html`, `spacer`). The
  validator names unknown blocks, missing properties, links to pages the
  site lacks and menu items that lead nowhere. The HTML emitter writes the
  plain, script-free **HTML shadow** of every page - decided on 2026-10-13
  as the one place HTML stays - with the title, description, canonical URL,
  social card tags, `WebSite`, `Article` and `FAQPage` structured data, the
  menus and every block's text, plus `sitemap.xml`, `robots.txt` and the
  RSS feed of the posts; the renderer's loader and the UltraWeb app are
  referenced when a publish names them. `ultrapress new` writes a starter
  site, `check` validates one, `page` prints a page's shadow and `publish`
  writes the static tier - pages, sitemap, robots, feed, `.htaccess` and the
  media - for any web host. `Apps/UltraPress/examples/ultraos` is the
  ultraos.eu front page as a site. Tests: `Tests/UltraPress`
  (`-DULTRACANVAS_BUILD_ULTRAPRESS_TESTS=ON`). No window yet: the editor
  comes with the element renderer.
