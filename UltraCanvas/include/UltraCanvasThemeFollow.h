// include/UltraCanvasThemeFollow.h
// Colours an application sets by hand that follow the look all the same.
//
// An element that follows the theme (UltraCanvasUIElement::SetFollowTheme)
// takes its own style from it. What it does not take is what an application
// put on it from its design: the fill of a card, the border of a surface, a
// caption in the danger colour, a button style of the application's own.
// Set once from the theme in force, such a colour stays as it was when the
// look changes - a white card on a dark window.
//
// UltraCanvasThemeFollow keeps the function that set it and calls it again:
//
//   UltraCanvasThemeFollow::Fill(card, &ThemeRoles::panel);
//   UltraCanvasThemeFollow::Frame(card, 1.0f, &ThemeRoles::line, ThemeRadius::Surface);
//   UltraCanvasThemeFollow::Ink(caption, &ThemeRoles::inkMuted);
//   UltraCanvasThemeFollow::Fill(stripe, Palette::RowStripe);        // Color RowStripe(), the application's
//   UltraCanvasThemeFollow::Style(chart, "bars", [](auto& c, const UltraCanvasTheme& t) {
//       c.SetBarColor(t.roles.accent);
//   });
//
// The function runs at once, with the theme in force, and again after every
// UltraCanvasTheme::SetCurrent - after the application's own walk of its
// windows, so a colour set here stands over the element's themed style. An
// element holds one function per slot ("fill", "ink", "frame", a name of the
// caller's): a later one for the same slot replaces the earlier (a row
// selected, then not). Functions run in the order they were last set. An
// entry holds its element weakly and ends with it; nothing has to be
// removed.
//
// doc-check: std::shared_ptr<UltraCanvas::UltraCanvasContainer> card; std::shared_ptr<UltraCanvas::UltraCanvasLabel> caption;
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasTheme.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

class UltraCanvasThemeFollow {
public:
    // One of the theme's shared roles, named and not read: &ThemeRoles::panel.
    using Role = Color ThemeRoles::*;
    // A colour an application derives from the theme: a function that reads
    // UltraCanvasTheme::Current() and returns it.
    using Tone = Color (*)();

    // `apply(element, theme)` now, and again whenever the theme changes, for
    // as long as the element lives. `slot` names what it sets; the same slot
    // on the same element replaces the function kept before.
    template <typename E, typename F>
    static void Style(const std::shared_ptr<E>& element, const std::string& slot, F apply) {
        if (!element) return;
        apply(*element, UltraCanvasTheme::Current());
        std::weak_ptr<E> weak = element;
        Keep(element.get(), std::shared_ptr<const void>(element), slot,
             [weak, apply]() mutable {
                 if (auto e = weak.lock()) apply(*e, UltraCanvasTheme::Current());
             });
    }

    // The common three: a background, a text colour, a border.
    template <typename E>
    static void Fill(const std::shared_ptr<E>& element, Role role) {
        Style(element, "fill", [role](E& e, const UltraCanvasTheme& t) { e.SetBackgroundColor(t.roles.*role); });
    }
    template <typename E>
    static void Ink(const std::shared_ptr<E>& element, Role role) {
        Style(element, "ink", [role](E& e, const UltraCanvasTheme& t) { e.SetTextColor(t.roles.*role); });
    }
    template <typename E>
    static void Frame(const std::shared_ptr<E>& element, float width, Role role, float radius = 0.0f) {
        Style(element, "frame", [width, role, radius](E& e, const UltraCanvasTheme& t) {
            e.SetBorders(width, t.roles.*role, radius);
        });
    }

    // The same three for a colour of the application's own: a function that
    // reads the theme in force when it is called, handed over uncalled
    // (Fill(card, Palette::CardSoft), not Palette::CardSoft()).
    template <typename E>
    static void Fill(const std::shared_ptr<E>& element, Tone tone) {
        if (!tone) return;
        Style(element, "fill", [tone](E& e, const UltraCanvasTheme&) { e.SetBackgroundColor(tone()); });
    }
    template <typename E>
    static void Ink(const std::shared_ptr<E>& element, Tone tone) {
        if (!tone) return;
        Style(element, "ink", [tone](E& e, const UltraCanvasTheme&) { e.SetTextColor(tone()); });
    }
    template <typename E>
    static void Frame(const std::shared_ptr<E>& element, float width, Tone tone, float radius = 0.0f) {
        if (!tone) return;
        Style(element, "frame", [width, tone, radius](E& e, const UltraCanvasTheme&) {
            e.SetBorders(width, tone(), radius);
        });
    }

    // Stop following one slot of an element (its colour stays as it is).
    static void Forget(const void* element, const std::string& slot);

    // Every kept function again, in the order last set. The theme's change
    // handler calls it; an application calls it only after changing something
    // the functions read that is not the theme.
    static void Reapply();

    // The entries whose element still lives.
    static std::size_t Count();

private:
    static void Keep(const void* element, std::weak_ptr<const void> owner, const std::string& slot,
                     std::function<void()> apply);
};

} // namespace UltraCanvas
