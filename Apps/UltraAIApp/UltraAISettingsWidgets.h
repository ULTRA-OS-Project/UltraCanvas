// Apps/UltraAIApp/UltraAISettingsWidgets.h
// The settings window's one type scale and its page skeleton - a bold title,
// a one-line caption, the controls, and the notes block at the foot of the
// page - with the control factories every page builds from. Lifted out of
// UltraAISettingsWindow.cpp so the Local models page (UltraAILocalModelsPage)
// and the window's own pages are built from the same parts.
//
// The colours are the theme's roles, read as functions when an element is
// built - the framework settings kit's (UltraCanvasSettingsPageKit.h) - and
// every element built here takes them again when the theme changes
// (SettingsPageKit::FollowKitLook), so the window is dark on a dark desktop
// and switches with Display > Theme while it is open. The type sizes and
// the page geometry stay UltraAI's own: the pages are laid out for them.
// Version: 0.2.1 - FrameWithRule
// Version: 0.2.0 - the colours are the theme's roles (TextColor() ...), not a
//                  light look's fixed colours; every element follows a theme change
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraAIApp {
namespace SettingsWidgets {

// ----- one type scale for the whole window (as UltraFiler's) -----
inline constexpr float kTitleFontSize = 15.0f;
inline constexpr float kTextFontSize  = 10.0f;
inline constexpr float kNoteFontSize  = 9.0f;
inline constexpr float kTreeFontSize  = 9.0f;

// ----- the theme's roles, as the framework's settings kit reads them -----
inline UltraCanvas::Color TextColor()        { return UltraCanvas::SettingsPageKit::TextColor(); }
inline UltraCanvas::Color NoteTextColor()    { return UltraCanvas::SettingsPageKit::NoteTextColor(); }
inline UltraCanvas::Color NoteBackground()   { return UltraCanvas::SettingsPageKit::NoteBackground(); }
inline UltraCanvas::Color NoteAccent()       { return UltraCanvas::SettingsPageKit::NoteAccent(); }
inline UltraCanvas::Color WindowBackground() { return UltraCanvas::SettingsPageKit::WindowBackground(); }
inline UltraCanvas::Color TreeBackground()   { return UltraCanvas::SettingsPageKit::TreeBackground(); }
inline UltraCanvas::Color PageBackground()   { return UltraCanvas::SettingsPageKit::PageBackground(); }
inline UltraCanvas::Color Rule()             { return UltraCanvas::SettingsPageKit::Rule(); }
// "Runs here" green and "cloud" amber (the Default providers page): chosen
// for the light look, turned over for a dark one.
inline UltraCanvas::Color LocalColor() {
    return UltraCanvas::UltraCanvasTheme::Current().ForThisLook(UltraCanvas::Color(30, 120, 60, 255));
}
inline UltraCanvas::Color CloudColor() {
    return UltraCanvas::UltraCanvasTheme::Current().ForThisLook(UltraCanvas::Color(170, 90, 20, 255));
}

// Page geometry: the window is 720 wide, the tree takes 180, so a page
// has 540; with its padding that leaves ~500 for content. Texts are
// wrapped at fixed widths because content measuring needs a render
// context, which the window does not have while it is first laid out.
inline constexpr int kPagePadding  = 20;
inline constexpr int kTextWidth    = 480;
inline constexpr int kNoteWidth    = 470;
inline constexpr int kControlHeight = 22;


// ===== TEXT =====

// A colour that is one of the roles above (TextColor(), NoteTextColor())
// follows the theme as that role; any other colour stays as given.
std::shared_ptr<UltraCanvas::UltraCanvasLabel> MakeLabel(
    const std::string& id, const std::string& text,
    float fontSize = kTextFontSize, const UltraCanvas::Color& color = TextColor());

// Wrapped text at a fixed width (content measuring needs a render context,
// which the window does not have while it is first laid out).
std::shared_ptr<UltraCanvas::UltraCanvasLabel> MakeText(
    const std::string& id, const std::string& text, int width = kTextWidth,
    float fontSize = kTextFontSize, const UltraCanvas::Color& color = TextColor());

// ===== PAGE SKELETON =====

struct PageParts {
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> page;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> body;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> notes;
};

PageParts MakePage(const std::string& id, const std::string& title,
                   const std::string& caption);
void AddNote(PageParts& parts, const std::string& id, const std::string& text);

// ===== CONTROLS =====

std::shared_ptr<UltraCanvas::UltraCanvasButton> MakeButton(
    const std::string& id, const std::string& label, int width,
    std::function<void()> onClick);

std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> MakeCheckbox(
    const std::string& id, const std::string& text, int width, bool checked,
    std::function<void(bool)> onChange);

// A checkbox built elsewhere (a grid of them) in the window's text size and
// ink, following the theme as the ones above.
void StyleCheckbox(const std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>& box);

// A one-pixel frame in the theme's line colour around a box - a text area
// among plain labels (the chat and translation dialogs' transcript, input
// and result) - taken again when the theme changes. A fixed grey frame
// glares on the dark look.
void FrameWithRule(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& element);

// A "label above input" field group; the input is handed back through `out`.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeField(
    const std::string& id, const std::string& label, const std::string& placeholder,
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& out);

} // namespace SettingsWidgets
} // namespace UltraAIApp
