// Apps/SmartHomeCenter/ui/SmartHomeCenterSettingsPage.cpp
// Version: 0.7.2 - a person at home reads "Home" as presence, not the standard set's Home page (de "Start")
// Version: 0.7.1 - the latitude, longitude and port are read whole: "52.52x" or "8765abc" is refused, not
//                  read as the number at its front
// Version: 0.7.0 - who is home: a switch per person, and phones that report it (the presence hook)
// Version: 0.6.0 - KNX: the installation's group addresses imported from ETS, a gateway named by hand
// Version: 0.5.0 - type sizes from the theme (Type), its words through Tr; the cards as tall as their content
// Version: 0.4.0 - a dark look: the texts take the colours of the look in force
// Version: 0.3.0 - a Theme card: System, Light or Dark for SmartHome Center alone
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterPages.h"
#include "SmartHomeCenterPaths.h"
#include "SmartHomeCenterStyle.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"    // PathFromUtf8
#include "UltraCanvasTextUtils.h"   // FormatFloatClassic
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

namespace {

// Where a phone's requests go when the person has not picked a port.
constexpr int kPhonesPort = 8765;

// A read-only input takes no SetText: lifted for the moment it is filled.
void ShowReadOnly(const std::shared_ptr<UltraCanvasTextInput>& input, const std::string& text) {
    if (input->GetText() == text) return;
    input->SetReadOnly(false);
    input->SetText(text);
    input->SetReadOnly(true);
}

// "14:02" today, a date and time before.
std::string SinceText(int64_t since) {
    if (since <= 0) return {};
    const int64_t now = NowSeconds();
    return now - since < 20 * 3600 ? ShortClockText(since) : DateTimeText(since);
}

}  // namespace

void FillRadioList(const std::shared_ptr<UltraCanvasContainer>& list, const std::string& idPrefix) {
    auto& api = SmartHomeAPI::Instance();
    list->ClearChildren();
    // Every radio is in the standard build. What one that is not on lacks:
    // a stick or a gateway, a Thread border router on the network, or - for
    // Matter, which needs only the network - a device added with its code.
    const std::string noAdapter = Tr("No adapter found");
    const struct { SmartHomeProtocolType type; std::string what; std::string idle; } radios[] = {
        {SmartHomeProtocolType::Matter, Tr("Matter - devices on the home network"), Tr("No devices yet")},
        {SmartHomeProtocolType::Thread, Tr("Thread - low-power mesh, through a border router"), Tr("No border router found")},
        {SmartHomeProtocolType::Zigbee, Tr("Zigbee - through a USB stick"), noAdapter},
        {SmartHomeProtocolType::ZWave, Tr("Z-Wave - through a USB stick"), noAdapter},
        {SmartHomeProtocolType::KNX, Tr("KNX - through an IP gateway"), noAdapter},
        {SmartHomeProtocolType::Simulated, Tr("Demo home - simulated devices"), noAdapter},
    };
    int index = 0;
    for (const auto& radio : radios) {
        const std::string key = idPrefix + std::to_string(index++);
        const bool on = api.IsProtocolEnabled(radio.type);
        // Carried by this build: started, or with a factory to start it from
        // (a demo home started on its own never builds the others).
        const bool built = on || api.HasProtocolBackend(radio.type) || HasProtocolFactory(radio.type);
        auto row = Row(key, 10);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto name = Text(key + "Name", radio.what, Type::Body, built ? Palette::Ink : Palette::Faint);
        Grow(name);
        row->AddChild(name);
        auto state = CreateBadge(key + "State", 0, 0,
                                 on ? TrC("radio", "On") : built ? radio.idle : Tr("Not in this build"),
                                 on ? BadgeVariant::Successful : built ? BadgeVariant::Warning : BadgeVariant::Neutral);
        Fixed(state, -1, 22);
        row->AddChild(state);
        list->AddChild(row);
    }
    list->InvalidateLayout();
}

SettingsPage::SettingsPage(PageHost& h) : host(h) {}

std::shared_ptr<UltraCanvasContainer> SettingsPage::Build() {
    auto page = ScrollColumn("shcSettingsPage", 16);
    page->SetPadding(0, 16, 0, 0);

    // A card as tall as what is in it, at any type size or in any language.
    auto card = [&](const std::string& id, const std::string& caption) {
        auto c = Column(id, 10);
        Card(c, 18);
        Fixed(c, -1, -1);
        c->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        c->AddChild(Caption(id + "Cap", caption));
        page->AddChild(c);
        return c;
    };

    // Where the home is.
    auto where = card("shcSetWhere", Tr("WHERE THE HOME IS"));
    where->AddChild(Paragraph("shcSetWhereNote",
        Tr("Used for sunrise and sunset in automations, worked out on this computer - the location goes nowhere else. "
           "Degrees, north and east positive (Berlin is 52.52, 13.405)."), Type::Body, Palette::Muted));
    auto coords = Row("shcSetCoords", 10);
    Fixed(coords, -1, 38);
    coords->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto latLabel = Text("shcSetLatLabel", Tr("Latitude"), Type::Body, Palette::Muted);
    coords->AddChild(latLabel);
    latitude = MakeInput("shcSetLat", "", "52.52");
    Fixed(latitude, 120, 36);
    coords->AddChild(latitude);
    auto lonLabel = Text("shcSetLonLabel", Tr("Longitude"), Type::Body, Palette::Muted);
    coords->AddChild(lonLabel);
    longitude = MakeInput("shcSetLon", "", "13.405");
    Fixed(longitude, 120, 36);
    coords->AddChild(longitude);
    auto save = MakeButton("shcSetLocationSave", Tr("Save"), ButtonKind::Primary, 36);
    save->SetOnClick([this]() { SaveLocation(); });
    coords->AddChild(save);
    sunText = Text("shcSetSun", "", Type::Body, Palette::Ink);
    Grow(sunText);
    sunText->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    coords->AddChild(sunText);
    where->AddChild(coords);

    // Who is home: for automations that run when someone arrives or leaves,
    // or only while nobody is home.
    auto people = card("shcSetPeople", Tr("WHO IS HOME"));
    people->AddChild(Paragraph("shcSetPeopleNote",
        Tr("For automations that run when someone arrives or leaves, or only while nobody is home. Switch a "
           "person here, or let their phone say it (below)."), Type::Body, Palette::Muted));
    peopleList = Column("shcSetPeopleList", 6);
    peopleList->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    peopleList->layoutItem.SetFlexShrink(0);
    people->AddChild(peopleList);
    RebuildPeople();
    auto addRow = Row("shcSetPersonAdd", 10);
    Fixed(addRow, -1, 38);
    addRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    personName = MakeInput("shcSetPersonName", "", Tr("Name"));
    personName->onEnterPressed = [this](const std::string&) { AddPerson(); return true; };
    Fixed(personName, 200, 36);
    addRow->AddChild(personName);
    auto addPerson = MakeButton("shcSetPersonAddButton", Tr("Add person"), ButtonKind::Secondary, 36);
    addPerson->SetOnClick([this]() { AddPerson(); });
    addRow->AddChild(addPerson);
    people->AddChild(addRow);

    // Phones: a shortcut that opens an address, or OwnTracks.
    auto phonesRow = Row("shcSetPhonesRow", 10);
    Fixed(phonesRow, -1, 32);
    phonesRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    phonesSwitch = MakeSwitch("shcSetPhonesOn", false);
    phonesSwitch->onStateChanged = [this](CheckedState, CheckedState now) {
        if (syncing) return;
        int port = kPhonesPort;
        std::string token;
        bool wasOn = false;
        if (!SmartHomeAPI::Instance().GetPresenceHookSettings(port, token, wasOn) || port == 0) port = kPhonesPort;
        if (token.size() < 16) token = SmartHomeAPI::NewPresenceToken();
        SetPhones(now == CheckedState::Checked, port, token);
    };
    phonesRow->AddChild(phonesSwitch);
    auto phonesLabel = Text("shcSetPhonesLabel", Tr("Let phones say who is home, over this network"), Type::Body, Palette::Ink);
    phonesLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    phonesRow->AddChild(phonesLabel);
    people->AddChild(phonesRow);

    phonesBlock = Column("shcSetPhones", 8);
    Fixed(phonesBlock, -1, -1);
    phonesBlock->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    phonesBlock->AddChild(Paragraph("shcSetPhonesShortcutNote",
        Tr("A shortcut or automation on the phone opens this address when its owner arrives - and with "
           "state=away when they leave. Put the person's name in place of NAME:"), Type::Body, Palette::Muted));
    phonesShortcut = Paragraph("shcSetPhonesShortcut", "", Type::Body, Palette::Ink);
    phonesBlock->AddChild(phonesShortcut);
    phonesOwnTracks = Paragraph("shcSetPhonesOwnTracks", "", Type::Body, Palette::Muted);
    phonesBlock->AddChild(phonesOwnTracks);
    auto settingsRow = Row("shcSetPhonesSettings", 10);
    Fixed(settingsRow, -1, 38);
    settingsRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto portLabel = Text("shcSetPhonesPortLabel", Tr("Port"), Type::Body, Palette::Muted);
    portLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    settingsRow->AddChild(portLabel);
    phonesPort = MakeInput("shcSetPhonesPort", "", std::to_string(kPhonesPort));
    Fixed(phonesPort, 80, 36);
    settingsRow->AddChild(phonesPort);
    auto tokenLabel = Text("shcSetPhonesTokenLabel", Tr("Token"), Type::Body, Palette::Muted);
    tokenLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    settingsRow->AddChild(tokenLabel);
    phonesToken = MakeInput("shcSetPhonesToken", "", "");
    phonesToken->SetReadOnly(true);
    Fixed(phonesToken, 290, 36);
    settingsRow->AddChild(phonesToken);
    auto apply = MakeButton("shcSetPhonesApply", Tr("Use this port"), ButtonKind::Secondary, 36);
    apply->SetOnClick([this]() {
        double number = 0;
        if (!ReadTypedNumber(phonesPort->GetText(), number) || number < 1 || number > 65535 ||
            number != static_cast<int>(number)) {
            UltraCanvasDialogManager::ShowInformation(Tr("A port is a whole number from 1 to 65535, such as 8765."),
                                                      Tr("Port"), nullptr, host.DialogParent());
            return;
        }
        const std::string token = phonesToken->GetText();
        SetPhones(true, static_cast<int>(number), token.size() < 16 ? SmartHomeAPI::NewPresenceToken() : token);
    });
    settingsRow->AddChild(apply);
    phonesBlock->AddChild(settingsRow);
    auto copyRow = Row("shcSetPhonesCopy", 10);
    Fixed(copyRow, -1, 38);
    copyRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto copyAddress = MakeButton("shcSetPhonesCopyAddress", Tr("Copy the address"), ButtonKind::Secondary, 36);
    copyAddress->SetOnClick([this]() { Copy(phonesShortcut->GetText(), true); });
    copyRow->AddChild(copyAddress);
    auto copyToken = MakeButton("shcSetPhonesCopyToken", Tr("Copy the token"), ButtonKind::Secondary, 36);
    copyToken->SetOnClick([this]() { Copy(phonesToken->GetText(), true); });
    copyRow->AddChild(copyToken);
    auto newToken = MakeButton("shcSetPhonesNewToken", Tr("New token"), ButtonKind::Secondary, 36);
    newToken->SetOnClick([this]() {
        int port = kPhonesPort;
        std::string token;
        bool on = false;
        SmartHomeAPI::Instance().GetPresenceHookSettings(port, token, on);
        SetPhones(true, port == 0 ? kPhonesPort : port, SmartHomeAPI::NewPresenceToken());
        host.Note(Tr("A new token for the phones: the old one no longer works"));
    });
    copyRow->AddChild(newToken);
    phonesBlock->AddChild(copyRow);
    phonesStatus = Text("shcSetPhonesStatus", "", Type::Body, Palette::Ink);
    phonesBlock->AddChild(phonesStatus);
    phonesBlock->AddChild(Paragraph("shcSetPhonesWarning",
        Tr("Plain HTTP, for the home network only: do not open this port to the internet. Whoever has the "
           "token can say who is home - and so set off what runs on arriving or leaving."),
        Type::Body, Palette::Muted));
    people->AddChild(phonesBlock);

    // The home's data.
    auto data = card("shcSetData", Tr("THE HOME'S DATA"));
    storeText = Paragraph("shcSetStore", "", Type::Body, Palette::Ink);
    data->AddChild(storeText);
    data->AddChild(Paragraph("shcSetKept",
        Tr("Kept: rooms, names, scenes, automations; sensor history for 90 days; the last 20 000 events of the log."),
        Type::Body, Palette::Muted));
    auto backup = MakeButton("shcSetBackup", Tr("Export a backup…"), ButtonKind::Secondary, 36);
    backup->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    backup->SetOnClick([this]() { ExportBackup(); });
    data->AddChild(backup);

    // Radios.
    auto radioCard = card("shcSetRadios", Tr("RADIOS"));
    radioCard->AddChild(Paragraph("shcSetRadiosNote",
        Tr("Which ways of talking to devices this build carries. Adapters are looked for when SmartHome Center starts."),
        Type::Body, Palette::Muted));
    radios = Column("shcSetRadioList", 6);
    radios->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    radios->layoutItem.SetFlexShrink(0);
    radioCard->AddChild(radios);

    // KNX devices are the installation's group addresses, which only its
    // ETS project knows; and a gateway in another network answers no search.
    knxBlock = Column("shcSetKnx", 8);
    Fixed(knxBlock, -1, -1);
    knxBlock->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    knxBlock->AddChild(Paragraph("shcSetKnxNote",
        Tr("KNX devices come from the installation's group addresses: export them from ETS (Group Addresses, "
           "Export, as CSV or XML) or choose the project itself (.knxproj, when it has no password). Name the "
           "gateway here when the search does not find it."),
        Type::Body, Palette::Muted));
    auto knxRow = Row("shcSetKnxRow", 10);
    Fixed(knxRow, -1, 38);
    knxRow->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto gatewayLabel = Text("shcSetKnxGatewayLabel", Tr("KNX gateway"), Type::Body, Palette::Muted);
    gatewayLabel->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    knxRow->AddChild(gatewayLabel);
    knxGateway = MakeInput("shcSetKnxGateway", "", "192.168.1.20");
    Fixed(knxGateway, 170, 36);
    knxRow->AddChild(knxGateway);
    auto useGateway = MakeButton("shcSetKnxGatewayUse", Tr("Use this gateway"), ButtonKind::Secondary, 36);
    useGateway->SetOnClick([this]() { UseKnxGateway(); });
    knxRow->AddChild(useGateway);
    auto importButton = MakeButton("shcSetKnxImport", Tr("Import group addresses…"), ButtonKind::Secondary, 36);
    importButton->SetOnClick([this]() { ImportKnxGroupAddresses(); });
    knxRow->AddChild(importButton);
    knxBlock->AddChild(knxRow);
    knxText = Text("shcSetKnxState", "", Type::Body, Palette::Ink);
    knxBlock->AddChild(knxText);
    radioCard->AddChild(knxBlock);

    // The application's own look, whatever the desktop shows.
    auto lookCard = card("shcSetTheme", Tr("THEME"));
    lookCard->AddChild(Paragraph("shcSetThemeNote", AppLookNote(), Type::Body, Palette::Muted));
    auto look = CreateAppLookDropdown("shcSetThemeChoice", 200, 32);
    look->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    lookCard->AddChild(look);
    return page;
}

void SettingsPage::Refresh() {
    auto& api = SmartHomeAPI::Instance();
    double lat = 0, lon = 0;
    if (api.GetHomeLocation(lat, lon)) {
        latitude->SetText(FormatFloatClassic(lat, 8));
        longitude->SetText(FormatFloatClassic(lon, 8));
    }
    int64_t sunrise = 0, sunset = 0;
    sunText->SetText(api.GetSunTimes(sunrise, sunset)
                         ? TrF("Today: sunrise {0}, sunset {1}", ShortClockText(sunrise), ShortClockText(sunset))
                         : api.GetHomeLocation(lat, lon) ? Tr("No sunrise or sunset there today") : Tr("No location yet"));

    const std::string path = DefaultStorePath(host.IsDemoHome());
    storeText->SetText(!api.IsStoreOpen()
                           ? TrF("Not kept: the data file is not open ({0}). Changes last until SmartHome Center closes.",
                                 api.GetStoreError())
                           : host.IsDemoHome() ? TrF("Kept in {0}  (the demo home's own file)", path)
                                               : TrF("Kept in {0}", path));
    FillRadioList(radios, "shcSetRadio_");

    PresenceChanged();
    UpdatePhones();

    // The demo home is simulated devices only.
    knxBlock->SetVisible(!host.IsDemoHome());
    const auto knxDevices = static_cast<long long>(api.GetDevicesByProtocol(SmartHomeProtocolType::KNX).size());
    knxText->SetText(knxDevices > 0 ? TrN("{n} KNX device in the home", "{n} KNX devices in the home", knxDevices)
                                    : Tr("No KNX group addresses imported yet"));
}

void SettingsPage::SaveLocation() {
    double a = 0, b = 0;
    if (!ReadTypedNumber(latitude->GetText(), a) || !ReadTypedNumber(longitude->GetText(), b) ||
        !SmartHomeAPI::Instance().SetHomeLocation(a, b)) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("Latitude goes from -90 to 90 and longitude from -180 to 180, in degrees with a dot: 52.52 and 13.405."),
            Tr("Where the home is"), nullptr, host.DialogParent());
        return;
    }
    host.Note(Tr("Set the home's location"));
    Refresh();
}

void SettingsPage::ExportBackup() {
    auto& api = SmartHomeAPI::Instance();
    if (!api.IsStoreOpen()) {
        UltraCanvasDialogManager::ShowInformation(TrF("There is no data file to back up: {0}", api.GetStoreError()),
                                                  Tr("Export a backup"), nullptr, host.DialogParent());
        return;
    }
    FileDialogOptions options;
    options.title = Tr("Export a backup of the home");
    options.defaultFileName = "smarthome-backup-" + FileDateText(NowSeconds()) + ".db";
    std::replace(options.defaultFileName.begin(), options.defaultFileName.end(), ' ', '-');
    options.filters.push_back(FileFilter(Tr("SmartHome Center backup"), "db"));
    options.defaultExtension = "db";
    options.saveSettingsButton = false;   // SQLite writes it, not a FileLoader writer
    options.parentWindow = host.DialogParent();
    UltraCanvasFileLoader::SaveFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        // The dialog asked before replacing; the export refuses a file that
        // exists, so the old one goes first.
        std::error_code ec;
        std::filesystem::remove(PathFromUtf8(path), ec);
        auto& home = SmartHomeAPI::Instance();
        if (home.ExportStore(path)) {
            host.Note(TrF("Exported a backup to {0}", path));
        } else {
            UltraCanvasDialogManager::ShowWarning(TrF("The backup could not be written: {0}", home.GetStoreError()),
                                                  Tr("Export a backup"), nullptr, host.DialogParent());
        }
    });
}

void SettingsPage::UseKnxGateway() {
    std::string address = knxGateway->GetText();
    address.erase(std::remove_if(address.begin(), address.end(), [](unsigned char c) { return std::isspace(c); }),
                  address.end());
    if (address.empty() || !SmartHomeAPI::Instance().SelectProtocolAdapter(SmartHomeProtocolType::KNX, address)) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("A KNX gateway is named by its IPv4 address, with the port after a colon when it is not 3671: "
               "192.168.1.20 or 192.168.1.20:3672."),
            Tr("KNX gateway"), nullptr, host.DialogParent());
        return;
    }
    host.Note(TrF("KNX gateway set to {0}", address));
    Refresh();
}

void SettingsPage::ImportKnxGroupAddresses() {
    FileDialogOptions options;
    options.SetTitle(Tr("Import KNX group addresses"))
        .SetParentWindow(host.DialogParent())
        .AddFilter(Tr("ETS group addresses and projects"), std::vector<std::string>{"csv", "xml", "knxproj"})
        .AddFilter(Tr("All files"), "*");
    UltraCanvasFileLoader::OpenFileDialog(options, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        auto& api = SmartHomeAPI::Instance();
        std::string why;
        if (!api.ImportProtocolSetup(SmartHomeProtocolType::KNX, path, &why)) {
            UltraCanvasDialogManager::ShowWarning(TrF("The group addresses could not be imported: {0}", why),
                                                  Tr("Import KNX group addresses"), nullptr, host.DialogParent());
            return;
        }
        const auto devices = static_cast<long long>(api.GetDevicesByProtocol(SmartHomeProtocolType::KNX).size());
        host.Note(TrN("Imported KNX group addresses: {n} device", "Imported KNX group addresses: {n} devices", devices));
        Refresh();
    });
}

// ===== WHO IS HOME =====

void SettingsPage::PresenceChanged() {
    if (!peopleList) return;
    const auto people = SmartHomeAPI::Instance().GetPresence();
    std::string signature;
    for (const auto& p : people) signature += p.Person + "\n";
    if (signature != peopleSignature) {
        peopleSignature = signature;
        RebuildPeople();
    }
    syncing = true;
    for (const auto& p : people) {
        auto row = personRows.find(p.Person);
        if (row == personRows.end()) continue;
        row->second.home->SetChecked(p.AtHome);
        const std::string since = SinceText(p.Since);
        row->second.since->SetText(since.empty() ? (p.AtHome ? TrC("presence", "Home") : Tr("Away"))
                                   : p.AtHome ? TrF("Home since {0}", since) : TrF("Away since {0}", since));
    }
    syncing = false;
}

void SettingsPage::RebuildPeople() {
    peopleList->ClearChildren();
    personRows.clear();
    const auto people = SmartHomeAPI::Instance().GetPresence();
    if (people.empty()) {
        peopleList->AddChild(Paragraph("shcSetPeopleNone",
            Tr("Nobody yet. Add the people who live here - or their phones add them with their first report."),
            Type::Body, Palette::Muted));
    }
    int n = 0;
    for (const auto& p : people) {
        const std::string id = "shcSetPerson" + std::to_string(n++);
        auto row = Row(id, 12);
        Fixed(row, -1, 34);
        row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto home = MakeSwitch(id + "Home", p.AtHome);
        const std::string name = p.Person;
        home->onStateChanged = [this, name](CheckedState, CheckedState now) {
            if (syncing) return;
            SmartHomeAPI::Instance().SetPersonPresence(name, now == CheckedState::Checked);
            PresenceChanged();
        };
        row->AddChild(home);
        auto who = Text(id + "Name", name, Type::Body, Palette::Ink, true);
        who->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
        Fixed(who, 160, -1);
        row->AddChild(who);
        auto since = Text(id + "Since", "", Type::Body, Palette::Muted);
        since->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
        Grow(since);
        row->AddChild(since);
        auto remove = MakeButton(id + "Remove", Tr("Remove"), ButtonKind::Quiet, 32);
        remove->SetOnClick([this, name]() {
            SmartHomeAPI::Instance().RemovePerson(name);
            host.Note(TrF("{0} is no longer followed", name));
            PresenceChanged();
        });
        row->AddChild(remove);
        peopleList->AddChild(row);
        personRows[name] = PersonRow{home, since};
    }
    peopleList->RequestRedraw();
}

void SettingsPage::AddPerson() {
    std::string name = personName->GetText();
    const auto first = name.find_first_not_of(" \t");
    const auto last = name.find_last_not_of(" \t");
    name = first == std::string::npos ? std::string() : name.substr(first, last - first + 1);
    if (name.empty()) return;
    // Added at the computer: home. The phone or the switch says otherwise.
    if (!SmartHomeAPI::Instance().SetPersonPresence(name, true)) return;
    personName->SetText("");
    host.Note(TrF("{0} added to who is home", name));
    PresenceChanged();
}

std::string SettingsPage::RestorePhones() {
    auto& api = SmartHomeAPI::Instance();
    int port = 0;
    std::string token;
    bool on = false;
    if (!api.GetPresenceHookSettings(port, token, on) || !on) return {};
    std::string error;
    return api.StartPresenceHook(port, token, &error) ? std::string() : error;
}

void SettingsPage::SetPhones(bool on, int port, const std::string& token) {
    auto& api = SmartHomeAPI::Instance();
    phonesError.clear();
    if (!on) {
        api.StopPresenceHook();
        host.Note(Tr("Phones no longer say who is home"));
    } else {
        std::string error;
        if (api.StartPresenceHook(port, token, &error)) {
            host.Note(TrF("Phones can say who is home, on port {0}", std::to_string(api.GetPresenceHookStatus().Port)));
        } else {
            phonesError = TrF("Could not listen on port {0} - another program may use it. Choose another port.",
                              std::to_string(port));
            phonesPort->SetText(std::to_string(port));
            ShowReadOnly(phonesToken, token);
        }
    }
    UpdatePhones();
}

void SettingsPage::UpdatePhones() {
    if (!phonesSwitch) return;
    const SmartHomePresenceHookStatus status = SmartHomeAPI::Instance().GetPresenceHookStatus();
    int port = 0;
    std::string token;
    bool on = false;
    SmartHomeAPI::Instance().GetPresenceHookSettings(port, token, on);
    syncing = true;
    phonesSwitch->SetChecked(status.Running || !phonesError.empty());
    syncing = false;
    phonesBlock->SetVisible(status.Running || !phonesError.empty());
    if (!status.Running) {
        phonesStatus->SetText(phonesError);
        phonesBlock->RequestRedraw();
        return;
    }
    // This computer as the phone reaches it: its first network address.
    const std::string address = status.Addresses.empty() ? std::string("localhost") : status.Addresses.front();
    const std::string base = "http://" + address + ":" + std::to_string(status.Port);
    phonesShortcut->SetText(base + "/presence?person=NAME&state=home&token=" + token);
    phonesOwnTracks->SetText(TrF("OwnTracks: HTTP mode, URL {0}, the person's name as user name and the token as password.",
                                 base + "/owntracks"));
    if (!phonesPort->IsFocused()) phonesPort->SetText(std::to_string(status.Port));
    ShowReadOnly(phonesToken, token);
    Tick();
}

void SettingsPage::Tick() {
    if (!phonesStatus) return;
    const SmartHomePresenceHookStatus status = SmartHomeAPI::Instance().GetPresenceHookStatus();
    if (!status.Running) return;
    std::string text;
    if (status.LastRequestAt == 0) {
        text = TrF("Listening on port {0}, waiting for the first request", std::to_string(status.Port));
    } else {
        const std::string when = AgoText(static_cast<uint64_t>(status.LastRequestAt) * 1000);
        switch (status.LastStatus) {
            case 200: text = TrF("Last request {0}: taken", when); break;
            case 401: text = TrF("Last request {0}: refused - the token was missing or wrong", when); break;
            case 422: text = TrF("Last request {0}: refused - a position, but the home's location is not set above", when); break;
            case 408: text = TrF("Last request {0}: it did not finish in time", when); break;
            default:  text = TrF("Last request {0}: refused - not an address it understands; check it", when); break;
        }
    }
    if (phonesStatus->GetText() != text) phonesStatus->SetText(text);
}

void SettingsPage::Copy(const std::string& text, bool secret) {
    auto* clipboard = GetClipboard();
    if (!clipboard || text.empty()) return;
    if (secret ? clipboard->SetText(text, ClipboardHint::Secret) : clipboard->SetText(text))
        host.Note(Tr("Copied"));
}

} // namespace SmartHomeCenter
