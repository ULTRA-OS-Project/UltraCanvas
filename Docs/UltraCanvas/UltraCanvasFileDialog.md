# The file dialog

`UltraCanvasFileDialog` (`UltraCanvasModalDialog.h`) is the framework's own
open / save / select-folder dialog. It is built from elements, the same on
every platform:

- a toolbar with the buttons of UltraFiler's navigation row
  ([The toolbar](#the-toolbar)): **Home**, **Computer**, **Back**, **Forward**,
  **History** (a clock), **Favorites** (a heart) and **Up**, then the folder
  shown as a breadcrumb, as in UltraFiler (a leading **Computer** that opens
  the Computer page and whose drop-down lists the drives, then one segment per
  folder: a click opens it, its drop-down lists the folders inside, a
  right-click offers *Open folder* - in the system's file manager - and *Copy
  path*; the whole path on hover), then **Sort** and six view buttons (Details,
  List and four icon sizes);
- a folder tree (the folders pinned in UltraFiler's tree - see
  [Pinned folders](#pinned-folders) - then Home, the user's places and every
  mounted drive, loaded as each node is expanded) beside the listing of the current folder, which is an
  `UltraCanvasFilerWidget` with its icons, thumbnails, sorting and keyboard -
  but without the Filer's hover icon menu (Copy / Cut / Rename / Delete over
  the file under the pointer): a picker chooses files rather than managing
  them. `hoverIconMenu` below brings it back;
- the **File name** field and beside it the **File type** dropdown, each
  with its name written above it - or, with toggles (see
  [Filter toggles](#filter-toggles)), the name over a **Show** row. Typing a
  name narrows the listing to the entries that have it in their name. In a
  Save dialog a big **logo of the type being saved** sits left of the fields,
  "Drag to Folder" under it - drag it onto a folder to save there
  ([The file icon](#the-file-icon)) - and a **Settings** button follows the
  type, for how that type is written ([Save settings](#save-settings));
- the **Open** / **Save** / **Select Folder** button (the dialog's OK, in the
  theme's accent) and **Cancel**, at the right of a footer band.

It is laid out like the platforms' current dialogs (the Windows 11 print
dialog): a plain panel, the folder tree and the listing in rounded frames, and
the buttons on a band of their own under a hairline. The colours are the
theme's (`UltraCanvasTheme::Current()` when the dialog is made, or the one
`ApplyTheme` gives it): the panel, the `ground` band, `line` frames and
divider, and the fields and buttons in the theme's own styles.

The window opens at 900 × 600 until the user gives it another size, or at a
percentage of the screen - the [user's choice](#its-size). It can be
resized by its frame, and minimized and maximized from its
title bar (minimized, it is restored from the taskbar or the Dock; the window
it belongs to stays disabled until it closes); it never gets smaller than
520 × 380.

## The toolbar

| Button | |
|---|---|
| Home | The home folder, listed as UltraFiler lists it: with *Settings > Display > Home folder* set to the predefined folders (the default on Windows) its main folders - Desktop, Documents, Downloads, Music, Pictures, Videos - and its files alone, else everything in it. The main folders have their own pictures, and a line under the listing says how many items are left out, with a button that shows them |
| Computer | The Computer page in place of the listing ([UltraCanvasComputerPage](UltraCanvasComputerPage.md)): the home and cloud-storage folders, and a card for every mounted drive with its used and free space. The breadcrumb's leading **Computer** and **Up** from a drive's root open it too. No folder is shown there, so **Open** / **Save** / **Select Folder** is greyed out until a folder on the page is selected or a whole path is typed |
| Back, Forward | The folders shown before, the Computer page among them; greyed out with nothing to step to. A folder that is gone since is passed over |
| History | The files and folders used lately, newest first: what UltraFiler recorded, merged with the system's own recent files, as UltraFiler's History lists them |
| Favorites | The files and folders pinned in UltraFiler's Favorites |
| Up | The folder above |
| Sort | A menu of what the listing is ordered by - name, size, type, date modified, date created - and ascending or descending. The arrow shows the way; a click on a Details column header and the listing's own context menu change the same order |

History and Favorites take the listing's place with **Files** and **Folders**
above them, and give it back at a second click. A file there is opened like one
of the listing (its name goes into the name field, a double-click takes it); a
folder is gone to. In a Save dialog and a folder picker, which choose a place,
they list folders alone. The file type and a name typed narrow them as they
narrow the listing, and what is no longer there is left out. Both are read off
the UI thread, so a network share that does not answer delays nothing. The
dialog only reads UltraFiler's lists (`UltraCanvasFilerHistory.h`,
`UltraCanvasFilerPins.h`, `UltraCanvasFilerHome.h`); on a computer where
UltraFiler never ran, History shows the system's recent files and Favorites is
empty. UltraFiler's phones, servers and cloud drives are its own, and are not in
the dialog.

## Opening one

Most code goes through `UltraCanvasFileLoader` (`UltraCanvasFileLoader.h`). Its
four calls show this dialog while
`UltraCanvasDialogManager::SetUseNativeDialogs(false)` is in force (the
default), and the platform's picker while it is `true`:

```cpp
FileDialogOptions opts;
opts.SetTitle("Open picture")
    .AddFilter("Images", std::vector<std::string>{ "png", "jpg", "jpeg", "webp" })
    .AddFilter("All files", std::vector<std::string>{ "*" })
    .SetParentWindow(window.get());

UltraCanvasFileLoader::OpenFileDialog(opts,
        [](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK) return;   // Cancel, or nothing chosen
            // ... open path (UTF-8: convert with PathFromUtf8)
        });
```

| Call | Mode | Callback receives |
|---|---|---|
| `OpenFileDialog` | `FileDialogType::Open` | one path |
| `OpenMultipleFilesDialog` | `FileDialogType::OpenMultiple` | `std::vector<std::string>` of paths |
| `SaveFileDialog` | `FileDialogType::Save` | one path (the file need not exist) |
| `SelectFolderDialog` | `FileDialogType::SelectFolder` | one folder |

The callback runs when the dialog closes. `DialogResult::OK` always comes with
at least one path; anything else means the user cancelled. Paths are UTF-8.
An Open or Save that succeeds is added to the recent-files list unless the
options say `SetRegisterAsRecent(false)` - by the framework dialog itself
(`FileDialogConfig::addToRecent`), or by the loader after a native one.

`FileDialogOptions` carries the title, `SetInitialDirectory`,
`SetDefaultFileName`, the filters (`AddFilter(description, extension or
extensions)`, undotted, `"*"` for everything), `SetShowHidden`,
`SetFilterToggles`, `SetConfirmOverwrite`, `SetHoverIconMenu`,
`SetDefaultExtension`, `SetSaveSettingsButton`, `SetImageSize` (or
`SetDrawingSize` for a drawing) and the parent window.

### Building it yourself

When a caller wants this dialog whatever the native-dialogs setting says, it
creates the dialog from a `FileDialogConfig` itself:

```cpp
FileDialogConfig config;
config.title = "Choose a folder of photos";
config.dialogType = FileDialogType::SelectFolder;
config.initialDirectory = startFolder;   // empty: the last used folder

auto dialog = UltraCanvasDialogManager::CreateFileDialog(config);
dialog->onFileSelected = [](const std::string& folder) { /* ... */ };
UltraCanvasDialogManager::ShowDialog(dialog, nullptr, parentWindow.get());
```

A config starts without filters: the dialog then lists every file under an
"All Files" entry. A folder picker ignores filters.

| `FileDialogConfig` field | |
|---|---|
| `dialogType` | `Open`, `OpenMultiple`, `Save` or `SelectFolder` |
| `initialDirectory` | Where it opens. Empty means the last used folder (below), else the user's home folder. A relative folder, or one that is gone, is read against the working directory - but the home folder when the working directory is the root of the drive (where Finder starts a macOS application) or the Windows folder (where a packaged Windows application starts: System32) |
| `defaultFileName` | Put into the name field (Save) |
| `defaultExtension` | Save: added to a name that still has no extension after the chosen type's - under All files, or with no filters (undotted, e.g. `"png"`) |
| `filters`, `selectedFilterIndex` | `FileFilter{description, extensions}`; the index is the dropdown's first choice. The dialog writes the patterns behind the description ("Text files (*.txt, *.log)"), so leave them out of it; a description that names its own ("All files (*.*)") is shown as it is |
| `allowMultipleSelection` | Set by `OpenMultiple`: the listing takes a multi-selection |
| `showHiddenFiles` | List dot-files / hidden files |
| `filterToggles` | Toggle buttons instead of the dropdown |
| `confirmOverwrite` | Save asks before replacing an existing file (default `true`) |
| `hoverIconMenu` | The listing shows the Filer's hover icon menu (default `false`) |
| `validateNames` | Save refuses a name the file system cannot hold, saying why, and stays open (default `true`) - see [Save names](#save-names) |
| `addToRecent` | Open, Open multiple and Save add what they accept to the system's recent files (default `true`; `UltraCanvasFileLoader` sets it from `SetRegisterAsRecent`) |
| `saveSettingsButton` | Save: the Settings button at the end of the type row, for the chosen type's [save settings](#save-settings) (default `true`; `FileDialogOptions::SetSaveSettingsButton`). Off for a caller whose writer does not read them |
| `imageWidth`, `imageHeight` | Save: the size of the picture being saved (`FileDialogOptions::SetImageSize`). A bitmap type's Settings then offer [another size](#the-pictures-size) for this save; `GetSaveImageSize()` is the size chosen |
| `imageIsDrawing` | Save: that picture is a drawing (`FileDialogOptions::SetDrawingSize`) - no pixel size of its own, `imageWidth` x `imageHeight` the size it is drawn at, and it is [drawn sharp at any](#a-drawing) |
| `width`, `height` | 900 × 600 by default; the size the user gave it, or the percentage of the screen chosen in ULTRA OS settings, [wins](#its-size) |

The result arrives through `onFileSelected(path)` (single modes),
`onFilesSelected(paths)` (`OpenMultiple`), or `GetSelectedFilePath()` /
`GetSelectedFilePaths()` once `ShowDialog`'s result callback reports
`DialogResult::OK`. `onDirectoryChanged(folder)` fires as the user moves
between folders.

## What the user can do

- **Open** accepts a selected file, a name typed into the name field, a path
  typed relative to the folder shown, or a double-click / Enter in the
  listing. A typed folder name opens that folder instead of accepting it. A
  typed name that is not a file gets a **File Not Found** notice and the
  dialog stays open on it, as the platforms' open dialogs do.
- **Typing a name filters the listing**: while the name field holds text the
  user typed, the listing shows only the files and folders whose name has it
  in (any case) - the file display's own filter-as-you-type
  (`UltraCanvasFilerWidget::SetNameFilter`), which narrows what was already
  read without reading the folder again. A path narrows by its last part. It
  holds in every folder the dialog then goes to, a name the dialog puts in
  itself (the file clicked, the type's extension) leaves it as typed, and
  emptying the field lists everything again.
- **Save** accepts any name in a folder that exists (a path typed into a
  folder that is not there gets a **Folder Not Found** notice), with the
  chosen file type's extension - see [Save names](#save-names). A name that is already a
  file gets a **Replace File** question first ("… already exists. Do you want
  to replace it?"), as the platforms' own save dialogs ask. **No** leaves the
  dialog open on that name. A caller that asks itself, or appends to the
  file, turns this off with `confirmOverwrite = false`
  (`FileDialogOptions::SetConfirmOverwrite(false)`).
- **Select folder** lists folders only. Select Folder (OK) answers the folder highlighted in
  the listing, else the folder being shown.
- A path is typed in the name field: a folder typed there (absolute, or
  relative to the folder shown) is opened on Return.

Keyboard handling (Tab order, Enter, Escape, mnemonics) is the same as every
modal dialog: see [UltraCanvasDialogKeyboard.md](UltraCanvasDialogKeyboard.md).

## Save names

The Save callback receives a path and nothing else, so an application picks
the format to write from the path's extension. The dialog therefore hands
back a name that carries the extension of the file type chosen under "Files
of type" - `ApplySaveExtension(name, type, offered)` in
`UltraCanvasModalDialog.h`, with PNG, JPEG (`jpg`, `jpeg`) and All files
offered:

| Typed | Chosen | Saved as |
|---|---|---|
| `photo` or `photo.` | PNG | `photo.png` |
| `photo.png`, `photo.PNG` | PNG | as typed |
| `photo.jpeg` | JPEG | as typed - any of the type's extensions stands |
| `photo.png` | JPEG | `photo.jpg` - another offered type's extension is swapped |
| `Report v1.2` | PNG | `Report v1.2.png` - an extension no type offers is kept |
| anything | All files (`*`) | as typed |

- The extension goes on **before** the Replace File question, so the question
  names the file that will be written: "picture" with PNG chosen asks about
  `picture.png`. The name field shows the name as it will be saved.
- Switching the type rewrites the name the same way ("photo.png" becomes
  "photo.jpg"), as the platforms' own save dialogs do.
- The dialog opens on the type of `defaultFileName` when the type the caller
  chose does not fit it (`FindFilterForName`): suggesting "holiday.jpg" with
  PNG first in the list opens on JPEG rather than saving "holiday.png".
- With filter toggles on, a name of any type that is on stands; any other
  takes the first one's extension.
- A name the file system cannot hold is refused with the reason ("… cannot
  be used as a file name: it contains ":"") and the dialog stays open on it,
  unless `validateNames` is off. `InvalidFileNameReason(name)` holds the
  rules for the system it runs on: empty, "." and "..", control characters
  and names over 255 (bytes on POSIX, UTF-16 units on Windows) everywhere;
  on Windows also `< > : " / \ | ? *`, a trailing dot or space, and the device
  names `CON`, `PRN`, `AUX`, `NUL`, `COM1`-`COM9`, `LPT1`-`LPT9` with any
  extension. `FileNameRules::Windows` / `Posix` check a name for the other
  system.
- Under All files a name without an extension stays without one, so there
  is no format to pick - unless a default extension is given
  (`FileDialogOptions::SetDefaultExtension("png")`, or
  `FileDialogConfig::defaultExtension`), which such a name then gets
  ("photo" -> "photo.png", `ApplyDefaultExtension`), before the Replace
  File question like the rest. Don't add a default extension of your own
  after the dialog: it would bypass that question. The framework's savers
  (`UCRasterDocument::SaveToFile`, `UltraCanvasFileLoader::SaveVectorDocument`)
  refuse a name without one with a message asking for an extension.
- The native dialogs follow the same rules. Windows is given the chosen
  type's extension as its default (`SetDefaultExtension`) - the caller's
  default extension when the type names none, or there are no filters - and
  the result is checked as above; the GTK chooser rewrites the name when the
  type changes and when it is accepted. Where that produces a different name
  that is already a file, they ask about replacing it - GTK leaves the
  chooser open on **No**, Windows cancels. The macOS panel already insists
  on one of the offered extensions; when none names one, it is given the
  default extension as its only one, other extensions still allowed, and
  adds it and asks itself. Android's document picker is offered the
  suggested name with the default extension added.

## The file icon

A Save dialog shows, big (64 pixels) at the left of the name and type rows
and with **Drag to Folder** written under it, the logo of the file it is
about to write - the type the name has with the chosen type's extension
(`GetSaveTypeName()`): a page with a folded corner and the extension on a
band in the colour the listing gives that type
(`UltraCanvasFileDragIcon::DrawDocumentGlyph`,
`UltraCanvasFilerWidget::GetTypeColors`), or this desktop's own icon for the
type while the listing shows those (Display > File icons = Host OS,
`DrawTypeIcon`). It changes as the name is typed and as the type is
switched: "photo" with JPEG chosen is a JPEG, and "notes.txt" under All files
a text file.

The icon is what RISC OS's save box has always had: **drag it onto a folder**
and that folder is where the file goes. While it is dragged, a badge with the
icon and the name follows the pointer, and the folder a release would choose
is shown the way a file drag shows it - framed in the listing (a folder entry,
or over empty space the folder the listing shows), highlighted in the folder
tree (a place or a drive). Released there, the dialog opens that folder; the
name stays as it was, so OK (or Return) then saves into it. A release over
anything else, over a file, or onto a folder inside an archive the listing is
browsing changes nothing, and Escape ends the drag without closing the
dialog.

Dragged **out of the dialog**, the icon carries on as a native drag
(`UltraCanvasWindowBase::StartNativeSaveDrag`): dropped on a folder of
UltraFiler - a folder of its listing, the empty space of the listing (the
folder it shows), or a folder row of its tree - that window names the folder
and the dialog opens it, exactly as a drop on its own listing does: the
breadcrumb, the listing and the tree all follow, and Save then writes there.
On Windows the drag carries a private clipboard format that the target
answers through `IDataObject::SetData`; on X11 it speaks XDS
(`XdndDirectSave0`), so a file manager that does too names its folder the
same way. A drop on anything that names no folder changes nothing. macOS has
no such drag yet (`StartNativeSaveDrag`; files that exist are dragged out
there, a file still to be saved is not): there the badge stops at the
dialog's border.

The icon is an element of its own, `UltraCanvasFileDragIcon`
(`UltraCanvasFileDragIcon.h`), for any other save box that wants one. It
carries a name, not a file: the elements under it are sent `DragEnter` /
`DragOver` / `DragLeave` with `dragMimeType` set to
`UltraCanvasFileDragIcon::kDragMimeType` and no `droppedFiles`, so nothing
that accepts files copies anything, and the release goes to `onDropped`,
which asks the target where the drop lands while it still shows it:

<!-- doc-check: std::shared_ptr<UltraCanvasContainer> row; std::shared_ptr<UltraCanvasFilerWidget> listing; std::shared_ptr<UltraCanvasTreeView> tree; void SaveInto(const std::string& folder); -->
```cpp
auto icon = CreateFileDragIcon("SaveIcon", "report.pdf", 0, 0, 32, 32);
icon->SetIconPainter([listing = listing.get()](IRenderContext* ctx, const std::string& name,
                                               bool isFolder, const Rect2Di& rect) {
    listing->DrawTypeIcon(ctx, name, isFolder, rect);
});
// The tree highlights the rows a drop can land on.
tree->onFilesDragAccept = [icon = icon.get()](TreeNode* node) {
    return node != nullptr && icon->IsDragging();
};
icon->onDropped = [listing = listing.get(), tree = tree.get()](UltraCanvasUIElement* target,
                                                               const Point2Di&) {
    for (UltraCanvasUIElement* e = target; e; e = e->GetParentContainer()) {
        if (e == listing) { SaveInto(listing->GetIncomingDropFolder()); return; }
        if (e == tree) {
            if (TreeNode* node = tree->GetDropTargetNode()) SaveInto(node->data.nodeId);
            return;
        }
    }
};
row->AddChild(icon);
```

A press that is released without moving is a click (`onClick`). A drag
taken out of the window and dropped on a folder another window or program
names goes to `onDroppedOnFolder`, with that folder:

<!-- doc-check: std::shared_ptr<UltraCanvasFileDragIcon> icon; void SaveInto(const std::string& folder); -->
```cpp
icon->onDroppedOnFolder = [](const std::string& folder) { SaveInto(folder); };
```

The window it is dropped on answers through the element under the pointer:
`UltraCanvasWindowBase::DeliverSaveDrop` hands that element a `Drop` with
`dragMimeType` = `kDragMimeType`, the name in `dragData` and
`UCEvent::dropFolderReply` set, at once rather than through the event queue,
and the element calls `dropFolderReply(folder)` while it runs. A file display
answers by itself (the folder under the pointer, never a remote drive's); a
tree answers through `onDropFolderOfNode` for a row `onFilesDragAccept`
accepts.

## Save settings

How a file is written is often a choice: JPEG's quality, PNG's compression,
whether a TIFF is LZW or Deflate. The **Settings** button at the end of a
Save dialog's type row (after "File type") shows the settings of the type being saved - a checkbox, a slider
or a list per setting - and stores them on OK. The dialog is the controls
alone: its title names the format ("PNG settings"), each setting's tooltip
says what it does, the controls make one column with a slider's value beside
it, and a rule parts the size (this save's) from the format's settings. For a picture of known size a
bitmap type's dialog also has the picture's size for this save
([The picture's size](#the-pictures-size)). The button is greyed out while
the type has nothing to set ("notes.txt", a name of no type, Radiance HDR
without a picture size), and its tooltip names the type. The dialog's **Defaults** button puts every setting back to
the format's default; Cancel keeps what was there.

Every text of the dialog is in the reader's language. A format describes
its settings in English - `FileSaveSettingSpec`'s `label` and `help`, a
choice's `label` - and the dialog shows each through `Tr`; a text the
catalogue does not have (a proper name such as LZW, a plugin's own format)
shows as written. The built-in formats' texts are named for the catalogue in
`UltraCanvasFileSaveSettings.cpp` (`SettingTextsForCatalogue`), and
`SaveSettingsLanguageTest` fails when a new setting's text is missing there.

The settings belong to the format, not to the dialog: they are kept per
format for **every application**, between runs, in `SaveSettings.conf` in the
UltraCanvas settings folder ([What it remembers](#what-it-remembers)), one
`<format>.<setting>=<value>` line for each setting the user has set. They are
reached through `UltraCanvasFileLoader` (`UltraCanvasFileSaveSettings.h` holds
the types):

| Call | |
|---|---|
| `HasSaveSettings(extensionOrPath)` | The type has settings. `"jpg"`, `".JPEG"`, `"photo.jpe"` and a whole path all name JPEG |
| `FindSaveFormat(extensionOrPath, format)` | The format: its name, extensions (the first is its key) and `FileSaveSettingSpec`s |
| `GetSaveSettings(extensionOrPath)` | Every setting's value: the user's where they set it, the default elsewhere |
| `HasStoredSaveSettings(extensionOrPath)` | The user has set any of them |
| `SetSaveSettings(settings)` / `ResetSaveSettings(extensionOrPath)` | Store (merged over what was there; a value is clamped or replaced by the default when it is not one the setting can hold, and a key the format lacks is dropped) / forget |
| `ShowSaveSettingsDialog(extensionOrPath, parent, onClosed)` | The settings dialog the Settings button opens; with `pictureWidth, pictureHeight, size` - or a `FileSavePicture`, which may be [a drawing](#a-drawing) - also the [Size row](#the-pictures-size), `onClosed` getting the size chosen; the `FileSavePicture` form takes a `fontSize` last, [the type size of a settings window](#opened-from-a-settings-window) it is opened from |
| `RegisterSaveFormat(format)` | A plugin's or an application's own format (or one replacing a built-in one: same first extension) |
| `GetImageExportOptions(path, options)` | The image writer's `UCImageSave::ImageExportOptions` for `path`, from its format's settings; `GetImageExportOptions(path, size, options)` at a [chosen size](#the-pictures-size) too |
| `SetImageExportOptions(options)` | The other way: `options.format`'s quality, compression, colour depth ... and transparency stored as that format's settings (not the size) |

Built in are the bitmap formats the image writer takes options for, each with
only the settings that writer honours: PNG (compression, colours, interlace,
transparency), JPEG (quality, progressive, optimised coding, subsampling),
WebP, AVIF, HEIF, JPEG XL and JPEG 2000 (quality, lossless, effort or speed,
bit depth), GIF (colours, dither, interlace), TIFF and OpenEXR (compression),
Netpbm (binary), TGA, PCX, SGI and Photoshop (RLE), DPX and Cineon (bit
depth). Every format that holds transparency also has *Keep transparency*,
which is all there is for BMP, Windows icon, QOI and Farbfeld: off, the picture
is laid on white. It is on to begin with, but for BMP: most programs show a
BMP's see-through parts black. HDR and FITS are written without options.

The bitmap export dialog (`UltraCanvasImageExportDialog`) is the other
place these values are edited: it opens every format on its save settings,
and on the format of the file name it is given, and its Save stores the
format's options back (`SetImageExportOptions`) - so it and the Save dialog's
Settings never disagree. It has no preview; an
application's export goes through `SaveFileDialog` and the save settings, as
UltraPaint's *Export with Options* does.

A writer reads them back. `UCRasterDocument::SaveToFile` does so itself when
the caller passes no options and the user has stored settings for the format
(until then it keeps the writer's own defaults), so UltraPaint's Save honours
the button with no change of its own. Any other writer asks:

<!-- doc-check: void WriteMyFormat(const std::string& path, int level, bool fast); -->
```cpp
// Once, at start-up: the format and what its writer can be told.
FileSaveFormat mine;
mine.name = "My format";
mine.extensions = {"myf"};
mine.settings = {
    FileSaveSettingSpec::Number("level", "Compression", 1, 9, 6, "9 writes the smallest file"),
    FileSaveSettingSpec::Toggle("fast", "Fast mode", false),
    FileSaveSettingSpec::Choice("profile", "Profile",
                                {{"web", "For the web"}, {"print", "For print"}}, "web")};
UltraCanvasFileLoader::RegisterSaveFormat(mine);

// When writing: whatever the Save dialog's Settings button stored.
auto write = [](const std::string& path) {
    const FileSaveSettings settings = UltraCanvasFileLoader::GetSaveSettings(path);
    WriteMyFormat(path, settings.GetInt("level", 6), settings.GetBool("fast"));
};
write("drawing.myf");
```

A setting key is letters, digits, `-` and `_`; a key with anything else could
not be read back from the file and is left out with a debug message. A caller
whose writer ignores the settings turns the button off
(`FileDialogOptions::SetSaveSettingsButton(false)`), so the dialog does not
offer a choice that changes nothing.

### The picture's size

A bitmap is often wanted at another size than the picture has - a smaller
copy for the web, an icon. When the caller tells the Save dialog how big the
picture is (`FileDialogOptions::SetImageSize(width, height)`, or
`FileDialogConfig::imageWidth` / `imageHeight`), the Settings of a **bitmap
type** start with a **Size** row: width × height in pixels, opened on the
picture's own size, and **Keep proportions** under it (on: change one side
and the other follows the picture's shape; off: both are free). The row is
there for every pixel format, so Radiance HDR and FITS - which have no settings
of their own - get a Settings dialog with the size alone. Defaults puts the
picture's size back with the rest.

With the size given, a line under the type says what is written. For a
**bitmap type** that is the pixels and the proportions,
`640 × 480 pixels (4:3)`, at the size chosen in the Settings once one is
chosen. For a **vector type** it is the proportions alone, `(4:3)`. The
proportions are the smallest whole numbers (16:9, 3:2). When those would be
long (1366 × 768 is 683:384) they are written as a decimal instead,
`(1.78:1)`. The types are told apart by the loader's inventory
(`UltraCanvasFileLoader::CanSaveImage`, `GetVectorSaveExtensions`). A type
that is neither, such as a text file, shows no line.

The size is **not** a setting of the format: it belongs to this picture, so
it is not stored and the next Save starts on the next picture's own size. It
comes back with the save instead:

<!-- doc-check: std::shared_ptr<UCRasterDocument> doc; -->
```cpp
FileDialogOptions opts;
opts.SetTitle("Save image as")
    .AddFilter("PNG", std::string("png"))
    .AddFilter("JPEG", std::vector<std::string>{ "jpg", "jpeg" })
    .SetImageSize(doc->GetWidth(), doc->GetHeight())
    .SetParentWindow(window.get());
UltraCanvasFileLoader::SaveFileDialog(opts, [doc](DialogResult r, const std::string& path,
                                                  const FileSaveImageSize& size) {
    if (r != DialogResult::OK) return;
    UCImageSave::ImageExportOptions options;   // the format's settings, at that size
    std::string error;
    if (!size.IsOriginal() && UltraCanvasFileLoader::GetImageExportOptions(path, size, options))
        doc->SaveToFile(path, error, &options);
    else
        doc->SaveToFile(path, error);           // the stored settings, if any
});
```

`FileSaveImageSize` is the picture's own size while `IsOriginal()` - nothing
chosen, or a type that is not a bitmap format. With the platform's save dialog
it comes from the [settings asked for after it](#after-the-platforms-save-dialog).
A dialog built directly reports it with
`UltraCanvasFileDialog::GetSaveImageSize()`, and
`ShowSaveSettingsDialog(extensionOrPath, pictureWidth, pictureHeight, size,
parent, onClosed)` offers the same row anywhere else. UltraPaint's Save As
passes its picture's size, and the media viewer's Save image as (UltraViewer)
its picture's.

#### A drawing

A drawing - an SVG, a page of shapes - has **no pixel size** of its own, so
`SetImageSize` has nothing to give; yet that is when a size is wanted most,
since it can be drawn at any. `SetDrawingSize(width, height)` gives the size
it is drawn at unless another is chosen (its size on the page at 96 DPI,
say): the Size row opens on it, Keep proportions keeps the drawing's shape,
and the tooltips say it is drawn sharp at any size. The caller draws it at
the size that comes back, not its picture stretched:

<!-- doc-check: int pageWidth = 0, pageHeight = 0; void DrawAt(const std::string& path, int width, int height); -->
```cpp
FileDialogOptions opts;
opts.SetTitle("Export drawing")
    .AddFilter("PNG", std::string("png"))
    .SetDrawingSize(pageWidth, pageHeight)
    .SetParentWindow(window.get());
const int w = pageWidth, h = pageHeight;
UltraCanvasFileLoader::SaveFileDialog(opts, [w, h](DialogResult r, const std::string& path,
                                                   const FileSaveImageSize& size) {
    if (r != DialogResult::OK) return;
    DrawAt(path, size.IsOriginal() ? w : size.width, size.IsOriginal() ? h : size.height);
});
```

`ShowSaveSettingsDialog(extensionOrPath, picture, size, parent, onClosed)`
takes the same as a `FileSavePicture` (`width`, `height`, `drawing`). The
media viewer offers an SVG this way and draws it again at the size chosen.

#### A preview of the file

Given the picture's pixels as well, the settings show what the file will look
like: a square part of it enlarged, left of it a small picture of the whole on which
that part is chosen with a *Zoom* list (1 to 5 times), and about how large the file will be. It is the file itself,
written in the background with the settings on the screen and read back, so it
follows every change of a control
([UltraCanvasExportPreview](UltraCanvasExportPreview.md)):

<!-- doc-check: int pageWidth = 0, pageHeight = 0; std::shared_ptr<UCImage> image; std::shared_ptr<VectorStorage::VectorDocument> drawing; -->
```cpp
FileDialogOptions forPicture;
forPicture.SetImageSize(image->GetWidth(), image->GetHeight())
          .SetPicturePixels(UltraCanvasFileLoader::PicturePixels(image));

FileDialogOptions forDrawing;                        // drawn again at each size chosen
forDrawing.SetDrawingSize(pageWidth, pageHeight)
          .SetPicturePixels(UltraCanvasFileLoader::DrawingPixels(drawing));
```

A program with pixels of its own gives a function that fills a
`FileSavePixels` (straight RGBA, top row first). It is called on the UI thread
and only when the settings are opened. `FileSavePicture::pixels` is the same
for `ShowSaveSettingsDialog`. A type this build cannot read back (or without
libvips) has its settings as before, without a preview.

#### After the platform's save dialog

The platform's save dialog, and the browser's, have no Settings button.
`UltraCanvasFileLoader::SaveFileDialog` therefore asks for a picture's
settings itself once such a dialog has answered with a name: the same window -
size, settings, preview - over `parentWindow`, for the type of the name. The
caller does nothing for it but give the picture's size (and its pixels, for the
preview), as for the button:

- **OK** hands `onResult` the path and the size chosen.
- **Cancel** cancels the save: `onResult` gets `DialogResult::Cancel`, nothing
  is to be written and the file does not join the recent ones. The path is
  there all the same, for a caller that says which file was not written; a
  dialog cancelled before that has none.
- **Not asked** for a type that is not a bitmap this build writes, without a
  picture size, or with `SetSaveSettingsButton(false)`.

A program that gets the name another way has the step alone:

<!-- doc-check: std::shared_ptr<UCImage> image; std::shared_ptr<UltraCanvasWindow> window; void Write(const std::string& path, const FileSaveImageSize& size); -->
```cpp
FileDialogOptions picture;
picture.SetImageSize(image->GetWidth(), image->GetHeight())
       .SetPicturePixels(UltraCanvasFileLoader::PicturePixels(image))
       .SetParentWindow(window.get());
const std::string path = "/home/me/photo.webp";
UltraCanvasFileLoader::AskSaveSettings(picture, path,
    [path](DialogResult r, const FileSaveImageSize& size) {
        if (r == DialogResult::OK) Write(path, size);
    });
```

#### Settings without effect

While *Lossless* is on, *Quality* says nothing about the picture, and the
dialog greys it out; the same goes for *Transparency quality* without
*Keep transparency*. A format of your own says so with
`FileSaveSettingSpec::UnusedWhen(otherKey, otherValue)`:

```cpp
auto quality = FileSaveSettingSpec::Number("quality", "Quality", 1, 100, 80)
        .UnusedWhen("lossless", "true");
```

A greyed setting keeps its value.

#### Opened from a settings window

The dialog is drawn in the theme's body size unless it is given another:
the last argument of the `FileSavePicture` overload, `fontSize`, draws its
captions, controls and buttons - the size fields and lists too - at the size
of the window it is opened from, its rows and columns scaled to match. The
Save dialog's Settings button passes its own. (Before 2026-11 the default was
a fixed 12 for the captions, checkboxes and buttons only, which drew them a
third larger than the fields beside them where the body text is smaller, as
on Windows.) Whatever the size, the window is as
wide as its captions and controls need, and the Defaults button as wide as
its label. A settings window built on `SettingsPageKit` opens it through
`SettingsPageKit::ShowSaveSettingsDialog(extensionOrPath, parent)`, which
passes the window's `SettingsPageKit::TextFontSize()` - UltraSnip's *File
type* page does. That is the theme's body size, the desktop's interface
font size, so where the desktop names none (12, as under Xvfb) the dialog
opened from a settings window is drawn at its own size:

<!-- doc-check: std::string pictureType; UltraCanvasWindowBase* settingsWindow = nullptr; -->
```cpp
// The type's settings, in the settings window's type size
SettingsPageKit::ShowSaveSettingsDialog(pictureType, settingsWindow);
// By hand, at a size of your own: no size row (a picture without a size), font size 10
UltraCanvasFileLoader::ShowSaveSettingsDialog(pictureType, FileSavePicture(), FileSaveImageSize(),
                                              settingsWindow, nullptr, 10.0f);
```

## Filter toggles

For an Open dialog whose filters are *kinds* of file rather than one format
each, a dropdown of long extension lists is hard to read. With
`filterToggles` set (`FileDialogOptions::SetFilterToggles(true)` through the
loader), the "File type" dropdown becomes a **Show** row of toggle
buttons, one per filter, labelled with the filter's description:

```cpp
FileDialogOptions opts;
opts.SetTitle("Open media").SetFilterToggles(true)
    .AddFilter("Images", imageExtensions)
    .AddFilter("Audio",  audioExtensions)
    .AddFilter("Video",  videoExtensions)
    .AddFilter("All files", std::vector<std::string>{ "*" })
    .SetParentWindow(parentWindow.get());
UltraCanvasFileLoader::OpenMultipleFilesDialog(opts, onPicked);
```

- Any number of buttons can be on. The listing shows the files that any
  button that is on matches. Folders and archives are always listed.
- All buttons start on except an "All files" (`*`) filter, which would match
  everything and make the others pointless. If every filter is `*`, they all
  start on.
- The last button that is on cannot be switched off, so the listing never
  goes empty.
- The extensions stay one hover away: the row's tooltip lists them per
  button, cut to 24 with a count for a long list.
- A native dialog has no toggles. `UltraCanvasFileLoader` hands it the same
  filters as a list, headed by an extra "All supported files" filter that
  matches every one of them.

`UltraCanvasMediaViewer`'s Open button is the reference use. It sorts every
extension the viewer opens into Images (bitmaps, vector drawings, 3D models),
Audio, Video, Documents and Text with the viewer's own `ClassifyFile`, and
leaves out a kind the build cannot show.

## Pinned folders

The tree opens with a **Pinned** section (a heart, expanded) holding the
folders pinned in UltraFiler's own tree - Pin > Treeview, or a folder dropped
on its Pinned section - in the order they were pinned, so a folder pinned once
is at hand in every application's Open and Save. Each is a folder row like a
place: a click opens it, it expands to the folders inside, and a file or the
Save dialog's icon can be dropped on it. The dialog only reads the pins
(`ReadFilerTreePins`, `UltraCanvasFilerPins.h`, from `favorites.txt` in
UltraFiler's folder of the UltraCanvas settings folder); pinning and unpinning
are UltraFiler's. A pin whose folder is not there is left out - one on a drive
that does not answer within 0.7 seconds too, so a network drive that is
switched off does not hold the dialog up - the folders pinned to UltraFiler's
Favorites view are not shown, and with nothing pinned the section is not there.

## What it remembers

The view, the order of the listing, [the window size](#its-size) once the user
has changed it, the Details column widths and the last used folder are kept between showings in `FileDialog.conf` in the UltraCanvas settings
folder (`UltraCanvasFileDialogSettings.h`); the [save settings](#save-settings)
are in `SaveSettings.conf` beside it. That folder is
`%APPDATA%\UltraCanvas` on Windows, `~/Library/Application Support/UltraCanvas`
on macOS, and `$XDG_CONFIG_HOME/UltraCanvas` (else `~/.config/UltraCanvas`)
elsewhere. Every application shares the file. The last used folder is either
one for all applications (Global) or kept per application (Individual); ULTRA
OS settings switches between them. A caller that names an
`initialDirectory` always opens there. The file is rewritten only when a
close changed something in it; a file that cannot be written or read is
reported once per run on `debugOutput`, and the dialog carries on with the
defaults.

### Its size

ULTRA OS settings has the choice on *Files > File dialogs*, under *Window size*:

| Choice | The dialog opens at |
|---|---|
| **Customised** (the default) | The width and height set there, 900 × 600 until then. A dialog dragged to another size keeps it: the next one, in any application, opens at that (not at a maximized one: the next opens at the size it had before) |
| **Percentage of the screen** | That share, 30 to 95 %, of the width and height of the monitor its window is on. A dialog dragged to another size is for that time only, and the customised size is kept for when the choice is set back |

Either way it is no larger than the monitor, where the buttons would be off its
edge, and no smaller than 520 × 380. In the file these are `size.mode`
(`custom` or `percent`), `size.percent`, `width` and `height`;
`FileDialogSettings::SizeOn(screen)` is the size for a monitor:

```cpp
FileDialogSettings::Update([](FileDialogSettings& s) {
    s.sizing = FileDialogSizing::PercentOfScreen;
    s.percent = 60;
});
Size2Di size = FileDialogSettings::Load().SizeOn(Size2Di(1920, 1080));   // 1152 x 648
```

## Native or framework

The system dialogs together (message boxes, input, print) are described in
[UltraCanvasSystemDialogs.md](UltraCanvasSystemDialogs.md).

`UltraCanvasDialogManager::SetUseNativeDialogs(bool)` decides for the whole
application: message boxes and `UltraCanvasFileLoader`'s file dialogs follow
it together. An application that wants this dialog for files but the
platform's message boxes builds the dialog itself as above. UltraViewer,
UltraCleaner, UltraAIApp and UltraAuthenticator leave native dialogs off.
The platforms' save dialogs have neither the file icon nor the Settings
button: a picture's settings are [asked for after them](#after-the-platforms-save-dialog).

The platform's Open, Save and Select Folder windows take the application's
look, light or dark, which may be the application's own choice and not the
desktop's: on Linux a GTK theme that has the look is chosen (the desktop's,
its `-dark` sibling, or the built-in Adwaita) and its dark half asked for; on
Windows the process sets its preferred app mode (Windows 10 1903 and later);
on macOS each panel is given the appearance. It is done before every dialog,
so a look changed while the program runs is followed.

On iOS the platform's Open dialog asks first where a picture is, when the
filters name JPEG: *Photo library* or *Files*. A phone's photos are in the
first, and its picker needs no permission; the application gets copies of the
chosen ones, HEIC photos as JPEG.

In a browser (an Emscripten build) the loader's Open and Save are the
browser's whichever is chosen, since neither dialog can reach the visitor's
disk: Open is the browser's file picker and answers a copy of the picked
file in the virtual filesystem, and Save asks only the name and answers a
path there whose every write the browser downloads (the *Open / Save
dialogs* row of [UltraCanvasWebAssembly.md](UltraCanvasWebAssembly.md)).
The application reads and writes those paths as any others.
