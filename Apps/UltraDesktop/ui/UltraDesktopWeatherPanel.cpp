// Apps/UltraDesktop/ui/UltraDesktopWeatherPanel.cpp
// The weather panel. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWeatherPanel.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopWidgetHub.h"
#include "UltraDesktopWidgetViews.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
constexpr int kPanelWidth = 360;
constexpr int kPanelHeight = 560;
constexpr int kInnerWidth = kPanelWidth - 28;

std::shared_ptr<UltraCanvasButton> PanelButton(const std::string& id, const std::string& text, int width) {
    auto button = CreateButton(id, 0, 0, width, 26, text);
    button->layoutItem.SetFlexShrink(0.0f);
    return button;
}

std::shared_ptr<UltraCanvasLabel> Note(const std::string& id, const std::string& text, bool error = false) {
    auto label = CreateLabel(id, 0, 0, kInnerWidth, 36, text);
    label->SetFontSize(9.5f);
    label->SetTextColor(error ? PanelColors().error : PanelColors().muted);
    label->SetWrap(TextWrap::WrapWord);
    label->layoutItem.SetFlexShrink(0.0f);
    return label;
}

// The language the place names come back in: the desktop's, "en" for none.
std::string SearchLanguage() {
    std::string language = UltraLocalisation::CurrentLanguage();
    const size_t cut = language.find_first_of("-_");
    if (cut != std::string::npos) language.resize(cut);
    return language.empty() ? "en" : language;
}
} // namespace

UltraDesktopWeatherPanel::UltraDesktopWeatherPanel(const DesktopSettings& settings, UltraDesktopWidgetHub& hub,
                                                   WeatherPanelHooks hooks)
    : UltraDesktopPopupPanel(Tr("Weather"), kPanelWidth, kPanelHeight),
      settings_(settings),
      hub_(hub),
      hooks_(std::move(hooks)) {}

UltraDesktopWeatherPanel::~UltraDesktopWeatherPanel() {
    if (listener_) hub_.RemoveListener(listener_);
}

void UltraDesktopWeatherPanel::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
}

void UltraDesktopWeatherPanel::Build(UltraCanvasWindow& window) {
    const PanelPalette& colors = PanelColors();
    window.layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window.SetPadding(12, 14, 12, 14);

    // The place, and the button that changes it.
    auto header = CreateContainer("weather.header", 0, 0, 0, 0);
    header->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->layoutItem.SetFlexShrink(0.0f);
    place_ = CreateLabel("weather.place", 0, 0, kInnerWidth - 90, 22, "");
    place_->SetFontSize(11.5f);
    place_->SetFontWeight(FontWeight::Bold);
    place_->SetTextColor(colors.text);
    place_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    header->AddChild(place_);
    auto change = PanelButton("weather.change", Tr("Change"), 80);
    change->SetTooltip(Tr("Choose the place the weather is for"));
    change->onClick = [this]() {
        Later([this]() {
            searching_ = !searching_ || !settings_.widgets.HasPlace();
            if (searchRow_) searchRow_->SetVisible(searching_);
            if (searching_ && search_) search_->SetFocus(true);
            Fill();
        });
    };
    header->AddChild(change);
    window.AddChild(header);

    // The place search: a name, Enter or Search, then a click on a result.
    searchRow_ = CreateContainer("weather.searchRow", 0, 0, 0, 0);
    searchRow_->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    searchRow_->layoutItem.SetFlexShrink(0.0f);
    search_ = CreateTextInput("weather.search", 0, 0, 200, 28);
    StyleWidgetInput(*search_);
    search_->SetPlaceholder(Tr("Town or city"));
    search_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    search_->onEnterPressed = [this](const std::string&) {
        Later([this]() { StartSearch(); });
        return true;
    };
    searchRow_->AddChild(search_);
    auto find = PanelButton("weather.find", Tr("Search"), 72);
    find->onClick = [this]() { Later([this]() { StartSearch(); }); };
    searchRow_->AddChild(find);
    searching_ = !settings_.widgets.HasPlace();
    searchRow_->SetVisible(searching_);
    window.AddChild(searchRow_);

    // What changes with the hub's answers and the search.
    body_ = CreateScrollableContainer("weather.body", 0, 0, kInnerWidth, 300, true, false);
    body_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window.AddChild(body_);

    // The settings: the units, on the bar or not, and on to the board.
    auto units = CreateSegmentedControl("weather.units", 0, 0, 120, 26);
    units->AddSegment("\xC2\xB0" "C");
    units->AddSegment("\xC2\xB0" "F");
    units->SetSelectedIndex(settings_.widgets.units == "imperial" ? 1 : 0);
    units->SetTooltip(Tr("Degrees Celsius and km/h, or degrees Fahrenheit and mph"));
    units->layoutItem.SetFlexShrink(0.0f);
    units->onSegmentSelected = [this](int index) {
        const std::string wanted = index == 1 ? "imperial" : "metric";
        Later([this, wanted]() {
            if (hooks_.setUnits) hooks_.setUnits(wanted);
            Fill();
        });
    };
    auto onBar = UltraCanvasSwitch::Create("weather.onBar", 0, 0, Tr("On the bar"), settings_.widgets.weatherOnBar);
    onBar->layoutItem.SetFlexShrink(0.0f);
    onBar->SetTooltip(Tr("The weather beside the clock"));
    onBar->onStateChanged = [this](CheckedState, CheckedState now) {
        const bool on = now == CheckedState::Checked;
        Later([this, on]() {
            if (hooks_.showOnBar) hooks_.showOnBar(on);
        });
    };
    auto settingsRow = CreateContainer("weather.settings", 0, 0, 0, 0);
    settingsRow->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    settingsRow->layoutItem.SetFlexShrink(0.0f);
    settingsRow->AddChild(units);
    settingsRow->AddChild(onBar);
    window.AddChild(settingsRow);

    auto footer = CreateContainer("weather.footer", 0, 0, 0, 0);
    footer->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    footer->layoutItem.SetFlexShrink(0.0f);
    auto board = PanelButton("weather.board", Tr("Widget board"), 120);
    board->SetTooltip(Tr("The weather, news and share prices on a page of their own"));
    board->onClick = [this]() {
        Later([this]() {
            Close();
            if (hooks_.openBoard) hooks_.openBoard();
        });
    };
    footer->AddChild(board);
    auto source = CreateLabel("weather.source", 0, 0, 180, 18, Tr("Weather data by Open-Meteo.com"));
    source->SetFontSize(8.0f);
    source->SetTextColor(colors.muted);
    source->SetAlignment(TextAlignment::Right);
    source->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    footer->AddChild(source);
    window.AddChild(footer);

    haveResults_ = false;
    results_.clear();
    searchError_.clear();
    if (!listener_) listener_ = hub_.AddListener([this]() {
        if (IsOpen()) Fill();
    });
    Fill();
    hub_.Tick();
    if (searching_ && search_) search_->SetFocus(true);
}

void UltraDesktopWeatherPanel::Unbuild() {
    if (listener_) {
        hub_.RemoveListener(listener_);
        listener_ = 0;
    }
    place_.reset();
    searchRow_.reset();
    search_.reset();
    body_.reset();
}

void UltraDesktopWeatherPanel::StartSearch() {
    if (!search_ || searchBusy_) return;
    const std::string name = search_->GetText();
    if (name.find_first_not_of(" \t") == std::string::npos) return;
    searchBusy_ = true;
    searchError_.clear();
    Fill();
    const std::string language = SearchLanguage();
    struct Found {
        std::vector<WeatherPlace> places;
        std::string error;
    };
    work_.Run<Found>(
            [name, language]() {
                Found found;
                found.places = SearchWeatherPlaces(name, language, &found.error);
                return found;
            },
            [this](Found found) {
                searchBusy_ = false;
                results_ = std::move(found.places);
                searchError_ = std::move(found.error);
                haveResults_ = true;
                if (IsOpen()) Fill();
            });
}

void UltraDesktopWeatherPanel::Fill() {
    if (!body_ || !place_) return;
    const WidgetSettings& widgets = settings_.widgets;
    place_->SetText(widgets.HasPlace() ? widgets.placeName : Tr("No place chosen"));
    place_->SetTooltip(widgets.HasPlace() ? widgets.placeName : std::string());
    body_->ClearChildren();

    // The search's answers, above the weather while the search is open.
    if (searching_) {
        if (searchBusy_) {
            body_->AddChild(Note("weather.searching", Tr("Looking for the place...")));
        } else if (!searchError_.empty()) {
            body_->AddChild(Note("weather.searchError", searchError_, true));
        } else if (haveResults_ && results_.empty()) {
            body_->AddChild(Note("weather.noPlace", Tr("No place of that name was found.")));
        } else if (!haveResults_ && !widgets.HasPlace()) {
            body_->AddChild(Note("weather.ask", Tr("Type the name of a town or city and press Enter.")));
        }
        int index = 0;
        for (const WeatherPlace& place : results_) {
            const std::string id = "weather.result" + std::to_string(index++);
            auto row = CreateButton(id, 0, 0, kInnerWidth - 16, 30, DescribePlace(place));
            row->layoutItem.SetFlexShrink(0.0f);
            row->SetTextAlign(TextAlignment::Left);
            row->SetTooltip(TrF("Latitude {0}, longitude {1}", UltraLocalisation::FormatNumber(place.latitude, 2),
                                UltraLocalisation::FormatNumber(place.longitude, 2)));
            row->onClick = [this, place]() {
                Later([this, place]() {
                    if (hooks_.setPlace) hooks_.setPlace(place);
                    searching_ = false;
                    haveResults_ = false;
                    results_.clear();
                    if (search_) search_->SetText("");
                    if (searchRow_) searchRow_->SetVisible(false);
                    Fill();
                });
            };
            body_->AddChild(row);
        }
    }

    if (!widgets.HasPlace()) {
        body_->InvalidateLayout();
        return;
    }
    const WeatherReport* report = hub_.Weather();
    if (!WidgetNetworkAvailable()) {
        body_->AddChild(Note("weather.offline", Tr("This build has no network support")));
    } else if (!report) {
        body_->AddChild(Note("weather.loading", Tr("Reading the weather...")));
    } else if (!report->ok) {
        body_->AddChild(Note("weather.error", TrF("The weather could not be read: {0}", report->error), true));
    } else {
        body_->AddChild(BuildWeatherNow("weather.now", *report, kInnerWidth - 16, 72));
        body_->AddChild(BuildWeatherDays("weather.days", *report, kInnerWidth - 16, 7));
        if (!report->error.empty()) {
            body_->AddChild(Note("weather.stale", TrF("Not updated: {0}", report->error), true));
        }
    }
    body_->InvalidateLayout();
    if (auto* window = Window()) window->RequestRedraw();
}

} // namespace UltraDesktop
