// Apps/UltraMail/ui/UltraMailStartPage.cpp
// Version: 0.6.1 - the corners are the theme's
// Version: 0.6.0 - the colours follow a change of the look
// Version: 0.5.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.4.0 - the Settings gear in the top-right corner
// Version: 0.3.0 - themed title colour and primary button
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailStartPage.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraMailTheme.h"
#include "UltraMailSettingsDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraMail {

namespace {
constexpr float kLogoSize     = 96.0f;
constexpr float kTitleSize    = 22.0f;   // font size of the app title
constexpr float kGap          = 16.0f;   // vertical gap between logo, title, button
constexpr float kButtonWidth  = 200.0f;
constexpr float kButtonHeight = 34.0f;
constexpr float kButtonFont   = 11.0f;
constexpr int   kButtonIcon   = 16;
constexpr float kButtonRadius = UltraCanvas::ThemeRadius::Control;
constexpr float kCornerInset  = 10.0f;   // the gear's distance from the top-right corner
} // namespace

std::shared_ptr<UltraCanvasContainer> StartPage::Build() {
    // A flex column that centres its three children both ways. The page itself
    // is sized to the window by Resize(), so the centring follows the window.
    page_ = CreateContainer("startPage", 0, 0, 0, 0);
    page_->layout.SetFlexColumn()
                 .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Center)
                 .SetFlexGap(kGap);

    // Logo — the app icon itself (media/appicon/UltraMail.png), the same file
    // main.cpp gives the window and the desktop entry names, so the start page
    // shows what the taskbar and the filer show.
    auto logo = CreateImageElement("startLogo", kLogoSize, kLogoSize);
    logo->LoadFromFile(NormalizePath(GetResourcesDir() + "media/appicon/UltraMail.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    page_->AddChild(logo);

    // App title (fit-content, so the column centres it on its real width).
    auto title = CreateLabel("startTitle", "UltraMail");
    title->SetFontSize(kTitleSize);
    title->SetFontWeight(FontWeight::Bold);
    Theme::SetInk(title, Theme::TextPrimary);
    title->SetAlignment(TextAlignment::Center);
    page_->AddChild(title);

    // The single call to action: a primary button with an envelope icon.
    auto add = CreateButton("startAddAccount", 0, 0, kButtonWidth, kButtonHeight,
                            Tr("Add email account"));
    Theme::FitToLabel(add, kButtonWidth);
    Theme::StylePrimary(add);
    add->SetFontSize(kButtonFont);
    add->SetCornerRadius(kButtonRadius);
    add->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/envelope.svg"));
    add->SetIconPosition(ButtonIconPosition::Left);
    add->SetIconSize(kButtonIcon, kButtonIcon);
    add->SetUseIconAsMask(true);   // tint the glyph with the button's text colour
    add->onClick = [this]() { if (onAddAccount) onAddAccount(); };
    page_->AddChild(add);

    // The Settings gear, top right - where the toolbar's gear is once an
    // account exists. Out of the column's flow, so the three centred items
    // stay centred.
    auto gear = SettingsDialog::MakeGearButton("startSettings", Theme::kControlHeight,
                                               [this]() { if (onSettings) onSettings(); });
    CSSLayout::Position corner;
    corner.top   = CSSLayout::Dimension::Px(kCornerInset);
    corner.right = CSSLayout::Dimension::Px(kCornerInset);
    gear->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(corner);
    page_->AddChild(gear);

    return page_;
}

void StartPage::Resize(float width, float height) {
    if (!page_) return;
    page_->SetElementSize(Size2Df(width, height));
}

} // namespace UltraMail
