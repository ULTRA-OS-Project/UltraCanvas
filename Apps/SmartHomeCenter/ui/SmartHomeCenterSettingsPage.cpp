// Apps/SmartHomeCenter/ui/SmartHomeCenterSettingsPage.cpp
// Version: 0.5.0 - type sizes from the theme (Type), its words through Tr; the cards as tall as their content
// Version: 0.4.0 - a dark look: the texts take the colours of the look in force
// Version: 0.3.0 - a Theme card: System, Light or Dark for SmartHome Center alone
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterPages.h"
#include "SmartHomeCenterPaths.h"
#include "SmartHomeCenterStyle.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"    // PathFromUtf8
#include "UltraCanvasTextUtils.h"   // TryParseFloat / FormatFloatClassic
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

void FillRadioList(const std::shared_ptr<UltraCanvasContainer>& list, const std::string& idPrefix) {
    auto& api = SmartHomeAPI::Instance();
    list->ClearChildren();
    // What a radio left out of this build would need: Matter and Thread come
    // from a vendor SDK that is not bundled, so the row names it instead of
    // only saying it is missing. The others are in every standard build.
    const struct { SmartHomeProtocolType type; std::string what; std::string missing; } radios[] = {
        {SmartHomeProtocolType::Matter, Tr("Matter - devices on the home network"), Tr("Needs the Matter SDK")},
        {SmartHomeProtocolType::Thread, Tr("Thread - low-power mesh, through a border router"), Tr("Needs OpenThread")},
        {SmartHomeProtocolType::Zigbee, Tr("Zigbee - through a USB stick"), Tr("Not in this build")},
        {SmartHomeProtocolType::ZWave, Tr("Z-Wave - through a USB stick"), Tr("Not in this build")},
        {SmartHomeProtocolType::KNX, Tr("KNX - through an IP gateway"), Tr("Not in this build")},
        {SmartHomeProtocolType::Simulated, Tr("Demo home - simulated devices"), Tr("Not in this build")},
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
                                 on ? TrC("radio", "On") : built ? Tr("No adapter found") : radio.missing,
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
}

void SettingsPage::SaveLocation() {
    std::string lat = latitude->GetText(), lon = longitude->GetText();
    std::replace(lat.begin(), lat.end(), ',', '.');
    std::replace(lon.begin(), lon.end(), ',', '.');
    double a = 0, b = 0;
    if (!TryParseFloat(lat, a) || !TryParseFloat(lon, b) || !SmartHomeAPI::Instance().SetHomeLocation(a, b)) {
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

} // namespace SmartHomeCenter
