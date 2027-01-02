#### 2027-01-01 *0.1.24*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-26 *0.1.23*
- **An icon in the notification area.** While UltraClipboard runs, its icon is
  in the system tray (Windows), the panel (Linux) or the menu bar (macOS): a
  click opens the window, and its menu has *Open UltraClipboard*, *Recording*
  (a check mark that pauses and resumes recording, as the switch does) and
  *Quit UltraClipboard*; the tooltip says when recording is paused. A window
  closed after a copy, or one started in the background with the desktop, is
  now a click away instead of another start of the program. Settings, *Display
  → Show an icon in the notification area*, turns it off; on by default.

#### 2026-12-23 *0.1.22*
- **Save image as shows what the file will look like**: a part of the picture,
  enlarged 1 to 5 times, and about how large the file will be, in the dialog's
  *Settings*.

#### 2026-12-16 *0.1.21*
- **Tidier entries.** The line under an entry's title no longer names the
  program it was copied from. A picture is titled *Image* in your language
  (it was the English *Image 1200 × 730*), and the line under it says
  *Dimensions 1200 × 730 pixels* with its file size. Needs the framework's
  clipboard rows of the same release.

#### 2026-12-16 *0.1.20*
- **The two texts that were English in every language are translated.**

#### 2026-12-14 *0.1.19*
- **Close or minimize the window after a copy.** Settings, *Display → After
  copying an entry*: *Keep the window open* (as before, the default),
  *Minimize the window* or *Close the window*. It applies to a copy from the
  list - the Copy button, Enter, a double-click, *Copy* in the row menu - so
  one click takes you back to the program you paste into. Closed, the program
  stays in the background (on Linux the one that copied serves the paste),
  and the next start shows the window at once; *Quit* in the *More* menu ends
  it. Needs the framework's `ClipboardHistoryPolicy::afterCopy`.

#### 2026-12-12 *0.1.18*
- **A theme of its own: System, Light or Dark.** A Theme row under Display in the settings dialog. System follows the desktop, Light and Dark hold for UltraClipboard alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-03 *0.1.17*
- **Report a problem** in the *More* menu opens UltraFeedback's error report
  with UltraClipboard and its version filled in.

#### 2026-12-01 *0.1.16*
- **Sharp thumbnails of wide images.** A thumbnail was fitted into 96 px by
  its longer side, so a 740 × 99 screenshot was kept 13 px tall and blown up
  five times in the list. Thumbnails are now 128 px on their shorter side;
  the old ones are made again from the copy the first time they are shown.
- **A narrow image shows its left end.** An image more than twice as wide
  as it is tall fills 0.7 of the tile's height from its left edge, cut off
  at the right - where a line of text starts - instead of its middle.
- **Copy leaves the entry where it is.** Copying an entry from the list
  moved it to the top; it stays in its place now.
- **A new copy scrolls the list to the top.** The new entry is chosen and
  shown, rather than the list staying where it was scrolled to.

#### 2026-11-26 *0.1.15*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-25 *0.1.14*
- **Started again from a terminal, UltraClipboard answers in your language.**
  "UltraClipboard is already running: brought it forward." was English
  whatever the language. It comes from the framework's standard set now
  (`UltraCanvasSingleInstance::HandOffMessage`).
- **Opened again from another virtual desktop, UltraClipboard comes to the
  desktop you are on (Linux, X11).** With its window on desktop 1, the
  desktop's clipboard button, *Search* or *Edit* from the quick panel, or a
  second start did nothing on desktop 2: the window was only marked "wants
  attention" where it was. It now moves to the current desktop and comes to
  the front (the framework's `RaiseAndFocus`); while one of its dialogs is
  open, the window comes over behind that dialog.

#### 2026-11-20 *0.1.13*
- **Copied slides preview as they look**: their fonts, spacing and bullets,
  turned and freeform shapes, gradients, connectors and arrowheads, styled
  tables with merged cells, cropped pictures, charts and SmartArt.

#### 2026-11-19 *0.1.12*
- **Tidier rows.** A text entry no longer lists its lines and size under its
  title ("Formatted text · 1 line · 230 bytes" is "Formatted text"), and the
  time ("vor 4 Std.", "5 min ago") stands at the right end of the row.
- **The row's icons stay in reach while a preview is open.** The preview
  covers the right part of the list, and with it the icons at the row's right
  edge; the selected row and the previewed one now show Copy, Edit, Save as
  and Delete just left of the preview.
- **Spreadsheets and documents in the preview.** Resting on copied files
  previews a spreadsheet (.ods, .xlsx, .xls, .csv) in the viewer, scrollable,
  and a word-processing document (.odt, .docx, .doc) as its first page, laid
  out with its fonts, pictures and tables. The page is drawn in the
  background and the preview opens when it is ready (once per document, again
  after it is saved); a PDF was previewed already.
- **Slides in the preview.** A copied PowerPoint deck (.pptx, .pptm, .ppsx,
  .potx) previews its slides as they are laid out - titles, bullets, colours,
  shapes, pictures and tables - drawn in the background; *1 / 12* in the
  preview's info line says which, and PageUp / PageDown (or a click on the
  picture's left or right) turn them.

#### 2026-11-14 *0.1.11*
- **Dark look**: the window's bars, list, rows, icon buttons, filter,
  status line, Undo and preview frame take the system look (the theme's
  roles) instead of fixed light colours, and follow a change of look while
  the window is open; the edit and settings dialogs' text-area borders and
  the encryption note do the same.

#### 2026-11-11 *0.1.10*
- **Proxy settings** at the foot of the settings dialog: text recognition by
  a cloud model goes through the proxy every ULTRA OS application shares,
  and the button opens the dialog that sets it.

#### 2026-11-10 *0.1.9*
- **Extract text on recordings and videos.** A copied sound file or video is
  transcribed by an UltraAI speech-to-text provider: OpenAI's, once chosen
  (`ULTRAAI_DEFAULT_SPEECHTOTEXT=openai`, the key in UltraVault under
  `ai.openai.api_key`), or a whisper server of your own. A video's sound is
  taken out first. The words arrive as a new text entry, on the clipboard, and
  the status bar says which provider transcribed them ("read by openai").
  Without a provider *Extract text* says that speech to text is not available
  (UltraAI changelog: `speech-to-text`).

#### 2026-11-10 *0.1.8*
- **Extract text: the words in an image or in copied files, as real text.**
  The row menu has *Extract text* (also Ctrl+T) on an image and on copied
  files that hold words. An image - a screenshot, a photographed page - is
  read by text recognition (Tesseract, through the OCR plugin, in every
  language installed); copied files are read by type: a word processor
  document or a deck, a PDF (text recognition for a scanned one), a
  spreadsheet (every sheet, tab-separated), a text or code file. A recording
  or a video is read when a speech-to-text engine is installed; until then
  the menu says that speech to text is not available. The reading runs in the
  background with *Reading the text…* in the status bar; the text arrives as
  a new text entry at the top, already on the clipboard, ready to paste or to
  edit. Several files give one text, each under its name (framework changelog:
  `extract-text`).
- **UltraClipboard can be translated.** Every text in its window, menus,
  dialogs and messages goes through `Tr` (UltraLocalisation): the English
  catalogue is `media/locale/en/UltraClipboard.json` (126 entries; *Copy*,
  *Delete*, *Settings*, *Cancel* and the other common words come from the
  standard set, so they already show in every language it has). Counts are
  plurals (`TrN`): "1 entry", "2 entries", and the forms a language with more
  than two has. No translation of the application's own entries ships yet;
  a translator adds `media/locale/<lang>/UltraClipboard.json`. The entry
  rows' tooltips and meta line come from the framework's clipboard history
  view and are not covered here.
- **Extract text uses UltraAI when it can.** A picture is read by an UltraAI
  vision provider that reads text, when one is set up - a model on this
  computer, or a cloud service you chose in UltraAI - instead of the built-in
  OCR, which stays the fallback (no provider, offline, an error). The status
  bar then says which provider read it ("read by ..."). In a build with
  UltraAI's UI library (UltraAI changelog: `text-recognition`).

#### 2026-11-06 *0.1.7*
- **Start without a window.** `UltraClipboard --background` (UltraDesktop's
  *Start with the desktop*) starts it with the history open and no window;
  the next start - the clipboard panel's *Open UltraClipboard*, the
  Applications window - shows the window at once. While it runs this way,
  closing the window only hides it, and *Quit* in the More menu (Ctrl+Q)
  ends the program. A background start while it runs changes nothing.

#### 2026-10-20 *0.1.6*
- **Code is recognised by its language.** A copy is a *Code* entry also when
  its language can be named although it has no brackets or semicolons - a
  SQL query, a Python block, a YAML file (framework: the clipboard history,
  changelog `detect-language-from-content`); Markdown stays text. *Edit*
  colours a code entry as its language, and *Save as* offers it as a file of
  that language - a query as `.sql`, a script as `.py`, a Markdown note as
  `.md` - with *Plain text* still in the list.

#### 2026-10-14 *0.1.5*
- **Save an entry as a file, then choose whether to keep it.** Every row has
  a fourth button, *Save as* (also in the row's menu and on Ctrl+S): a text,
  code, link or colour is saved as a text file; formatted text as HTML, ODT
  or DOCX, or as its plain text; an image as any picture type this build
  writes - in the type it was copied in, at its own size, it is written as
  it came, and the type's Settings can give another size. Copied files are
  copied into the folder chosen, and files that were cut are moved there, as
  pasting them would; a file of the same name there is replaced only when
  you say so. Once saved, UltraClipboard asks *"Delete the item from the
  clipboard?"* - Yes deletes it, with Undo as for any deletion. The next
  Save as starts in the folder the last one saved to. Everything goes
  through the framework's Save dialog and writers, so every format this
  build writes is offered (framework changelog: `clipboard-save-as`).
- **Settings, Display → Icons: left or right of the item text.** The row's
  buttons stand at its right edge, as before, or between the thumbnail and
  the text. The choice is kept with the history's settings.

#### 2026-10-12 *0.1.4*
- **Two starts at the same moment no longer both stay.** One UltraClipboard
  at a time was decided over the message bus alone, so two starts close
  together - a double click on the panel - could each find no other copy and
  both open a window; without a bus every start opened its own. An
  operating-system lock now decides (framework `UltraCanvasSingleInstance`,
  framework changelog: `instance-lock`), which the system drops when the
  process ends, so a crashed UltraClipboard never blocks the next start. The
  hand-off of the search or the entry to edit is unchanged; a copy that does
  not answer is reported with *"UltraClipboard is already running"*.

#### 2026-10-11 *0.1.3*
- **Rest the pointer on an image's thumbnail and the image opens at full
  size beside it.** The preview covers the right 60 % of the list, in a
  12 px frame, so the thumbnails and the start of every title stay readable
  on the left; a small image is shown at its own size rather than blown up
  to fill the pane, and the wheel zooms in on it. The preview is the
  framework's media viewer, so copied files preview too when their first
  file is something it shows - a picture, a PDF, a drawing, a 3D model, a
  video's first frame (silent). It stays while the pointer is on that
  entry's row or on the preview itself, follows the wheel scrolling the list
  under a still pointer, and closes on Escape or when the pointer goes
  elsewhere.
- **Two styles of preview, in Settings under "Image preview".** *Modern*
  (the default) is the pane above. *Classic* is the picture alone, in its
  12 px frame, floating over the middle of the list at the size it fits in
  60 % of the list's width - no info line, nothing but the image. The choice
  is kept with the history's settings.

#### 2026-10-10 *0.1.2*
- **The More button at the top right shows its three dots on Windows.** It
  was the character "⋯", which the bundled Ubuntu font does not have, so
  it was left to whatever fallback font the system offered - and on Windows
  it drew as a box of hex digits. It is an icon now, drawn like the
  Settings button beside it. The edit dialog's *Case* button had the same
  fault with its "▾" arrow, and now uses the framework's menu chevron.

#### 2026-10-07 *0.1.1*
- **One UltraClipboard at a time.** Starting it while it is already open -
  from the desktop's quick panel (F2 or Ctrl+E on an entry, *Open
  UltraClipboard*), the app starter or the command line - brings the open
  window forward instead of opening a second one. The search the panel
  carried over is applied there, and an entry asked to be edited opens in
  that window's edit dialog, shown in the list behind it. A dialog that is
  already open comes forward and keeps what is typed in it. The request
  travels over UltraMessage, the per-user message bus
  (`org.ultraos.ultraclipboard.show`); where there is no bus, every start
  opens its own window as before.

#### 2026-10-06 *0.1.0*
- **First release of UltraClipboard, the clipboard history of ULTRA OS.**
  Every copy the desktop records is listed with a thumbnail by kind - text,
  code, formatted text, link, colour, image, files - its title, a line on
  what it is, where it came from and when, and Copy, Edit and Delete on the
  row. Pinned entries come first, then Today, Yesterday and Earlier.
- **Find anything copied.** The search matches titles and texts without
  regard to case or accents; All / Text / Images / Files / Links / Pinned
  narrow the list.
- **Edit a copy before using it again.** Text kinds open in an edit dialog
  with Plain text (drops the formatting), Trim, a case menu (UPPER, lower,
  Title, Sentence) and Join lines. *Save* replaces the entry or, with
  "Keep the original entry as well", adds the edited one beside it; *Save
  and copy* also puts it on the clipboard. Images open in UltraPaint.
- **Delete with Undo**, pin to keep an entry whatever the limits say, and
  *Clear history* for everything not pinned.
- **Settings**: how many entries, for how long and how much the history
  keeps, the largest copy it records, image thumbnails, and the programs
  whose copies are never recorded (the password managers to begin with).
- **The keyboard reaches everything**: Up / Down choose, Enter copies, F2 or
  Ctrl+E edits, Delete deletes, Ctrl+P pins, Ctrl+Z undoes a deletion,
  Ctrl+F finds and Escape clears the search.
- The history is shared with UltraDesktop, whose quick panel (Super+V)
  opens UltraClipboard with its search or an entry's edit dialog. Where no
  desktop records - another desktop, Windows, macOS - UltraClipboard
  records while it is open. Titles, texts and copies are encrypted on disk.
