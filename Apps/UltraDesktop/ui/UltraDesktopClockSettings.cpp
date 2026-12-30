// Apps/UltraDesktop/ui/UltraDesktopClockSettings.cpp
// The clock's settings window. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopClockSettings.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasSwitch.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <ctime>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace Kit = UltraCanvas::SettingsPageKit;

namespace UltraDesktop {

namespace {

constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 590;
constexpr int kPreviewWidth = 220;
constexpr int kPad = 20;
constexpr int kTileWidth = 104;
constexpr int kTileHeight = 108;
constexpr int kPictureHeight = 78;
constexpr int kCaptionWidth = 170;
constexpr int kChoiceWidth = 460;
constexpr uint32_t kTickMs = 200;

// The choices as the settings file calls them, in the order they are shown.
constexpr std::array<const char*, 3> kHours = {"region", "24", "12"};
constexpr std::array<const char*, 3> kWeekdays = {"none", "short", "long"};
constexpr std::array<const char*, 4> kDates = {"none", "short", "numbers", "year"};

template <size_t N>
int IndexOf(const std::array<const char*, N>& ids, const std::string& id) {
    for (size_t i = 0; i < N; ++i) {
        if (id == ids[i]) return static_cast<int>(i);
    }
    return 0;
}

// How much larger than on the bar, so that it fills the preview's column.
float PreviewScale(ClockPlace place) {
    switch (place) {
        case ClockPlace::Lying: return 1.5f;
        case ClockPlace::Panel: return 1.6f;
        case ClockPlace::Upright: break;
    }
    return 3.0f;
}

std::shared_ptr<UltraCanvasSegmentedControl> MakeSegments(const std::string& id, const std::vector<std::string>& texts) {
    auto control = CreateSegmentedControl(id, 0, 0, kChoiceWidth, 30);
    for (const std::string& text : texts) control->AddSegment(text);
    SegmentedControlStyle style = control->GetStyle();
    style.minFontSize = 8.0f;   // a longer language
    control->SetStyle(style);
    return control;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, const std::string& caption,
                                              const std::shared_ptr<UltraCanvasUIElement>& control) {
    auto row = Kit::MakeLabelledRow(id, caption, control, kCaptionWidth, 34);
    row->size.width = CSSLayout::Dimension::Px(kCaptionWidth + 10 + kChoiceWidth);   // wider than the kit's texts
    control->layoutItem.SetFlexShrink(0.0f);
    return row;
}

} // namespace

UltraDesktopClockSettings::~UltraDesktopClockSettings() {
    if (window_) window_->onWindowClosed = nullptr;
    Forget();
}

void UltraDesktopClockSettings::Forget() {
    open_ = false;
    if (timer_ != 0) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
        timer_ = 0;
    }
}

void UltraDesktopClockSettings::Raise(UltraCanvasWindowBase* over) {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->MoveToScreenOfWindow(over);
    window_->RaiseAndFocus();
}

void UltraDesktopClockSettings::Close() {
    if (open_ && window_) window_->Close();
}

void UltraDesktopClockSettings::Open(UltraCanvasWindowBase* over, const ClockSettings& settings, ClockPlace place,
                                     const ClockColors& colors, std::function<void(const ClockSettings&)> onChange) {
    settings_ = settings;
    onChange_ = std::move(onChange);
    WindowConfig config;
    config.title = Tr("Clock settings");
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    config.minWidth = 640;
    config.minHeight = 420;
    window_ = CreateWindow(config);
    if (!window_ || !window_->IsCreated()) return;
    // In the middle of the desktop's monitor: `over` can be a narrow bar.
    if (over) window_->CenterOnScreenOfWindow(over);
    else window_->CenterOnActiveWindow();
    open_ = true;
    window_->onWindowClosed = [this]() { Forget(); };
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window_->SetBackgroundColor(Kit::PageBackground());
    UltraCanvasWindow* raw = window_.get();
    window_->SetEventCallback([raw](const UCEvent& event) {
        if (event.type != UCEventType::KeyUp || event.virtualKey != UCKeys::Escape) return false;
        raw->Close();
        return true;
    });

    auto main = CreateContainer("clockSet.main", 0, 0, 0, 0);
    main->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    main->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    main->AddChild(BuildPreview(place, colors));
    main->AddChild(BuildChoices(colors));
    window_->AddChild(main);

    auto foot = CreateContainer("clockSet.foot", 0, 0, 0, 0);
    foot->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    foot->layoutItem.SetFlexShrink(0.0f);
    foot->SetPadding(8, kPad, 8, kPad);
    foot->SetBorderTop(1, Kit::Rule());
    Kit::FollowKitLook(foot, [](UltraCanvasUIElement& element) { element.SetBorderTop(1, Kit::Rule()); });
    foot->AddChild(Kit::MakeButton("clockSet.reset", Tr("Restore defaults"), 170, [this]() {
        settings_ = ClockSettings();
        Fill();
        Changed();
    }));
    foot->AddChild(Kit::MakeButton("clockSet.close", Tr("Close"), 100, [raw]() { raw->Close(); }));
    window_->AddChild(foot);

    // As many designs beside one another as the window is wide.
    window_->onWindowResize = [this](int width, int) {
        const int room = std::max(kTileWidth + 16, width - kPreviewWidth - 2 * kPad);
        designs_->SetElementSize(Size2Df(static_cast<float>(room), static_cast<float>(designs_->ContentHeightFor(room))));
    };
    int width = 0, height = 0;
    window_->GetWindowSize(width, height);
    window_->onWindowResize(width, height);

    Fill();
    preview_->Show(settings_);
    Tick();
    window_->Show();
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        timer_ = app->StartTimer(kTickMs, /*periodic=*/true, [this](TimerId) { Tick(); });
    }
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopClockSettings::BuildPreview(ClockPlace place,
                                                                              const ClockColors& colors) {
    // The bar's own ground, whatever the window's look.
    auto column = CreateContainer("clockSet.bar", 0, 0, 0, 0);
    column->SetBackgroundColor(colors.back);
    column->SetElementSize(CSSLayout::Dimension::Px(kPreviewWidth), CSSLayout::Dimension::Auto());
    column->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    column->layoutItem.SetFlexShrink(0.0f);
    column->SetPadding(kPad, 10, kPad, 10);

    auto middle = CreateContainer("clockSet.middle", 0, 0, 0, 0);
    middle->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    middle->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    preview_ = std::make_unique<UltraDesktopToolbarClock>("clockSet.preview", place, colors, PreviewScale(place));
    middle->AddChild(preview_->Element());
    column->AddChild(middle);

    const auto words = [&column](const std::string& id, float size, const Color& color) {
        auto label = CreateLabel(id, "");
        label->SetFontSize(size);
        label->SetTextColor(color);
        label->SetWrap(TextWrap::WrapWord);
        label->SetAlignment(TextAlignment::Center);
        label->SetElementSize(CSSLayout::Dimension::Px(kPreviewWidth - 20), CSSLayout::Dimension::Auto());
        label->layoutItem.SetFlexShrink(0.0f);
        column->AddChild(label);
        return label;
    };
    today_ = words("clockSet.today", Kit::TextFontSize(), colors.ink);
    time_ = words("clockSet.time", Kit::NoteFontSize(), colors.ticks);
    return column;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopClockSettings::BuildChoices(const ClockColors& colors) {
    auto page = CreateScrollableContainer("clockSet.page", 0, 0, 0, 0, true, false);
    page->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    page->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    page->SetPadding(14, kPad, 14, kPad);

    const auto heading = [&page](const std::string& id, const std::string& text) {
        auto label = Kit::MakeLabel(id, text, Kit::TitleFontSize());
        label->SetFontWeight(FontWeight::Bold);
        label->layoutItem.SetFlexShrink(0.0f);
        page->AddChild(label);
    };

    // Every design as a clock that runs, on the bar's ground.
    heading("clockSet.designTitle", Tr("Design"));
    designs_ = std::make_shared<UltraCanvasGalleryPicker>("clockSet.designs", 0, 0, 600, 240);
    designs_->SetTileSize(kTileWidth, kTileHeight, kPictureHeight);
    designs_->SetPictureBackground(colors.back);
    designs_->SetAccessibleName(Tr("Design"));
    designs_->layoutItem.SetFlexShrink(0.0f);
    designs_->SetMargin(0, 0, 0, -8);   // its tiles, not its padding, in line with the headings
    std::vector<GalleryPickerItem> tiles;
    for (const GaugeClockDesign design : GetGaugeClockDesigns()) {
        const long width = kTileWidth - 12, height = kPictureHeight;
        auto clock = CreateGaugeDiagramElement("clockSet.design." + GetGaugeClockDesignId(design), 0, 0, width, height);
        clock->SetMode(GaugeMode::AnalogClock);
        clock->SetClockDesign(design);
        clock->SetClockCompact(true);
        clock->SetShowLabels(false);
        clock->SetBackgroundColor(colors.back);
        clock->SetClockHandColor(colors.ink);
        clock->SetClockTickColor(colors.ticks);
        clock->SetTrackColor(colors.ink.WithAlpha(45));
        clock->SetGaugeColor(colors.accent);
        tiles.push_back({GetGaugeClockDesignName(design), "", "", clock});
    }
    designs_->SetItems(tiles);
    designs_->onSelectionChanged = [this](int index) {
        const std::vector<GaugeClockDesign>& all = GetGaugeClockDesigns();
        if (index < 0 || index >= static_cast<int>(all.size())) return;
        settings_.design = GetGaugeClockDesignId(all[static_cast<size_t>(index)]);
        Fill();
        Changed();
    };
    page->AddChild(designs_);

    heading("clockSet.showTitle", Tr("Time and date"));
    seconds_ = UltraCanvasSwitch::Create("clockSet.seconds", 0, 0, Tr("Show the seconds"), true);
    seconds_->onStateChanged = [this](CheckedState, CheckedState now) {
        if (filling_) return;
        settings_.seconds = now == CheckedState::Checked;
        Fill();
        Changed();
    };
    page->AddChild(MakeRow("clockSet.secondsRow", Tr("Seconds"), seconds_));

    // The day and the date are offered as they read today.
    const std::tm now = ClockNow();
    hours_ = MakeSegments("clockSet.hours", {Tr("Regional format"), Tr("24 hours"), Tr("12 hours")});
    hours_->onSegmentSelected = [this](int index) {
        if (filling_ || index < 0) return;
        settings_.hours = kHours[static_cast<size_t>(index)];
        Fill();
        Changed();
    };
    page->AddChild(MakeRow("clockSet.hoursRow", Tr("Hours"), hours_));

    weekday_ = MakeSegments("clockSet.weekday", {Tr("Off"), ClockWeekdayWords("short", now), ClockWeekdayWords("long", now)});
    weekday_->onSegmentSelected = [this](int index) {
        if (filling_ || index < 0) return;
        settings_.weekday = kWeekdays[static_cast<size_t>(index)];
        Changed();
    };
    page->AddChild(MakeRow("clockSet.weekdayRow", Tr("Name of the day"), weekday_));

    date_ = MakeSegments("clockSet.date", {Tr("Off"), ClockDateWords("short", now), ClockDateWords("numbers", now),
                                           ClockDateWords("year", now)});
    date_->onSegmentSelected = [this](int index) {
        if (filling_ || index < 0) return;
        settings_.date = kDates[static_cast<size_t>(index)];
        Changed();
    };
    page->AddChild(MakeRow("clockSet.dateRow", Tr("Date"), date_));
    return page;
}

void UltraDesktopClockSettings::Fill() {
    filling_ = true;
    const GaugeClockDesign design = ClockDesignOf(settings_);
    const std::vector<GaugeClockDesign>& all = GetGaugeClockDesigns();
    designs_->SetSelectedIndex(static_cast<int>(std::find(all.begin(), all.end(), design) - all.begin()));
    for (const GalleryPickerItem& tile : designs_->GetItems()) {
        auto* clock = static_cast<UltraCanvasGaugeDiagramElement*>(tile.picture.get());
        clock->SetClockSeconds(settings_.seconds);
        clock->SetClockHours(ClockHoursOf(settings_));
    }
    designs_->RequestRedraw();
    // A design without seconds keeps the choice for the next one.
    const bool canShowSeconds = HasGaugeClockSeconds(design);
    seconds_->SetChecked(settings_.seconds && canShowSeconds);
    seconds_->SetDisabled(!canShowSeconds);
    seconds_->SetTooltip(canShowSeconds ? std::string() : Tr("This design has no seconds."));
    hours_->SetSelectedIndex(IndexOf(kHours, settings_.hours));
    weekday_->SetSelectedIndex(IndexOf(kWeekdays, settings_.weekday));
    date_->SetSelectedIndex(IndexOf(kDates, settings_.date));
    filling_ = false;
}

void UltraDesktopClockSettings::Changed() {
    preview_->Show(settings_);
    ticked_ = -1;
    Tick();
    if (onChange_) onChange_(settings_);
}

void UltraDesktopClockSettings::Tick() {
    if (!open_) return;
    const long long second = static_cast<long long>(std::time(nullptr));
    if (second == ticked_) return;
    ticked_ = second;
    // The gallery's pictures are drawn by it, not by themselves.
    designs_->RequestRedraw();
    preview_->Update();
    today_->SetText(TodayInWords());
    time_->SetText(FormatGaugeClockTime(ClockNow(), ClockHoursOf(settings_), settings_.seconds));
}

} // namespace UltraDesktop
