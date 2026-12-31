// Apps/UltraDBAdmin/ui/DbAdminWindow.cpp
// Version: 0.10.1 - the corners are the theme's
// Version: 0.10.0 - DuckDB files
// Version: 0.9.1 - the strip of open objects stays one line; the button bars wrap (MakeToolbar)
// Version: 0.9.0 - the dark look: the window's colours follow it (UltraCanvasThemeFollow), the tree's
//                  red rows too; "No schemas" and "Empty" dimmed rows; the texts in the person's language;
//                  closing with one staged change says it has not been written (it said "has been")
// Version: 0.8.0 - a read held off by the window's write asked again in its session's line once the job
//                  queue has run that write (AskAgain): cancellable, and not asked once no longer wanted
// Version: 0.7.0 - the tree's reads and a table's description on Browse's session (RunOnSession),
//                  asked again on the job queue when the window's own write holds the file; the
//                  SQL tab says MongoDB runs no SQL before anything is run
// Version: 0.6.0 - PostIfAlive; Search's and the Documents tab's queries stopped with the window;
//                  Prev / Next while a page is read
// Version: 0.5.0 - Browse's pages and count on UltraDatabase's workers (RunOnSession), on its own session
// Version: 0.4.1 - the empty window and a new connection name SQL Server and MongoDB
// Version: 0.4.0 - the relay: its sign-in, a ticket brought back to the page
// Version: 0.3.0 - tabs of open objects, the tree's operations, Search, the SQL log, Run statement,
//                 Explain, snippets, auto-commit, the typed row form; the cell editor follows the grid
// Version: 0.2.0 - filters, editing in the cell, blobs, rows copied as text
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminWindow.h"

#include "DbAdminBlob.h"
#include "DbAdminBlobDialog.h"
#include "DbAdminConnectionDialog.h"
#include "DbAdminDuckdb.h"
#include "DbAdminFormat.h"
#include "DbAdminImportDialog.h"
#include "DbAdminOperationDialogs.h"
#include "DbAdminSqlScript.h"
#include "DbAdminRowDialog.h"
#include "DbAdminStructureDialog.h"
#include "DbAdminTheme.h"
#include "DbAdminWindowParts.h"
#if defined(ULTRADBADMIN_WEB)
#include "web/DbAdminRelayWeb.h"
#else
#include "UltraCanvasUtils.h"
#include <UltraNet/UltraNetOAuth2.h>
#include <UltraNet/UltraNetSocket.h>
#include <UltraNet/UltraNetUrl.h>
#include <thread>
#endif

#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasListSelection.h"
#include "UltraCanvasCSVExportDialog.h"
#include "UltraCanvasCSVImportDialog.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasModalDialog.h"
#include <UltraLocalisation/UltraLocalisation.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <utility>

// ULTRADBADMIN_VERSION comes from the build alone: CMake reads the first line
// of Docs/UltraDBAdmin/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and
// passes it as a compile definition. No fallback here, so a build that lost
// it fails instead of reporting a wrong number.
#ifndef ULTRADBADMIN_VERSION
#error "ULTRADBADMIN_VERSION is not defined: build through CMake, which reads it from Docs/UltraDBAdmin/CHANGELOG.md"
#endif

using namespace UltraCanvas;

namespace UltraDBAdmin {
using namespace window;

namespace {

// A row's own text colour is the danger red (a production connection, a
// read that failed) - the only colour the window gives a row: the look's red
// on each again when the look changes.
void RecolourRows(TreeNode* node, const Color& danger) {
    if (!node) return;
    if (node->data.textColor != Colors::Black) node->data.textColor = danger;
    for (auto& child : node->children) RecolourRows(child.get(), danger);
}

} // namespace

DbAdminWindow::~DbAdminWindow() {
    // Nothing posted from now on reaches the window; then the threads end.
    *exportStop_ = true;
    *documentsStop_ = true;
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        if (logTimer_) app->StopTimer(logTimer_);
        if (cellTimer_) app->StopTimer(cellTimer_);
        if (monitorTimer_) app->StopTimer(monitorTimer_);
    }
    if (logObserver_) UltraDb_RemoveStatementObserver(logObserver_);
    alive_.reset();
    // Browse's page and count, the Documents tab's, the table being
    // searched: stopped, and waited for a moment, so none is still in a
    // driver while the program ends (their work holds nothing of the
    // window's).
    const std::vector<UltraDbHandle> running = {pageQuery_, countQuery_, documentsPageQuery_, documentsCountQuery_,
                                                searchQuery_};
    for (const UltraDbHandle h : running)
        if (h != UltraDbInvalidHandle) UltraDb_CancelAsync(h);
    for (const UltraDbHandle h : running)
        if (h != UltraDbInvalidHandle) UltraDb_WaitAsync(h, 2000);
    if (!searchSession_.empty()) UltraDb_CloseConnection(searchSession_);
    jobs_.Stop();
    runners_.clear();
}

bool DbAdminWindow::Initialize(const std::string& dataDirectory) {
    std::string error;
    if (dataDirectory.empty()) {
        store_.OpenInMemory();
#if !defined(ULTRADBADMIN_WEB)
        // A page keeps nothing by design: the relay is its list.
        storeNote_ = Tr("No data folder: connections are kept until the app closes.");
#endif
    } else if (!store_.Open(dataDirectory, error)) {
        store_.OpenInMemory();
        storeNote_ = TrF("Connections cannot be saved ({0}); they are kept until the app closes.", error);
    }
    if (!snippets_.Open(dataDirectory, error)) {
        snippets_.Open(std::string(), error);
        storeNote_ = TrF("Snippets cannot be kept: {0}", error);
    }
    // The SQL log: every statement on the app's own sessions, whichever
    // thread ran it; the list shows what is new every few hundred ms.
    logObserver_ = SqlLog::Attach(log_, [](const std::string& name) { return !ConnectionIdOf(name).empty(); });

    WindowConfig config;
    config.title     = std::string("UltraDBAdmin ") + ULTRADBADMIN_VERSION;
    config.width     = static_cast<int>(kWindowWidth);
    config.height    = static_cast<int>(kWindowHeight);
    config.minWidth  = 860;
    config.minHeight = 520;
    window_ = CreateWindow(config);
    if (!window_) return false;

    // White cards on the grey ground: the header, the tree and the tabs.
    page_ = CreateContainer("dbaPage", 0, 0, 0, 0);
    MakePlainColumn(page_);
    page_->SetPadding(kPagePadding);
    UltraCanvasThemeFollow::Fill(page_, &ThemeRoles::ground);

    auto toolbar = BuildToolbar();
    page_->AddChild(toolbar);
    PinToolbar(toolbar);

    split_ = CreateHorizontalSplitPane("dbaSplit", 0, 0, 0, 0);
    split_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(split_);
    auto treePane = split_->AddPane(1.0);
    auto tabPane  = split_->AddPane(3.0);
    split_->SetPaneFixedSize(0, kTreeWidth);
    split_->SetPaneMinSize(0, kTreeMinWidth);
    split_->SetPaneMinSize(1, 420);
    MakePlainColumn(treePane);
    MakePlainColumn(tabPane);
    FillWith(treePane, BuildTreePane());

    // On the right: the tabs' card above, the SQL log's below.
    rightSplit_ = CreateVerticalSplitPane("dbaRightSplit", 0, 0, 0, 0);
    rightSplit_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(rightSplit_);
    auto cardPane = rightSplit_->AddPane(4.0);
    auto logPane  = rightSplit_->AddPane(1.0);
    rightSplit_->SetPaneFixedSize(1, kLogHeight);
    rightSplit_->SetPaneMinSize(0, 300);
    rightSplit_->SetPaneMinSize(1, 70);
    MakePlainColumn(cardPane);
    MakePlainColumn(logPane);
    // The tabs' card: the pane draws it, a pixel round the tabs.
    MakeCard(cardPane);
    cardPane->SetPadding(1.0f);
    cardPane->layout.SetFlexGap(0);
    objectStrip_ = MakeToolbar("dbaObjects", static_cast<float>(kObjectStripHeight), false);
    objectStrip_->layout.SetFlexGap(4);
    objectStrip_->SetPadding(4.0f, 8.0f, 0.0f, 8.0f);
    cardPane->AddChild(objectStrip_);
    PinToolbar(objectStrip_);
    FillWith(logPane, BuildLogPanel());

    tabs_ = CreateTabbedContainer("dbaTabs", 0, 0, 0, 0);
    tabs_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    tabs_->SetTabStyle(TabStyle::Modern);
    tabs_->SetTabHeight(38);
    tabs_->SetTabMinWidth(110);
    tabs_->SetFollowTheme(true);
    tabs_->SetActiveTabIndicatorThickness(3);
    tabs_->AddTab(Tr("Browse"), BuildBrowsePage());
    tabs_->AddTab(Tr("Structure"), BuildStructurePage());
    tabs_->AddTab("SQL", BuildSqlPage());
    tabs_->AddTab(Tr("Search"), BuildSearchPage());
    tabs_->AddTab(Tr("Relations"), BuildRelationsPage());
    tabs_->AddTab(Tr("Routines"), BuildRoutinesPage());
    tabs_->AddTab(Tr("Server"), BuildServerPage());
    tabs_->AddTab(Tr("Documents"), BuildDocumentsPage());
    tabs_->SetTabIcon(kBrowseTab, IconPath("tab-browse"));
    tabs_->SetTabIcon(kStructureTab, IconPath("tab-structure"));
    tabs_->SetTabIcon(kSqlTab, IconPath("tab-sql"));
    tabs_->SetTabIcon(kSearchTab, IconPath("tab-search"));
    tabs_->SetTabIcon(kRelationsTab, IconPath("tab-relations"));
    tabs_->SetTabIcon(kRoutinesTab, IconPath("tab-routines"));
    tabs_->SetTabIcon(kServerTab, IconPath("tab-server"));
    tabs_->SetTabIcon(kDocumentsTab, IconPath("tab-documents"));
    tabs_->SetActiveTab(kBrowseTab);
    tabs_->onTabChange = [this](int, int index) { OnPageShown(index); };
    FillWith(cardPane, tabs_);
    FillWith(tabPane, rightSplit_);
    FillWith(page_, split_);

    window_->AddChild(page_);
    LayoutForSize(kWindowWidth, kWindowHeight);
    window_->onWindowResize = [this](int width, int height) {
        LayoutForSize(static_cast<float>(width), static_cast<float>(height));
    };
    // Staged changes are not lost to a closed window without a word.
    window_->onWindowClosing = [this]() -> bool {
        if (committing_ || applying_ || importing_ || exporting_) {
            SetStatus(Tr("Changes are being written: close the window once that has finished."));
            return false;
        }
        const size_t staged = StagedEverywhere();
        if (staged == 0) return true;
        UltraCanvasDialogManager::ShowConfirmation(
            TrN("Drop {n} staged change and close UltraDBAdmin? It has not been written.",
                "Drop {n} staged changes and close UltraDBAdmin? None of them has been written.",
                static_cast<long long>(staged)),
            Tr("Uncommitted changes"),
            [this](bool confirmed) {
                if (!confirmed) return;
                for (auto& tab : openTabs_) { tab.edits.Revert(); tab.structure.Revert(); }
                edits_.Revert();
                structure_.Revert();
                window_->Close();
            },
            window_.get());
        return false;
    };

    // Every connection gets its two sessions; each opens on its first query.
    for (const auto& spec : store_.All()) {
        const UltraDbResult registered = store_.Register(spec);
        if (!registered) storeNote_ = spec.name + ": " + registered.message;
    }
    RebuildTree();
    ClearObject(Tr("Pick a table or view in the tree."));
    RebuildObjectStrip();
    UpdateSqlBar();
    UpdateSearchBar();
    UpdateRelationsBar();
    UpdateRoutinesBar();
    UpdateServerBar();
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        logTimer_ = app->StartTimer(kLogRefreshMs, true, [this](TimerId) { RefreshLog(); });
        // The monitor reads only while its charts are in sight.
        monitorTimer_ = app->StartTimer(kMonitorIntervalMs, true, [this](TimerId) {
            if (tabs_->GetActiveTab() == kServerTab && serverShown_ == ServerView::Monitor) ReadMonitor(false);
        });
    }
    if (!storeNote_.empty()) SetStatus(storeNote_, true);
    else if (store_.All().empty()) SetStatus(Tr("No connections yet - Add connection names a SQLite or DuckDB file, or a PostgreSQL, MySQL / MariaDB, SQL Server or MongoDB server."));
    else SetStatus(TrN("{n} connection. Expand it to see its tables.", "{n} connections. Expand one to see its tables.",
                       static_cast<long long>(store_.All().size())));
    return true;
}

void DbAdminWindow::Show() {
#if defined(ULTRADBADMIN_WEB)
    // The page is the screen: the window fills the browser's viewport.
    if (window_) window_->Maximize();
#endif
    if (window_) window_->Show();
#if defined(ULTRADBADMIN_WEB)
    // The browser has its databases through the relay alone: back from its
    // sign-in with a ticket, or asked for it first.
    const std::string ticket = TakeRelayTicket();
    if (!ticket.empty()) {
        const std::string url = DefaultRelayUrl();
        SetStatus(TrF("Signed in - asking the relay at {0}…", url));
        ConnectWithToken(url, ticket, [this](const std::string& failed) {
            if (failed.empty()) return;
            SetStatus(failed, true);
            ConnectRelay();
        });
    } else if (store_.All().empty()) {
        ConnectRelay();
    }
#endif
}

void DbAdminWindow::LayoutForSize(float width, float height) {
    if (!page_) return;
    // SetElementSize, not SetBounds: the layout engine sizes from the CSS
    // dimensions, so a bounds-only change is overwritten on the next pass.
    page_->SetElementAbsolutePosition(Point2Df(0.0f, 0.0f));
    page_->SetElementSize(Size2Df(std::max(400.0f, width), std::max(240.0f, height)));
    page_->InvalidateLayout();
    if (window_) window_->AddDirtyRectangle(
        Rect2Di(0, 0, static_cast<int>(width), static_cast<int>(height)));
}

// ===== CONSTRUCTION =====

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildToolbar() {
    auto bar = MakeToolbar("dbaToolbar", kHeaderHeight);
    MakeCard(bar);
    bar->SetPadding(0.0f, 10.0f);

    auto title = CreateLabel("dbaTitle", 0, 0, 0, 24, "UltraDBAdmin");
    title->SetFontSize(15.0f);
    title->SetFontWeight(FontWeight::Bold);
    AccentInk(title);
    title->layoutItem.SetFlexShrink(0);
    title->SetMargin(0.0f, 6.0f);
    bar->AddChild(title);
    bar->AddChild(MakeBarDivider("dbaTitleDivider"));

    auto add = MakeActionButton("dbaAdd", Tr("Add connection"), "add",
                                Tr("A SQLite or DuckDB file, or a PostgreSQL, MySQL / MariaDB, SQL Server or MongoDB server"),
                                ButtonRole::Primary);
    add->SetOnClick([this]() { AddConnection(); });
    bar->AddChild(add);

    editButton_ = MakeActionButton("dbaEdit", Tr("Edit"), "edit", Tr("Change the selected connection"));
    editButton_->SetOnClick([this]() { EditConnection(); });
    bar->AddChild(editButton_);

    removeButton_ = MakeActionButton("dbaRemove", Tr("Remove"), "delete",
                                     Tr("Take the selected connection off the list; the database is not touched"),
                                     ButtonRole::Danger);
    removeButton_->SetOnClick([this]() { RemoveConnection(); });
    bar->AddChild(removeButton_);

    auto relay = MakeActionButton("dbaRelay", Tr("Relay"), "relay",
                                  Tr("The connections an UltraDBAdmin relay offers you - the databases behind it, "
                                     "with passwords that stay there"));
    relay->SetOnClick([this]() { ConnectRelay(); });
    bar->AddChild(relay);
#if defined(ULTRADBADMIN_WEB)
    // In the browser a database is reached through the relay alone: there is
    // no file to open and no server to name.
    add->SetVisible(false);
    editButton_->SetVisible(false);
#endif

    auto refresh = MakeActionButton("dbaRefresh", Tr("Refresh"), "refresh",
                                    Tr("Read the selected connection's schemas and tables again"));
    refresh->SetOnClick([this]() { RefreshSelected(); });
    bar->AddChild(refresh);
    bar->AddChild(MakeBarDivider("dbaStatusDivider"));

    statusLabel_ = MakeBarStatus("dbaStatus");
    bar->AddChild(statusLabel_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildTreePane() {
    auto pane = CreateContainer("dbaTreePane", 0, 0, 0, 0);
    MakePlainColumn(pane);
    MakeCard(pane);
    pane->SetPadding(6.0f);
    auto heading = CreateLabel("dbaTreeHeading", 0, 0, 0, 22, Tr("CONNECTIONS"));
    heading->SetFontSize(10.5f);
    heading->SetFontWeight(FontWeight::Bold);
    MessageInk(heading);
    heading->SetMargin(2.0f, 6.0f, 0.0f, 6.0f);
    heading->layoutItem.SetFlexShrink(0);
    pane->AddChild(heading);
    tree_ = std::make_shared<UltraCanvasTreeView>("dbaTree");
    StyleTree(tree_);
    UltraCanvasThemeFollow::Style(tree_, "rows", [](UltraCanvasTreeView& tree, const UltraCanvasTheme& theme) {
        RecolourRows(tree.GetRootNode(), theme.roles.danger);
        tree.RequestRedraw();
    });
    tree_->SetSelectionMode(TreeSelectionMode::Single);
    // A connection is opened only when it is expanded: the children are read
    // then, from the placeholder each unread node carries.
    tree_->onNodeExpanded = [this](TreeNode* node) {
        if (!node || node->children.size() != 1) return;
        const NodeRef* child = RefOf(node->children.front()->data.nodeId);
        if (child && child->kind == NodeRef::Kind::Placeholder) LoadChildren(node->data.nodeId);
    };
    tree_->onNodeSelected = [this](TreeNode* node) { OnNodeSelected(node); };
    tree_->onNodeRightClicked = [this](TreeNode* node, const UCEvent& event) { ShowTreeMenu(node, event); };
    FillWith(pane, tree_);
    return pane;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildBrowsePage() {
    auto page = MakeTabPage("dbaBrowsePage");
    auto bar = MakeToolbar("dbaBrowseBar");

    // Icons alone: the pair reads as a pager beside the row range.
    prevButton_ = MakeActionButton("dbaPrev", "", "previous", Tr("The page before"));
    prevButton_->SetOnClick([this]() { if (pageIndex_ > 0) LoadPage(pageIndex_ - 1); });
    bar->AddChild(prevButton_);

    nextButton_ = MakeActionButton("dbaNext", "", "next", Tr("The page after"));
    nextButton_->SetOnClick([this]() { LoadPage(pageIndex_ + 1); });
    bar->AddChild(nextButton_);

    browseInfo_ = CreateLabel("dbaBrowseInfo", 0, 0, 220, 24, "");
    browseInfo_->layoutItem.SetFlexShrink(0);
    bar->AddChild(browseInfo_);

    browseNote_ = MakeBarStatus("dbaBrowseNote");
    bar->AddChild(browseNote_);

    importButton_ = MakeActionButton("dbaImport", Tr("Import"), "import",
                                     Tr("Put the rows of a CSV file or a workbook into this table, all or none"));
    importButton_->SetOnClick([this]() { ImportIntoTable(); });
    bar->AddChild(importButton_);

    exportButton_ = MakeActionButton("dbaExport", Tr("Export"), "export",
                                     Tr("Write every row of this table or view to a file: CSV, TSV, JSON, SQL or a workbook"));
    exportButton_->SetOnClick([this]() { ExportRows(ExportSource::Table); });
    bar->AddChild(exportButton_);
    bar->AddChild(MakeBarDivider("dbaBrowseDivider"));

    reloadButton_ = MakeActionButton("dbaReload", Tr("Reload"), "refresh", Tr("Read this page and the row count again"));
    reloadButton_->SetOnClick([this]() {
        if (!pager_) return;
        LoadPage(pageIndex_);
        CountRows();
    });
    bar->AddChild(reloadButton_);

    page->AddChild(bar);
    PinToolbar(bar);
    auto editBar = BuildEditBar();
    page->AddChild(editBar);
    PinToolbar(editBar);
    auto filterBar = BuildFilterBar();
    page->AddChild(filterBar);
    PinToolbar(filterBar);

    browseModel_ = std::make_shared<ResultSetModel>();
    browseModel_->SetPending(&edits_);
    browseView_ = MakeList("dbaBrowseGrid", browseModel_);
    FitResultColumns(*browseView_);
    browseView_->SetSelection(std::make_shared<UltraCanvasMultiSelection>());
    // The order is the server's: a click on a header asks for the page again,
    // ORDER BY that column (then the key) - never a sort of the 200 rows shown.
    browseView_->onHeaderClicked = [this](int column) { SortBrowse(column); };
    browseView_->onCellDoubleClicked = [this](int row, int column, const Point2Di&) { BeginCellEdit(row, column); };
    browseView_->onContextMenu = [this](int row, const UCEvent& event) { ShowBrowseMenu(row, event); };
    browseView_->onKeyDown = [this](const UCEvent& event) {
        if (event.ctrl && event.virtualKey == UCKeys::C) { CopyRows(RowsSource::Browse, ExportFormat::Csv); return true; }
        return false;
    };
    FillWith(page, browseView_);

    // The cell editor: a text field laid over the cell being edited, out of
    // the page's flow, hidden until a double-click places it.
    cellEditor_ = CreateTextInput("dbaCellEditor", 0, 0, 100, 24);
    UltraCanvasThemeFollow::Style(cellEditor_, "style", [](UltraCanvasTextInput& editor, const UltraCanvasTheme& theme) {
        TextInputStyle editorStyle = TextInputStyle::FromTheme(theme, editor.GetStyle());
        editorStyle.borderColor = editorStyle.focusBorderColor = theme.roles.accent;
        editorStyle.borderWidth = 2;
        editorStyle.borderRadius = static_cast<int>(ThemeRadius::Control);
        editorStyle.paddingLeft = editorStyle.paddingRight = 4;
        editorStyle.paddingTop = editorStyle.paddingBottom = 1;
        editor.SetStyle(editorStyle);
    });
    cellEditor_->SetShowValidationState(false);
    cellEditor_->onEnterPressed = [this](const std::string&) { FinishCellEdit(true); return true; };
    cellEditor_->onEscapePressed = [this]() { FinishCellEdit(false); return true; };
    cellEditor_->onFocusLost = [this]() { FinishCellEdit(true); };
    if (!cellEditor_->layoutItem.position) cellEditor_->layoutItem.position = CSSLayout::Position();
    cellEditor_->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
    cellEditor_->SetVisible(false);
    page->AddChild(cellEditor_);
    browsePage_ = page;
    return page;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildFilterBar() {
    auto bar = MakeToolbar("dbaFilterBar");
    auto label = CreateLabel("dbaFilterLabel", 0, 0, 0, 24, Tr("Filter"));
    MessageInk(label);
    label->layoutItem.SetFlexShrink(0);
    bar->AddChild(label);

    filterColumn_ = CreateDropdown("dbaFilterColumn", 0, 0, 150, kControlHeight);
    filterColumn_->layoutItem.SetFlexShrink(0);
    filterColumn_->SetFollowTheme(true);
    filterColumn_->SetTooltip(Tr("The column to filter on: one filter per column, all of them must hold"));
    filterColumn_->onSelectionChanged = [this](int index, const DropdownItem&) { ShowFilterOf(index); };
    bar->AddChild(filterColumn_);

    filterOp_ = CreateDropdown("dbaFilterOp", 0, 0, 112, kControlHeight);
    filterOp_->layoutItem.SetFlexShrink(0);
    filterOp_->SetFollowTheme(true);
    for (const FilterOp op : FilterOps()) filterOp_->AddItem(FilterOpText(op));
    filterOp_->SetSelectedIndex(0, false);
    filterOp_->onSelectionChanged = [this](int, const DropdownItem&) { UpdateFilterBar(); };
    bar->AddChild(filterOp_);

    filterValue_ = CreateTextInput("dbaFilterValue", 0, 0, 150, kControlHeight);
    filterValue_->layoutItem.SetFlexShrink(0);
    filterValue_->SetFollowTheme(true);
    filterValue_->SetShowValidationState(false);
    filterValue_->SetPlaceholder(Tr("value"));
    filterValue_->SetTooltip(Tr("Compared as the column's type: 100 with a number, 2026-01-31 with a date"));
    filterValue_->onEnterPressed = [this](const std::string&) { ApplyFilter(); return true; };
    bar->AddChild(filterValue_);

    filterApplyButton_ = MakeActionButton("dbaFilterApply", TrC("button", "Filter"), "filter",
                                          Tr("Show only the rows this comparison holds for (Enter)"));
    filterApplyButton_->SetOnClick([this]() { ApplyFilter(); });
    bar->AddChild(filterApplyButton_);

    filterRemoveButton_ = MakeActionButton("dbaFilterRemove", "", "clear", Tr("Drop the chosen column's filter"));
    filterRemoveButton_->SetOnClick([this]() { RemoveFilter(); });
    bar->AddChild(filterRemoveButton_);

    filterClearButton_ = MakeActionButton("dbaFilterClear", Tr("Clear"), "", Tr("Drop every filter: all rows again"));
    filterClearButton_->SetOnClick([this]() { ClearFilters(); });
    bar->AddChild(filterClearButton_);

    filterSummary_ = MakeBarStatus("dbaFilterSummary");
    bar->AddChild(filterSummary_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildEditBar() {
    auto bar = MakeToolbar("dbaEditBar");

    addRowButton_ = MakeActionButton("dbaAddRow", Tr("Add row"), "add", Tr("Stage a new row"));
    addRowButton_->SetOnClick([this]() { AddRow(); });
    bar->AddChild(addRowButton_);

    editRowButton_ = MakeActionButton("dbaEditRow", Tr("Edit row"), "edit",
                                      Tr("Stage changes to the selected row (or double-click it)"));
    editRowButton_->SetOnClick([this]() { EditRow(SelectedBrowseRow()); });
    bar->AddChild(editRowButton_);

    deleteRowButton_ = MakeActionButton("dbaDeleteRow", Tr("Delete row"), "delete",
                                        Tr("Stage the deletion of the selected row"), ButtonRole::Danger);
    deleteRowButton_->SetOnClick([this]() { DeleteSelectedRow(); });
    bar->AddChild(deleteRowButton_);

    pendingLabel_ = MakeBarStatus("dbaPending");
    bar->AddChild(pendingLabel_);

    previewButton_ = MakeActionButton("dbaPreview", Tr("Preview SQL"), "preview", Tr("The statements Commit will run"));
    previewButton_->SetOnClick([this]() { PreviewChanges(); });
    bar->AddChild(previewButton_);

    revertButton_ = MakeActionButton("dbaRevert", Tr("Revert"), "revert", Tr("Drop every staged change"));
    revertButton_->SetOnClick([this]() { RevertChanges(); });
    bar->AddChild(revertButton_);

    commitButton_ = MakeActionButton("dbaCommit", Tr("Commit"), "apply", Tr("Write every staged change, in one transaction"),
                                     ButtonRole::Primary);
    commitButton_->SetOnClick([this]() { CommitChanges(); });
    bar->AddChild(commitButton_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildStructurePage() {
    auto page = MakeTabPage("dbaStructurePage");
    auto infoBar = MakeToolbar("dbaStructureInfoBar");
    structureInfo_ = MakeBarStatus("dbaStructureInfo");
    infoBar->AddChild(structureInfo_);

    renameTableButton_ = MakeActionButton("dbaRenameTable", Tr("Rename table"), "rename", Tr("Stage a new name for the table"));
    renameTableButton_->SetOnClick([this]() { RenameTable(); });
    infoBar->AddChild(renameTableButton_);
    infoBar->AddChild(MakeBarDivider("dbaStructureDivider"));

    structurePreviewButton_ = MakeActionButton("dbaStructurePreview", Tr("Preview SQL"), "preview",
                                               Tr("The statements Apply will run"));
    structurePreviewButton_->SetOnClick([this]() { PreviewStructure(); });
    infoBar->AddChild(structurePreviewButton_);

    structureRevertButton_ = MakeActionButton("dbaStructureRevert", Tr("Revert"), "revert",
                                              Tr("Drop every staged structure change"));
    structureRevertButton_->SetOnClick([this]() { RevertStructure(); });
    infoBar->AddChild(structureRevertButton_);

    structureApplyButton_ = MakeActionButton("dbaStructureApply", Tr("Apply"), "apply",
                                             Tr("Change the table: every staged change, in one transaction"),
                                             ButtonRole::Primary);
    structureApplyButton_->SetOnClick([this]() { ApplyStructure(); });
    infoBar->AddChild(structureApplyButton_);
    page->AddChild(infoBar);
    PinToolbar(infoBar);

    auto editBar = BuildStructureBar();
    page->AddChild(editBar);
    PinToolbar(editBar);

    auto split = CreateVerticalSplitPane("dbaStructureSplit", 0, 0, 0, 0);
    split->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(split);
    auto columnsPane     = split->AddPane(3.0);
    auto constraintsPane = split->AddPane(2.0);
    auto definitionPane  = split->AddPane(1.5);
    for (int i = 0; i < 3; ++i) split->SetPaneMinSize(i, 60);
    MakePlainColumn(columnsPane);
    MakePlainColumn(constraintsPane);
    MakePlainColumn(definitionPane);

    // Both lists show the table as it is to be: the staged edits over it.
    columnModel_ = std::make_shared<ColumnSchemaModel>();
    columnModel_->SetPending(&structure_);
    columnView_ = MakeList("dbaColumns", columnModel_);
    columnView_->onItemDoubleClicked = [this](int row) { EditColumn(row); };
    FillWith(columnsPane, columnView_);

    constraintModel_ = std::make_shared<ConstraintModel>();
    constraintModel_->SetPending(&structure_);
    constraintView_ = MakeList("dbaConstraints", constraintModel_);
    FillWith(constraintsPane, constraintView_);

    definitionArea_ = std::make_shared<UltraCanvasTextArea>("dbaDefinition");
    definitionArea_->ApplyCodeStyle("SQL");
    FrameLine(definitionArea_);
    definitionArea_->SetReadOnly(true);
    definitionArea_->SetWordWrap(true);
    FillWith(definitionPane, definitionArea_);

    FillWith(page, split);
    return page;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildStructureBar() {
    auto bar = MakeToolbar("dbaStructureBar");

    addColumnButton_ = MakeActionButton("dbaAddColumn", Tr("Add column"), "add", Tr("Stage a new column"));
    addColumnButton_->SetOnClick([this]() { AddColumn(); });
    bar->AddChild(addColumnButton_);

    editColumnButton_ = MakeActionButton("dbaEditColumn", Tr("Edit column"), "edit",
                                         Tr("Stage a new name, type, NOT NULL or default for the selected column "
                                            "(or double-click it)"));
    editColumnButton_->SetOnClick([this]() { EditColumn(SelectedColumn()); });
    bar->AddChild(editColumnButton_);

    dropColumnButton_ = MakeActionButton("dbaDropColumn", Tr("Drop column"), "delete",
                                         Tr("Stage dropping the selected column, with its data; on a column "
                                            "already to be dropped, keep it after all"),
                                         ButtonRole::Danger);
    dropColumnButton_->SetOnClick([this]() { DropSelectedColumn(); });
    bar->AddChild(dropColumnButton_);
    bar->AddChild(MakeBarDivider("dbaIndexDivider"));

    addIndexButton_ = MakeActionButton("dbaAddIndex", Tr("Add index"), "key",
                                       Tr("Stage a new index, on the selected column to begin with"));
    addIndexButton_->SetOnClick([this]() { AddIndex(); });
    bar->AddChild(addIndexButton_);

    dropIndexButton_ = MakeActionButton("dbaDropIndex", Tr("Drop index"), "delete",
                                        Tr("Stage dropping the index selected in the list of keys and indexes"),
                                        ButtonRole::Danger);
    dropIndexButton_->SetOnClick([this]() { DropSelectedIndex(); });
    bar->AddChild(dropIndexButton_);

    structurePending_ = MakeBarStatus("dbaStructurePending");
    bar->AddChild(structurePending_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildSqlPage() {
    auto page = MakeTabPage("dbaSqlPage");
    auto bar = MakeToolbar("dbaSqlBar");

    runButton_ = MakeActionButton("dbaRun", Tr("Run"), "run",
                                  Tr("Run the selected text, or the whole script (Ctrl+Enter)"), ButtonRole::Primary);
    runButton_->SetOnClick([this]() { RunSql(); });
    bar->AddChild(runButton_);

    runStatementButton_ = MakeActionButton("dbaRunStatement", "", "run-statement",
                                           Tr("Run the statement under the caret, alone (Ctrl+Shift+Enter)"));
    runStatementButton_->SetOnClick([this]() { RunSql(RunScope::Statement); });
    bar->AddChild(runStatementButton_);

    explainButton_ = MakeActionButton("dbaExplain", Tr("Explain"), "explain",
                                      Tr("How the database would run the selection, or the statement under the caret: "
                                         "its plan, not its rows (EXPLAIN; never ANALYZE, which would run it)"));
    explainButton_->SetOnClick([this]() { RunSql(RunScope::Explain); });
    bar->AddChild(explainButton_);

    stopButton_ = MakeActionButton("dbaStop", Tr("Stop"), "stop", Tr("Cancel the running statement"), ButtonRole::Danger);
    stopButton_->SetOnClick([this]() { StopSql(); });
    bar->AddChild(stopButton_);
    bar->AddChild(MakeBarDivider("dbaSqlFileDivider"));

    importSqlButton_ = MakeActionButton("dbaImportSql", "", "import",
                                        Tr("Import SQL: run a SQL file (.sql, or .sql.gz) on the connection picked in the tree"));
    importSqlButton_->SetOnClick([this]() { ImportSql(); });
    bar->AddChild(importSqlButton_);

    exportRowsButton_ = MakeActionButton("dbaExportRows", "", "export",
                                         Tr("Export rows: write the rows shown below to a file - CSV, TSV, JSON, SQL or a workbook"));
    exportRowsButton_->SetOnClick([this]() { ExportRows(ExportSource::Result); });
    bar->AddChild(exportRowsButton_);
    bar->AddChild(MakeBarDivider("dbaSqlHistoryDivider"));

    snippetsButton_ = MakeActionButton("dbaSnippets", Tr("Snippets"), "snippet",
                                       Tr("Saved SQL: put one in the editor, or keep the editor's under a name"));
    snippetsButton_->SetOnClick([this]() { ShowSnippetsMenu(); });
    bar->AddChild(snippetsButton_);

    historyDropdown_ = CreateDropdown("dbaHistory", 0, 0, 180, kControlHeight);
    historyDropdown_->layoutItem.SetFlexShrink(0);
    historyDropdown_->SetFollowTheme(true);
    historyDropdown_->SetTooltip(Tr("Scripts run on this connection, newest first: pick one to put it back in the editor"));
    historyDropdown_->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (index >= 0 && static_cast<size_t>(index) < historyShown_.size())
            sqlEditor_->SetText(historyShown_[static_cast<size_t>(index)]);
    };
    bar->AddChild(historyDropdown_);

    sqlInfo_ = MakeBarStatus("dbaSqlInfo");
    bar->AddChild(sqlInfo_);

    page->AddChild(bar);
    PinToolbar(bar);

    auto split = CreateVerticalSplitPane("dbaSqlSplit", 0, 0, 0, 0);
    split->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(split);
    auto editorPane  = split->AddPane(2.0);
    auto resultsPane = split->AddPane(3.0);
    split->SetPaneMinSize(0, 80);
    split->SetPaneMinSize(1, 120);
    MakePlainColumn(editorPane);
    MakePlainColumn(resultsPane);

    sqlEditor_ = std::make_shared<UltraCanvasTextArea>("dbaSqlEditor");
    sqlEditor_->ApplyCodeStyle("SQL");
    FrameLine(sqlEditor_);
    sqlEditor_->onBeforeKeyDown = [this](const UCEvent& event) {
        const bool enter = event.virtualKey == UCKeys::Return || event.virtualKey == UCKeys::NumPadEnter;
        if (enter && (event.ctrl || event.meta)) {
            RunSql(event.shift ? RunScope::Statement : RunScope::Script);
            return true;
        }
        if (event.virtualKey == UCKeys::Space && event.ctrl) {
            Complete(true);
            return true;
        }
        // A letter typed, or one taken back, may change the list; a paste or
        // a script loaded does not open one.
        completionTyped_ = !event.ctrl && !event.meta && !event.alt &&
                           (!event.text.empty() || event.virtualKey == UCKeys::Backspace);
        return false;
    };
    sqlEditor_->SetOnTextChanged([this](const std::string&) {
        const bool typed = completionTyped_;
        completionTyped_ = false;
        if (typed) Complete(false);
        else sqlEditor_->HideAutoComplete();
    });
    FillWith(editorPane, sqlEditor_);

    auto results = CreateHorizontalSplitPane("dbaResultsSplit", 0, 0, 0, 0);
    results->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(results);
    auto statementPane = results->AddPane(1.0);
    auto rowsPane      = results->AddPane(2.0);
    results->SetPaneFixedSize(0, kStatementWidth);
    results->SetPaneMinSize(0, 200);
    results->SetPaneMinSize(1, 240);
    MakePlainColumn(statementPane);
    MakePlainColumn(rowsPane);

    statementModel_ = std::make_shared<StatementModel>();
    statementView_ = MakeList("dbaStatements", statementModel_);
    statementView_->onSelectionChanged = [this](const std::vector<int>& rows) {
        if (!rows.empty()) ShowStatementRows(rows.front());
    };
    FillWith(statementPane, statementView_);

    // A console result is in memory already, so it sorts where it is.
    sqlResultModel_ = std::make_shared<ResultSetModel>();
    sqlResultProxy_ = std::make_shared<UltraCanvasListSortFilterProxy>(sqlResultModel_);
    sqlResultView_ = MakeList("dbaSqlRows", sqlResultProxy_);
    FitResultColumns(*sqlResultView_);
    sqlResultView_->SetSelection(std::make_shared<UltraCanvasMultiSelection>());
    sqlResultView_->onContextMenu = [this](int row, const UCEvent& event) { ShowResultMenu(row, event); };
    sqlResultView_->onCellDoubleClicked = [this](int row, int column, const Point2Di&) {
        const UltraDbResultSet& rows = sqlResultModel_->Rows();
        const int source = sqlResultProxy_->MapToSource(row);
        if (source >= 0 && static_cast<size_t>(source) < rows.Size() &&
            rows.Row(static_cast<size_t>(source))[static_cast<size_t>(column)].Type() == UltraDbType::Blob)
            ViewBlob(row, column, true);
    };
    sqlResultView_->onKeyDown = [this](const UCEvent& event) {
        if (event.ctrl && event.virtualKey == UCKeys::C) { CopyRows(RowsSource::Console, ExportFormat::Csv); return true; }
        return false;
    };
    UltraCanvasListView* rawView = sqlResultView_.get();
    UltraCanvasListSortFilterProxy* rawProxy = sqlResultProxy_.get();
    sqlResultView_->onHeaderClicked = [rawView, rawProxy](int column) {
        const bool ascending = !(column == rawView->GetSortColumn() && rawView->GetSortAscending());
        rawProxy->SortByColumn(column, ascending ? ListSortOrder::Ascending : ListSortOrder::Descending);
        rawView->SetSortIndicator(column, ascending);
    };
    FillWith(rowsPane, sqlResultView_);

    FillWith(resultsPane, results);
    FillWith(page, split);
    return page;
}

// ===== BACKGROUND =====

void DbAdminWindow::Background(std::function<std::function<void()>()> work) {
    std::weak_ptr<char> alive = alive_;
    jobs_.Post([work = std::move(work), alive]() {
        std::function<void()> apply = work();
        if (!apply) return;
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || alive.expired()) return;
        app->PostToUIThread([apply = std::move(apply), alive]() {
            if (!alive.expired()) apply();
        });
    });
}

void DbAdminWindow::PostIfAlive(const std::weak_ptr<char>& alive, std::function<void()> apply) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || alive.expired()) return;
    app->PostToUIThread([alive, apply = std::move(apply)]() {
        if (!alive.expired()) apply();
    });
}

UltraDbHandle DbAdminWindow::RunOnSession(const std::string& session, std::function<UltraDbResult()> work,
                                          std::function<void(const UltraDbResult&)> apply, AskAgain again) {
    std::weak_ptr<char> alive = alive_;
    // `this` is used only on the UI thread, once `alive` says the window is there.
    auto answer = [this, alive, session, work, apply, again](UltraDbResult result) {
        PostIfAlive(alive, [this, session, work, apply, again, result = std::move(result)]() {
            if (!again.wanted || result.code != UltraDbResultCode::Busy) {
                apply(result);
                return;
            }
            // Held off by a write of the window's: the job queue runs it
            // first - nothing more is done there - and then, if the read is
            // still wanted, it is asked once more in its session's line,
            // where whatever asks for something else cancels it again.
            Background([this, session, work, apply, again]() -> std::function<void()> {
                return [this, session, work, apply, again]() {
                    if (!again.wanted()) return;
                    const UltraDbHandle h = RunOnSession(session, work, apply);
                    if (again.handle) *again.handle = h;
                };
            });
        });
    };
    UltraDbResult error;
    const UltraDbHandle h = UltraDb_RunAsync(session, std::move(work), answer, &error);
    if (h == UltraDbInvalidHandle) apply(error);   // nothing started: say so now, on this thread
    return h;
}

DbAdminWindow::AskAgain DbAdminWindow::StillLoading(const std::string& nodeId) {
    AskAgain again;
    again.wanted = [this, nodeId]() { return loading_.count(nodeId) > 0; };
    return again;
}

DbAdminWindow::AskAgain DbAdminWindow::StillOpen(uint64_t generation) {
    AskAgain again;
    again.wanted = [this, generation]() { return generation == objectGen_; };
    return again;
}

void DbAdminWindow::CancelBrowseQueries() {
    for (UltraDbHandle* h : {&pageQuery_, &countQuery_}) {
        if (*h != UltraDbInvalidHandle) UltraDb_CancelAsync(*h);
        *h = UltraDbInvalidHandle;
    }
}

void DbAdminWindow::SetStatus(const std::string& text, bool error) {
    if (!statusLabel_) return;
    statusLabel_->SetText(OneLine(text));
    MessageInk(statusLabel_, error);
    statusLabel_->SetTooltip(text);
}

// ===== CONNECTIONS AND THE TREE =====

const DbAdminWindow::NodeRef* DbAdminWindow::RefOf(const std::string& nodeId) const {
    const auto it = nodes_.find(nodeId);
    return it == nodes_.end() ? nullptr : &it->second;
}

const ConnectionSpec* DbAdminWindow::SelectedConnection() const {
    const NodeRef* ref = RefOf(selectedNode_);
    return ref ? store_.Find(ref->connectionId) : nullptr;
}

void DbAdminWindow::RebuildTree() {
    // The connection list is replaced row by row; the scope keeps the view
    // where the user left it instead of measuring the tree while it is empty
    // and falling back to the first row.
    TreeRebuildScope keepTheView(*tree_);
    nodes_.clear();
    loading_.clear();
    selectedNode_.clear();
    tree_->SetRootNode(TreeNodeData("root", "Connections"));
    tree_->SetRootVisible(false);
    for (const auto& spec : store_.All()) AddConnectionNode(spec);
    tree_->RequestRedraw();
}

void DbAdminWindow::AddConnectionNode(const ConnectionSpec& spec) {
    const std::string id = "c/" + spec.id;
    TreeNodeData data(id, spec.name);
    data.tooltip = Describe(spec) + (spec.readOnly ? "\n" + Tr("read only") : std::string()) +
                   (spec.production ? "\n" + Tr("PRODUCTION") : std::string());
    if (spec.production) data.textColor = ErrorColor();
    data.leftIcon = TreeNodeIcon(IconPath(spec.production ? "node-connection-production" : "node-connection"));
    tree_->AddNode("root", data);
    NodeRef ref;
    ref.kind = NodeRef::Kind::Connection;
    ref.connectionId = spec.id;
    nodes_[id] = ref;
    ResetNode(id);
}

void DbAdminWindow::ResetNode(const std::string& nodeId) {
    TreeNode* node = tree_->FindNode(nodeId);
    if (!node) return;
    std::vector<std::string> children;
    for (const auto& child : node->children) children.push_back(child->data.nodeId);
    for (const auto& child : children) {
        // Everything below goes, and so does what the window knew of it.
        for (auto it = nodes_.begin(); it != nodes_.end();) {
            if (it->first == child || it->first.rfind(child + "/", 0) == 0) it = nodes_.erase(it);
            else ++it;
        }
        tree_->RemoveNode(child);
    }
    loading_.erase(nodeId);
    if (node->IsExpanded()) tree_->CollapseNode(node);
    // The placeholder is there for the expand button alone: hidden, while
    // the node's own loading bar says it is being read.
    node->data.loading = false;
    const std::string placeholder = nodeId + "/" + kPlaceholderText;
    TreeNodeData hidden(placeholder, kPlaceholderText);
    hidden.visible = false;
    tree_->AddNode(nodeId, hidden);
    NodeRef ref = nodes_[nodeId];
    ref.kind = NodeRef::Kind::Placeholder;
    nodes_[placeholder] = ref;
}

void DbAdminWindow::LoadChildren(const std::string& nodeId) {
    const NodeRef* ref = RefOf(nodeId);
    if (!ref || loading_.count(nodeId)) return;
    const ConnectionSpec* spec = store_.Find(ref->connectionId);
    if (!spec) return;
    if (TreeNode* node = tree_->FindNode(nodeId)) {
        node->data.loading = true;
        // A failed read's message goes while it tries again.
        if (TreeNode* placeholder = tree_->FindNode(nodeId + "/" + kPlaceholderText)) placeholder->data.visible = false;
        tree_->RequestRedraw();
    }
    loading_.insert(nodeId);
    // On Browse's session, in its line: a commit or an import running on the
    // connection's own does not hold up the tree.
    const std::string connection = BrowseName(*spec);
    if (ref->kind == NodeRef::Kind::Connection) {
        SetStatus(TrF("Connecting to {0}…", spec->name));
        auto schemas = std::make_shared<std::vector<std::string>>();
        RunOnSession(
            connection,
            [connection, schemas]() {
                schemas->clear();
                return UltraDb_ListSchemas(connection, *schemas);
            },
            [this, nodeId, schemas](const UltraDbResult& result) { ApplySchemas(nodeId, result, *schemas); },
            StillLoading(nodeId));
    } else if (ref->kind == NodeRef::Kind::Schema) {
        const std::string schema = ref->schema;
        auto objects = std::make_shared<std::vector<UltraDbObjectSummary>>();
        RunOnSession(
            connection,
            [connection, schema, objects]() {
                objects->clear();
                return UltraDb_ListObjects(connection, schema, *objects);
            },
            [this, nodeId, objects](const UltraDbResult& result) { ApplyObjects(nodeId, result, *objects); },
            StillLoading(nodeId));
    } else {
        loading_.erase(nodeId);
        if (TreeNode* node = tree_->FindNode(nodeId)) node->data.loading = false;
    }
}

void DbAdminWindow::ShowLoadError(const std::string& nodeId, const UltraDbResult& result) {
    // The placeholder stays, saying what went wrong; collapsing and expanding
    // the node tries again.
    if (TreeNode* placeholder = tree_->FindNode(nodeId + "/" + kPlaceholderText)) {
        placeholder->data.text = TrF("Could not read: {0}", CellText(UltraDbValue(result.message), 80));
        placeholder->data.tooltip = result.message;
        placeholder->data.textColor = ErrorColor();
        placeholder->data.visible = true;
    }
    SetStatus(result.message, true);
    tree_->RequestRedraw();
    if (result.code == UltraDbResultCode::HostKeyUnknown && !result.hostKeyFingerprint.empty())
        TrustHostKey(nodeId, result.hostKeyFingerprint);
}

void DbAdminWindow::TrustHostKey(const std::string& nodeId, const std::string& fingerprint) {
    const NodeRef* ref = RefOf(nodeId);
    const ConnectionSpec* spec = ref ? store_.Find(ref->connectionId) : nullptr;
    if (!spec || !spec->UsesTunnel()) return;
    const std::string id = spec->id;
    // As ssh asks on a first connection: the user compares the key with the
    // one the bastion's administrator gave them, and only then trusts it.
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("{0} reaches its database through {1}, whose host key is not known yet:\n\n{2}"
            "\n\nTrust it only if it is the key the bastion's administrator gave you (ssh-keygen -l on the "
            "bastion shows it). Once trusted, a bastion that presents another key is refused.",
            spec->name, spec->sshHost, fingerprint),
        Tr("Trust the SSH host key"),
        [this, id, fingerprint, nodeId](bool confirmed) {
            if (!confirmed) return;
            const ConnectionSpec* current = store_.Find(id);
            if (!current) return;
            ConnectionSpec trusted = *current;
            trusted.sshHostKey = fingerprint;
            std::string error;
            if (store_.Put(trusted, ConnectionStore::SecretChanges(), error).empty()) {
                SetStatus(TrF("The host key could not be kept: {0}", error), true);
                return;
            }
            store_.Register(trusted);
            SetStatus(TrF("Trusted {0}'s host key; connecting again…", trusted.sshHost));
            if (tree_->FindNode(nodeId)) LoadChildren(nodeId);
        });
}

void DbAdminWindow::ApplySchemas(const std::string& nodeId, const UltraDbResult& result,
                                 const std::vector<std::string>& schemas) {
    loading_.erase(nodeId);
    const NodeRef* ref = RefOf(nodeId);
    TreeNode* node = ref ? tree_->FindNode(nodeId) : nullptr;
    if (!node) return;   // removed meanwhile
    node->data.loading = false;
    if (!result) { ShowLoadError(nodeId, result); return; }
    const NodeRef parent = *ref;
    const std::string placeholder = nodeId + "/" + kPlaceholderText;
    tree_->RemoveNode(placeholder);
    nodes_.erase(placeholder);
    std::string only;
    for (const auto& schema : schemas) {
        const std::string id = nodeId + "/" + std::to_string(++nextNodeId_);
        TreeNodeData data(id, schema);
        data.leftIcon = TreeNodeIcon(IconPath("node-schema"));
        tree_->AddNode(nodeId, data);
        NodeRef child = parent;
        child.kind = NodeRef::Kind::Schema;
        child.schema = schema;
        nodes_[id] = child;
        ResetNode(id);
        only = id;
    }
    if (schemas.empty()) {
        const std::string id = nodeId + "/" + std::to_string(++nextNodeId_);
        TreeNodeData none(id, Tr("No schemas"));
        none.dimmed = true;
        tree_->AddNode(nodeId, none);
    }
    const ConnectionSpec* spec = store_.Find(parent.connectionId);
    const std::string where = spec ? spec->name : Tr("Connection");
    const auto count = static_cast<long long>(schemas.size());
    SetStatus(spec && spec->IsMongo() ? TrF(TrN("{0}: {n} database.", "{0}: {n} databases.", count), where)
                                      : TrF(TrN("{0}: {n} schema.", "{0}: {n} schemas.", count), where));
    // A SQLite file is one schema, "main": open it straight away.
    if (schemas.size() == 1) {
        if (TreeNode* node = tree_->FindNode(only)) tree_->ExpandNode(node);
        LoadChildren(only);
    }
    tree_->RequestRedraw();
}

void DbAdminWindow::ApplyObjects(const std::string& nodeId, const UltraDbResult& result,
                                 const std::vector<UltraDbObjectSummary>& objects) {
    loading_.erase(nodeId);
    const NodeRef* ref = RefOf(nodeId);
    TreeNode* node = ref ? tree_->FindNode(nodeId) : nullptr;
    if (!node) return;
    node->data.loading = false;
    if (!result) { ShowLoadError(nodeId, result); return; }
    const NodeRef parent = *ref;
    const std::string placeholder = nodeId + "/" + kPlaceholderText;
    tree_->RemoveNode(placeholder);
    nodes_.erase(placeholder);
    for (const auto& object : objects) {
        const std::string id = nodeId + "/" + std::to_string(++nextNodeId_);
        // The icon tells a view or a sequence from a table; the tooltip names it.
        TreeNodeData data(id, object.name);
        data.leftIcon = TreeNodeIcon(ObjectIcon(object.kind));
        data.tooltip = object.schema + "." + object.name + " - " + KindWord(object.kind);
        tree_->AddNode(nodeId, data);
        NodeRef child = parent;
        child.kind = NodeRef::Kind::Object;
        child.name = object.name;
        child.objectKind = object.kind;
        nodes_[id] = child;
    }
    if (objects.empty()) {
        const std::string id = nodeId + "/" + std::to_string(++nextNodeId_);
        TreeNodeData none(id, Tr("Empty"));
        none.dimmed = true;
        tree_->AddNode(nodeId, none);
    }
    tree_->RequestRedraw();
}

void DbAdminWindow::OnNodeSelected(TreeNode* node) {
    if (!node) return;
    const NodeRef* ref = RefOf(node->data.nodeId);
    if (!ref || ref->kind == NodeRef::Kind::Placeholder) return;
    selectedNode_ = node->data.nodeId;
    UpdateSqlBar();
    UpdateSearchBar();
    OnPageShown(tabs_->GetActiveTab());
    if (ref->kind != NodeRef::Kind::Object) return;
    // A MongoDB collection holds documents, not rows: the Documents tab.
    const ConnectionSpec* spec = store_.Find(ref->connectionId);
    if (spec && spec->IsMongo()) { OpenDocuments(*ref); return; }
    OpenFromTree(*ref);
}

void DbAdminWindow::AddConnection() {
    ShowConnectionDialog(window_.get(), nullptr,
                         [this](const ConnectionSpec& spec, const ConnectionStore::SecretChanges& secrets) {
                             return SaveConnection(spec, secrets);
                         });
}

void DbAdminWindow::ConnectRelay() {
    std::string url = relayUrl_;
#if defined(ULTRADBADMIN_WEB)
    if (url.empty()) url = DefaultRelayUrl();
#endif
    if (url.empty())
        for (const ConnectionSpec& spec : store_.All())
            if (spec.IsRelay()) url = spec.host;
#if defined(ULTRADBADMIN_WEB)
    const bool cancellable = !store_.All().empty();
#else
    const bool cancellable = true;
#endif
    ShowRelayDialog(
        window_.get(), url, cancellable,
        [this](const std::string& url, const std::string& token, std::function<void(const std::string&)> done) {
            ConnectWithToken(url, token, std::move(done));
        },
        [this](const std::string& url, std::function<void(const std::string&)> done) {
            SignInToRelay(url, std::move(done));
        });
}

void DbAdminWindow::ConnectWithToken(const std::string& url, const std::string& token,
                                     std::function<void(const std::string&)> done) {
    Background([this, url, token, done]() -> std::function<void()> {
        std::vector<UltraDbRelayConnection> offered;
        const UltraDbResult result = UltraDb_RelayConnections(url, token, offered);
        return [this, result, offered, url, token, done]() {
            if (!result) {
                done(result.code == UltraDbResultCode::CredentialsUnavailable
                         ? Tr("The relay does not know this token, or the sign-in has run out.")
                         : TrF("Not connected: {0}", OneLine(result.message)));
                return;
            }
            if (offered.empty()) {
                done(Tr("The relay offers you no connection."));
                return;
            }
            relayUrl_ = url;
            AddRelayConnections(url, token, offered);
            done(std::string());
        };
    });
}

void DbAdminWindow::SignInToRelay(const std::string& url, std::function<void(const std::string&)> done) {
    Background([this, url, done]() -> std::function<void()> {
        std::string label;
        const UltraDbResult asked = UltraDb_RelaySignInOffer(url, label);
        return [this, url, done, asked, label]() {
            if (!asked) {
                done(TrF("Not connected: {0}", OneLine(asked.message)));
                return;
            }
            if (label.empty()) {
                done(Tr("This relay takes tokens only: ask its administrator for one."));
                return;
            }
#if defined(ULTRADBADMIN_WEB)
            // The page leaves for the relay's sign-in and comes back with a ticket (Show).
            SetStatus(TrF("Signing in with {0}…", label));
            StartRelaySignIn(url);
#else
            SetStatus(TrF("Signing in with {0} in your web browser…", label));
            // Not on the window's worker: the wait for the browser can take
            // minutes, and the tree's and Browse's queries go on meanwhile.
            std::weak_ptr<char> alive = alive_;
            std::thread([this, url, done, alive]() {
                // A loopback address of the app's own for the ticket, on a free port.
                UltraNetSocketOptions options;
                options.bindAddress = "127.0.0.1";
                options.reuseAddress = true;
                const UltraNetHandle probe = UltraNet_TcpListen(0, options);
                UltraNetEndpoint local;
                const bool bound = probe != UltraNetInvalidHandle && UltraNet_SocketLocalEndpoint(probe, local);
                if (probe != UltraNetInvalidHandle) UltraNet_SocketClose(probe);
                std::string failed, ticket;
                if (!bound) {
                    failed = Tr("No free port on this computer for the sign-in's return.");
                } else {
                    const std::string back = "http://127.0.0.1:" + std::to_string(local.port) + "/relay-signin";
                    const std::string state = UltraNet_OAuth2GenerateState();
                    std::string page = url;
                    page.replace(0, page.find(':'), page.rfind("wss", 0) == 0 ? "https" : "http");
                    page += "/signin?return=" + UltraNet_UrlEncode(back) + "&state=" + state;
                    if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                        app->PostToUIThread([page, alive]() {
                            if (!alive.expired()) UltraCanvas::OpenURL(page);
                        });
                    UltraNetOAuth2CallbackResult result;
                    const UltraNetResult waited = UltraNet_OAuth2WaitForCallback(
                        back, result, 300000,
                        "<!doctype html><meta charset=\"utf-8\"><body style=\"font-family:sans-serif;margin:3em\">"
                        "<h1>" + Tr("Signed in") + "</h1><p>" + Tr("UltraDBAdmin has your sign-in. You can close this tab.") +
                        "</p></body>",
                        [alive]() { return alive.expired(); });
                    if (!waited) failed = TrF("Not signed in: {0}", OneLine(waited.message));
                    else if (!result.error.empty()) failed = TrF("Not signed in: {0}", result.error);
                    else if (result.state != state || result.code.empty()) failed = Tr("The sign-in came back for someone else.");
                    else ticket = result.code;
                }
                auto* app = UltraCanvasApplicationBase::GetCurrent();
                if (!app || alive.expired()) return;
                app->PostToUIThread([this, url, done, alive, failed, ticket]() {
                    if (alive.expired()) return;
                    if (!failed.empty()) done(failed);
                    else ConnectWithToken(url, ticket, done);
                });
            }).detach();
#endif
        };
    });
}

void DbAdminWindow::AddRelayConnections(const std::string& url, const std::string& token,
                                        const std::vector<UltraDbRelayConnection>& offered) {
    size_t added = 0;
    for (const UltraDbRelayConnection& connection : offered) {
        // The same relay's same connection is brought up to date, not doubled.
        ConnectionSpec spec;
        for (const ConnectionSpec& existing : store_.All())
            if (existing.IsRelay() && existing.host == url && existing.database == connection.name) spec = existing;
        if (spec.id.empty()) spec.name = connection.name;
        spec.driver = "relay";
        spec.host = url;
        spec.database = connection.name;
        spec.relayEngine = connection.engine;
        spec.readOnly = connection.readOnly;   // the relay enforces it; the app says so
        std::string error;
        const std::string id = store_.Put(spec, token, false, error);
        const ConnectionSpec* stored = id.empty() ? nullptr : store_.Find(id);
        if (!stored) {
            SetStatus(TrF("Not added: {0}", error), true);
            continue;
        }
        store_.Register(*stored);
        ++added;
    }
    RebuildTree();
    SetStatus(TrF(TrN("{n} connection from the relay at {0}. Expand one to see its tables.",
                      "{n} connections from the relay at {0}. Expand one to see its tables.",
                      static_cast<long long>(added)),
                  url));
}

void DbAdminWindow::EditConnection() {
    const ConnectionSpec* spec = SelectedConnection();
    if (!spec) { SetStatus(Tr("Select a connection in the tree to edit it.")); return; }
    // A relay's connections are the relay's: signing in again brings them up to date.
    if (spec->IsRelay()) { ConnectRelay(); return; }
    ShowConnectionDialog(window_.get(), spec,
                         [this](const ConnectionSpec& edited, const ConnectionStore::SecretChanges& secrets) {
                             return SaveConnection(edited, secrets);
                         });
}

std::string DbAdminWindow::SaveConnection(const ConnectionSpec& spec, const ConnectionStore::SecretChanges& secrets) {
    const bool edited = !spec.id.empty();
    // A change to how the database is reached closes its tables' tabs - they
    // were read through the old session - but never drops changes staged in
    // them unasked. A new name, colour or auto-commit leaves them open.
    const ConnectionSpec* before = edited ? store_.Find(spec.id) : nullptr;
    const bool sessionChanges =
        before && (before->driver != spec.driver || before->database != spec.database || before->host != spec.host ||
                   before->port != spec.port || before->user != spec.user || before->tls != spec.tls ||
                   before->readOnly != spec.readOnly || !secrets.password.empty() || secrets.clearPassword ||
                   before->sshHost != spec.sshHost || before->sshPort != spec.sshPort ||
                   before->sshUser != spec.sshUser || before->sshAuth != spec.sshAuth ||
                   before->sshHostKey != spec.sshHostKey || !secrets.sshSecret.empty() ||
                   !secrets.sshPassphrase.empty());
    if (sessionChanges) {
        StashActiveTab();
        size_t staged = 0;
        for (const auto& tab : openTabs_)
            if (tab.ref.connectionId == spec.id) staged += StagedChanges(tab);
        if (staged > 0)
            return TrN("Commit or revert the {n} change staged to its tables first: they were read through the "
                       "connection as it is now.",
                       "Commit or revert the {n} changes staged to its tables first: they were read through the "
                       "connection as it is now.",
                       static_cast<long long>(staged));
    }
    std::string error;
    const std::string id = store_.Put(spec, secrets, error);
    if (id.empty()) return TrF("Not saved: {0}", error);
    const ConnectionSpec saved = *store_.Find(id);
    if (sessionChanges) CloseTabsOf(id);
    // New settings take effect with the next query; a script or page still
    // running finishes on the old ones.
    const UltraDbResult registered = store_.Register(saved);
    if (!registered) return TrF("Saved, but it cannot be opened: {0}", registered.message);
    RebuildTree();
    if (TreeNode* node = tree_->FindNode("c/" + id)) {
        tree_->SelectNode(node);
        selectedNode_ = "c/" + id;
    }
    UpdateSqlBar();
    UpdateEditBar();               // auto-commit, read only: the bar says what holds now
    SetStatus(edited             ? TrF("{0} saved.", saved.name)
              : saved.IsMongo() ? TrF("{0} added. Expand it to see its databases and collections.", saved.name)
                                : TrF("{0} added. Expand it to see its tables.", saved.name));
    return std::string();
}

void DbAdminWindow::RemoveConnection() {
    const ConnectionSpec* spec = SelectedConnection();
    if (!spec) { SetStatus(Tr("Select a connection in the tree to remove it.")); return; }
    const std::string id = spec->id;
    const std::string name = spec->name;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Remove \"{0}\" from the list?\n\nThe database itself is not touched. A password "
            "stored for it is deleted from the vault.",
            name),
        Tr("Remove connection"),
        [this, id, name](bool confirmed) {
            if (!confirmed) return;
            auto runner = runners_.find(id);
            if (runner != runners_.end()) {
                if (runner->second->IsRunning()) {
                    SetStatus(TrF("A script is still running on {0}: stop it first.", name), true);
                    return;
                }
                runners_.erase(runner);
            }
            CloseTabsOf(id);
            std::string error;
            if (!store_.Remove(id, error)) { SetStatus(TrF("Not removed: {0}", error), true); return; }
            RebuildTree();
            UpdateSqlBar();
            SetStatus(TrF("{0} removed.", name));
        },
        window_.get());
}

void DbAdminWindow::RefreshSelected() {
    completionCatalogs_.clear();          // tables may have come or gone
    const NodeRef* ref = RefOf(selectedNode_);
    if (!ref) { SetStatus(Tr("Select a connection or schema to read it again.")); return; }
    // An object row refreshes its schema; the schema row is its parent.
    std::string nodeId = selectedNode_;
    if (ref->kind == NodeRef::Kind::Object) nodeId = nodeId.substr(0, nodeId.rfind('/'));
    // A connection is opened afresh, so a server that came back is reached.
    const ConnectionSpec* spec = store_.Find(ref->connectionId);
    if (ref->kind == NodeRef::Kind::Connection && spec) store_.Register(*spec);
    ResetNode(nodeId);
    if (TreeNode* node = tree_->FindNode(nodeId)) {
        tree_->ExpandNode(node);
        tree_->SelectNode(node);
        selectedNode_ = nodeId;
    }
    LoadChildren(nodeId);
    tree_->RequestRedraw();
}

// ===== BROWSE AND STRUCTURE =====

void DbAdminWindow::ClearObject(const std::string& message) {
    FinishCellEdit(false);
    CancelBrowseQueries();
    ++objectGen_;
    ++viewGen_;
    objectConnectionId_.clear();
    objectLabel_.clear();
    pager_.reset();
    pageIndex_ = 0;
    pageRows_ = 0;
    rowCount_ = -1;
    pageLoading_ = false;
    browseModel_->Clear();
    browseView_->ClearSortIndicator();
    if (IListSelection* selection = browseView_->GetSelection()) selection->Clear();
    structure_ = StructureEdit();
    source_ = SqliteTableSource();
    columnModel_->Replace(UltraDbTableSchema());
    constraintModel_->Replace(UltraDbTableSchema());
    definitionArea_->SetText("", false);
    definitionText_.clear();
    structureInfoText_.clear();
    structureInfo_->SetText(message);
    browseNote_->SetText(message);
    MessageInk(browseNote_);
    edits_ = EditBuffer();
    FillFilterColumns();
    UpdateBrowseBar();
    UpdateEditBar();
    UpdateStructureBar();
}

void DbAdminWindow::OpenObject(const NodeRef& ref) {
    const ConnectionSpec* spec = store_.Find(ref.connectionId);
    if (!spec) return;
    ClearObject(TrF("Reading {0}…", ref.schema + "." + ref.name));
    objectConnectionId_ = spec->id;
    objectRef_ = ref;
    objectLabel_ = ref.schema + "." + ref.name;
    const uint64_t generation = objectGen_;
    // Read in Browse's line, as its pages are: what is committed, never held
    // up by a write of the window's on the connection's own session.
    const std::string connection = BrowseName(*spec);
    const std::string schema = ref.schema;
    const std::string name = ref.name;
    if (ref.objectKind == UltraDbObjectKind::Sequence) {
        // A sequence is not a table: its one row is its state.
        auto rows = std::make_shared<UltraDbResultSet>();
        RunOnSession(
            connection,
            [connection, schema, name, rows, engine = EngineOf(*spec)]() {
                rows->Clear();
                if (engine == SqlEngine::DuckDb) return ReadDuckdbSequence(connection, schema, name, *rows);
                std::string target;
                UltraDbResult result = UltraDb_QuoteQualifiedName(connection, schema, name, target);
                if (result) result = UltraDb_Query(connection, "SELECT * FROM " + target, {}, *rows);
                return result;
            },
            [this, generation, rows](const UltraDbResult& result) { ApplySequence(generation, result, *rows); },
            StillOpen(generation));
        return;
    }
    // A SQLite or DuckDB table's own definition comes with it: its changes
    // work from it, and Apply checks it has not changed since.
    const SqlEngine engine = EngineOf(*spec);
    const bool sourced = NeedsTableSource(engine) && ref.objectKind == UltraDbObjectKind::Table;
    auto table = std::make_shared<UltraDbTableSchema>();
    auto source = std::make_shared<SqliteTableSource>();
    RunOnSession(
        connection,
        [connection, schema, name, engine, sourced, table, source]() {
            *table = UltraDbTableSchema();
            *source = SqliteTableSource();
            const UltraDbResult result = UltraDb_DescribeTable(connection, schema, name, *table);
            if (result && sourced) ReadTableSource(connection, engine, schema, name, *source);
            return result;
        },
        [this, generation, table, source](const UltraDbResult& result) { ApplyTable(generation, result, *table, *source); },
        StillOpen(generation));
}

void DbAdminWindow::ApplyTable(uint64_t generation, const UltraDbResult& result, const UltraDbTableSchema& table,
                               const SqliteTableSource& source) {
    if (generation != objectGen_) return;
    if (!result) {
        const std::string label = objectLabel_;
        ClearObject(label + ": " + OneLine(result.message));
        MessageInk(browseNote_, true);
        SetStatus(result.message, true);
        return;
    }
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    structure_ = StructureEdit(table, spec ? EngineOf(*spec) : SqlEngine::Sqlite, source);
    source_ = source;
    columnModel_->Replace(table);
    constraintModel_->Replace(table);

    std::string definition = table.viewDefinition;
    for (const auto& trigger : table.triggers) {
        if (!definition.empty()) definition += "\n\n";
        definition += trigger.definition;
    }
    definitionArea_->SetText(definition, false);
    definitionText_ = definition;

    // The optional parts are items of the comma-separated list, each whole.
    std::string info = TrF(TrN("{0} - {1}, {n} column", "{0} - {1}, {n} columns",
                               static_cast<long long>(table.columns.size())),
                           objectLabel_, KindWord(table.kind));
    if (table.approxRows >= 0)
        info += ", " + TrF(TrN("about {0} row", "about {0} rows", table.approxRows), Grouped(table.approxRows));
    if (table.sizeBytes >= 0) info += ", " + HumanSize(table.sizeBytes);
    if (!table.comment.empty()) info += " - " + table.comment;
    structureInfo_->SetText(info);
    structureInfoText_ = info;

    // On Browse's own session: its pages never run inside the window's
    // transactions, and one no longer wanted is cancelled alone.
    pager_ = std::make_shared<TablePager>(BrowseName(*store_.Find(objectConnectionId_)), table, kPageSize,
                                          spec ? EngineOf(*spec) : SqlEngine::Sqlite);
    edits_ = EditBuffer(table);
    if (activeTab_ >= 0) openTabs_[static_cast<size_t>(activeTab_)].loaded = true;
    // A search hit opens its table filtered on the column it was found in.
    if (filterWhenOpen_ && IsObject(objectRef_, whenOpenRef_)) {
        filterWhenOpen_ = false;
        auto filtered = std::make_shared<TablePager>(*pager_);
        std::string error;
        if (filtered->SetFilter(openFilter_, error)) pager_ = filtered;
    }
    FillFilterColumns();
    UpdateEditBar();
    UpdateStructureBar();
    LoadPage(0);
    CountRows();
    if (exportWhenOpen_ && IsObject(objectRef_, whenOpenRef_)) {
        exportWhenOpen_ = false;
        ExportRows(ExportSource::Table);
    }
}

void DbAdminWindow::ApplySequence(uint64_t generation, const UltraDbResult& result, const UltraDbResultSet& rows) {
    if (generation != objectGen_) return;
    if (!result) {
        const std::string label = objectLabel_;
        ClearObject(label + ": " + OneLine(result.message));
        MessageInk(browseNote_, true);
        SetStatus(result.message, true);
        return;
    }
    browseModel_->Replace(rows);
    browseNote_->SetText(Tr("A sequence: its current state."));
    structureInfo_->SetText(objectLabel_ + " - " + KindWord(UltraDbObjectKind::Sequence));
    UpdateBrowseBar();
}

void DbAdminWindow::LoadPage(size_t page) {
    if (!pager_) return;
    FinishCellEdit(true);          // the edit is the row's, by its key: it survives the page
    pageIndex_ = page;
    pageLoading_ = true;
    UpdateBrowseBar();
    const uint64_t generation = viewGen_;
    const uint64_t seq = ++pageSeq_;
    std::shared_ptr<const TablePager> pager = pager_;
    // The page asked for before is not wanted any more: still waiting, it
    // never runs; running, it is stopped.
    if (pageQuery_ != UltraDbInvalidHandle) UltraDb_CancelAsync(pageQuery_);
    auto rows = std::make_shared<UltraDbResultSet>();
    pageQuery_ = RunOnSession(
        pager->Connection(), [pager, page, rows]() { return pager->LoadPage(page, *rows); },
        [this, generation, page, seq, rows](const UltraDbResult& result) {
            if (seq != pageSeq_) return;   // a later page was asked for: this one was cancelled or is stale
            pageQuery_ = UltraDbInvalidHandle;
            ApplyPage(generation, page, result, std::move(*rows));
        },
        AskAgain{[this, generation, seq]() { return seq == pageSeq_ && generation == viewGen_ && pager_; },
                 &pageQuery_});
}

void DbAdminWindow::ApplyPage(uint64_t generation, size_t page, const UltraDbResult& result, UltraDbResultSet rows) {
    if (generation != viewGen_ || page != pageIndex_ || !pager_) return;
    pageLoading_ = false;
    if (!result) {
        browseModel_->Clear();
        pageRows_ = 0;
        browseNote_->SetText(OneLine(result.message));
        MessageInk(browseNote_, true);
        SetStatus(result.message, true);
        UpdateBrowseBar();
        return;
    }
    // The header tooltips name each column's declared type.
    std::vector<std::string> types;
    for (const auto& column : rows.Columns()) {
        std::string type;
        for (const auto& c : pager_->Table().columns) {
            if (c.name == column) { type = c.declaredType; break; }
        }
        types.push_back(type);
    }
    pageRows_ = rows.Size();
    browseModel_->Replace(std::move(rows), std::move(types));
    browseView_->ScrollToRow(0);
    if (pager_->HasStableOrder()) {
        browseNote_->SetText("");
    } else {
        browseNote_->SetText(Tr("No primary key: while the table changes, a row can move between pages."));
    }
    MessageInk(browseNote_);
    UpdateBrowseBar();
}

void DbAdminWindow::CountRows() {
    if (!pager_) return;
    rowCount_ = -1;
    UpdateBrowseBar();
    const uint64_t generation = ++countGen_;
    std::shared_ptr<const TablePager> pager = pager_;
    if (countQuery_ != UltraDbInvalidHandle) UltraDb_CancelAsync(countQuery_);   // an older filter's
    const uint64_t view = viewGen_;
    auto rows = std::make_shared<int64_t>(0);
    countQuery_ = RunOnSession(
        pager->Connection(), [pager, rows]() { return pager->CountRows(*rows); },
        [this, generation, rows](const UltraDbResult& result) {
            if (generation != countGen_) return;   // a later count was asked for
            countQuery_ = UltraDbInvalidHandle;
            ApplyCount(generation, result, *rows);
        },
        AskAgain{[this, generation, view]() { return generation == countGen_ && view == viewGen_ && pager_; },
                 &countQuery_});
}

void DbAdminWindow::ApplyCount(uint64_t generation, const UltraDbResult& result, int64_t rows) {
    if (generation != countGen_ || !pager_) return;
    rowCount_ = result ? rows : -1;
    if (!result) SetStatus(TrF("Rows not counted: {0}", result.message), true);
    UpdateBrowseBar();
}

void DbAdminWindow::SortBrowse(int column) {
    if (!pager_ || column < 0) return;
    const auto& columns = browseModel_->Rows().Columns();
    if (static_cast<size_t>(column) >= columns.size()) return;
    const std::string& name = columns[static_cast<size_t>(column)];
    const bool ascending = !(pager_->SortColumn() == name && pager_->SortAscending());
    auto sorted = std::make_shared<TablePager>(*pager_);
    sorted->SetSort(name, ascending);
    pager_ = sorted;
    ++viewGen_;
    browseView_->SetSortIndicator(column, ascending);
    LoadPage(0);
}

void DbAdminWindow::UpdateBrowseBar() {
    if (!browseInfo_) return;
    const bool open = pager_ != nullptr;
    std::string info;
    if (!open) {
        info = "";
    } else if (pageLoading_) {
        info = TrF("Page {0}, reading…", pageIndex_ + 1);
    } else if (pageRows_ == 0) {
        info = pageIndex_ == 0 ? Tr("No rows") : TrF("No rows on page {0}", pageIndex_ + 1);
    } else {
        const int64_t first = static_cast<int64_t>(pageIndex_ * kPageSize) + 1;
        const int64_t last = first + static_cast<int64_t>(pageRows_) - 1;
        const std::string total = rowCount_ >= 0 ? Grouped(rowCount_) : std::string("…");
        info = pager_->Filters().empty() ? TrF("Rows {0}–{1} of {2}", Grouped(first), Grouped(last), total)
                                         : TrF("Rows {0}–{1} of {2} matching", Grouped(first), Grouped(last), total);
    }
    browseInfo_->SetText(info);
    // Usable while a page is read: the next one asked for takes its place.
    prevButton_->SetDisabled(!open || pageIndex_ == 0);
    const bool more = rowCount_ >= 0 ? static_cast<int64_t>((pageIndex_ + 1) * kPageSize) < rowCount_
                                     : pageRows_ == kPageSize;
    nextButton_->SetDisabled(!open || !more);
    reloadButton_->SetDisabled(!open);
    importButton_->SetDisabled(!ImportBlockReason().empty());
    UpdateExportButtons();
    importButton_->SetTooltip(ImportBlockReason().empty()
                                  ? Tr("Put the rows of a CSV file or a workbook into this table, all or none")
                                  : ImportBlockReason());
    UpdateFilterBar();
}

// ===== FILTERS =====

void DbAdminWindow::FillFilterColumns() {
    if (!filterColumn_) return;
    filterColumn_->ClearItems();
    if (pager_) {
        for (const auto& column : pager_->Table().columns) filterColumn_->AddItem(column.name);
        if (!pager_->Table().columns.empty()) filterColumn_->SetSelectedIndex(0, false);
    }
    filterValue_->SetText("");
    // A table shown with a filter (its tab again, a search hit) shows that filter's column.
    if (pager_ && !pager_->Filters().empty()) {
        const auto& columns = pager_->Table().columns;
        for (size_t i = 0; i < columns.size(); ++i) {
            if (columns[i].name != pager_->Filters().front().column) continue;
            filterColumn_->SetSelectedIndex(static_cast<int>(i), false);
            ShowFilterOf(static_cast<int>(i));
            return;
        }
    }
    UpdateFilterBar();
}

void DbAdminWindow::ShowFilterOf(int column) {
    if (!pager_ || column < 0 || static_cast<size_t>(column) >= pager_->Table().columns.size()) return;
    // The column's filter to change, or an empty value to type one for it.
    const std::string& name = pager_->Table().columns[static_cast<size_t>(column)].name;
    filterValue_->SetText("");
    for (const auto& filter : pager_->Filters()) {
        if (filter.column != name) continue;
        const auto& ops = FilterOps();
        const auto at = std::find(ops.begin(), ops.end(), filter.op);
        filterOp_->SetSelectedIndex(static_cast<int>(at - ops.begin()), false);
        filterValue_->SetText(filter.value);
        break;
    }
    UpdateFilterBar();
}

void DbAdminWindow::ApplyFilter() {
    if (!pager_) return;
    const int column = filterColumn_->GetSelectedIndex();
    const int op = filterOp_->GetSelectedIndex();
    if (column < 0 || static_cast<size_t>(column) >= pager_->Table().columns.size() || op < 0 ||
        static_cast<size_t>(op) >= FilterOps().size())
        return;
    ColumnFilter filter;
    filter.column = pager_->Table().columns[static_cast<size_t>(column)].name;
    filter.op = FilterOps()[static_cast<size_t>(op)];
    if (FilterTakesValue(filter.op)) filter.value = filterValue_->GetText();
    auto filtered = std::make_shared<TablePager>(*pager_);
    std::string error;
    if (!filtered->SetFilter(filter, error)) { SetStatus(error, true); return; }
    ReplacePager(filtered);
    SetStatus(TrF("Filtered: {0}.", FilterText(filter)));
}

void DbAdminWindow::RemoveFilter() {
    if (!pager_) return;
    const int column = filterColumn_->GetSelectedIndex();
    if (column < 0 || static_cast<size_t>(column) >= pager_->Table().columns.size()) return;
    auto filtered = std::make_shared<TablePager>(*pager_);
    filtered->RemoveFilter(pager_->Table().columns[static_cast<size_t>(column)].name);
    filterValue_->SetText("");
    ReplacePager(filtered);
}

void DbAdminWindow::ClearFilters() {
    if (!pager_ || pager_->Filters().empty()) return;
    auto all = std::make_shared<TablePager>(*pager_);
    all->ClearFilters();
    filterValue_->SetText("");
    ReplacePager(all);
    SetStatus(Tr("Every row again: no filter."));
}

void DbAdminWindow::ReplacePager(std::shared_ptr<TablePager> pager) {
    pager_ = std::move(pager);
    ++viewGen_;
    LoadPage(0);
    CountRows();
    UpdateFilterBar();
}

void DbAdminWindow::UpdateFilterBar() {
    if (!filterSummary_) return;
    const bool table = pager_ != nullptr;
    const int column = filterColumn_->GetSelectedIndex();
    const int op = filterOp_->GetSelectedIndex();
    const bool takesValue = op < 0 || static_cast<size_t>(op) >= FilterOps().size() ||
                            FilterTakesValue(FilterOps()[static_cast<size_t>(op)]);
    bool columnFiltered = false;
    std::string summary;
    if (table) {
        const std::string name = column >= 0 && static_cast<size_t>(column) < pager_->Table().columns.size()
                                     ? pager_->Table().columns[static_cast<size_t>(column)].name
                                     : std::string();
        for (const auto& filter : pager_->Filters()) {
            if (filter.column == name) columnFiltered = true;
            summary = summary.empty() ? FilterText(filter) : TrF("{0}  and  {1}", summary, FilterText(filter));
        }
    }
    filterColumn_->SetDisabled(!table);
    filterOp_->SetDisabled(!table);
    filterValue_->SetDisabled(!table || !takesValue);
    filterApplyButton_->SetDisabled(!table);
    filterRemoveButton_->SetDisabled(!columnFiltered);
    filterClearButton_->SetDisabled(!table || pager_->Filters().empty());
    filterSummary_->SetText(summary.empty() ? (table ? Tr("All rows") : std::string()) : summary);
    filterSummary_->SetTooltip(summary);
    if (summary.empty()) MessageInk(filterSummary_);
    else AccentInk(filterSummary_);
}

// ===== IN THE CELL =====

const UltraDbColumnSchema* DbAdminWindow::BrowseColumn(int column) const {
    const auto& columns = browseModel_->Rows().Columns();
    if (!pager_ || column < 0 || static_cast<size_t>(column) >= columns.size()) return nullptr;
    for (const auto& c : pager_->Table().columns)
        if (c.name == columns[static_cast<size_t>(column)]) return &c;
    return nullptr;
}

// A blob column by its declared type (BLOB, bytea) - an empty cell of one
// still takes a file - or a cell that holds bytes.
bool DbAdminWindow::IsBlobColumn(int column) const {
    if (const UltraDbColumnSchema* schema = BrowseColumn(column)) {
        std::string type = schema->declaredType;
        for (auto& c : type)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (type.find("blob") != std::string::npos || type == "bytea") return true;
    }
    const UltraDbResultSet& rows = browseModel_->Rows();
    for (size_t r = 0; r < rows.Size(); ++r)
        if (static_cast<size_t>(column) < rows.Row(r).Size() &&
            rows.Row(r)[static_cast<size_t>(column)].Type() == UltraDbType::Blob)
            return true;
    return false;
}

void DbAdminWindow::BeginCellEdit(int row, int column) {
    FinishCellEdit(true);
    // A staged new row is changed in its form: it has no key to address a cell by.
    if (browseModel_->StagedIndex(row) >= 0) { EditRow(row); return; }
    const UltraDbResultSet& rows = browseModel_->Rows();
    if (row < 0 || static_cast<size_t>(row) >= rows.Size()) return;
    const UltraDbColumnSchema* schema = BrowseColumn(column);
    if (!schema) return;
    if (IsBlobColumn(column)) { ViewBlob(row, column, false); return; }   // bytes are not typed
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    if (schema->generated) { SetStatus(TrF("{0} is computed by the database and cannot be set.", schema->name)); return; }
    const UltraDbRow& original = rows.Row(static_cast<size_t>(row));
    if (edits_.PendingDelete(original)) { SetStatus(Tr("This row is to be deleted; Revert to keep it.")); return; }

    // What the cell holds now: a staged value first, else the value as read.
    std::string text;
    if (const CellValue* staged = edits_.PendingCell(original, schema->name)) {
        if (staged->kind == CellValue::Kind::Text) text = staged->text;
    } else if (!original[schema->name].IsNull()) {
        text = original[schema->name].AsString();
    }
    // The whole cell in view first: a double-click reaches a cell half off
    // the grid's edge, and the editor laid over it would hang off it too.
    browseView_->EnsureColumnVisible(column);
    const Rect2Di cell = browseView_->GetCellRect(row, column);
    if (cell.height <= 0) return;
    const Point2Df view = browseView_->GetPositionInWindow();
    const Point2Df page = browsePage_->GetPositionInWindow();
    cellEditor_->layoutItem.position->left = CSSLayout::Dimension::Px(view.x + cell.x - page.x);
    cellEditor_->layoutItem.position->top = CSSLayout::Dimension::Px(view.y + cell.y - page.y);
    cellEditor_->SetElementSize(CSSLayout::Dimension::Px(static_cast<float>(std::max(cell.width, 80))),
                                CSSLayout::Dimension::Px(static_cast<float>(cell.height)));
    cellRow_ = original;
    cellColumn_ = schema->name;
    cellGen_ = objectGen_;
    cellViewRow_ = row;
    cellViewColumn_ = column;
    cellRect_ = cell;
    cellEditing_ = true;
    // The grid tells nobody it scrolled: the editor looks, while it is open.
    if (auto* app = UltraCanvasApplication::GetInstance())
        cellTimer_ = app->StartTimer(kCellFollowMs, true, [this](TimerId) { PlaceCellEditor(); });
    cellEditor_->SetText(text);
    cellEditor_->SetVisible(true);
    browsePage_->InvalidateLayout();
    cellEditor_->SetFocus(true);
    cellEditor_->SelectAll();
    SetStatus(TrF("Editing {0}: Enter stages the value, Escape leaves the cell as it was.", schema->name));
}

void DbAdminWindow::PlaceCellEditor() {
    if (!cellEditing_) return;
    const Rect2Di cell = browseView_->GetCellRect(cellViewRow_, cellViewColumn_);
    if (cell.x == cellRect_.x && cell.y == cellRect_.y && cell.width == cellRect_.width) return;
    // Scrolled out of the rows shown, it ends as a click elsewhere does: what
    // was typed is staged.
    const UltraCanvasListView::ScrollMetrics metrics = browseView_->GetScrollMetrics();
    const int header = browseView_->GetShowHeader() ? browseView_->GetStyle().headerHeight : 0;
    if (cell.height <= 0 || cell.y < header || cell.y + cell.height > header + metrics.viewportHeight ||
        cell.x + cell.width <= 0 || cell.x >= metrics.viewportWidth) {
        FinishCellEdit(true);
        return;
    }
    cellRect_ = cell;
    const Point2Df view = browseView_->GetPositionInWindow();
    const Point2Df page = browsePage_->GetPositionInWindow();
    cellEditor_->layoutItem.position->left = CSSLayout::Dimension::Px(view.x + cell.x - page.x);
    cellEditor_->layoutItem.position->top = CSSLayout::Dimension::Px(view.y + cell.y - page.y);
    browsePage_->InvalidateLayout();
}

void DbAdminWindow::FinishCellEdit(bool keep) {
    if (!cellEditing_) return;
    cellEditing_ = false;          // first: moving the focus calls here again
    if (cellTimer_) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(cellTimer_);
        cellTimer_ = 0;
    }
    const std::string text = cellEditor_->GetText();
    // Ended by a key, the grid takes the keyboard back; ended by a click
    // elsewhere, the focus stays where it went.
    if (cellEditor_->IsFocused() && browseView_) browseView_->SetFocus(true);
    cellEditor_->SetVisible(false);
    browsePage_->InvalidateLayout();
    if (!keep) SetStatus(TrF("{0} left as it was.", cellColumn_));
    if (!keep || cellGen_ != objectGen_) return;
    // An empty field over a NULL that nothing staged leaves it NULL: "Set to
    // NULL" is the way to empty a cell, and an empty text is typed only where
    // one was.
    if (text.empty() && cellRow_[cellColumn_].IsNull() && !edits_.PendingCell(cellRow_, cellColumn_)) return;
    std::string error;
    if (!edits_.UpdateRow(cellRow_, {{cellColumn_, CellValue::Of(text)}}, error)) {
        SetStatus(error, true);
        return;
    }
    SetStatus(AutoCommit() ? TrF("{0} changed.", cellColumn_)
                           : TrF("{0} staged. Commit writes it, Revert drops it.", cellColumn_));
    AfterStage();
}

void DbAdminWindow::SetCellNull(int row, int column) {
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const UltraDbColumnSchema* schema = BrowseColumn(column);
    if (!schema || row < 0 || static_cast<size_t>(row) >= browseModel_->Rows().Size()) return;
    if (!schema->nullable) { SetStatus(TrF("{0} is NOT NULL: it must hold a value.", schema->name), true); return; }
    std::string error;
    if (!edits_.UpdateRow(browseModel_->Rows().Row(static_cast<size_t>(row)), {{schema->name, CellValue::NullValue()}},
                          error)) {
        SetStatus(error, true);
        return;
    }
    AfterStage();
}

// ===== BLOBS =====

void DbAdminWindow::ViewBlob(int row, int column, bool console) {
    std::vector<uint8_t> bytes;
    std::string title;
    if (console) {
        const int source = sqlResultProxy_->MapToSource(row);
        const UltraDbResultSet& rows = sqlResultModel_->Rows();
        if (source < 0 || static_cast<size_t>(source) >= rows.Size()) return;
        const UltraDbValue& value = rows.Row(static_cast<size_t>(source))[static_cast<size_t>(column)];
        if (value.Type() != UltraDbType::Blob) return;
        bytes = value.AsBlob();
        title = TrF("{0} of result row {1}", rows.Columns()[static_cast<size_t>(column)], row + 1);
        ShowBlobDialog(window_.get(), title, bytes, [this, bytes, title]() { SaveBlob(bytes, title); }, nullptr);
        return;
    }
    const UltraDbColumnSchema* schema = BrowseColumn(column);
    if (!schema || row < 0 || static_cast<size_t>(row) >= browseModel_->Rows().Size()) return;
    const UltraDbRow& original = browseModel_->Rows().Row(static_cast<size_t>(row));
    const CellValue* staged = edits_.PendingCell(original, schema->name);
    if (staged && staged->kind == CellValue::Kind::Blob) {
        bytes = staged->bytes;
    } else if (!staged && original[schema->name].Type() == UltraDbType::Blob) {
        bytes = original[schema->name].AsBlob();
    }
    const bool editable = EditBlockReason().empty() && !schema->generated && !edits_.PendingDelete(original);
    std::function<void()> load;
    if (editable) load = [this, row, column]() { LoadBlob(row, column); };
    if (bytes.empty() && (staged ? staged->kind == CellValue::Kind::Null : original[schema->name].IsNull())) {
        // Nothing to look at: straight to choosing a file, where one may go.
        if (load) load();
        else SetStatus(TrF("{0} is NULL here.", schema->name));
        return;
    }
    title = TrF("{0} of row {1}", schema->name, pageIndex_ * kPageSize + static_cast<size_t>(row) + 1);
    const std::string name = schema->name;
    ShowBlobDialog(window_.get(), title, bytes, [this, bytes, name]() { SaveBlob(bytes, name); }, load);
}

void DbAdminWindow::SaveBlob(const std::vector<uint8_t>& bytes, const std::string& name) {
    // The bytes as they are, under the extension their kind has.
    const BlobKind kind = SniffBlob(bytes);
    std::string base;
    for (const char c : name) base += (c == '/' || c == '\\' || c == ':' || c == ' ') ? '_' : c;
    FileDialogOptions options;
    options.SetTitle(TrF("Save {0}", name)).SetDefaultFileName(base + "." + kind.extension).SetParentWindow(window_.get());
    options.AddFilter(kind.name + " (." + kind.extension + ")", std::vector<std::string>{kind.extension});
    options.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    UltraCanvasFileLoader::SaveFileDialog(options, [this, bytes](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        std::string error;
        if (!UltraCanvasFileLoader::SaveFile(path, bytes, error)) {
            SetStatus(TrF("Not saved: {0}", error), true);
            return;
        }
        SetStatus(TrF("{0} saved, {1}.", PathToUtf8(PathFromUtf8(path).filename()),
                      HumanSize(static_cast<int64_t>(bytes.size()))));
    });
}

void DbAdminWindow::LoadBlob(int row, int column) {
    const UltraDbColumnSchema* schema = BrowseColumn(column);
    if (!schema || row < 0 || static_cast<size_t>(row) >= browseModel_->Rows().Size()) return;
    const UltraDbRow original = browseModel_->Rows().Row(static_cast<size_t>(row));
    const std::string name = schema->name;
    const uint64_t generation = objectGen_;
    FileDialogOptions options;
    options.SetTitle(TrF("Load a file into {0}", name)).SetParentWindow(window_.get());
    options.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    UltraCanvasFileLoader::OpenFileDialog(options, [this, original, name, generation](DialogResult result,
                                                                                      const std::string& path) {
        if (result != DialogResult::OK || path.empty() || generation != objectGen_) return;
        // The file as it is on disk: a .gz is a blob's content too, not a
        // wrapper to unpack.
        const FileBytesResult file = UltraCanvasFileLoader::LoadFile(path, false);
        if (!file.success) { SetStatus(TrF("Not loaded: {0}", file.error), true); return; }
        std::string error;
        if (!edits_.UpdateRow(original, {{name, CellValue::BlobValue(file.bytes)}}, error)) {
            SetStatus(error, true);
            return;
        }
        AfterStage();
        SetStatus(TrF("{0} ({1}) staged for {2}. Commit writes it.", PathToUtf8(PathFromUtf8(path).filename()),
                      HumanSize(static_cast<int64_t>(file.bytes.size())), name));
    });
}

// ===== COPY =====

void DbAdminWindow::ShowBrowseMenu(int row, const UCEvent& event) {
    if (!window_ || browseModel_->Rows().Columns().empty()) return;
    const int column = browseView_->GetColumnAt(event.pointer.x);
    const UltraDbColumnSchema* schema = BrowseColumn(column);
    const bool onRow = row >= 0 && static_cast<size_t>(row) < browseModel_->Rows().Size();
    const bool editable = EditBlockReason().empty();
    // The rows read that are selected: a staged new row has nothing to copy yet.
    size_t selected = 0;
    if (IListSelection* selection = browseView_->GetSelection())
        for (const int picked : selection->GetSelectedRows())
            if (picked >= 0 && static_cast<size_t>(picked) < browseModel_->Rows().Size()) ++selected;
    menu_ = std::make_shared<UltraCanvasMenu>("dbaBrowseMenu", 0, 0, 260, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    if (onRow && schema) {
        if (IsBlobColumn(column)) {
            menu_->AddItem(MenuItemData::Action(TrF("View {0}", schema->name), [this, row, column]() { ViewBlob(row, column, false); }));
            const UltraDbValue& value = browseModel_->Rows().Row(static_cast<size_t>(row))[schema->name];
            if (value.Type() == UltraDbType::Blob) {
                const std::vector<uint8_t> bytes = value.AsBlob();
                const std::string name = schema->name;
                menu_->AddItem(MenuItemData::Action(TrF("Save {0} to a file", name), [this, bytes, name]() { SaveBlob(bytes, name); }));
            }
            if (editable && !schema->generated)
                menu_->AddItem(MenuItemData::Action(TrF("Load a file into {0}", schema->name),
                                                    [this, row, column]() { LoadBlob(row, column); }));
        } else if (editable && !schema->generated) {
            menu_->AddItem(MenuItemData::ActionWithShortcut(TrF("Edit {0}", schema->name), Tr("Double-click"),
                                                            [this, row, column]() { BeginCellEdit(row, column); }));
        }
        if (editable && !schema->generated && schema->nullable)
            menu_->AddItem(MenuItemData::Action(TrF("Set {0} to NULL", schema->name),
                                                [this, row, column]() { SetCellNull(row, column); }));
        menu_->AddItem(MenuItemData::Separator());
    }
    // "the row" alone; a count's own plural forms otherwise.
    const long long count = static_cast<long long>(selected);
    if (selected > 0) {
        menu_->AddItem(MenuItemData::ActionWithShortcut(
            selected == 1 ? Tr("Copy the row as CSV") : TrN("Copy {n} row as CSV", "Copy {n} rows as CSV", count),
            "Ctrl+C", [this]() { CopyRows(RowsSource::Browse, ExportFormat::Csv); }));
        menu_->AddItem(MenuItemData::Action(
            selected == 1 ? Tr("Copy the row as JSON") : TrN("Copy {n} row as JSON", "Copy {n} rows as JSON", count),
            [this]() { CopyRows(RowsSource::Browse, ExportFormat::Json); }));
        menu_->AddItem(MenuItemData::Action(
            selected == 1 ? Tr("Copy the row as SQL INSERT")
                          : TrN("Copy {n} row as SQL INSERT", "Copy {n} rows as SQL INSERT", count),
            [this]() { CopyRows(RowsSource::Browse, ExportFormat::Sql); }));
    }
    if (onRow && editable) {
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::Action(Tr("Edit row"), [this, row]() { EditRow(row); }));
        menu_->AddItem(MenuItemData::Action(Tr("Delete row"), [this]() { DeleteSelectedRow(); }));
    }
    if (browseModel_->StagedIndex(row) >= 0 && editable) {
        menu_->AddItem(MenuItemData::Action(Tr("Edit the new row"), [this, row]() { EditRow(row); }));
        menu_->AddItem(MenuItemData::Action(Tr("Remove the new row"), [this, row]() {
            if (IListSelection* selection = browseView_->GetSelection()) selection->Select(row, false);
            DeleteSelectedRow();
        }));
    }
    PopupElementSettings settings;
    menu_->OpenMenu(event.pointerWindow, *window_, settings);
}

void DbAdminWindow::ShowResultMenu(int row, const UCEvent& event) {
    if (!window_ || sqlResultModel_->Rows().Columns().empty()) return;
    const int column = sqlResultView_->GetColumnAt(event.pointer.x);
    const size_t selected = sqlResultView_->GetSelection() ? sqlResultView_->GetSelection()->GetSelectedRows().size() : 0;
    menu_ = std::make_shared<UltraCanvasMenu>("dbaResultMenu", 0, 0, 260, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    const int source = row >= 0 ? sqlResultProxy_->MapToSource(row) : -1;
    const UltraDbResultSet& rows = sqlResultModel_->Rows();
    if (source >= 0 && static_cast<size_t>(source) < rows.Size() && column >= 0 &&
        rows.Row(static_cast<size_t>(source))[static_cast<size_t>(column)].Type() == UltraDbType::Blob) {
        const std::string name = rows.Columns()[static_cast<size_t>(column)];
        const std::vector<uint8_t> bytes = rows.Row(static_cast<size_t>(source))[static_cast<size_t>(column)].AsBlob();
        menu_->AddItem(MenuItemData::Action(TrF("View {0}", name), [this, row, column]() { ViewBlob(row, column, true); }));
        menu_->AddItem(MenuItemData::Action(TrF("Save {0} to a file", name), [this, bytes, name]() { SaveBlob(bytes, name); }));
        menu_->AddItem(MenuItemData::Separator());
    }
    if (selected == 0) return;
    const long long count = static_cast<long long>(selected);
    menu_->AddItem(MenuItemData::ActionWithShortcut(
        selected == 1 ? Tr("Copy the row as CSV") : TrN("Copy {n} row as CSV", "Copy {n} rows as CSV", count),
        "Ctrl+C", [this]() { CopyRows(RowsSource::Console, ExportFormat::Csv); }));
    menu_->AddItem(MenuItemData::Action(
        selected == 1 ? Tr("Copy the row as JSON") : TrN("Copy {n} row as JSON", "Copy {n} rows as JSON", count),
        [this]() { CopyRows(RowsSource::Console, ExportFormat::Json); }));
    menu_->AddItem(MenuItemData::Action(
        selected == 1 ? Tr("Copy the row as SQL INSERT")
                      : TrN("Copy {n} row as SQL INSERT", "Copy {n} rows as SQL INSERT", count),
        [this]() { CopyRows(RowsSource::Console, ExportFormat::Sql); }));
    PopupElementSettings settings;
    menu_->OpenMenu(event.pointerWindow, *window_, settings);
}

void DbAdminWindow::CopyRows(RowsSource source, ExportFormat format) {
    const bool console = source == RowsSource::Console;
    const UltraDbResultSet& all = console ? sqlResultModel_->Rows() : browseModel_->Rows();
    UltraCanvasListView* view = console ? sqlResultView_.get() : browseView_.get();
    IListSelection* selection = view ? view->GetSelection() : nullptr;
    if (!selection || all.Columns().empty()) return;
    std::vector<int> picked = selection->GetSelectedRows();
    std::sort(picked.begin(), picked.end());
    std::vector<UltraDbRow> rows;
    for (const int row : picked) {
        const int index = console ? sqlResultProxy_->MapToSource(row) : row;
        if (index >= 0 && static_cast<size_t>(index) < all.Size()) rows.push_back(all.Row(static_cast<size_t>(index)));
    }
    if (rows.empty()) { SetStatus(Tr("Select the rows to copy (Ctrl+click, Shift+click for more).")); return; }

    // The INSERTs go back where the rows came from: Browse's table, or the
    // table the console's SELECT read; a result of no one table is named
    // "result", to be changed.
    const ConnectionSpec* spec = store_.Find(console ? sqlConnectionId_ : objectConnectionId_);
    const SqlEngine engine = spec ? EngineOf(*spec) : SqlEngine::Sqlite;
    std::string table;
    if (!console && pager_) {
        table = QualifiedName(engine, pager_->Table().schema, pager_->Table().name);
    } else if (console) {
        const UltraDbStatementResult* statement = statementModel_->At(shownStatement_);
        if (statement) table = StatementTable(statement->sql);
        if (table.empty()) table = QuotedName(engine, "result");
    }
    const std::string text = RowsText(all.Columns(), rows, format, engine, table);
    if (!SetClipboardText(text)) { SetStatus(Tr("The clipboard cannot be reached."), true); return; }
    const long long count = static_cast<long long>(rows.size());
    const std::string message =
        format == ExportFormat::Csv    ? TrN("{n} row copied as CSV.", "{n} rows copied as CSV.", count)
        : format == ExportFormat::Json ? TrN("{n} row copied as JSON.", "{n} rows copied as JSON.", count)
                                       : TrN("{n} row copied as SQL INSERT statements.",
                                             "{n} rows copied as SQL INSERT statements.", count);
    if (console) {
        sqlInfo_->SetText(message);
        MessageInk(sqlInfo_);
    } else {
        SetStatus(message);
    }
}

// ===== EDITING =====

std::string DbAdminWindow::EditBlockReason() const {
    if (!pager_) return Tr("Open a table to edit its rows.");
    const std::string reason = edits_.ReadOnlyReason();
    if (!reason.empty()) return reason;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (spec && spec->readOnly) return Tr("The connection is read only.");
    if (committing_) return Tr("Committing…");
    if (applying_) return Tr("Changing the table's structure…");
    return std::string();
}

int DbAdminWindow::SelectedBrowseRow() const {
    IListSelection* selection = browseView_ ? browseView_->GetSelection() : nullptr;
    if (!selection) return -1;
    const std::vector<int> rows = selection->GetSelectedRows();
    return rows.empty() ? -1 : rows.front();
}

void DbAdminWindow::AfterEdit() {
    browseModel_->Refresh();
    UpdateEditBar();
    RebuildObjectStrip();          // a tab marks its staged changes
}

bool DbAdminWindow::AutoCommit() const {
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    return spec && spec->autoCommit;
}

void DbAdminWindow::AfterStage() {
    AfterEdit();
    // Auto-commit writes the change straight away; CommitChanges still asks
    // before a deletion and anything on a production connection.
    if (AutoCommit() && !edits_.Empty() && !committing_) CommitChanges();
}

void DbAdminWindow::AddRow() {
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const uint64_t generation = objectGen_;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    const SqlEngine engine = spec ? EngineOf(*spec) : SqlEngine::Sqlite;
    ShowRowDialog(window_.get(), edits_.Table(), engine, nullptr, nullptr,
                  [this, generation](const std::map<std::string, CellValue>& values) -> std::string {
                      if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
                      std::string error;
                      if (!edits_.InsertRow(values, error)) return error;
                      AfterStage();
                      // New rows follow the rows read: the grid shows the one just staged.
                      if (!edits_.Empty()) browseView_->ScrollToRow(browseModel_->GetRowCount() - 1);
                      return std::string();
                  });
}

void DbAdminWindow::EditRow(int row) {
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const int stagedIndex = browseModel_->StagedIndex(row);
    if (stagedIndex >= 0) {
        // A new row not written yet: its form again, with what was staged.
        const RowChange* change = edits_.InsertAt(static_cast<size_t>(stagedIndex));
        if (!change) return;
        const std::map<std::string, CellValue> staged = change->values;
        const uint64_t generation = objectGen_;
        const size_t at = static_cast<size_t>(stagedIndex);
        const ConnectionSpec* spec = store_.Find(objectConnectionId_);
        const SqlEngine engine = spec ? EngineOf(*spec) : SqlEngine::Sqlite;
        ShowRowDialog(window_.get(), edits_.Table(), engine, nullptr, nullptr,
                      [this, generation, at](const std::map<std::string, CellValue>& values) -> std::string {
                          if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
                          std::string error;
                          if (!edits_.UpdateInsert(at, values, error)) return error;
                          AfterStage();
                          return std::string();
                      },
                      &staged);
        return;
    }
    if (row < 0 || static_cast<size_t>(row) >= browseModel_->Rows().Size()) {
        SetStatus(Tr("Select a row to edit (or double-click it)."));
        return;
    }
    const UltraDbRow original = browseModel_->Rows().Row(static_cast<size_t>(row));
    if (edits_.PendingDelete(original)) {
        SetStatus(Tr("This row is to be deleted; Revert to keep it."));
        return;
    }
    const uint64_t generation = objectGen_;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    const SqlEngine engine = spec ? EngineOf(*spec) : SqlEngine::Sqlite;
    ShowRowDialog(window_.get(), edits_.Table(), engine, &original, &edits_,
                  [this, generation, original](const std::map<std::string, CellValue>& values) -> std::string {
                      if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
                      std::string error;
                      if (!edits_.UpdateRow(original, values, error)) return error;
                      AfterStage();
                      return std::string();
                  });
}

void DbAdminWindow::DeleteSelectedRow() {
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const int row = SelectedBrowseRow();
    const int stagedIndex = browseModel_->StagedIndex(row);
    if (stagedIndex >= 0) {
        // A new row not written yet is simply no longer staged.
        edits_.RemoveInsert(static_cast<size_t>(stagedIndex));
        AfterEdit();
        SetStatus(Tr("The new row is no longer staged."));
        return;
    }
    if (row < 0 || static_cast<size_t>(row) >= browseModel_->Rows().Size()) {
        SetStatus(Tr("Select the row to delete."));
        return;
    }
    std::string error;
    if (!edits_.DeleteRow(browseModel_->Rows().Row(static_cast<size_t>(row)), error)) {
        SetStatus(error, true);
        return;
    }
    AfterStage();
}

void DbAdminWindow::PreviewChanges() {
    if (edits_.Empty() || !pager_) return;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (!spec) return;
    const std::string connection = RegisteredName(*spec);
    const EditBuffer snapshot = edits_;
    const std::string label = objectLabel_;
    // Quoting asks the connection: on the worker, like every query.
    Background([this, snapshot, connection, label]() -> std::function<void()> {
        std::vector<GeneratedStatement> statements;
        const UltraDbResult result = snapshot.Statements(connection, statements);
        return [this, result, statements, label]() {
            if (!result) { SetStatus(result.message, true); return; }
            std::string sql;
            for (const auto& statement : statements) sql += statement.preview + ";\n";
            ShowSqlPreview(window_.get(), TrF("Staged changes to {0}", label),
                           Tr("Commit runs these in one transaction. Values are bound as parameters, and a value "
                              "you typed is sent as text for the database to convert to the column's type."),
                           sql);
        };
    });
}

void DbAdminWindow::CommitChanges() {
    if (edits_.Empty() || committing_) return;
    const std::string blocked = EditBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    const size_t deletes = edits_.Count(RowChange::Kind::Delete);
    const bool production = spec && spec->production;
    if (deletes == 0 && !production) { RunCommit(); return; }
    // A deletion, or anything on a production database, is said out loud first.
    std::string message;
    if (production) message += "**" + TrF("{0} is a production connection.", spec->name) + "**\n\n";
    message += TrF(TrN("Commit {n} change to {0}?", "Commit {n} changes to {0}?", static_cast<long long>(edits_.Count())),
                   objectLabel_);
    if (deletes > 0)
        message += " " + TrN("This deletes {n} row.", "This deletes {n} rows.", static_cast<long long>(deletes));
    UltraCanvasDialogManager::ShowConfirmation(message, Tr("Commit changes"),
                                               [this](bool confirmed) { if (confirmed) RunCommit(); },
                                               window_.get());
}

void DbAdminWindow::RunCommit() {
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (!spec || edits_.Empty() || committing_) return;
    committing_ = true;
    UpdateEditBar();
    SetStatus(TrF(TrN("Committing {n} change to {0}…", "Committing {n} changes to {0}…",
                      static_cast<long long>(edits_.Count())),
                  objectLabel_));
    const std::string connection = RegisteredName(*spec);
    const EditBuffer snapshot = edits_;
    const uint64_t generation = objectGen_;
    // On the job queue, after any page still loading: the whole transaction
    // runs as one job, so no other query of the window lands inside it.
    Background([this, snapshot, connection, generation]() -> std::function<void()> {
        size_t failed = 0;
        const UltraDbResult result = snapshot.Commit(connection, failed);
        std::string failedSql;
        if (!result) {
            std::vector<GeneratedStatement> statements;
            if (snapshot.Statements(connection, statements) && failed < statements.size())
                failedSql = statements[failed].preview;
        }
        return [this, generation, result, failed, failedSql]() { ApplyCommit(generation, result, failed, failedSql); };
    });
}

void DbAdminWindow::ApplyCommit(uint64_t generation, const UltraDbResult& result, size_t failed,
                                const std::string& failedSql) {
    committing_ = false;
    if (generation != objectGen_) {
        // Only reachable if the table was closed some other way meanwhile.
        SetStatus(result ? Tr("The changes were committed.") : TrF("Commit failed: {0}", OneLine(result.message)),
                  !result);
        UpdateEditBar();
        return;
    }
    if (!result) {
        SetStatus(TrF("Nothing was changed: statement {0} failed - {1}", failed + 1, OneLine(result.message)), true);
        if (!failedSql.empty()) statusLabel_->SetTooltip(failedSql + "\n\n" + result.message);
        UpdateEditBar();
        return;
    }
    const size_t count = edits_.Count();
    edits_.Revert();
    SetStatus(TrF(TrN("{n} change committed to {0}.", "{n} changes committed to {0}.", static_cast<long long>(count)),
                  objectLabel_));
    AfterEdit();
    LoadPage(pageIndex_);
    CountRows();
}

void DbAdminWindow::RevertChanges() {
    if (edits_.Empty() || committing_) return;
    const long long count = static_cast<long long>(edits_.Count());
    ConfirmRevert(TrF(TrN("Drop {n} staged row change to {0}? It has not been written.",
                          "Drop {n} staged row changes to {0}? None of them has been written.", count),
                      objectLabel_),
                  [this]() {
                      edits_.Revert();
                      AfterEdit();
                      SetStatus(Tr("Staged row changes dropped."));
                  });
}

// The question comes whole from the caller, in the person's language: a
// kind glued into one sentence here would not translate.
void DbAdminWindow::ConfirmRevert(const std::string& question, std::function<void()> drop) {
    UltraCanvasDialogManager::ShowConfirmation(
        question,
        Tr("Revert"),
        [drop = std::move(drop)](bool confirmed) { if (confirmed) drop(); },
        window_.get());
}

void DbAdminWindow::UpdateEditBar() {
    if (!pendingLabel_) return;
    const std::string blocked = EditBlockReason();
    const bool editable = blocked.empty();
    addRowButton_->SetDisabled(!editable);
    editRowButton_->SetDisabled(!editable);
    deleteRowButton_->SetDisabled(!editable);
    const bool any = !edits_.Empty();
    previewButton_->SetDisabled(!any || committing_);
    revertButton_->SetDisabled(!any || committing_);
    commitButton_->SetDisabled(!any || !editable);
    std::string text;
    if (any) {
        std::vector<std::string> parts;
        const long long updates = static_cast<long long>(edits_.Count(RowChange::Kind::Update));
        const long long inserts = static_cast<long long>(edits_.Count(RowChange::Kind::Insert));
        const long long deletes = static_cast<long long>(edits_.Count(RowChange::Kind::Delete));
        if (updates > 0) parts.push_back(TrN("{n} row edited", "{n} rows edited", updates));
        if (inserts > 0) parts.push_back(TrN("{n} new row", "{n} new rows", inserts));
        if (deletes > 0) parts.push_back(TrN("{n} row to delete", "{n} rows to delete", deletes));
        std::string list;
        for (size_t i = 0; i < parts.size(); ++i) list += (i == 0 ? "" : ", ") + parts[i];
        text = committing_ ? TrF("{0} - committing…", list) : TrF("{0} - not yet written", list);
    } else {
        text = !editable ? blocked
               : AutoCommit() ? Tr("Auto-commit: a change is written as soon as it is made. Double-click a cell to edit it.")
                              : Tr("Double-click a cell to edit it; right-click for more.");
    }
    pendingLabel_->SetText(text);
    pendingLabel_->SetTooltip(text);
    MessageInk(pendingLabel_, any);
    UpdateStructureBar();          // a commit holds structure edits too
    UpdateBrowseBar();             // and an import
}

// ===== STRUCTURE EDITING =====

std::string DbAdminWindow::StructureBlockReason() const {
    if (structure_.Table().name.empty()) return Tr("Open a table to change its structure.");
    const std::string reason = structure_.ReadOnlyReason();
    if (!reason.empty()) return reason;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (spec && spec->readOnly) return Tr("The connection is read only.");
    if (applying_) return Tr("Applying…");
    if (committing_) return Tr("Rows are being committed…");
    return std::string();
}

int DbAdminWindow::SelectedColumn() const {
    IListSelection* selection = columnView_ ? columnView_->GetSelection() : nullptr;
    if (!selection) return -1;
    const std::vector<int> rows = selection->GetSelectedRows();
    return rows.empty() ? -1 : rows.front();
}

void DbAdminWindow::AfterStructureEdit() {
    columnModel_->Refresh();
    constraintModel_->Refresh();
    UpdateStructureBar();
}

void DbAdminWindow::AddColumn() {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const uint64_t generation = objectGen_;
    ShowColumnDialog(window_.get(), structure_, -1, [this, generation](const ColumnDraft& draft) -> std::string {
        if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
        std::string error;
        if (!structure_.AddColumn(draft, error)) return error;
        AfterStructureEdit();
        return std::string();
    });
}

void DbAdminWindow::EditColumn(int row) {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    if (row < 0 || static_cast<size_t>(row) >= structure_.Columns().size()) {
        SetStatus(Tr("Select a column to change (or double-click it)."));
        return;
    }
    if (structure_.Columns()[static_cast<size_t>(row)].dropped) {
        SetStatus(Tr("This column is to be dropped; Drop column again keeps it."));
        return;
    }
    const uint64_t generation = objectGen_;
    const size_t at = static_cast<size_t>(row);
    ShowColumnDialog(window_.get(), structure_, row, [this, generation, at](const ColumnDraft& draft) -> std::string {
        if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
        std::string error;
        if (!structure_.UpdateColumn(at, draft, error)) return error;
        AfterStructureEdit();
        return std::string();
    });
}

void DbAdminWindow::DropSelectedColumn() {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const int row = SelectedColumn();
    if (row < 0 || static_cast<size_t>(row) >= structure_.Columns().size()) {
        SetStatus(Tr("Select the column to drop."));
        return;
    }
    const size_t at = static_cast<size_t>(row);
    const ColumnDraft draft = structure_.Columns()[at];
    std::string error;
    const bool restoring = draft.dropped;
    const bool done = restoring ? structure_.RestoreColumn(at, error) : structure_.DropColumn(at, error);
    if (!done) { SetStatus(error, true); return; }
    SetStatus(restoring ? TrF("{0} is kept.", draft.name)
              : draft.origin.empty() ? TrF("The new column {0} is no longer staged.", draft.name)
                                     : TrF("{0} is to be dropped, with its data, when you apply.", draft.name));
    AfterStructureEdit();
}

void DbAdminWindow::AddIndex() {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const int row = SelectedColumn();
    std::string first;
    if (row >= 0 && static_cast<size_t>(row) < structure_.Columns().size() &&
        !structure_.Columns()[static_cast<size_t>(row)].dropped)
        first = structure_.Columns()[static_cast<size_t>(row)].name;
    const uint64_t generation = objectGen_;
    ShowIndexDialog(window_.get(), structure_, first, [this, generation](const IndexDraft& draft) -> std::string {
        if (generation != objectGen_) return Tr("Another table was opened meanwhile; nothing was staged.");
        std::string error;
        if (!structure_.AddIndex(draft, error)) return error;
        AfterStructureEdit();
        return std::string();
    });
}

void DbAdminWindow::DropSelectedIndex() {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    IListSelection* selection = constraintView_->GetSelection();
    const std::vector<int> rows = selection ? selection->GetSelectedRows() : std::vector<int>();
    const std::string name = rows.empty() ? std::string() : constraintModel_->IndexAt(rows.front());
    if (name.empty()) {
        SetStatus(Tr("Select an index in the list of keys and indexes."));
        return;
    }
    std::string error;
    if (!structure_.DropIndex(name, error)) { SetStatus(error, true); return; }
    AfterStructureEdit();
}

void DbAdminWindow::RenameTable() {
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    const uint64_t generation = objectGen_;
    const std::string current = structure_.NewName().empty() ? structure_.Table().name : structure_.NewName();
    UltraCanvasDialogManager::ShowInputDialog(
        TrF("New name for {0}:", structure_.Table().name), Tr("Rename table"), current, InputType::Text,
        [this, generation](DialogResult result, const std::string& name) {
            if (result != DialogResult::OK || generation != objectGen_) return;
            std::string error;
            if (!structure_.RenameTable(name, error)) { SetStatus(error, true); return; }
            AfterStructureEdit();
        },
        window_.get());
}

void DbAdminWindow::PreviewStructure() {
    if (structure_.Empty()) return;
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (!spec) return;
    const std::string connection = RegisteredName(*spec);
    const StructureEdit snapshot = structure_;
    const std::string label = objectLabel_;
    Background([this, snapshot, connection, label]() -> std::function<void()> {
        SqliteTableSource source;
        UltraDbResult result = ReadTableSource(connection, snapshot.Engine(), snapshot.Table().schema,
                                               snapshot.Table().name, source);
        std::vector<DdlStep> steps;
        if (result) result = snapshot.Plan(connection, source, steps);
        const std::string sql = StructureEdit::PlanText(steps);
        const SqlEngine engine = snapshot.Engine();
        return [this, result, sql, label, engine]() {
            if (!result) { SetStatus(result.message, true); return; }
            ShowSqlPreview(window_.get(), TrF("Structure changes to {0}", label),
                           engine == SqlEngine::Sqlite
                               ? Tr("Apply runs these in one transaction. SQLite reads foreign_keys only outside "
                                    "one, so a rebuild switches it off before and on after.")
                           : engine == SqlEngine::MySql
                               ? Tr("Apply runs these one by one: MySQL commits each ALTER TABLE, so if one fails, "
                                    "those before it stay done.")
                           : engine == SqlEngine::SqlServer
                               ? Tr("Apply runs these in one transaction (BEGIN TRANSACTION ... COMMIT): if one fails, "
                                    "the table stays as it was.")
                               : Tr("Apply runs these in one transaction: if one fails, the table stays as it was."),
                           sql);
        };
    });
}

void DbAdminWindow::ApplyStructure() {
    if (structure_.Empty() || applying_) return;
    const std::string blocked = StructureBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    if (!edits_.Empty()) {
        SetStatus(Tr("Commit or revert the staged rows in Browse first: they were read with the structure as it is."));
        return;
    }
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    const bool production = spec && spec->production;
    const bool destructive = structure_.Destructive();
    const bool rebuild = structure_.NeedsRebuild();
    const bool remakes = structure_.RemakesIndexes();
    if (!production && !destructive && !rebuild && !remakes) { RunApplyStructure(); return; }
    std::string message;
    if (production) message += "**" + TrF("{0} is a production connection.", spec->name) + "**\n\n";
    message += TrF(TrN("Apply {n} structure change to {0}?", "Apply {n} structure changes to {0}?",
                       static_cast<long long>(structure_.Count())),
                   objectLabel_);
    if (destructive) message += " " + Tr("What is dropped is gone, data and all.");
    if (rebuild) {
        message += " " + Tr("SQLite rebuilds the table: every row is copied into a new one, which takes a while on a "
                            "large table and holds the database meanwhile.");
    }
    if (remakes) message += " " + RemadeIndexesText();
    UltraCanvasDialogManager::ShowConfirmation(message, Tr("Apply structure changes"),
                                               [this](bool confirmed) { if (confirmed) RunApplyStructure(); },
                                               window_.get());
}

void DbAdminWindow::RunApplyStructure() {
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (!spec || structure_.Empty() || applying_) return;
    applying_ = true;
    UpdateStructureBar();
    UpdateEditBar();
    SetStatus(TrF("Changing {0}…", objectLabel_));
    const std::string connection = RegisteredName(*spec);
    const StructureEdit snapshot = structure_;
    const SqliteTableSource loaded = source_;
    const uint64_t generation = objectGen_;
    const std::string finalName = snapshot.NewName().empty() ? snapshot.Table().name : snapshot.NewName();
    const size_t count = snapshot.Count();
    // One job, so no page load of the window lands between its statements.
    Background([this, snapshot, loaded, connection, generation, finalName, count]() -> std::function<void()> {
        SqliteTableSource source;
        UltraDbResult result = UltraDbResult::Ok();
        if (NeedsTableSource(snapshot.Engine())) {
            result = ReadTableSource(connection, snapshot.Engine(), snapshot.Table().schema, snapshot.Table().name, source);
            if (result && !loaded.createSql.empty() && !source.SameDefinition(loaded)) {
                result = UltraDbResult::Error(UltraDbResultCode::Misuse,
                                              Tr("the table was changed since it was read (by another program, or in "
                                                 "the SQL tab). Open it again to see it as it is."));
            }
        }
        std::vector<DdlStep> steps;
        if (result) result = snapshot.Plan(connection, source, steps);
        std::string failedSql;
        if (result) {
            size_t failed = 0;
            result = StructureEdit::Apply(connection, steps, failed);
            if (!result && failed < steps.size()) failedSql = steps[failed].preview;
        }
        return [this, generation, result, failedSql, finalName, count]() {
            FinishApplyStructure(generation, result, failedSql, finalName, count);
        };
    });
}

void DbAdminWindow::FinishApplyStructure(uint64_t generation, const UltraDbResult& result, const std::string& failedSql,
                                         const std::string& finalName, size_t count) {
    applying_ = false;
    if (!result) {
        SetStatus(TrF("Nothing was changed: {0}", OneLine(result.message)), true);
        if (!failedSql.empty()) statusLabel_->SetTooltip(failedSql + "\n\n" + result.message);
        UpdateStructureBar();
        UpdateEditBar();
        return;
    }
    const long long changes = static_cast<long long>(count);
    const std::string message =
        finalName != objectRef_.name
            ? TrF(TrN("{n} change applied to {0}, now {1}.", "{n} changes applied to {0}, now {1}.", changes),
                  objectLabel_, finalName)
            : TrF(TrN("{n} change applied to {0}.", "{n} changes applied to {0}.", changes), objectLabel_);
    if (generation != objectGen_) { SetStatus(message); UpdateStructureBar(); UpdateEditBar(); return; }
    NodeRef ref = objectRef_;
    if (finalName != ref.name) {
        // The tree lists the old name: read the schema's objects again.
        std::string schemaNode;
        for (const auto& [id, node] : nodes_) {
            if (node.kind == NodeRef::Kind::Schema && node.connectionId == ref.connectionId && node.schema == ref.schema)
                schemaNode = id;
        }
        if (!schemaNode.empty()) {
            ResetNode(schemaNode);
            if (TreeNode* tree = tree_->FindNode(schemaNode)) {
                tree_->ExpandNode(tree);
                tree_->SelectNode(tree);
                selectedNode_ = schemaNode;
            }
            LoadChildren(schemaNode);
        }
        ref.name = finalName;
        if (activeTab_ >= 0) {
            openTabs_[static_cast<size_t>(activeTab_)].ref = ref;
            openTabs_[static_cast<size_t>(activeTab_)].label = ref.schema + "." + ref.name;
        }
    }
    // Read it again, as it now is; the edit starts afresh from that.
    OpenObject(ref);
    RebuildObjectStrip();
    SetStatus(message);
}

void DbAdminWindow::RevertStructure() {
    if (structure_.Empty() || applying_) return;
    const long long count = static_cast<long long>(structure_.Count());
    ConfirmRevert(TrF(TrN("Drop {n} staged structure change to {0}? It has not been written.",
                          "Drop {n} staged structure changes to {0}? None of them has been written.", count),
                      objectLabel_),
                  [this]() {
                      structure_.Revert();
                      AfterStructureEdit();
                      SetStatus(Tr("Staged structure changes dropped."));
                  });
}

void DbAdminWindow::UpdateStructureBar() {
    if (!structurePending_) return;
    const std::string blocked = StructureBlockReason();
    const bool editable = blocked.empty();
    for (const auto& button : {addColumnButton_, editColumnButton_, dropColumnButton_, addIndexButton_,
                               dropIndexButton_, renameTableButton_})
        button->SetDisabled(!editable);
    const bool any = !structure_.Empty();
    structurePreviewButton_->SetDisabled(!any || applying_);
    structureRevertButton_->SetDisabled(!any || applying_);
    structureApplyButton_->SetDisabled(!any || !editable);
    std::string text;
    if (any) {
        std::vector<std::string> parts;
        const long long changed = static_cast<long long>(structure_.Count(StructureEdit::ColumnState::Changed));
        const long long added = static_cast<long long>(structure_.Count(StructureEdit::ColumnState::New));
        const long long dropped = static_cast<long long>(structure_.Count(StructureEdit::ColumnState::Dropped));
        const long long newIndexes = static_cast<long long>(structure_.NewIndexes().size());
        const long long droppedIndexes = static_cast<long long>(structure_.DroppedIndexes().size());
        if (changed > 0) parts.push_back(TrN("{n} column changed", "{n} columns changed", changed));
        if (added > 0) parts.push_back(TrN("{n} new column", "{n} new columns", added));
        if (dropped > 0) parts.push_back(TrN("{n} column to drop", "{n} columns to drop", dropped));
        if (newIndexes > 0) parts.push_back(TrN("{n} new index", "{n} new indexes", newIndexes));
        if (droppedIndexes > 0) parts.push_back(TrN("{n} index to drop", "{n} indexes to drop", droppedIndexes));
        if (!structure_.NewName().empty()) parts.push_back(TrF("renamed to {0}", structure_.NewName()));
        std::string list;
        for (size_t i = 0; i < parts.size(); ++i) list += (i == 0 ? "" : ", ") + parts[i];
        text = applying_ ? TrF("{0} - applying…", list) : TrF("{0} - not applied", list);
    } else {
        text = editable ? Tr("Double-click a column to change it.") : blocked;
    }
    structurePending_->SetText(text);
    structurePending_->SetTooltip(structure_.NeedsRebuild()
                                      ? text + "\n\n" +
                                            Tr("SQLite changes a column's type, NOT NULL or default only by "
                                               "rebuilding the table; Preview SQL shows every step.")
                                      : text);
    MessageInk(structurePending_, any);
}

// ===== IMPORT =====

std::string DbAdminWindow::ImportBlockReason() const {
    if (!pager_) return Tr("Open a table to import rows into it.");
    if (pager_->Table().kind != UltraDbObjectKind::Table)
        return TrF("Rows are imported into a table, not a {0}.", KindWord(pager_->Table().kind));
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (spec && spec->readOnly) return Tr("The connection is read only.");
    if (importing_) return Tr("Importing…");
    if (committing_) return Tr("Committing…");
    if (applying_) return Tr("Changing the table's structure…");
    return std::string();
}

void DbAdminWindow::ImportIntoTable() {
    const std::string blocked = ImportBlockReason();
    if (!blocked.empty()) { SetStatus(blocked); return; }
    // The types are the framework's: every spreadsheet format this build reads.
    FileDialogOptions options;
    options.SetTitle(TrF("Import rows into {0}", objectLabel_)).SetParentWindow(window_.get());
    UltraCanvasFileLoader::AddLoadTypes(options, Tr("Spreadsheets and CSV"), {MediaFormatCategory::Spreadsheet});
    options.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    const uint64_t generation = objectGen_;
    UltraCanvasFileLoader::OpenFileDialog(options, [this, generation](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty() || generation != objectGen_) return;
        ReadImportFile(path);
    });
}

void DbAdminWindow::ReadImportFile(const std::string& path) {
    const uint64_t generation = objectGen_;
    const std::string name = PathToUtf8(PathFromUtf8(path).filename());
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    for (auto& c : extension)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (extension == ".ods" || extension == ".xlsx" || extension == ".xls") {
        // A workbook: the framework's spreadsheet reader, on this thread.
        std::vector<ImportGrid> grids;
        std::string error;
        if (!GridsFromWorkbook(path, grids, error)) { SetStatus(TrF("{0} cannot be imported: {1}", name, error), true); return; }
        ShowImportMapping(generation, std::move(grids));
        return;
    }
    // Delimited text: the framework's Text Import dialog sets how it is read.
    ShowCSVImportDialog(
        path,
        [this, generation, path, name](const CSVImportOptions& options) {
            SetStatus(TrF("Reading {0}…", name));
            Background([this, generation, path, name, options]() -> std::function<void()> {
                const FileBytesResult file = UltraCanvasFileLoader::LoadFile(path);
                std::vector<ImportGrid> grids;
                std::string error = file.success ? std::string() : file.error;
                if (file.success) {
                    const std::string text =
                        CSVDecodeToUtf8(std::string(file.bytes.begin(), file.bytes.end()), options.encoding);
                    grids.push_back(GridFromCsv(text, options, name));
                }
                return [this, generation, grids, error, name]() mutable {
                    if (!error.empty()) { SetStatus(TrF("{0} cannot be read: {1}", name, error), true); return; }
                    SetStatus(std::string());
                    ShowImportMapping(generation, std::move(grids));
                };
            });
        },
        window_.get());
}

void DbAdminWindow::ShowImportMapping(uint64_t generation, std::vector<ImportGrid> grids) {
    if (generation != objectGen_ || !pager_) return;
    if (grids.empty() || grids.front().rows.empty()) { SetStatus(Tr("The file holds no rows.")); return; }
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    ShowRowImportDialog(window_.get(), pager_->Table(), std::move(grids), spec && spec->production,
                        [this, generation](const ImportGrid& grid, const ImportMapping& mapping) -> std::string {
                            if (generation != objectGen_) return Tr("Another table was opened meanwhile.");
                            const std::string blocked = ImportBlockReason();
                            if (!blocked.empty()) return blocked;
                            RunImport(grid, mapping);
                            return std::string();
                        });
}

void DbAdminWindow::RunImport(const ImportGrid& grid, const ImportMapping& mapping) {
    const ConnectionSpec* spec = store_.Find(objectConnectionId_);
    if (!spec || !pager_ || importing_) return;
    auto run = [this, grid, mapping]() {
        const ConnectionSpec* spec = store_.Find(objectConnectionId_);
        if (!spec || !pager_ || importing_) return;
        importing_ = true;
        UpdateBrowseBar();
        UpdateEditBar();
        const size_t rows = DataRows(grid, mapping);
        SetStatus(TrF(TrN("Importing {0} row into {1}…", "Importing {0} rows into {1}…", static_cast<long long>(rows)),
                      Grouped(static_cast<int64_t>(rows)), objectLabel_));
        const std::string connection = RegisteredName(*spec);
        const UltraDbTableSchema table = pager_->Table();
        const uint64_t generation = objectGen_;
        // One job, so no page load of the window lands inside the transaction.
        Background([this, connection, table, grid, mapping, generation]() -> std::function<void()> {
            size_t imported = 0, failedRow = 0;
            const UltraDbResult result = ImportRows(connection, table, grid, mapping, imported, failedRow);
            const std::string file = grid.name;
            return [this, generation, result, imported, failedRow, file]() {
                FinishImport(generation, result, imported, failedRow, file);
            };
        });
    };
    if (!spec->production) { run(); return; }
    UltraCanvasDialogManager::ShowConfirmation(
        "**" + TrF("{0} is a production connection.", spec->name) + "**\n\n" +
            TrF(TrN("Import {0} row into {1}?", "Import {0} rows into {1}?",
                    static_cast<long long>(DataRows(grid, mapping))),
                Grouped(static_cast<int64_t>(DataRows(grid, mapping))), objectLabel_),
        Tr("Import rows"), [run](bool confirmed) { if (confirmed) run(); }, window_.get());
}

void DbAdminWindow::FinishImport(uint64_t generation, const UltraDbResult& result, size_t imported,
                                 size_t failedRow, const std::string& file) {
    importing_ = false;
    if (!result) {
        SetStatus(failedRow > 0 ? TrF("Nothing was imported: row {0} of {1} - {2}", failedRow, file, OneLine(result.message))
                                : TrF("Nothing was imported: {0}", OneLine(result.message)),
                  true);
    } else {
        SetStatus(TrF(TrN("{0} row imported into {1} from {2}.", "{0} rows imported into {1} from {2}.",
                          static_cast<long long>(imported)),
                      Grouped(static_cast<int64_t>(imported)), objectLabel_, file));
    }
    UpdateEditBar();
    if (result && generation == objectGen_) {
        LoadPage(pageIndex_);
        CountRows();
    }
}

void DbAdminWindow::ImportSql() {
    const ConnectionSpec* spec = SelectedConnection();
    if (!spec) {
        sqlInfo_->SetText(Tr("Pick a connection (or anything in it) in the tree first."));
        MessageInk(sqlInfo_, true);
        return;
    }
    if (!NoSqlReason(*spec).empty()) { UpdateSqlBar(); return; }
    if (RunnerFor(*spec)->IsRunning()) {
        sqlInfo_->SetText(Tr("A script is still running on this connection: Stop it, or wait."));
        MessageInk(sqlInfo_, true);
        return;
    }
    // A SQL script is no media format, so FileLoader's inventory has no type
    // for it: the dialog names it; FileLoader reads it (and unpacks a .gz).
    FileDialogOptions options;
    options.SetTitle(TrF("Import SQL into {0}", spec->name)).SetParentWindow(window_.get());
    options.AddFilter(Tr("SQL scripts (.sql, .sql.gz)"), std::vector<std::string>{"sql", "gz"});
    options.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    const std::string id = spec->id;
    const SqlEngine engine = EngineOf(*spec);
    UltraCanvasFileLoader::OpenFileDialog(options, [this, id, engine](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        const std::string name = PathToUtf8(PathFromUtf8(path).filename());
        sqlInfo_->SetText(TrF("Reading {0}…", name));
        MessageInk(sqlInfo_);
        Background([this, id, engine, path, name]() -> std::function<void()> {
            const FileBytesResult file = UltraCanvasFileLoader::LoadFile(path);
            std::string script, error = file.success ? std::string() : file.error;
            if (file.success) ScriptFromBytes(file.bytes, script, error);
            ScriptSummary summary;
            if (error.empty()) summary = SummarizeScript(engine, script);
            std::string size = HumanSize(static_cast<int64_t>(file.bytes.size()));
            if (!file.decompressedFrom.empty()) size = TrF("{0}, unpacked from {1}", size, file.decompressedFrom);
            return [this, id, name, script, error, summary, size]() {
                const ConnectionSpec* spec = store_.Find(id);
                if (!spec) return;
                if (!error.empty()) {
                    sqlInfo_->SetText(TrF("{0} cannot be imported: {1}", name, error));
                    MessageInk(sqlInfo_, true);
                    return;
                }
                UpdateSqlBar();
                SqlImportInfo info{name, size, summary, spec->name, spec->production};
                ShowSqlImportDialog(window_.get(), info, [this, id, name, script](bool oneTransaction) {
                    const ConnectionSpec* spec = store_.Find(id);
                    if (!spec) return;
                    RunOptions options;
                    options.oneTransaction = oneTransaction;
                    options.remember = false;          // a file is not put back in the editor
                    options.label = name;
                    std::weak_ptr<char> alive = alive_;
                    const bool started = RunnerFor(*spec)->Start(
                        script,
                        [this, alive, id](const RunOutcome& outcome) {
                            auto* app = UltraCanvasApplicationBase::GetCurrent();
                            if (!app || alive.expired()) return;
                            app->PostToUIThread([this, alive, id, outcome]() {
                                if (!alive.expired()) ApplyOutcome(id, outcome);
                            });
                        },
                        options);
                    if (!started) {
                        sqlInfo_->SetText(Tr("A script is still running on this connection: Stop it, or wait."));
                        MessageInk(sqlInfo_, true);
                        return;
                    }
                    sqlConnectionId_ = id;
                    tabs_->SetActiveTab(kSqlTab);
                    UpdateSqlBar();
                    sqlInfo_->SetText(TrF("Importing {0} into {1}…", name, spec->name));
                });
            };
        });
    });
}

// ===== EXPORT =====

void DbAdminWindow::UpdateExportButtons() {
    if (!exportButton_ || !exportRowsButton_) return;
    exportButton_->SetDisabled(!pager_ || exporting_);
    exportRowsButton_->SetDisabled(exporting_ || sqlResultModel_->Rows().Columns().empty());
}

void DbAdminWindow::ExportRows(ExportSource source) {
    if (exporting_) return;
    std::string name;
    if (source == ExportSource::Table) {
        if (!pager_) { SetStatus(Tr("Open a table or view to export it.")); return; }
        name = pager_->Table().name;
    } else {
        if (sqlResultModel_->Rows().Columns().empty()) { SetStatus(Tr("Run a query, and pick a statement that returned rows.")); return; }
        name = Tr("query result");   // the file name offered, in the dialog
    }
    // The types are the framework's spreadsheet writers - workbooks, CSV,
    // TSV - and the two this app writes itself: JSON and SQL.
    FileDialogOptions options;
    options.SetTitle(source == ExportSource::Table ? TrF("Export {0}", objectLabel_) : Tr("Export the rows shown"))
        .SetDefaultFileName(name + ".csv")
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::AddSaveTypes(options, MediaFormatCategory::Spreadsheet);
    options.AddFilter(Tr("JSON (an object per row)"), std::vector<std::string>{"json"});
    options.AddFilter(Tr("SQL INSERT statements"), std::vector<std::string>{"sql"});
    const uint64_t generation = objectGen_;
    UltraCanvasFileLoader::SaveFileDialog(options, [this, source, generation](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        if (source == ExportSource::Table && generation != objectGen_) return;
        StartExport(source, path);
    });
}

void DbAdminWindow::StartExport(ExportSource source, const std::string& path) {
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    for (auto& c : extension)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    ExportOptions options;
    if (extension == ".json") {
        options.format = ExportFormat::Json;
        RunExport(source, path, options);
        return;
    }
    if (extension == ".sql") {
        options.format = ExportFormat::Sql;
        RunExport(source, path, options);
        return;
    }
    if (extension == ".xlsx" || extension == ".ods") {
        RunExport(source, path, options);           // the workbook path: see RunExport
        return;
    }
    // Delimited text: the framework's Text Export dialog sets how it is written,
    // previewed on the rows at hand.
    const UltraDbResultSet& sample = source == ExportSource::Table ? browseModel_->Rows() : sqlResultModel_->Rows();
    auto preview = std::make_shared<UltraCanvasSpreadsheet>("dbaExportPreview", 0, 0, 10, 10);
    if (SpreadsheetSheet* sheet = preview->GetSheet(0)) {
        for (size_t c = 0; c < sample.Columns().size(); ++c)
            sheet->SetCellValue(0, static_cast<int>(c), sample.Columns()[c]);
        for (size_t r = 0; r < sample.Size() && r < 50; ++r)
            for (size_t c = 0; c < sample.Row(r).Size(); ++c)
                sheet->SetCellValue(static_cast<int>(r) + 1, static_cast<int>(c), CsvField(sample.Row(r)[c]));
    }
    CSVExportOptions initial;
    if (extension == ".tsv") initial.fieldSeparator = '\t';
    ShowCSVExportDialog(
        preview.get(), initial,
        [this, source, path, preview](const CSVExportOptions& csv) {
            ExportOptions chosen;
            chosen.format = ExportFormat::Csv;
            chosen.csv = csv;
            RunExport(source, path, chosen);
        },
        window_.get());
}

void DbAdminWindow::RunExport(ExportSource source, const std::string& path, ExportOptions options) {
    const ConnectionSpec* spec = source == ExportSource::Table ? store_.Find(objectConnectionId_)
                                                               : store_.Find(sqlConnectionId_);
    if (!spec || exporting_) return;
    if (source == ExportSource::Table && !pager_) return;
    const std::string connection = RegisteredName(*spec);
    std::string extension = PathToUtf8(PathFromUtf8(path).extension());
    for (auto& c : extension)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    const bool workbook = extension == ".xlsx" || extension == ".ods";
    options.engine = EngineOf(*spec);
    const std::string name = PathToUtf8(PathFromUtf8(path).filename());
    exporting_ = true;
    UpdateExportButtons();
    SetStatus(TrF("Exporting to {0}…", name));

    std::weak_ptr<char> alive = alive_;
    auto progress = [alive, this, name](size_t rows) {
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || alive.expired()) return;
        app->PostToUIThread([alive, this, name, rows]() {
            if (!alive.expired() && exporting_)
                SetStatus(TrF(TrN("Exporting to {0}… {1} row", "Exporting to {0}… {1} rows", static_cast<long long>(rows)),
                              name, Grouped(static_cast<int64_t>(rows))));
        });
    };
    if (source == ExportSource::Result) {
        const UltraDbResultSet rows = sqlResultModel_->Rows();
        if (workbook) {
            std::string error;
            const bool ok = WriteWorkbook(path, "query result", rows, error);
            FinishExport(ok ? UltraDbResult::Ok() : UltraDbResult::Error(UltraDbResultCode::Internal, name + ": " + error),
                         rows.Size(), path, false);
            return;
        }
        if (options.format == ExportFormat::Sql) {
            UltraDb_QuoteIdentifier(connection, "query_result", options.table);
            options.preamble = "-- The rows of a query: put the name of the table they go into in place of "
                               "query_result.\n";
        }
        Background([this, connection, rows, path, options]() -> std::function<void()> {
            size_t written = 0;
            const UltraDbResult result = ExportResult(connection, rows, path, options, written);
            return [this, result, written, path]() { FinishExport(result, written, path, false); };
        });
        return;
    }

    const UltraDbTableSchema table = pager_->Table();
    const std::shared_ptr<const TablePager> pager = pager_;   // its filters and order: what Browse shows
    const std::shared_ptr<std::atomic<bool>> stop = exportStop_;
    const SqlEngine engine = EngineOf(*spec);
    // One job on the queue, through a cursor: a page at a time, never the whole table.
    Background([this, connection, table, pager, path, options, workbook, stop, progress, engine]() mutable
               -> std::function<void()> {
        std::string sql;
        UltraDbParams params;
        UltraDbResult result = pager->QuerySql(sql, params);
        if (result && workbook) {
            UltraDbResultSet rows;
            bool truncated = false;
            result = ReadRows(connection, sql, static_cast<size_t>(SpreadsheetLimits::MaxRows - 1), rows, truncated,
                              params);
            return [this, result, rows, path, truncated, table]() {
                if (!result) { FinishExport(result, 0, path, false); return; }
                std::string error;
                const bool ok = WriteWorkbook(path, table.name, rows, error);
                FinishExport(ok ? result : UltraDbResult::Error(UltraDbResultCode::Internal, error), rows.Size(), path,
                             truncated);
            };
        }
        if (result && options.format == ExportFormat::Sql) {
            result = UltraDb_QuoteQualifiedName(connection, table.schema, table.name, options.table);
            if (result && engine == SqlEngine::Sqlite) result = SqlitePreamble(connection, table, options.preamble);
            else if (result && engine == SqlEngine::MySql) result = MysqlPreamble(connection, table, options.preamble);
            else if (result && engine == SqlEngine::DuckDb) result = DuckdbPreamble(connection, table, options.preamble);
            else if (result && table.kind == UltraDbObjectKind::Table) {
                // The table's own definition first, read from the catalog, and
                // its counters moved past the rows after them - unless a
                // column the database computes or numbers itself (GENERATED
                // ALWAYS) would refuse the INSERTs as they are written.
                PostgresDdl ddl;
                result = PostgresTableDdl(connection, table, ddl);
                if (result && !ddl.overridingSystemValue && ddl.insertColumns.size() == table.columns.size()) {
                    options.preamble = ddl.create + ";\n";
                    for (const auto& index : ddl.indexes) options.preamble += index + ";\n";
                    for (const auto& comment : ddl.comments) options.preamble += comment + ";\n";
                    for (const auto& key : ddl.foreignKeys)
                        options.preamble += "-- Once the tables it refers to exist: " + key + ";\n";
                    for (const auto& counter : ddl.counters) options.postamble += counter + ";\n";
                } else if (result) {
                    options.preamble = "-- The rows of " + table.schema + "." + table.name +
                                       " only: it has columns the database computes, which take no value; Export "
                                       "as SQL on its schema (the tree's menu) writes a file that rebuilds it.\n";
                }
            }
        }
        size_t written = 0;
        if (result) result = ExportQuery(connection, sql, path, options, written, stop.get(), progress, params);
        return [this, result, written, path]() { FinishExport(result, written, path, false); };
    });
}

void DbAdminWindow::FinishExport(const UltraDbResult& result, size_t rows, const std::string& path, bool truncated) {
    exporting_ = false;
    UpdateExportButtons();
    const std::string name = PathToUtf8(PathFromUtf8(path).filename());
    if (!result) {
        SetStatus(TrF("Not exported: {0}", OneLine(result.message)), true);
        return;
    }
    std::error_code ec;
    const auto size = std::filesystem::file_size(PathFromUtf8(path), ec);
    // The file with its size: "name (12 KB)", one argument.
    const std::string file = ec ? name : name + " (" + HumanSize(static_cast<int64_t>(size)) + ")";
    const long long count = static_cast<long long>(rows);
    SetStatus(truncated ? TrF(TrN("{0} row exported to {1} - a workbook holds no more rows; export CSV for all of them.",
                                  "{0} rows exported to {1} - a workbook holds no more rows; export CSV for all of them.",
                                  count),
                              Grouped(static_cast<int64_t>(rows)), file)
                        : TrF(TrN("{0} row exported to {1}.", "{0} rows exported to {1}.", count),
                              Grouped(static_cast<int64_t>(rows)), file),
              truncated);
}

// ===== SQL =====

size_t DbAdminWindow::CaretOffset() const {
    const std::string text = sqlEditor_->GetText();
    const LineColumnIndex caret = sqlEditor_->GetCursorPosition();
    size_t at = 0;
    for (int line = 0; line < caret.lineIndex && at < text.size(); ++at)
        if (text[at] == '\n') ++line;
    for (int column = 0; column < caret.columnIndex && at < text.size();) {
        ++at;
        while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
        ++column;
    }
    return at;
}

SqlRunner* DbAdminWindow::RunnerFor(const ConnectionSpec& spec) {
    auto& runner = runners_[spec.id];
    if (!runner) runner = std::make_unique<SqlRunner>(ConsoleName(spec));
    return runner.get();
}

void DbAdminWindow::RunSql(RunScope scope) {
    const ConnectionSpec* spec = SelectedConnection();
    if (!spec) {
        sqlInfo_->SetText(Tr("Pick a connection (or anything in it) in the tree first."));
        MessageInk(sqlInfo_, true);
        return;
    }
    if (!NoSqlReason(*spec).empty()) { UpdateSqlBar(); return; }   // Ctrl+Enter with nothing to run it on
    // The selection, else the whole script - or, for one statement and for
    // a plan, the statement under the caret.
    std::string script;
    if (sqlEditor_->HasSelection()) {
        script = sqlEditor_->GetSelectedText();
    } else if (scope == RunScope::Script) {
        script = sqlEditor_->GetText();
    } else {
        const std::string text = sqlEditor_->GetText();
        StatementSpan span;
        if (!StatementAt(EngineOf(*spec), text, CaretOffset(), span)) {
            sqlInfo_->SetText(Tr("No statement here: put the caret in one."));
            MessageInk(sqlInfo_);
            return;
        }
        script = text.substr(span.begin, span.end - span.begin);
        // The statement run is the one shown selected.
        sqlEditor_->SetSelection(LineColumnAt(text, span.begin), LineColumnAt(text, span.end));
    }
    if (script.find_first_not_of(" \t\r\n;") == std::string::npos) return;
    if (scope == RunScope::Explain) {
        const std::vector<StatementSpan> spans = StatementSpans(EngineOf(*spec), script);
        if (spans.size() != 1) {
            sqlInfo_->SetText(spans.empty() ? Tr("Nothing to explain.")
                                            : Tr("Explain takes one statement: select it, or put the caret in it."));
            MessageInk(sqlInfo_);
            return;
        }
        script = ExplainSql(EngineOf(*spec),
                            script.substr(spans[0].begin, spans[0].end - spans[0].begin));
        if (script.empty()) {
            sqlInfo_->SetText(Tr("SQL Server shows a plan only in a session switched to it (SET SHOWPLAN_ALL ON): "
                                 "Explain is not offered on SQL Server."));
            MessageInk(sqlInfo_);
            return;
        }
    }
    SqlRunner* runner = RunnerFor(*spec);
    const std::string id = spec->id;
    std::weak_ptr<char> alive = alive_;
    const bool started = runner->Start(script, [this, alive, id](const RunOutcome& outcome) {
        // On the runner's thread: hand the outcome to the UI thread.
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || alive.expired()) return;
        app->PostToUIThread([this, alive, id, outcome]() {
            if (!alive.expired()) ApplyOutcome(id, outcome);
        });
    });
    if (!started) {
        sqlInfo_->SetText(Tr("A script is still running on this connection: Stop it, or wait."));
        MessageInk(sqlInfo_, true);
        return;
    }
    sqlConnectionId_ = id;
    UpdateSqlBar();
    FillHistory();
}

const CompletionCatalog* DbAdminWindow::CompletionCatalogFor(const ConnectionSpec& spec, bool asked) {
    // An unqualified name is in the schema picked in the tree, else the
    // engine's default one.
    std::string connectionId, schema;
    if (!SchemaScope(connectionId, schema) || connectionId != spec.id || schema.empty())
        schema = spec.IsFileEngine()                          ? "main"
                 : EngineOf(spec) == SqlEngine::MySql     ? spec.database
                 : EngineOf(spec) == SqlEngine::SqlServer ? "dbo"
                                                          : "public";
    const std::string key = spec.id + "/" + schema;
    const auto found = completionCatalogs_.find(key);
    if (found != completionCatalogs_.end()) return found->second.get();
    if (completionLoading_.insert(key).second) {
        const std::string connection = RegisteredName(spec);
        const SqlEngine engine = EngineOf(spec);
        Background([this, connection, engine, schema, key, asked]() -> std::function<void()> {
            auto catalog = std::make_shared<CompletionCatalog>();
            const UltraDbResult result = LoadCompletionCatalog(connection, engine, schema, *catalog);
            return [this, catalog, result, key, asked]() {
                completionLoading_.erase(key);
                // Not read: keywords only, and asked again next time.
                if (!result) return;
                completionCatalogs_[key] = catalog;
                if (asked || sqlEditor_->IsAutoCompleteOpen()) Complete(true);
            };
        });
    }
    return nullptr;
}

void DbAdminWindow::Complete(bool asked) {
    const ConnectionSpec* spec = SelectedConnection();
    if (!spec) {
        sqlEditor_->HideAutoComplete();
        return;
    }
    const std::string text = sqlEditor_->GetText();
    const size_t offset = CaretOffset();
    const std::string prefix = CompletionPrefix(text, offset);
    const bool afterDot = offset > prefix.size() && text[offset - prefix.size() - 1] == '.';
    // As it is typed: from the second letter, or just after a '.'.
    if (!asked && !afterDot && prefix.size() < 2) {
        sqlEditor_->HideAutoComplete();
        return;
    }
    static const CompletionCatalog kNone;
    const CompletionCatalog* catalog = CompletionCatalogFor(*spec, asked);
    const std::vector<std::string> list = CompletionsAt(EngineOf(*spec), text, offset, catalog ? *catalog : kNone);
    if (list.empty()) sqlEditor_->HideAutoComplete();
    else sqlEditor_->ShowAutoComplete(list);
}

void DbAdminWindow::StopSql() {
    auto runner = runners_.find(sqlConnectionId_);
    if (runner == runners_.end() || !runner->second->IsRunning()) return;
    runner->second->Cancel();
    sqlInfo_->SetText(Tr("Stopping…"));
}

void DbAdminWindow::ApplyOutcome(const std::string& connectionId, const RunOutcome& outcome) {
    // The script may have made or dropped tables: completion reads them again.
    for (auto it = completionCatalogs_.begin(); it != completionCatalogs_.end();)
        it = it->first.rfind(connectionId + "/", 0) == 0 ? completionCatalogs_.erase(it) : std::next(it);
    const ConnectionSpec* spec = store_.Find(connectionId);
    const std::string where = spec ? spec->name : Tr("the connection");   // in place of a name
    statementModel_->Replace(outcome.statements);
    // Show the rows of the last statement that returned any; the failure,
    // if there was one, is on the info line and in the list.
    int show = -1;
    for (int i = static_cast<int>(outcome.statements.size()) - 1; i >= 0 && show < 0; --i) {
        const auto& s = outcome.statements[static_cast<size_t>(i)];
        if (s.returnsRows && s.result.success) show = i;
    }
    ShowStatementRows(show);

    std::string info;
    bool bad = false;
    const size_t n = outcome.statements.size();
    if (!outcome.label.empty()) {
        // An imported file: say what of it stayed.
        const std::string& label = outcome.label;
        const std::string message = OneLine(outcome.result.message);
        if (outcome.cancelled) {
            info = outcome.rolledBack ? TrF("{0}: stopped - nothing of it stayed.", label)
                                      : TrF("{0}: stopped - what ran before stays.", label);
            bad = true;
        } else if (!outcome.result.success) {
            info = outcome.rolledBack ? TrF("{0}: statement {1} failed - nothing of it stayed: {2}", label, n, message)
                                      : TrF("{0}: statement {1} failed - what ran before stays: {2}", label, n, message);
            bad = true;
        } else {
            const long long count = static_cast<long long>(n);
            info = outcome.transaction
                       ? TrF(TrN("{0}: {n} statement on {1}, as one transaction, in {2}. Refresh shows new tables.",
                                 "{0}: {n} statements on {1}, as one transaction, in {2}. Refresh shows new tables.",
                                 count),
                             label, where, Seconds(outcome.seconds))
                       : TrF(TrN("{0}: {n} statement on {1} in {2}. Refresh shows new tables.",
                                 "{0}: {n} statements on {1} in {2}. Refresh shows new tables.", count),
                             label, where, Seconds(outcome.seconds));
        }
    } else if (outcome.cancelled) {
        info = TrF("Stopped after {0}.", Seconds(outcome.seconds));
        bad = true;
    } else if (!outcome.result.success) {
        info = n > 0 ? TrF("Statement {0} failed: {1}", n, OneLine(outcome.result.message))
                     : TrF("Failed: {0}", OneLine(outcome.result.message));
        bad = true;
    } else {
        info = TrF(TrN("{n} statement on {0} in {1}.", "{n} statements on {0} in {1}.", static_cast<long long>(n)), where,
                   Seconds(outcome.seconds));
    }
    UpdateSqlBar();
    sqlInfo_->SetText(info);
    sqlInfo_->SetTooltip(outcome.result.message);
    MessageInk(sqlInfo_, bad);
    if (bad && spec && spec->IsDuckdb() && !spec->duckdbFiles && RefusedOtherFiles(outcome.result.message))
        SetStatus(OtherFilesHint(), true);
}

void DbAdminWindow::ShowStatementRows(int row) {
    shownStatement_ = row;
    sqlResultProxy_->ClearSort();
    sqlResultView_->ClearSortIndicator();
    const UltraDbStatementResult* statement = statementModel_->At(row);
    if (statement && statement->returnsRows) sqlResultModel_->Replace(statement->rows);
    else sqlResultModel_->Clear();
    UpdateExportButtons();
}

void DbAdminWindow::UpdateSqlBar() {
    if (!runButton_) return;
    const ConnectionSpec* spec = SelectedConnection();
    auto running = runners_.find(sqlConnectionId_);
    const bool busy = running != runners_.end() && running->second->IsRunning();
    const std::string noSql = spec ? NoSqlReason(*spec) : std::string();
    const bool runnable = spec && noSql.empty();
    runButton_->SetDisabled(busy || !runnable);
    runStatementButton_->SetDisabled(busy || !runnable);
    explainButton_->SetDisabled(busy || !runnable);
    stopButton_->SetDisabled(!busy);
    importSqlButton_->SetDisabled(busy || !runnable);
    const bool selectedAny = spec != nullptr;
    editButton_->SetDisabled(!selectedAny);
    removeButton_->SetDisabled(!selectedAny);
    sqlInfo_->SetTooltip(std::string());   // a run's outcome sets its own, after this
    if (busy) {
        const ConnectionSpec* on = store_.Find(sqlConnectionId_);
        sqlInfo_->SetText(on ? TrF("Running on {0}…", on->name) : Tr("Running on the connection…"));
        MessageInk(sqlInfo_);
    } else if (spec && !noSql.empty()) {
        sqlInfo_->SetText(noSql);
        sqlInfo_->SetTooltip(noSql);   // longer than the bar has room for
        MessageInk(sqlInfo_);
    } else if (spec) {
        sqlInfo_->SetText(TrF("Runs on {0}", spec->name) + (spec->production ? " - " + Tr("PRODUCTION") : std::string()) +
                          (spec->readOnly ? " (" + Tr("read only") + ")" : std::string()));
        MessageInk(sqlInfo_, spec->production);
    } else {
        sqlInfo_->SetText(Tr("Pick a connection in the tree; the script runs there."));
        MessageInk(sqlInfo_);
    }
    FillHistory();
}

void DbAdminWindow::FillHistory() {
    const ConnectionSpec* spec = SelectedConnection();
    const auto runner = spec ? runners_.find(spec->id) : runners_.end();
    std::vector<std::string> history;
    if (runner != runners_.end()) history = runner->second->History();
    if (history == historyShown_) return;
    historyShown_ = std::move(history);
    historyDropdown_->ClearItems();
    for (const auto& script : historyShown_) historyDropdown_->AddItem(FirstLine(script));
}

} // namespace UltraDBAdmin
