// Tests/UltraOfficeToolTableTest.cpp
// UltraOffice's tool tables (Apps/UltraOffice/UltraOfficeTools.h), for each
// kind of tab - documents, spreadsheets, presentations:
//   - every tool of today's toolbars (each command tab's bar and the view
//     group, listed here as they were built by hand, separators and all) is
//     on the bars built from the table, in that order, and is in the table;
//     every action group's tools too;
//   - every entry of the table has a panel of its kind (the view group's
//     none), every id is unique, and grouped by panel each tool comes once,
//     the panels in their default order or in a saved one;
//   - the tools of a panel share its context, and the contexts follow the
//     selection (a document's table, a slide's shape);
//   - the value entries' getters and setters round-trip on a sample
//     document, sheet and deck: line spacing, spacing, indents, colours, a
//     table's borders and their line style; a cell's font, size, colours and borders; a shape's
//     place, size, turn, fill and outline, a transition's duration; a
//     picture's width and height, one of no stated size reading its own
//     (GetImageDisplaySize) before it is set; a slide table cell's fill;
//   - a cell's currency and percent style turn on and off, and show on the
//     Home bar; a slide's Insert > Chart puts a sample chart on it, selected,
//     and its type is changed (one step);
//   - a document's chart: Insert's Chart selects a sample chart, the Chart
//     panel applies, and its type, legend and Delete chart reach the document;
//   - a sheet's picture: the Picture panel applies while one is selected,
//     and its Delete picture removes it;
//   - a document's spelling: off at first, switched on from Review with its
//     dictionary, remembered, on in the next document too; the menu at a
//     right-click with a misspelled word's corrections;
//   - a toggle's state shows on its bar (Sync);
//   - Insert table (a document's, a deck's) is a TableSize tool: a button on
//     its bar opening the size grid, and the size it is given is the table
//     made (4 x 5 in a document, 2 x 3 on a slide).
//
// Opens a window (the hosts' elements are laid out in it): skips without a
// display, fails instead when ULTRACANVAS_TEST_DISPLAY_REQUIRED is set
// (build.yml's framework window tests). The settings folder is a temporary
// one (XDG_CONFIG_HOME).
//
// Usage: UltraOfficeToolTableTest
// Exit code is the number of failed checks.

#include "DisplayTestSupport.h"
#include "UltraOfficeHost.h"
#include "UltraOfficeSettings.h"
#include "UltraOfficeTools.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasAppSettings.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasSlideEdit.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetChart.h"
#include "UltraCanvasSpreadsheetPicture.h"
#include "UltraCanvasTableFormatBox.h"
#include "UltraCanvasToolGroupButton.h"
#include "UltraCanvasToolbar.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraOffice;
namespace fs = std::filesystem;

namespace {

int failures = 0;

// A checker of two languages that knows every word but "mistaek".
class OneMistakeBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "one mistake"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        std::vector<SpellLanguageInfo> languages;
        for (const char* code : {"en_US", "de_DE"}) {
            SpellLanguageInfo info = ResolveSpellLanguageNames(code);
            info.code = code;
            info.isAvailable = true;
            languages.push_back(info);
        }
        return languages;
    }
    bool SetLanguage(const std::string& code) override {
        if (code != "en_US" && code != "de_DE") return false;
        language_ = code;
        return true;
    }
    std::string GetLanguage() const override { return language_; }
    bool IsWordCorrect(const std::string& word) override { return word != "mistaek"; }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return {"mistakes", "mistake"}; }

private:
    std::string language_ = "en_US";
};

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

void Pump(UltraCanvasApplication& app, UltraCanvasWindow& window, int ms) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < deadline) {
        app.RunOnce();
        window.UpdateAndRender();
    }
    window.UpdateAndRender();
}

// A bar's items as "a b | c d": ids, a separator as "|".
std::string BarLayout(const UltraCanvasToolbar& bar) {
    std::string layout;
    for (const auto& item : bar.GetItems()) {
        const bool separator = dynamic_cast<UltraCanvasSeparator*>(item.get()) != nullptr;
        layout += (layout.empty() ? "" : " ") + (separator ? std::string("|") : item->GetIdentifier());
    }
    return layout;
}

std::vector<std::string> Words(const std::string& text) {
    std::vector<std::string> words;
    std::istringstream in(text);
    for (std::string word; in >> word;) words.push_back(word);
    return words;
}

// Today's bars, as they were built by hand before the table: a command
// tab's name and its bar, then the view group (its leading separator stands
// it apart from the command tab's tools).
struct ExpectedBars {
    std::vector<std::pair<std::string, std::string>> tabs;
    std::string view;
    std::map<std::string, std::string> groups;   // an action group's tools
};

ExpectedBars DocumentBars() {
    return {{{"Home", "doc-cut doc-copy doc-paste | doc-style doc-font doc-size | doc-bold doc-italic doc-underline doc-strike | "
                      "doc-lists doc-align | doc-paragraph doc-styles"},
             {"Insert", "doc-table doc-picture doc-chart doc-link | doc-pagebreak | doc-footnote doc-toc doc-caption doc-crossref"},
             {"Layout", "doc-pagesetup | doc-tableprops doc-table-format doc-pictureprops | doc-chart-type doc-chart-data doc-chart-title doc-chart-legend "
                        "doc-chart-delete"},
             {"Review", "doc-spelling | doc-comment doc-prevcomment doc-nextcomment doc-comments doc-showcomments | doc-track doc-prevchange "
                        "doc-nextchange doc-accept doc-reject doc-acceptall doc-rejectall"}},
            "| doc-navigator doc-pageview | doc-fitwidth doc-fitpage doc-fitshare doc-share | doc-zoomout doc-zoom doc-zoomin",
            {{"doc-lists", "doc-bullets doc-numbers doc-letters doc-letters-upper doc-roman doc-roman-upper doc-outdent doc-indent"},
             {"doc-align", "doc-left doc-centre doc-right doc-justify"}}};
}

ExpectedBars SpreadsheetBars() {
    return {{{"Home", "sheet-cut sheet-copy sheet-paste | sheet-bold sheet-italic | sheet-left sheet-centre sheet-right sheet-wrap | "
                      "sheet-format sheet-currency sheet-percent sheet-moredec sheet-lessdec sheet-negative-red"},
             {"Insert", "sheet-insert-row sheet-insert-column sheet-delete-row sheet-delete-column | sheet-chart sheet-chart-type "
                        "sheet-chart-properties sheet-chart-delete | sheet-picture sheet-picture-delete | sheet-pivot"},
             {"Data", "sheet-sortup sheet-sortdown sheet-filter | sheet-filldown sheet-fillright | sheet-sum sheet-functions | sheet-conditional "
                      "sheet-validation | sheet-pivot-refresh sheet-pivot-source sheet-pivot-fields sheet-pivot-delete"},
             {"Review", "sheet-comment sheet-comment-delete | sheet-link sheet-link-open sheet-link-remove | sheet-spelling "
                        "sheet-dictionary"},
             {"Page", "sheet-print-area sheet-print-area-clear | sheet-landscape sheet-fit-width sheet-print-gridlines "
                      "sheet-print-headings"}},
            "| sheet-freeze sheet-unfreeze sheet-gridlines | sheet-zoomout sheet-zoom sheet-zoomin",
            {}};
}

ExpectedBars PresentationBars() {
    return {{{"Home", "slides-cut slides-copy slides-paste | slides-new slides-layout slides-duplicate slides-delete slides-hide | "
                      "slides-present"},
             {"Insert", "slides-textbox slides-shape slides-picture slides-chart"},
             {"Text", "slides-bold slides-italic slides-underline slides-strike | slides-font slides-size slides-grow slides-shrink "
                      "slides-colour | slides-left slides-centre slides-right slides-justify | slides-bullets slides-numbers "
                      "slides-outdent slides-indent"},
             {"Table", "slides-table | slides-row-above slides-row-below slides-col-left slides-col-right | slides-row-delete "
                       "slides-col-delete"},
             {"Arrange", "slides-group slides-ungroup | slides-align | slides-front slides-forward slides-backward slides-back | "
                         "slides-shape-duplicate slides-shape-delete"},
             {"Format", "slides-crop slides-crop-reset | slides-chart-type slides-chart-data"},
             {"Slide show", "slides-show-first slides-show-here | slides-transition slides-transition-all"}},
            "| slides-view-normal slides-view-sorter slides-view-notes | slides-fit slides-zoomout slides-zoom slides-zoomin",
            {{"slides-align", "slides-align-left slides-align-centre slides-align-right slides-align-top slides-align-middle "
                              "slides-align-bottom slides-distribute-h slides-distribute-v"}}};
}

// Every tool of today's bars is on the bars built from the table, in order,
// and is the table's - on that tab.
void CheckBars(OfficeHost& host, const std::string& kind, const ExpectedBars& expected) {
    const ToolTable& table = host.GetTools();
    const auto& tabs = host.GetCommandTabs();
    Check(tabs.size() == expected.tabs.size(), kind + ": " + std::to_string(expected.tabs.size()) + " command tabs (" +
                                                   std::to_string(tabs.size()) + ")");
    size_t onBars = 0;
    auto checkBar = [&](const UltraCanvasToolbar* bar, const std::string& name, const std::string& key, const std::string& want) {
        const std::string got = bar ? BarLayout(*bar) : std::string("(no bar)");
        Check(got == want, kind + ", " + name + ": the bar's tools as before" + (got == want ? "" : "\n      got:  " + got + "\n      want: " + want));
        bool all = true;
        std::string missing;
        for (const std::string& id : Words(want)) {
            if (id == "|") continue;
            ++onBars;
            const ToolEntry* entry = table.Find(id);
            if (!entry || entry->id != id || entry->tab != key) { all = false; missing += " " + id; }
        }
        Check(all, kind + ", " + name + ": every tool is in the table, on this tab" + (all ? "" : " (not:" + missing + ")"));
    };
    for (size_t i = 0; i < expected.tabs.size() && i < tabs.size(); ++i) {
        Check(tabs[i].name == expected.tabs[i].first, kind + ": command tab " + std::to_string(i) + " is " + expected.tabs[i].first);
        const std::string key = i < table.tabs.size() ? table.tabs[i].key : std::string();
        checkBar(tabs[i].toolbar.get(), expected.tabs[i].first, key, expected.tabs[i].second);
    }
    checkBar(host.GetViewToolbar().get(), "the view group", kViewGroupTab, expected.view);

    // The action groups' tools: the table's members, the slot's items.
    for (const auto& [groupId, members] : expected.groups) {
        const ToolEntry* entry = table.Find(groupId);
        std::string got;
        for (const ToolGroupMember& member : entry ? entry->members : std::vector<ToolGroupMember>())
            got += (got.empty() ? "" : " ") + member.id;
        Check(entry && entry->kind == ToolKind::ActionGroup && got == members, kind + ": the group " + groupId + " holds " + members);
        bool found = true;
        for (const std::string& id : Words(members)) found = found && table.Find(id) == entry;
        Check(found, kind + ": ...each found in the table by its id");
    }

    // The other way round: a tool the table puts on a tab is on its bar.
    size_t onTabs = 0;
    for (const ToolEntry& entry : table.entries)
        if (!entry.tab.empty() && entry.kind != ToolKind::Value) ++onTabs;
    Check(onTabs == onBars, kind + ": the table puts as many tools on the bars as they hold (" + std::to_string(onTabs) + " and " +
                                std::to_string(onBars) + ")");
}

// Every entry has a panel of its kind; ids are unique; grouped by panel,
// each tool comes once, in the default order or a saved one.
void CheckPanels(const ToolTable& table, const std::string& kind, std::set<std::string>& everyId) {
    const std::vector<ToolPanel> order = DefaultPanelOrder(table.kind);
    bool panels = true, unique = true;
    std::string wrong, twice;
    for (const ToolEntry& entry : table.entries) {
        const bool view = entry.tab == kViewGroupTab;
        const bool known = std::find(order.begin(), order.end(), entry.panel) != order.end();
        if (view ? entry.panel != ToolPanel::ViewGroup : !known) { panels = false; wrong += " " + entry.id; }
        std::vector<std::string> ids = {entry.id};
        for (const ToolGroupMember& member : entry.members) ids.push_back(member.id);
        for (const std::string& id : ids)
            if (id.empty() || !everyId.insert(id).second) { unique = false; twice += " " + id; }
        if (entry.label.empty() || entry.tooltip.empty()) { panels = false; wrong += " " + entry.id + "(no label)"; }
    }
    Check(panels, kind + ": every entry has a label, a tooltip and a panel of its kind; the view group's none" +
                      (panels ? "" : " (not:" + wrong + ")"));
    Check(unique, kind + ": every id is unique" + (unique ? "" : " (twice:" + twice + ")"));

    const std::vector<ToolPanelTools> grouped = ToolsByPanel(table);
    size_t tools = 0, lastPlace = 0;
    bool inOrder = true, shared = true;
    std::string titles;
    for (const ToolPanelTools& group : grouped) {
        const size_t place = static_cast<size_t>(std::find(order.begin(), order.end(), group.panel) - order.begin());
        inOrder = inOrder && place < order.size() && (tools == 0 || place > lastPlace);
        lastPlace = place;
        tools += group.tools.size();
        titles += (titles.empty() ? "" : ", ") + group.title + " " + std::to_string(group.tools.size());
        for (const ToolEntry* entry : group.tools) shared = shared && entry->context == group.context && entry->panel == group.panel;
        Check(!group.key.empty() && !group.title.empty(), kind + ": the panel " + group.title + " has a key (" + group.key + ")");
    }
    size_t inPanels = 0;
    for (const ToolEntry& entry : table.entries)
        if (entry.panel != ToolPanel::ViewGroup) ++inPanels;
    Check(tools == inPanels, kind + ": grouped by panel, every tool but the view group's once (" + std::to_string(tools) + " of " +
                                 std::to_string(inPanels) + "): " + titles);
    Check(inOrder, kind + ": the panels in their default order");
    Check(shared, kind + ": a panel's tools share its context");

    // A saved order: its panels first, the others after in their order.
    if (grouped.size() >= 3) {
        const std::string last = grouped.back().key, second = grouped[1].key;
        const std::vector<ToolPanelTools> moved = ToolsByPanel(table, {last, "no-such-panel", second});
        Check(moved.size() == grouped.size() && moved[0].key == last && moved[1].key == second && moved[2].key == grouped[0].key,
              kind + ": a saved order puts its panels first (" + last + ", " + second + "), the rest after");
    }
}

const ToolEntry* Entry(OfficeHost& host, const std::string& id) {
    const ToolEntry* entry = host.GetTools().Find(id);
    if (!entry || entry->id != id) Check(false, "the entry " + id);
    return entry && entry->id == id ? entry : nullptr;
}

// A number set through the entry reads back.
void RoundTrip(OfficeHost& host, const std::string& id, double value, double tolerance = 1e-3) {
    const ToolEntry* entry = Entry(host, id);
    if (!entry) return;
    if (entry->kind != ToolKind::Value || entry->value.type != ToolValueType::Number || !entry->value.get || !entry->value.set) {
        Check(false, id + " is a number value with a getter and a setter");
        return;
    }
    entry->value.set(value);
    const std::optional<double> back = entry->value.get();
    Check(back && std::fabs(*back - value) <= tolerance,
          id + ": " + std::to_string(value) + " set, " + (back ? std::to_string(*back) : std::string("none")) + " read back");
}

void RoundTripColour(OfficeHost& host, const std::string& id, const Color& colour) {
    const ToolEntry* entry = Entry(host, id);
    if (!entry) return;
    if (entry->kind != ToolKind::Value || entry->value.type != ToolValueType::Colour || !entry->value.getColour ||
        !entry->value.setColour) {
        Check(false, id + " is a colour value with a getter and a setter");
        return;
    }
    entry->value.setColour(colour);
    const std::optional<Color> back = entry->value.getColour();
    Check(back && back->r == colour.r && back->g == colour.g && back->b == colour.b,
          id + ": " + colour.ToHexString() + " set, " + (back ? back->ToHexString() : std::string("none")) + " read back");
}

bool IsOn(OfficeHost& host, const std::string& id) {
    const ToolEntry* entry = Entry(host, id);
    return entry && entry->isOn && entry->isOn();
}

UltraCanvasButton* BarButton(OfficeHost& host, const std::string& id) {
    for (const auto& tab : host.GetCommandTabs())
        if (auto* button = dynamic_cast<UltraCanvasButton*>(tab.toolbar->FindChildById(id))) return button;
    return nullptr;
}

} // namespace

int main() {
    if (!std::getenv("DISPLAY") || !*std::getenv("DISPLAY")) {
        if (DisplayTest::DisplayRequired()) {
            std::printf("FAIL: no DISPLAY, and ULTRACANVAS_TEST_DISPLAY_REQUIRED is set\n");
            return 1;
        }
        std::printf("SKIP: no DISPLAY\n");
        return 0;
    }
    std::error_code ec;
    const fs::path settingsFolder = fs::temp_directory_path() / "uc-ultraoffice-tool-table-test";
    fs::remove_all(settingsFolder, ec);
    fs::create_directories(settingsFolder, ec);
    setenv("XDG_CONFIG_HOME", PathToUtf8(settingsFolder).c_str(), 1);   // path-string-ok: test's own ASCII temp folder

    UltraCanvasApplication app;
    if (!app.Initialize("UltraOfficeToolTableTest")) {
        std::printf("%s: the application could not be initialised\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    auto window = std::make_shared<UltraCanvasWindow>();
    WindowConfig config;
    config.title = "UltraOfficeToolTableTest";
    config.width = 1100;
    config.height = 760;
    if (!window->Create(config)) {
        std::printf("%s: the window could not be created\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    window->Show();
    const TimerId tick = app.StartTimer(40, true, [](TimerId) {});
    // The host's element fills the window while its values are tried.
    auto show = [&](OfficeHost& host) {
        window->ClearChildren();
        auto content = host.GetContent();
        content->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Pct(100));
        window->AddChild(content);
        Pump(app, *window, 200);
    };
    std::set<std::string> everyId;
    std::map<std::string, size_t> counts;

    std::printf("=== Documents ===\n");
    auto document = CreateDocumentHost(window.get());
    show(*document);
    CheckBars(*document, "document", DocumentBars());
    CheckPanels(document->GetTools(), "document", everyId);
    if (auto* edit = dynamic_cast<UltraCanvasRichTextEdit*>(
            dynamic_cast<UltraCanvasContainer*>(document->GetContent().get())->FindChildById("office-document"))) {
        edit->InsertText("The quick brown fox jumps over the lazy dog.");
        edit->SelectAll();
        RoundTrip(*document, "doc-linespacing", 1.5);
        RoundTrip(*document, "doc-spacebefore", 6.0);
        RoundTrip(*document, "doc-spaceafter", 12.0);
        RoundTrip(*document, "doc-indentleft", 18.0);
        RoundTrip(*document, "doc-indentright", 9.0);
        RoundTrip(*document, "doc-indentfirst", -12.0);
        RoundTrip(*document, "doc-linespacing", 1.0);
        RoundTripColour(*document, "doc-textcolour", Color(0xC0, 0x00, 0x00));
        RoundTripColour(*document, "doc-highlight", Color(0xFF, 0xEB, 0x3B));
        const bool superBefore = IsOn(*document, "doc-superscript");
        if (const ToolEntry* super = Entry(*document, "doc-superscript")) super->execute();
        Check(IsOn(*document, "doc-superscript") != superBefore, "doc-superscript: its toggle turns it on");
        if (const ToolEntry* super = Entry(*document, "doc-superscript")) super->execute();
        // A toggle's state on its bar.
        edit->SelectAll();
        if (const ToolEntry* bold = Entry(*document, "doc-bold")) bold->execute();
        auto* boldButton = BarButton(*document, "doc-bold");
        Check(IsOn(*document, "doc-bold") && boldButton && boldButton->IsPressed(), "doc-bold: on, and pressed on the Home bar");
        // A table: its context and its values.
        const ToolTable& tools = document->GetTools();
        Check(!tools.Applies(ToolContext::InTable), "the Table panel does not apply outside a table");
        edit->SelectAll();
        if (const ToolEntry* table = Entry(*document, "doc-table")) {
            Check(table->kind == ToolKind::TableSize && table->insertTable, "doc-table: a table's size, picked on a grid");
            auto* button = BarButton(*document, "doc-table");
            Check(button && button->onClick, "doc-table: a button on the Insert bar that opens the grid");
            if (table->insertTable) table->insertTable(4, 5);
            const RichDocPosition caret = edit->GetEditor().GetCaret();
            const int rows = edit->GetEditor().TableRowCount(caret.blockIndex);
            const int columns = edit->GetEditor().TableColumnCount(caret.blockIndex, 0);
            Check(caret.InCell() && rows == 4 && columns == 5, "doc-table: the size picked is the table made (" +
                                                                   std::to_string(rows) + " x " + std::to_string(columns) + ")");
        }
        Check(tools.Applies(ToolContext::InTable), "...and applies with the caret in the table Insert made");
        // The table made is a grid of thin lines of its own; the table box
        // is under a button on the Layout bar.
        RichCellBorderState lines;
        Check(edit->GetCellBorders(RichTableScope::Table, lines) && lines.drawn == RichTableLines::All() && !lines.widthMixed &&
                  lines.line == UCRichDocumentEditor::DefaultTableLine(),
              "doc-table: the table made is a grid of thin lines");
        if (const ToolEntry* borders = Entry(*document, "doc-table-format")) {
            auto* button = BarButton(*document, "doc-table-format");
            Check(button && button->onClick && !button->IsDisabled() && borders->isEnabled && borders->isEnabled(),
                  "doc-table-format: a button on the Layout bar, on in a table");
            auto element = borders->panelElement ? borders->panelElement(true) : nullptr;
            auto* box = dynamic_cast<UltraCanvasTableFormatBox*>(element.get());
            Check(box && box->GetEditor().get() == edit, "doc-table-format: the panel's element is the table box of this document");
            if (box) {
                Check(box->SetHeaderRow(true) && edit->GetEditor().GetBlock(edit->GetEditor().GetCaret().blockIndex).tableRows[0].header,
                      "doc-table-format: a header row set in it");
                Check(edit->Undo(), "doc-table-format: one undo step");
            }
        }
        Check(!tools.Applies(ToolContext::PictureSelected), "the Picture panel does not apply with no picture selected");
        // A picture the file gives no size of (0: its own pixel size): the
        // Picture panel shows its own size, 64 x 32 px at 96 to the inch,
        // then what is set, the other side in proportion while "Keep
        // proportions" is on.
        ClipboardDib::RgbaImage pixels;
        pixels.width = 64;
        pixels.height = 32;
        pixels.pixels.assign(64 * 32 * 4, 0x80);
        std::vector<uint8_t> png;
        Check(ClipboardDib::EncodePng(pixels, png), "a 64 x 32 px PNG is encoded");
        auto pictured = std::make_shared<UCRichDocument>();
        RichDocBlock picture;
        picture.type = RichBlockType::Image;
        picture.mediaIndex = pictured->AddMedia("wide.png", "image/png", png);
        pictured->blocks.push_back(picture);
        pictured->blocks.push_back(RichDocBlock());
        edit->SetDocument(pictured);
        Pump(app, *window, 100);
        Check(edit->SelectImage(RichDocPosition(0, 0)) && tools.Applies(ToolContext::PictureSelected),
              "the Picture panel applies with a picture selected");
        const double cmPerPt = 2.54 / 72.0;
        auto reads = [&](const std::string& id, double cm) {
            const ToolEntry* entry = Entry(*document, id);
            const std::optional<double> now = entry && entry->value.get ? entry->value.get() : std::nullopt;
            Check(now && std::fabs(*now - cm) < 1e-3,
                  id + " reads " + std::to_string(cm) + " cm: " + (now ? std::to_string(*now) : std::string("none")));
        };
        reads("doc-picture-width", 48.0 * cmPerPt);
        reads("doc-picture-height", 24.0 * cmPerPt);
        Check(IsOn(*document, "doc-picture-proportions"), "doc-picture-proportions is on to begin with");
        RoundTrip(*document, "doc-picture-width", 4.0);
        reads("doc-picture-height", 2.0);
        Check(edit->GetEditor().GetBlock(0).imageWidthPt > 0.0f, "...and the picture states its size now");
        Check(edit->Undo() && edit->SelectImage(RichDocPosition(0, 0)), "one undo step");
        reads("doc-picture-width", 48.0 * cmPerPt);
        if (const ToolEntry* keep = Entry(*document, "doc-picture-proportions")) keep->execute();
        Check(!IsOn(*document, "doc-picture-proportions"), "doc-picture-proportions turns off");
        RoundTrip(*document, "doc-picture-height", 3.0);
        reads("doc-picture-width", 48.0 * cmPerPt);
        if (const ToolEntry* keep = Entry(*document, "doc-picture-proportions")) keep->execute();

        // A chart: Insert's Chart puts a column chart of sample data in,
        // selected, and the Chart panel applies; its type, legend and
        // Delete chart reach the document.
        edit->SetDocument(std::make_shared<UCRichDocument>());
        Pump(app, *window, 100);
        Check(!tools.Applies(ToolContext::ChartSelected), "the Chart panel does not apply with no chart selected");
        const ToolEntry* chartType = Entry(*document, "doc-chart-type");
        Check(chartType && chartType->isEnabled && !chartType->isEnabled(), "...and its tools are off");
        if (const ToolEntry* insert = Entry(*document, "doc-chart")) insert->execute();
        const RichChart* chart = edit->GetSelectedChart();
        const int chartFrame = edit->GetSelectedChartFrame();
        Check(chart && chart->kind == RichChart::Kind::Column && chart->categories.size() == 3 && chart->series.size() == 1 &&
                  tools.Applies(ToolContext::ChartSelected),
              "Insert's Chart: a column chart of three categories, selected - the Chart panel applies");
        Check(chartType && chartType->isEnabled && chartType->isEnabled(), "...its tools are on");
        if (chartType && chartType->kind == ToolKind::List && chartType->list.items && chartType->list.selected && chartType->list.choose) {
            const std::vector<std::string> kinds = chartType->list.items();
            Check(kinds.size() == SpreadsheetChartChoices().size() && !kinds.empty() && kinds[0] == SpreadsheetChartChoiceName(0),
                  "doc-chart-type lists the kinds a sheet's Insert chart offers, by their names");
            Check(chartType->list.selected() == 0, "...and reads " + (kinds.empty() ? std::string() : kinds[0]));
            chartType->list.choose(2);   // Bars
            chart = edit->GetSelectedChart();
            Check(chart && chart->kind == RichChart::Kind::Bar && !chart->stacked && chartType->list.selected() == 2 &&
                      edit->GetSelectedChartFrame() == chartFrame,
                  "doc-chart-type: Bars reaches the document's chart, which stays selected");
            Check(edit->Undo() && edit->GetEditor().GetChart(chartFrame) &&
                      edit->GetEditor().GetChart(chartFrame)->kind == RichChart::Kind::Column,
                  "...one undo step");
            Check(edit->SelectChart(chartFrame), "the chart selected again");
        } else {
            Check(false, "doc-chart-type is a list with items, a choice and a getter");
        }
        Check(!IsOn(*document, "doc-chart-legend"), "doc-chart-legend is off: the sample chart has no legend");
        if (const ToolEntry* legend = Entry(*document, "doc-chart-legend")) legend->execute();
        Check(IsOn(*document, "doc-chart-legend") && edit->GetSelectedChart() && edit->GetSelectedChart()->legend,
              "doc-chart-legend turns the chart's legend on");
        // Chart data: the chart's figures in a small sheet over the window;
        // a figure changed and OK reach the chart, one undo step.
        if (const ToolEntry* data = Entry(*document, "doc-chart-data")) data->execute();
        Pump(app, *window, 50);
        std::shared_ptr<UltraCanvasModalDialog> dataDialog;
        for (const auto& open : UltraCanvasDialogManager::GetActiveDialogs())
            if (open && open->FindChildById("office-chart-data")) dataDialog = open;
        auto* dataGrid = dataDialog ? dynamic_cast<UltraCanvasSpreadsheet*>(dataDialog->FindChildById("office-chart-data")) : nullptr;
        Check(dataGrid != nullptr, "doc-chart-data opens the chart data dialog");
        if (dataDialog && dataGrid) {
            const double first = edit->GetSelectedChart() && !edit->GetSelectedChart()->series.empty() &&
                                         !edit->GetSelectedChart()->series[0].values.empty()
                                     ? edit->GetSelectedChart()->series[0].values[0] : 0.0;
            Check(dataGrid->GetCellNumber(1, 1) == first, "...the first figure in its first cell");
            dataGrid->SetCellValue(1, 1, 99.0);
            dataDialog->CloseDialog(DialogResult::OK);
            Pump(app, *window, 50);
            chart = edit->GetSelectedChart();
            Check(chart && !chart->series.empty() && !chart->series[0].values.empty() && chart->series[0].values[0] == 99.0 &&
                      chart->legend && edit->GetSelectedChartFrame() == chartFrame,
                  "OK gives the chart the figure typed, its legend kept, and it stays selected");
            const RichChart* undone = edit->Undo() ? edit->GetEditor().GetChart(chartFrame) : nullptr;
            Check(undone && undone->series[0].values[0] == first, "...one undo step");
            Check(edit->SelectChart(chartFrame), "the chart selected again");
        }
        if (const ToolEntry* remove = Entry(*document, "doc-chart-delete")) remove->execute();
        Check(edit->GetSelectedChartFrame() < 0 && !edit->SelectChart(chartFrame) && !tools.Applies(ToolContext::ChartSelected),
              "doc-chart-delete removes the chart; the Chart panel goes");

        // Spelling: off, no dictionary looked for; switched on, remembered.
        UltraCanvasSpellChecker& speller = UltraCanvasSpellChecker::Instance();
        const ToolEntry* spelling = Entry(*document, "doc-spelling");
        const ToolEntry* dictionary = Entry(*document, "doc-dictionary");
        Check(spelling && !IsOn(*document, "doc-spelling") && dictionary && dictionary->isEnabled && !dictionary->isEnabled() &&
                  dictionary->list.items().empty() && !speller.IsInitialized(),
              "doc-spelling: off at first, no dictionary looked for");
        speller.SetReplacementListPath("");
        UltraCanvasAppSettings store = UltraCanvasAppSettings::AtFile(PathToUtf8(settingsFolder / "spelling.json"));
        OfficeSettings(store).SetSpellLanguage("de_DE");
        document->AttachSettings(&store);
        Check(!speller.IsInitialized(), "...nor with the settings, while they have it off");
        speller.SetBackend(std::make_unique<OneMistakeBackend>());
        edit->SetMarkdown("A mistaek here\n");
        if (spelling && spelling->execute) spelling->execute();
        Check(edit->IsSpellCheckEnabled() && IsOn(*document, "doc-spelling") && OfficeSettings(store).GetDocumentSpellCheck() &&
                  !OfficeSettings(store).GetSheetSpellCheck(),
              "doc-spelling: on, and remembered, for the documents only");
        Check(speller.GetLanguage() == "de_DE" && speller.GetLanguageDetectionOptions().enabled &&
                  OfficeSettings(store).GetSpellLanguage() == "de_DE" && OfficeSettings(store).GetSpellDetectLanguage(),
              "...in the dictionary remembered, the detection still on");
        auto wait = [&](const std::function<bool()>& done) {
            for (int i = 0; i < 60 && !done(); ++i) Pump(app, *window, 50);
            return done();
        };
        Check(wait([&]() { return edit->GetSpellErrors().size() == 1; }), "...the misspelled word is marked");
        Check(dictionary && dictionary->isEnabled() && dictionary->list.items().size() == 2, "doc-dictionary: the two dictionaries");
        if (dictionary && dictionary->list.items().size() == 2) {
            const int other = 1 - dictionary->list.selected();
            const std::string before = speller.GetLanguage();
            dictionary->list.choose(other);
            Check(speller.GetLanguage() != before && dictionary->list.selected() == other, "doc-dictionary: the other one chosen reads back");
        }

        // The menu at a right-click: on the word its corrections, closest
        // first, then the clipboard and Spelling; beside it without them.
        Check(wait([&]() { return edit->GetSpellErrors().size() == 1; }), "...and the word is marked again");
        auto menuAt = [&](int byteOffset) {
            std::string labels;
            edit->GetEditor().SetCaret({0, byteOffset});
            Pump(app, *window, 60);
            const Rect2Df caret = edit->GetCaretRectForTest();
            UCEvent click;
            click.type = UCEventType::MouseDown;
            click.button = UCMouseButton::Right;
            click.pointer = Point2Di(static_cast<int>(caret.x), static_cast<int>(caret.y + caret.height / 2));
            click.pointerWindow = Point2Di(static_cast<int>(edit->GetPositionInWindow().x) + click.pointer.x,
                                           static_cast<int>(edit->GetPositionInWindow().y) + click.pointer.y);
            if (!edit->onContextMenu || !edit->onContextMenu(click)) return std::string("(no menu)");
            PopupElement* popup = window->GetActivePopupElement();
            auto* menu = popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
            if (!menu) return std::string("(no popup)");
            for (int i = 0; menu->GetItem(i); ++i)
                labels += (labels.empty() ? "" : ", ") + (menu->GetItem(i)->type == MenuItemType::Separator ? std::string("|") : menu->GetItem(i)->label);
            if (labels.rfind("mistake,", 0) == 0 && menu->GetItem(0)->onClick) menu->GetItem(0)->onClick();
            menu->CloseMenu();
            Pump(app, *window, 60);
            return labels;
        };
        const std::string beside = menuAt(1);
        Check(beside == "Cut, Copy, Paste, |, Spelling", "a right-click beside it: " + beside);
        const std::string onWord = menuAt(5);
        Check(onWord == "mistake, mistakes, |, Add to Dictionary, Ignore, Add to Replacement List..., |, Cut, Copy, Paste, |, Spelling",
              "a right-click on the word: " + onWord);
        Check(edit->GetEditor().BlockText(0) == "A mistake here", "...and its first entry corrects it");

        // The next document starts as this one was left, another that is open
        // follows when it comes to the front.
        OfficeSettings(store).SetSpellAutoCorrect(true);
        auto next = CreateDocumentHost(window.get());
        next->AttachSettings(&store);
        next->NewBlank();
        Check(IsOn(*next, "doc-spelling") && speller.IsAutoCorrectEnabled(), "a new document checks its spelling, and corrects it, too");
        if (spelling) spelling->execute();
        Check(!edit->IsSpellCheckEnabled() && !OfficeSettings(store).GetDocumentSpellCheck(), "doc-spelling: off again");
        next->Focus();
        Check(!IsOn(*next, "doc-spelling"), "...in the other document too, once it is in front");
        document->AttachSettings(nullptr);
        speller.SetAutoCorrectEnabled(false);
    } else {
        Check(false, "the document's editor");
    }
    for (const ToolPanelTools& group : ToolsByPanel(document->GetTools())) counts["document " + group.title] = group.tools.size();

    std::printf("\n=== Spreadsheets ===\n");
    auto spreadsheet = CreateSpreadsheetHost(window.get());
    spreadsheet->NewBlank();
    show(*spreadsheet);
    CheckBars(*spreadsheet, "spreadsheet", SpreadsheetBars());
    CheckPanels(spreadsheet->GetTools(), "spreadsheet", everyId);
    if (auto* sheet = dynamic_cast<UltraCanvasSpreadsheet*>(
            dynamic_cast<UltraCanvasContainer*>(spreadsheet->GetContent().get())->FindChildById("office-spreadsheet"))) {
        sheet->Select(CellRange(CellAddress(1, 1)));   // B2: the selection the formats go to, and the active cell
        sheet->SetCellValue(1, 1, 42.0);
        RoundTrip(*spreadsheet, "sheet-fontsize", 15.0);
        RoundTripColour(*spreadsheet, "sheet-textcolour", Color(0x44, 0x72, 0xC4));
        RoundTripColour(*spreadsheet, "sheet-fillcolour", Color(0xFF, 0xF2, 0xCC));
        if (const ToolEntry* borders = Entry(*spreadsheet, "sheet-borders")) {
            bool all = borders->list.choose && borders->list.selected;
            for (int choice : {1, 2, 0}) {
                if (!all) break;
                borders->list.choose(choice);
                all = borders->list.selected() == choice;
            }
            Check(all, "sheet-borders: all, bottom and none chosen read back");
        }
        if (const ToolEntry* font = Entry(*spreadsheet, "sheet-font")) {
            FontPickerChoice choice;
            choice.family = "DejaVu Sans";
            if (font->list.chooseFont) font->list.chooseFont(choice);
            const std::optional<std::string> back = font->list.currentFont ? font->list.currentFont() : std::nullopt;
            Check(back && *back == "DejaVu Sans", "sheet-font: DejaVu Sans chosen, " + back.value_or("none") + " read back");
        }
        if (const ToolEntry* bold = Entry(*spreadsheet, "sheet-bold")) bold->execute();
        auto* boldButton = BarButton(*spreadsheet, "sheet-bold");
        Check(IsOn(*spreadsheet, "sheet-bold") && boldButton && boldButton->IsPressed(), "sheet-bold: on, and pressed on the Home bar");
        // Currency and percent style: on while B2 is one, back to General
        // when clicked on.
        auto category = [sheet]() { return sheet->GetActiveCellNumberFormat().category; };
        const ToolEntry* percent = Entry(*spreadsheet, "sheet-percent");
        const ToolEntry* currency = Entry(*spreadsheet, "sheet-currency");
        if (percent && currency) {
            Check(!IsOn(*spreadsheet, "sheet-percent") && !IsOn(*spreadsheet, "sheet-currency"), "sheet-percent, sheet-currency: off on a number");
            percent->execute();
            auto* percentButton = BarButton(*spreadsheet, "sheet-percent");
            Check(category() == NumberFormatCategory::Percentage && IsOn(*spreadsheet, "sheet-percent") &&
                      !IsOn(*spreadsheet, "sheet-currency") && percentButton && percentButton->IsPressed(),
                  "sheet-percent: B2 a percentage, pressed on the Home bar");
            currency->execute();
            Check(category() == NumberFormatCategory::Currency && IsOn(*spreadsheet, "sheet-currency") &&
                      !IsOn(*spreadsheet, "sheet-percent") && percentButton && !percentButton->IsPressed(),
                  "sheet-currency: B2 an amount of money, the percent button let go");
            const ToolEntry* format = Entry(*spreadsheet, "sheet-format");
            Check(format && format->list.selected && format->list.selected() == 2, "...and the number format list reads Currency");
            currency->execute();
            Check(category() == NumberFormatCategory::General && !IsOn(*spreadsheet, "sheet-currency"),
                  "sheet-currency clicked on again: B2 back to General");
        }
        // Negative numbers in red, a number format of its own kind.
        if (const ToolEntry* red = Entry(*spreadsheet, "sheet-negative-red")) {
            red->execute();
            Check(sheet->GetActiveCellNegativeRed() && IsOn(*spreadsheet, "sheet-negative-red"), "sheet-negative-red: on, and pressed");
            red->execute();
            Check(!sheet->GetActiveCellNegativeRed(), "...and off again");
        }
        if (const ToolEntry* format = Entry(*spreadsheet, "sheet-format")) {
            NumberFormat code;
            code.category = NumberFormatCategory::Custom;
            code.formatCode = "0.0 \"kg\"";
            code.useFormatCode = true;
            sheet->SetSelectionNumberFormat(code);
            Check(format->list.items && format->list.items().size() == 7 && format->list.selected() == 6,
                  "sheet-format: a format code reads as the custom entry, the last");
            sheet->SetSelectionNumberFormat(NumberFormat::General());
        }

        // Rows and columns, SUM and spelling.
        sheet->SelectCell(1, 1);
        if (const ToolEntry* insert = Entry(*spreadsheet, "sheet-insert-row")) insert->execute();
        Check(sheet->GetCellNumber(2, 1) == 42.0, "sheet-insert-row: 42 moves from B2 to B3");
        if (const ToolEntry* remove = Entry(*spreadsheet, "sheet-delete-row")) remove->execute();
        Check(sheet->GetCellNumber(1, 1) == 42.0, "sheet-delete-row: and back");
        sheet->SelectCell(1, 1);
        if (const ToolEntry* insert = Entry(*spreadsheet, "sheet-insert-column")) insert->execute();
        Check(sheet->GetCellNumber(1, 2) == 42.0, "sheet-insert-column: 42 moves to C2");
        if (const ToolEntry* remove = Entry(*spreadsheet, "sheet-delete-column")) remove->execute();
        Check(sheet->GetCellNumber(1, 1) == 42.0, "sheet-delete-column: and back");
        sheet->SelectCell(2, 1);
        if (const ToolEntry* sum = Entry(*spreadsheet, "sheet-sum")) sum->execute();
        Check(sheet->IsEditing() && sheet->GetEditBuffer() == "=SUM(B2)", "sheet-sum: the cell above is taken, " + sheet->GetEditBuffer());
        sheet->CancelEditing();
        const ToolEntry* dictionary = Entry(*spreadsheet, "sheet-dictionary");
        Check(!IsOn(*spreadsheet, "sheet-spelling") && dictionary && dictionary->isEnabled && !dictionary->isEnabled() &&
                  dictionary->list.items().empty(),
              "sheet-spelling: off at first, no dictionary looked for");
        sheet->SelectCell(1, 1);
        Check(!spreadsheet->GetTools().Applies(ToolContext::ChartSelected), "the Chart panel does not apply with no chart selected");
        Check(!spreadsheet->GetTools().Applies(ToolContext::PivotCell), "the Pivot panel does not apply outside a pivot table");
        Check(!spreadsheet->GetTools().Applies(ToolContext::PictureSelected), "the Picture panel does not apply with no picture selected");
        {
            // A picture of the sheet selected (a 1 x 1 PNG): the Picture panel
            // applies, and its Delete picture removes it.
            const ToolEntry* remove = Entry(*spreadsheet, "sheet-picture-delete");
            Check(remove && remove->isEnabled && !remove->isEnabled(), "sheet-picture-delete: off with no picture selected");
            SpreadsheetPicture picture = MakeSpreadsheetPicture(
                {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00,
                 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53, 0xDE, 0x00,
                 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41, 0x54, 0x08, 0xD7, 0x63, 0xF8, 0xCF, 0xC0, 0x00, 0x00, 0x03, 0x01,
                 0x01, 0x00, 0x18, 0xDD, 0x8D, 0xB0, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82},
                "image/png");
            PlaceSpreadsheetPicture(*sheet->GetActiveSheet(), picture, 3, 3);
            const int index = sheet->InsertPicture(picture);
            Check(index == 0 && spreadsheet->GetTools().Applies(ToolContext::PictureSelected) && remove && remove->isEnabled(),
                  "a picture inserted and selected: the Picture panel applies, sheet-picture-delete is on");
            if (remove) remove->execute();
            Check(sheet->GetPictureCount() == 0 && !spreadsheet->GetTools().Applies(ToolContext::PictureSelected),
                  "sheet-picture-delete: the picture removed");
        }
    } else {
        Check(false, "the spreadsheet's grid");
    }
    for (const ToolPanelTools& group : ToolsByPanel(spreadsheet->GetTools())) counts["spreadsheet " + group.title] = group.tools.size();

    std::printf("\n=== Presentations ===\n");
    auto presentation = CreatePresentationHost(window.get());
    presentation->NewBlank();
    show(*presentation);
    CheckBars(*presentation, "presentation", PresentationBars());
    CheckPanels(presentation->GetTools(), "presentation", everyId);
    if (auto* slides = dynamic_cast<UltraCanvasSlideEdit*>(
            dynamic_cast<UltraCanvasContainer*>(presentation->GetContent().get())->FindChildById("office-presentation"))) {
        const ToolTable& tools = presentation->GetTools();
        slides->Editor().ClearSelection();
        Check(!tools.Applies(ToolContext::ShapeSelected), "the Shape panel does not apply with nothing selected");
        const ToolEntry* x = Entry(*presentation, "slides-x");
        Check(x && !x->value.get(), "...and slides-x reads none");
        slides->Editor().SetShapeText(0, "Quarterly results");
        slides->Editor().Select({0});
        Check(tools.Applies(ToolContext::ShapeSelected) && tools.Applies(ToolContext::TextSelected),
              "the Shape and Text panels apply with the title selected");
        RoundTrip(*presentation, "slides-x", 2.5);
        RoundTrip(*presentation, "slides-y", 1.25);
        RoundTrip(*presentation, "slides-width", 20.0);
        RoundTrip(*presentation, "slides-height", 4.0);
        RoundTrip(*presentation, "slides-rotation", 30.0);
        RoundTrip(*presentation, "slides-rotation", 0.0);
        RoundTripColour(*presentation, "slides-fill", Color(0x70, 0xAD, 0x47));
        RoundTripColour(*presentation, "slides-line", Color(0x40, 0x40, 0x40));
        RoundTrip(*presentation, "slides-line-width", 2.25);
        Check(slides->Editor().GetSelection() == std::vector<int>{0}, "the title stays selected through each change");
        if (const ToolEntry* transition = Entry(*presentation, "slides-transition")) {
            if (transition->list.choose) transition->list.choose(1);   // Fade
            Check(transition->list.selected && transition->list.selected() == 1, "slides-transition: Fade chosen reads back");
        }
        RoundTrip(*presentation, "slides-transition-duration", 1.5);
        if (const ToolEntry* bold = Entry(*presentation, "slides-bold")) bold->execute();
        Pump(app, *window, 100);
        auto* boldButton = BarButton(*presentation, "slides-bold");
        Check(IsOn(*presentation, "slides-bold") && boldButton && boldButton->IsPressed(),
              "slides-bold: the title's text bold, and pressed on the Text bar");
        Check(!tools.Applies(ToolContext::PictureSelected) && !tools.Applies(ToolContext::TableSelected),
              "the Picture and Table panels do not apply to a title");

        // Insert > Chart: a chart of sample figures, selected (its data
        // dialog turned off here: Cancel keeps the sample); its type.
        const size_t shapesBefore = slides->Editor().CurrentSlide()->shapes.size();
        UltraCanvasDialogManager::SetEnabled(false);
        if (const ToolEntry* chart = Entry(*presentation, "slides-chart")) chart->execute();
        UltraCanvasDialogManager::SetEnabled(true);
        const PptxSlide* slide = slides->Editor().CurrentSlide();
        const bool inserted = slide->shapes.size() == shapesBefore + 1 && slide->shapes.back().kind == PptxShapeKind::Chart &&
                              slide->shapes.back().chart.kind == RichChart::Kind::Column && !slide->shapes.back().chart.series.empty();
        Check(inserted, "slides-chart: a column chart of sample figures on the slide");
        Check(inserted && slides->Editor().GetSelection() == std::vector<int>{static_cast<int>(shapesBefore)} &&
                  tools.Applies(ToolContext::ChartSelected),
              "...selected: the Chart panel applies");
        if (const ToolEntry* type = Entry(*presentation, "slides-chart-type")) {
            Check(type->list.selected && type->list.selected() == 0, "slides-chart-type: the new chart reads Columns");
            if (type->list.choose) type->list.choose(3);   // Bars, stacked
            const RichChart& now = slides->Editor().CurrentSlide()->shapes.back().chart;
            Check(now.kind == RichChart::Kind::Bar && now.stacked && type->list.selected() == 3 && now.series.size() == 2,
                  "slides-chart-type: Bars, stacked chosen, the chart's data kept");
            slides->Editor().Undo();
            Check(slides->Editor().CurrentSlide()->shapes.back().chart.kind == RichChart::Kind::Column,
                  "slides-chart-type: one step, undone");
        }

        // A table's cell fill: the cell edited last (the table's last cell
        // when none was), and taken away again.
        slides->Editor().ClearSelection();
        Check(!tools.Applies(ToolContext::TableSelected), "the Table panel does not apply with nothing selected");
        const ToolEntry* cellFill = Entry(*presentation, "slides-cell-fill");
        Check(cellFill && !cellFill->value.getColour(), "...and slides-cell-fill reads none");
        const int table = slides->Editor().InsertTable(SlideBox{914400, 914400, 914400 * 6, 914400 * 2}, 3, 3);
        Check(table >= 0 && tools.Applies(ToolContext::TableSelected), "a table inserted and selected: the Table panel applies");
        RoundTripColour(*presentation, "slides-cell-fill", Color(0xFF, 0xC0, 0x00));
        if (table >= 0) {
            const PptxShape& cells = slides->Editor().CurrentSlide()->shapes[static_cast<size_t>(table)];
            Check(cells.cellStyles.size() == 3 && cells.cellStyles[2].size() == 3 && cells.cellStyles[2][2].fill == "FFC000",
                  "slides-cell-fill: the table's last cell filled");
        }
        if (const ToolEntry* noFill = Entry(*presentation, "slides-cell-nofill")) noFill->execute();
        Check(cellFill && !cellFill->value.getColour(), "slides-cell-nofill: the cell's fill taken away");
        Check(slides->Editor().GetSelection() == std::vector<int>{table}, "the table stays selected through each change");

        if (const ToolEntry* table = Entry(*presentation, "slides-table")) {
            Check(table->kind == ToolKind::TableSize && table->insertTable, "slides-table: a table's size, picked on a grid");
            Check(BarButton(*presentation, "slides-table") != nullptr, "slides-table: a button on the Table bar");
            const PptxSlide* slide = slides->Editor().CurrentSlide();
            const size_t before = slide ? slide->shapes.size() : 0;
            if (table->insertTable) table->insertTable(2, 3);
            slide = slides->Editor().CurrentSlide();
            const PptxShape* made = slide && slide->shapes.size() == before + 1 ? &slide->shapes.back() : nullptr;
            const bool sized = made && made->kind == PptxShapeKind::Table && made->rows.size() == 2 &&
                               made->rows.front().size() == 3;
            Check(sized, "slides-table: the size picked is the table put on the slide (2 x 3)");
        }
    } else {
        Check(false, "the presentation's slide editor");
    }
    for (const ToolPanelTools& group : ToolsByPanel(presentation->GetTools())) counts["presentation " + group.title] = group.tools.size();

    std::printf("\n=== The tools per panel ===\n");
    for (const auto& [panel, count] : counts) std::printf("  %s: %zu\n", panel.c_str(), count);
    std::printf("  entries: document %zu, spreadsheet %zu, presentation %zu\n", document->GetTools().entries.size(),
                spreadsheet->GetTools().entries.size(), presentation->GetTools().entries.size());

    window->ClearChildren();
    presentation.reset();
    spreadsheet.reset();
    document.reset();
    app.StopTimer(tick);
    window->Close();
    fs::remove_all(settingsFolder, ec);
    std::printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
