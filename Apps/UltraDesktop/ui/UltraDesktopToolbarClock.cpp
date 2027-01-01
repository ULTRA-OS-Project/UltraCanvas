// Apps/UltraDesktop/ui/UltraDesktopToolbarClock.cpp
// The toolbar's clock. See the header.
// Version: 0.1.1 - enlarged, a long name of the day is drawn whole: the smallest size is the bar's, not enlarged with it
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopToolbarClock.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr float kUprightWidth = 48;      // UltraDesktopWindow's kInfoPanelWidth
constexpr float kLyingHeight = 52;       // its kStripHeight
constexpr float kPanelHeight = 44;
constexpr float kPanelWidth = 92;        // a line of figures in the panel's head
constexpr float kPanelWords = 52;        // the words beside a dial there
constexpr float kLyingFigures = 84;      // a line of figures on a lying bar
constexpr float kSmallestWords = 6.5f;   // a long name of the day is drawn smaller, down to this: what can
                                         // be read, so the same however much the clock is enlarged

} // namespace

GaugeClockDesign ClockDesignOf(const ClockSettings& settings) {
    GaugeClockDesign design = GaugeClockDesign::Classic;
    GetGaugeClockDesignById(settings.design, design);
    return design;
}

GaugeClockHours ClockHoursOf(const ClockSettings& settings) {
    if (settings.hours == "24") return GaugeClockHours::TwentyFour;
    if (settings.hours == "12") return GaugeClockHours::Twelve;
    return GaugeClockHours::AsRegion;
}

std::tm ClockNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local = {};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return local;
}

std::string TodayInWords() {
    return UltraLocalisation::FormatDate(ClockNow(), UltraLocalisation::DateStyle::Full);
}

std::string DatePatternWithoutYear(std::string_view pattern) {
    // The pattern's letters, outside quotes, are its fields; the rest is text
    // between them. The year goes, and with it what joins it to the field
    // beside it - all but a point right after a field, which belongs to that
    // ("28.12.").
    std::string kept;          // up to and with the last field that stays
    std::string between;       // the text since
    bool afterYear = false;    // the text now read follows the year
    for (size_t i = 0; i < pattern.size();) {
        const char c = pattern[i];
        if (c == '\'') {
            const size_t end = pattern.find('\'', i + 1);
            const size_t next = end == std::string_view::npos ? pattern.size() : end + 1;
            between += pattern.substr(i, next - i);
            i = next;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            size_t next = i;
            while (next < pattern.size() && pattern[next] == c) ++next;
            if (c == 'y' || c == 'u' || c == 'Y') {
                if (!kept.empty() && !between.empty() && between.front() == '.') kept += '.';
                afterYear = true;
            } else {
                if (!afterYear) kept += between;
                else if (!kept.empty()) kept += ' ';   // a year in the middle
                kept += pattern.substr(i, next - i);
                afterYear = false;
            }
            between.clear();
            i = next;
        } else {
            between += c;
            ++i;
        }
    }
    return afterYear ? kept : kept + between;
}

std::string ClockDateWords(const std::string& date, const std::tm& day) {
    const UltraLocalisation::LocaleFormats formats = UltraLocalisation::CurrentFormats();
    if (date == "short") {
        // The long date's, whose month is a name everywhere (the medium one
        // is figures in German), with the name short.
        std::string pattern = DatePatternWithoutYear(formats.longDate);
        if (const size_t month = pattern.find("MMMM"); month != std::string::npos) pattern.erase(month, 1);
        return UltraLocalisation::FormatDatePattern(day, pattern, formats);
    }
    if (date == "numbers") {
        return UltraLocalisation::FormatDatePattern(day, DatePatternWithoutYear(formats.shortDate), formats);
    }
    if (date == "year") return UltraLocalisation::FormatDate(day, UltraLocalisation::DateStyle::Short);
    return {};
}

std::string ClockWeekdayWords(const std::string& weekday, const std::tm& day) {
    if (weekday != "short" && weekday != "long") return {};
    return UltraLocalisation::FormatDatePattern(day, weekday == "long" ? "EEEE" : "EEE",
                                                UltraLocalisation::CurrentFormats());
}

UltraDesktopToolbarClock::UltraDesktopToolbarClock(const std::string& id, ClockPlace place, const ClockColors& colors,
                                                   float scale)
    : place_(place), colors_(colors), scale_(scale), id_(id) {
    box_ = CreateContainer(id, 0, 0, 0, 0);
    box_->layoutItem.SetFlexShrink(0.0f);
}

std::shared_ptr<UltraCanvasLabel> UltraDesktopToolbarClock::AddWords(UltraCanvasContainer& to, const std::string& name,
                                                                     float fontSize, float height, float width) {
    auto label = CreateLabel(id_ + "." + name, "");
    label->SetFontSize(fontSize * scale_);
    label->SetPadding(0);
    label->SetTextColor(colors_.ink);
    label->layoutItem.SetFlexShrink(0.0f);
    if (width > 0) {
        // A box of its own size: a longer text is drawn smaller to fit it.
        label->SetMinFontSize(kSmallestWords);
        label->SetElementSize(Size2Df(width * scale_, height * scale_));
        label->SetAlignment(TextAlignment::Center);
    } else {
        label->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(height * scale_));
    }
    label->SetEventCallback(onPress);
    to.AddChild(label);
    return label;
}

void UltraDesktopToolbarClock::Show(const ClockSettings& settings) {
    settings_ = settings;
    const GaugeClockDesign design = ClockDesignOf(settings);
    const bool dial = IsGaugeClockDial(design);
    const bool seconds = settings.seconds && HasGaugeClockSeconds(design);
    const bool weekday = settings.weekday != "none";
    const bool date = settings.date != "none";
    const auto px = [this](float size) { return CSSLayout::Dimension::Px(size * scale_); };

    box_->ClearChildren();
    box_->boxConstraints.reset();
    weekday_.reset();
    date_.reset();
    oneLine_ = false;
    box_->SetBackgroundColor(colors_.back);
    if (place_ == ClockPlace::Panel) box_->SetBorderRadius(8 * scale_);
    box_->SetEventCallback(onPress);

    // The clock itself, `width` by `height`.
    const auto addFace = [&](float width, float height) {
        face_ = CreateGaugeDiagramElement(id_ + ".Face", 0, 0, static_cast<long>(width * scale_),
                                          static_cast<long>(height * scale_));
        face_->SetMode(GaugeMode::AnalogClock);
        face_->SetClockDesign(design);
        face_->SetClockSeconds(seconds);
        face_->SetClockHours(ClockHoursOf(settings));
        face_->SetClockCompact(true);
        // The numbers on Classic once it is large enough to read them.
        face_->SetShowLabels(width * scale_ >= 100);
        face_->SetBackgroundColor(colors_.back);
        face_->SetClockHandColor(colors_.ink);
        face_->SetClockTickColor(colors_.ticks);
        face_->SetTrackColor(colors_.ink.WithAlpha(45));
        face_->SetGaugeColor(colors_.accent);
        face_->layoutItem.SetFlexShrink(0.0f);
        face_->SetElementSize(Size2Df(width * scale_, height * scale_));
        face_->SetEventCallback(onPress);
        box_->AddChild(face_);
    };

    if (place_ == ClockPlace::Upright) {
        // The clock, the name of the day and the date under one another.
        box_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        const float face = dial ? kUprightWidth
                                : std::max(16.0f, GetGaugeClockHeight(design, kUprightWidth - 4, seconds)) + 4;
        const float above = dial ? 0.0f : 4.0f;
        float height = above + face;
        addFace(kUprightWidth, face);
        if (weekday) weekday_ = AddWords(*box_, "Weekday", 9.0f, 13, kUprightWidth - 2);
        if (date) date_ = AddWords(*box_, "Date", 9.0f, 13, kUprightWidth - 2);
        height += (weekday ? 13 : 0) + (date ? 13 : 0) + (weekday || date ? 5 : 4);
        box_->SetPadding(above * scale_, 0, 0, 0);
        box_->SetElementSize(px(kUprightWidth), px(height));
    } else {
        const bool panel = place_ == ClockPlace::Panel;
        const float height = panel ? kPanelHeight : kLyingHeight;
        if (dial) {
            // The dial, and the words beside it.
            box_->layout.SetFlexRow().SetFlexGap(7 * scale_).SetFlexAlignItems(CSSLayout::AlignItems::Center)
                    .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
            addFace(height - 4, height - 4);
            if (weekday || date) {
                auto words = CreateContainer(id_ + ".Words", 0, 0, 0, 0);
                words->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(
                        panel ? CSSLayout::AlignItems::Center : CSSLayout::AlignItems::Start);
                words->layoutItem.SetFlexShrink(0.0f);
                words->SetEventCallback(onPress);
                const float width = panel ? kPanelWords : 0.0f;
                if (weekday) weekday_ = AddWords(*words, "Weekday", 11.0f, 16, width);
                if (date) date_ = AddWords(*words, "Date", 11.0f, 16, width);
                box_->AddChild(words);
            }
            const float after = weekday || date ? (panel ? 4.0f : 12.0f) : 4.0f;
            box_->SetPadding(0, after * scale_, 0, 4 * scale_);
            box_->SetElementSize(CSSLayout::Dimension::Auto(), px(height));
        } else {
            // The figures over one line with the day and the date.
            oneLine_ = weekday && date;
            box_->layout.SetFlexColumn().SetFlexGap(2 * scale_).SetFlexAlignItems(CSSLayout::AlignItems::Center)
                    .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
            const float width = panel ? kPanelWidth : kLyingFigures;
            const float room = height - 8 - (weekday || date ? 16 : 0);
            addFace(width - 8, std::min(room, GetGaugeClockHeight(design, width - 8, seconds)));
            if (weekday || date) {
                auto words = AddWords(*box_, "Date", 9.5f, 14, panel ? width - 8 : 0.0f);
                if (date) date_ = words;
                else weekday_ = words;
            }
            if (panel) {
                box_->SetElementSize(px(width), px(height));
            } else {
                box_->SetPadding(0, 8 * scale_, 0, 8 * scale_);
                CSSLayout::BoxConstraints limits;
                limits.minWidth = px(width);
                box_->boxConstraints = limits;
                box_->SetElementSize(CSSLayout::Dimension::Auto(), px(height));
            }
        }
    }
    stamp_.clear();
    Update();
    box_->InvalidateLayout();
    box_->RequestRedraw();
}

void UltraDesktopToolbarClock::Update() {
    if (!face_) return;
    const std::tm now = ClockNow();
    const std::string words = TodayInWords() + ", " + FormatGaugeClockTime(now, ClockHoursOf(settings_));
    if (words == stamp_) return;
    stamp_ = words;
    box_->SetTooltip(words);
    face_->SetTooltip(words);
    const std::string day = ClockWeekdayWords(settings_.weekday, now), date = ClockDateWords(settings_.date, now);
    if (weekday_) weekday_->SetText(day);
    if (date_) date_->SetText(oneLine_ ? day + ", " + date : date);
    for (const auto& label : {weekday_, date_}) {
        if (label) label->SetTooltip(words);
    }
}

} // namespace UltraDesktop
