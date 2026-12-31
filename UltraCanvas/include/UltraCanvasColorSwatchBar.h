// include/UltraCanvasColorSwatchBar.h
// A strip of colour swatches: one click picks a colour. Built for the places
// where a full colour picker is too much furniture — the row of backdrop
// colours under a transparent image in the media viewer, a quick fill palette
// in an editor, a highlight colour in a toolbar.
//
// The bar sizes its swatches to the width (and height) it is given: each one
// grows towards `swatchSize` and shrinks towards `minSwatchSize` so a full
// palette still fits a narrow preview pane, and the row is centred in whatever
// space is left over. That is why this is an element rather than a row of
// buttons — a fixed row of buttons cannot adapt, and a palette that overflows
// its pane is a palette with colours nobody can reach.
//
// An optional leading "auto" swatch (half light, half dark) stands for "pick
// a colour to suit what is shown" - the host decides which (SetShowAutoEntry).
//
// An optional "checkered" swatch stands for the transparency pattern
// instead of a colour, for the common case of choosing what shows through a
// transparent image: a colour, or the checkerboard that means "no colour".
//
// A bar can also wrap (SetWrap): the swatches then run on as many lines as
// it takes to keep them at least `minSwatchSize`, the lines balanced, so a
// 256-colour GIF palette is a block rather than a hairline. The host sizes
// such a bar with HeightForWidth().
//
// Version: 1.6.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.5.0 - ColorSwatchBarStyle::FromTheme, ApplyTheme: the bar follows the theme; a SetStyle by hand
//                  stops the following
// Version: 1.4.0 - SetShowAutoEntry / SelectAuto / onAutoSelected: a leading
//                  "automatic" swatch, before the checkered one
// Version: 1.3.0 - onColorHovered: the entry under the pointer, for a host
//                  that previews it; a wrapping bar picks a line length that
//                  leaves no short last line when one fits (256 = 8 x 32)
// Version: 1.2.0 - SetWrap / HeightForWidth: a palette on several lines;
//                  SetColorAt; onColorContextClicked: a right click with the
//                  entry's index and where it happened (to edit the entry)
// Version: 1.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// ===== SWATCH BAR STYLE =====
struct ColorSwatchBarStyle {
    Color background     = Color(0, 0, 0, 0);          // transparent by default
    Color border         = Color(90, 90, 96, 255);     // around every swatch
    Color hoverBorder    = Color(200, 200, 208, 255);
    Color selectedBorder = Color(70, 140, 220, 255);
    // The checkerboard drawn in the "checkered" swatch (see SetShowCheckeredEntry).
    Color checkerLight   = Color(255, 255, 255, 255);
    Color checkerDark    = Color(203, 203, 203, 255);
    // The two halves of the "auto" swatch (see SetShowAutoEntry).
    Color autoLight      = Color(255, 255, 255, 255);
    Color autoDark       = Color(51, 51, 51, 255);

    float swatchSize     = 20.0f;   // preferred edge length of one swatch
    // The floor the swatches shrink to while the row still fits. A strip too
    // narrow even for that keeps shrinking them (and closes the gaps) rather
    // than pushing colours off its end.
    float minSwatchSize  = 8.0f;
    float spacing        = 3.0f;    // gap between swatches
    float padding        = 4.0f;    // gap to the element's edges
    float borderWidth    = 1.0f;
    float selectedBorderWidth = 2.0f;
    float cornerRadius   = ThemeRadius::Mark;   // or a number of pixels
    float checkerCell    = 4.0f;    // checkerboard square size

    // The theme's roles over a base's own metrics: a filled bar takes the
    // panel, a transparent one stays so; the control border round a
    // swatch, muted ink hovered, the accent selected; the checkerboard and
    // the auto swatch keep their own greys
    static ColorSwatchBarStyle FromTheme(const UltraCanvasTheme& theme, const ColorSwatchBarStyle& base);
    static ColorSwatchBarStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ColorSwatchBarStyle()); }
    static ColorSwatchBarStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// ===== COLOUR SWATCH BAR =====
class UltraCanvasColorSwatchBar : public UltraCanvasUIElement {
public:
    // ===== CONSTRUCTORS (REQUIRED PATTERN) =====
    UltraCanvasColorSwatchBar(const std::string& identifier,
                              float x, float y, float w, float h);
    UltraCanvasColorSwatchBar(const std::string& identifier, float w, float h)
        : UltraCanvasColorSwatchBar(identifier, -1, -1, w, h) {}
    explicit UltraCanvasColorSwatchBar(const std::string& identifier)
        : UltraCanvasColorSwatchBar(identifier, -1, -1, -1, -1) {}

    // ===== THE COLOURS =====
    // Replacing the palette clears the selection unless the previously selected
    // colour is in the new one.
    void SetColors(const std::vector<Color>& colors);
    const std::vector<Color>& GetColors() const { return colors_; }
    int  GetColorCount() const { return static_cast<int>(colors_.size()); }
    // Replaces one entry in place (an edited palette colour); the selection
    // stays on that entry. An index outside the palette is ignored.
    void SetColorAt(int index, const Color& c);

    // A leading swatch showing the transparency checkerboard rather than a
    // colour. It selects like any other swatch but reports through
    // onCheckeredSelected, so a host can switch to "no backdrop colour".
    void SetShowCheckeredEntry(bool show);
    bool GetShowCheckeredEntry() const { return showCheckered_; }
    // A swatch before all others, drawn half light and half dark, standing
    // for "choose a colour that suits what is shown". It selects like any
    // other swatch and reports through onAutoSelected; which colour that is
    // is the host's business.
    void SetShowAutoEntry(bool show);
    bool GetShowAutoEntry() const { return showAuto_; }

    // ===== WRAPPING =====
    // Off (the default): one row, the swatches shrinking to fit and centred.
    // On: as many lines as needed to keep every swatch at least minSwatchSize,
    // with the colours shared out evenly over the lines, left-aligned from the
    // top-left corner. Where a line count up to two more than the fewest
    // divides the colours exactly, that one is used, so every line is full.
    void SetWrap(bool wrap);
    bool GetWrap() const { return wrap_; }
    // The height the bar needs at `width` to show every swatch: in wrap mode
    // all its lines, otherwise one row at the preferred swatch size.
    float HeightForWidth(float width) const;

    // ===== READY-MADE PALETTES =====
    // `steps` shades from white to black, evenly spaced (>= 2).
    static std::vector<Color> GrayscalePalette(int steps = 6);
    // A spectrum of saturated colours, red through magenta.
    static std::vector<Color> ColorPalette();
    // Grayscale followed by the colours — the palette a backdrop chooser wants.
    static std::vector<Color> DefaultPalette();

    // ===== SELECTION =====
    // Selects the swatch holding `c` (ignoring alpha); a colour that is not in
    // the palette clears the selection instead. runCallback fires
    // onColorSelected, as a click does.
    void SelectColor(const Color& c, bool runCallback = false);
    void SelectCheckered(bool runCallback = false);
    void SelectAuto(bool runCallback = false);
    void ClearSelection();
    bool  IsCheckeredSelected() const { return checkeredSelected_; }
    bool  IsAutoSelected() const { return autoSelected_; }
    bool  HasColorSelected() const { return selectedIndex_ >= 0; }
    int   GetSelectedIndex() const { return selectedIndex_; }   // -1 == none
    // The selected colour; black when nothing (or the checkerboard, or auto) is selected —
    // ask HasColorSelected() first.
    Color GetSelectedColor() const;

    // ===== APPEARANCE =====
    void SetStyle(const ColorSwatchBarStyle& s) { StyleSetByHand(); style_ = s; RequestRedraw(); }
    void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(ColorSwatchBarStyle::FromTheme(theme, style_)); }
    const ColorSwatchBarStyle& GetStyle() const { return style_; }
    ColorSwatchBarStyle& GetStyle() { return style_; }
    void SetSwatchSize(float size);
    // Width the bar would like: every swatch at its preferred size.
    float GetPreferredWidth() const;
    // The edge length the swatches are drawn at right now (after fitting them
    // into the element's own width and height).
    float GetEffectiveSwatchSize() const;

    // ===== CALLBACKS =====
    std::function<void(const Color&)> onColorSelected;   // a colour swatch was clicked
    // A colour swatch was clicked with the right (Adjust) button — the
    // background / secondary colour in a foreground+background picker. It does
    // not move the selection, which tracks left clicks. Unset, right clicks are
    // ignored.
    std::function<void(const Color&)> onColorAdjustSelected;
    std::function<void()>             onCheckeredSelected;
    std::function<void()>             onAutoSelected;
    // A colour swatch was clicked with the right button: the entry's index
    // and the click in window coordinates, for a host that edits the entry in
    // a popup there. When set it takes the right click instead of
    // onColorAdjustSelected.
    std::function<void(int index, const Point2Di& windowPos)> onColorContextClicked;
    // The pointer came onto a colour swatch (its index into GetColors()), or
    // left the bar (-1). Crossing the gap between two swatches reports
    // nothing, so a host previewing the colour does not flicker.
    std::function<void(int index)> onColorHovered;

    // ===== OVERRIDES =====
    // A pointer control: it never takes the keyboard, so hosts that use the
    // arrow keys for their own navigation (the media viewer browses files with
    // them) keep them.
    bool AcceptsFocus() const override { return false; }
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;

private:
    // Where the swatches go at the bar's current size.
    struct Geometry {
        float size    = 0.0f;   // swatch edge length
        float spacing = 0.0f;   // gap between swatches, in both directions
        int   perLine = 0;      // swatches per line
        float originX = 0.0f;   // top-left of the first swatch
        float originY = 0.0f;
    };
    Geometry ComputeGeometry() const;
    // The swatch edge, swatches per line and number of lines a wrapping bar
    // uses at `width`.
    void WrapMetrics(float width, int n, float& size, int& perLine, int& lines) const;
    Rect2Df SwatchRect(int slot, const Geometry& g) const;

    // Slots are the drawn cells: the auto swatch first and the checkerboard
    // next, each when it is shown, and the colours follow. ColorIndexOfSlot()
    // maps back to `colors_`.
    int   LeadingSlots() const { return (showAuto_ ? 1 : 0) + (showCheckered_ ? 1 : 0); }
    int   SlotCount() const;
    int   ColorIndexOfSlot(int slot) const;
    bool  IsAutoSlot(int slot) const { return showAuto_ && slot == 0; }
    bool  IsCheckeredSlot(int slot) const { return showCheckered_ && slot == (showAuto_ ? 1 : 0); }
    float SpacingForBounds() const;
    float SwatchSizeForBounds() const;
    Rect2Df SwatchRect(int slot) const;          // element-local
    int   SlotAt(const Point2Di& local) const;   // -1 when between/outside
    void  DrawCheckerboard(IRenderContext* ctx, const Rect2Df& r) const;
    void  DrawAutoSwatch(IRenderContext* ctx, const Rect2Df& r) const;
    // "#RRGGBB" for the swatch under the pointer, shown as the tooltip.
    static std::string HexOf(const Color& c);

    std::vector<Color>  colors_;
    ColorSwatchBarStyle style_;
    bool showCheckered_    = false;
    bool showAuto_         = false;
    bool wrap_             = false;
    int  selectedIndex_    = -1;      // into colors_, -1 == none
    bool checkeredSelected_ = false;
    bool autoSelected_     = false;
    int  hoverSlot_        = -1;
    int  hoverReported_    = -1;      // what onColorHovered last said
};

// ===== FACTORY FUNCTIONS =====
inline std::shared_ptr<UltraCanvasColorSwatchBar> CreateColorSwatchBar(
        const std::string& identifier, float x, float y, float w, float h,
        const std::vector<Color>& colors = UltraCanvasColorSwatchBar::DefaultPalette()) {
    auto bar = std::make_shared<UltraCanvasColorSwatchBar>(identifier, x, y, w, h);
    bar->SetColors(colors);
    return bar;
}

// A backdrop chooser: the checkerboard entry first, then the default palette.
inline std::shared_ptr<UltraCanvasColorSwatchBar> CreateBackdropSwatchBar(
        const std::string& identifier, float x, float y, float w, float h) {
    auto bar = std::make_shared<UltraCanvasColorSwatchBar>(identifier, x, y, w, h);
    bar->SetColors(UltraCanvasColorSwatchBar::DefaultPalette());
    bar->SetShowCheckeredEntry(true);
    return bar;
}

} // namespace UltraCanvas
