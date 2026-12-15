// Apps/SmartHomeCenter/ui/SmartHomeCenterWindow.cpp
// Version: 0.3.0 - a dark look: the window, its sidebar, tiles, stats, inspector, charts and tables take the
//                  colours of the look in force (SmartHomeCenterStyle.h) and again when it changes
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterWindow.h"
// The module's widgets before anything that pulls in X11 (its `None` macro).
#include "UltraCanvasSmartHomeAdvancedWidgets.h"
#include "SmartHomeCenterDemo.h"   // the demo scenes' ids
#include "SmartHomeCenterStyle.h"
#include "SmartHomeCenterControls.h"

#include "Plugins/Charts/UltraCanvasSpecificChartElements.h"
#include "Plugins/Diagrams/UltraCanvasNodeDiagram.h"   // the network map's ground and legend
#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"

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
    char text[64];
    std::strftime(text, sizeof text, "%A, %d %B", &local);
    return text;
}

std::string Greeting() {
    std::time_t t = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    if (local.tm_hour < 5) return "Good night";
    if (local.tm_hour < 12) return "Good morning";
    if (local.tm_hour < 18) return "Good afternoon";
    return "Good evening";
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

} // namespace

// ===== TABLE MODELS =====

class DevicesTableModel : public IListModel {
public:
    void Set(std::vector<DeviceView> views) { rows = std::move(views); NotifyDataChanged(); }
    const DeviceView* At(int row) const { return row >= 0 && row < static_cast<int>(rows.size()) ? &rows[row] : nullptr; }

    int GetRowCount() const override { return static_cast<int>(rows.size()); }
    int GetColumnCount() const override { return 8; }
    ListColumnDef GetColumnDef(int column) const override {
        static const ListColumnDef columns[] = {
            {"Name", 190}, {"Room", 120}, {"Type", 160}, {"State", 210},
            {"Battery", 74, TextAlignment::Right}, {"Power", 80, TextAlignment::Right},
            {"Protocol", 96}, {"Last seen", 100}};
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
            case 1: return v->info.Room.empty() ? std::string(kNoRoom) : v->info.Room;
            case 2: return v->typeName;
            case 3: return v->value.empty() ? v->state : v->value + " · " + v->state;
            case 4: return v->battery >= 0 ? FormatPercent(v->battery) : std::string("mains");
            case 5: return v->metered ? FormatPower(v->power) : std::string("-");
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
        static const ListColumnDef columns[] = {{"Time", 104}, {"Device", 220}, {"Room", 140}, {"What happened", 560}};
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
    config.minHeight = 720;   // the navigation and the demo panel, one above the other
    config.backgroundColor = Palette::Canvas();
    window_ = CreateWindow(config);
    if (!window_) return false;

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
    Log("SmartHome Center", "", demoHome_ ? "Opened the demo home - every device here is simulated"
                                          : "Opened the home", false);

    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        uiTimer_ = app->StartTimer(kUiTimerMs, /*periodic=*/true, [this](TimerId) { OnTimer(); });
    }
    return true;
}

void SmartHomeCenterWindow::Show() {
    if (window_) window_->Show();
}

void SmartHomeCenterWindow::LayoutForSize(float width, float height) {
    if (!root_) return;
    // SetElementSize, not SetBounds: the layout engine sizes from the CSS
    // dimensions, so a bounds-only change is overwritten on the next pass.
    root_->SetElementAbsolutePosition(Point2Df(0, 0));
    root_->SetElementSize(Size2Df(std::max(800.0f, width), std::max(500.0f, height)));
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
    Fixed(brand, -1, 44);
    auto logo = CreateImageElement("shcLogo", 36, 36);
    logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/appicon/SmartHomeCenter.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    Fixed(logo, 36, 36);
    brand->AddChild(logo);
    auto names = Column("shcBrandNames", 0);
    names->AddChild(Text("shcBrandName", "SmartHome", 16, Palette::Ink, true, 20));
    names->AddChild(Text("shcBrandSub", "Center", 12, Palette::Muted, false, 16));
    Fixed(names, 150, 38);
    brand->AddChild(names);
    side->AddChild(brand);

    auto gap = CreateContainer("shcBrandGap");
    Fixed(gap, -1, 18);
    side->AddChild(gap);
    side->AddChild(Text("shcNavCaption", "MENU", 11, Palette::Faint, true, 22));

    const struct { Page page; const char* text; const char* icon; } items[] = {
        {Page::Home, "Home", "home"},
        {Page::Rooms, "Rooms", "rooms"},
        {Page::Devices, "Devices", "devices"},
        {Page::Scenes, "Scenes", "scenes"},
        {Page::Energy, "Energy", "energy"},
        {Page::Network, "Network", "gateway"},
        {Page::Activity, "Activity", "activity"},
        {Page::Settings, "Settings", "settings"},
    };
    for (const auto& item : items) {
        auto button = CreateButton(std::string("shcNav") + item.text, 0, 0, 200, 40, item.text);
        button->SetIcon(iconsDir_ + item.icon + ".svg");
        button->SetIconSize(20, 20);
        button->SetIconPosition(ButtonIconPosition::Left);
        button->SetIconSpacing(12);
        button->SetTextAlign(TextAlignment::Left);
        button->SetFontSize(14);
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

    auto about = CreateButton("shcAbout", 0, 0, 200, 34, "About SmartHome Center");
    about->SetFontSize(12);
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
    panel->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(238));

    auto badge = CreateBadge("shcDemoBadge", 0, 0, "DEMO HOME", BadgeVariant::Warning);
    Fixed(badge, 108, 20);
    panel->AddChild(badge);
    auto note = Text("shcDemoNote", "Simulated devices - nothing here controls real hardware.", 12, DemoInk, false, 52);
    note->SetWrap(TextWrap::WrapWord);
    note->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    panel->AddChild(note);

    auto stage = [this](const std::string& name, const std::string& command, const std::string& what) {
        const std::string id = FindDeviceByName(name);
        if (id.empty()) return;
        SmartHomeAPI::Instance().SendCommand({id, command, {}});
        Log(name, "", what, command == "simulateTrigger" && name.find("leak") != std::string::npos);
        SelectDevice(id);
    };
    const struct { const char* id; const char* text; const char* device; const char* command; const char* what; } actions[] = {
        {"shcDemoMotion", "Motion in the hallway", "Hallway motion", "simulateTrigger", "Simulated: someone walks through"},
        {"shcDemoDoor", "Open the patio door", "Patio door", "simulateTrigger", "Simulated: the patio door opens"},
        {"shcDemoLeak", "Water under the sink", "Under-sink leak sensor", "simulateTrigger", "Simulated: water under the sink"},
    };
    for (const auto& a : actions) {
        auto button = CreateButton(a.id, 0, 0, 180, 32, a.text);
        button->SetFontSize(12);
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
    pageTitle_ = Text("shcPageTitle", "Home", 24, Palette::Ink, true, 30);
    pageSubtitle_ = Text("shcPageSubtitle", "", 13, Palette::Muted, false, 18);
    titles->AddChild(pageTitle_);
    titles->AddChild(pageSubtitle_);
    Grow(titles);
    header->AddChild(titles);

    addButton_ = CreateButton("shcAdd", 0, 0, 150, 40, "Add device");
    addButton_->SetIcon(iconsDir_ + "plus.svg");
    addButton_->SetIconSize(18, 18);
    addButton_->SetIconSpacing(8);
    addButton_->SetFontSize(14);
    addButton_->SetCornerRadius(10);
    StyleAddButton(addButton_);
    addButton_->SetOnClick([this]() { AddDevice(); });
    Fixed(addButton_, 150, 40);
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
    stat.card->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(112));
    Grow(stat.card);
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
    auto captionLabel = Text(id + "Caption", caption, 12, Palette::Muted, false, 18);
    Grow(captionLabel);
    captionLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    top->AddChild(captionLabel);
    stat.card->AddChild(top);

    stat.value = Text(id + "Value", "-", 20, Palette::Ink, true, 28);
    stat.card->AddChild(stat.value);
    stat.detail = Text(id + "Detail", "", 12, Palette::Muted, false, 16);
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
        button->SetFontSize(14);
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
        Grow(button);
        button->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Auto);
        const std::string id = scene.SceneId, name = scene.Name;
        button->SetOnClick([this, id, name]() { ActivateScene(id, name); });
        scenesRow_->AddChild(button);
    }
    // The way to the rest, when there is a rest (or nothing yet).
    if (scenes.empty() || scenes.size() > shown) {
        auto more = MakeButton("shcSceneMore", scenes.empty() ? "Make a scene" : "All scenes", ButtonKind::Quiet, 52);
        Fixed(more, 120, 52);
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
    Fixed(alertBanner_, -1, 48);
    alertBanner_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto alertIcon = CreateImageElement("shcAlertIcon", 22, 22);
    alertIcon->LoadFromFile(iconsDir_ + "water.svg");
    UltraCanvasThemeFollow::Style(alertIcon, "tint", [](UltraCanvasImageElement& i, const UltraCanvasTheme&) {
        i.SetTintColor(kAlarm.Fg());
    });
    Fixed(alertIcon, 22, 22);
    alertBanner_->AddChild(alertIcon);
    alertText_ = Text("shcAlertText", "", 14, AlertInk, true, 22);
    Grow(alertText_);
    alertText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    alertBanner_->AddChild(alertText_);
    alertBanner_->SetVisible(false);
    roomsColumn_->AddChild(alertBanner_);

    auto stats = Row("shcStats", 14, CSSLayout::AlignItems::Stretch);
    Fixed(stats, -1, 112);
    stats->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    climateStat_ = MakeStat("shcStatClimate", "Inside", "thermostat");
    lightsStat_ = MakeStat("shcStatLights", "Lights", "light");
    securityStat_ = MakeStat("shcStatSecurity", "Doors", "lock");
    powerStat_ = MakeStat("shcStatPower", "Power now", "energy");
    for (Stat* s : {&climateStat_, &lightsStat_, &securityStat_, &powerStat_}) stats->AddChild(s->card);
    roomsColumn_->AddChild(stats);

    roomsColumn_->AddChild(Text("shcScenesTitle", "Scenes", 15, Palette::Ink, true, 22));
    scenesRow_ = Row("shcScenes", 12);
    Fixed(scenesRow_, -1, 52);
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
        tile.value = Text("shcTileValue_" + id, view.value, 18, Palette::Ink, true, 26);
        tile.value->SetAlignment(TextAlignment::Right);
        Fixed(tile.value, 100, 26);
        top->AddChild(tile.value);
    }
    tile.card->AddChild(top);

    tile.name = Text("shcTileName_" + id, view.info.Name, 14, Palette::Ink, true, 20);
    tile.card->AddChild(tile.name);
    tile.state = Text("shcTileState_" + id, view.state, 12, Palette::Muted, false, 18);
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
            if ((v.info.Room.empty() ? std::string(kNoRoom) : v.info.Room) == room) members.push_back(&v);
        }

        auto heading = Row("shcRoomHead_" + key, 10);
        Fixed(heading, -1, 24);
        heading->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        // The count sits right after the name: the far edge of the column is
        // where the scrollbar goes.
        auto title = Text("shcRoomTitle_" + key, room, 16, Palette::Ink, true, 24);
        heading->AddChild(title);
        auto countLabel = Text("shcRoomCount_" + key, "", 12, Palette::Muted, false, 20);
        Fixed(countLabel, 200, 20);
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
        std::string text = std::to_string(count) + (count == 1 ? " device" : " devices");
        if (active > 0) text += " · " + std::to_string(active) + " active";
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
    inspectorName_ = Text("shcInspName", "", 17, Palette::Ink, true, 24);
    inspectorType_ = Text("shcInspType", "", 12, Palette::Muted, false, 18);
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
        inspectorName_->SetText("Nothing selected");
        inspectorType_->SetText("Choose a device to see its controls");
        inspectorStatus_->SetVisible(false);
        inspectorIcon_->LoadFromFile(iconsDir_ + "devices.svg");
        PaintToneBadge(inspectorBadge_, inspectorIcon_, kIdle);
        return;
    }
    inspectorStatus_->SetVisible(true);
    const std::string id = v->info.DeviceId;

    inspectorBody_->AddChild(Caption("shcInspCap_controls", "CONTROLS"));
    inspectorControls_->Build(*v);
    inspectorBody_->AddChild(inspectorControls_->Panel());

    inspectorBody_->AddChild(Caption("shcInspCap_details", "DETAILS"));
    for (const char* fact : {"Room", "Type", "Protocol", "Battery", "Last seen"}) {
        auto row = Row(std::string("shcInspFact_") + fact, 8);
        Fixed(row, -1, 22);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto key = Text(std::string("shcInspFactKey_") + fact, fact, 13, Palette::Muted, false, 20);
        Fixed(key, 96, 20);
        row->AddChild(key);
        auto value = Text(std::string("shcInspFactValue_") + fact, "", 13, Palette::Ink, false, 20);
        Grow(value);
        row->AddChild(value);
        inspectorBody_->AddChild(row);
        inspectorFacts_.emplace_back(fact, value);
    }

    auto open = MakeButton("shcInspOpen", "Open device page", ButtonKind::Secondary, 36);
    open->SetIcon(iconsDir_ + "devices.svg");
    open->SetIconSize(16, 16);
    open->SetIconSpacing(8);
    open->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    open->SetTooltip("History, every detail, name and room");
    open->SetOnClick([this, id]() { OpenDevice(id); });
    inspectorBody_->AddChild(open);

    if (demoHome_) {
        auto offline = MakeButton("shcInspSimOffline", v->online ? "Simulate: take offline" : "Simulate: bring back online",
                                  ButtonKind::Quiet, 32);
        offline->SetFontSize(12);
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
                                          ? "Simulated (demo home)" : ProtocolTypeToString(v->info.Protocol);
        else if (fact == "Battery") text = v->battery >= 0 ? FormatPercent(v->battery) : "Mains powered";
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
    return "";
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
constexpr const char* kEnergyNote =
    "Metered plugs, live, in watts, biggest first. Lights and heating are not metered in this home.";
}

std::shared_ptr<UltraCanvasContainer> SmartHomeCenterWindow::BuildEnergyPage() {
    auto page = Column("shcEnergyPage", 18);
    auto stats = Row("shcEnergyStats", 14, CSSLayout::AlignItems::Stretch);
    Fixed(stats, -1, 112);
    stats->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    energyNowStat_ = MakeStat("shcEnergyNow", "Drawing now", "energy");
    energyTotalStat_ = MakeStat("shcEnergyTotal", "Metered so far", "power");
    energyTopStat_ = MakeStat("shcEnergyTop", "Biggest consumer", "plug");
    for (Stat* s : {&energyNowStat_, &energyTotalStat_, &energyTopStat_}) stats->AddChild(s->card);
    page->AddChild(stats);

    auto card = Column("shcEnergyCard", 8);
    Card(card, 16);
    Grow(card);
    card->AddChild(Text("shcEnergyCardTitle", "Power by device", 15, Palette::Ink, true, 22));
    energyNoteText_ = Text("shcEnergyCardNote", kEnergyNote, 12, Palette::Muted, false, 18);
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
    energyChart_->SetSeriesName("Power");
    energyChart_->SetCustomTooltipGenerator([](const ChartDataPoint& point, size_t) {
        return point.label + ": " + FormatPower(static_cast<float>(point.y)) +
               ", " + FormatEnergy(static_cast<float>(point.value)) + " metered";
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
        energyChart_->SetEmptyMessage("No metered plugs", "Plugs that measure power show up here.");
    } else {
        energyChart_->SetEmptyMessage("Nothing is drawing power",
                                      metered == 1 ? std::string("The metered plug is idle.")
                                                   : "All " + std::to_string(metered) + " metered plugs are idle.");
    }
    energyNoteText_->SetText(idle == 0 || allIdle ? std::string(kEnergyNote)
                             : std::string(kEnergyNote) + " " + std::to_string(idle) +
                                   (idle == 1 ? " idle plug is" : " idle plugs are") + " not shown.");
    energyNowStat_.value->SetText(FormatPower(now));
    energyNowStat_.detail->SetText(std::to_string(metered) + " metered plugs");
    energyTotalStat_.value->SetText(FormatEnergy(total));
    energyTotalStat_.detail->SetText("since each plug started metering");
    energyTopStat_.value->SetText(topName.empty() || allIdle ? "-" : topName);
    energyTopStat_.detail->SetText(!allIdle && topWatts > 0 ? FormatPower(topWatts) + " now" : "");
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
        pendingNotes_.push_back(success ? "Added " + device.Name + " - give it a room in its details"
                                        : "Pairing found nothing");
    };
    l.Error = [this](int, const std::string& message) {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        pendingNotes_.push_back("Error: " + message);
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
    std::vector<std::string> notes;
    std::vector<SmartHomeEvent> events;
    bool all = false, home = false;
    {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        ids.swap(pendingIds_);
        notes.swap(pendingNotes_);
        events.swap(pendingEvents_);
        all = pendingAll_;
        pendingAll_ = false;
        home = pendingHome_;
        pendingHome_ = false;
    }
    for (const std::string& note : notes) Log("SmartHome Center", "", note, note.rfind("Error", 0) == 0);
    for (const SmartHomeEvent& event : events) {
        const std::string who = event.Kind == "scene" ? "Scene" : event.Kind == "error" ? "SmartHome" : "Automation";
        Log(who, "", event.Text, event.Kind == "error" || event.Text.rfind("Notice:", 0) == 0);
    }
    if (all) {
        ReloadAll();
    } else if (!ids.empty()) {
        ApplyChanged(ids);
    }
    if (home) {
        if (page_ == Page::Rooms) roomsPage_->Refresh();
        devicePage_->RoomsChanged();
    }
    if (all || !ids.empty()) {
        // The page in view follows the home at once.
        if (page_ == Page::Rooms) roomsPage_->UpdateStates();
        if (page_ == Page::Device) devicePage_->UpdateStates();
    }
    // Once a second, the things that change with time alone: "last seen",
    // the subtitle, the pairing button.
    if (++ticks_ % 4 == 0) {
        if (addButton_) {
            const bool pairing = SmartHomeAPI::Instance().IsPairing();
            addButton_->SetText(pairing ? "Searching…" : "Add device");
            addButton_->SetDisabled(pairing);
        }
        if (page_ == Page::Devices) UpdateDevicesTable();
        if (page_ == Page::Home) {
            UpdateInspector();
            RebuildScenesRow();   // scenes made or deleted on the Scenes page or by --scene's store
        }
        if (page_ == Page::Device) devicePage_->Tick();
        if (page_ == Page::Scenes) scenesPage_->Refresh();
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

    climateStat_.value->SetText(s.hasInsideTemperature ? FormatTemperature(s.insideTemperature) : "-");
    climateStat_.detail->SetText(s.heating > 0 ? std::to_string(s.heating) + (s.heating == 1 ? " room heating" : " rooms heating")
                                               : "Heating idle");
    const Tone climate = s.heating > 0 ? kHeat : kClimate;
    PaintToneBadge(climateStat_.badge, climateStat_.icon, climate);

    lightsStat_.value->SetText(std::to_string(s.lightsOn) + " on");
    lightsStat_.detail->SetText("of " + std::to_string(s.lights) + " lights");
    const Tone lights = s.lightsOn > 0 ? kLit : kIdle;
    PaintToneBadge(lightsStat_.badge, lightsStat_.icon, lights);

    securityStat_.value->SetText(s.unlocked == 0 ? "All locked" : std::to_string(s.unlocked) + " unlocked");
    securityStat_.detail->SetText(s.unlocked == 0 ? std::to_string(s.locks) + " locks" : s.firstUnlocked);
    const Tone security = s.unlocked == 0 ? kOpen : kHeat;
    PaintToneBadge(securityStat_.badge, securityStat_.icon, security);
    securityStat_.icon->LoadFromFile(iconsDir_ + (s.unlocked == 0 ? "lock.svg" : "unlock.svg"));

    powerStat_.value->SetText(FormatPower(s.power));
    powerStat_.detail->SetText("metered plugs");
    PaintToneBadge(powerStat_.badge, powerStat_.icon, kLit);

    const bool alarming = s.alerts > 0;
    if (alarming) alertText_->SetText(s.alerts == 1 ? s.firstAlert : s.firstAlert + "  (and " + std::to_string(s.alerts - 1) + " more)");
    if (alertBanner_->IsVisible() != alarming) {
        alertBanner_->SetVisible(alarming);
        roomsColumn_->InvalidateLayout();
    }

    std::string subtitle = TodayText() + "  ·  " + std::to_string(s.devices) + " devices";
    if (s.online < s.devices) subtitle += ", " + std::to_string(s.devices - s.online) + " offline";
    subtitle += alarming ? "  ·  needs attention" : "  ·  all quiet";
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
            style.fontSize = own.fontSize;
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
    topology_->SetOnNodeSelected([this](const std::string& id) {
        std::string name = id;
        for (const DeviceView& v : views_) if (v.info.DeviceId == id) name = v.info.Name;
        networkHint_->SetText(name + " - double-click it, or Open, to see its page");
        networkOpen_->SetDisabled(false);
    });
    topology_->SetOnNodeActivated([this](const std::string& id) { OpenDevice(id); });
    card->AddChild(topology_);

    auto foot = Row("shcNetworkFoot", 10);
    Fixed(foot, -1, 36);
    foot->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    networkHint_ = Text("shcNetworkHint", "Choose a device on the map", 12, Palette::Muted, false, 20);
    Grow(networkHint_);
    networkHint_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    networkOpen_ = MakeButton("shcNetworkOpen", "Open device", ButtonKind::Secondary);
    Fixed(networkOpen_, 130, 36);
    networkOpen_->SetDisabled(true);
    networkOpen_->SetOnClick([this]() {
        if (!topology_->GetSelectedNode().empty()) OpenDevice(topology_->GetSelectedNode());
    });
    foot->AddChild(networkHint_);
    foot->AddChild(networkOpen_);
    card->AddChild(foot);
    page->AddChild(card);
    return page;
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
        button->SetFont("", 14, current ? FontWeight::Bold : FontWeight::Normal);
    }
    switch (page) {
        case Page::Home:
            UpdateSummary();
            break;
        case Page::Devices:
            pageTitle_->SetText("Devices");
            pageSubtitle_->SetText(std::to_string(views_.size()) + " devices in " + std::to_string(RoomsOf(views_).size()) +
                                   " rooms  ·  double-click one to open it");
            UpdateDevicesTable();
            break;
        case Page::Energy:
            pageTitle_->SetText("Energy");
            pageSubtitle_->SetText("What the metered plugs draw, live");
            UpdateEnergy();
            break;
        case Page::Network:
            pageTitle_->SetText("Network");
            pageSubtitle_->SetText("Each device linked to a router of its radio  ·  double-click one to open it");
            topology_->RefreshTopology();
            break;
        case Page::Activity:
            pageTitle_->SetText("Activity");
            pageSubtitle_->SetText("Everything that happened since SmartHome Center opened, newest first");
            if (activityModel_) activityModel_->Changed();
            break;
        case Page::Rooms:
            pageTitle_->SetText("Rooms");
            pageSubtitle_->SetText(roomsPage_->Subtitle());
            roomsPage_->Refresh();
            break;
        case Page::Scenes:
            pageTitle_->SetText("Scenes");
            pageSubtitle_->SetText(scenesPage_->Subtitle());
            scenesPage_->Refresh();
            break;
        case Page::Settings:
            pageTitle_->SetText("Settings");
            pageSubtitle_->SetText(std::string("SmartHome Center ") + SMARTHOMECENTER_VERSION +
                                   (demoHome_ ? "  ·  demo home" : ""));
            settingsPage_->Refresh();
            break;
        case Page::Device:
            // The page's own head names the device.
            pageTitle_->SetText("Device");
            pageSubtitle_->SetText("Its controls, history and details  ·  Back returns to " +
                                   std::string(backPage_ == Page::Rooms ? "Rooms" : backPage_ == Page::Devices ? "Devices"
                                               : backPage_ == Page::Scenes ? "Scenes"
                                               : backPage_ == Page::Network ? "Network" : "Home"));
            break;
        case Page::FirstRun:
            pageTitle_->SetText("Getting started");
            pageSubtitle_->SetText("A minute to set up the home - every step can be changed later");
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
    auto& api = SmartHomeAPI::Instance();
    const auto protocols = api.GetEnabledProtocols();
    if (protocols.empty()) {
        UltraCanvasDialogManager::ShowMessage("No radio is enabled, so there is nothing to search with.",
                                              "Add device", DialogType::Information, DialogButtons::OK, nullptr,
                                              window_.get());
        return;
    }
    if (api.StartPairing(protocols.front(), 60)) {
        Log("SmartHome Center", "", "Looking for new devices - put yours in pairing mode", false);
        addButton_->SetText("Searching…");
        addButton_->SetDisabled(true);
    }
}

void SmartHomeCenterWindow::ActivateScene(const std::string& sceneId, const std::string& name) {
    // The engine logs the activation; the Activity page shows it from there.
    (void)name;
    SmartHomeAPI::Instance().ActivateScene(sceneId);
}

void SmartHomeCenterWindow::ShowAbout() {
    std::string text = std::string("SmartHome Center ") + SMARTHOMECENTER_VERSION +
        "\nUltraCanvas Framework " + UltraCanvas::versionString +
        "\n\nControl the whole home from one window: every device, room, scene and"
        " meter, over Matter, Thread, Zigbee, Z-Wave and KNX - locally, with no cloud.";
    if (demoHome_) text += "\n\nThis is the demo home: simulated devices, no radio.";
    UltraCanvasDialogManager::ShowMessage(text, "About SmartHome Center", DialogType::Information,
                                          DialogButtons::OK, nullptr, window_.get());
}

} // namespace SmartHomeCenter
