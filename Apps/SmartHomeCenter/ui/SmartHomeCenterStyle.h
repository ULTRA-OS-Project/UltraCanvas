// Apps/SmartHomeCenter/ui/SmartHomeCenterStyle.h
// SmartHome Center's look, shared by the window and its pages: one palette
// (a cool grey canvas, white cards, one accent), a warm colour per kind of
// "active" so a glance says what is on - amber for light and power, coral
// for heat, green for an open lock or blind, blue for a sensor reporting,
// red for an alarm - and the few building blocks every page is made of
// (rows and columns that lay out by flex, cards, labels, buttons, tables).
// Version: 0.4.0 - type sizes from the theme (Type: Small ... Display, the theme's text roles over its base
//                  size and the desktop's text scale), not points of the design's own; labels as tall as
//                  their text
// Version: 0.3.0 - a dark look: each colour is a function (Palette::Surface(), Palette::Muted() ...) - the design's
//                  constant under a light look, the theme's role under a dark one - a Tone gives its three
//                  colours for the look in force, and every element styled here is styled again when the
//                  look changes
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "SmartHomeCenterModel.h"

#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"

#include <cstdint>
#include <memory>
#include <string>

namespace SmartHomeCenter {

using UltraCanvas::Color;

// ===== PALETTE =====
// The light look is the design's own colours, as they are. The dark look is
// the framework theme's roles (UltraCanvasTheme.h), so the surfaces here and
// the elements that style themselves (dropdowns, badges, dialogs) are one
// dark look. Which of the two is the desktop's, or the one chosen for this
// program alone (Settings > Theme). Each colour is a function, read when an
// element is styled and handed over uncalled where an element is to keep it
// (a Look): UltraCanvasThemeFollow calls it again when the look changes, so
// an open window turns dark or light at once.
using Look = UltraCanvas::UltraCanvasThemeFollow::Tone;   // Color (*)()

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline bool DarkLook() { return UltraCanvas::UltraCanvasTheme::Current().dark; }
// The design's colour under a light look, the theme's role under a dark one.
inline Color Pick(const Color& light, Color UltraCanvas::ThemeRoles::* dark) {
    return DarkLook() ? Roles().*dark : light;
}
// The design's colour under a light look, its dark counterpart of the same
// hue under a dark one: the pale tints and the coloured borders.
inline Color Turned(const Color& light) { return UltraCanvas::UltraCanvasTheme::Current().ForThisLook(light); }
// A value colour as it is under a light look; under a dark one lightened
// until it reads on a panel (4.5:1), its hue kept.
inline Color Readable(Color c) {
    if (!DarkLook()) return c;
    const Color panel = Roles().panel;
    for (int i = 0; i < 8 && UltraCanvas::UltraCanvasTheme::Contrast(c, panel) < 4.5; ++i)
        c = c.Blend(Color(255, 255, 255, c.a), 0.12f);
    return c;
}

namespace Palette {
inline Color Canvas()        { return Pick({243, 245, 250}, &UltraCanvas::ThemeRoles::ground); }
inline Color Surface()       { return Pick({255, 255, 255}, &UltraCanvas::ThemeRoles::panel); }
inline Color Border()        { return Pick({228, 232, 240}, &UltraCanvas::ThemeRoles::line); }
inline Color Ink()           { return Pick({ 27,  33,  50}, &UltraCanvas::ThemeRoles::ink); }
inline Color Muted()         { return Pick({107, 115, 133}, &UltraCanvas::ThemeRoles::inkMuted); }
inline Color Faint()         { return Pick({160, 167, 182}, &UltraCanvas::ThemeRoles::inkFaint); }
inline Color Accent()        { return Pick({ 69,  96, 230}, &UltraCanvas::ThemeRoles::accent); }
inline Color AccentSoft()    { return Pick({232, 236, 253}, &UltraCanvas::ThemeRoles::accentSoft); }
inline Color Hover()         { return Pick({240, 242, 247}, &UltraCanvas::ThemeRoles::hover); }
// The accent as a fill: under the pointer, pressed, not to be pressed, and the text on it.
inline Color AccentHover()   { return Pick({ 56,  82, 214}, &UltraCanvas::ThemeRoles::accentHover); }
inline Color AccentPressed() { return Pick({ 46,  68, 190}, &UltraCanvas::ThemeRoles::accentHover); }
inline Color AccentFaded()   { return DarkLook() ? Roles().accent.Blend(Roles().panel, 0.6f) : Color(170, 180, 220); }
inline Color OnAccent()      { return Pick({255, 255, 255}, &UltraCanvas::ThemeRoles::onAccent); }
// A button at rest on a card, the edge of a button or a field, and a surface while pressed.
inline Color Button()        { return Pick({255, 255, 255}, &UltraCanvas::ThemeRoles::raised); }
inline Color ControlEdge()   { return Pick({228, 232, 240}, &UltraCanvas::ThemeRoles::lineStrong); }
inline Color Pressed()       { return Pick({228, 232, 240}, &UltraCanvas::ThemeRoles::pressed); }
inline Color AccentSoftPressed() { return Pick({220, 226, 252}, &UltraCanvas::ThemeRoles::pressed); }
// The text of a navigation entry that is not the current one.
inline Color NavInk()        { return Pick({ 58,  66,  86}, &UltraCanvas::ThemeRoles::ink); }
// A switch that is off, a slider's track and its handle.
inline Color SwitchOff()     { return Pick({214, 219, 230}, &UltraCanvas::ThemeRoles::pressed); }
inline Color SliderTrack()   { return Pick({226, 230, 239}, &UltraCanvas::ThemeRoles::pressed); }
inline Color SliderHandle()  { return Pick({255, 255, 255}, &UltraCanvas::ThemeRoles::raised); }
// A table: its header, every other row, the row under the pointer, its lines; a chart's grid.
inline Color TableHeader()   { return Pick({247, 248, 251}, &UltraCanvas::ThemeRoles::raised); }
inline Color TableStripe()   { return Pick({250, 251, 253}, &UltraCanvas::ThemeRoles::well); }
inline Color TableHover()    { return Pick({244, 246, 250}, &UltraCanvas::ThemeRoles::hover); }
inline Color TableLine()     { return Pick({238, 240, 245}, &UltraCanvas::ThemeRoles::line); }
inline Color ChartGrid()     { return Pick({236, 239, 245}, &UltraCanvas::ThemeRoles::line); }
} // namespace Palette

// A kind of "active", in the light look's colours: read them through Fg(),
// Soft() and Edge(), which give the look in force (under a dark look the
// colour lightened until it reads, the pale tint and its border turned dark
// with their hue kept, a plain border the theme's line).
struct Tone {
    Color fg, soft, border;
    Color Fg() const { return Readable(fg); }
    Color Soft() const { return Turned(soft); }
    Color Edge() const { return border == Color(228, 232, 240) ? Palette::Border() : Turned(border); }
};
inline const Tone kIdle    {Color(120, 128, 146), Color(241, 243, 247), Color(228, 232, 240)};
inline const Tone kLit     {Color(232, 150, 20),  Color(255, 246, 229), Color(249, 213, 140)};
inline const Tone kHeat    {Color(240, 100, 60),  Color(255, 240, 234), Color(250, 196, 176)};
inline const Tone kOpen    {Color(34, 160, 107),  Color(229, 246, 238), Color(160, 220, 190)};
inline const Tone kSense   {Color(46, 124, 246),  Color(232, 241, 253), Color(170, 200, 248)};
inline const Tone kAlarm   {Color(229, 72, 77),   Color(253, 236, 236), Color(246, 180, 182)};
inline const Tone kClimate {Color(46, 124, 246),  Color(236, 244, 255), Color(228, 232, 240)};

namespace Palette {
// The two tones a text takes: an alarm, a sensor reporting.
inline Color Alarm()         { return kAlarm.Fg(); }
inline Color Sense()         { return kSense.Fg(); }
} // namespace Palette

// The three an element keeps (UltraCanvasThemeFollow): set now, and again
// when the look changes. A later one on the same element replaces the
// earlier, so a row selected, then not, is one call each time.
template <class E> void Fill(const std::shared_ptr<E>& e, Look look) { UltraCanvas::UltraCanvasThemeFollow::Fill(e, look); }
template <class E> void Ink(const std::shared_ptr<E>& e, Look look) { UltraCanvas::UltraCanvasThemeFollow::Ink(e, look); }
template <class E> void Frame(const std::shared_ptr<E>& e, float width, Look look, float radius = 0.0f) {
    UltraCanvas::UltraCanvasThemeFollow::Frame(e, width, look, radius);
}
// The same for a tone that came from a device's state: a disc in the tone's
// pale tint with its icon in the tone's colour.
void PaintToneBadge(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& badge,
                    const std::shared_ptr<UltraCanvas::UltraCanvasImageElement>& icon, const Tone& tone);

// The colour a device's tile, badge and icon take from its state.
Tone ToneOf(const DeviceView& v);
// The status pill in the same colours: amber for light, heat and power,
// green for open, blue for a sensor reporting, red for an alarm.
UltraCanvas::BadgeVariant StatusVariant(const DeviceView& v);

// ===== TYPE =====
// The sizes text takes, from the theme in force: its base size (the
// desktop's interface font: 12 for the bundled Ubuntu, 13 for SF, 9 for
// Segoe UI) by a text role's ratio by the desktop's text scale. Small and
// Caption for notes, counts and section captions; Body for what is read;
// Heading for a card's or a device's name; Title for a page's; Display for
// the one big reading on a device's controls.
enum class Type { Small, Caption, Body, Heading, Title, Display };
float TypeSize(Type type, const UltraCanvas::UltraCanvasTheme& theme);
inline float TypeSize(Type type) { return TypeSize(type, UltraCanvas::UltraCanvasTheme::Current()); }
// The size on an element with SetFontSize (a label, a button, a checkbox),
// now and again when the look changes - a theme of another size, or the
// desktop's text scale.
template <class E> void FollowType(const std::shared_ptr<E>& e, Type type) {
    UltraCanvas::UltraCanvasThemeFollow::Style(e, "type", [type](E& el, const UltraCanvas::UltraCanvasTheme& theme) {
        el.SetFontSize(TypeSize(type, theme));
    });
}

// ===== TIME AND WORDS =====
int64_t NowSeconds();
std::string ClockText(int64_t seconds);          // "14:05:09", local, in the person's regional settings
std::string ShortClockText(int64_t seconds);     // "14:05", "2:05 PM"
std::string FileDateText(int64_t seconds);       // "2026-12-14", for a file name
std::string DateTimeText(int64_t seconds);       // "14 Dec 2026, 14:05", local, the region's order and month names
std::string AgoText(uint64_t lastSeenMs);        // "3 min ago"
std::string SecurityText(UltraCanvas::SmartHome::SmartHomeSecurityLevel level);
std::string RoomText(const std::string& room);   // the name, or "Not in a room"

// ===== BUILDING BLOCKS =====
void NoScrollbars(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& c);
std::shared_ptr<UltraCanvas::UltraCanvasContainer> Column(const std::string& id, float gap);
std::shared_ptr<UltraCanvas::UltraCanvasContainer> Row(
    const std::string& id, float gap,
    UltraCanvas::CSSLayout::AlignItems align = UltraCanvas::CSSLayout::AlignItems::Center);
// A fixed size; -1 leaves that side to the layout.
void Fixed(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& e, float w, float h);
// Takes what is left along the parent's direction, stretched across it.
void Grow(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& e);
// A flexible gap that pushes what follows it to the far end of a row.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> Spacer(const std::string& id);
// A column that scrolls when its content is taller than it.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> ScrollColumn(const std::string& id, float gap);
// A device's icon as the module's widgets draw it: white, on a round disc
// of its category's colour (SmartHomeCategoryColor), grey while offline.
void PaintDeviceBadge(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& badge,
                      const std::shared_ptr<UltraCanvas::UltraCanvasImageElement>& icon, const DeviceView& view);

void Card(const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& c, float padding = 16.0f);
// A one-line label as tall as its text. `color` is one of the palette's
// functions, uncalled (Palette::Ink): the label keeps it, and its type
// size, through a change of look. `text` is what a person reads - Tr()'s.
std::shared_ptr<UltraCanvas::UltraCanvasLabel> Text(const std::string& id, const std::string& text, Type type,
                                                    Look color, bool bold = false);
// A label that wraps, as tall as its wrapped text.
std::shared_ptr<UltraCanvas::UltraCanvasLabel> Paragraph(const std::string& id, const std::string& text,
                                                         Type type, Look color);
// A section caption in small capitals: "CONTROLS".
std::shared_ptr<UltraCanvas::UltraCanvasLabel> Caption(const std::string& id, const std::string& text);

enum class ButtonKind { Primary, Secondary, Danger, Quiet };
// The kind's colours on a button, and again when the look changes.
void StyleButton(const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button, ButtonKind kind);
std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeButton(const std::string& id, const std::string& text,
                                                           ButtonKind kind, float height = 40);
// The window's switch colours on a switch, and again when the look changes.
void StyleSwitch(const std::shared_ptr<UltraCanvas::UltraCanvasSwitch>& s);
std::shared_ptr<UltraCanvas::UltraCanvasSwitch> MakeSwitch(const std::string& id, bool on);
std::shared_ptr<UltraCanvas::UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& text,
                                                             const std::string& placeholder);
// A list view in the window's ink and type sizes, a quiet header, hover rows.
void StyleTable(const std::shared_ptr<UltraCanvas::UltraCanvasListView>& list);
// A chart on a card: its ground, grid, axes, the texts on them and what it
// shows while empty (an icon from `emptyIcon` on a quiet disc), in the look
// in force and again when it changes. A template, so this header needs no
// chart header.
template <class Chart>
void ChartLook(const std::shared_ptr<Chart>& chart, const std::string& emptyIcon) {
    UltraCanvas::UltraCanvasThemeFollow::Style(chart, "look", [emptyIcon](Chart& c, const UltraCanvas::UltraCanvasTheme&) {
        c.SetBackgroundColor(Palette::Surface());
        c.SetPlotAreaColor(Palette::Surface());
        c.SetGridColor(Palette::ChartGrid());
        c.SetAxisColor(Pick({0, 0, 0}, &UltraCanvas::ThemeRoles::inkMuted));
        c.SetPlotBorderColor(Pick({180, 180, 180}, &UltraCanvas::ThemeRoles::lineStrong));
        c.SetValueLabelColor(Pick({0, 0, 0}, &UltraCanvas::ThemeRoles::ink));
        c.SetEmptyMessageColor(Palette::Muted());
        c.SetEmptyIcon(emptyIcon, kIdle.Fg(), kIdle.Soft());
    });
}

} // namespace SmartHomeCenter
