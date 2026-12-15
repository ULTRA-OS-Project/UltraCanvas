// Apps/SmartHomeCenter/ui/SmartHomeCenterFirstRun.cpp
// Version: 0.5.0 - a stepper across the top of the card names the steps and marks the one shown, in place of
//                  "STEP 1 OF 4"; a step done is clicked to go back to it, and a room added is locked like
//                  one the home had; a latitude or longitude with something after the number is refused
// Version: 0.4.1 - the demo home skips the rooms step (its rooms are the demo's); a room the home has
//                  says why it cannot be unticked
// Version: 0.4.0 - type sizes from the theme (Type), its words through Tr - the suggested rooms are named in
//                  the reader's language
// Version: 0.3.1 - the card grows with its step (520 high at the least), not a fixed 640 x 520
// Version: 0.3.0 - a dark look: the texts take the colours of the look in force
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterPages.h"
#include "SmartHomeCenterStyle.h"

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasTextUtils.h"   // ParseFloatClassic / FormatFloatClassic
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

namespace {

constexpr int kSteps = 4;
constexpr int kRoomsStep = 2;   // welcome, where, rooms, radios

// The stepper's name for each step, short enough for four across the card.
std::string StepName(int step) {
    switch (step) {
        case 0:  return TrC("first-run step", "Welcome");
        case 1:  return TrC("first-run step", "Location");
        case kRoomsStep: return TrC("first-run step", "Rooms");
        default: return TrC("first-run step", "Radios");
    }
}

// The window's own accent, ink and type over the theme's stepper, as the
// switches and inputs are: done and current steps in the accent, the ones to
// come quiet, the current one's name in the accent.
void StyleStepper(const std::shared_ptr<UltraCanvasStepper>& stepper) {
    UltraCanvasThemeFollow::Style(stepper, "style", [](UltraCanvasStepper& s, const UltraCanvasTheme& theme) {
        StepperStyle style = StepperStyle::FromTheme(theme, s.GetStyle());
        style.completedColor = style.activeColor = Palette::Accent();
        style.completedGlyphColor = style.activeGlyphColor = Palette::OnAccent();
        style.connectorCompletedColor = Palette::Accent();
        style.upcomingColor = Palette::ControlEdge();
        style.markerBackground = Palette::Surface();
        style.upcomingGlyphColor = Palette::Muted();
        style.connectorColor = Palette::ControlEdge();
        style.titleColor = Palette::Muted();
        style.activeTitleColor = Palette::Accent();
        style.markerSize = 28.0f;
        style.titleFontSize = TypeSize(Type::Caption, theme);
        s.SetStyle(style);
    });
}

// Rooms most homes have, offered to tick on the first run: English first
// (the name a home made in English, or the demo home, already uses), then
// in the reader's language, which is the name a ticked one is given.
struct SuggestedRoom { const char* english; std::string name; };
std::vector<SuggestedRoom> SuggestedRooms() {
    return {
        {"Living room", TrC("room", "Living room")}, {"Kitchen", TrC("room", "Kitchen")},
        {"Dining room", TrC("room", "Dining room")}, {"Bedroom", TrC("room", "Bedroom")},
        {"Kids' room", TrC("room", "Kids' room")},   {"Guest room", TrC("room", "Guest room")},
        {"Bathroom", TrC("room", "Bathroom")},       {"Hallway", TrC("room", "Hallway")},
        {"Office", TrC("room", "Office")},           {"Utility room", TrC("room", "Utility room")},
        {"Garage", TrC("room", "Garage")},           {"Garden", TrC("room", "Garden")},
    };
}

// Degrees as typed: the whole field a number ("52.52", "+13,4" with a
// comma for the dot), not one with something after it ("52.52x").
bool ReadDegrees(std::string text, double& out) {
    std::replace(text.begin(), text.end(), ',', '.');
    const size_t first = text.find_first_not_of(" \t");
    const size_t last = text.find_last_not_of(" \t");
    if (first == std::string::npos) return false;
    const char* begin = text.data() + first;
    const char* end = text.data() + last + 1;
    if (*begin == '+') ++begin;
    double value = 0;
    if (begin == end || ParseFloatClassic(begin, end, value) != end) return false;
    out = value;
    return true;
}

bool HasRoomNamed(const std::vector<SmartHomeRoom>& rooms, const std::string& name) {
    for (const auto& r : rooms) {
        std::string a = r.Name, b = name;
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (a == b) return true;
    }
    return false;
}

} // namespace

FirstRunPage::FirstRunPage(PageHost& h) : host(h) {}

std::shared_ptr<UltraCanvasContainer> FirstRunPage::Build() {
    // One card in the middle of the page, the steps one after another in it.
    auto page = Row("shcFirstRunPage", 0, CSSLayout::AlignItems::Center);
    page->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    auto card = Column("shcFirstRunCard", 14);
    Card(card, 28);
    // 640 wide, and as tall as the step in it needs - 520 at the least, so
    // the buttons stay in one place from step to step: a longer text (or a
    // translation) makes the card taller rather than pushing out of it.
    Fixed(card, 640, -1);
    CSSLayout::BoxConstraints cardLimits;
    cardLimits.minHeight = CSSLayout::Dimension::Px(520);
    card->boxConstraints = cardLimits;
    page->AddChild(card);

    // Where the reader is: the steps by name, this one marked, those done
    // ticked. A step done is clicked (or reached with the arrow keys) to go
    // back to it; forward goes through Next, which checks what was typed.
    stepper = std::make_shared<UltraCanvasStepper>("shcFirstRunStepper");
    stepper->SetNavigation(StepperNavigation::Linear);
    StyleStepper(stepper);
    Fixed(stepper, -1, 66);   // the names below the markers, and room under them
    stepper->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    stepper->layoutItem.SetFlexShrink(0);
    stepper->onStepChanged = [this](int index) {
        if (index < position) {
            ShowStep(index);
        } else if (index > position) {
            stepper->SetCurrentStep(position);   // not past a step's check
            Next();
        }
    };
    card->AddChild(stepper);
    auto stepsHolder = Column("shcFirstRunSteps", 0);
    Grow(stepsHolder);
    // Grows into the room the card has, from the height of its content: a
    // basis of 0 would let the card ignore the step's height.
    stepsHolder->layoutItem.SetFlexBasis(CSSLayout::Dimension::Auto());
    card->AddChild(stepsHolder);

    auto step = [&](const std::string& key, const std::string& title) {
        auto s = Column("shcFirstRun_" + key, 12);
        Grow(s);
        s->layoutItem.SetFlexBasis(CSSLayout::Dimension::Auto());
        s->AddChild(Text("shcFirstRunTitle_" + key, title, Type::Title, Palette::Ink, true));
        stepsHolder->AddChild(s);
        steps.push_back(s);
        return s;
    };

    // 1. Welcome.
    auto welcome = step("welcome", Tr("Welcome to SmartHome Center"));
    welcome->AddChild(Paragraph("shcFirstRunWelcome",
        Tr("Every light, switch, thermostat, lock, blind and sensor of the home in one window - over Matter, Thread, "
           "Zigbee, Z-Wave and KNX, run on this computer with no cloud in between."), Type::Body, Palette::Ink));
    welcome->AddChild(Paragraph("shcFirstRunWelcomeHome", host.IsDemoHome()
        ? Tr("No radio adapter was found, so this is the demo home: 30 simulated devices in 8 rooms that answer like "
             "real ones. Nothing here switches anything in your home. The next steps work the same as for a real home.")
        : Tr("A few questions, then your home: where it is, which rooms it has, and the radios to find its devices with."),
        Type::Body, Palette::Muted));

    // 2. Where.
    auto where = step("where", Tr("Where is the home?"));
    where->AddChild(Paragraph("shcFirstRunWhereNote",
        Tr("Only for sunrise and sunset in automations (\"blinds down at sunset\"). It is worked out here and goes "
           "nowhere else. Degrees, with a dot; you can change it later in Settings."), Type::Body, Palette::Muted));
    auto coords = Row("shcFirstRunCoords", 10);
    Fixed(coords, -1, 38);
    coords->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto latLabel = Text("shcFirstRunLatLabel", Tr("Latitude"), Type::Body, Palette::Muted);
    coords->AddChild(latLabel);
    latitude = MakeInput("shcFirstRunLat", "", "52.52");
    Fixed(latitude, 130, 36);
    coords->AddChild(latitude);
    auto lonLabel = Text("shcFirstRunLonLabel", Tr("Longitude"), Type::Body, Palette::Muted);
    coords->AddChild(lonLabel);
    longitude = MakeInput("shcFirstRunLon", "", "13.405");
    Fixed(longitude, 130, 36);
    coords->AddChild(longitude);
    where->AddChild(coords);

    // 3. Rooms.
    auto rooms = step("rooms", Tr("Which rooms does it have?"));
    rooms->AddChild(Paragraph("shcFirstRunRoomsNote",
        Tr("Tick the ones to start with; rooms can be added, renamed and removed any time on the Rooms page."),
        Type::Body, Palette::Muted));
    roomsHolder = CreateContainer("shcFirstRunRoomBoxes");
    roomsHolder->layout.SetFlex(CSSLayout::FlexDirection::Row, CSSLayout::FlexWrap::Wrap).SetFlexGap(8);
    roomsHolder->layout.SetFlexAlignContent(CSSLayout::AlignContent::Start);   // rows together at the top
    NoScrollbars(roomsHolder);
    Grow(roomsHolder);
    rooms->AddChild(roomsHolder);

    // 4. Radios.
    auto radioStep = step("radios", Tr("Radios and devices"));
    radioStep->AddChild(Paragraph("shcFirstRunRadiosNote",
        Tr("Devices are found through these. A USB stick or a gateway that was plugged in after SmartHome Center "
           "started is found the next time it starts."), Type::Body, Palette::Muted));
    auto list = Column("shcFirstRunRadioList", 6);
    list->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    list->layoutItem.SetFlexShrink(0);
    FillRadioList(list, "shcFirstRunRadio_");
    radioStep->AddChild(list);
    auto addDevice = MakeButton("shcFirstRunAddDevice", Tr("Add a device now"), ButtonKind::Secondary, 38);
    addDevice->SetIcon(host.IconsDir() + "plus.svg");
    addDevice->SetIconSize(16, 16);
    addDevice->SetIconSpacing(8);
    addDevice->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
    addDevice->SetOnClick([this]() {
        Finish();
        host.AddDevice();
    });
    radioStep->AddChild(addDevice);

    auto buttons = Row("shcFirstRunButtons", 10);
    Fixed(buttons, -1, 40);
    buttons->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto skip = MakeButton("shcFirstRunSkip", Tr("Skip"), ButtonKind::Quiet, 40);
    skip->SetTooltip(Tr("Straight to the home; everything here is in Settings and Rooms too"));
    skip->SetOnClick([this]() { host.ShowPage(Page::Home); });
    buttons->AddChild(skip);
    buttons->AddChild(Spacer("shcFirstRunSpace"));
    backButton = MakeButton("shcFirstRunBack", Tr("Back"), ButtonKind::Secondary);
    backButton->SetOnClick([this]() { Back(); });
    buttons->AddChild(backButton);
    nextButton = MakeButton("shcFirstRunNext", Tr("Next"), ButtonKind::Primary);
    nextButton->SetOnClick([this]() { Next(); });
    buttons->AddChild(nextButton);
    card->AddChild(buttons);
    return page;
}

void FirstRunPage::Start() {
    auto& api = SmartHomeAPI::Instance();
    double lat = 0, lon = 0;
    if (api.GetHomeLocation(lat, lon)) {
        latitude->SetText(FormatFloatClassic(lat, 8));
        longitude->SetText(FormatFloatClassic(lon, 8));
    }
    // The rooms the home has already (the demo home's, or ones a backend
    // named) ticked; the suggestions it lacks, not.
    roomsHolder->ClearChildren();
    roomBoxes.clear();
    const auto existing = api.GetRooms();
    std::vector<std::pair<std::string, bool>> offered;
    for (const auto& r : existing) offered.emplace_back(r.Name, true);
    for (const SuggestedRoom& room : SuggestedRooms())
        if (!HasRoomNamed(existing, room.name) && !HasRoomNamed(existing, room.english))
            offered.emplace_back(room.name, false);
    int index = 0;
    for (const auto& [name, has] : offered) {
        auto box = UltraCanvasCheckbox::CreateCheckbox("shcFirstRunRoom_" + std::to_string(index++), 0, 0, 180, 28, name, has);
        FollowType(box, Type::Body);
        box->SetDisabled(has);   // a room the home has stays; Rooms removes it
        if (has) box->SetTooltip(Tr("Already in the home: remove it on the Rooms page."));
        Fixed(box, 186, 28);
        roomsHolder->AddChild(box);
        roomBoxes.emplace_back(name, box);
    }
    // The steps shown: all four, or without the rooms in the demo home,
    // whose rooms are the demo's and come back as they were each start.
    order.clear();
    std::vector<StepItem> names;
    for (int i = 0; i < kSteps; ++i) {
        if (i == kRoomsStep && host.IsDemoHome()) continue;
        order.push_back(i);
        names.emplace_back(StepName(i));
    }
    stepper->SetSteps(names);
    ShowStep(0);
}

void FirstRunPage::ShowStep(int index) {
    position = std::clamp(index, 0, static_cast<int>(order.size()) - 1);
    step = order[static_cast<size_t>(position)];
    const bool last = position == static_cast<int>(order.size()) - 1;
    for (int i = 0; i < static_cast<int>(steps.size()); ++i) steps[static_cast<size_t>(i)]->SetVisible(i == step);
    stepper->SetCurrentStep(position);
    backButton->SetDisabled(position == 0);
    nextButton->SetText(last ? Tr("Finish") : Tr("Next"));
    if (auto* parent = steps.front()->GetParentContainer()) parent->InvalidateLayout();
}

void FirstRunPage::Next() {
    if (step == 1) {
        // A location is optional; one typed must make sense.
        const std::string lat = latitude->GetText(), lon = longitude->GetText();
        if (!lat.empty() || !lon.empty()) {
            double a = 0, b = 0;
            if (!ReadDegrees(lat, a) || !ReadDegrees(lon, b) || !SmartHomeAPI::Instance().SetHomeLocation(a, b)) {
                UltraCanvasDialogManager::ShowInformation(
                    Tr("Latitude goes from -90 to 90 and longitude from -180 to 180: 52.52 and 13.405, say. "
                       "Leave both empty to skip this."), Tr("Where is the home?"), nullptr, host.DialogParent());
                return;
            }
        }
    }
    if (step == kRoomsStep) {
        int added = 0;
        for (const auto& [name, box] : roomBoxes) {
            if (box->IsChecked() && !box->IsDisabled() && SmartHomeAPI::Instance().CreateRoom({"", name, "", "", 0})) {
                ++added;
                // In the home now: back on this step, it reads as the others the home has.
                box->SetDisabled(true);
                box->SetTooltip(Tr("Already in the home: remove it on the Rooms page."));
            }
        }
        if (added > 0) host.Note(TrN("Added {n} room", "Added {n} rooms", added));
    }
    if (position == static_cast<int>(order.size()) - 1) {
        Finish();
        return;
    }
    ShowStep(position + 1);
}

void FirstRunPage::Back() {
    ShowStep(position - 1);
}

void FirstRunPage::Finish() {
    host.Note(Tr("Set up SmartHome Center"));
    host.ShowPage(Page::Home);
}

} // namespace SmartHomeCenter
