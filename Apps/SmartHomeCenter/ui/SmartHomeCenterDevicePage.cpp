// Apps/SmartHomeCenter/ui/SmartHomeCenterDevicePage.cpp
// Version: 0.5.0 - tabs beside the history (SmartHomeCenterDevicePanels.cpp): linked devices, shared with,
//                  device settings; a banner offering a failed device's replacement
// Version: 0.4.0 - type sizes from the theme (Type), its words through Tr
// Version: 0.3.0 - a dark look: the history chart, the badge and the facts take the colours of the look in force
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterControls.h"
#include "SmartHomeCenterPages.h"
#include "SmartHomeCenterStyle.h"

#include "Plugins/Charts/UltraCanvasSpecificChartElements.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <ctime>

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

namespace {

constexpr int64_t kHistorySeconds = 24 * 3600;

// What a reading's number means, for the chart's title and tooltip.
std::string ReadingWords(SmartHomeSensorType type) {
    switch (type) {
        case SmartHomeSensorType::Temperature: return Tr("Temperature");
        case SmartHomeSensorType::Humidity: return Tr("Humidity");
        case SmartHomeSensorType::Power: return TrC("reading", "Power");
        case SmartHomeSensorType::Light: return Tr("Light level");
        case SmartHomeSensorType::Motion:
        case SmartHomeSensorType::Occupancy:
        case SmartHomeSensorType::Contact:
        case SmartHomeSensorType::Water:
        case SmartHomeSensorType::Smoke:
        case SmartHomeSensorType::CarbonMonoxide: return Tr("Raised (1) or at rest (0)");
        default: return Tr("Reading");
    }
}

// A detail's caption, in the reader's language; the English name is the
// key the page looks it up by.
std::string FactWords(const std::string& fact) {
    if (fact == "Room") return TrC("device detail", "Room");
    if (fact == "Type") return TrC("device detail", "Type");
    if (fact == "Model") return TrC("device detail", "Model");
    if (fact == "Made by") return TrC("device detail", "Made by");
    if (fact == "Firmware") return TrC("device detail", "Firmware");
    if (fact == "Serial") return TrC("device detail", "Serial");
    if (fact == "Protocol") return TrC("device detail", "Protocol");
    if (fact == "Security") return TrC("device detail", "Security");
    if (fact == "Battery") return TrC("device detail", "Battery");
    if (fact == "Last seen") return TrC("device detail", "Last seen");
    if (fact == "Id") return TrC("device detail", "Id");
    return fact;
}

} // namespace

DevicePage::DevicePage(PageHost& h) : host(h) {
    controls = std::make_unique<DeviceControls>("shcDev", host.IconsDir(), host.IsDemoHome());
}

DevicePage::~DevicePage() {
    // Work still queued is dropped; what is talking to a device now finishes
    // first (a binding half written would be worse than a wait).
    {
        std::lock_guard<std::mutex> lock(workMutex);
        stopping = true;
        jobs.clear();
    }
    workWake.notify_all();
    if (worker.joinable()) worker.join();
}

std::shared_ptr<UltraCanvasContainer> DevicePage::Build() {
    auto page = Column("shcDevicePage", 16);

    // Head: back, the device's badge, its name and type, its state.
    auto head = Row("shcDevHead", 14);
    Fixed(head, -1, 60);
    head->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto back = MakeButton("shcDevBack", Tr("Back"), ButtonKind::Secondary, 36);
    back->SetIcon(host.IconsDir() + "back.svg");
    back->SetIconSize(16, 16);
    back->SetIconSpacing(6);
    back->SetOnClick([this]() { host.GoBack(); });
    head->AddChild(back);
    badge = Row("shcDevBadge", 0);
    badge->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    badge->SetBorderRadius(27);   // a disc
    Fixed(badge, 54, 54);
    icon = CreateImageElement("shcDevIcon", 28, 28);
    icon->SetFitMode(ImageFitMode::Contain);
    Fixed(icon, 28, 28);
    badge->AddChild(icon);
    head->AddChild(badge);
    auto names = Column("shcDevNames", 2);
    name = Text("shcDevName", "", Type::Title, Palette::Ink, true);
    type = Text("shcDevType", "", Type::Body, Palette::Muted);
    names->AddChild(name);
    names->AddChild(type);
    Grow(names);
    head->AddChild(names);
    status = CreateBadge("shcDevStatus", 0, 0, "", BadgeVariant::Neutral);
    Fixed(status, -1, 22);
    head->AddChild(status);
    page->AddChild(head);

    auto body = Row("shcDevBody", 20, CSSLayout::AlignItems::Stretch);
    Grow(body);

    // Left: controls, then every detail.
    auto left = ScrollColumn("shcDevLeft", 16);
    Fixed(left, 360, -1);
    left->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto controlsCard = Column("shcDevControlsCard", 12);
    Card(controlsCard, 18);
    controlsCard->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    controlsCard->layoutItem.SetFlexShrink(0);
    controlsCard->AddChild(Caption("shcDevControlsCap", Tr("CONTROLS")));
    controlsCard->AddChild(controls->Panel());
    left->AddChild(controlsCard);

    auto details = Column("shcDevDetails", 6);
    Card(details, 18);
    details->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    details->layoutItem.SetFlexShrink(0);
    details->AddChild(Caption("shcDevDetailsCap", Tr("DETAILS")));
    // A form grid: the captions' column as wide as the widest caption in the
    // reader's language, every value starting where it ends, and wrapping.
    auto factsGrid = CreateFormGrid("shcDevFacts", 6.0f, 16.0f);
    factsGrid->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);
    // As wide as its column, said outright: a grid wraps its cells only at a
    // width it knows, and a column measures its children at an at-most one.
    factsGrid->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    for (const char* fact : {"Room", "Type", "Model", "Made by", "Firmware", "Serial", "Protocol", "Security",
                             "Battery", "Last seen", "Id"}) {
        factsGrid->AddChild(Text(std::string("shcDevFactKey_") + fact, FactWords(fact), Type::Body, Palette::Muted));
        auto value = Paragraph(std::string("shcDevFactValue_") + fact, "", Type::Body, Palette::Ink);
        factsGrid->AddChild(value);
        facts.emplace_back(fact, value);
    }
    details->AddChild(factsGrid);
    left->AddChild(details);
    body->AddChild(left);

    // Right: a banner when the device stopped answering, the tabs (history,
    // and what else the device can do), then name, room and removal.
    // It scrolls, as the left one does: with the banner up, the open panel
    // keeps room for its chart or list rather than being squeezed flat.
    auto right = ScrollColumn("shcDevRight", 16);
    Grow(right);
    replaceBanner = BuildReplaceBanner();
    right->AddChild(replaceBanner);
    tabs = CreateSegmentedControl("shcDevTabs", 0, 0, 420, 34);
    tabs->SetWidthMode(SegmentWidthMode::FitContent);
    Fixed(tabs, -1, 34);
    tabs->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    tabs->layoutItem.SetFlexShrink(0);
    tabs->onSegmentSelected = [this](int index) {
        if (index >= 0 && index < static_cast<int>(tabOrder.size())) SelectPanel(tabOrder[static_cast<size_t>(index)]);
    };
    right->AddChild(tabs);
    auto historyCard = Column("shcDevHistory", 8);
    Card(historyCard, 16);
    Grow(historyCard);
    historyTitle = Text("shcDevHistoryTitle", Tr("History"), Type::Heading, Palette::Ink, true);
    // "Ausgelöst (1) oder in Ruhe (0) - letzte 24 Stunden, 6 Messwerte" takes
    // a second line rather than losing its end.
    historyTitle->SetWrap(TextWrap::WrapWord);
    historyTitle->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    historyCard->AddChild(historyTitle);
    chartData = std::make_shared<ChartDataVector>();
    chart = CreateLineChartElement("shcDevChart", 0, 0, 600, 300);
    chart->SetXAxisLabelMode(XAxisLabelMode::DataLabel);
    UltraCanvasThemeFollow::Style(chart, "line", [](UltraCanvasLineChartElement& c, const UltraCanvasTheme&) {
        c.SetLineColor(Palette::Accent());
    });
    chart->SetLineWidth(2.0f);
    chart->SetShowDataPoints(false);
    chart->SetShowValueLabels(false);
    ChartLook(chart, host.IconsDir() + "activity.svg");
    chart->SetDataSource(chartData);
    Grow(chart);
    historyCard->AddChild(chart);
    right->AddChild(historyCard);
    panels[Panel::History] = historyCard;
    panels[Panel::Links] = BuildLinksPanel();
    panels[Panel::Shared] = BuildSharedPanel();
    panels[Panel::Settings] = BuildSettingsPanel();
    for (Panel p : {Panel::Links, Panel::Shared, Panel::Settings}) {
        panels[p]->SetVisible(false);
        right->AddChild(panels[p]);
    }
    // Each panel fills the room there is, and never gets less than this.
    for (auto& [p, panel] : panels) {
        (void)p;
        panel->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(260));
        panel->layoutItem.SetFlexShrink(0);
    }

    auto settings = Column("shcDevSettings", 10);
    Card(settings, 16);
    settings->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    settings->layoutItem.SetFlexShrink(0);
    settings->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    settings->AddChild(Caption("shcDevSettingsCap", Tr("NAME AND ROOM")));
    auto nameRow = Row("shcDevNameRow", 10);
    Fixed(nameRow, -1, 38);
    nameRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto nameLabel = Text("shcDevNameLabel", Tr("Name"), Type::Body, Palette::Muted);
    nameRow->AddChild(nameLabel);
    nameInput = MakeInput("shcDevNameInput", "", Tr("The device's name"));
    Grow(nameInput);
    nameInput->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    nameInput->onEnterPressed = [this](const std::string&) { SaveName(); return true; };
    nameRow->AddChild(nameInput);
    auto save = MakeButton("shcDevNameSave", Tr("Rename"), ButtonKind::Secondary, 36);
    save->SetOnClick([this]() { SaveName(); });
    nameRow->AddChild(save);
    settings->AddChild(nameRow);

    auto roomRow = Row("shcDevRoomRow", 10);
    Fixed(roomRow, -1, 38);
    roomRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto roomLabel = Text("shcDevRoomLabel", Tr("Room"), Type::Body, Palette::Muted);
    roomRow->AddChild(roomLabel);
    roomChoice = std::make_shared<UltraCanvasDropdown>("shcDevRoomChoice", 240, 34);
    Fixed(roomChoice, 240, 34);
    roomChoice->onSelectionChanged = [this](int index, const DropdownItem&) {
        if (fillingRooms || index < 0 || index >= static_cast<int>(roomChoiceIds.size())) return;
        const std::string target = roomChoiceIds[static_cast<size_t>(index)];
        if (SmartHomeAPI::Instance().AssignDeviceToRoom(deviceId, target))
            host.Note(target.empty()
                          ? TrF("Took {0} out of its room", SmartHomeAPI::Instance().GetDevice(deviceId).Name)
                          : TrF("Moved {0} to {1}", SmartHomeAPI::Instance().GetDevice(deviceId).Name,
                                SmartHomeAPI::Instance().GetRoom(target).Name));
    };
    roomRow->AddChild(roomChoice);
    roomRow->AddChild(Spacer("shcDevRoomSpace"));
    auto remove = MakeButton("shcDevRemove", Tr("Remove device"), ButtonKind::Danger, 36);
    remove->SetOnClick([this]() { Remove(); });
    roomRow->AddChild(remove);
    settings->AddChild(roomRow);
    settings->AddChild(Paragraph("shcDevRenameNote",
        Tr("A new name is kept by SmartHome Center; the device itself keeps the one it was given."), Type::Caption,
        Palette::Muted));
    right->AddChild(settings);
    body->AddChild(right);
    page->AddChild(body);
    return page;
}

const DeviceView* DevicePage::View() const { return ViewOf(deviceId); }

const DeviceView* DevicePage::ViewOf(const std::string& id) const {
    for (const DeviceView& v : host.Devices())
        if (v.info.DeviceId == id) return &v;
    return nullptr;
}

void DevicePage::Show(const std::string& id) {
    const bool another = id != deviceId;
    deviceId = id;
    const DeviceView* v = View();
    if (!v) return;
    nameInput->SetText(v->info.Name);
    controls->Build(*v);
    FillRooms();
    LoadHistory();
    if (another) {
        controllers.clear();
        controllersRead = false;
        settingsAsked = false;
        selectedSetting = 0;
        settingsSignature.clear();
        linksSignature.clear();
    }
    ShowPanels();
    UpdateStates();
}

void DevicePage::FillRooms() {
    const DeviceView* v = View();
    fillingRooms = true;
    roomChoice->ClearItems();
    roomChoiceIds.clear();
    int selected = -1;
    for (const auto& room : SmartHomeAPI::Instance().GetRooms()) {
        if (v && room.RoomId == v->info.RoomId) selected = static_cast<int>(roomChoiceIds.size());
        roomChoice->AddItem(room.Name, room.RoomId);
        roomChoiceIds.push_back(room.RoomId);
    }
    if (v && v->info.RoomId.empty()) selected = static_cast<int>(roomChoiceIds.size());
    roomChoice->AddItem(RoomText(""), "");
    roomChoiceIds.push_back("");
    roomChoice->SetSelectedIndex(selected, false);
    fillingRooms = false;
}

void DevicePage::RoomsChanged() {
    if (!deviceId.empty()) FillRooms();
}

void DevicePage::UpdateStates() {
    const DeviceView* v = View();
    if (!v) return;
    if (!controls->Update(*v)) controls->Build(*v);
    const Tone tone = ToneOf(*v);
    icon->LoadFromFile(host.IconsDir() + v->icon + ".svg");
    PaintDeviceBadge(badge, icon, *v);
    name->SetText(v->info.Name);
    type->SetText(v->typeName + " · " + RoomText(v->info.Room));
    status->SetText(v->state);
    status->SetVariant(StatusVariant(*v));
    for (auto& [fact, label] : facts) {
        std::string text;
        if (fact == "Room") text = RoomText(v->info.Room);
        else if (fact == "Type") text = v->typeName;
        else if (fact == "Model") text = v->info.Model;
        else if (fact == "Made by") text = v->info.Manufacturer;
        else if (fact == "Firmware") text = v->info.FirmwareVersion;
        else if (fact == "Serial") text = v->info.SerialNumber;
        else if (fact == "Protocol") text = v->info.Protocol == SmartHomeProtocolType::Simulated
                                          ? Tr("Simulated (demo home)") : ProtocolTypeToString(v->info.Protocol);
        else if (fact == "Security") text = SecurityText(v->info.Security);
        else if (fact == "Battery") text = v->battery >= 0 ? FormatPercent(v->battery) : Tr("Mains powered");
        else if (fact == "Last seen") text = AgoText(v->info.LastSeen);
        else if (fact == "Id") text = v->info.DeviceId;
        label->SetText(text.empty() ? std::string(kNoValue) : text);
        Ink(label, fact == "Battery" && v->battery >= 0 && v->battery < 15 ? Palette::Alarm : Palette::Ink);
    }
    RefreshLinks(false);
    FillSettings(false);
    UpdateReplaceBanner();
    // The room may have changed elsewhere.
    if (!fillingRooms) {
        for (size_t i = 0; i < roomChoiceIds.size(); ++i) {
            if (roomChoiceIds[i] == v->info.RoomId && roomChoice->GetSelectedIndex() != static_cast<int>(i)) {
                fillingRooms = true;
                roomChoice->SetSelectedIndex(static_cast<int>(i), false);
                fillingRooms = false;
            }
        }
    }
}

void DevicePage::Tick() {
    // History is recorded at most every few seconds; half a minute keeps the
    // chart current without redrawing it all the time.
    if (++ticks % 30 == 0) LoadHistory();
    UpdateStates();
    UpdateSettingsStatus();
}

void DevicePage::LoadHistory() {
    auto& api = SmartHomeAPI::Instance();
    const int64_t now = NowSeconds();
    const auto readings = api.GetSensorHistory(deviceId, static_cast<uint64_t>(now - kHistorySeconds) * 1000, UINT64_MAX);
    std::vector<ChartDataPoint> points;
    SmartHomeSensorType kind = SmartHomeSensorType::Unknown;
    std::string unit;
    for (const auto& r : readings) {
        kind = r.Type;
        unit = r.Unit;
        const double y = (r.Type == SmartHomeSensorType::Motion || r.Type == SmartHomeSensorType::Contact ||
                          r.Type == SmartHomeSensorType::Water || r.Type == SmartHomeSensorType::Smoke ||
                          r.Type == SmartHomeSensorType::Occupancy || r.Type == SmartHomeSensorType::CarbonMonoxide)
                         ? (r.Triggered ? 1.0 : 0.0) : static_cast<double>(r.Value);
        points.emplace_back(static_cast<double>(points.size()), y, 0.0,
                            ShortClockText(static_cast<int64_t>(r.Timestamp / 1000)), 0.0);
    }
    // A floor under the axis, so a steady room reads as steady rather than
    // as its sensor's last digit swinging across the whole chart.
    double span = 1.0;   // events: 0 and 1
    switch (kind) {
        case SmartHomeSensorType::Temperature: span = 2.0; break;     // °C
        case SmartHomeSensorType::Humidity: span = 10.0; break;       // %
        case SmartHomeSensorType::Power: span = 20.0; break;          // W
        case SmartHomeSensorType::Light: span = 50.0; break;          // lx
        default: break;
    }
    chart->SetMinimumValueSpan(span);
    chartData->LoadFromArray(points);
    chart->SetDataSource(chartData);
    if (points.empty()) {
        historyTitle->SetText(Tr("History"));
        if (!api.IsStoreOpen()) chart->SetEmptyMessage(Tr("No history"), Tr("The home's data file is not open, so nothing is recorded."));
        else chart->SetEmptyMessage(Tr("No history yet"),
                                    Tr("Temperatures, humidity, power and sensor events are recorded as they change."));
    } else {
        const std::string what = ReadingWords(kind) +
                                 (unit.empty() || kind == SmartHomeSensorType::Motion ? "" : " (" + unit + ")");
        historyTitle->SetText(LocalisationDetail::Substitute(
            TrN("{0} - last 24 hours, {n} reading", "{0} - last 24 hours, {n} readings",
                static_cast<long long>(points.size())), {what}));
    }
}

void DevicePage::SaveName() {
    const std::string wanted = nameInput->GetText();
    const DeviceView* v = View();
    if (!v || wanted.empty() || wanted == v->info.Name) return;
    const std::string old = v->info.Name;
    if (SmartHomeAPI::Instance().RenameDevice(deviceId, wanted)) host.Note(TrF("Renamed {0} to {1}", old, wanted));
}

void DevicePage::Remove() {
    const DeviceView* v = View();
    if (!v) return;
    const std::string id = deviceId, deviceName = v->info.Name;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Remove {0} from the home? It stops being controlled here until it is added again.", deviceName),
        Tr("Remove device"), [this, id, deviceName](bool confirmed) {
            if (!confirmed) return;
            if (SmartHomeAPI::Instance().RemoveDevice(id)) host.Note(TrF("Removed {0}", deviceName));
            host.GoBack();
        }, host.DialogParent());
}

} // namespace SmartHomeCenter
