// Apps/UltraStore/ui/StoreCards.h
// The cards of the store's pages: their grid, their size in it and their
// look, for the pages (StoreWindow.cpp) and the advertisements among them
// (StoreAds.cpp).
// Version: 0.1.0 - taken out of StoreWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "StoreTheme.h"

#include "UltraCanvasCard.h"

namespace UltraStore::Ui {

// A tile of a wrapping grid: from `least` (the design's pixels) it grows
// with the room to `most`, so a wider window takes more columns, not wider
// tiles.
inline void GridTile(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& tile, float least, float most) {
    tile->SetElementSize(UltraCanvas::CSSLayout::Dimension::Px(Theme::Px(least)), UltraCanvas::CSSLayout::Dimension::Auto());
    tile->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    tile->boxConstraints = UltraCanvas::CSSLayout::BoxConstraints{};
    tile->boxConstraints->maxWidth = UltraCanvas::CSSLayout::Dimension::Px(Theme::Px(most));
}

// A wrapping grid of cards.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeGrid(const std::string& id) {
    auto grid = Theme::Row(id, 18.0f, true);
    grid->layout.SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
    return grid;
}

// The design's card: 20 px corners, a 60 px icon, Manrope for the title -
// in the design's pixels, as every size handed to it is.
// In the look in force: read when a card is styled, and again on a change.
inline UltraCanvas::CardStyle CardStyleFor(float radius = Theme::kCardRadius, float padding = Theme::kCardPadding, float iconSize = 60.0f) {
    UltraCanvas::CardStyle style = UltraCanvas::CardStyle::Default();
    style.backgroundColor = Theme::Panel();
    style.hoverBackgroundColor = Theme::PanelSoft();
    style.selectedBackgroundColor = Theme::AccentFaint();
    style.borderColor = Theme::Border();
    style.highlightBorderColor = Theme::Accent();
    style.cornerRadius = Theme::Px(radius);
    style.padding = Theme::Px(padding);
    style.gap = Theme::Px(12.0f);
    style.iconSize = Theme::Px(iconSize);
    style.iconGap = Theme::Px(14.0f);
    style.titleFont.fontFamily = Theme::kDisplayFont;
    style.titleFont.fontSize = Theme::Pt(17.0f);
    style.titleFont.fontWeight = UltraCanvas::FontWeight::Bold;
    style.subtitleFont.fontFamily = Theme::Family(Theme::Face::Body);
    style.subtitleFont.fontSize = Theme::Pt(13.0f);
    style.titleColor = Theme::TextPrimary();
    style.subtitleColor = Theme::TextSecondary();
    return style;
}

// A card's style from a function of the look, set now and again when the
// look changes: `make()` returns the style for the theme in force.
template <class Make>
void CardLook(const std::shared_ptr<UltraCanvas::UltraCanvasCard>& card, Make make) {
    UltraCanvas::UltraCanvasThemeFollow::Style(card, "style", [make](UltraCanvas::UltraCanvasCard& c, const UltraCanvas::UltraCanvasTheme&) { c.SetStyle(make()); });
}

} // namespace UltraStore::Ui
