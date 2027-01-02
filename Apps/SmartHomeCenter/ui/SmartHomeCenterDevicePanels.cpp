// Apps/SmartHomeCenter/ui/SmartHomeCenterDevicePanels.cpp
// The tabs beside a device's history, and the banner over them when the
// device stopped answering - the parts of DevicePage that talk to the
// device itself rather than read its state:
//
//   Linked devices  - a switch or sensor bound to a light switches it
//                     directly, with no hub between them (BindDevices);
//                     a light shows what switches it.
//   Shared with     - the other apps and hubs the device is on (Matter's
//                     fabrics), each but this one removable.
//   Device settings - the settings the device keeps itself (Z-Wave
//                     configuration parameters): read, listed, set.
//   Replace         - a failed device's place given to a new one, which
//                     keeps its name, room, scenes and automations.
//
// Whatever waits for a device runs on the page's own thread, one thing after
// another (Run), and its outcome is applied on the UI thread by Poll().
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterDemo.h"
#include "SmartHomeCenterPages.h"
#include "SmartHomeCenterStyle.h"

#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

// The settings as a table: number, name, value, range.
class DeviceSettingsModel : public IListModel {
public:
    void Set(std::vector<SmartHomeDeviceParameter> list, std::function<std::string(const std::string&)> shown) {
        rows = std::move(list);
        words = std::move(shown);
        NotifyDataChanged();
    }
    const SmartHomeDeviceParameter* At(int row) const {
        return row >= 0 && row < static_cast<int>(rows.size()) ? &rows[static_cast<size_t>(row)] : nullptr;
    }
    int RowOf(int number) const {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].Number == number) return static_cast<int>(i);
        return -1;
    }
    int GetRowCount() const override { return static_cast<int>(rows.size()); }
    int GetColumnCount() const override { return 4; }
    ListColumnDef GetColumnDef(int column) const override {
        const ListColumnDef columns[] = {{TrC("device setting", "No."), 48}, {Tr("Setting"), 220},
                                         {TrC("device setting", "Value"), 80}, {TrC("device setting", "Range"), 140}};
        return columns[std::clamp(column, 0, 3)];
    }
    ListDataValue GetData(const ListIndex& index, ListDataRole role) const override {
        const SmartHomeDeviceParameter* p = At(index.row);
        if (!p || role != ListDataRole::DisplayRole) return {};
        switch (index.column) {
            case 0: return std::to_string(p->Number);
            case 1: return NameOf(*p);
            case 2: return p->HasValue ? std::to_string(p->Value) : std::string(kNoValue);
            case 3:
                if (p->ReadOnly) return TrC("device setting", "Read-only");
                if (!p->HasRange) return std::string(kNoValue);
                return TrF("{0} to {1}", std::to_string(p->Min), std::to_string(p->Max));
            default: return {};
        }
    }
    bool SetData(const ListIndex&, ListDataRole, const ListDataValue&) override { return false; }

    std::string NameOf(const SmartHomeDeviceParameter& p) const {
        if (p.Name.empty()) return TrF("Parameter {0}", std::to_string(p.Number));
        return words ? words(p.Name) : p.Name;
    }

private:
    std::vector<SmartHomeDeviceParameter> rows;
    std::function<std::string(const std::string&)> words;
};

namespace {

bool HasTag(const DeviceView& v, const char* tag) {
    return std::find(v.info.Capabilities.begin(), v.info.Capabilities.end(), tag) != v.info.Capabilities.end();
}

// What a binding can switch: anything with an on/off of its own.
bool Switchable(const DeviceView& v) {
    const auto c = v.info.Category;
    return c == SmartHomeDeviceCategory::Light || c == SmartHomeDeviceCategory::Plug ||
           c == SmartHomeDeviceCategory::Switch;
}

// A whole number as a person types it: digits, an optional sign, spaces around.
bool ParseWhole(std::string text, int64_t& out) {
    text.erase(0, text.find_first_not_of(" \t"));
    text.erase(text.find_last_not_of(" \t") + 1);
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno != 0 || !end || *end != '\0') return false;
    out = value;
    return true;
}

// The maker of another app, by its Matter vendor id, where it is certain;
// the CSA's test ids say so. Empty for the rest.
std::string MakerName(uint16_t vendor) {
    if (vendor == 0x6006) return "Google";
    if (vendor >= 0xFFF1 && vendor <= 0xFFF4) return Tr("A test app");
    return std::string();
}

// A row of a tab's list: a name, a muted line under it, an action at the end.
std::shared_ptr<UltraCanvasContainer> ListRow(const std::string& id, const std::string& title,
                                              const std::string& detail,
                                              const std::shared_ptr<UltraCanvasButton>& action) {
    auto row = Row(id, 12);
    Fixed(row, -1, -1);
    row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    row->SetPadding(8, 10, 8, 10);
    Fill(row, Palette::Canvas);
    row->SetBorderRadius(8);
    auto words = Column(id + "Words", 2);
    Grow(words);
    auto name = Paragraph(id + "Name", title, Type::Body, Palette::Ink);
    words->AddChild(name);
    if (!detail.empty()) words->AddChild(Paragraph(id + "Detail", detail, Type::Caption, Palette::Muted));
    row->AddChild(words);
    if (action) row->AddChild(action);
    return row;
}

} // namespace

// ===== THE PAGE'S THREAD =====

void DevicePage::Run(std::function<std::function<void()>()> job) {
    {
        std::lock_guard<std::mutex> lock(workMutex);
        if (stopping) return;
        jobs.push_back(std::move(job));
        if (!worker.joinable()) {
            worker = std::thread([this] {
                for (;;) {
                    std::function<std::function<void()>()> next;
                    {
                        std::unique_lock<std::mutex> lock(workMutex);
                        workWake.wait(lock, [this] { return stopping || !jobs.empty(); });
                        if (stopping) return;
                        next = std::move(jobs.front());
                        jobs.pop_front();
                    }
                    std::function<void()> then = next();
                    std::lock_guard<std::mutex> lock(workMutex);
                    if (then) finished.push_back(std::move(then));
                    else finished.push_back([] {});
                }
            });
        }
    }
    ++pending;
    workWake.notify_one();
}

void DevicePage::Poll() {
    std::vector<std::function<void()>> done;
    {
        std::lock_guard<std::mutex> lock(workMutex);
        done.swap(finished);
    }
    for (auto& then : done) {
        --pending;
        then();
    }
}

std::string DevicePage::Shown(const std::string& text) const {
    return host.IsDemoHome() ? DemoDeviceText(text) : text;
}

// ===== THE TABS =====

void DevicePage::ShowPanels() {
    const DeviceView* v = View();
    tabOrder = {Panel::History};
    if (v) {
        if (HasTag(*v, "binding") || !ControlledBy().empty()) tabOrder.push_back(Panel::Links);
        if (HasTag(*v, "controllers")) tabOrder.push_back(Panel::Shared);
        if (HasTag(*v, "settings")) tabOrder.push_back(Panel::Settings);
    }
    tabs->ClearSegments();
    for (Panel p : tabOrder) {
        switch (p) {
            case Panel::History: tabs->AddSegment(Tr("History")); break;
            case Panel::Links: tabs->AddSegment(Tr("Linked devices")); break;
            case Panel::Shared: tabs->AddSegment(Tr("Shared with")); break;
            case Panel::Settings: tabs->AddSegment(Tr("Device settings")); break;
        }
    }
    // Only the history: no tabs to choose between.
    tabs->SetVisible(tabOrder.size() > 1);
    // The same tab as on the last device, where this one has it.
    SelectPanel(std::find(tabOrder.begin(), tabOrder.end(), panel) != tabOrder.end() ? panel : Panel::History);
}

void DevicePage::SelectPanel(Panel which) {
    panel = which;
    for (auto& [p, container] : panels) container->SetVisible(p == which);
    const auto at = std::find(tabOrder.begin(), tabOrder.end(), which);
    if (at != tabOrder.end() && tabs->GetSelectedIndex() != static_cast<int>(at - tabOrder.begin()))
        tabs->SetSelectedIndex(static_cast<int>(at - tabOrder.begin()));
    if (which == Panel::Links) RefreshLinks(true);
    if (which == Panel::Shared && !controllersRead) LoadControllers();
    if (which == Panel::Settings) {
        FillSettings(true);
        UpdateSettingsStatus();
    }
}

// ===== LINKED DEVICES =====

std::shared_ptr<UltraCanvasContainer> DevicePage::BuildLinksPanel() {
    auto card = Column("shcDevLinks", 10);
    Card(card, 16);
    Grow(card);
    linksIntro = Paragraph("shcDevLinksIntro", "", Type::Body, Palette::Muted);
    card->AddChild(linksIntro);
    linksList = ScrollColumn("shcDevLinksList", 6);
    Grow(linksList);
    card->AddChild(linksList);

    // Link to another device: a dropdown of what this one can switch. It
    // wraps where a language's words do not fit one line.
    linkRow = Row("shcDevLinkRow", 10);
    Fixed(linkRow, -1, -1);
    linkRow->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    linkRow->layout.SetFlexGap(8, 10);
    linkRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto label = Text("shcDevLinkLabel", Tr("Link to"), Type::Body, Palette::Muted);
    label->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    linkRow->AddChild(label);
    linkChoice = std::make_shared<UltraCanvasDropdown>("shcDevLinkChoice", 260, 34);
    Fixed(linkChoice, 260, 34);
    linkChoice->layoutItem.SetFlexShrink(1);
    CSSLayout::BoxConstraints narrowest;
    narrowest.minWidth = CSSLayout::Dimension::Px(160);
    linkChoice->boxConstraints = narrowest;
    linkRow->AddChild(linkChoice);
    linkButton = MakeButton("shcDevLinkGo", TrC("device link", "Link"), ButtonKind::Primary, 36);
    linkButton->SetOnClick([this]() { Link(); });
    linkRow->AddChild(linkButton);
    card->AddChild(linkRow);
    linksStatus = Paragraph("shcDevLinksStatus", "", Type::Caption, Palette::Muted);
    card->AddChild(linksStatus);
    return card;
}

std::vector<std::string> DevicePage::ControlledBy() const {
    std::vector<std::string> sources;
    const DeviceView* v = View();
    if (!v) return sources;
    auto& api = SmartHomeAPI::Instance();
    for (const DeviceView& other : host.Devices()) {
        if (other.info.DeviceId == deviceId || other.info.Protocol != v->info.Protocol || !HasTag(other, "binding"))
            continue;
        const auto targets = api.GetBindings(other.info.DeviceId);
        if (std::find(targets.begin(), targets.end(), deviceId) != targets.end()) sources.push_back(other.info.DeviceId);
    }
    return sources;
}

void DevicePage::RefreshLinks(bool force) {
    const DeviceView* v = View();
    if (!v || (!force && panel != Panel::Links)) return;
    auto& api = SmartHomeAPI::Instance();
    const bool source = HasTag(*v, "binding");
    const std::vector<std::string> targets = source ? api.GetBindings(deviceId) : std::vector<std::string>{};
    const std::vector<std::string> sources = ControlledBy();
    // Rebuilt only when what it shows changed: names, links, choices.
    std::string signature = v->info.Name + "|" + (pending > 0 ? "busy" : "") + "|";
    for (const auto& t : targets) signature += t + ",";
    signature += "|";
    for (const auto& s : sources) signature += s + ",";
    for (const DeviceView& d : host.Devices()) signature += d.info.DeviceId + ":" + d.info.Name + ";";
    if (!force && signature == linksSignature) return;
    linksSignature = signature;

    linksIntro->SetText(source ? TrF("{0} switches these directly, with no hub in between: they keep working while "
                                     "this computer is off.", v->info.Name)
                               : TrF("{0} is switched directly by these, with no hub in between.", v->info.Name));
    linksList->ClearChildren();
    int n = 0;
    auto addRow = [&](const std::string& source, const std::string& target, const std::string& other) {
        const DeviceView* o = ViewOf(other);
        auto unlink = MakeButton("shcDevUnlink" + std::to_string(n), Tr("Unlink"), ButtonKind::Secondary, 32);
        unlink->SetDisabled(pending > 0);
        unlink->SetOnClick([this, source, target]() { Unlink(source, target); });
        linksList->AddChild(ListRow("shcDevLink" + std::to_string(n++), o ? o->info.Name : other,
                                    o ? o->typeName + " · " + RoomText(o->info.Room) : std::string(), unlink));
    };
    for (const auto& t : targets) addRow(deviceId, t, t);
    for (const auto& s : sources) addRow(s, deviceId, s);
    if (n == 0) linksList->AddChild(Paragraph("shcDevLinksNone", Tr("Not linked to any device yet."), Type::Body,
                                              Palette::Muted));

    // What it can be linked to: a light, plug or switch on its own network
    // not linked yet - those in its own room first, the likeliest.
    linkRow->SetVisible(source);
    linkChoice->ClearItems();
    linkChoiceIds.clear();
    if (source) {
        for (const bool sameRoom : {true, false}) {
            for (const DeviceView& d : host.Devices()) {
                if (d.info.DeviceId == deviceId || d.info.Protocol != v->info.Protocol || !Switchable(d)) continue;
                if ((d.info.RoomId == v->info.RoomId) != sameRoom) continue;
                if (std::find(targets.begin(), targets.end(), d.info.DeviceId) != targets.end()) continue;
                linkChoice->AddItem(d.info.Name + " · " + RoomText(d.info.Room), d.info.DeviceId);
                linkChoiceIds.push_back(d.info.DeviceId);
            }
        }
        if (!linkChoiceIds.empty()) linkChoice->SetSelectedIndex(0, false);
    }
    linkChoice->SetDisabled(linkChoiceIds.empty());
    linkButton->SetDisabled(linkChoiceIds.empty() || pending > 0);
    if (pending > 0) linksStatus->SetText(Tr("Talking to the device…"));
    else if (source && linkChoiceIds.empty())
        linksStatus->SetText(Tr("There is no other light, plug or switch on its network to link to."));
    else linksStatus->SetText("");
}

void DevicePage::Link() {
    const int index = linkChoice->GetSelectedIndex();
    if (index < 0 || index >= static_cast<int>(linkChoiceIds.size()) || pending > 0) return;
    const std::string source = deviceId, target = linkChoiceIds[static_cast<size_t>(index)];
    const DeviceView* s = ViewOf(source);
    const DeviceView* t = ViewOf(target);
    const std::string sourceName = s ? s->info.Name : source, targetName = t ? t->info.Name : target;
    Run([this, source, target, sourceName, targetName]() -> std::function<void()> {
        const bool done = SmartHomeAPI::Instance().BindDevices(source, target);
        return [this, done, sourceName, targetName]() {
            host.Note(done ? TrF("Linked {0} to {1}", sourceName, targetName)
                           : TrF("Could not link {0} to {1}: the device refused, or did not answer.", sourceName,
                                 targetName));
            RefreshLinks(true);
        };
    });
    RefreshLinks(true);
}

void DevicePage::Unlink(const std::string& source, const std::string& target) {
    if (pending > 0) return;
    const DeviceView* s = ViewOf(source);
    const DeviceView* t = ViewOf(target);
    const std::string sourceName = s ? s->info.Name : source, targetName = t ? t->info.Name : target;
    Run([this, source, target, sourceName, targetName]() -> std::function<void()> {
        const bool done = SmartHomeAPI::Instance().UnbindDevices(source, target);
        return [this, done, sourceName, targetName]() {
            host.Note(done ? TrF("Unlinked {0} from {1}", sourceName, targetName)
                           : TrF("Could not unlink {0} from {1}: the device refused, or did not answer.", sourceName,
                                 targetName));
            RefreshLinks(true);
        };
    });
    RefreshLinks(true);
}

// ===== SHARED WITH =====

std::shared_ptr<UltraCanvasContainer> DevicePage::BuildSharedPanel() {
    auto card = Column("shcDevShared", 10);
    Card(card, 16);
    Grow(card);
    card->AddChild(Paragraph("shcDevSharedIntro",
                             Tr("Other apps and hubs this device was shared with control it too. Remove one to take "
                                "the device away from it."),
                             Type::Body, Palette::Muted));
    sharedList = ScrollColumn("shcDevSharedList", 6);
    Grow(sharedList);
    card->AddChild(sharedList);
    auto foot = Row("shcDevSharedFoot", 10);
    Fixed(foot, -1, -1);
    foot->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    sharedStatus = Paragraph("shcDevSharedStatus", "", Type::Caption, Palette::Muted);
    Grow(sharedStatus);
    foot->AddChild(sharedStatus);
    sharedReload = MakeButton("shcDevSharedReload", Tr("Ask again"), ButtonKind::Secondary, 34);
    sharedReload->SetOnClick([this]() { LoadControllers(); });
    foot->AddChild(sharedReload);
    card->AddChild(foot);
    return card;
}

void DevicePage::LoadControllers() {
    controllersRead = true;
    const std::string id = deviceId;
    sharedStatus->SetText(Tr("Asking the device…"));
    sharedReload->SetDisabled(true);
    Run([this, id]() -> std::function<void()> {
        auto list = SmartHomeAPI::Instance().GetDeviceControllers(id);
        return [this, id, list]() {
            if (id != deviceId) return;
            controllers = list;
            FillControllers();
        };
    });
}

void DevicePage::FillControllers() {
    sharedList->ClearChildren();
    sharedReload->SetDisabled(pending > 0);
    const DeviceView* v = View();
    const std::string deviceName = v ? v->info.Name : deviceId;
    int n = 0;
    for (const SmartHomeDeviceController& c : controllers) {
        const std::string name = c.IsThisApp ? Tr("SmartHome Center")
                                 : c.Name.empty() ? Tr("An app that gave no name") : Shown(c.Name);
        std::string detail;
        if (c.IsThisApp) detail = Tr("This app");
        else if (const std::string maker = MakerName(c.VendorId); !maker.empty()) detail = TrF("Made by {0}", maker);
        std::shared_ptr<UltraCanvasButton> remove;
        if (!c.IsThisApp) {
            remove = MakeButton("shcDevSharedRemove" + std::to_string(n), Tr("Remove"), ButtonKind::Danger, 32);
            remove->SetDisabled(pending > 0);
            remove->SetOnClick([this, c]() { RemoveController(c); });
        }
        sharedList->AddChild(ListRow("shcDevShared" + std::to_string(n++), name, detail, remove));
    }
    if (controllers.empty()) {
        sharedStatus->SetText(Tr("The device did not answer. It may be off or out of reach."));
    } else {
        const auto others = std::count_if(controllers.begin(), controllers.end(),
                                          [](const auto& c) { return !c.IsThisApp; });
        sharedStatus->SetText(others == 0 ? TrF("{0} is shared with no other app.", deviceName)
                                          : TrN("Shared with {n} other app", "Shared with {n} other apps",
                                                static_cast<long long>(others)));
    }
}

void DevicePage::RemoveController(const SmartHomeDeviceController& controller) {
    const DeviceView* v = View();
    if (!v || pending > 0) return;
    const std::string id = deviceId, deviceName = v->info.Name;
    const std::string appName = controller.Name.empty() ? Tr("An app that gave no name") : Shown(controller.Name);
    const int index = controller.Index;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Take {0} away from {1}? That app stops controlling it until the device is shared with it again.",
            deviceName, appName),
        Tr("Remove app"), [this, id, index, deviceName, appName, alive = std::weak_ptr<bool>(lifeToken)](bool confirmed) {
            if (alive.expired()) return;
            if (!confirmed) return;
            sharedStatus->SetText(Tr("Talking to the device…"));
            Run([this, id, index, deviceName, appName]() -> std::function<void()> {
                auto& api = SmartHomeAPI::Instance();
                const bool done = api.RemoveDeviceController(id, index);
                auto list = api.GetDeviceControllers(id);
                return [this, id, done, list, deviceName, appName]() {
                    host.Note(done ? TrF("Took {0} away from {1}", deviceName, appName)
                                   : TrF("Could not take {0} away from {1}: the device refused, or did not answer.",
                                         deviceName, appName));
                    if (id != deviceId) return;
                    controllers = list;
                    FillControllers();
                };
            });
        }, host.DialogParent());
}

// ===== DEVICE SETTINGS =====

std::shared_ptr<UltraCanvasContainer> DevicePage::BuildSettingsPanel() {
    // It scrolls: a setting's help, its value and the list take more than a
    // small window leaves beside the controls.
    auto card = ScrollColumn("shcDevSettingsPanel", 10);
    Card(card, 16);
    Grow(card);
    card->AddChild(Paragraph("shcDevSettingsIntro",
                             Tr("Settings the device keeps itself. Where it gives one no name, the device's manual "
                                "says what its number does."),
                             Type::Body, Palette::Muted));
    auto head = Row("shcDevSettingsHead", 10);
    Fixed(head, -1, -1);
    head->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    settingsStatus = Paragraph("shcDevSettingsStatus", "", Type::Caption, Palette::Muted);
    Grow(settingsStatus);
    head->AddChild(settingsStatus);
    settingsRead = MakeButton("shcDevSettingsRead", Tr("Read from the device"), ButtonKind::Secondary, 34);
    settingsRead->SetOnClick([this]() { ReadSettings(0); });
    head->AddChild(settingsRead);
    card->AddChild(head);

    settingsModel = std::make_shared<DeviceSettingsModel>();
    settingsList = std::make_shared<UltraCanvasListView>("shcDevSettingsList", 0, 0, 500, 200);
    settingsList->SetModel(settingsModel);
    StyleTable(settingsList);
    settingsList->SetShowHeader(true);
    settingsList->SetRowHeight(30);
    settingsList->onSelectionChanged = [this](const std::vector<int>&) {
        SelectSetting(settingsList->GetSelection() ? settingsList->GetSelection()->GetCurrentRow() : -1);
    };
    Fixed(settingsList, -1, 160);
    settingsList->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    settingsList->layoutItem.SetFlexShrink(0);
    card->AddChild(settingsList);

    // The chosen setting: what it is, and a new value for it.
    settingEditor = Column("shcDevSettingEditor", 6);
    settingEditor->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    settingEditor->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    settingEditor->layoutItem.SetFlexShrink(0);
    settingTitle = Text("shcDevSettingTitle", "", Type::Body, Palette::Ink, true);
    settingEditor->AddChild(settingTitle);
    settingInfo = Paragraph("shcDevSettingInfo", "", Type::Caption, Palette::Muted);
    settingEditor->AddChild(settingInfo);
    auto valueRow = Row("shcDevSettingValueRow", 10);
    Fixed(valueRow, -1, 36);
    valueRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    valueRow->AddChild(Text("shcDevSettingValueLabel", TrC("device setting", "Value"), Type::Body, Palette::Muted));
    settingValue = MakeInput("shcDevSettingValue", "", "");
    Fixed(settingValue, 120, 34);
    settingValue->onEnterPressed = [this](const std::string&) { SaveSetting(); return true; };
    valueRow->AddChild(settingValue);
    settingSave = MakeButton("shcDevSettingSave", TrC("device setting", "Set"), ButtonKind::Primary, 34);
    settingSave->SetOnClick([this]() { SaveSetting(); });
    valueRow->AddChild(settingSave);
    settingError = Text("shcDevSettingError", "", Type::Caption, Palette::Alarm);
    Grow(settingError);
    valueRow->AddChild(settingError);
    settingEditor->AddChild(valueRow);
    card->AddChild(settingEditor);

    // An older device lists none: read one by the number its manual gives.
    byNumber = Row("shcDevSettingByNumber", 10);
    Fixed(byNumber, -1, 36);
    byNumber->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    byNumber->AddChild(Text("shcDevSettingNumberLabel", Tr("Read setting number"), Type::Body, Palette::Muted));
    settingNumber = MakeInput("shcDevSettingNumber", "", "1-255");
    Fixed(settingNumber, 90, 34);
    auto readOne = [this]() {
        int64_t number = 0;
        if (!ParseWhole(settingNumber->GetText(), number) || number < 1 || number > 255) {
            settingsStatus->SetText(TrF("Enter a number from {0} to {1}.", "1", "255"));
            return;
        }
        ReadSettings(static_cast<int>(number));
    };
    settingNumber->onEnterPressed = [readOne](const std::string&) { readOne(); return true; };
    byNumber->AddChild(settingNumber);
    auto readButton = MakeButton("shcDevSettingNumberRead", TrC("device setting", "Read"), ButtonKind::Secondary, 34);
    readButton->SetOnClick(readOne);
    byNumber->AddChild(readButton);
    byNumber->SetVisible(false);
    card->AddChild(byNumber);
    return card;
}

void DevicePage::FillSettings(bool force) {
    if (!force && panel != Panel::Settings) return;
    auto list = SmartHomeAPI::Instance().GetDeviceParameters(deviceId);
    std::string signature;
    for (const auto& p : list)
        signature += std::to_string(p.Number) + "=" + (p.HasValue ? std::to_string(p.Value) : "?") + p.Name + ";";
    if (!force && signature == settingsSignature) return;
    settingsSignature = signature;
    settingsModel->Set(std::move(list), [this](const std::string& text) { return Shown(text); });
    // The same setting stays chosen when the list is read again.
    const int row = settingsModel->RowOf(selectedSetting);
    if (auto* selection = settingsList->GetSelection(); selection && row >= 0) selection->Select(row);
    SelectSetting(row);
    UpdateSettingsStatus();
}

void DevicePage::UpdateSettingsStatus() {
    if (panel != Panel::Settings || !settingsStatus) return;
    auto& api = SmartHomeAPI::Instance();
    const int count = settingsModel->GetRowCount();
    const DeviceView* v = View();
    const bool asleep = v && v->battery >= 0;
    settingsRead->SetDisabled(pending > 0);
    const bool reading = pending > 0 || api.IsReadingDeviceParameters(deviceId);
    // By number only where the device listed none: an older one.
    byNumber->SetVisible(settingsAsked && !reading && count == 0);
    if (reading) {
        settingsStatus->SetText(asleep ? Tr("Reading the settings… A battery device answers when it next wakes up.")
                                       : Tr("Reading the settings…"));
    } else if (count > 0) {
        settingsStatus->SetText(TrN("{n} setting", "{n} settings", count));
    } else if (settingsAsked) {
        settingsStatus->SetText(Tr("The device listed no settings. Read one by the number its manual gives."));
    } else {
        settingsStatus->SetText(Tr("None read yet."));
    }
}

void DevicePage::SelectSetting(int row) {
    const SmartHomeDeviceParameter* p = settingsModel->At(row);
    settingEditor->SetVisible(p != nullptr);
    settingError->SetText("");
    if (!p) {
        selectedSetting = 0;
        return;
    }
    const bool another = p->Number != selectedSetting;
    selectedSetting = p->Number;
    settingTitle->SetText(TrF("{0} (number {1})", settingsModel->NameOf(*p), std::to_string(p->Number)));
    std::string info = p->Info.empty() ? std::string() : Shown(p->Info);
    if (p->HasRange && !p->ReadOnly) {
        const std::string range = TrF("From {0} to {1}, at first {2}.", std::to_string(p->Min), std::to_string(p->Max),
                                      std::to_string(p->Default));
        info = info.empty() ? range : info + " " + range;
    }
    if (p->ReadOnly) info = info.empty() ? Tr("The device only reports this one.") : info + " " + Tr("The device only reports this one.");
    settingInfo->SetText(info);
    if (another || settingValue->GetText().empty()) settingValue->SetText(p->HasValue ? std::to_string(p->Value) : "");
    settingValue->SetDisabled(p->ReadOnly);
    settingSave->SetDisabled(p->ReadOnly || pending > 0);
}

void DevicePage::ReadSettings(int number) {
    if (pending > 0) return;
    const std::string id = deviceId;
    settingsAsked = true;
    Run([this, id, number]() -> std::function<void()> {
        const bool asked = SmartHomeAPI::Instance().RefreshDeviceParameters(id, number);
        return [this, id, asked, number]() {
            if (id != deviceId) return;
            if (!asked) {
                settingsStatus->SetText(number > 0 ? TrF("The device has no setting {0}, or did not answer.",
                                                         std::to_string(number))
                                                   : Tr("The device did not answer. It may be off or out of reach."));
                settingsRead->SetDisabled(false);
                return;
            }
            if (number > 0) selectedSetting = number;
            UpdateSettingsStatus();
        };
    });
    UpdateSettingsStatus();
}

void DevicePage::SaveSetting() {
    const SmartHomeDeviceParameter* p = settingsModel->At(settingsModel->RowOf(selectedSetting));
    if (!p || p->ReadOnly || pending > 0) return;
    int64_t value = 0;
    if (!ParseWhole(settingValue->GetText(), value)) {
        settingError->SetText(Tr("Enter a whole number."));
        return;
    }
    if (p->HasRange && (value < p->Min || value > p->Max)) {
        settingError->SetText(TrF("Enter a number from {0} to {1}.", std::to_string(p->Min), std::to_string(p->Max)));
        return;
    }
    settingError->SetText("");
    const std::string id = deviceId, setting = settingsModel->NameOf(*p);
    const DeviceView* v = View();
    const std::string deviceName = v ? v->info.Name : id;
    const int number = p->Number;
    settingSave->SetDisabled(true);
    Run([this, id, number, value, setting, deviceName]() -> std::function<void()> {
        const bool done = SmartHomeAPI::Instance().SetDeviceParameter(id, number, value);
        return [this, id, done, value, setting, deviceName]() {
            host.Note(done ? TrF("Set {0} of {1} to {2}", setting, deviceName, std::to_string(value))
                           : TrF("{0} did not take the new value for {1}", deviceName, setting));
            if (id != deviceId) return;
            if (!done) settingError->SetText(Tr("The device did not take it."));
            FillSettings(true);
        };
    });
}

// ===== A FAILED DEVICE =====

std::shared_ptr<UltraCanvasContainer> DevicePage::BuildReplaceBanner() {
    auto banner = Row("shcDevReplace", 14);
    Fixed(banner, -1, -1);
    banner->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    banner->layoutItem.SetFlexShrink(0);
    banner->SetPadding(12, 16, 12, 16);
    UltraCanvasThemeFollow::Style(banner, "tone", [](UltraCanvasContainer& b, const UltraCanvasTheme&) {
        b.SetBackgroundColor(kAlarm.Soft());
        b.SetBorders(1.0f, kAlarm.Edge(), 12.0f);
    });
    auto words = Column("shcDevReplaceWords", 4);
    Grow(words);
    words->AddChild(Text("shcDevReplaceTitle", Tr("This device has stopped answering"), Type::Body, Palette::Alarm, true));
    replaceText = Paragraph("shcDevReplaceText", "", Type::Caption, Palette::Ink);
    words->AddChild(replaceText);
    banner->AddChild(words);
    replaceButton = MakeButton("shcDevReplaceGo", Tr("Replace with a new device"), ButtonKind::Secondary, 36);
    replaceButton->SetOnClick([this]() { Replace(); });
    banner->AddChild(replaceButton);
    banner->SetVisible(false);
    return banner;
}

void DevicePage::UpdateReplaceBanner() {
    const DeviceView* v = View();
    if (!v) return;
    auto& api = SmartHomeAPI::Instance();
    const bool failed = api.IsDeviceFailed(deviceId);
    if (!replacing.empty() && replacing == deviceId && !failed && v->online) {
        // The new device joined in its place.
        host.Note(TrF("Replaced {0} with a new device", v->info.Name));
        replacing.clear();
        replaceSince = 0;
        controllersRead = false;
        settingsAsked = false;
        settingsSignature.clear();
        ShowPanels();
    }
    // Waiting long enough means the new device did not join; Z-Wave gives a
    // replacement about a minute.
    const bool waiting = !replacing.empty() && replacing == deviceId && NowSeconds() - replaceSince < 90;
    if (!replacing.empty() && replacing == deviceId && !waiting) {
        replacing.clear();
        replaceSince = 0;
        host.Note(TrF("No new device took the place of {0}", v->info.Name));
    }
    replaceBanner->SetVisible(failed || waiting);
    if (!failed && !waiting) return;
    replaceText->SetText(waiting ? Tr("Waiting for the new device: put it in pairing mode now (press its pairing "
                                      "button).")
                                 : Tr("If it is broken or its battery is dead, put a new one in its place: it keeps "
                                      "this one's name, room, scenes and automations."));
    replaceButton->SetDisabled(waiting || pending > 0);
}

void DevicePage::Replace() {
    const DeviceView* v = View();
    if (!v || pending > 0) return;
    const std::string id = deviceId, deviceName = v->info.Name;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Replace {0} with a new device? Have the new one ready: when asked, press its pairing button.",
            deviceName),
        Tr("Replace device"), [this, id, deviceName, alive = std::weak_ptr<bool>(lifeToken)](bool confirmed) {
            if (alive.expired()) return;
            if (!confirmed) return;
            Run([this, id, deviceName]() -> std::function<void()> {
                const bool waiting = SmartHomeAPI::Instance().ReplaceFailedDevice(id);
                return [this, id, waiting, deviceName]() {
                    if (!waiting) {
                        host.Note(TrF("{0} could not be replaced: it answered after all, or the radio is busy.",
                                      deviceName));
                    } else {
                        host.Note(TrF("Waiting for a new device to take the place of {0}", deviceName));
                        replacing = id;
                        replaceSince = NowSeconds();
                    }
                    if (id == deviceId) UpdateReplaceBanner();
                };
            });
            UpdateReplaceBanner();
        }, host.DialogParent());
}

} // namespace SmartHomeCenter
