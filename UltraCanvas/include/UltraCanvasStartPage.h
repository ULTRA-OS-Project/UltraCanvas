// UltraCanvas/include/UltraCanvasStartPage.h
// The page an application shows when it has nothing open yet: a title, the
// reason this page and not the thing itself, the entries opened last as
// buttons, the one action that opens an existing thing, a section of the
// application's own fields for making a new one, and a status line that
// says why something could not be done. UltraPress's start window (a site
// folder) and UltraFIBU's (a bookkeeping file) are both this page with
// their own words and their own "new" fields.
//
// The page lays its parts out top to bottom in the order they are added,
// at the width it was made with, and PreferredHeight() is what the window
// that holds it should be. Everything on it follows the framework theme
// (UltraCanvasTheme): the headings and notes by their label variant, the
// action as the primary button, the recent entries as standard ones - and
// every text is in the theme's font at the theme's size (the headings at
// its heading size, the notes, captions, buttons and tile texts at its body
// size, the title and the hint a fixed number of times that). Each part is
// as tall as its text needs in that font and never shorter than it was
// designed, so nothing is cut at a larger text size or under a font with
// taller lines; when the theme changes the page lays itself out again and
// tells the window through onHeightChanged.
//
// The application's own fields go into a section (AddSection), a container
// as wide as the page's content column that grows with what is put in it:
// a captioned field (AddField - the caption at the left, the input beside
// it, as wide as the rest of the column unless it has a width of its own),
// a note or a line of text across it (AddNote), a button (AddButton). The
// rows take the page's row height, so no application lays out a form by
// hand; a section made with a height holds what the application places in
// it from (0, 0) itself.
//
// doc-check: void OpenSite(const std::string& dir); void PickFolder();
// doc-check: std::shared_ptr<UltraCanvas::UltraCanvasWindow> window;
// doc-check: example
//   auto page = std::make_shared<UltraCanvas::UltraCanvasStartPage>("start", 620);
//   page->SetTitle("UltraPress");
//   page->SetHint("No site is open yet. Open a site folder, or create a new site.");
//   page->SetRecent("Opened last", {"/home/erika/sites/shop"},
//                   [](const std::string& dir) { OpenSite(dir); });
//   page->AddAction("Open a site folder\xE2\x80\xA6", []() { PickFolder(); },
//                   "A folder with a site.json in it.");
//   page->AddSection("A new site");                                   // the app's own fields
//   auto name = UltraCanvas::CreateTextInput("name", 0, 0, 0, 0);
//   page->AddField("Site name", name, 96);                             // caption, the input beside it
//   page->AddButton("Create it in a folder\xE2\x80\xA6", []() { PickFolder(); }, 300);
//   page->AddNote("The starter site goes into the folder you choose.", 40);
//   page->AddStatusLine();
//   page->Say("The folder could not be read.", true);
//   window->AddChild(page);
//   window->SetWindowSize(620, page->PreferredHeight());
//
// A page wide enough for it puts the title and the hint in a column of
// their own at the left (the constructor's `sideWidth`), the parts beside
// them from the top; the entries opened last can be tiles with a picture of
// each (SetRecentTiles), and a choice of a few things a row of tiles with
// an icon each (AddTiles):
//
// doc-check: example
//   auto wide = std::make_shared<UltraCanvas::UltraCanvasStartPage>("start", 1100, 260);
//   wide->SetTitle("UltraOffice");
//   wide->SetHint("Documents, spreadsheets and presentations in one window.");
//   wide->SetRecentTiles("Recent", {"/home/erika/Brief.odt"},
//                        [](const std::string& path) { OpenSite(path); });
//   wide->AddTiles("Start something new",
//                  {{"New document", "media/icons/office/document.svg", "", [] {}},
//                   {"New spreadsheet", "media/icons/office/spreadsheet.svg", "", [] {}}});
//
// The application's logo goes above the title (SetLogo), in the title's
// column on a wide page:
//
// doc-check: example
//   auto branded = std::make_shared<UltraCanvas::UltraCanvasStartPage>("start", 1100, 260);
//   branded->SetTitle("UltraOffice");
//   branded->SetLogo("media/appicon/UltraOffice.svg", 72);
//
// Version: 1.7.2 - the title set smaller for its column does fit it: a quarter point less until it does
//                  (the size by proportion alone was a pixel or two wide in some fonts, and the title wrapped)
// Version: 1.7.1 - no text cut, whatever its length: a field's caption that needs more than half its row,
//                  a heading longer than the column and a title too long even at the body size go on to
//                  more lines; the hint, the notes and the status line break inside a word wider than
//                  their column
// Version: 1.7.0 - every text at the theme's size, every part as tall as its text needs: the page keeps
//                  its parts and lays them out again on a theme change (and after SetHint, Say, SetLogo,
//                  Refit); onHeightChanged; AddTiles' texts whole like the recent names
// Version: 1.6.0 - a recent tile's name in the theme's body font, whole at any length: a row of tiles is as
//                  tall as its longest name needs, and is fitted again when the theme changes (OnThemeChanged)
// Version: 1.5.0 - SetLogo: the application's logo above the title
// Version: 1.4.0 - StartPageRecentTiles: SetRecentTiles with a name of the caller's under each tile (nameFor)
// Version: 1.3.0 - AddActionBeside; SetRecentTiles' visibleRows: more rows in a box with a scrollbar
// Version: 1.2.0 - the title and hint in a column at the left (sideWidth); SetRecentTiles, AddTiles
// Version: 1.1.1 - a recent entry too long for its button loses its middle, not its end
// Version: 1.1.0 - AddField, AddNote and AddButton lay out a section's rows; a section grows with them
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasImageElement;

    // One tile of AddTiles: an icon above its text, the whole tile a button.
    struct StartPageTile {
        std::string text;
        std::string icon;        // an SVG or image path; empty: the text alone
        std::string tooltip;
        std::function<void()> onClick;
    };

    // How SetRecentTiles shows the entries: how many, how many to a row, the
    // icon until a picture is drawn, the name under each, and the rows seen
    // before a scrollbar.
    struct StartPageRecentTiles {
        int shown = 6;
        int perRow = 6;
        std::function<std::string(const std::string& entry)> iconFor;
        // The name under the picture; absent: the last path part without
        // its extension.
        std::function<std::string(const std::string& entry)> nameFor;
        float visibleRows = 0.0f;
    };

    class UltraCanvasStartPage : public UltraCanvasContainer {
    public:
        // A page `width` wide at (0, 0); it grows downward as parts are added.
        // With a `sideWidth`, the title and the hint are a column that wide at
        // the left, and every other part goes beside it from the top.
        explicit UltraCanvasStartPage(const std::string& identifier, int width, int sideWidth = 0);

        // The heading at the top - one line, whole: as large as fits its
        // column where the theme's text is very large - and the sentence
        // under it that says why this page is showing (room for three lines,
        // more if it has more).
        void SetTitle(const std::string& text);
        void SetHint(const std::string& text);

        // The application's logo above the title: the picture at `imagePath`
        // (an SVG or an image) in a square `size` px wide at the margin, the
        // title and the hint moved down by it - and, on a page without a side
        // column, every part added so far. It is named after the title for a
        // screen reader. An empty path, or one with no file at it, takes the
        // logo away again and leaves the title at the top. Returns the image;
        // null without one.
        std::shared_ptr<UltraCanvasImageElement> SetLogo(const std::string& imagePath, int size = 64);

        // The entries opened last, the first one first, each a button that
        // shows its last path part and the whole entry (shortened in the
        // middle where it does not fit, so the drive and the last part stay;
        // the whole entry as the tooltip) and calls `onPick` with the entry.
        // At most `shown` of them; nothing is added for an empty list.
        void SetRecent(const std::string& heading, const std::vector<std::string>& entries,
                       std::function<void(const std::string&)> onPick, int shown = 5);

        // The same entries as tiles, `perRow` to a row: a picture of each file
        // (the file preview providers' thumbnail, drawn one per tick after the
        // page is shown; `iconFor`'s icon until then, or for good where none
        // can be drawn) above its name without the extension, the whole entry
        // as the tooltip. At most `shown` of them; nothing is added for an empty list.
        // The name is in the theme's body font and shown whole, on as many
        // lines as it needs (broken inside a word too long for one): every
        // tile of a row is as tall as the row's longest name asks, and when
        // the theme changes the rows are fitted to its font again, the parts
        // under them moving with it.
        // With `visibleRows`, more rows than that are in a box that tall
        // (2.5: two rows and half of the third, so it shows there is more)
        // with a scrollbar.
        void SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                            std::function<void(const std::string&)> onPick, int shown = 6, int perRow = 6,
                            std::function<std::string(const std::string&)> iconFor = nullptr,
                            float visibleRows = 0.0f);
        // The same with every choice in one place, a name of the caller's
        // under each tile among them.
        void SetRecentTiles(const std::string& heading, const std::vector<std::string>& entries,
                            std::function<void(const std::string&)> onPick, const StartPageRecentTiles& options);

        // A heading and tiles, `perRow` to a row: each an icon above its
        // text, clicked as a whole. The text is in the theme's body font,
        // bold, and whole: a row of tiles is as tall as its longest text
        // needs (two lines at least). Returns the container that holds them.
        std::shared_ptr<UltraCanvasContainer> AddTiles(const std::string& heading, const std::vector<StartPageTile>& tiles,
                                                       int perRow = 3);
        // A tile's width at `perRow` to a row of the content column, and the
        // gap between tiles.
        int TileWidth(int perRow) const;
        static int TileGap() { return 12; }

        // A second button on the row of the action added last, at its right
        // (`width` wide; 0: a third of the column - wider where its text
        // needs it), the action narrowed to make room: "Show more recent
        // files" beside "Open a file...". Styled as the secondary action;
        // null when the part added last is not an action, or has one.
        std::shared_ptr<UltraCanvasButton> AddActionBeside(const std::string& text, std::function<void()> onClick,
                                                           int width = 0);

        // The action that opens an existing thing: the primary button, as
        // wide as the column, and a muted note under it when `note` is
        // given. Returns the button.
        std::shared_ptr<UltraCanvasButton> AddAction(const std::string& text, std::function<void()> onClick,
                                                     const std::string& note = std::string(), bool primary = true);

        // A section for the application's own fields: a heading and a
        // container as wide as the content column. With a `height` the
        // application places its fields in it from (0, 0) itself; without
        // one the section grows with the rows the three calls below add to
        // it (the section added last, until the next part is added).
        std::shared_ptr<UltraCanvasContainer> AddSection(const std::string& heading, int height = 0);
        // A row of the current section: `caption` in a label `captionWidth`
        // wide at the left, `input` beside it - as wide as the rest of the
        // column and a row tall unless it has a width of its own, in which
        // case it keeps its size (and is larger by as much as the theme's
        // text is larger than the bundled 12 pt). Where a caption needs more than its width
        // in the theme's font, the captions of the section are that much
        // wider, so the inputs stay in line. Returns the row's y in the section.
        int AddField(const std::string& caption, const std::shared_ptr<UltraCanvasUIElement>& input,
                     int captionWidth = 190);
        // A line of text across the current section, muted and wrapping, at
        // least `height` tall and taller where its text needs more lines: a
        // note under the fields, or the reason a button is greyed (set its
        // text later; Refit() if that may need more room). Returns the label.
        std::shared_ptr<UltraCanvasLabel> AddNote(const std::string& text, int height = 40);
        // A button in the current section, `width` wide (0: the column) and
        // wider where its text needs it, styled as the secondary action.
        // Returns the button.
        std::shared_ptr<UltraCanvasButton> AddButton(const std::string& text, std::function<void()> onClick,
                                                     int width = 0);
        // The row height the page lays fields and buttons out with - the
        // least: where the theme's text is larger the rows are taller.
        static int RowHeight() { return 34; }

        // The status line, placed where it is added - last, as a rule; Say
        // writes it, muted, or in the theme's error colour.
        std::shared_ptr<UltraCanvasLabel> AddStatusLine();
        void Say(const std::string& text, bool error);

        // What the window holding the page should be, for everything added.
        int PreferredHeight() const;
        int Width() const { return width_; }
        // Called when PreferredHeight() changed after the page was laid out
        // again - the theme's font or text size, a hint or a message longer
        // than its room: the window sized to it sizes itself again.
        std::function<void()> onHeightChanged;
        // Lays the page out again for what its texts need now: after the
        // application changed a text the page gave it (a note's, a button's).
        void Refit() { Relayout(); }

        // The theme changed: every text takes its size and the page is laid
        // out again.
        void OnThemeChanged(const UltraCanvasTheme& theme) override;
        // The margin the content column keeps from the page's edge, and the
        // column's width: for a field laid out beside the page's own parts.
        static int Margin() { return 24; }
        // Between the title's column and the content's.
        static int SideGap() { return 40; }
        int SideWidth() const { return sideWidth_; }
        // Where the content column starts, and how wide it is.
        int ContentLeft() const { return Margin() + (sideWidth_ > 0 ? sideWidth_ + SideGap() : 0); }
        int ContentWidth() const { return width_ - ContentLeft() - Margin(); }

    private:
        // One thing in a column, under the one added before it.
        struct Part {
            std::shared_ptr<UltraCanvasUIElement> element;
            int gap = 0;                 // under it, to the next
            // Sizes the element for the theme as it is now and returns its
            // height; none: the height it has.
            std::function<int()> fit;
            std::vector<std::shared_ptr<UltraCanvasUIElement>> beside;   // on its row: they take its y
            int besideWidth = 0;         // an action's button beside it: the width asked for
        };
        // A section that grows with its rows.
        struct Section {
            std::shared_ptr<UltraCanvasContainer> box;
            std::vector<Part> rows;
            // The fields' captions with the widths asked for, and how much
            // wider the widest of them needs its column in the theme's font.
            std::vector<std::pair<UltraCanvasLabel*, int>> captions;
            int captionGrowth = 0;
        };
        // Tiles in rows, each row as tall as its longest text needs.
        struct TileGrid {
            std::shared_ptr<UltraCanvasContainer> grid;
            std::shared_ptr<UltraCanvasContainer> box;   // the scrolled box around it, if any
            std::vector<std::pair<std::shared_ptr<UltraCanvasUIElement>, std::shared_ptr<UltraCanvasLabel>>> tiles;   // card, text
            int perRow = 1;
            float visibleRows = 0.0f;
            int gridWidth = 0;
            int tileWidth = 0;
            int textWidth = 0;
            int tileBase = 0;    // a tile without its text: padding, picture, gap
            int leastText = 0;   // the text's room at least
        };

        void Grow(int height);
        // Adds the part to the content column: placed under the last one.
        void Append(Part part);
        std::shared_ptr<UltraCanvasLabel> AppendHeading(const std::string& id, const std::string& text);
        // Lays a column out from `y` down and returns where it ends.
        int LayoutColumn(std::vector<Part>& parts, int y);
        int LayoutSection(size_t index);
        // Adds the row to the growing section and returns its y in it.
        int AddRow(Part row);
        int FitTileGrid(size_t index);
        // Everything again, from the top: the theme's sizes, each part's height.
        void Relayout();
        // The surface texts are measured on; null where there is none.
        IRenderContext* Measure();
        // The height `label`'s text takes in its font: wrapped at `width`
        // where it wraps, else one line.
        int TextHeight(const UltraCanvasLabel& label, int width);
        // Makes the label `width` wide and as tall as its text, `least` at least.
        int FitText(UltraCanvasLabel* label, int width, int least);
        // A row for the theme's text: RowHeight() at least.
        int RowNow();
        // What the button's text needs, with its padding.
        int ButtonTextWidth(UltraCanvasButton& button);
        // The theme's body size `times` over, for the title and the hint.
        static float Scaled(double times);

        int width_;
        int sideWidth_ = 0;
        int sideBottom_ = 0;   // the title's column ends here
        int y_;
        int next_ = 0;   // the next part's number, for the identifiers
        std::shared_ptr<UltraCanvasLabel> title_;
        std::shared_ptr<UltraCanvasLabel> hint_;
        std::shared_ptr<UltraCanvasImageElement> logo_;
        std::shared_ptr<UltraCanvasLabel> status_;
        std::vector<Part> head_;      // the logo, the title, the hint
        std::vector<Part> parts_;     // the content column
        std::vector<Section> sections_;
        std::vector<TileGrid> grids_;
        int section_ = -1;      // the growing section, while it is the last part
        int lastAction_ = -1;   // the action added last, while it is the last part
        std::unique_ptr<IRenderContext> measure_;
        bool measureTried_ = false;
    };

} // namespace UltraCanvas
