// Apps/ChatCube/ui/ChatCubeTheme.cpp
// See ChatCubeTheme.h.
// Version: 0.2.6 - MenuIconPath, IconKeepsColour
// Version: 0.2.5 - PaintNetworkMark
// Version: 0.2.4 - PaintMuted: the mark of a muted conversation
// Version: 0.2.3 - PaintNote
// Version: 0.2.2 - readTicks
// Version: 0.2.1 - PaintPauseMark
// Version: 0.2.0 - L(), OnLook, RestyleForLook, SetInk: the look follows a change of the theme;
//                  SetLookChoice / DarkLook: the theme provider decides light or dark at every change
// Version: 0.1.4 - InkOn: initials that read on every avatar colour; the light avatars deeper (4.5:1 under white)
// Version: 0.1.3 - PaintPin: the mark of a conversation pinned to the top
// Version: 0.1.2 - PaintTicks: the ticks as strokes, for the fonts that have no check mark
// Version: 0.1.1 - an avatar from the person's picture; a picture in a rounded box; a play mark
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#include "ChatCubeTheme.h"

#include "UltraCanvasUtils.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

const Color kGreen(34, 139, 70, 255);           // the ChatCube green
const Color kGreenDeep(27, 116, 58, 255);
const Color kGreenOnDark(76, 187, 110, 255);
const Color kGreenOnDarkHover(96, 205, 128, 255);
const Color kWhite(255, 255, 255, 255);

// The avatar palette: eight hues that read on white and on the dark panel.
// The light ones deep enough for white initials (4.5:1) and for a sender's
// name on a white bubble; the dark ones light, under the dark ink (InkOn).
const std::array<Color, 8> kAvatarsLight = {
    Color(196, 79, 73, 255),  Color(172, 98, 33, 255),   Color(139, 113, 14, 255),  Color(43, 132, 79, 255),
    Color(33, 127, 144, 255), Color(61, 113, 211, 255),  Color(132, 94, 210, 255),  Color(186, 76, 139, 255)};
const std::array<Color, 8> kAvatarsDark = {
    Color(236, 112, 104, 255), Color(236, 148, 70, 255), Color(214, 180, 48, 255), Color(76, 184, 118, 255),
    Color(66, 176, 196, 255),  Color(96, 146, 236, 255), Color(156, 122, 228, 255), Color(220, 108, 172, 255)};

Color Mix(const Color& a, const Color& b, float t) {
    auto lerp = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(x + (y - x) * t); };
    return Color(lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), 255);
}

} // namespace

UltraCanvasTheme ThemeFor(bool dark) {
    UltraCanvasTheme t = dark ? UltraCanvasTheme::Dark() : UltraCanvasTheme::Light();
    t.name = dark ? "ChatCube dark" : "ChatCube light";
    ThemeRoles& r = t.roles;
    if (dark) {
        r.ground = Color(24, 26, 31, 255);
        r.panel = Color(32, 35, 42, 255);
        r.well = Color(40, 44, 52, 255);
        r.raised = Color(38, 42, 50, 255);
        r.hover = Color(48, 53, 63, 255);
        r.pressed = Color(58, 64, 76, 255);
        r.line = Color(52, 57, 68, 255);
        r.lineStrong = Color(80, 86, 100, 255);
        r.ink = Color(232, 234, 238, 255);
        r.inkMuted = Color(160, 166, 178, 255);
        r.inkFaint = Color(110, 116, 128, 255);
        r.accent = kGreenOnDark;
        r.accentHover = kGreenOnDarkHover;
        r.accentSoft = Color(34, 64, 44, 255);
        r.onAccent = Color(12, 28, 18, 255);
        r.focus = kGreenOnDark;
        r.danger = Color(240, 96, 96, 255);
        t.SetRole("chatcube.sidebar", Color(28, 31, 37, 255));
        t.SetRole("chatcube.bubble-own", Color(38, 84, 52, 255));
        t.SetRole("chatcube.bubble-own-ink", Color(222, 245, 228, 255));
        t.SetRole("chatcube.bubble-other", Color(44, 48, 58, 255));
        t.SetRole("chatcube.bubble-other-line", Color(56, 61, 72, 255));
        t.SetRole("chatcube.call-bar", Color(30, 52, 38, 255));
        for (size_t i = 0; i < kAvatarsDark.size(); ++i) t.SetRole("chatcube.avatar." + std::to_string(i), kAvatarsDark[i]);
        // The framework's profile picture reads these (Edit profile's own picture).
        for (size_t i = 0; i < kAvatarsDark.size(); ++i) t.SetRole("avatar." + std::to_string(i), kAvatarsDark[i]);
    } else {
        r.ground = Color(246, 247, 249, 255);
        r.panel = kWhite;
        r.well = Color(241, 243, 246, 255);
        r.raised = kWhite;
        r.hover = Color(236, 238, 242, 255);
        r.pressed = Color(226, 229, 235, 255);
        r.line = Color(226, 229, 235, 255);
        r.lineStrong = Color(200, 204, 212, 255);
        r.ink = Color(28, 30, 36, 255);
        r.inkMuted = Color(104, 110, 122, 255);
        r.inkFaint = Color(150, 156, 166, 255);
        r.accent = kGreen;
        r.accentHover = kGreenDeep;
        r.accentSoft = Color(226, 243, 231, 255);
        r.onAccent = kWhite;
        r.focus = kGreen;
        r.danger = Color(206, 56, 56, 255);
        t.SetRole("chatcube.sidebar", Color(238, 241, 245, 255));
        t.SetRole("chatcube.bubble-own", Color(214, 240, 221, 255));
        t.SetRole("chatcube.bubble-own-ink", Color(22, 54, 32, 255));
        t.SetRole("chatcube.bubble-other", kWhite);
        t.SetRole("chatcube.bubble-other-line", Color(226, 229, 235, 255));
        t.SetRole("chatcube.call-bar", Color(228, 243, 232, 255));
        for (size_t i = 0; i < kAvatarsLight.size(); ++i) t.SetRole("chatcube.avatar." + std::to_string(i), kAvatarsLight[i]);
        for (size_t i = 0; i < kAvatarsLight.size(); ++i) t.SetRole("avatar." + std::to_string(i), kAvatarsLight[i]);
    }
    t.SetRole("chatcube.presence-online", Color(52, 199, 89, 255));
    t.SetRole("chatcube.presence-away", Color(255, 184, 0, 255));
    t.SetRole("chatcube.presence-busy", Color(229, 57, 53, 255));
    t.SetRole("chatcube.presence-offline", dark ? Color(96, 102, 114, 255) : Color(176, 182, 192, 255));
    return t;
}

namespace {

struct LookChoice {
    std::string look = "system";
    bool forceDark = false;
};

LookChoice& Choice() {
    static LookChoice choice;
    return choice;
}

} // namespace

bool SetLookChoice(const std::string& look) {
    LookChoice& c = Choice();
    if (c.look == look) return false;
    c.look = look;
    return true;
}

void ForceDarkLook() {
    Choice().forceDark = true;
}

bool DarkLook(bool hostDark) {
    const LookChoice& c = Choice();
    return c.forceDark || c.look == "dark" || (c.look != "light" && hostDark);
}

Look LookOf(const UltraCanvasTheme& theme) {
    const ThemeRoles& r = theme.roles;
    Look l;
    l.ground = r.ground;
    l.panel = r.panel;
    l.well = r.well;
    l.hover = r.hover;
    l.pressed = r.pressed;
    l.line = r.line;
    l.lineStrong = r.lineStrong;
    l.ink = r.ink;
    l.inkMuted = r.inkMuted;
    l.inkFaint = r.inkFaint;
    l.accent = r.accent;
    l.accentHover = r.accentHover;
    l.accentSoft = r.accentSoft;
    l.onAccent = r.onAccent;
    l.danger = r.danger;
    l.sidebar = theme.Role("chatcube.sidebar", Mix(r.ground, r.panel, 0.5f));
    l.bubbleOwn = theme.Role("chatcube.bubble-own", r.accentSoft);
    l.bubbleOwnInk = theme.Role("chatcube.bubble-own-ink", r.ink);
    l.bubbleOther = theme.Role("chatcube.bubble-other", r.panel);
    l.bubbleOtherLine = theme.Role("chatcube.bubble-other-line", r.line);
    l.presenceOnline = theme.Role("chatcube.presence-online", Color(52, 199, 89, 255));
    l.presenceAway = theme.Role("chatcube.presence-away", Color(255, 184, 0, 255));
    l.presenceBusy = theme.Role("chatcube.presence-busy", r.danger);
    l.presenceOffline = theme.Role("chatcube.presence-offline", r.inkFaint);
    l.callBar = theme.Role("chatcube.call-bar", r.accentSoft);
    // Read stands out from sent and delivered (grey) on the green bubble.
    l.readTicks = theme.Role("chatcube.read-ticks", theme.dark ? Color(100, 181, 246, 255) : Color(21, 101, 192, 255));
    const std::array<Color, 8>& fallback = theme.dark ? kAvatarsDark : kAvatarsLight;
    for (size_t i = 0; i < l.avatars.size(); ++i)
        l.avatars[i] = theme.Role("chatcube.avatar." + std::to_string(i), fallback[i]);
    return l;
}

Look CurrentLook() {
    return LookOf(UltraCanvasTheme::Current());
}

// The colours of the theme in force, read again by RestyleForLook.
namespace {

Look& StoredLook() {
    static Look look = CurrentLook();
    return look;
}

struct Restyler {
    std::weak_ptr<void> owner;
    std::function<void()> apply;
};

std::vector<Restyler>& Restylers() {
    static std::vector<Restyler> restylers;
    return restylers;
}

// The role each label's text is in (SetInk, MakeLabel), by the label.
struct InkRole {
    std::weak_ptr<void> owner;
    LookRole role;
};

std::unordered_map<const void*, InkRole>& InkRoles() {
    static std::unordered_map<const void*, InkRole> roles;
    return roles;
}

void TrackInk(const std::shared_ptr<UltraCanvasLabel>& label, LookRole role) {
    auto& roles = InkRoles();
    auto found = roles.find(label.get());
    if (found != roles.end() && !found->second.owner.expired()) {
        found->second.role = role;
        return;
    }
    roles[label.get()] = InkRole{label, role};
    UltraCanvasLabel* raw = label.get();
    AddLookRestyler(label, [raw]() {
        auto at = InkRoles().find(raw);
        if (at != InkRoles().end()) raw->SetTextColor(L().*(at->second.role));
    });
}

} // namespace

const Look& L() {
    return StoredLook();
}

void AddLookRestyler(std::weak_ptr<void> owner, std::function<void()> apply) {
    Restylers().push_back(Restyler{std::move(owner), std::move(apply)});
}

void RestyleForLook() {
    StoredLook() = CurrentLook();
    // The elements gone since the last change leave the lists; one that a
    // restyler builds now is added at the end and kept for the next.
    auto& roles = InkRoles();
    for (auto it = roles.begin(); it != roles.end();) {
        if (it->second.owner.expired()) it = roles.erase(it);
        else ++it;
    }
    auto& list = Restylers();
    list.erase(std::remove_if(list.begin(), list.end(), [](const Restyler& r) { return r.owner.expired(); }),
               list.end());
    const size_t count = list.size();
    for (size_t i = 0; i < count; ++i) {
        if (list[i].owner.expired()) continue;
        std::function<void()> apply = list[i].apply;    // a restyler may add to the list
        apply();
    }
}

void SetInk(const std::shared_ptr<UltraCanvasLabel>& label, LookRole role) {
    if (!label) return;
    // Styled here, not by the theme: a label that followed it would take
    // the theme's body size on the next change.
    label->SetFollowTheme(false);
    label->SetTextColor(L().*role);
    TrackInk(label, role);
}

std::string IconPath(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/chatcube/" + name + ".svg");
}

std::string MenuIconPath(const std::string& name) {
    return IconPath("menu/" + name);
}

bool IconKeepsColour(const std::string& path) {
    static const std::string danger = NormalizePath(GetResourcesDir() + "media/icons/chatcube/menu/danger/");
    return path.compare(0, danger.size(), danger) == 0;
}

std::string Initials(const std::string& title) {
    std::string out;
    int words = 0;
    size_t i = 0;
    while (i < title.size() && words < 2) {
        while (i < title.size() && (title[i] == ' ' || title[i] == '\t')) ++i;
        if (i >= title.size()) break;
        // Punctuation a name may start with ("#team", "@bob", "+44") is not a letter.
        if (title[i] == '#' || title[i] == '@' || title[i] == '+') { ++i; continue; }
        // One UTF-8 code point: the lead byte says how many follow.
        const unsigned char lead = static_cast<unsigned char>(title[i]);
        size_t n = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        if (i + n > title.size()) n = title.size() - i;
        std::string cp = title.substr(i, n);
        if (n == 1) cp[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(cp[0])));
        out += cp;
        ++words;
        while (i < title.size() && title[i] != ' ' && title[i] != '\t') ++i;
    }
    return out;
}

Color InkOn(const Color& fill) {
    static const Color kDarkInk(20, 22, 26, 255);
    return UltraCanvasTheme::Contrast(kDarkInk, fill) > UltraCanvasTheme::Contrast(kWhite, fill) ? kDarkInk : kWhite;
}

Color AvatarColor(const std::string& key, const Look& look) {
    uint32_t h = 2166136261u;
    for (unsigned char c : key) h = (h ^ c) * 16777619u;
    return look.avatars[h % look.avatars.size()];
}

void PaintAvatar(IRenderContext* ctx, const Point2Dd& centre, double radius, const std::string& title,
                 const std::string& key, bool isGroup, const Look& look) {
    if (!ctx) return;
    const Color fill = isGroup ? look.well : AvatarColor(key.empty() ? title : key, look);
    ctx->DrawFilledCircle(centre, static_cast<float>(radius), fill, isGroup ? look.lineStrong : Colors::Transparent,
                          isGroup ? 1.0f : 0.0f);
    const std::string text = isGroup ? "#" : Initials(title);
    ctx->SetFontSize(static_cast<float>(radius * (text.size() > 2 ? 0.72 : 0.82)));
    ctx->SetFontWeight(FontWeight::Bold);
    ctx->SetTextWrap(TextWrap::WrapNone);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
    ctx->SetTextPaint(isGroup ? look.inkMuted : InkOn(fill));
    ctx->DrawTextInRect(text, Rect2Dd(centre.x - radius, centre.y - radius, 2 * radius, 2 * radius));
}

void PaintAvatar(IRenderContext* ctx, const Point2Dd& centre, double radius, const std::string& title,
                 const std::string& key, bool isGroup, const std::string& avatarPath, const Look& look) {
    if (!ctx) return;
    const Rect2Dd box(centre.x - radius, centre.y - radius, 2 * radius, 2 * radius);
    if (!avatarPath.empty() && PaintPicture(ctx, avatarPath, box, radius)) return;
    PaintAvatar(ctx, centre, radius, title, key, isGroup, look);
}

bool PaintPicture(IRenderContext* ctx, const std::string& path, const Rect2Dd& rect, double radius) {
    if (!ctx || path.empty() || rect.width <= 0 || rect.height <= 0) return false;
    // From the process-wide cache: the same file every frame costs one lookup.
    UCImagePtr image = UCImage::Get(path);
    if (!image || !image->IsValid()) return false;
    ctx->PushState();
    ctx->ClipRoundedRectangle(rect, radius, radius, radius, radius);
    ctx->DrawImage(*image, rect, ImageFitMode::Cover);
    ctx->PopState();
    return true;
}

void PaintPlayMark(IRenderContext* ctx, const Point2Dd& centre, double radius) {
    if (!ctx) return;
    ctx->DrawFilledCircle(centre, static_cast<float>(radius), Color(0, 0, 0, 150), Color(255, 255, 255, 210), 1.5f);
    // The triangle, a little right of centre so it looks centred.
    const double r = radius * 0.5;
    ctx->PushState();
    ctx->ClearPath();
    ctx->MoveTo(centre.x - r * 0.75, centre.y - r);
    ctx->LineTo(centre.x + r * 0.95, centre.y);
    ctx->LineTo(centre.x - r * 0.75, centre.y + r);
    ctx->ClosePath();
    ctx->SetFillPaint(kWhite);
    ctx->FillPathPreserve();
    ctx->ClearPath();
    ctx->PopState();
}

void PaintNote(IRenderContext* ctx, const Rect2Dd& area, const Color& color) {
    if (!ctx || area.width <= 0 || area.height <= 0) return;
    // An eighth note: the head low left, the stem up its right side, the
    // flag down from the top.
    const double headR = std::min(area.width, area.height) * 0.24;
    const Point2Dd head(area.x + headR + 1.0, area.y + area.height - headR - 1.0);
    ctx->DrawFilledCircle(head, static_cast<float>(headR), color, color, 0.0f);
    const double stemX = head.x + headR * 0.85;
    ctx->PushState();
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(std::max(1.4, area.width * 0.12));
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(stemX, head.y);
    ctx->LineTo(stemX, area.y + 1.0);
    ctx->LineTo(area.x + area.width - 1.0, area.y + area.height * 0.35);
    ctx->StrokePathPreserve();
    ctx->ClearPath();
    ctx->PopState();
}

void PaintPauseMark(IRenderContext* ctx, const Point2Dd& centre, double radius) {
    if (!ctx) return;
    ctx->DrawFilledCircle(centre, static_cast<float>(radius), Color(0, 0, 0, 150), Color(255, 255, 255, 210), 1.5f);
    const double h = radius * 0.9;
    const double w = radius * 0.26;
    const double gap = radius * 0.18;
    ctx->DrawFilledRectangle(Rect2Dd(centre.x - gap - w, centre.y - h / 2.0, w, h), kWhite, 0.0f, Colors::Transparent, 1.0f);
    ctx->DrawFilledRectangle(Rect2Dd(centre.x + gap, centre.y - h / 2.0, w, h), kWhite, 0.0f, Colors::Transparent, 1.0f);
}

int TicksWidth(int count, double height) {
    if (count <= 0) return 0;
    // A tick is about as wide as it is tall; the second one overlaps the
    // first by half, as the messengers draw them.
    const int tick = static_cast<int>(std::lround(height * 0.9));
    return tick + (count > 1 ? tick / 2 : 0);
}

void PaintTicks(IRenderContext* ctx, const Rect2Dd& area, int count, const Color& color) {
    if (!ctx || count <= 0 || area.height <= 0) return;
    const double h = area.height * 0.62;                // the mark's height
    const double w = h * 1.3;                            // and width
    const double top = area.y + (area.height - h) / 2.0;
    const int width = TicksWidth(count, area.height);
    double x = area.x + area.width - width;
    ctx->PushState();
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(std::max(1.2, area.height * 0.11));
    ctx->SetLineCap(LineCap::Round);
    ctx->SetLineJoin(LineJoin::Round);
    for (int i = 0; i < count; ++i) {
        // Short stroke down to the foot, long stroke up to the top right.
        ctx->ClearPath();
        ctx->MoveTo(x, top + h * 0.55);
        ctx->LineTo(x + w * 0.36, top + h);
        ctx->LineTo(x + w, top);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
        x += std::lround(area.height * 0.9) / 2.0;
    }
    ctx->PopState();
}

void PaintPin(IRenderContext* ctx, const Rect2Dd& area, const Color& color) {
    if (!ctx || area.width <= 0 || area.height <= 0) return;
    // The 24-unit drawing of the pin icon, scaled into the area.
    const double side = std::min(area.width, area.height);
    const double k = side / 24.0;
    const double ox = area.x + (area.width - side) / 2.0;
    const double oy = area.y + (area.height - side) / 2.0;
    auto at = [&](double x, double y) { return Point2Dd(ox + x * k, oy + y * k); };
    ctx->PushState();
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(std::max(1.2, 2.0 * k));
    ctx->SetLineCap(LineCap::Round);
    ctx->SetLineJoin(LineJoin::Round);
    const std::vector<std::vector<Point2Dd>> strokes = {
        {at(9, 2), at(15, 2)},
        {at(10, 2), at(10, 8), at(6, 12), at(6, 14), at(18, 14), at(18, 12), at(14, 8), at(14, 2)},
        {at(12, 14), at(12, 22)},
    };
    for (const auto& stroke : strokes) {
        ctx->ClearPath();
        ctx->MoveTo(stroke.front().x, stroke.front().y);
        for (size_t i = 1; i < stroke.size(); ++i) ctx->LineTo(stroke[i].x, stroke[i].y);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
    }
    ctx->PopState();
}

void PaintMuted(IRenderContext* ctx, const Rect2Dd& area, const Color& color) {
    if (!ctx || area.width <= 0 || area.height <= 0) return;
    // A bell crossed out, in 24 units scaled into the area.
    const double side = std::min(area.width, area.height);
    const double k = side / 24.0;
    const double ox = area.x + (area.width - side) / 2.0;
    const double oy = area.y + (area.height - side) / 2.0;
    auto at = [&](double x, double y) { return Point2Dd(ox + x * k, oy + y * k); };
    ctx->PushState();
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(std::max(1.2, 2.0 * k));
    ctx->SetLineCap(LineCap::Round);
    ctx->SetLineJoin(LineJoin::Round);
    const std::vector<std::vector<Point2Dd>> strokes = {
        {at(4, 17), at(20, 17), at(18, 15), at(18, 10), at(17, 6.5), at(14.5, 4), at(12, 3.5), at(9.5, 4),
         at(7, 6.5), at(6, 10), at(6, 15), at(4, 17)},
        {at(10, 20.5), at(14, 20.5)},
        {at(3, 3), at(21, 21)},
    };
    for (const auto& stroke : strokes) {
        ctx->ClearPath();
        ctx->MoveTo(stroke.front().x, stroke.front().y);
        for (size_t i = 1; i < stroke.size(); ++i) ctx->LineTo(stroke[i].x, stroke[i].y);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
    }
    ctx->PopState();
}

void PaintPresence(IRenderContext* ctx, const Point2Dd& avatarCentre, double avatarRadius, const Color& presence,
                   const Color& ring) {
    if (!ctx) return;
    const double r = std::max(3.5, avatarRadius * 0.26);
    const Point2Dd at(avatarCentre.x + avatarRadius * 0.68, avatarCentre.y + avatarRadius * 0.68);
    ctx->DrawFilledCircle(at, static_cast<float>(r + 2.0), ring);
    ctx->DrawFilledCircle(at, static_cast<float>(r), presence);
}

void PaintNetworkMark(IRenderContext* ctx, const Point2Dd& avatarCentre, double avatarRadius, const std::string& icon,
                      bool mask, const Look& look, const Color& ring) {
    if (!ctx || icon.empty()) return;
    const double r = std::max(7.5, avatarRadius * 0.47);
    const Point2Dd at(avatarCentre.x - avatarRadius * 0.66, avatarCentre.y + avatarRadius * 0.66);
    ctx->DrawFilledCircle(at, static_cast<float>(r + 1.5), ring);
    ctx->DrawFilledCircle(at, static_cast<float>(r), look.panel, look.line, 1.0f);
    // An outline icon a little inside the disc; a logo nearly filling it.
    const double side = mask ? r * 1.35 : r * 1.85;
    const Rect2Dd box(at.x - side / 2.0, at.y - side / 2.0, side, side);
    if (mask) ctx->DrawMask(look.ink, icon, box, ImageFitMode::Contain);
    else ctx->DrawImage(icon, box, ImageFitMode::Contain);
}

void FollowTheme(const std::shared_ptr<UltraCanvasLabel>& label, LabelVariant variant) {
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
}

void FollowTheme(const std::shared_ptr<UltraCanvasButton>& button, ButtonVariant variant) {
    button->SetThemeVariant(variant);
    button->SetFollowTheme(true);
}

} // namespace ChatCube
