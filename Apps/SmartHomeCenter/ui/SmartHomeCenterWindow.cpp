// Apps/SmartHomeCenter/ui/SmartHomeCenterWindow.cpp
// Version: 0.4.2 - the Home page is named by a text of its own (page): the standard set's "Home" is the home
//   folder in several languages (ru "Домашняя папка", ar, cs, pl, th, uk, vi, zh-Hans)
// Version: 0.4.1 - the window opens no larger than the screen it is on (it was 1360 x 860 on any screen,
//                  the inspector past the edge of a 1280 x 800 one); the stats and the scene buttons
//                  wrap where a line has no room for them
// Version: 0.4.0 - type sizes from the theme (Type), its words through Tr; labels as tall as their text,
//                  the date in the reader's language
// Version: 0.3.0 - a dark look: the window, its sidebar, tiles, stats, inspector, charts and tables take the
//                  colours of the look in force (SmartHomeCenterStyle.h) and again when it changes
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterWindow.h"

#include "ISmartHomeProtocol.h"   // IMatterProtocol, CreateSmartHomeProtocol: adding a Matter device
// The module's widgets before anything that pulls in X11 (its `None` macro).
#include "UltraCanvasSmartHomeAdvancedWidgets.h"
#include "SmartHomeCenterDemo.h"   // the demo scenes' ids
#include "SmartHomeCenterStyle.h"
#include "SmartHomeCenterControls.h"
#include "UltraCanvasFormLayout.h"

#include "Plugins/Charts/UltraCanvasSpecificChartElements.h"
#include "Plugins/Diagrams/UltraCanvasNodeDiagram.h"   // the network map's ground and legend
#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>

// SMARTHOMECENTER_VERSION comes from the build alone: CMake reads the first
// line of Docs/SmartHomeCenter/CHANGELOG.md (cmake/UltraCanvasVersion.cmake)
// and passes it as a compile definition. No fallback here, so a build that
// lost it fails instead of reporting a wrong number.
#ifndef SMARTHOMECENTER_VERSION
#error "SMARTHOMECENTER_VERSION is not defined: build through CMake, which reads it from Docs/SmartHomeCenter/CHANGELOG.md"
#endif

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

namespace {

constexpr float kSidebarWidth = 236.0f;
constexpr float kInspectorWidth = 330.0f;
constexpr float kTileWidth = 206.0f;
constexpr float kTileHeight = 118.0f;
constexpr unsigned kUiTimerMs = 250;
constexpr size_t kActivityLimit = 500;

std::string TodayText() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    // The weekday and date in the reader's language and order.
    return UltraLocalisation::FormatDate(local, UltraLocalisation::DateStyle::Full);
}

std::string Greeting() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    if (local.tm_hour < 5) return Tr("Good night");
    if (local.tm_hour < 12) return Tr("Good morning");
    if (local.tm_hour < 18) return Tr("Good afternoon");
    return Tr("Good evening");
}

// A page's name, as the navigation and the page's title show it.
std::string PageName(Page page) {
    switch (page) {
        case Page::Home: return TrC("page", "Home");
        case Page::Rooms: return Tr("Rooms");
        case Page::Devices: return Tr("Devices");
        case Page::Scenes: return Tr("Scenes");
        case Page::Energy: return Tr("Energy");
        case Page::Network: return Tr("Network");
        case Page::Activity: return Tr("Activity");
        case Page::Settings: return Tr("Settings");
        case Page::Device: return Tr("Device");
        case Page::FirstRun: return Tr("Getting started");
    }
    return TrC("page", "Home");
}

// The demo panel's amber and the alarm banner's red, turned for a dark look.
Color DemoFill()   { return Turned(Color(255, 248, 235)); }
Color DemoEdge()   { return Turned(Color(247, 214, 150)); }
Color DemoHover()  { return Turned(Color(255, 241, 214)); }
Color DemoInk()    { return Turned(Color(122, 86, 20)); }
Color AlertFill()  { return kAlarm.Soft(); }
Color AlertEdge()  { return kAlarm.Edge(); }
Color AlertInk()   { return Turned(Color(160, 30, 36)); }

// The header's "Add device": the accent, its plus in the text's colour.
void StyleAddButton(const std::shared_ptr<UltraCanvasButton>& button) {
    UltraCanvasThemeFollow::Style(button, "kind", [](UltraCanvasButton& b, const UltraCanvasTheme&) {
        b.SetIconMaskColor(Palette::OnAccent());
        b.SetColors(Palette::Accent(), Palette::AccentHover(), Palette::AccentPressed(), Palette::AccentFaded());
        b.SetTextColors(Palette::OnAccent());
        b.SetBorder(0, Colors::Transparent);
    });
}

// Seconds on a clock that only goes forward, for "how long ago".
int64_t SteadySeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

// ===== TABLE MODELS =====

class DevicesTableModel : public IListModel {
public:
    void Set(std::vector<DeviceView> views) { rows = std::move(views); NotifyDataChanged(); }
    const DeviceView* At(int row) const { return row >= 0 && row < static_cast<int>(rows.size()) ? &rows[row] : nullptr; }

    int GetRowCount() const override { return static_cast<int>(rows.size()); }
    int GetColumnCount() const override { return 8; }
    ListColumnDef GetColumnDef(int column) const override {
        // Built at each call, in the language in force.
        const ListColumnDef columns[] = {
            {Tr("Name"), 190}, {Tr("Room"), 120}, {Tr("Type"), 160}, {Tr("State"), 210},
            {Tr("Battery"), 74, TextAlignment::Right}, {TrC("reading", "Power"), 80, TextAlignment::Right},
            {Tr("Protocol"), 96}, {Tr("Last seen"), 100}};
        return columns[std::clamp(column, 0, 7)];
    }
    ListDataValue GetData(const ListIndex& index, ListDataRole role) const override {
        const DeviceView* v = At(index.row);
        if (!v) return {};
        if (role == ListDataRole::SortRole) {
            if (index.column == 4) return v->battery;
            if (index.column == 5) return v->power;
            if (index.column == 7) return static_cast<int>(v->info.LastSeen / 1000);
            return {};
        }
        if (role != ListDataRole::DisplayRole) return {};
        switch (index.column) {
            case 0: return v->info.Name;
            case 1: return RoomText(v->info.Room);
            case 2: return v->typeName;
            case 3: return v->value.empty() ? v->state : v->value + " · " + v->state;
            case 4: return v->battery >= 0 ? FormatPercent(v->battery) : Tr("mains");
            case 5: return v->metered ? FormatPower(v->power) : std::string(kNoValue);
            case 6: return ProtocolTypeToString(v->info.Protocol);
            case 7: return AgoText(v->info.LastSeen);
            default: return {};
        }
    }
    bool SetData(const ListIndex&, ListDataRole, const ListDataValue&) override { return false; }

private:
    std::vector<DeviceView> rows;
};

class ActivityTableModel : public IListModel {
public:
    explicit ActivityTableModel(const std::deque<ActivityEntry>& source) : entries(source) {}
    void Changed() { NotifyDataChanged(); }

    int GetRowCount() const override { return static_cast<int>(entries.size()); }
    int GetColumnCount() const override { return 4; }
    ListColumnDef GetColumnDef(int column) const override {
        const ListColumnDef columns[] = {{Tr("Time"), 104}, {Tr("Device"), 220}, {Tr("Room"), 140}, {Tr("What happened"), 560}};
        return columns[std::clamp(column, 0, 3)];
    }
    ListDataValue GetData(const ListIndex& index, ListDataRole role) const override {
        if (index.row < 0 || index.row >= static_cast<int>(entries.size())) return {};
        const ActivityEntry& e = entries[static_cast<size_t>(index.row)];
        if (role != ListDataRole::DisplayRole) return {};
        switch (index.column) {
            case 0: return ClockText(e.time);
            case 1: return e.deviceName;
            case 2: return e.room;
            case 3: return e.alert ? "⚠ " + e.text : e.text;
            default: return {};
        }
    }
    bool SetData(const ListIndex&, ListDataRole, const ListDataValue&) override { return false; }

private:
    const std::deque<ActivityEntry>& entries;
};

// ===== LIFECYCLE =====

SmartHomeCenterWindow::SmartHomeCenterWindow() = default;

SmartHomeCenterWindow::~SmartHomeCenterWindow() {
    // The API outlives the window: stop it calling into us first.
    if (listenerId_ != 0) SmartHomeAPI::Instance().RemoveListener(listenerId_);
    if (uiTimer_ != 0) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(uiTimer_);
    }
    // A Matter device being added notes its outcome here; it gives up within
    // its own time limit.
    if (commissionThread_.joinable()) commissionThread_.join();
    // So does a reading of the mesh: each router answers or times out.
    if (radioLinksThread_.joinable()) radioLinksThread_.join();
}

bool SmartHomeCenterWindow::Initialize(bool demoHome, bool firstRun) {
    demoHome_ = demoHome;
    iconsDir_ = NormalizePath(GetResourcesDir() + "media/icons/smarthome/");
    inspectorControls_ = std::make_unique<DeviceControls>("shcInsp", iconsDir_, demoHome_);
    roomsPage_ = std::make_unique<RoomsPage>(*this);
    devicePage_ = std::make_unique<DevicePage>(*this);
    scenesPage_ = std::make_unique<ScenesPage>(*this);
    settingsPage_ = std::make_unique<SettingsPage>(*this);
    firstRunPage_ = std::make_unique<FirstRunPage>(*this);

    WindowConfig config;
    config.title = std::string("SmartHome Center ") + SMARTHOMECENTER_VERSION;
    config.width = 1360;
    config.height = 860;
    config.minWidth = 1000;
    config.minHeight = 680;   // the navigation and the demo panel, one above the other
    config.backgroundColor = Palette::Canvas();
    window_ = CreateWindow(config);
    if (!window_) return false;
    FitToScreen(config);

    root_ = Row("shcRoot", 0, CSSLayout::AlignItems::Stretch);
    Fill(window_, Palette::Canvas);
    Fill(root_, Palette::Canvas);

    auto sidebar = BuildSidebar();
    root_->AddChild(sidebar);
    Fixed(sidebar, kSidebarWidth, -1);
    sidebar->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    content_ = Column("shcContent", 18);
    content_->SetPadding(24, 28, 24, 28);
    root_->AddChild(content_);
    Grow(content_);

    auto header = BuildHeader();
    content_->AddChild(header);
    Fixed(header, -1, 52);
    header->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    pages_[Page::Home] = BuildHomePage();
    pages_[Page::Rooms] = roomsPage_->Build();
    pages_[Page::Devices] = BuildDevicesPage();
    pages_[Page::Scenes] = scenesPage_->Build();
    pages_[Page::Energy] = BuildEnergyPage();
    pages_[Page::Network] = BuildNetworkPage();
    pages_[Page::Activity] = BuildActivityPage();
    pages_[Page::Settings] = settingsPage_->Build();
    pages_[Page::Device] = devicePage_->Build();
    pages_[Page::FirstRun] = firstRunPage_->Build();
    for (auto& [page, container] : pages_) {
        content_->AddChild(container);
        Grow(container);
    }

    window_->AddChild(root_);
    LayoutForSize(static_cast<float>(config.width), static_cast<float>(config.height));
    window_->onWindowResize = [this](int width, int height) {
        LayoutForSize(static_cast<float>(width), static_cast<float>(height));
    };

    ConnectApi();
    ShowPage(Page::Home);
    ReloadAll();
    if (firstRun) {
        firstRunPage_->Start();
        ShowPage(Page::FirstRun);
    }
    Log("SmartHome Center", "", demoHome_ ? Tr("Opened the demo home - every device here is simulated")
                                          : Tr("Opened the home"), false);
    // Phones that say who is home, when they did when the window last closed.
    const std::string phones = SettingsPage::RestorePhones();
    if (!phones.empty()) Log(Tr("Presence"), "", TrF("Phones cannot say who is home: {0}", phones), true);

    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        uiTimer_ = app->StartTimer(kUiTimerMs, /*periodic=*/true, [this](TimerId) { OnTimer(); });
    }
    return true;
}

void SmartHomeCenterWindow::Show() {
    if (window_) window_->Show();
}

void SmartHomeCenterWindow::FitToScreen(WindowConfig& config) {
    // 1360 x 860 is the design's size; a smaller screen (a 1280 x 800
    // laptop) had the window run past its edge, the inspector with it. The
    // window takes at most the screen it is on, less a margin for the
    // taskbar or dock and the title bar, and no less than its least size.
    int x = 0, y = 0, width = 0, height = 0;
    window_->GetScreenBounds(x, y, width, height);
    if (width <= 0 || height <= 0) return;
    // In the window's own units: the bounds are physical pixels on Windows
    // and X11 (the window's size is not, on a scaled display), points on
    // macOS, which the window's size is in too.
#ifndef __APPLE__
    const int screenWidth = window_->PhysicalToLogical(width);
    const int screenHeight = window_->PhysicalToLogical(height);
#else
    const int screenWidth = width;
    const int screenHeight = height;
#endif
    const int fitWidth = std::max(config.minWidth, std::min(config.width, screenWidth - 40));
    const int fitHeight = std::max(config.minHeight, std::min(config.height, screenHeight - 90));
    if (fitWidth == config.width && fitHeight == config.height) return;
    config.width = fitWidth;
    config.height = fitHeight;
    window_->SetWindowSize(fitWidth, fitHeight);
    // Centred on that screen, where the position is in its units again.
#ifndef __APPLE__
    const int physicalWidth = window_->LogicalToPhysical(fitWidth);
    const int physicalHeight = window_->LogicalToPhysical(fitHeight);
#else
    const int physicalWidth = fitWidth;
    const int physicalHeight = fitHeight;
#endif
    window_->SetWindowPosition(x + std::max(0, (width - physicalWidth) / 2),
                               y + std::max(0, (height - physicalHeight) / 2 - 20));
}

void SmartHomeCenterWindow::LayoutForSize(float width, float height) {
    if (!root_) return;
    // SetElementSize, not SetBounds: the layout engine sizes from the CSS
    // dimensions, so a bounds-only change is overwritten on the next pass.
    root_->SetElementAbsolutePosition(Point2Df(0, 0));
    root_->SetElementSize(Size2Df(std::max(800.0f, width), std::max(500.0f, height)));
    // The Home page's four stats: abreast while each gets 150 at least, two
    // and two in a narrower window (1280 x 800 leaves the middle ~580).
    const float middle = width - kSidebarWidth - 56.0f - kInspectorWidth - 36.0f;
    const bool abreast = middle >= 4 * 150.0f + 3 * 14.0f;
    for (Stat* stat : {&climateStat_, &lightsStat_, &securityStat_, &powerStat_}) {
        if (!stat->card) continue;
        // In pixels: a percentage basis is not resolved while the row's
        // height is measured, which dropped the second line.
        stat->card->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(abreast ? 0.0f : std::max(150.0f, middle / 2 - 30.0f)));
    }
    root_->InvalidateLayout();
    if (window_) window_->AddDirtyRectangle(Rect2Di(0, 0, static_cast<int>(width), static_cast<int>(height)));
}

// ===== SIDEBAR =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildSidebar() {
    auto side = Column("shcSidebar", 4);
    Fill(side, Palette::Surface);
    UltraCanvasThemeFollow::Style(side, "frame", [](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorderRight(1.0f, Palette::Border());
    });
    side->SetPadding(22, 16, 18, 16);

    // Brand
    auto brand = Row("shcBrand", 12);
    Fixed(brand, -1, -1);
    auto logo = CreateImageElement("shcLogo", 36, 36);
    logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/appicon/SmartHomeCenter.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    Fixed(logo, 36, 36);
    brand->AddChild(logo);
    auto names = Column("shcBrandNames", 0);
    // The program's name, in two lines: a proper name, not translated.
    names->AddChild(Text("shcBrandName", "SmartHome", Type::Heading, Palette::Ink, true));
    names->AddChild(Text("shcBrandSub", "Center", Type::Caption, Palette::Muted, false));
    Fixed(names, -1, -1);
    brand->AddChild(names);
    side->AddChild(brand);

    auto gap = CreateContainer("shcBrandGap");
    Fixed(gap, -1, 18);
    side->AddChild(gap);
    side->AddChild(Text("shcNavCaption", Tr("MENU"), Type::Small, Palette::Faint, true));

    // `id` names the button; `text` is what a person reads.
    const struct { Page page; const char* id; std::string text; const char* icon; } items[] = {
        {Page::Home, "Home", PageName(Page::Home), "home"},
        {Page::Rooms, "Rooms", PageName(Page::Rooms), "rooms"},
        {Page::Devices, "Devices", PageName(Page::Devices), "devices"},
        {Page::Scenes, "Scenes", PageName(Page::Scenes), "scenes"},
        {Page::Energy, "Energy", PageName(Page::Energy), "energy"},
        {Page::Network, "Network", PageName(Page::Network), "gateway"},
        {Page::Activity, "Activity", PageName(Page::Activity), "activity"},
        {Page::Settings, "Settings", PageName(Page::Settings), "settings"},
    };
    for (const auto& item : items) {
        auto button = CreateButton(std::string("shcNav") + item.id, 0, 0, 200, 40, item.text);
        button->SetIcon(iconsDir_ + item.icon + ".svg");
        button->SetIconSize(20, 20);
        button->SetIconPosition(ButtonIconPosition::Left);
        button->SetIconSpacing(12);
        button->SetTextAlign(TextAlignment::Left);
        FollowType(button, Type::Body);
        button->SetCornerRadius(10);
        button->SetBorder(0, Colors::Transparent);
        button->SetPadding(0, 14);
        Fixed(button, -1, 40);
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        const Page page = item.page;
        button->SetOnClick([this, page]() { ShowPage(page); });
        navButtons_[page] = button;
        side->AddChild(button);
    }

    side->AddChild(Spacer("shcSideSpacer"));

    if (demoHome_) {
        auto demo = BuildDemoPanel();
        side->AddChild(demo);
        Fixed(demo, -1, -1);
        demo->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    }

    auto about = CreateButton("shcAbout", 0, 0, 200, 34, Tr("About SmartHome Center"));
    FollowType(about, Type::Caption);
    UltraCanvasThemeFollow::Style(about, "kind", [](UltraCanvasButton& b, const UltraCanvasTheme&) {
        b.SetTextColors(Palette::Muted(), Palette::Ink());
        b.SetColors(Colors::Transparent, Palette::Hover());
        b.SetBorder(0, Colors::Transparent);
    });
    about->SetCornerRadius(8);
    about->SetOnClick([this]() { ShowAbout(); });
    Fixed(about, -1, 34);
    about->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    side->AddChild(about);
    return side;
}

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildDemoPanel() {
    // The demo home says so, everywhere a person looks for the radio: here,
    // in each device's details and in the log. Its buttons stage the outside
    // world through ordinary SmartHomeAPI commands.
    auto panel = Column("shcDemo", 8);
    Fill(panel, DemoFill);
    Frame(panel, 1.0f, DemoEdge, 12.0f);
    panel->SetPadding(12);
    // As tall as what is in it, at the size the theme gives its texts.
    panel->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());

    auto badge = CreateBadge("shcDemoBadge", 0, 0, Tr("DEMO HOME"), BadgeVariant::Warning);
    Fixed(badge, -1, 20);
    badge->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    panel->AddChild(badge);
    panel->AddChild(Paragraph("shcDemoNote", Tr("Simulated devices - nothing here controls real hardware."), Type::Caption, DemoInk));

    auto stage = [this](const std::string& name, const std::string& command, const std::string& what) {
        const std::string id = FindDemoDevice(name);
        if (id.empty()) return;
        SmartHomeAPI::Instance().SendCommand({id, command, {}});
        Log(SmartHomeAPI::Instance().GetDevice(id).Name, "", what,
            command == "simulateTrigger" && name.find("leak") != std::string::npos);
        SelectDevice(id);
    };
    // `device` is the demo home's English name, found in any language.
    const struct { const char* id; std::string text; const char* device; const char* command; std::string what; } actions[] = {
        {"shcDemoMotion", Tr("Motion in the hallway"), "Hallway motion", "simulateTrigger", Tr("Simulated: someone walks through")},
        {"shcDemoDoor", Tr("Open the patio door"), "Patio door", "simulateTrigger", Tr("Simulated: the patio door opens")},
        {"shcDemoLeak", Tr("Water under the sink"), "Under-sink leak sensor", "simulateTrigger", Tr("Simulated: water under the sink")},
    };
    for (const auto& a : actions) {
        auto button = CreateButton(a.id, 0, 0, 180, 32, a.text);
        FollowType(button, Type::Caption);
        button->SetCornerRadius(8);
        UltraCanvasThemeFollow::Style(button, "kind", [](UltraCanvasButton& b, const UltraCanvasTheme&) {
            b.SetColors(Palette::Surface(), DemoHover());
            b.SetTextColors(DemoInk());
            b.SetBorder(1, DemoEdge());
        });
        Fixed(button, -1, 32);
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        const std::string device = a.device, command = a.command, what = a.what;
        button->SetOnClick([stage, device, command, what]() { stage(device, command, what); });
        panel->AddChild(button);
    }
    return panel;
}

// ===== HEADER =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildHeader() {
    auto header = Row("shcHeader", 12);
    auto titles = Column("shcTitles", 2);
    pageTitle_ = Text("shcPageTitle", PageName(Page::Home), Type::Title, Palette::Ink, true);
    pageSubtitle_ = Text("shcPageSubtitle", "", Type::Body, Palette::Muted, false);
    titles->AddChild(pageTitle_);
    titles->AddChild(pageSubtitle_);
    Grow(titles);
    header->AddChild(titles);

    addButton_ = CreateButton("shcAdd", 0, 0, 150, 40, Tr("Add device"));
    addButton_->SetIcon(iconsDir_ + "plus.svg");
    addButton_->SetIconSize(18, 18);
    addButton_->SetIconSpacing(8);
    FollowType(addButton_, Type::Body);
    addButton_->SetCornerRadius(10);
    addButton_->SetPadding(0, 18);
    StyleAddButton(addButton_);
    addButton_->SetOnClick([this]() { AddDevice(); });
    Fixed(addButton_, -1, 40);   // as wide as its text in the reader's language
    header->AddChild(addButton_);
    return header;
}

// ===== HOME =====

SmartHomeCenterWindow::Stat SmartHomeCenterWindow::MakeStat(const std::string& id, const std::string& caption,
                                                            const std::string& icon) {
    // The icon and caption share the top line, so the figure below gets the
    // card's whole width: four of these share a row beside the inspector.
    Stat stat;
    stat.card = Column(id, 4);
    Card(stat.card, 14);
    stat.card->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    Grow(stat.card);
    // Abreast where there is room; the row wraps where there is not (the
    // Home page's four are set two and two then, in LayoutForSize).
    stat.card->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(170));
    stat.card->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Auto);

    auto top = Row(id + "Top", 8);
    Fixed(top, -1, 28);
    top->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    stat.badge = Row(id + "Badge", 0);
    stat.badge->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    stat.badge->SetBorderRadius(8);
    Fixed(stat.badge, 28, 28);
    stat.icon = CreateImageElement(id + "Icon", 16, 16);
    stat.icon->LoadFromFile(iconsDir_ + icon + ".svg");
    stat.icon->SetFitMode(ImageFitMode::Contain);
    Fixed(stat.icon, 16, 16);
    stat.badge->AddChild(stat.icon);
    top->AddChild(stat.badge);
    auto captionLabel = Text(id + "Caption", caption, Type::Caption, Palette::Muted, false);
    Grow(captionLabel);
    captionLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    top->AddChild(captionLabel);
    stat.card->AddChild(top);

    // Both wrap rather than cut off: "Alle verriegelt" or a long device
    // name takes a second line in a narrow card.
    stat.value = Text(id + "Value", kNoValue, Type::Title, Palette::Ink, true);
    stat.value->SetWrap(TextWrap::WrapWord);
    stat.value->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    stat.card->AddChild(stat.value);
    stat.detail = Paragraph(id + "Detail", "", Type::Caption, Palette::Muted);
    stat.card->AddChild(stat.detail);
    return stat;
}

void SmartHomeCenterWindow::RebuildScenesRow() {
    // The home's scenes, four at most; the Scenes page has them all.
    std::vector<SmartHomeScene> scenes = SmartHomeAPI::Instance().GetScenes();
    std::sort(scenes.begin(), scenes.end(), [](const SmartHomeScene& a, const SmartHomeScene& b) { return a.Name < b.Name; });
    std::string signature;
    for (const auto& s : scenes) signature += s.SceneId + "=" + s.Name + "/" + s.Icon + ";";
    if (signature == scenesRowSignature_) return;
    scenesRowSignature_ = signature;
    scenesRow_->ClearChildren();
    const size_t shown = std::min<size_t>(scenes.size(), 4);
    for (size_t i = 0; i < shown; ++i) {
        const SmartHomeScene& scene = scenes[i];
        auto button = CreateButton("shcScene_" + std::to_string(i), 0, 0, 180, 52, scene.Name);
        button->SetIcon(iconsDir_ + (scene.Icon.empty() ? std::string("scenes") : scene.Icon) + ".svg");
        button->SetIconSize(22, 22);
        button->SetIconSpacing(10);
        button->SetTextAlign(TextAlignment::Left);
        FollowType(button, Type::Body);
        UltraCanvasThemeFollow::Style(button, "kind", [](UltraCanvasButton& b, const UltraCanvasTheme&) {
            b.SetIconMaskColor(Palette::Accent());
            b.SetColors(Palette::Surface(), Palette::AccentSoft(), Palette::AccentSoftPressed(), Palette::Surface());
            b.SetTextColors(Palette::Ink());
            b.SetBorder(1, Palette::Border());
        });
        button->SetCornerRadius(12);
        button->SetPadding(0, 16);
        std::string hint;
        for (size_t k = 0; k < scene.Actions.size() && k < 4; ++k)
            hint += (k ? ", " : "") + ScenesPage::DescribeAction(scene.Actions[k]);
        if (scene.Actions.size() > 4) hint += " …";
        button->SetTooltip(hint);
        button->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(52));
        // As wide as its name, so a line holds what fits and the rest wraps.
        Fixed(button, -1, 52);
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Auto);
        const std::string id = scene.SceneId, name = scene.Name;
        button->SetOnClick([this, id, name]() { ActivateScene(id, name); });
        scenesRow_->AddChild(button);
    }
    // The way to the rest, when there is a rest (or nothing yet).
    if (scenes.empty() || scenes.size() > shown) {
        auto more = MakeButton("shcSceneMore", scenes.empty() ? Tr("Make a scene") : Tr("All scenes"), ButtonKind::Quiet, 52);
        Fixed(more, -1, 52);
        more->SetOnClick([this]() { ShowPage(Page::Scenes); });
        scenesRow_->AddChild(more);
    }
    scenesRow_->InvalidateLayout();
}

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildHomePage() {
    auto page = Row("shcHomePage", 20, CSSLayout::AlignItems::Stretch);

    // Left: everything that scrolls.
    roomsColumn_ = CreateScrollableContainer("shcRoomsScroll", 0, 0, 0, 0, false, false);
    ContainerStyle scroll = roomsColumn_->GetContainerStyle();
    scroll.autoShowHorizontalScrollbar = false;   // the tiles wrap; only height overflows
    roomsColumn_->SetContainerStyle(scroll);
    roomsColumn_->layout.SetFlexColumn().SetFlexGap(18).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // Room on the right for the scrollbar, so it never sits on a card.
    roomsColumn_->SetPadding(0, 16, 0, 0);
    Grow(roomsColumn_);
    page->AddChild(roomsColumn_);

    alertBanner_ = Row("shcAlert", 12);
    Fill(alertBanner_, AlertFill);
    Frame(alertBanner_, 1.0f, AlertEdge, 12.0f);
    alertBanner_->SetPadding(10, 16);
    Fixed(alertBanner_, -1, -1);
    alertBanner_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto alertIcon = CreateImageElement("shcAlertIcon", 22, 22);
    alertIcon->LoadFromFile(iconsDir_ + "water.svg");
    UltraCanvasThemeFollow::Style(alertIcon, "tint", [](UltraCanvasImageElement& i, const UltraCanvasTheme&) {
        i.SetTintColor(kAlarm.Fg());
    });
    Fixed(alertIcon, 22, 22);
    alertBanner_->AddChild(alertIcon);
    alertText_ = Text("shcAlertText", "", Type::Body, AlertInk, true);
    Grow(alertText_);
    alertText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    alertBanner_->AddChild(alertText_);
    alertBanner_->SetVisible(false);
    roomsColumn_->AddChild(alertBanner_);

    auto stats = Row("shcStats", 14, CSSLayout::AlignItems::Stretch);
    stats->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    Fixed(stats, -1, -1);   // as tall as its cards
    stats->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    climateStat_ = MakeStat("shcStatClimate", Tr("Inside"), "thermostat");
    lightsStat_ = MakeStat("shcStatLights", Tr("Lights"), "light");
    securityStat_ = MakeStat("shcStatSecurity", Tr("Doors"), "lock");
    powerStat_ = MakeStat("shcStatPower", Tr("Power now"), "energy");
    for (Stat* s : {&climateStat_, &lightsStat_, &securityStat_, &powerStat_}) stats->AddChild(s->card);
    roomsColumn_->AddChild(stats);

    roomsColumn_->AddChild(Text("shcScenesTitle", PageName(Page::Scenes), Type::Heading, Palette::Ink, true));
    scenesRow_ = Row("shcScenes", 12);
    // The scene buttons wrap to a second line rather than run past the edge.
    scenesRow_->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    scenesRow_->layout.SetFlexAlignContent(CSSLayout::AlignContent::Start);
    Fixed(scenesRow_, -1, -1);
    scenesRow_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    roomsColumn_->AddChild(scenesRow_);
    RebuildScenesRow();

    roomsHolder_ = Column("shcRooms", 18);
    roomsHolder_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    roomsHolder_->layoutItem.SetFlexShrink(0);
    roomsColumn_->AddChild(roomsHolder_);

    // Right: the selected device.
    inspector_ = BuildInspector();
    Fixed(inspector_, kInspectorWidth, -1);
    inspector_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->AddChild(inspector_);
    return page;
}

SmartHomeCenterWindow::Tile SmartHomeCenterWindow::MakeTile(const DeviceView& view) {
    const std::string id = view.info.DeviceId;
    Tile tile;
    tile.card = Column("shcTile_" + id, 6);
    Card(tile.card, 14);
    Fixed(tile.card, kTileWidth, kTileHeight);
    tile.card->SetMouseCursor(UCMouseCursor::Hand);

    auto top = Row("shcTileTop_" + id, 8);
    Fixed(top, -1, 40);
    top->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tile.badge = Row("shcTileBadge_" + id, 0);
    tile.badge->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    tile.badge->SetBorderRadius(20);   // a disc, as the module draws it
    Fixed(tile.badge, 40, 40);
    tile.icon = CreateImageElement("shcTileIcon_" + id, 22, 22);
    tile.icon->SetFitMode(ImageFitMode::Contain);
    Fixed(tile.icon, 22, 22);
    tile.badge->AddChild(tile.icon);
    top->AddChild(tile.badge);
    top->AddChild(Spacer("shcTileSpace_" + id));

    if (view.canToggle || (!view.online && (view.kind == DeviceKind::Light || view.kind == DeviceKind::Switch))) {
        tile.toggle = UltraCanvasSwitch::Create("shcTileToggle_" + id, 0, 0, "", view.on);
        tile.toggle->SetTrackSize(42, 24);
        StyleSwitch(tile.toggle);
        Fixed(tile.toggle, 44, 26);
        // The switch is owned by the tile, which the window owns: `this` is
        // the only capture, and the id is a copy.
        tile.toggle->onStateChanged = [this, id](CheckedState, CheckedState now) {
            if (updating_) return;
            ToggleDevice(id, now == CheckedState::Checked);
        };
        top->AddChild(tile.toggle);
    } else if (!view.value.empty()) {
        tile.value = Text("shcTileValue_" + id, view.value, Type::Heading, Palette::Ink, true);
        tile.value->SetAlignment(TextAlignment::Right);
        Fixed(tile.value, 100, -1);
        top->AddChild(tile.value);
    }
    tile.card->AddChild(top);

    tile.name = Text("shcTileName_" + id, view.info.Name, Type::Body, Palette::Ink, true);
    tile.card->AddChild(tile.name);
    tile.state = Text("shcTileState_" + id, view.state, Type::Caption, Palette::Muted, false);
    tile.card->AddChild(tile.state);

    // A press anywhere on the card that its switch did not take selects the
    // device: presses travel up from the element under the pointer.
    tile.card->SetEventCallback([this, id](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown) return false;
        SelectDevice(id);
        return true;
    });
    UpdateTile(tile, view);
    return tile;
}

void SmartHomeCenterWindow::UpdateTile(Tile& tile, const DeviceView& view) {
    const Tone tone = ToneOf(view);
    const bool selected = view.info.DeviceId == selectedId_;
    // Kept with the tile's state, so a change of look paints the same state
    // again; the next state replaces what is kept.
    const bool lit = view.active || view.alert;
    UltraCanvasThemeFollow::Style(tile.card, "fill", [tone, lit](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBackgroundColor(lit ? tone.Soft() : Palette::Surface());
    });
    UltraCanvasThemeFollow::Style(tile.card, "frame", [tone, lit, selected](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorders(selected ? 2.0f : 1.0f, selected ? Palette::Accent() : (lit ? tone.Edge() : Palette::Border()), 14.0f);
    });
    if (tile.iconName != view.icon) {
        tile.icon->LoadFromFile(iconsDir_ + view.icon + ".svg");
        tile.iconName = view.icon;
    }
    PaintDeviceBadge(tile.badge, tile.icon, view);
    tile.name->SetText(view.info.Name);
    Ink(tile.name, view.online ? Palette::Ink : Palette::Muted);
    tile.state->SetText(view.state);
    Ink(tile.state, view.alert ? Palette::Alarm : Palette::Muted);
    if (tile.value) tile.value->SetText(view.value);
    if (tile.toggle) {
        updating_ = true;
        tile.toggle->SetChecked(view.on);
        updating_ = false;
        tile.toggle->SetDisabled(!view.online);
    }
    tile.card->RequestRedraw();
}

void SmartHomeCenterWindow::RebuildRooms() {
    roomsHolder_->ClearChildren();
    tiles_.clear();
    roomCounts_.clear();
    int roomIndex = 0;
    for (const std::string& room : RoomsOf(views_)) {
        const std::string key = std::to_string(roomIndex++);
        auto section = Column("shcRoom_" + key, 10);
        section->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
        section->layoutItem.SetFlexShrink(0);

        std::vector<const DeviceView*> members;
        for (const DeviceView& v : views_) {
            if ((v.info.Room.empty() ? std::string(kNoRoom) : v.info.Room) == room) members.push_back(&v);   // kNoRoom: RoomsOf's key
        }

        auto heading = Row("shcRoomHead_" + key, 10);
        Fixed(heading, -1, -1);
        heading->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // The count sits right after the name: the far edge of the column is
        // where the scrollbar goes.
        // RoomsOf names the room-less devices' group by its English key.
        auto title = Text("shcRoomTitle_" + key, room == kNoRoom ? RoomText("") : room, Type::Heading, Palette::Ink, true);
        heading->AddChild(title);
        auto countLabel = Text("shcRoomCount_" + key, "", Type::Caption, Palette::Muted, false);
        countLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
        heading->AddChild(countLabel);
        roomCounts_.emplace_back(room, countLabel);
        section->AddChild(heading);

        auto grid = CreateContainer("shcRoomGrid_" + key);
        grid->layout.SetFlex(CSSLayout::FlexDirection::Row, CSSLayout::FlexWrap::Wrap).SetFlexGap(12);
        NoScrollbars(grid);
        grid->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
        grid->layoutItem.SetFlexShrink(0);
        for (const DeviceView* v : members) {
            Tile tile = MakeTile(*v);
            grid->AddChild(tile.card);
            tiles_[v->info.DeviceId] = tile;
        }
        section->AddChild(grid);
        roomsHolder_->AddChild(section);
    }
    UpdateRoomCounts();
    roomsHolder_->InvalidateLayout();
    roomsColumn_->InvalidateLayout();
}

void SmartHomeCenterWindow::UpdateRoomCounts() {
    for (auto& [room, label] : roomCounts_) {
        int count = 0, active = 0;
        for (const DeviceView& v : views_) {
            if ((v.info.Room.empty() ? std::string(kNoRoom) : v.info.Room) != room) continue;
            ++count;
            if (v.active) ++active;
        }
        std::string text = TrN("{n} device", "{n} devices", count);
        if (active > 0) text += " · " + TrN("{n} active", "{n} active", active);
        label->SetText(text);
    }
}

// ===== INSPECTOR =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildInspector() {
    auto panel = Column("shcInspector", 14);
    Card(panel, 20);

    auto head = Row("shcInspHead", 14);
    Fixed(head, -1, 56);
    head->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    inspectorBadge_ = Row("shcInspBadge", 0);
    inspectorBadge_->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    inspectorBadge_->SetBorderRadius(27);   // a disc
    Fixed(inspectorBadge_, 54, 54);
    inspectorIcon_ = CreateImageElement("shcInspIcon", 28, 28);
    inspectorIcon_->SetFitMode(ImageFitMode::Contain);
    Fixed(inspectorIcon_, 28, 28);
    inspectorBadge_->AddChild(inspectorIcon_);
    head->AddChild(inspectorBadge_);
    auto names = Column("shcInspNames", 2);
    inspectorName_ = Text("shcInspName", "", Type::Heading, Palette::Ink, true);
    inspectorType_ = Text("shcInspType", "", Type::Caption, Palette::Muted, false);
    names->AddChild(inspectorName_);
    names->AddChild(inspectorType_);
    Grow(names);
    head->AddChild(names);
    panel->AddChild(head);

    inspectorStatus_ = CreateBadge("shcInspStatus", 0, 0, "", BadgeVariant::Neutral);
    Fixed(inspectorStatus_, -1, 20);
    inspectorStatus_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    panel->AddChild(inspectorStatus_);

    inspectorBody_ = Column("shcInspBody", 12);
    inspectorBody_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    inspectorBody_->layoutItem.SetFlexShrink(0);
    panel->AddChild(inspectorBody_);
    return panel;
}

const DeviceView* SmartHomeCenterWindow::Selected() const {
    for (const DeviceView& v : views_) {
        if (v.info.DeviceId == selectedId_) return &v;
    }
    return nullptr;
}

void SmartHomeCenterWindow::RebuildInspector() {
    inspectorBody_->ClearChildren();
    inspectorFacts_.clear();
    inspectorControls_->Clear();

    const DeviceView* v = Selected();
    if (!v) {
        inspectorName_->SetText(Tr("Nothing selected"));
        inspectorType_->SetText(Tr("Choose a device to see its controls"));
        inspectorStatus_->SetVisible(false);
        inspectorIcon_->LoadFromFile(iconsDir_ + "devices.svg");
        PaintToneBadge(inspectorBadge_, inspectorIcon_, kIdle);
        return;
    }
    inspectorStatus_->SetVisible(true);
    const std::string id = v->info.DeviceId;

    inspectorBody_->AddChild(Caption("shcInspCap_controls", Tr("CONTROLS")));
    inspectorControls_->Build(*v);
    inspectorBody_->AddChild(inspectorControls_->Panel());

    inspectorBody_->AddChild(Caption("shcInspCap_details", Tr("DETAILS")));
    // `fact` is the key UpdateInspector looks up; `shown` what a person reads.
    const struct { const char* fact; std::string shown; } facts[] = {
        {"Room", Tr("Room")}, {"Type", Tr("Type")}, {"Protocol", Tr("Protocol")},
        {"Battery", Tr("Battery")}, {"Last seen", Tr("Last seen")}};
    // A form grid: the captions' column as wide as the widest caption in
    // the reader's language ("Zuletzt gesehen"), the values in one column
    // after it, wrapping when long.
    auto factsGrid = CreateFormGrid("shcInspFacts", 6.0f, 16.0f);
    factsGrid->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);
    // As wide as its column, said outright: a grid wraps its cells only at a
    // width it knows, and a column measures its children at an at-most one.
    factsGrid->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    for (const auto& [fact, shown] : facts) {
        auto key = Text(std::string("shcInspFactKey_") + fact, shown, Type::Body, Palette::Muted, false);
        factsGrid->AddChild(key);
        auto value = Paragraph(std::string("shcInspFactValue_") + fact, "", Type::Body, Palette::Ink);
        factsGrid->AddChild(value);
        inspectorFacts_.emplace_back(fact, value);
    }
    inspectorBody_->AddChild(factsGrid);

    auto open = MakeButton("shcInspOpen", Tr("Open device page"), ButtonKind::Secondary, 36);
    open->SetIcon(iconsDir_ + "devices.svg");
    open->SetIconSize(16, 16);
    open->SetIconSpacing(8);
    open->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    open->SetTooltip(Tr("History, every detail, name and room"));
    open->SetOnClick([this, id]() { OpenDevice(id); });
    inspectorBody_->AddChild(open);

    if (demoHome_) {
        auto offline = MakeButton("shcInspSimOffline", v->online ? Tr("Simulate: take offline") : Tr("Simulate: bring back online"),
                                  ButtonKind::Quiet, 32);
        FollowType(offline, Type::Caption);
        offline->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        const bool online = v->online;
        offline->SetOnClick([id, online]() {
            SmartHomeAPI::Instance().SendCommand({id, online ? "simulateOffline" : "simulateOnline", {}});
        });
        inspectorBody_->AddChild(offline);
    }
    inspectorBody_->InvalidateLayout();
    UpdateInspector();
}

void SmartHomeCenterWindow::UpdateInspector() {
    const DeviceView* v = Selected();
    if (!v) return;
    if (!inspectorControls_->Update(*v)) {
        RebuildInspector();   // a device that went offline gets a different body
        return;
    }
    const Tone tone = ToneOf(*v);
    inspectorIcon_->LoadFromFile(iconsDir_ + v->icon + ".svg");
    PaintDeviceBadge(inspectorBadge_, inspectorIcon_, *v);
    inspectorName_->SetText(v->info.Name);
    inspectorType_->SetText(v->typeName + " · " + RoomText(v->info.Room));
    inspectorStatus_->SetText(v->state);
    inspectorStatus_->SetVariant(StatusVariant(*v));

    for (auto& [fact, label] : inspectorFacts_) {
        std::string text;
        if (fact == "Room") text = RoomText(v->info.Room);
        else if (fact == "Type") text = v->typeName;
        else if (fact == "Protocol") text = v->info.Protocol == SmartHomeProtocolType::Simulated
                                          ? Tr("Simulated (demo home)") : ProtocolTypeToString(v->info.Protocol);
        else if (fact == "Battery") text = v->battery >= 0 ? FormatPercent(v->battery) : Tr("Mains powered");
        else if (fact == "Last seen") text = AgoText(v->info.LastSeen);
        label->SetText(text);
        Ink(label, fact == "Battery" && v->battery >= 0 && v->battery < 15 ? Palette::Alarm : Palette::Ink);
    }
    inspector_->RequestRedraw();
}

void SmartHomeCenterWindow::SelectDevice(const std::string& deviceId) {
    const std::string previous = selectedId_;
    selectedId_ = deviceId;
    for (const std::string& id : {previous, deviceId}) {
        auto tile = tiles_.find(id);
        if (tile == tiles_.end()) continue;
        for (const DeviceView& v : views_) {
            if (v.info.DeviceId == id) UpdateTile(tile->second, v);
        }
    }
    RebuildInspector();
}

std::string SmartHomeCenterWindow::FindDeviceByName(const std::string& name) const {
    for (const DeviceView& v : views_) {
        if (v.info.Name == name) return v.info.DeviceId;
    }
    // The demo's English name, whatever language the window is in.
    return demoHome_ ? FindDemoDevice(name) : std::string();
}

// ===== DEVICES =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildDevicesPage() {
    auto page = Column("shcDevicesPage", 12);
    Card(page, 8);
    devicesModel_ = std::make_shared<DevicesTableModel>();
    devicesList_ = std::make_shared<UltraCanvasListView>("shcDevicesList", 0, 0, 800, 500);
    devicesList_->SetModel(devicesModel_);
    StyleTable(devicesList_);
    devicesList_->SetShowHeader(true);
    devicesList_->SetRowHeight(34);
    devicesList_->onItemActivated = [this](int row) {
        if (const DeviceView* v = devicesModel_->At(row)) OpenDevice(v->info.DeviceId);
    };
    Grow(devicesList_);
    page->AddChild(devicesList_);
    return page;
}

void SmartHomeCenterWindow::UpdateDevicesTable() {
    if (devicesModel_) devicesModel_->Set(views_);
}

// ===== ENERGY =====

namespace {
std::string EnergyNote() {
    return Tr("Metered plugs, live, in watts, biggest first. Lights and heating are not metered in this home.");
}
}

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildEnergyPage() {
    auto page = Column("shcEnergyPage", 18);
    auto stats = Row("shcEnergyStats", 14, CSSLayout::AlignItems::Stretch);
    stats->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    Fixed(stats, -1, -1);   // as tall as its cards
    stats->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    energyNowStat_ = MakeStat("shcEnergyNow", Tr("Drawing now"), "energy");
    energyTotalStat_ = MakeStat("shcEnergyTotal", Tr("Metered so far"), "power");
    energyTopStat_ = MakeStat("shcEnergyTop", Tr("Biggest consumer"), "plug");
    for (Stat* s : {&energyNowStat_, &energyTotalStat_, &energyTopStat_}) stats->AddChild(s->card);
    page->AddChild(stats);

    auto card = Column("shcEnergyCard", 8);
    Card(card, 16);
    Grow(card);
    card->AddChild(Text("shcEnergyCardTitle", Tr("Power by device"), Type::Heading, Palette::Ink, true));
    energyNoteText_ = Paragraph("shcEnergyCardNote", EnergyNote(), Type::Caption, Palette::Muted);
    card->AddChild(energyNoteText_);

    // The framework's bar chart, run sideways: one row per plug drawing
    // power, biggest at the top, its name on the left, watts along the
    // bottom at whole steps.
    energyData_ = std::make_shared<ChartDataVector>();
    energyChart_ = CreateBarChartElement("shcEnergyChart", 0, 0, 700, 360);
    energyChart_->SetOrientation(BarChartOrientation::Horizontal);
    energyChart_->SetXAxisLabelMode(XAxisLabelMode::DataLabel);
    energyChart_->SetBarColor(Color(245, 165, 36));
    energyChart_->SetBarBorderWidth(0);
    energyChart_->SetBarSpacing(0.35);
    energyChart_->SetShowValueLabels(true);
    ChartLook(energyChart_, iconsDir_ + "plug.svg");
    energyChart_->SetSeriesName(TrC("reading", "Power"));
    energyChart_->SetCustomTooltipGenerator([](const ChartDataPoint& point, size_t) {
        return TrF("{0}: {1}, {2} metered", point.label, FormatPower(static_cast<float>(point.y)),
                   FormatEnergy(static_cast<float>(point.value)));
    });
    energyChart_->SetDataSource(energyData_);
    Grow(energyChart_);
    card->AddChild(energyChart_);

    page->AddChild(card);
    return page;
}

void SmartHomeCenterWindow::UpdateEnergy() {
    float now = 0.0f, total = 0.0f, topWatts = -1.0f;
    std::string topName, key;
    size_t metered = 0;
    // The plugs drawing something, biggest first; an idle plug (under half
    // a watt) has no bar.
    struct Bar { double watts; float energy; const SmartHomeDeviceInfo* info; };
    std::vector<Bar> bars;
    for (const DeviceView& v : views_) {
        if (!v.metered) continue;
        ++metered;
        now += v.power;
        total += v.energy;
        if (v.power > topWatts) { topWatts = v.power; topName = v.info.Name; }
        // Whole watts: the chart is redrawn only when a bar would move.
        const double watts = std::round(v.power);
        if (watts >= 1.0) bars.push_back({watts, v.energy, &v.info});
    }
    std::stable_sort(bars.begin(), bars.end(), [](const Bar& a, const Bar& b) { return a.watts > b.watts; });
    std::vector<ChartDataPoint> points;
    for (const Bar& b : bars) {
        key += b.info->DeviceId + "=" + std::to_string(static_cast<long>(b.watts)) + ";";
        points.emplace_back(static_cast<double>(points.size()), b.watts, 0.0, b.info->Name, b.energy);
    }
    if (key != energyChartKey_) {
        energyChartKey_ = key;
        energyData_->LoadFromArray(points);
        energyChart_->SetDataSource(energyData_);
    }
    const size_t idle = metered - bars.size();
    // With no bars the chart says why, in place of bare axes.
    const bool allIdle = metered > 0 && bars.empty();
    if (metered == 0) {
        energyChart_->SetEmptyMessage(Tr("No metered plugs"), Tr("Plugs that measure power show up here."));
    } else {
        energyChart_->SetEmptyMessage(Tr("Nothing is drawing power"),
                                      TrN("The metered plug is idle.", "All {n} metered plugs are idle.",
                                          static_cast<long long>(metered)));
    }
    // Two sentences, each whole in the reader's language.
    energyNoteText_->SetText(idle == 0 || allIdle ? EnergyNote()
                             : EnergyNote() + " " + TrN("{n} idle plug is not shown.", "{n} idle plugs are not shown.",
                                                        static_cast<long long>(idle)));
    energyNowStat_.value->SetText(FormatPower(now));
    energyNowStat_.detail->SetText(TrN("{n} metered plug", "{n} metered plugs", static_cast<long long>(metered)));
    energyTotalStat_.value->SetText(FormatEnergy(total));
    energyTotalStat_.detail->SetText(Tr("since each plug started metering"));
    energyTopStat_.value->SetText(topName.empty() || allIdle ? std::string(kNoValue) : topName);
    energyTopStat_.detail->SetText(!allIdle && topWatts > 0 ? TrF("{0} now", FormatPower(topWatts)) : "");
    for (Stat* s : {&energyNowStat_, &energyTotalStat_, &energyTopStat_}) PaintToneBadge(s->badge, s->icon, kLit);
}

// ===== ACTIVITY =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildActivityPage() {
    auto page = Column("shcActivityPage", 12);
    Card(page, 8);
    activityModel_ = std::make_shared<ActivityTableModel>(activity_);
    activityList_ = std::make_shared<UltraCanvasListView>("shcActivityList", 0, 0, 800, 500);
    activityList_->SetModel(activityModel_);
    StyleTable(activityList_);
    activityList_->SetShowHeader(true);
    activityList_->SetRowHeight(32);
    Grow(activityList_);
    page->AddChild(activityList_);
    return page;
}

void SmartHomeCenterWindow::Log(const std::string& device, const std::string& room, const std::string& text, bool alert) {
    activity_.push_front({NowSeconds(), device, room, text, alert});
    if (activity_.size() > kActivityLimit) activity_.pop_back();
    if (activityModel_) activityModel_->Changed();
}

void SmartHomeCenterWindow::NoteEvent(const DeviceView& view, bool initial) {
    auto& last = eventKeys_[view.info.DeviceId];
    if (last == view.eventKey) return;
    const bool first = last.empty();
    last = view.eventKey;
    if (initial || first) return;   // the state it was in when we arrived is not news
    Log(view.info.Name, view.info.Room, view.state, view.alert);
}

// ===== DATA FLOW =====

void SmartHomeCenterWindow::ConnectApi() {
    // These run on the API's threads. They only note what changed; OnTimer
    // reads it back on the UI thread. A listener rather than the SetOn*
    // slots, so a SmartHomePanel in the same process can listen alongside.
    SmartHomeListener l;
    l.DeviceUpdate = [this](const std::string& id) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingIds_.insert(id);
    };
    l.DeviceStateChange = [this](const std::string& id, SmartHomeDeviceState) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingIds_.insert(id);
    };
    l.DeviceDiscover = [this](const SmartHomeDeviceInfo&) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingAll_ = true;
    };
    l.PairingComplete = [this](bool success, const SmartHomeDeviceInfo& device) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingAll_ = true;
        pendingNotes_.emplace_back(success ? TrF("Added {0} - give it a room in its details", device.Name)
                                           : Tr("Pairing found nothing"), false);
    };
    l.Error = [this](int, const std::string& message) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingNotes_.emplace_back(TrF("Error: {0}", message), true);
    };
    l.PairingInput = [this](const SmartHomePairingInput& request) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingInputs_.push_back(request);
    };
    l.HomeChange = [this]() {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingHome_ = true;
        pendingAll_ = true;   // devices may carry new room names
    };
    // The engine's own log: automations that ran and why, their notices,
    // scenes, problems. Device changes the window logs itself.
    l.Event = [this](const SmartHomeEvent& event) {
        if (event.Kind == "device") return;
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingEvents_.push_back(event);
    };
    if (listenerId_ != 0) SmartHomeAPI::Instance().RemoveListener(listenerId_);
    listenerId_ = SmartHomeAPI::Instance().AddListener(std::move(l));
}

void SmartHomeCenterWindow::OnTimer() {
    std::set<std::string> ids;
    std::vector<std::pair<std::string, bool>> notes;
    std::vector<SmartHomeEvent> events;
    std::vector<SmartHomePairingInput> inputs;
    bool all = false, home = false;
    {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        ids.swap(pendingIds_);
        notes.swap(pendingNotes_);
        events.swap(pendingEvents_);
        inputs.swap(pendingInputs_);
        all = pendingAll_;
        pendingAll_ = false;
        home = pendingHome_;
        pendingHome_ = false;
    }
    for (const auto& [note, alert] : notes) Log("SmartHome Center", "", note, alert);
    for (const SmartHomePairingInput& request : inputs) AskPairingInput(request);
    bool presence = false;
    for (const SmartHomeEvent& event : events) {
        presence = presence || event.Kind == "presence";
        const std::string who = event.Kind == "scene"      ? Tr("Scene")
                              : event.Kind == "presence" ? Tr("Presence")
                              : event.Kind == "error"    ? std::string("SmartHome")
                                                         : Tr("Automation");
        Log(who, "", event.Text, event.Kind == "error" || event.Text.rfind("Notice:", 0) == 0);
    }
    // Someone came or went - a phone, an automation, the switch: the
    // Settings page's switches follow.
    if (presence && page_ == Page::Settings) settingsPage_->PresenceChanged();
    if (all) {
        ReloadAll();
    } else if (!ids.empty()) {
        ApplyChanged(ids);
    }
    if (home) {
        if (page_ == Page::Rooms) roomsPage_->Refresh();
        devicePage_->RoomsChanged();
    }
    // What the device page asked of a device, finished.
    if (page_ == Page::Device) devicePage_->Poll();
    if (all || !ids.empty()) {
        // The page in view follows the home at once.
        if (page_ == Page::Rooms) roomsPage_->UpdateStates();
        if (page_ == Page::Device) devicePage_->UpdateStates();
    }
    // The routers' tables, read on their own thread, are in.
    if (linksMeasured_.exchange(false)) {
        if (page_ == Page::Network) topology_->RefreshTopology();
        UpdateNetworkFoot();
    }
    // Once a second, the things that change with time alone: "last seen",
    // the subtitle, the pairing button.
    if (++ticks_ % 4 == 0) {
        if (addButton_) {
            const bool adding = commissioning_;
            const bool pairing = !adding && SmartHomeAPI::Instance().IsPairing();
            addButton_->SetText(adding ? Tr("Adding…") : pairing ? Tr("Searching…") : Tr("Add device"));
            addButton_->SetDisabled(adding || pairing);
        }
        if (page_ == Page::Devices) UpdateDevicesTable();
        if (page_ == Page::Home) {
            UpdateInspector();
            RebuildScenesRow();   // scenes made or deleted on the Scenes page or by --scene's store
        }
        if (page_ == Page::Device) devicePage_->Tick();
        if (page_ == Page::Scenes) scenesPage_->Refresh();
        if (page_ == Page::Settings) settingsPage_->Tick();
    }
}

void SmartHomeCenterWindow::ReloadAll() {
    views_ = DescribeHome();
    std::string signature;
    for (const DeviceView& v : views_) signature += v.info.DeviceId + "@" + v.info.Room + ";";
    if (signature != roomsSignature_) {
        roomsSignature_ = signature;
        RebuildRooms();
    } else {
        for (const DeviceView& v : views_) {
            auto tile = tiles_.find(v.info.DeviceId);
            if (tile != tiles_.end()) UpdateTile(tile->second, v);
        }
    }
    const bool initial = eventKeys_.empty();
    for (const DeviceView& v : views_) NoteEvent(v, initial);
    if (selectedId_.empty() && !views_.empty()) selectedId_ = views_.front().info.DeviceId;
    RebuildInspector();
    UpdateSummary();
    UpdateDevicesTable();
    UpdateEnergy();
    if (page_ == Page::Network) topology_->RefreshTopology();   // devices came or went
    window_->RequestRedraw();
}

void SmartHomeCenterWindow::ApplyChanged(const std::set<std::string>& ids) {
    bool selectedChanged = false;
    for (DeviceView& v : views_) {
        if (!ids.count(v.info.DeviceId)) continue;
        const SmartHomeDeviceInfo info = SmartHomeAPI::Instance().GetDevice(v.info.DeviceId);
        if (info.DeviceId.empty()) {
            // Removed: the module reports that as going offline.
            roomsSignature_.clear();
            continue;
        }
        v = DescribeDevice(info);
        auto tile = tiles_.find(v.info.DeviceId);
        if (tile != tiles_.end()) {
            // A switch that appeared or went (a device going offline) needs
            // the tile rebuilt; everything else updates in place.
            if (static_cast<bool>(tile->second.toggle) != (v.canToggle || (!v.online && (v.kind == DeviceKind::Light || v.kind == DeviceKind::Switch)))) {
                roomsSignature_.clear();
            } else {
                UpdateTile(tile->second, v);
            }
        }
        NoteEvent(v, false);
        if (v.info.DeviceId == selectedId_) selectedChanged = true;
    }
    if (roomsSignature_.empty()) {
        ReloadAll();
        return;
    }
    if (selectedChanged) UpdateInspector();
    UpdateRoomCounts();
    UpdateSummary();
    if (page_ == Page::Devices) UpdateDevicesTable();
    UpdateEnergy();
}

void SmartHomeCenterWindow::UpdateSummary() {
    const HomeSummary s = SummarizeHome(views_);

    climateStat_.value->SetText(s.hasInsideTemperature ? FormatTemperature(s.insideTemperature) : std::string(kNoValue));
    climateStat_.detail->SetText(s.heating > 0 ? TrN("{n} room heating", "{n} rooms heating", s.heating)
                                               : Tr("Heating idle"));
    const Tone climate = s.heating > 0 ? kHeat : kClimate;
    PaintToneBadge(climateStat_.badge, climateStat_.icon, climate);

    lightsStat_.value->SetText(TrF("{0} on", s.lightsOn));
    lightsStat_.detail->SetText(TrN("of {n} light", "of {n} lights", s.lights));
    const Tone lights = s.lightsOn > 0 ? kLit : kIdle;
    PaintToneBadge(lightsStat_.badge, lightsStat_.icon, lights);

    securityStat_.value->SetText(s.unlocked == 0 ? Tr("All locked") : TrF("{0} unlocked", s.unlocked));
    securityStat_.detail->SetText(s.unlocked == 0 ? TrN("{n} lock", "{n} locks", s.locks) : s.firstUnlocked);
    const Tone security = s.unlocked == 0 ? kOpen : kHeat;
    PaintToneBadge(securityStat_.badge, securityStat_.icon, security);
    securityStat_.icon->LoadFromFile(iconsDir_ + (s.unlocked == 0 ? "lock.svg" : "unlock.svg"));

    powerStat_.value->SetText(FormatPower(s.power));
    powerStat_.detail->SetText(Tr("metered plugs"));
    PaintToneBadge(powerStat_.badge, powerStat_.icon, kLit);

    const bool alarming = s.alerts > 0;
    if (alarming) alertText_->SetText(s.alerts == 1 ? s.firstAlert : TrF("{0}  (and {1} more)", s.firstAlert, s.alerts - 1));
    if (alertBanner_->IsVisible() != alarming) {
        alertBanner_->SetVisible(alarming);
        roomsColumn_->InvalidateLayout();
    }

    std::string subtitle = TodayText() + "  ·  " + TrN("{n} device", "{n} devices", s.devices);
    if (s.online < s.devices) subtitle += ", " + TrF("{0} offline", s.devices - s.online);
    subtitle += "  ·  " + (alarming ? Tr("needs attention") : Tr("all quiet"));
    if (page_ == Page::Home) {
        pageTitle_->SetText(Greeting());
        pageSubtitle_->SetText(subtitle);
    }
}

// ===== NETWORK =====

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildNetworkPage() {
    auto page = Column("shcNetworkPage", 14);
    auto card = Column("shcNetworkCard", 10);
    Card(card, 14);
    Grow(card);

    // The module's widget: its toolbar (layout, radio filter) and its map.
    topology_ = std::make_shared<SmartHome::SmartHomeNetworkTopology>("shcNetwork");
    Fill(topology_, Palette::Surface);
    // The module's widget has one look, a light one, and the map does not
    // follow the theme. What it lets the window reach is put in the look in
    // force here: the map's ground, its legend and the layout selector (the
    // module's own style under a light look, the theme's roles over it under
    // a dark one). The device cards the map shows when zoomed in stay the
    // module's white ones.
    if (auto* selector = topology_->GetLayoutSelector()) {
        const SegmentedControlStyle own = selector->GetStyle();
        UltraCanvasThemeFollow::Style(topology_, "selector", [own](SmartHome::SmartHomeNetworkTopology& t, const UltraCanvasTheme& theme) {
            auto* s = t.GetLayoutSelector();
            if (!s) return;
            SegmentedControlStyle style = theme.dark ? SegmentedControlStyle::FromTheme(theme, own) : own;
            style.fontFamily = own.fontFamily;
            style.fontSize = TypeSize(Type::Caption, theme);   // the window's type, not the widget's own points
            s->SetStyle(style);
        });
    }
    if (auto* diagram = topology_->GetDiagram()) {
        const NodeDiagramLegendConfig legend = diagram->GetLegendConfig();
        // The map's ground has no getter: the module's own colour, put back
        // only after a dark look replaced it.
        auto darkened = std::make_shared<bool>(false);
        UltraCanvasThemeFollow::Style(topology_, "map", [legend, darkened](SmartHome::SmartHomeNetworkTopology& t, const UltraCanvasTheme& theme) {
            auto* d = t.GetDiagram();
            if (!d || (!theme.dark && !*darkened)) return;
            *darkened = theme.dark;
            d->SetBackgroundColor(theme.dark ? theme.roles.well : Color(0xF3, 0xF5, 0xF8));
            // The entries are the widget's, made anew at every refresh: only the colours are set.
            NodeDiagramLegendConfig now = d->GetLegendConfig();
            now.textColor = theme.dark ? theme.roles.ink : legend.textColor;
            now.backgroundColor = theme.dark ? theme.roles.raised.WithAlpha(legend.backgroundColor.a) : legend.backgroundColor;
            now.borderColor = theme.dark ? theme.roles.lineStrong : legend.borderColor;
            now.swatchBorderColor = theme.dark ? theme.roles.lineStrong : legend.swatchBorderColor;
            d->SetLegendConfig(now);
        });
    }
    // The count under the map is the widget's label, found by the id the
    // widget gives it: its quiet grey is set once, so the theme's ink would
    // replace it at the first change of look.
    const std::string summaryId = topology_->GetIdentifier() + "_Summary";
    if (auto* summary = dynamic_cast<UltraCanvasLabel*>(topology_->FindChildById(summaryId))) {
        const Color own = summary->GetStyle().textColor;
        UltraCanvasThemeFollow::Style(topology_, "summary", [own, summaryId](SmartHome::SmartHomeNetworkTopology& t, const UltraCanvasTheme& theme) {
            if (auto* label = dynamic_cast<UltraCanvasLabel*>(t.FindChildById(summaryId)))
                label->SetTextColor(theme.dark ? theme.roles.inkMuted : own);
        });
    }
    Grow(topology_);
    SmartHome::SmartHomeNetworkTopologyWords words;
    words.force = TrC("map layout", "Force");
    words.radial = TrC("map layout", "Radial");
    words.tree = TrC("map layout", "Tree");
    words.allRadios = Tr("All radios");
    words.router = Tr("Router");
    words.noRoom = Tr("No room");
    words.thisComputer = Tr("This computer");
    words.adapter = Tr("{0} adapter");
    words.strongLink = Tr("Strong link");
    words.fairLink = Tr("Fair link");
    words.weakLink = Tr("Weak link");
    words.notMeasured = Tr("Not measured");
    words.noDevices = Tr("No devices to map");
    words.linkQuality = Tr("Link quality {0} of 255");
    words.summary = [](int devices, int links, int measured) {
        std::string text = TrN("{n} device", "{n} devices", devices) + ", " + TrN("{n} link", "{n} links", links);
        if (measured > 0) text += ", " + TrN("{n} measured", "{n} measured", measured);
        return text;
    };
    words.state = [](SmartHome::SmartHomeDeviceState state) {
        return state == SmartHome::SmartHomeDeviceState::Online ? Tr("Online") : Tr("Offline");
    };
    topology_->SetWords(words);
    topology_->SetOnNodeSelected([this](const std::string& id) {
        if (SmartHome::SmartHomeNetworkTopology::IsAdapterNode(id)) {
            // "adapter:Zigbee": the radio's name after the colon.
            networkHint_->SetText(TrF("This computer's {0} adapter: the devices of that radio reach it through the routers",
                                      id.substr(id.find(':') + 1)));
            networkOpen_->SetDisabled(true);
            return;
        }
        std::string name = id;
        for (const DeviceView& v : views_) if (v.info.DeviceId == id) name = v.info.Name;
        networkHint_->SetText(TrF("{0} - double-click it, or Open, to see its page", name));
        networkOpen_->SetDisabled(false);
    });
    topology_->SetOnNodeActivated([this](const std::string& id) { OpenDevice(id); });
    card->AddChild(topology_);

    auto foot = Row("shcNetworkFoot", 10);
    Fixed(foot, -1, -1);
    foot->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    networkHint_ = Text("shcNetworkHint", Tr("Choose a device on the map"), Type::Caption, Palette::Muted, false);
    Grow(networkHint_);
    networkHint_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    networkOpen_ = MakeButton("shcNetworkOpen", Tr("Open device"), ButtonKind::Secondary, 36);
    Fixed(networkOpen_, -1, 36);
    networkOpen_->SetDisabled(true);
    networkOpen_->SetOnClick([this]() {
        if (!topology_->GetSelectedNode().empty()) OpenDevice(topology_->GetSelectedNode());
    });
    // Asks the routers again how well they hear each other: they are not
    // asked by themselves more than every ten minutes, a reading being radio
    // traffic on every router.
    networkMeasure_ = MakeButton("shcNetworkMeasure", Tr("Measure links"), ButtonKind::Secondary, 36);
    Fixed(networkMeasure_, -1, 36);
    networkMeasure_->SetOnClick([this]() { MeasureRadioLinks(); });
    foot->AddChild(networkHint_);
    foot->AddChild(networkMeasure_);
    foot->AddChild(networkOpen_);
    card->AddChild(foot);
    page->AddChild(card);
    return page;
}

void SmartHomeCenterWindow::MeasureRadioLinks() {
    if (measuringLinks_) return;
    if (radioLinksThread_.joinable()) radioLinksThread_.join();   // the last one, finished
    measuringLinks_ = true;
    linksReadAt_ = SteadySeconds();
    UpdateNetworkFoot();
    radioLinksThread_ = std::thread([this]() {
        SmartHomeAPI::Instance().RefreshRadioLinks();
        measuringLinks_ = false;
        linksMeasured_ = true;
    });
}

void SmartHomeCenterWindow::UpdateNetworkFoot() {
    const bool measuring = measuringLinks_;
    if (networkMeasure_) {
        networkMeasure_->SetText(measuring ? Tr("Measuring…") : Tr("Measure links"));
        networkMeasure_->SetDisabled(measuring);
    }
    if (page_ != Page::Network) return;
    pageSubtitle_->SetText(topology_->HasMeasuredLinks()
        ? Tr("Link quality as the routers measured it, 0-255  ·  double-click a device to open it")
        : measuring ? Tr("Asking the routers how well they hear each other…")
                    : Tr("Each device linked to a router of its radio  ·  double-click one to open it"));
}

// ===== PAGES =====

void SmartHomeCenterWindow::ShowPage(Page page) {
    if (page != Page::Device && page != Page::FirstRun) backPage_ = page;
    page_ = page;
    for (auto& [p, container] : pages_) container->SetVisible(p == page);
    // A device's page belongs to the page it was opened from.
    const Page highlighted = page == Page::Device ? backPage_ : page;
    for (auto& [p, button] : navButtons_) {
        const bool current = p == highlighted && page != Page::FirstRun;
        // Kept with what is current, so a change of look paints it again.
        UltraCanvasThemeFollow::Style(button, "kind", [current](UltraCanvasButton& b, const UltraCanvasTheme&) {
            b.SetColors(current ? Palette::AccentSoft() : Colors::Transparent,
                        current ? Palette::AccentSoft() : Palette::Hover());
            b.SetTextColors(current ? Palette::Accent() : Palette::NavInk());
            b.SetIconMaskColor(current ? Palette::Accent() : Palette::Muted());
        });
        button->SetFont("", TypeSize(Type::Body), current ? FontWeight::Bold : FontWeight::Normal);
    }
    switch (page) {
        case Page::Home:
            UpdateSummary();
            break;
        case Page::Devices:
            pageTitle_->SetText(PageName(Page::Devices));
            // "1 rooms" read wrong: each count is a plural of its own.
            pageSubtitle_->SetText(
                TrF("{0} in {1}  ·  double-click one to open it",
                    TrN("{n} device", "{n} devices", static_cast<long long>(views_.size())),
                    TrN("{n} room", "{n} rooms", static_cast<long long>(RoomsOf(views_).size()))));
            UpdateDevicesTable();
            break;
        case Page::Energy:
            pageTitle_->SetText(PageName(Page::Energy));
            pageSubtitle_->SetText(Tr("What the metered plugs draw, live"));
            UpdateEnergy();
            break;
        case Page::Network:
            pageTitle_->SetText(PageName(Page::Network));
            topology_->RefreshTopology();
            // The routers' tables, read again when the last reading is ten
            // minutes old: the map shows the last one meanwhile.
            if (linksReadAt_ == 0 || SteadySeconds() - linksReadAt_ > 600) MeasureRadioLinks();
            UpdateNetworkFoot();
            break;
        case Page::Activity:
            pageTitle_->SetText(PageName(Page::Activity));
            pageSubtitle_->SetText(Tr("Everything that happened since SmartHome Center opened, newest first"));
            if (activityModel_) activityModel_->Changed();
            break;
        case Page::Rooms:
            pageTitle_->SetText(PageName(Page::Rooms));
            pageSubtitle_->SetText(roomsPage_->Subtitle());
            roomsPage_->Refresh();
            break;
        case Page::Scenes:
            pageTitle_->SetText(PageName(Page::Scenes));
            pageSubtitle_->SetText(scenesPage_->Subtitle());
            scenesPage_->Refresh();
            break;
        case Page::Settings:
            pageTitle_->SetText(PageName(Page::Settings));
            pageSubtitle_->SetText(demoHome_ ? TrF("SmartHome Center {0}  ·  demo home", SMARTHOMECENTER_VERSION)
                                             : std::string("SmartHome Center ") + SMARTHOMECENTER_VERSION);
            settingsPage_->Refresh();
            break;
        case Page::Device:
            // The page's own head names the device.
            pageTitle_->SetText(Tr("Device"));
            pageSubtitle_->SetText(TrF("Its controls, history and details  ·  Back returns to {0}",
                                       PageName(backPage_ == Page::Rooms || backPage_ == Page::Devices ||
                                                backPage_ == Page::Scenes || backPage_ == Page::Network
                                                    ? backPage_ : Page::Home)));
            break;
        case Page::FirstRun:
            pageTitle_->SetText(Tr("Getting started"));
            pageSubtitle_->SetText(Tr("A minute to set up the home - every step can be changed later"));
            break;
    }
    addButton_->SetVisible(page != Page::FirstRun);
    content_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

// ===== ACTIONS =====

void SmartHomeCenterWindow::OpenDevice(const std::string& deviceId) {
    bool known = false;
    for (const DeviceView& v : views_) known = known || v.info.DeviceId == deviceId;
    if (!known) return;
    selectedId_ = deviceId;
    devicePage_->Show(deviceId);
    ShowPage(Page::Device);
}

void SmartHomeCenterWindow::GoBack() {
    ShowPage(backPage_ == Page::Device ? Page::Home : backPage_);
}

void SmartHomeCenterWindow::Note(const std::string& text) {
    Log("SmartHome Center", "", text, false);
}

void SmartHomeCenterWindow::ToggleDevice(const std::string& id, bool on) {
    SmartHomeAPI::Instance().SetSwitchState(id, on);
}

void SmartHomeCenterWindow::AddDevice() {
    if (commissioning_) return;
    // Matter devices are not searched for: each is added with its own setup
    // code, which is also what lets a device shared from another Matter app
    // in. So the code comes first, and an empty one means a radio search.
    if (!HasProtocolFactory(SmartHomeProtocolType::Matter)) {
        SearchWithRadios();
        return;
    }
    UltraCanvasDialogManager::ShowInputDialog(
        Tr("For a Matter device, its setup code: the 11 or 21 digits on the device or its box, or the text "
           "under its QR code. Leave it empty to search with the radios instead."),
        Tr("Add device"), "", InputType::Text,
        [this](DialogResult result, const std::string& text) {
            if (result != DialogResult::OK) return;
            std::string code = text;
            code.erase(0, code.find_first_not_of(" \t\r\n"));
            code.erase(code.find_last_not_of(" \t\r\n") + 1);
            if (code.empty()) SearchWithRadios();
            else CommissionMatter(code);
        },
        window_.get());
}

void SmartHomeCenterWindow::SearchWithRadios() {
    auto& api = SmartHomeAPI::Instance();
    std::vector<SmartHomeProtocolType> protocols;
    for (SmartHomeProtocolType type : api.GetEnabledProtocols())
        if (type != SmartHomeProtocolType::Matter) protocols.push_back(type);
    if (protocols.empty()) {
        UltraCanvasDialogManager::ShowMessage(
            Tr("No radio is enabled, so there is nothing to search with. A Matter device is added with its setup code."),
            Tr("Add device"), DialogType::Information, DialogButtons::OK, nullptr, window_.get());
        return;
    }
    if (api.StartPairing(protocols.front(), 60)) {
        Log("SmartHome Center", "", Tr("Looking for new devices - put yours in pairing mode"), false);
        addButton_->SetText(Tr("Searching…"));
        addButton_->SetDisabled(true);
    }
}

void SmartHomeCenterWindow::AskPairingInput(const SmartHomePairingInput& request) {
    if (request.Kind != "zwave-s2-pin") {
        // Nothing this window knows how to ask: the backend stops waiting.
        SmartHomeAPI::Instance().ProvidePairingInput("");
        return;
    }
    Log("SmartHome Center", "", Tr("A device asks for its PIN before it gets its keys"), false);
    // The backend gives the rest of the device's key (its DSK) so the person
    // can see it is the device on the label in their hand, not another one
    // that joined at the same moment.
    const std::string prompt =
        TrF("A Z-Wave device - a door lock, most likely - wants the network's secure keys. Type its 5-digit PIN: "
            "the first five digits of the key printed on the device or its box, usually underlined.\n\n"
            "The rest of that key should read:\n{0}\n\nIf it does not, cancel: another device is trying to join.",
            request.Detail);
    UltraCanvasDialogManager::ShowInputDialog(
        prompt, Tr("Device PIN"), "", InputType::Text,   // Text: a PIN may start with 0
        [this](DialogResult result, const std::string& text) {
            const bool taken = SmartHomeAPI::Instance().ProvidePairingInput(result == DialogResult::OK ? text : "");
            if (result != DialogResult::OK)
                Log("SmartHome Center", "", Tr("The device was added without its keys: its secure functions will not work"), true);
            else if (!taken)
                Log("SmartHome Center", "", Tr("The device stopped waiting for its PIN - add it again"), true);
        },
        window_.get());
}

void SmartHomeCenterWindow::CommissionMatter(const std::string& code) {
    if (commissioning_) return;
    if (commissionThread_.joinable()) commissionThread_.join();   // the last one, long finished
    commissioning_ = true;
    addButton_->SetText(Tr("Adding…"));
    addButton_->SetDisabled(true);
    Log("SmartHome Center", "", Tr("Adding the Matter device - this can take a minute"), false);
    const bool demo = demoHome_;
    commissionThread_ = std::thread([this, code, demo]() {
        std::string note;
        bool alert = false;
        if (demo) {
            // The demo home stays simulated: the device goes into this
            // computer's own Matter fabric, which makes the next start open
            // the real home with it.
            auto matter = std::dynamic_pointer_cast<IMatterProtocol>(CreateSmartHomeProtocol(SmartHomeProtocolType::Matter));
            std::string error;
            if (matter) matter->SetOnError([&error](int, const std::string& message) { error = message; });
            const bool ok = matter && matter->Initialize() && matter->CommissionWithCode(code);
            if (matter) matter->Shutdown();
            if (ok) {
                note = Tr("Matter device added. SmartHome Center opens your own home, with it, the next time it starts.");
            } else {
                note = TrF("The Matter device was not added: {0}", error);
                alert = true;
            }
        } else {
            // Through the home, which then adopts the device; the listener
            // notes "Added", and a refusal arrives as an error.
            auto& api = SmartHomeAPI::Instance();
            const bool ok = api.StartPairing(SmartHomeProtocolType::Matter, 180) && api.CommissionDevice(code);
            api.StopPairing();
            if (!ok) {
                note = Tr("The Matter device was not added");   // its error is logged with it
                alert = true;
            }
        }
        {
            std::lock_guard<std::mutex> lock(pendingMutex_);
            if (!note.empty()) pendingNotes_.emplace_back(note, alert);
            pendingAll_ = true;
        }
        commissioning_ = false;
    });
}

void SmartHomeCenterWindow::ActivateScene(const std::string& sceneId, const std::string& name) {
    // The engine logs the activation; the Activity page shows it from there.
    (void)name;
    SmartHomeAPI::Instance().ActivateScene(sceneId);
}

void SmartHomeCenterWindow::ShowAbout() {
    std::string text = std::string("SmartHome Center ") + SMARTHOMECENTER_VERSION +
        "\nUltraCanvas Framework " + UltraCanvas::versionString + "\n\n" +
        Tr("Control the whole home from one window: every device, room, scene and"
           " meter, over Matter, Thread, Zigbee, Z-Wave and KNX - locally, with no cloud.");
    if (demoHome_) text += "\n\n" + Tr("This is the demo home: simulated devices, no radio.");
    UltraCanvasDialogManager::ShowMessage(text, Tr("About SmartHome Center"), DialogType::Information,
                                          DialogButtons::OK, nullptr, window_.get());
}

} // namespace SmartHomeCenter
