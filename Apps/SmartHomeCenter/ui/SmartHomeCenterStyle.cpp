// Apps/SmartHomeCenter/ui/SmartHomeCenterStyle.cpp
// Version: 0.4.0 - type sizes from the theme (TypeSize, FollowType): labels, buttons, fields and tables;
//                  a label is as tall as its text; its words (ago, security, no room) through Tr, its
//                  dates and times in the person's regional settings
// Version: 0.3.1 - Paragraph is as tall as its wrapped text, not `lines` x (size + 7), which cut the last line
// Version: 0.3.0 - a dark look: cards, texts, buttons, switches, inputs and tables take their colours from the
//                  look in force and again when it changes (UltraCanvasThemeFollow)
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#include "SmartHomeCenterStyle.h"
#include "UltraCanvasSmartHomeIcons.h"

#include <algorithm>
#include <chrono>
#include <ctime>

#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace SmartHomeCenter {

Tone ToneOf(const DeviceView& v) {
    if (v.alert) return kAlarm;
    switch (v.kind) {
        case DeviceKind::Light:
        case DeviceKind::Switch: return v.active ? kLit : kIdle;
        case DeviceKind::Thermostat: return v.active ? kHeat : kClimate;
        case DeviceKind::Lock:
        case DeviceKind::Blind: return v.active ? kOpen : kIdle;
        case DeviceKind::ClimateSensor: return kClimate;
        case DeviceKind::BinarySensor: return v.active ? kSense : kIdle;
        default: return kIdle;
    }
}

UltraCanvas::BadgeVariant StatusVariant(const DeviceView& v) {
    if (v.alert) return BadgeVariant::Danger;
    if (v.active && (v.kind == DeviceKind::Light || v.kind == DeviceKind::Switch || v.kind == DeviceKind::Thermostat))
        return BadgeVariant::Warning;
    if (v.active && v.kind == DeviceKind::BinarySensor) return BadgeVariant::Info;
    if (v.active) return BadgeVariant::Successful;
    return BadgeVariant::Neutral;
}

// ===== TIME AND WORDS =====

namespace {

std::tm Local(int64_t seconds) {
    std::time_t t = static_cast<std::time_t>(seconds);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return local;
}

} // namespace

int64_t NowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string ClockText(int64_t seconds) {
    // In the person's regional settings: 14:05:09, 2:05:09 PM.
    return UltraLocalisation::FormatTime(static_cast<std::time_t>(seconds), UltraLocalisation::TimeStyle::Medium);
}

std::string ShortClockText(int64_t seconds) {
    return UltraLocalisation::FormatTime(static_cast<std::time_t>(seconds), UltraLocalisation::TimeStyle::Short);
}

std::string FileDateText(int64_t seconds) {
    // Not the region's: a file name sorts and reads the same everywhere.
    const std::tm local = Local(seconds);
    char text[16];
    std::strftime(text, sizeof text, "%Y-%m-%d", &local);
    return text;
}

std::string DateTimeText(int64_t seconds) {
    // The month by name in the interface language, the order the region's.
    return UltraLocalisation::FormatDateTime(static_cast<std::time_t>(seconds), UltraLocalisation::DateStyle::Medium,
                                             UltraLocalisation::TimeStyle::Short);
}

std::string AgoText(uint64_t lastSeenMs) {
    if (lastSeenMs == 0) return Tr("never");
    const int64_t seconds = NowSeconds() - static_cast<int64_t>(lastSeenMs / 1000);
    if (seconds < 10) return Tr("just now");
    if (seconds < 60) return TrF("{0} s ago", seconds);
    if (seconds < 3600) return TrF("{0} min ago", seconds / 60);
    return TrF("{0} h ago", seconds / 3600);
}

std::string SecurityText(SmartHomeSecurityLevel level) {
    switch (level) {
        case SmartHomeSecurityLevel::Certified: return Tr("Certified (attested)");
        case SmartHomeSecurityLevel::Encrypted: return Tr("Encrypted");
        case SmartHomeSecurityLevel::Basic: return Tr("Basic");
        default: return Tr("Unencrypted");
    }
}

std::string RoomText(const std::string& room) {
    return room.empty() ? Tr("Not in a room") : room;   // kNoRoom's text, in the reader's language
}

// ===== BUILDING BLOCKS =====

void NoScrollbars(const std::shared_ptr<UltraCanvasContainer>& c) {
    ContainerStyle plain;
    plain.autoShowScrollbars = false;
    c->SetContainerStyle(plain);
}

std::shared_ptr<UltraCanvasContainer> Column(const std::string& id, float gap) {
    auto c = CreateContainer(id);
    c->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    NoScrollbars(c);
    return c;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float gap, CSSLayout::AlignItems align) {
    auto c = CreateContainer(id);
    c->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(align);
    NoScrollbars(c);
    return c;
}

void Fixed(const std::shared_ptr<UltraCanvasUIElement>& e, float w, float h) {
    e->SetElementSize(w < 0 ? CSSLayout::Dimension::Auto() : CSSLayout::Dimension::Px(w),
                      h < 0 ? CSSLayout::Dimension::Auto() : CSSLayout::Dimension::Px(h));
    e->layoutItem.SetFlexGrow(0);
    e->layoutItem.SetFlexShrink(0);
}

void Grow(const std::shared_ptr<UltraCanvasUIElement>& e) {
    e->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    e->layoutItem.SetFlexGrow(1);
    e->layoutItem.SetFlexShrink(1);
    e->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

std::shared_ptr<UltraCanvasContainer> Spacer(const std::string& id) {
    auto s = CreateContainer(id);
    NoScrollbars(s);
    s->layoutItem.SetFlexGrow(1);
    s->layoutItem.SetFlexShrink(1);
    s->layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(0));
    s->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(1));
    return s;
}

std::shared_ptr<UltraCanvasContainer> ScrollColumn(const std::string& id, float gap) {
    auto c = CreateScrollableContainer(id, 0, 0, 0, 0, false, false);
    ContainerStyle scroll = c->GetContainerStyle();
    scroll.autoShowHorizontalScrollbar = false;   // the content wraps; only height overflows
    c->SetContainerStyle(scroll);
    c->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    return c;
}

void PaintDeviceBadge(const std::shared_ptr<UltraCanvasContainer>& badge,
                      const std::shared_ptr<UltraCanvasImageElement>& icon, const DeviceView& view) {
    // The category's colour is the same in both looks; the grey of a device
    // that does not answer is the look's.
    const bool online = view.online;
    const Color category = SmartHomeCategoryColor(view.info.Category);
    UltraCanvasThemeFollow::Style(badge, "fill", [online, category](UltraCanvasContainer& b, const UltraCanvasTheme&) {
        b.SetBackgroundColor(online ? category : Palette::Faint());
    });
    UltraCanvasThemeFollow::Style(icon, "tint", [](UltraCanvasImageElement& i, const UltraCanvasTheme&) {
        i.SetTintColor(Colors::White);
    });
}

void PaintToneBadge(const std::shared_ptr<UltraCanvasContainer>& badge,
                    const std::shared_ptr<UltraCanvasImageElement>& icon, const Tone& tone) {
    UltraCanvasThemeFollow::Style(badge, "fill", [tone](UltraCanvasContainer& b, const UltraCanvasTheme&) {
        b.SetBackgroundColor(tone.Soft());
    });
    UltraCanvasThemeFollow::Style(icon, "tint", [tone](UltraCanvasImageElement& i, const UltraCanvasTheme&) {
        i.SetTintColor(tone.Fg());
    });
}

void Card(const std::shared_ptr<UltraCanvasContainer>& c, float padding) {
    Fill(c, Palette::Surface);
    Frame(c, 1.0f, Palette::Border, 14.0f);
    c->SetPadding(padding);
}

float TypeSize(Type type, const UltraCanvasTheme& theme) {
    switch (type) {
        case Type::Small:   return static_cast<float>(theme.FontSize(ThemeTextRole::Small));
        case Type::Caption: return static_cast<float>(theme.FontSize(ThemeTextRole::Caption));
        case Type::Body:    return static_cast<float>(theme.FontSize(ThemeTextRole::Body));
        case Type::Heading: return static_cast<float>(theme.FontSize(ThemeTextRole::Heading));
        case Type::Title:   return static_cast<float>(theme.FontSize(ThemeTextRole::Title));
        case Type::Display: return static_cast<float>(theme.FontSize(ThemeTextRole::Title) * 1.5);
    }
    return static_cast<float>(theme.FontSize(ThemeTextRole::Body));
}

std::shared_ptr<UltraCanvasLabel> Text(const std::string& id, const std::string& text, Type type,
                                       Look color, bool bold) {
    const float size = TypeSize(type);
    auto label = CreateLabel(id, 0, 0, 0, size * 1.6f, text);
    FollowType(label, type);
    Ink(label, color);
    if (bold) label->SetFontWeight(FontWeight::Bold);
    // As tall as its text at the size the theme gives it.
    label->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    label->layoutItem.SetFlexShrink(0);
    return label;
}

std::shared_ptr<UltraCanvasLabel> Paragraph(const std::string& id, const std::string& text, Type type,
                                            Look color) {
    auto label = Text(id, text, type, color, false);
    label->SetWrap(TextWrap::WrapWord);
    label->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    return label;
}

std::shared_ptr<UltraCanvasLabel> Caption(const std::string& id, const std::string& text) {
    return Text(id, text, Type::Small, Palette::Faint, true);
}

void StyleButton(const std::shared_ptr<UltraCanvasButton>& button, ButtonKind kind) {
    // A button follows the theme, which puts its own colours on it at every
    // change of look; these go over them, here and after each change.
    UltraCanvasThemeFollow::Style(button, "kind", [kind](UltraCanvasButton& b, const UltraCanvasTheme&) {
        switch (kind) {
            case ButtonKind::Primary:
                b.SetColors(Palette::Accent(), Palette::AccentHover(), Palette::AccentPressed(), Palette::AccentFaded());
                b.SetTextColors(Palette::OnAccent());
                b.SetBorder(0, Colors::Transparent);
                b.SetIconMaskColor(Palette::OnAccent());
                break;
            case ButtonKind::Secondary:
                b.SetColors(Palette::Button(), Palette::Hover(), Palette::Pressed(), Palette::Button());
                b.SetTextColors(Palette::Ink());
                b.SetBorder(1, Palette::ControlEdge());
                b.SetIconMaskColor(Palette::Muted());
                break;
            case ButtonKind::Danger:
                b.SetColors(Palette::Button(), kAlarm.Soft(), Turned(Color(250, 220, 220)), Palette::Button());
                b.SetTextColors(kAlarm.Fg());
                b.SetBorder(1, kAlarm.Edge());
                b.SetIconMaskColor(kAlarm.Fg());
                break;
            case ButtonKind::Quiet:
                b.SetColors(Colors::Transparent, Palette::Hover());
                b.SetTextColors(Palette::Muted(), Palette::Ink());
                b.SetBorder(0, Colors::Transparent);
                b.SetIconMaskColor(Palette::Muted());
                break;
        }
    });
}

std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id, const std::string& text, ButtonKind kind,
                                              float height) {
    auto b = CreateButton(id, 0, 0, 120, height, text);
    FollowType(b, Type::Body);
    b->SetCornerRadius(height >= 38 ? 10 : 8);
    b->SetPadding(0, 16);
    StyleButton(b, kind);
    b->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(height));
    b->layoutItem.SetFlexShrink(0);
    return b;
}

void StyleSwitch(const std::shared_ptr<UltraCanvasSwitch>& s) {
    // A style set by hand no longer follows the theme, so the theme goes on
    // first each time and the window's track colours over it. Under a dark
    // look the thumb is the ink - white on either track - since the theme's
    // raised thumb is told from its track by a border this switch has not.
    UltraCanvasThemeFollow::Style(s, "style", [](UltraCanvasSwitch& sw, const UltraCanvasTheme& theme) {
        sw.ApplyTheme(theme);
        SwitchVisualStyle style = sw.GetVisualStyle();
        style.trackOnColor = Palette::Accent();
        style.trackOffColor = Palette::SwitchOff();
        style.trackBorderColor = Colors::Transparent;
        style.thumbBorderColor = Colors::Transparent;
        if (theme.dark) style.thumbColor = theme.roles.ink;
        sw.SetVisualStyle(style);
    });
}

std::shared_ptr<UltraCanvasSwitch> MakeSwitch(const std::string& id, bool on) {
    auto s = UltraCanvasSwitch::Create(id, 0, 0, "", on);
    s->SetTrackSize(46, 26);
    StyleSwitch(s);
    Fixed(s, 48, 28);
    return s;
}

std::shared_ptr<UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& text,
                                                const std::string& placeholder) {
    auto input = CreateTextInput(id, 0, 0, 240, 36);
    // The theme first (a style set by hand no longer follows it), the
    // window's shape and colours over it: a white field with a quiet border
    // under a light look, the theme's well and strong line under a dark one.
    UltraCanvasThemeFollow::Style(input, "style", [](UltraCanvasTextInput& in, const UltraCanvasTheme& theme) {
        TextInputStyle style = TextInputStyle::FromTheme(theme, in.GetStyle());
        style.backgroundColor = Pick({255, 255, 255}, &ThemeRoles::well);
        style.borderColor = Palette::ControlEdge();
        style.focusBorderColor = Palette::Accent();
        style.textColor = Palette::Ink();
        style.placeholderColor = Palette::Faint();
        style.borderRadius = 8;
        style.paddingLeft = style.paddingRight = 10;
        style.fontStyle.fontSize = TypeSize(Type::Body, theme);
        in.SetStyle(style);
    });
    input->SetText(text);
    input->SetPlaceholder(placeholder);
    input->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(36));
    input->layoutItem.SetFlexShrink(0);
    return input;
}

void StyleTable(const std::shared_ptr<UltraCanvasListView>& list) {
    // A style set by hand no longer follows the theme: it is built again
    // from the look in force when that changes, the delegate's ink with it.
    UltraCanvasThemeFollow::Style(list, "style", [](UltraCanvasListView& view, const UltraCanvasTheme& theme) {
        ListViewStyle style;
        style.backgroundColor = Palette::Surface();
        style.headerBackgroundColor = Palette::TableHeader();
        style.headerTextColor = Palette::Muted();
        style.headerFontSize = TypeSize(Type::Small, theme);
        style.headerHeight = 34;
        style.gridLineColor = Palette::TableLine();
        style.showGridLines = false;
        style.alternateRowColors = true;
        style.alternateRowColor = Palette::TableStripe();
        style.selectionBackgroundColor = Palette::AccentSoft();
        style.hoverBackgroundColor = Palette::TableHover();
        if (theme.dark) {
            style.focusRingOnSelectionColor = theme.roles.ink;
            style.scrollbarStyle = ScrollbarStyle::FromTheme(theme, style.scrollbarStyle);
        }
        style.showHeader = true;
        style.rowHeight = view.GetStyle().rowHeight;   // SetRowHeight's, which a new style would reset
        view.SetStyle(style);
        view.SetBackgroundColor(Palette::Surface());
        if (auto* delegate = dynamic_cast<UltraCanvasDefaultListDelegate*>(view.GetDelegate())) {
            delegate->SetTextColor(Palette::Ink());
            delegate->SetSelectedTextColor(Palette::Accent());
            delegate->SetFontSize(TypeSize(Type::Body, theme));
            delegate->SetTextPadding(12);
        }
    });
    list->SetBorders(0.0f, Colors::Transparent);   // the card around it is the frame
}

} // namespace SmartHomeCenter
