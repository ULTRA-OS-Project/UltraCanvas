# UltraCanvas Start Page Documentation

<!-- doc-check: void OpenSite(const std::string& dir); void PickFolder(); std::shared_ptr<UltraCanvas::UltraCanvasWindow> window; -->

## Overview

**UltraCanvasStartPage** is the page an application shows when it has
nothing open yet: a title, the reason this page and not the thing itself,
the entries opened last as buttons, the one action that opens an existing
thing, a section of the application's own fields for making a new one, and
a status line that says why something could not be done.

Started with no argument - a double-click on Windows - a program that
needs a file or a folder used to print its usage into a console that closed
before it could be read, which looked like a crash. UltraPress's start
window (a site folder) and UltraFIBU's (a bookkeeping file) are both this
page with their own words and their own "new" fields.

**File Location**: `include/UltraCanvasStartPage.h`
**Version**: 1.7.1
**Base Class**: `UltraCanvasContainer`
**Author**: UltraCanvas Framework

## Features

- ✅ Parts laid out **top to bottom in the order they are added**, at the
  width the page was made with; `PreferredHeight()` is what the window
  holding it should be
- ✅ A **section of the application's own fields**, laid out row by row:
  a captioned field, a note, a button (`AddField`, `AddNote`, `AddButton`)
- ✅ **Recent entries** as buttons: the last path part and the whole entry,
  shortened in the middle where it does not fit (the drive and the name
  stay), the whole entry as the tooltip
- ✅ On a wide page, the **title and the hint in a column of their own** at
  the left (the constructor's `sideWidth`), the parts beside them from the top
- ✅ The **application's logo above the title** (`SetLogo`): an SVG or an
  image in a square at the margin, the title and the hint under it
- ✅ **Recent files as tiles** (`SetRecentTiles`): a picture of each file
  from the file preview providers, drawn one per tick after the page shows
  (an icon of the caller's until then), the name under it, a row of six
- ✅ **A tile's name whole, at any length, in the theme's font**: wrapped
  onto as many lines as it has (inside a word too long for one, without a
  hyphen the name does not have), every tile of a row as tall as the row's
  longest name needs; fitted again when the theme's font or text size changes
- ✅ **More recent files in a scrolled box**: `SetRecentTiles`' `visibleRows`
  puts more rows than that in a box with a scrollbar (2.5: two rows and half
  of the third, which says there is more)
- ✅ **A name of the application's under a tile** (`StartPageRecentTiles::nameFor`):
  UltraFIBU tells two `buch.db` apart by their folders
- ✅ **A second button beside the action** (`AddActionBeside`): "Show more
  recent files" at the right of "Open a file...", the action narrowed to
  make room
- ✅ **A choice as tiles** (`AddTiles`): an icon above each text, clicked as
  a whole, three to a row; the text whole, a row as tall as its longest needs
- ✅ The **action** as the theme's primary button, with a muted note under it
- ✅ A **section** for the application's own fields: a heading and a
  container of the named height, the fields placed in it from (0, 0)
- ✅ A **status line**, muted or in the theme's error colour
- ✅ Everything follows the framework theme (`UltraCanvasTheme`): light or
  dark, the headings and notes by their label variant
- ✅ **Every text at the theme's size**: the headings at its heading size,
  the notes, captions, buttons and tile texts at its body size, the title
  and the hint a fixed number of times that - Segoe UI 9 on Windows, the
  host's text scale, an application's own theme
- ✅ **Nothing cut at a larger text size**: each part is as tall as its text
  needs in that font (never shorter than it was designed), and when the
  theme changes the page lays itself out again and says so
  (`onHeightChanged`), for the window sized to it
- ✅ **No text cut, whatever its length**: a caption, a heading, a note or a
  title in a language with longer words goes on to more lines instead of
  ending in an ellipsis

## Header Include

```cpp
#include "UltraCanvasStartPage.h"
```

## Class Reference

```cpp
explicit UltraCanvasStartPage(const std::string& identifier, int width, int sideWidth = 0);

void SetTitle(const std::string& text);
void SetHint(const std::string& text);                       // up to three lines
std::shared_ptr<UltraCanvasImageElement> SetLogo(const std::string& imagePath, int size = 64);   // above the title
void SetRecent(const std::string& heading, const std::vector<std::string>& entries,
               std::function<void(const std::string&)> onPick, int shown = 5);
void SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                    std::function<void(const std::string&)> onPick, int shown = 6, int perRow = 6,
                    std::function<std::string(const std::string&)> iconFor = nullptr,
                    float visibleRows = 0.0f);              // more rows: a box that tall, scrolled
void SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                    std::function<void(const std::string&)> onPick,
                    const StartPageRecentTiles& options);   // shown, perRow, iconFor, nameFor, visibleRows
std::shared_ptr<UltraCanvasContainer> AddTiles(const std::string& heading, const std::vector<StartPageTile>& tiles,
                                               int perRow = 3);     // StartPageTile: text, icon, tooltip, onClick
int TileWidth(int perRow) const;
static int TileGap();                                        // 12
std::shared_ptr<UltraCanvasButton> AddAction(const std::string& text, std::function<void()> onClick,
                                             const std::string& note = std::string(), bool primary = true);
std::shared_ptr<UltraCanvasButton> AddActionBeside(const std::string& text, std::function<void()> onClick,
                                                   int width = 0);   // 0: a third of the column
std::shared_ptr<UltraCanvasContainer> AddSection(const std::string& heading, int height = 0);
int AddField(const std::string& caption, const std::shared_ptr<UltraCanvasUIElement>& input,
             int captionWidth = 190);                        // a row of the current section
std::shared_ptr<UltraCanvasLabel> AddNote(const std::string& text, int height = 40);
std::shared_ptr<UltraCanvasButton> AddButton(const std::string& text, std::function<void()> onClick,
                                             int width = 0);  // 0: the column
static int RowHeight();                                      // 34
std::shared_ptr<UltraCanvasLabel> AddStatusLine();
void Say(const std::string& text, bool error);

int PreferredHeight() const;
std::function<void()> onHeightChanged;   // PreferredHeight() changed after a new layout: size the window again
void Refit();                            // lay out again, after changing a text the page gave out (a note's)
int Width() const;
static int Margin();            // the content column's distance from the edge
static int SideGap();           // 40: between the title's column and the content's
int SideWidth() const;
int ContentLeft() const;        // where the content column starts
int ContentWidth() const;       // the column's width: the sections are this wide
```

## Usage

A start window: the page in a window of its preferred height. The
application keeps the recent list itself (a list in its settings file,
`UltraCanvasAppSettings.h`) and decides what a picked entry means.

```cpp
auto page = std::make_shared<UltraCanvas::UltraCanvasStartPage>("start", 620);
page->SetTitle("UltraPress");
page->SetHint("No site is open yet. Open a site folder, or create a new site.");
page->SetRecent("Opened last", {"/home/erika/sites/shop", "/home/erika/sites/blog"},
                [](const std::string& dir) { OpenSite(dir); });
page->AddAction("Open a site folder\xE2\x80\xA6", []() { PickFolder(); },
                "A folder with a site.json in it.");

// The application's own fields for a new site: a section the page lays
// out row by row - the caption at the left, the input beside it as wide as
// the rest of the column, a button, a note under them.
page->AddSection("A new site");
auto name = UltraCanvas::CreateTextInput("name", 0, 0, 0, 0);
page->AddField("Site name", name, 96);
page->AddButton("Create it in a folder\xE2\x80\xA6", []() { PickFolder(); }, 300);
page->AddNote("The starter site goes into the folder you choose; an empty or a new one.");

page->AddStatusLine();
window->AddChild(page);
window->SetWindowSize(page->Width(), page->PreferredHeight());
```

A page in a wide tab - UltraOffice's Start tab - puts the title and the
hint at the left and shows the recent files and the new things as tiles:

```cpp
auto wide = std::make_shared<UltraCanvas::UltraCanvasStartPage>("office-start", 1100, 300);
wide->SetTitle("UltraOffice");
wide->SetHint("Documents, spreadsheets and presentations in one window.");
wide->SetRecentTiles("Recent", {"/home/erika/Brief.odt", "/home/erika/Budget.ods"},
                     [](const std::string& path) { OpenSite(path); }, 6, 6,
                     [](const std::string&) { return std::string("media/icons/office/document.svg"); });
wide->AddTiles("Start something new",
               {{"New document", "media/icons/office/document.svg", "An empty document", [] {}},
                {"New spreadsheet", "media/icons/office/spreadsheet.svg", "An empty spreadsheet", [] {}},
                {"New presentation", "media/icons/office/presentation.svg", "An empty presentation", [] {}}},
               3);
```

The application's logo above the title - in the title's column on a wide
page, above everything on a narrow one:

```cpp
wide->SetLogo("media/appicon/UltraOffice.svg", 72);          // 72 px square; "" takes it away again
```

All the recent files - up to fifty - in a box two and a half rows tall, and
the button that shows them beside the action:

```cpp
std::vector<std::string> fifty;   // the application's recent list
wide->SetRecentTiles("Recent", fifty, [](const std::string& path) { OpenSite(path); }, 50, 6, nullptr, 2.5f);
wide->AddAction("Open a file...", []() { PickFolder(); });
wide->AddActionBeside("Show fewer recent files", []() { /* build the page again with one row */ });
```

With every choice in one place - a name of the application's under each tile:

```cpp
UltraCanvas::StartPageRecentTiles tiles;
tiles.shown = 5;
tiles.perRow = 5;
tiles.iconFor = [](const std::string&) { return std::string("media/appicon/UltraFIBU.svg"); };
tiles.nameFor = [](const std::string& path) { return path; };   // e.g. the file's name and its folder's
wide->SetRecentTiles("Zuletzt geöffnet", {"/home/erika/Kunden 2026/buch.db"},
                     [](const std::string& path) { OpenSite(path); }, tiles);
```

Why something could not be done goes on the status line:

```cpp
page->Say("\"/home/erika/sites/old\" holds no site any more.", true);   // the theme's error colour
page->Say("Creating the site\xE2\x80\xA6", false);                        // muted
```

## Notes

- A recent tile shows the file's name without its extension, whole: in
  the theme's body font (`ThemeTextRole::Body`, which the label follows),
  centred, on as many lines as it needs. The page measures the names when
  the tiles are made - on a surface of its own, so before it is in a
  window - and gives every tile of a row the height of the row's longest
  name; `PreferredHeight()` and the parts added after count with that. A
  row of short names stays short. The picture and the tooltip's whole path
  tell the rest. The pictures are kept while a file is unchanged, so the
  page rebuilt shows them at once.
- **Sizes.** No text on the page has a size of its own. The section and
  list headings are the theme's heading size (`ThemeTextRole::Heading`) and
  the notes, the fields' captions, the status line, the buttons and the
  tiles' texts its body size, all by following the theme; the title is the
  body size 22/12 times over and the hint 14/12 (30/12 and 15/12 in a column
  of their own), which is 22 and 14 pt at the bundled 12 pt font the page
  was drawn for. The title stays one line and whole: where that size would
  not fit its column (a narrow side column, a very large text size) it is
  as large as fits, the body size at least - and a title too long even at
  that size goes on to a second line.
- **Heights.** Each part is as tall as its text needs in that font, measured
  on a surface of the page's own - so before the page is in a window - and
  never shorter than at the bundled font: a heading 24 px, a row
  `RowHeight()`, the hint three lines' room, the note under the action 40 px,
  the status line 44 px, a note what `AddNote` was given. A hint, a message
  or a note of more lines than that takes them and moves what is under it.
- **Widths.** A field's caption wider than the width `AddField` was given
  widens the captions' column of its section, so the inputs stay in line; a
  section's button and the button beside the action are as wide as asked and
  wider where their text needs it; an input with a size of its own is larger
  by as much as the theme's text is larger than the bundled 12 pt.
- **No text is cut.** The captions' column grows to half the row at most
  (or the width asked for, where that is more), so an input keeps a width to
  type in. A caption that needs more - a long word in another language, a
  large text size - goes on as many lines as it takes: its row is as tall as
  they are, its input sits in the middle of them, and the rows under it
  move. A heading longer than the column has a second line the same way.
  The hint, the notes and the status line wrap at words, and inside a word
  where one alone is wider than their column. A button's text is one line:
  the buttons widen to it, up to the column (a recent entry too long for its
  button loses its middle and has the whole path as its tooltip).
- **The same on every window.** The page measures on a surface of its own
  at one pixel a unit; a window draws at 1.25 to 3 device pixels a unit on a
  scaled Windows display or a Retina one. A text measures the same on both
  - the framework pins the resolution and takes glyph advances unhinted -
  and `StartPageTest` lays every label of a page out on surfaces at those
  scales on each system's CI row, at three text sizes.
- **A new layout.** The page keeps its parts and lays them out again from
  the top when the theme changes (`OnThemeChanged`: another font, the host's
  text size), after `SetHint`, `Say` and `SetLogo`, and on `Refit()` - which
  an application calls after changing a text the page gave it (the label
  `AddNote` returns). When that changed `PreferredHeight()`,
  `onHeightChanged` is called: a window sized to the page sizes itself again
  (capture the window raw, not as a `shared_ptr`).

```cpp
page->onHeightChanged = [raw = window.get(), page = page.get()]() {
    raw->SetWindowSize(page->Width(), page->PreferredHeight());
};
```

- `SetLogo` can be called at any time: on a page with a side column only
  the title and the hint move down, on a page without one every part added
  so far moves with them. The logo is fitted into its square whole
  (`ImageFitMode::Contain`) and carries the title as its accessible name; a
  second call replaces it, and a path with no file at it adds nothing - the
  title stays at the top rather than under an empty square.
- The page is a container with absolute children; add it to a window at
  (0, 0) and size the window to `Width()` by `PreferredHeight()`.
- The hint has room for three lines: a folder's full path and what was
  wrong with it. A longer one has the lines it needs.
- A section grows with the rows `AddField`, `AddNote` and `AddButton` put
  in it, `RowHeight()` tall - taller where the theme's text is larger - with
  10 px between them, until the next part is added; an input with a width of its own (a date picker, a dropdown) keeps
  its size, one without gets the rest of the column. A section made with a
  height is the application's to lay out from (0, 0) in the container
  `AddSection` returns, `ContentWidth()` wide.
