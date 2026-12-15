// include/UltraCanvasAppLookChoice.h
// The choice every UltraCanvas application offers for its own look - the
// theme of this one application, whatever the desktop says:
//
//   Theme   [ System v ]        System | Light | Dark
//
// System follows the desktop (and Appearance.conf over it), Light and Dark
// hold for this application alone. The setting itself is the application's:
// UltraCanvasApplication::GetAppLook / SetAppLook, kept in
// Appearance.<App>.conf (UltraCanvasAppearanceSettings.h) and applied over
// the host, so the theme policy and every element that follows the theme
// take it without the application doing anything else. What is here is the
// control for it, in the forms a settings screen comes in:
//
//   CreateAppLookDropdown    a dropdown, for a form row beside a "Theme" label
//   CreateAppLookSegments    a segmented control, for a toolbar or a wide row
//   AppLookMenuItem          a "Theme" submenu of three radio items, for a menu
//   MakeAppLookPage          a page for a SettingsPageKit settings window
//   MakeAppLookRow           "Theme  [dropdown]" on one line, in the kit's look
//   ShowAppLookDialog        a small dialog, for an application with no
//                            settings screen of its own
//
// Each shows the look in force, applies a choice at once (SetAppLook: every
// window re-styles, the next start begins with it) and follows a change made
// elsewhere - another of these controls, a second instance of the
// application - so two of them never disagree. An application whose look is
// a setting of its own (UltraFiler's display mode, UltraOffice's theme) or
// that is fixed at ThemePolicy::Light or Dark does not use them.
//
// doc-check: UltraCanvas::UltraCanvasWindowBase* window; std::shared_ptr<UltraCanvas::UltraCanvasContainer> row; std::vector<UltraCanvas::MenuItemData> viewItems;
// doc-check: example
//   row->AddChild(UltraCanvas::CreateAppLookDropdown("my-theme"));            // System | Light | Dark, applied at once
//   viewItems.push_back(UltraCanvas::AppLookMenuItem());                      // View > Theme > System / Light / Dark
//   UltraCanvas::ShowAppLookDialog(window);                                   // the dialog, over the window
//   const std::string look = UltraCanvas::UltraCanvasApplication::GetInstance()->GetAppLook();   // "system", "light" or "dark"
//
// Version: 1.0.0
// Last Modified: 2026-12-11
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasMenu.h"   // MenuItemData

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasWindowBase;
    class UltraCanvasContainer;
    class UltraCanvasDropdown;
    class UltraCanvasSegmentedControl;

    // The three looks in the order every control shows them: "system",
    // "light", "dark" - the words GetAppLook answers and SetAppLook takes.
    const std::vector<std::string>& AppLookNames();
    // What a person reads for one of them, translated: "System", "Light",
    // "Dark". Any other word reads as "System".
    std::string AppLookLabel(const std::string& look);
    // The caption that goes beside the control, translated: "Theme".
    std::string AppLookCaption();
    // The line above the choices on a page of its own ("The colours of this
    // application:") and the note below them, which says what System means -
    // for an application that lays the page out in its own look.
    std::string AppLookIntro();
    std::string AppLookNote();

    // The application's look now ("system" before Initialize, or without an
    // application), and a choice made: SetAppLook, with a failure to write
    // the file said in an error dialog over `parent` (the choice still holds
    // for the run). For an application's own control - a radio group of its
    // own design - that wants the same behaviour as the ones below.
    std::string CurrentAppLook();
    void ChooseAppLook(const std::string& look, UltraCanvasWindowBase* parent = nullptr);

    // A dropdown of the three looks with the one in force selected. A
    // selection applies at once.
    std::shared_ptr<UltraCanvasDropdown> CreateAppLookDropdown(const std::string& identifier,
                                                               float width = 160, float height = 28);
    // The same choice as a segmented control: System | Light | Dark.
    std::shared_ptr<UltraCanvasSegmentedControl> CreateAppLookSegments(const std::string& identifier,
                                                                       float width = 270, float height = 28);

    // The three looks as radio items (one group) with the one in force
    // checked, and the "Theme" submenu holding them - read when the menu
    // opens, so it always shows the look in force.
    std::vector<MenuItemData> AppLookMenuItems();
    MenuItemData AppLookMenuItem();

    // "Theme  [dropdown]" on one line in the SettingsPageKit look, for a
    // page that has other controls; `id` prefixes the elements' identifiers.
    std::shared_ptr<UltraCanvasContainer> MakeAppLookRow(const std::string& id);
    // A whole page for an application's settings window, in the
    // SettingsPageKit look: the title "Theme", the three looks as radio
    // choices and a note on what System means.
    std::shared_ptr<UltraCanvasContainer> MakeAppLookPage(const std::string& id);

    // The choice as a dialog over `parent`: the three looks as radio
    // choices, applied as they are chosen, and Close.
    void ShowAppLookDialog(UltraCanvasWindowBase* parent = nullptr);

} // namespace UltraCanvas
