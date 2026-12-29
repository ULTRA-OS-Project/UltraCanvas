// Apps/UltraOffice/UltraOfficeTools.h
// The tool table: each kind of tab describes its tools once - what each one
// is called, looks like, does and shows - and both layouts are built from
// that description (Docs/Research/UltraOfficeToolPanelsProposal.md, §4 "One
// source of truth"): the command tabs with their toolbars (ToolBars, below)
// and the tool panels at the left (ToolsByPanel, for UltraCanvasToolPanelStack).
//
// A row of the table (ToolEntry) holds:
//   - a stable command id, which is also the id of the widget a layout makes
//     for it ("doc-bold");
//   - its icon (under media/icons), its label and its tooltip with the
//     shortcut;
//   - its kind: a button, a toggle, an action group (several tools in one
//     slot), a list (paragraph styles, fonts, sizes, number formats, layouts,
//     a percentage), a value (a number or a colour, for the panels), a new
//     table's size (a button opening the grid it is picked on) or a custom
//     widget;
//   - the panel it belongs to (proposal §3) and the command tab it is on
//     today, with its group on that tab's bar; a tool on no tab is shown in
//     the panels only (the values: line spacing, indents, a shape's size);
//   - when its panel applies (in a table, a picture selected ...);
//   - what it does (execute, choose, set) and what it shows (isOn, selected,
//     currentFont, get): the state getters the layouts call when the host
//     brings its tools into step.
//
// The view group (navigator, pages, fits, zoom) is in the table too, on the
// view tab (kViewGroupTab) and in no panel (ToolPanel::ViewGroup): it stays
// at the right end of the one top toolbar in both layouts.
//
// Version: 0.4.1 - a spreadsheet has the Picture panel too
// Version: 0.4.0 - ToolKind::TableSize: a button that opens the grid a new table's size is picked on
//                  (UltraCanvasTableSizePicker), on the bars and in the panels alike; ToolWriter::TableSize
// Version: 0.3.1 - ToolContext::ChartSelected: a document's chart too
// Version: 0.3.0 - ToolValue::describe: a value a number does not say (a line height in points); getters
//                  give the value in effect (a paragraph's style's, the view's), none only for several
// Version: 0.2.0 - the panels built from the table (UltraOfficePanels.h): ToolEntry::panelElement (an
//                  element a panel shows across its width, the pivot field list), ToolWriter::Custom,
//                  ToolTable::onSynced (the bars' getters read again: the panels follow)
// Version: 0.1.0 - the tool table, the toolbars built from it, the tools grouped by panel
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraOfficeHost.h"

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasFontPicker.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasAppSettings;
class UltraCanvasToolbar;
class UltraCanvasUIElement;
class UltraCanvasWindowBase;
}

namespace UltraOffice {

// The tab key of the view group: the bar at the top bar's right end.
inline constexpr const char* kViewGroupTab = "view";

enum class ToolKind {
    Button,        // does something
    Toggle,        // on or off (isOn)
    ActionGroup,   // several tools in one slot of a bar (members); a row of buttons in a panel
    List,          // a choice from a list (ToolList)
    Value,         // a number or a colour, edited in place (ToolValue); panels only
    TableSize,     // a button opening the grid a new table's size is picked on (insertTable)
    Custom         // a widget of its own (addToBar, syncWidget)
};

// The panels of proposal §3, in no particular order (DefaultPanelOrder gives
// a kind's).
enum class ToolPanel {
    // documents
    Clipboard, Style, Font, Paragraph, Lists, Insert, Page, Review, Table, Picture, Chart,
    // spreadsheets (and Clipboard, Insert, Page, Chart, Picture)
    Cell, Alignment, Number, Data, Pivot,
    // presentations (and Clipboard, Insert, Picture, Table, Chart)
    Slide, Text, Arrange, Shape, Transitions, Show,
    // not a panel: the view group, at the right end of the top bar
    ViewGroup
};

// When a tool's panel applies. AlwaysShown is a panel that is always there; the
// others are context panels, shown while their selection holds.
enum class ToolContext {
    AlwaysShown,       // not "Always": X11 defines that
    InTable,           // a document's caret in a table
    PictureSelected,   // a picture selected (a document's, a sheet's, a slide's)
    ChartSelected,     // a chart selected (a document's, a sheet's, a slide's)
    ShapeSelected,     // one or more shapes of a slide selected
    TextSelected,      // a slide's text being edited, or a shape with text selected
    TableSelected,     // a slide's table selected, or one of its cells edited
    PivotCell          // the active cell is one of a pivot table's
};

// One tool of an action group.
struct ToolGroupMember {
    std::string id;
    std::string icon;       // under media/icons
    std::string label;
    std::string tooltip;
    std::function<void()> execute;
};

enum class ToolListStyle {
    Choice,    // a dropdown of `items`
    Font,      // the framework's font list (UltraCanvasFontPicker, AddFontList)
    Percent    // a percentage, with "Other..." (AddPercentBox)
};

struct ToolList {
    ToolListStyle style = ToolListStyle::Choice;
    // Choice: the items, asked when the list is made and again whenever the
    // host brings its tools into step (a list that grows - the sizes a
    // document uses, a deck's layouts - is made again when they change).
    std::function<std::vector<std::string>()> items;
    std::string placeholder;          // what the list reads while nothing is chosen
    // False for a list of actions (insert this shape, this table, this
    // colour): it goes back to its placeholder after each choice.
    bool keepsChoice = true;
    std::function<void(int index)> choose;
    // The item to show; -1 for none. Asked before `items`, so it may add the
    // value it shows to them.
    std::function<int()> selected;

    // Font: the window's settings (the recent fonts), the families the
    // document uses, the "Default font" row's text (empty: none).
    std::function<UltraCanvas::UltraCanvasAppSettings*()> settings;
    std::function<std::vector<std::string>()> documentFonts;
    std::string defaultFontEntry;
    std::function<void(const UltraCanvas::FontPickerChoice&)> chooseFont;
    // The family to show; "" for the default font, nullopt for several.
    std::function<std::optional<std::string>()> currentFont;

    // Percent: the choices, the range "Other..." takes, its question's title.
    std::vector<int> percents;
    int minimum = 1;
    int maximum = 100;
    std::string askTitle;
    std::function<void(int percent)> choosePercent;
    std::function<int()> currentPercent;
};

enum class ToolValueType { Number, Colour };

// A value a panel shows with its label and changes in place: a number with
// its unit and range, or a colour.
struct ToolValue {
    ToolValueType type = ToolValueType::Number;
    std::string unit;                 // what follows the number ("pt", "cm", "°")
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 1.0;
    int decimals = 0;
    // Number: the value in effect now - the selection's own, else what it
    // takes from its style or the view; nullopt only when there is none to
    // show (nothing selected, the selection holds several values).
    std::function<std::optional<double>()> get;
    // Number: what the control says while `get` has no number, when the
    // value is of another kind ("exactly 14 pt" for a line spacing); empty
    // or null: blank.
    std::function<std::string()> describe;
    std::function<void(double)> set;
    // Colour: the same for a colour; nullopt for none or several.
    std::function<std::optional<UltraCanvas::Color>()> getColour;
    std::function<void(const UltraCanvas::Color&)> setColour;
};

struct ToolEntry {
    std::string id;                    // the command's id, and the id of its widget
    ToolKind kind = ToolKind::Button;
    std::string icon;                  // under media/icons; empty for none
    std::string label;                 // its name, in a panel and where a bar shows it
    std::string tooltip;               // with the shortcut ("Bold (Ctrl+B)")
    ToolPanel panel = ToolPanel::ViewGroup;
    ToolContext context = ToolContext::AlwaysShown;

    // The command tab it is on (its key in ToolTable::tabs, or
    // kViewGroupTab); empty: in the panels only. `barGroup` is its group on
    // that bar: a separator stands between two groups.
    std::string tab;
    int barGroup = 0;
    bool labelOnBar = false;           // the bar shows the label beside (or instead of) the icon
    int barWidth = 0;                  // a list's width on the bar in px; 0: its own

    std::function<void()> execute;     // Button, Toggle
    std::function<bool()> isOn;        // Toggle: whether it is on
    std::function<bool()> isEnabled;   // null: always

    std::vector<ToolGroupMember> members;   // ActionGroup
    ToolList list;                          // List
    ToolValue value;                        // Value
    // TableSize: the size picked on the grid (UltraCanvasTableSizePicker)
    // the tool's button opens under itself - on a bar and in a panel alike.
    std::function<void(int rows, int columns)> insertTable;

    // Custom: the widget, added to `bar` (and returned); brought into step.
    std::function<std::shared_ptr<UltraCanvas::UltraCanvasUIElement>(UltraCanvas::UltraCanvasToolbar& bar)> addToBar;
    std::function<void(UltraCanvas::UltraCanvasUIElement&)> syncWidget;
    // Custom in a panel: an element of the host's that the panel shows
    // across its width (the pivot field list). panelElement(true) hands it
    // over, out of where the host keeps it; panelElement(false) - the panels
    // going - gives it back, and returns null.
    std::function<std::shared_ptr<UltraCanvas::UltraCanvasUIElement>(bool inPanel)> panelElement;
};

// A command tab: its key (ToolEntry::tab), the name on its button, the id of
// its bar.
struct ToolTab {
    std::string key;
    std::string name;
    std::string barId;
};

// A kind's tools. Written once by the host; the layouts keep pointers to its
// entries, so it is not changed once a layout is built from it.
struct ToolTable {
    OfficeKind kind = OfficeKind::Document;
    std::vector<ToolTab> tabs;         // the command tabs, in order
    std::string viewBarId;             // the view group's bar
    std::vector<ToolEntry> entries;    // in the order of the bars, then of the panels
    // Whether a context holds now (AlwaysShown always does).
    std::function<bool(ToolContext)> inContext;
    // Called when the host has brought its tools into step (ToolBars::Sync
    // of every tool, or of a command tab's): the panels built from the
    // table (UltraOfficePanels.h) read their getters then too. Set by the
    // panels, cleared when they go.
    mutable std::function<void()> onSynced;

    const ToolEntry* Find(const std::string& id) const;
    bool Applies(ToolContext context) const {
        return context == ToolContext::AlwaysShown || (inContext && inContext(context));
    }
};

// Writes a table row by row, in the bars' order: Tab / ViewGroup /
// PanelsOnly say where the rows that follow go, NextGroup puts a separator
// before the next one. Each call returns its row to finish (labelOnBar, a
// list's items ...) before the next call; the rows are kept in room reserved
// up front, so that reference holds until then.
class ToolWriter {
public:
    explicit ToolWriter(ToolTable& table) : table_(table) { table_.entries.reserve(kRoom); }

    void Tab(const std::string& key, const std::string& name, const std::string& barId);
    void ViewGroup(const std::string& barId);
    void PanelsOnly();
    void NextGroup() { ++group_; }

    ToolEntry& Button(const std::string& id, const std::string& icon, const std::string& label,
                      const std::string& tooltip, ToolPanel panel, std::function<void()> execute);
    ToolEntry& Toggle(const std::string& id, const std::string& icon, const std::string& label,
                      const std::string& tooltip, ToolPanel panel, std::function<void()> execute,
                      std::function<bool()> isOn);
    ToolEntry& ActionGroup(const std::string& id, const std::string& label, ToolPanel panel,
                           std::vector<ToolGroupMember> members);
    ToolEntry& List(const std::string& id, const std::string& label, const std::string& tooltip, ToolPanel panel,
                    ToolListStyle style = ToolListStyle::Choice);
    ToolEntry& Number(const std::string& id, const std::string& label, const std::string& unit, double minimum,
                      double maximum, double step, int decimals, ToolPanel panel,
                      std::function<std::optional<double>()> get, std::function<void(double)> set);
    ToolEntry& Colour(const std::string& id, const std::string& label, ToolPanel panel,
                      std::function<std::optional<UltraCanvas::Color>()> get,
                      std::function<void(const UltraCanvas::Color&)> set);
    // A new table's size, picked on a grid under the tool's button (ToolEntry::insertTable).
    ToolEntry& TableSize(const std::string& id, const std::string& icon, const std::string& label,
                         const std::string& tooltip, ToolPanel panel, std::function<void(int rows, int columns)> insertTable);
    // An element of the host's own in a panel (ToolEntry::panelElement).
    ToolEntry& Custom(const std::string& id, const std::string& label, const std::string& tooltip, ToolPanel panel,
                      std::function<std::shared_ptr<UltraCanvas::UltraCanvasUIElement>(bool inPanel)> panelElement);

private:
    static constexpr size_t kRoom = 256;
    ToolEntry& Row(ToolKind kind, const std::string& id, const std::string& icon, const std::string& label,
                   const std::string& tooltip, ToolPanel panel);
    ToolTable& table_;
    std::string tab_;
    int group_ = 0;
};

// ===== THE PANELS =====

// A stable name for a panel ("clipboard"), for the saved order and the open
// panels; its title ("Clipboard").
std::string PanelKey(ToolPanel panel);
std::string PanelTitle(ToolPanel panel);

// A kind's panels in their default order (proposal §3): the fixed ones and
// the context ones, as listed there. The view group is in none.
std::vector<ToolPanel> DefaultPanelOrder(OfficeKind kind);

// The tools of one panel, in the table's order.
struct ToolPanelTools {
    ToolPanel panel = ToolPanel::Clipboard;
    std::string key;
    std::string title;
    ToolContext context = ToolContext::AlwaysShown;   // the panel's: its tools'
    std::vector<const ToolEntry*> tools;
};

// The table's tools grouped by panel, in `order` (panel keys, as saved; a
// kind's panel the order leaves out follows in its default place, and an
// unknown key is passed over) or, when it is empty, in the default order.
// A panel with no tools is left out, and so is the view group.
std::vector<ToolPanelTools> ToolsByPanel(const ToolTable& table, const std::vector<std::string>& order = {});

// ===== THE TOOLBARS =====

// The command tabs' bars and the view group's bar, built from a table: the
// same tools, order, icons, groups and widths as the bars once built by hand.
class ToolBars {
public:
    // Builds every bar; `window` is the dialogs' parent (a percent list's
    // "Other..."). The table outlives the bars.
    void Build(const ToolTable& table, UltraCanvas::UltraCanvasWindowBase* window);

    const std::vector<CommandTab>& Tabs() const { return tabs_; }
    const std::shared_ptr<UltraCanvas::UltraCanvasToolbar>& ViewBar() const { return viewBar_; }

    // Brings the widgets into step with their entries' getters: every one,
    // or those `which` picks.
    void Sync(const std::function<bool(const ToolEntry&)>& which = nullptr);
    // Those of one tab (a key of ToolTable::tabs, or kViewGroupTab).
    void SyncTab(const std::string& tab);
    // One tool's.
    void SyncTool(const std::string& id);

    // The widget made for a tool; null for one on no bar.
    UltraCanvas::UltraCanvasUIElement* Widget(const std::string& id) const;

private:
    struct Bound {
        const ToolEntry* entry = nullptr;
        UltraCanvas::UltraCanvasUIElement* widget = nullptr;   // raw: its bar owns it, and this owns the bars
        std::vector<std::string> items;                        // a Choice list's, as last shown
    };
    void Add(UltraCanvas::UltraCanvasToolbar& bar, const ToolEntry& entry, UltraCanvas::UltraCanvasWindowBase* window);
    static void SyncBound(Bound& bound);
    void NotifySynced() const;

    const ToolTable* table_ = nullptr;
    std::vector<CommandTab> tabs_;
    std::shared_ptr<UltraCanvas::UltraCanvasToolbar> viewBar_;
    std::vector<Bound> bound_;
};

} // namespace UltraOffice
