// Apps/UltraDesktop/ui/UltraDesktopTasksWindow.cpp
// The Task Manager window. See the header.
// Version: 0.6.0 - the Memory page sorted by a click on a column's title
// Version: 0.5.0 - the Memory page: the applications by the memory they hold
// Version: 0.4.2 - a row is as high as its buttons need: they were cut at the bottom;
//                  the window no narrower than the row's columns and buttons
// Version: 0.4.1 - Open(over): the Task Manager opens on the desktop's monitor
// Version: 0.4.0 - the colours from the theme in force (the header, the rows, the
//                  badges, the state), again when it changes while the window is open
// Version: 0.3.0 - the display each window is on (the virtual desktop only
//                  where there are several); Show brings an off-screen window
//                  back; Kill task
// Version: 0.2.0 - the window list: a column header; a row has its
//                  application's icon first, its desktop as a number in a
//                  bordered box, "Show" for "Activate"
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasHardwareInfoPanel.h"

#include "UltraDesktopTasksWindow.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasArchiveRun.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasColumnsTreeView.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>
#include <sstream>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {
namespace {

constexpr int kWindowWidth = 900;
constexpr int kWindowHeight = 600;
// The columns, the buttons in the longest language and a readable name: any
// narrower and the last button leaves the row.
constexpr int kMinWindowWidth = 800;
constexpr int kMinWindowHeight = 360;
constexpr unsigned kTimerMs = 500;
constexpr int kListTicks = 4;        // the window list every 2 s
constexpr int kSensorTicks = 6;      // the sensors every 3 s
constexpr int kMemoryTicks = 4;      // the applications' memory every 2 s, while its page is in front

// The window list's columns, shared by the header and the rows.
constexpr int kColumnGap = 8;
constexpr int kIconColumn = 22;
constexpr int kStateColumn = 106;
constexpr int kDesktopColumn = 76;
constexpr int kDisplayColumn = 66;
constexpr int kButtonWidth = 70;
constexpr int kKillWidth = 82;
constexpr int kActionsColumn = kButtonWidth * 2 + kKillWidth + kColumnGap * 2;
// A row holds its buttons whole: what is higher than the room between its
// padding and its border is cut off, not shown over them.
constexpr int kButtonHeight = 26;
constexpr int kRowPadding = 4;       // above and below
constexpr int kRowBorder = 1;
constexpr int kRowHeight = kButtonHeight + 2 * (kRowPadding + kRowBorder);
// The Memory page.
constexpr int kProcessesColumn = 110;
constexpr int kMemoryColumn = 126;
constexpr int kShareColumn = 224;
constexpr int kNameIndex = 0;        // the places of its columns
constexpr int kProcessesIndex = 1;
constexpr int kMemoryIndex = 2;
constexpr int kMemoryIcon = 18;
constexpr int kMemoryRowHeight = 26;
constexpr int kMemoryBarHeight = 10;
constexpr unsigned kShowSettleMs = 350;   // a restored window has its place by then

// The window's colours are the theme's: the header on the raised surface,
// a row in the well (the window in front on the soft accent), muted ink
// for the column names and the state.
const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }

// A state icon in the theme's colours: the grey of its outline becomes the
// muted ink and its blue the accent, so the icon reads on a dark row as on
// a light one. Kept by file and colours; null when the file is not there.
std::shared_ptr<UCImage> StateIcon(const std::string& path) {
    const std::string ink = Roles().inkMuted.ToHexString();
    const std::string accent = Roles().accent.ToHexString();
    static std::map<std::string, std::shared_ptr<UCImage>> made;
    const std::string key = path + ink + accent;
    auto found = made.find(key);
    if (found != made.end()) return found->second;
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) return nullptr;
    std::string svg((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto replaceAll = [&svg](const std::string& from, const std::string& to) {
        for (size_t at = svg.find(from); at != std::string::npos; at = svg.find(from, at + to.size())) {
            svg.replace(at, from.size(), to);
        }
    };
    replaceAll("#555", ink);
    replaceAll("#1f6fd1", accent);
    const std::vector<uint8_t> bytes(svg.begin(), svg.end());
    auto image = UCImage::LoadFromMemory(bytes);
    made[key] = image;
    return image;
}

} // namespace

UltraDesktopTasksWindow::UltraDesktopTasksWindow()
    : iconsDir_(NormalizePath(GetResourcesDir() + "media/icons/desktop/")) {}

UltraDesktopTasksWindow::~UltraDesktopTasksWindow() {
    if (themeHandler_ != 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    if (timer_ != 0) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
    }
}

void UltraDesktopTasksWindow::Open(UltraCanvasWindowBase* over) {
    WindowConfig config;
    config.title = Tr("Task Manager");
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    config.minWidth = kMinWindowWidth;
    config.minHeight = kMinWindowHeight;
    window_ = CreateWindow(config);
    if (!window_) return;
    // On the desktop's monitor, not where the platform puts a new window
    if (over) window_->CenterOnParent(over);
    else window_->CenterOnActiveWindow();
    open_ = true;
    window_->onWindowClosed = [this]() {
        open_ = false;
        if (timer_ != 0) {
            if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
            timer_ = 0;
        }
    };

    auto tabs = CreateTabbedContainer("tmTabs", 0, 0, 0, 0);
    tabs_ = tabs;

    // The Windows page: the column header, then the rows, which scroll
    // under it.
    auto windowsPage = CreateContainer("tmWindowsPage", 0, 0, 0, 0);
    windowsPage->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    auto header = CreateContainer("tmHeader", 0, 0, 0, 28);
    header->layout.SetFlexRow().SetFlexGap(kColumnGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(28));
    header->layoutItem.SetFlexShrink(0.0f);
    header->SetBackgroundColor(Roles().raised);
    header->SetBorderBottom(1, Roles().line);
    header_ = header;
    headerLabels_.clear();
    // Lined up with the rows: the page's padding plus the row's.
    header->SetPadding(4, 8 + 8, 4, 8 + 8);
    auto column = [this, &header](const std::string& id, const std::string& text, int width, bool grow) {
        auto label = CreateLabel(id, 0, 0, width, 20, text);
        label->SetFontWeight(FontWeight::Bold);
        label->SetThemeVariant(LabelVariant::Muted);
        label->SetTextColor(Roles().inkMuted);
        headerLabels_.push_back(label);
        if (grow) {
            label->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        } else {
            label->layoutItem.SetFlexShrink(0.0f);
        }
        header->AddChild(label);
        return label;
    };
    column("tmHeadIcon", "", kIconColumn, false);
    column("tmHeadName", Tr("Window"), 100, true);
    column("tmHeadState", Tr("State"), kStateColumn, false);
    column("tmHeadDisplay", Tr("Display"), kDisplayColumn, false)->SetAlignment(TextAlignment::Center);
    // The virtual desktop only where there is more than one: with one, it
    // is the same for every window and says nothing.
    showDesktops_ = UltraCanvasDesktopShell::GetVirtualDesktopCount() > 1;
    if (showDesktops_) {
        column("tmHeadDesktop", Tr("Desktop"), kDesktopColumn, false)->SetAlignment(TextAlignment::Center);
    }
    column("tmHeadActions", "", kActionsColumn, false);
    windowsPage->AddChild(header);

    windowRows_ = CreateScrollableContainer("tmWindows", 0, 0, 0, 0, true, false);
    windowRows_->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    windowRows_->SetPadding(8);
    windowRows_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    windowsPage->AddChild(windowRows_);
    tabs->AddTab(Tr("Windows"), windowsPage);

    memoryTab_ = UltraCanvasHardwareInfo::IsAvailable() ? tabs->AddTab(Tr("Memory"), BuildMemoryPage()) : -1;
    // Read as the page comes to the front, not at the next tick.
    tabs->onTabChange = [this](int, int) { ReadMemory(); };

    hardware_ = CreateHardwareInfoPanel("tmHardware", 0, 0, 0, 0, HardwareQuery::All);
    tabs->AddTab(Tr("Hardware"), hardware_);

    window_->AddChild(tabs);
    {
        // Sized to the window explicitly and on every resize: a percentage
        // would resolve against nothing at the window level.
        auto fit = [page = tabs.get(), win = window_.get()](int w, int h) {
            page->SetElementAbsolutePosition(Point2Df(0, 0));
            page->SetElementSize(Size2Df(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h))));
            page->InvalidateLayout();
            win->AddDirtyRectangle(Rect2Di(0, 0, w, h));
        };
        int w = 0, h = 0;
        window_->GetWindowSize(w, h);
        fit(w, h);
        window_->onWindowResize = fit;
    }
    RebuildWindowList();
    window_->Show();
    // The look changes while the window is open: the framework re-styles
    // the elements that follow the theme, ApplyLook what this window
    // coloured itself.
    if (themeHandler_ == 0) {
        themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    }

    if (auto* app = UltraCanvasApplication::GetInstance()) {
        timer_ = app->StartTimer(kTimerMs, /*periodic=*/true, [this](TimerId) { OnTimer(); });
    }
}

void UltraDesktopTasksWindow::ApplyLook() {
    if (!open_ || !window_) return;
    if (header_) {
        header_->SetBackgroundColor(Roles().raised);
        header_->SetBorderBottom(1, Roles().line);
    }
    for (auto& label : headerLabels_) {
        if (label) label->SetTextColor(Roles().inkMuted);
    }
    if (memorySummary_) memorySummary_->SetTextColor(Roles().ink);
    if (memoryNote_) memoryNote_->SetTextColor(Roles().inkMuted);
    if (memoryBar_) {
        memoryBar_->SetGaugeColor(Roles().accent);
        memoryBar_->SetTrackColor(Roles().line);
    }
    // The rows take the theme as they are made: made again.
    lastListing_.clear();
    RebuildWindowList();
    window_->RequestRedraw();
}

void UltraDesktopTasksWindow::Raise(UltraCanvasWindowBase* over) {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->MoveToScreenOfWindow(over);
    window_->RaiseAndFocus();
}

void UltraDesktopTasksWindow::OnTimer() {
    if (!open_) return;
    ++ticks_;
    if (ticks_ % kListTicks == 0) RebuildWindowList();
    if (ticks_ % kMemoryTicks == 0) ReadMemory();
    if (ticks_ % kSensorTicks == 0 && hardware_) hardware_->RefreshSensors();
}

// ===== THE MEMORY PAGE =====

// How much of the machine's memory is in use, in words and as a bar, over the
// list of the applications.
std::shared_ptr<UltraCanvasContainer> UltraDesktopTasksWindow::BuildMemoryPage() {
    auto page = CreateContainer("tmMemoryPage", 0, 0, 0, 0);
    page->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(8);

    memorySummary_ = CreateLabel("tmMemorySummary", 0, 0, 0, 22, Tr("Reading..."));
    memorySummary_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(22));
    memorySummary_->SetTextColor(Roles().ink);
    memorySummary_->layoutItem.SetFlexShrink(0.0f);
    page->AddChild(memorySummary_);

    // The framework's progress bar: the gauge as a LinearBar, which at this
    // height is the bar alone.
    memoryBar_ = CreateGaugeDiagramElement("tmMemoryBar", 0, 0, 0, kMemoryBarHeight);
    memoryBar_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kMemoryBarHeight));
    memoryBar_->SetMode(GaugeMode::LinearBar);
    memoryBar_->SetOrientation(GaugeOrientation::Horizontal);
    memoryBar_->SetMinValue(0.0);
    memoryBar_->SetMaxValue(100.0);
    memoryBar_->SetValue(0.0);
    memoryBar_->SetTitle("");
    memoryBar_->SetUnit("");
    memoryBar_->SetGaugeColor(Roles().accent);
    memoryBar_->SetTrackColor(Roles().line);
    memoryBar_->layoutItem.SetFlexShrink(0.0f);
    page->AddChild(memoryBar_);

    memoryList_ = std::make_shared<UltraCanvasColumnsTreeView>("tmMemoryList", 0, 0, 0, 0);
    TreeViewColumn name;
    name.id = "name";
    name.title = Tr("Application");
    name.isTreeColumn = true;
    name.minWidth = 160;
    auto figures = [](const std::string& id, const std::string& title, int width) {
        TreeViewColumn column;
        column.id = id;
        column.title = title;
        column.width = width;
        column.alignment = TextAlignment::Right;
        return column;
    };
    memoryList_->SetColumns({name, figures("processes", Tr("Processes"), kProcessesColumn),
                             figures("memory", Tr("Memory"), kMemoryColumn),
                             figures("share", Tr("Share of memory"), kShareColumn)});
    memoryList_->SetShowColumnHeader(true);
    memoryList_->SetSortIndicator(kMemoryIndex, false);   // the largest first
    memoryList_->onHeaderClicked = [this](int column) { SortMemory(column); };
    memoryShown_ = ApplicationMemoryReading();   // not the one of the last time the window was open
    memoryList_->SetRootVisible(false);
    memoryList_->SetLineStyle(TreeLineStyle::NoLine);   // a flat list
    memoryList_->SetShowExpandButtons(false);
    memoryList_->SetRowHeight(kMemoryRowHeight);
    memoryList_->SetSelectionMode(TreeSelectionMode::Single);
    memoryList_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    page->AddChild(memoryList_);

    memoryNote_ = CreateLabel("tmMemoryNote", 0, 0, 0, 20, "");
    memoryNote_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(20));
    memoryNote_->SetThemeVariant(LabelVariant::Muted);
    memoryNote_->SetTextColor(Roles().inkMuted);
    memoryNote_->layoutItem.SetFlexShrink(0.0f);
    memoryNote_->SetVisible(false);
    page->AddChild(memoryNote_);
    return page;
}

void UltraDesktopTasksWindow::ReadMemory() {
    if (!open_ || memoryReading_ || memoryTab_ < 0 || !tabs_ || tabs_->GetActiveTab() != memoryTab_) return;
    memoryReading_ = true;
    if (!memoryReader_) memoryReader_ = std::make_shared<ApplicationMemoryReader>();
    work_.Run<ApplicationMemoryReading>(
        [reader = memoryReader_, windows = UltraCanvasDesktopShell::ListWindows()]() { return reader->Read(windows); },
        [this](ApplicationMemoryReading reading) {
            memoryReading_ = false;
            if (!open_) return;
            memoryShown_ = std::move(reading);
            ShowMemory();
        });
}

// A name from A, a figure the largest first; the sorted column's title again
// turns the order round.
void UltraDesktopTasksWindow::SortMemory(int column) {
    const bool ascending = column == memoryList_->GetSortIndicatorColumn() ? !memoryList_->GetSortIndicatorAscending()
                                                                           : column == kNameIndex;
    memoryList_->SetSortIndicator(column, ascending);
    if (!memoryShown_.rows.empty()) ShowMemory(/*fromTheTop=*/true);
}

void UltraDesktopTasksWindow::ShowMemory(bool fromTheTop) {
    if (!memoryList_) return;
    // A list at its top stays there, whatever place the selected row gets.
    const auto firstRow = [this]() -> TreeNode* {
        TreeNode* root = memoryList_->GetRootNode();
        return root ? root->FirstChild() : nullptr;
    };
    if (firstRow() == memoryList_->GetNodeAtY(memoryList_->GetColumnStyle().headerHeight + kMemoryRowHeight / 2)) {
        fromTheTop = true;
    }
    ApplicationMemoryReading& reading = memoryShown_;
    const int sorted = memoryList_->GetSortIndicatorColumn();
    SortApplicationMemory(reading.rows,
                          sorted == kNameIndex        ? ApplicationMemoryOrder::Name
                          : sorted == kProcessesIndex ? ApplicationMemoryOrder::Processes
                                                      : ApplicationMemoryOrder::Memory,   // the share is the same
                          memoryList_->GetSortIndicatorAscending());
    const double total = static_cast<double>(reading.memoryTotal);
    memorySummary_->SetText(reading.memoryTotal > 0
                                    ? TrF("Memory: {0} of {1} in use",
                                          UltraLocalisation::FormatFileSize(reading.memoryUsed),
                                          UltraLocalisation::FormatFileSize(reading.memoryTotal))
                                    : Tr("Memory: not known"));
    memoryBar_->SetValue(total > 0 ? 100.0 * static_cast<double>(reading.memoryUsed) / total : 0.0);

    std::string selected;
    if (const TreeNode* node = memoryList_->GetFirstSelectedNode()) selected = node->data.nodeId;
    static const std::string genericIcon = NormalizePath(GetResourcesDir() + "media/icons/menu/application.svg");
    {
        // The rows change places from reading to reading: a view scrolled
        // down stays where it is.
        TreeRebuildScope keepTheView(*memoryList_);
        TreeNode* root = memoryList_->SetRootNode(TreeNodeData("tmMemoryRoot", ""));
        for (const ApplicationMemoryRow& row : reading.rows) {
            TreeNodeData data(row.id, row.name);
            data.leftIcon = TreeNodeIcon(row.iconFile.empty() ? genericIcon : row.iconFile, kMemoryIcon, kMemoryIcon);
            data.leftIcon.drawnInTextColor = row.iconFile.empty();   // a black outline
            data.tooltip = row.program;
            data.SetCell("processes", UltraLocalisation::FormatInteger(row.processes));
            data.SetCell("memory", UltraLocalisation::FormatFileSize(row.memoryBytes, 1));
            data.SetCell("share", total > 0 ? UltraLocalisation::FormatPercent(static_cast<double>(row.memoryBytes) / total, 1)
                                            : std::string());
            TreeNode* node = memoryList_->AddNode("tmMemoryRoot", data);
            if (node && !selected.empty() && row.id == selected) memoryList_->SelectNode(node);
        }
        if (root) root->Expand();
    }
    if (fromTheTop) memoryList_->ScrollTo(firstRow());

    const bool unreadable = reading.unreadableProcesses > 0;
    if (unreadable) {
        memoryNote_->SetText(TrF("Processes whose memory the system does not show: {0}",
                                 UltraLocalisation::FormatInteger(reading.unreadableProcesses)));
    }
    if (memoryNote_->IsVisible() != unreadable) {
        memoryNote_->SetVisible(unreadable);
        if (auto* page = memoryNote_->GetParentContainer()) page->InvalidateLayout();
    }
}

// The windows of other programs: not the desktop's own (this window, its
// dialogs, the panels and the Sticker board), and not what keeps out of
// taskbars.
bool UltraDesktopTasksWindow::Listed(const DesktopWindowInfo& w) {
    if (w.skipTaskbar || w.appClass == "UltraDesktop") return false;
    return w.processId <= 0 || static_cast<uint64_t>(w.processId) != CurrentProcessId();
}

// A number in a bordered box, centred in its column.
std::shared_ptr<UltraCanvasContainer> UltraDesktopTasksWindow::BadgeCell(const std::string& id, int width,
                                                                       const std::string& text,
                                                                       const std::string& tooltip) {
    auto badge = CreateLabel(id, 0, 0, text.size() > 2 ? 34 : 24, 24, text);
    badge->SetAlignment(TextAlignment::Center);
    badge->SetBorders(1, Roles().lineStrong, 4);
    badge->SetBackgroundColor(Roles().well);
    badge->SetTextColor(Roles().ink);
    badge->SetTooltip(tooltip);
    auto cell = CreateContainer(id + "Cell", 0, 0, width, 26);
    cell->layout.SetFlexRow()
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
        .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    cell->layoutItem.SetFlexShrink(0.0f);
    cell->AddChild(badge);
    return cell;
}

// To the front, then - once a restored window has its place - onto a
// display if it is off every one.
void UltraDesktopTasksWindow::ShowAndBringOnScreen(uint64_t id) {
    UltraCanvasDesktopShell::ActivateWindow(id);
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        app->StartTimer(kShowSettleMs, false, [id](TimerId) { UltraCanvasDesktopShell::BringWindowOnScreen(id); });
    } else {
        UltraCanvasDesktopShell::BringWindowOnScreen(id);
    }
}

void UltraDesktopTasksWindow::KillTask(uint64_t id, const std::string& title) {
    UltraCanvasAlert::Confirm(
        TrF("End \"{0}\" at once?\n\nThe program is not asked to close: anything unsaved in it is lost. "
            "Use Close to let it save first.", title),
        Tr("Kill task"),
        [this, id](bool confirmed) {
            if (!confirmed) return;
            std::string error;
            if (!UltraCanvasDesktopShell::KillWindowProcess(id, &error)) {
                UltraCanvasAlert::Error(TrF("The program was not ended: {0}", error), Tr("Kill task"), nullptr, window_.get());
                return;
            }
            lastListing_.clear();   // read the list again at the next tick
        },
        window_.get());
}

void UltraDesktopTasksWindow::RebuildWindowList() {
    if (!windowRows_) return;
    const auto windows = UltraCanvasDesktopShell::ListWindows();

    // Which display each window is on: the one holding its centre, numbered
    // as ListScreens orders them (the primary first, then left to right); 0
    // for a window off every display.
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    const int screenCount = static_cast<int>(screens.size());
    std::map<uint64_t, int> displays;
    for (const DesktopWindowInfo& w : windows) {
        if (!Listed(w)) continue;
        int x = 0, y = 0, width = 0, height = 0;
        int display = 0;
        if (UltraCanvasDesktopShell::GetWindowBounds(w.id, x, y, width, height)) {
            const int cx = x + width / 2, cy = y + height / 2;
            for (int i = 0; i < screenCount; ++i) {
                const DesktopScreenInfo& s = screens[static_cast<size_t>(i)];
                if (cx >= s.x && cx < s.x + s.width && cy >= s.y && cy < s.y + s.height) {
                    // The system's own number where it has one (Windows),
                    // else the place in ListScreens' order.
                    display = s.number > 0 ? s.number : i + 1;
                    break;
                }
            }
        }
        displays[w.id] = display;
    }

    // Rebuild only when the list changed: rows are buttons the user may be
    // about to click.
    std::ostringstream signature;
    for (const DesktopWindowInfo& w : windows) {
        if (!Listed(w)) continue;
        signature << w.id << '|' << w.title << '|' << w.active << '|' << w.minimized << '|' << w.maximized << '|'
                  << w.virtualDesktop
                  << '|' << w.iconFile << '|' << displays[w.id] << '\n';
    }
    if (signature.str() == lastListing_) return;
    lastListing_ = signature.str();

    windowRows_->ClearChildren();
    int shown = 0;
    for (const DesktopWindowInfo& w : windows) {
        if (!Listed(w)) continue;
        auto row = CreateContainer("tmRow" + std::to_string(w.id), 0, 0, 0, kRowHeight);
        row->layout.SetFlexRow().SetFlexGap(kColumnGap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kRowHeight));
        row->layoutItem.SetFlexShrink(0.0f);
        // The well with a hairline, so a row stands out from the ground in
        // either look; the window in front on the soft accent.
        row->SetBackgroundColor(w.active ? Roles().accentSoft : Roles().well);
        row->SetBorders(kRowBorder, w.active ? Roles().accent : Roles().line, 6);
        row->SetPadding(kRowPadding, 8);

        const std::string key = std::to_string(w.id);

        // The application's own icon, in its own colours; its first letter
        // in a box where it has none.
        if (!w.iconFile.empty()) {
            auto icon = CreateImageElement("tmIcon" + key, 0, 0, kIconColumn, kIconColumn);
            icon->LoadFromFile(w.iconFile);
            icon->SetFitMode(ImageFitMode::Contain);
            icon->layoutItem.SetFlexShrink(0.0f);
            row->AddChild(icon);
        } else {
            const std::string& source = !w.appClass.empty() ? w.appClass : w.title;
            std::string letter = source.empty() ? "?" : source.substr(0, 1);
            std::transform(letter.begin(), letter.end(), letter.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            auto icon = CreateLabel("tmIcon" + key, 0, 0, kIconColumn, kIconColumn, letter);
            icon->SetAlignment(TextAlignment::Center);
            icon->SetFontWeight(FontWeight::Bold);
            icon->SetBackgroundColor(Roles().raised);
            icon->SetTextColor(Roles().ink);
            icon->SetBorders(0, Colors::Transparent, 4);
            icon->layoutItem.SetFlexShrink(0.0f);
            row->AddChild(icon);
        }

        auto name = CreateLabel("tmName" + key, (w.title.empty() ? w.appClass : w.title));
        name->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        name->SetTooltip(w.appClass + (w.processId > 0 ? " (pid " + std::to_string(w.processId) + ")" : ""));
        row->AddChild(name);

        // The state as an icon and a word: minimized, maximized or open,
        // in blue for the window in front.
        const std::string stateIcon = w.minimized ? "window-minimized.svg"
                                      : w.maximized ? (w.active ? "window-maximized-active.svg" : "window-maximized.svg")
                                                    : (w.active ? "window-normal-active.svg" : "window-normal.svg");
        const std::string stateWord = w.minimized ? Tr("minimized") : w.maximized ? Tr("maximized") : TrC("window state", "open");
        auto stateCell = CreateContainer("tmStateCell" + key, 0, 0, kStateColumn, 24);
        stateCell->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        stateCell->layoutItem.SetFlexShrink(0.0f);
        auto stateImage = CreateImageElement("tmStateIcon" + key, 0, 0, 18, 18);
        if (auto themed = StateIcon(iconsDir_ + stateIcon)) stateImage->LoadFromImage(themed);
        else stateImage->LoadFromFile(iconsDir_ + stateIcon);
        stateImage->SetFitMode(ImageFitMode::Contain);
        stateImage->layoutItem.SetFlexShrink(0.0f);
        stateCell->AddChild(stateImage);
        auto state = CreateLabel("tmState" + key, 0, 0, kStateColumn - 24, 22, stateWord);
        state->SetTextColor(w.active ? Roles().accent : Roles().inkMuted);
        stateCell->AddChild(state);
        stateCell->SetTooltip(w.active ? (w.minimized ? Tr("Minimized, in front")
                                          : w.maximized ? Tr("Maximized, in front") : Tr("Open, in front"))
                                       : (w.minimized ? Tr("Minimized")
                                          : w.maximized ? Tr("Maximized") : TrC("window state", "Open")));
        row->AddChild(stateCell);

        // The display (monitor) the window is on, and - where there are
        // several - its virtual desktop, each as a number in a bordered box.
        const int display = displays[w.id];
        row->AddChild(BadgeCell("tmDisplay" + key, kDisplayColumn, display > 0 ? std::to_string(display) : "?",
                                display > 0 ? TrF("On display {0} of {1}", std::to_string(display),
                                                  std::to_string(screenCount))
                                            : Tr("Not on any display - Show brings it back")));
        if (showDesktops_) {
            const bool everywhere = w.virtualDesktop < 0;
            row->AddChild(BadgeCell("tmDesktop" + key, kDesktopColumn,
                                    everywhere ? Tr("all") : std::to_string(w.virtualDesktop + 1),
                                    everywhere ? Tr("On every virtual desktop")
                                               : TrF("On virtual desktop {0}", std::to_string(w.virtualDesktop + 1))));
        }

        const uint64_t id = w.id;
        auto show = CreateButton("tmShow" + key, 0, 0, kButtonWidth, kButtonHeight, Tr("Show"));
        show->SetTooltip(Tr("Bring the window to the front - onto a display if it is off every one"));
        show->onClick = [id]() { ShowAndBringOnScreen(id); };
        row->AddChild(show);
        auto close = CreateButton("tmClose" + key, 0, 0, kButtonWidth, kButtonHeight, Tr("Close"));
        close->SetTooltip(Tr("Bring the window to the front and ask the program to close it - it may ask to save first"));
        close->onClick = [id]() { UltraCanvasDesktopShell::CloseWindow(id); };
        row->AddChild(close);
        auto kill = CreateButton("tmKill" + key, 0, 0, kKillWidth, kButtonHeight, Tr("Kill task"));
        kill->SetTooltip(Tr("End the program at once, without asking it - unsaved work is lost"));
        const std::string title = w.title.empty() ? w.appClass : w.title;
        kill->onClick = [this, id, title]() { KillTask(id, title); };
        row->AddChild(kill);

        windowRows_->AddChild(row);
        ++shown;
    }
    if (shown == 0) {
        auto none = CreateLabel("tmNone", UltraCanvasDesktopShell::IsAvailable()
                ? Tr("No application windows are open.") : Tr("The window list is not available on this platform."));
        none->SetThemeVariant(LabelVariant::Muted);
        none->SetTextColor(Roles().inkMuted);
        windowRows_->AddChild(none);
    }
    windowRows_->InvalidateLayout();
    windowRows_->RequestRedraw();
}

} // namespace UltraDesktop
