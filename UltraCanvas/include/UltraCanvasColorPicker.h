// include/UltraCanvasColorPicker.h
// Comprehensive colour picker widget with HSV colour wheel (ring or bar
// layout, or a hue x lightness field / colour + intensity sliders), SV square, foreground/background swatches, hex input, mode selector
// (HSV/HSL/RGB as either a tab bar or a dropdown) and editable channel sliders
// (thin or thick style, optional +/- spinners, optionally collapsible) with an
// alpha channel. Hovering a swatch floods the whole widget surface with that
// colour so it can be judged on a large area, and a screen colour-picker
// ("eyedropper") button switches the pointer to an eyedropper cursor and
// samples a pixel from the window into the foreground (left/Select mouse) or
// background (right/Adjust mouse) colour — the button used on the icon selects
// the target swatch, which live-previews the pixel under the pointer as the
// mouse moves.
// Version: 1.16.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.15.0 - while the alpha channel is hidden (SetShowAlpha(false)) the picker offers no
//                  transparent colour: no transparent tile, and the hex code is #RRGGBB
// Version: 1.14.0 - SetSaveSpace: on the colour circle (Ring) design the swatch / hex
//                  block under the circle rises into the circle's free bottom
//                  corners, a margin clear of the ring; the hex field takes the
//                  block's bottom line (the HSV/HSL/RGB dropdown above it)
// Version: 1.13.0 - a transparent tile in the free bottom-left corner of the swatch
//                  pair: left/Select click makes the foreground transparent,
//                  right/Adjust click the background (alpha 0, colour kept);
//                  the swatch pair with its two corners forms a square; the
//                  eyedropper button is as tall as the text fields
// Version: 1.12.0 - HueLightnessSliders: a third, transparency bar under the colour and
//                  intensity bars while the alpha channel is shown (SetShowAlpha)
// Version: 1.11.0 - ColorPickerStyle::FromTheme, ApplyTheme: the picker follows the theme; a SetStyle by hand
//                   stops the following
// Version: 1.10.0 - SetSurfacePreview / ClearSurfacePreview: a colour hovered
//                  elsewhere (a palette swatch) floods the surface, as hovering
//                  the picker's own swatches does
// Version: 1.9.0 - SetShowBackgroundColor(false): a foreground-only picker - one
//                  swatch, no swap arrow, the right button edits the same colour
// Version: 1.8.1 - ColorPickerWheelStyleName / ColorPickerWheelStyleFromName: the designs
//                  by the names a settings file keeps them under
// Version: 1.8.0 - the design selector offers the colour + brightness sliders too;
//                  the HSV/HSL/RGB tabs collapse with the channel sliders;
//                  SetAutoHeight: the widget's height follows its content;
//                  onSlidersExpandedChanged reports the user opening or folding them
// Version: 1.7.0 - ColorPickerStyle::Light() for a light window, Dark() for the default
// Version: 1.6.1 - the HSV/HSL/RGB dropdown is a real UltraCanvasDropdown, not painted
// Version: 1.6.0 - optional design selector: a dropdown in the top-right corner
//                  (colour circle / colour slider + square / colour rectangle)
// Version: 1.5.1 - the SV / hue x lightness marker is grabbed where it
//                  overhangs the area; every drag captures the mouse
// Version: 1.5.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include <string>
#include <functional>
#include <memory>
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasTextInput;
    class UltraCanvasDropdown;
    struct DropdownStyle;

// ===== COLOUR MODEL USED BY THE CHANNEL EDITORS =====
    enum class ColorPickerModel {
        HSV,
        HSL,
        RGB
    };

// ===== MODE SELECTOR PRESENTATION =====
// The HSV/HSL/RGB model can be switched either with a clickable tab bar or
// with a dropdown button; the two presentations are mutually exclusive.
    enum class ColorPickerModeSelector {
        TabBar,     // row of HSV | HSL | RGB tabs (default)
        Dropdown    // compact dropdown button
    };

// ===== CHANNEL SLIDER PRESENTATION =====
    enum class ColorPickerSliderStyle {
        Thin,       // thin track with the handle overhanging it (default)
        Thick       // thick bar that fully encloses the control point
    };

// ===== HUE + SV AREA PRESENTATION =====
    enum class ColorPickerWheelStyle {
        Ring,       // circular hue ring with the SV square inscribed (default)
        Bar,        // maximised SV rectangle with a hue bar underneath
        // Hue x lightness field at full saturation: hue runs top (red) to
        // bottom through the spectrum, lightness left (black) through the pure
        // colour to right (white). One click picks colour and intensity.
        HueLightnessField,
        // Two sliders: a hue ("colour") bar, and an intensity bar running from
        // white through the pure colour to black. Full saturation, as above.
        HueLightnessSliders
    };

    // The designs by the names a settings file keeps them under - "circle",
    // "square", "rectangle", "sliders" - for a host that remembers the
    // user's choice (onWheelStyleChanged) between starts.
    inline const char* ColorPickerWheelStyleName(ColorPickerWheelStyle style) {
        switch (style) {
            case ColorPickerWheelStyle::Ring:                return "circle";
            case ColorPickerWheelStyle::Bar:                 return "square";
            case ColorPickerWheelStyle::HueLightnessField:   return "rectangle";
            case ColorPickerWheelStyle::HueLightnessSliders: return "sliders";
        }
        return "circle";
    }

    // The design a name stands for; false, and `style` left as it was, for a
    // name that is none of them.
    inline bool ColorPickerWheelStyleFromName(const std::string& name, ColorPickerWheelStyle& style) {
        for (ColorPickerWheelStyle s : {ColorPickerWheelStyle::Ring, ColorPickerWheelStyle::Bar,
                                        ColorPickerWheelStyle::HueLightnessField,
                                        ColorPickerWheelStyle::HueLightnessSliders}) {
            if (name == ColorPickerWheelStyleName(s)) {
                style = s;
                return true;
            }
        }
        return false;
    }

// ===== SATURATION / VALUE AREA SHAPE (Bar wheel style) =====
// The Ring style's SV area is always the square inscribed in the ring; the Bar
// style's area can stretch over all the space above the controls or keep 1:1.
    enum class ColorPickerSVAreaShape {
        Fill,       // stretch to all the space above the controls (default)
        Square,     // 1:1, as large as fits
        // 1:1 at 256 x 256 pixels - one pixel per 8-bit step of saturation
        // and of value, so every pixel is a different colour and none is
        // skipped. Smaller only when the widget has no room for it.
        PixelExact
    };

// ===== STYLING =====
    struct ColorPickerStyle {
        // Surface
        Color backgroundColor = Color(43, 43, 43, 255);
        Color panelColor = Color(60, 60, 60, 255);
        Color borderColor = Color(80, 80, 80, 255);
        Color textColor = Color(220, 220, 220, 255);
        Color mutedTextColor = Color(160, 160, 160, 255);

        // Field / control chrome
        Color fieldColor = Color(30, 30, 30, 255);
        Color fieldBorderColor = Color(90, 90, 90, 255);
        Color accentColor = Color(230, 60, 60, 255);     // selection / active tab
        Color markerColor = Colors::White;
        Color markerOutline = Color(20, 20, 20, 255);

        // Metrics
        float padding = 10.0f;
        float ringThickness = 26.0f;     // hue ring thickness (Ring style)
        float hueBarHeight = 18.0f;      // hue bar height (Bar style)
        float cornerRadius = ThemeRadius::Control;   // or a number of pixels, scaled with uiScale
        float rowHeight = 22.0f;
        float rowGap = 6.0f;
        float tabHeight = 24.0f;
        float swatchSize = 36.0f;

        // Uniform scale applied to every metric and font above (0.6 = 60%
        // sized picker). Lets the same widget be embedded at reduced size.
        float uiScale = 1.0f;

        // Fonts
        std::string fontFamily = "Sans";
        float fontSize = 13.0f;

        // The two looks. Dark is what a style left as constructed already
        // is: the picker's own charcoal panel with a red accent. Light is for
        // a light window: a white surface, grey hairline fields and outlines,
        // near-black text and a blue accent. A picker on a tinted surface
        // (a dialog's off-white) sets backgroundColor to that surface, so it
        // does not stand out as a block. Both leave uiScale at 1: set it with
        // SetUIScale after SetStyle.
        static ColorPickerStyle Dark() { return ColorPickerStyle(); }
        static ColorPickerStyle Light();
        // The theme's roles over a base's own metrics and scale: the panel
        // for the surface, the raised surface for its panels with a
        // hairline, the well with the control border for the fields, ink and
        // muted ink, the accent; the markers keep their white and black
        // unless a theme names "color-picker.marker" and
        // "color-picker.marker-outline"; the interface font at the body
        // size. Without a base: Dark() or Light() by the theme's flag
        static ColorPickerStyle FromTheme(const UltraCanvasTheme& theme, const ColorPickerStyle& base);
        static ColorPickerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, theme.dark ? Dark() : Light()); }
        static ColorPickerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== COLOUR SPACE CONVERSION HELPERS =====
// HSV->RGB is provided by the global UltraCanvas::HSV() helper. The remaining
// conversions are defined here so the picker (and callers) can round-trip
// between RGB, HSV and HSL without losing hue information on greys.

    inline void RGBToHSV(const Color& c, float& h, float& s, float& v) {
        float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
        float maxC = std::max({r, g, b});
        float minC = std::min({r, g, b});
        float delta = maxC - minC;

        v = maxC;
        s = (maxC <= 0.0f) ? 0.0f : (delta / maxC);

        if (delta <= 1e-6f) {
            h = 0.0f; // achromatic; hue undefined, keep 0 by convention
            return;
        }
        if (maxC == r) {
            h = 60.0f * std::fmod((g - b) / delta, 6.0f);
        } else if (maxC == g) {
            h = 60.0f * (((b - r) / delta) + 2.0f);
        } else {
            h = 60.0f * (((r - g) / delta) + 4.0f);
        }
        if (h < 0.0f) h += 360.0f;
    }

    inline void RGBToHSL(const Color& c, float& h, float& s, float& l) {
        float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
        float maxC = std::max({r, g, b});
        float minC = std::min({r, g, b});
        float delta = maxC - minC;

        l = (maxC + minC) * 0.5f;

        if (delta <= 1e-6f) {
            h = 0.0f;
            s = 0.0f;
            return;
        }
        s = delta / (1.0f - std::fabs(2.0f * l - 1.0f));

        if (maxC == r) {
            h = 60.0f * std::fmod((g - b) / delta, 6.0f);
        } else if (maxC == g) {
            h = 60.0f * (((b - r) / delta) + 2.0f);
        } else {
            h = 60.0f * (((r - g) / delta) + 4.0f);
        }
        if (h < 0.0f) h += 360.0f;
    }

    inline Color HSLToRGB(float h, float s, float l, uint8_t a = 255) {
        float c = (1.0f - std::fabs(2.0f * l - 1.0f)) * s;
        float x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
        float m = l - c * 0.5f;

        float r = 0, g = 0, b = 0;
        if (h < 60)       { r = c; g = x; b = 0; }
        else if (h < 120) { r = x; g = c; b = 0; }
        else if (h < 180) { r = 0; g = c; b = x; }
        else if (h < 240) { r = 0; g = x; b = c; }
        else if (h < 300) { r = x; g = 0; b = c; }
        else              { r = c; g = 0; b = x; }

        return Color(
            static_cast<uint8_t>(std::lround((r + m) * 255.0f)),
            static_cast<uint8_t>(std::lround((g + m) * 255.0f)),
            static_cast<uint8_t>(std::lround((b + m) * 255.0f)),
            a);
    }

// ===== MAIN WIDGET =====
    // A container, not a bare element: the value being typed is edited in
    // a real UltraCanvasTextInput child that moves to whichever field is
    // in edit mode, rather than a private buffer painted by hand.
    class UltraCanvasColorPicker : public UltraCanvasContainer {
    public:
        // ===== CONSTRUCTORS (standard UltraCanvas pattern) =====
        UltraCanvasColorPicker(const std::string& identifier, float x, float y, float w, float h);

        UltraCanvasColorPicker(const std::string& identifier, float w, float h)
            : UltraCanvasColorPicker(identifier, -1, -1, w, h) {}

        explicit UltraCanvasColorPicker(const std::string& identifier)
            : UltraCanvasColorPicker(identifier, -1, -1, 290, 470) {}

        ~UltraCanvasColorPicker() override;

        // ===== COLOUR ACCESS =====
        Color GetColor() const;
        void SetColor(const Color& color, bool notify = true);

        uint8_t GetAlpha() const { return alpha; }
        void SetAlpha(uint8_t a, bool notify = true);

        // HSV accessors (canonical internal representation)
        float GetHue() const { return hue; }
        float GetSaturation() const { return sat; }
        float GetValue() const { return val; }
        void SetHSV(float h, float s, float v, bool notify = true);

        // The colour shown in the "previous" swatch; defaults to the initial colour.
        Color GetPreviousColor() const { return previousColor; }
        void SetPreviousColor(const Color& color) { previousColor = color; RequestRedraw(); }
        // Commit the current colour as the new baseline "previous" swatch.
        void CommitColor() { previousColor = GetColor(); RequestRedraw(); }

        // ----- Foreground / background aliases -----
        // The "current" swatch is the foreground colour (the value being edited);
        // the "previous" swatch is the background colour. These aliases make the
        // swatch semantics explicit for callers that think in fore/background terms.
        Color GetForegroundColor() const { return GetColor(); }
        void  SetForegroundColor(const Color& c, bool notify = true) { SetColor(c, notify); }
        Color GetBackgroundColor() const { return previousColor; }
        // notify fires onBackgroundChanging / onBackgroundChanged, as a
        // right-button edit does; off by default so a host syncing the swatch
        // from its own state does not get called back.
        void  SetBackgroundColor(const Color& c, bool notify = false);

        // ===== MODE / LAYOUT =====
        ColorPickerModel GetModel() const { return model; }
        void SetModel(ColorPickerModel m);

        // How the HSV/HSL/RGB model selector is presented: a clickable tab bar
        // OR a dropdown button — never both at the same time.
        ColorPickerModeSelector GetModeSelector() const { return modeSelector; }
        void SetModeSelector(ColorPickerModeSelector s);

        // Channel slider presentation: thin track with an overhanging handle,
        // or a thick bar that encloses the control point (Slider-demo style).
        ColorPickerSliderStyle GetSliderStyle() const { return sliderStyle; }
        void SetSliderStyle(ColorPickerSliderStyle s);

        // Hue/SV presentation: circular ring with the inscribed SV square, a
        // maximised SV rectangle with the full hue range as a bar underneath,
        // a hue x lightness field, or a hue slider plus an intensity
        // (white -> colour -> black) slider. The last two pick at full
        // saturation; the channel sliders below still edit any colour. With
        // the alpha channel shown (SetShowAlpha), the slider design has a
        // third bar under those two: transparency, from fully transparent
        // (left) to the opaque colour (right), over a checkerboard.
        ColorPickerWheelStyle GetWheelStyle() const { return wheelStyle; }
        void SetWheelStyle(ColorPickerWheelStyle s);

        // Optional design selector: a small dropdown in the top-right corner
        // that lets the user switch between the four designs, each shown by
        // its icon - colour circle (Ring), colour slider + square (Bar),
        // colour rectangle (HueLightnessField) and colour + brightness sliders
        // (HueLightnessSliders). Off by default. On the two rectangular
        // designs it sits over the corner of the colour area, so it hides
        // while a drag on the colour area or the colour bar runs and comes
        // back on release; beside the circle it stays, and the sliders
        // end short of it.
        bool GetShowWheelStyleSelector() const { return showWheelStyleSelector; }
        void SetShowWheelStyleSelector(bool show);

        // Shape of the Bar style's saturation/value area: stretched over the
        // space above the controls (default), square, or square at
        // PixelExactSVSide pixels. A square area is centred, the hue
        // bar takes its width, and the controls follow straight under it;
        // height the area does not use stays free at the bottom. That free
        // space is where collapsible sliders expand into, so a PixelExact
        // picker sized for its expanded sliders (PreferredHeightForWidth
        // answers that) keeps the area exact in both states.
        ColorPickerSVAreaShape GetSVAreaShape() const { return svAreaShape; }
        void SetSVAreaShape(ColorPickerSVAreaShape s);

        // 8-bit channels have 256 levels (0..255), so a 256-pixel side gives
        // each pixel exactly one step of saturation (across) and of value
        // (down): fewer pixels skip values, more pixels repeat them. These are
        // the framework's logical pixels - the unit the pointer reports - so
        // on a 2x display a step is a 2 x 2 block, still one pointer position.
        static constexpr int PixelExactSVSide = 256;

        // Show < and > step arrows inside each numeric value field.
        bool GetShowValueSpinners() const { return showValueSpinners; }
        void SetShowValueSpinners(bool show);

        // When collapsible, the colour definitions - the HSV / HSL / RGB tab
        // bar and the channel sliders under it - hide behind a disclosure row
        // (dropdown icon); `expanded` selects the initial state and defaults to
        // collapsed — the point of collapsing is a compact footprint, so a
        // collapsible picker starts collapsed. By default the widget keeps a
        // fixed size: expanding shrinks the colour-shading area by exactly the
        // space the section takes (and collapsing gives it back). With
        // SetAutoHeight(true) the widget grows and shrinks instead.
        bool GetSlidersCollapsible() const { return slidersCollapsible; }
        void SetSlidersCollapsible(bool collapsible, bool expanded = false);
        bool GetSlidersExpanded() const { return slidersExpanded; }
        void SetSlidersExpanded(bool expanded);

        // Compact mode hides the colour wheel and preview swatches, leaving only
        // the channel sliders (useful as an inline editor inside a toolbar/panel).
        void SetShowColorWheel(bool show);
        bool GetShowColorWheel() const { return showColorWheel; }

        // The alpha channel: its slider row, the slider design's transparency
        // bar, the transparent tile and the last two digits of the hex code.
        // Off for a picker of opaque colours.
        void SetShowAlpha(bool show);
        bool GetShowAlpha() const { return showAlpha; }

        // Foreground only (false): one colour is edited - a palette entry, a
        // single fill. The background swatch and the swap arrow are not
        // drawn, and the right button and the eyedropper's right click work
        // on the foreground as the left ones do. On by default.
        void SetShowBackgroundColor(bool show);
        bool GetShowBackgroundColor() const { return showBackground; }

        // Save-space layout, colour circle (Ring) design only: the block
        // under the circle - the swatches and eyedropper at the left, the hex
        // field (bottom line) and in Dropdown mode the HSV/HSL/RGB dropdown
        // (above it) at the right - rises into the circle's free bottom
        // corners as far as keeps the ring a row gap clear of each part. The
        // other designs ignore it. Off by default.
        void SetSaveSpace(bool on);
        bool GetSaveSpace() const { return saveSpace; }

        // A colour the pointer is over somewhere else - a palette swatch under
        // the picker - floods the picker's surface, as hovering its own
        // foreground or background swatch does, until ClearSurfacePreview.
        // Hovering one of the picker's own swatches still shows that one.
        void SetSurfacePreview(const Color& c);
        void ClearSurfacePreview();
        bool HasSurfacePreview() const { return surfacePreviewActive; }

        // The height at which a picker `width` wide draws its hue ring at the
        // full width the padding leaves - the biggest the wheel can be. Below
        // it the wheel shrinks to whatever vertical space is left over, so a
        // host that wants the largest wheel sizes the picker from this.
        // Answers for the picker as configured: call it after the UI scale,
        // the wheel style and the alpha / slider options are set. A
        // PixelExact SV area is answered for at PixelExactSVSide pixels and,
        // when the sliders are collapsible, with the sliders expanded, so
        // opening them does not shrink the area below exact.
        float PreferredHeightForWidth(float width) const;

        // The widget sets its own height to what its content needs at its
        // width, and keeps it so as the content changes: the channel section
        // opened or closed, another design chosen, the alpha row, the UI
        // scale. In a flex column - a toolbox panel - what is below the picker
        // moves up and down with it, so a collapsed picker takes only the room
        // it uses. Off by default: the widget keeps the size it was given and
        // the colour area takes or gives the space. The height is
        // PreferredHeightForWidth's, except that a collapsed PixelExact area
        // reserves no room for the sliders - the widget grows for them.
        bool GetAutoHeight() const { return autoHeight; }
        void SetAutoHeight(bool on);

        const ColorPickerStyle& GetStyle() const { return style; }
        void SetStyle(const ColorPickerStyle& s) { StyleSetByHand(); style = s; layoutValid = false; FitHeightToContent(); RequestRedraw(); }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(ColorPickerStyle::FromTheme(theme, style)); }

        // Convenience: scale the whole picker UI (metrics + fonts). 0.6 gives a
        // 60% sized picker; pair it with a proportionally smaller widget size.
        float GetUIScale() const { return style.uiScale; }
        void SetUIScale(float scale);

        // ===== CALLBACKS =====
        std::function<void(const Color&)> onColorChanged;    // final value (drag end / commit)
        std::function<void(const Color&)> onColorChanging;   // continuous, during interaction

        // Background (Adjust / right-button) edits: fired when the background
        // colour is changed by using the colour controls with the right mouse
        // button. onBackgroundChanging is continuous during the drag,
        // onBackgroundChanged is the final value on release.
        std::function<void(const Color&)> onBackgroundChanged;
        std::function<void(const Color&)> onBackgroundChanging;

        // The user chose a design in the design selector (not fired by
        // SetWheelStyle). A host that remembers the choice saves it here.
        std::function<void(ColorPickerWheelStyle)> onWheelStyleChanged;

        // The user opened or folded the colour definitions with the
        // disclosure row (not fired by SetSlidersExpanded or
        // SetSlidersCollapsible). A host that remembers the state saves it
        // here.
        std::function<void(bool expanded)> onSlidersExpandedChanged;

        // Screen colour-picker ("eyedropper") request. Fired when the eyedropper
        // button next to the background swatch is clicked. When set, the host
        // takes over: it performs platform screen sampling and writes the pixel
        // back via SetForegroundColor / SetBackgroundColor. When NOT set, the
        // picker runs its built-in mode: the pointer becomes an eyedropper
        // cursor and the button used here selects the target swatch — left
        // (Select) button targets the foreground colour, right (Adjust) button
        // the background colour. That target swatch live-previews the pixel
        // under the pointer as the mouse moves, and the next click commits the
        // sampled pixel into it; Escape cancels.
        std::function<void(bool foreground)> onScreenColorPick;

        // Built-in eyedropper mode control (also usable programmatically).
        // `foreground` selects which swatch the pick targets — the tile that
        // live-previews while moving and receives the sampled colour on click.
        // It mirrors the mouse button used on the eyedropper icon: left/Select
        // -> foreground, right/Adjust -> background.
        bool IsScreenPickActive() const { return screenPickActive; }
        void StartScreenPick(bool foreground = true);
        void CancelScreenPick() { EndScreenPick(); }

        // ===== UIElement OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        bool AcceptsFocus() const override { return true; }

    private:
        // ----- Canonical colour state (HSV is the source of truth) -----
        float hue = 0.0f;        // 0..360
        float sat = 1.0f;        // 0..1
        float val = 1.0f;        // 0..1
        uint8_t alpha = 255;
        Color previousColor = Colors::Red;

        ColorPickerModel model = ColorPickerModel::HSV;
        ColorPickerModeSelector modeSelector = ColorPickerModeSelector::TabBar;
        ColorPickerSliderStyle sliderStyle = ColorPickerSliderStyle::Thin;
        ColorPickerWheelStyle wheelStyle = ColorPickerWheelStyle::Ring;
        ColorPickerSVAreaShape svAreaShape = ColorPickerSVAreaShape::Fill;
        ColorPickerStyle style;
        bool showColorWheel = true;
        bool showAlpha = true;
        bool showBackground = true;
        bool saveSpace = false;
        // Save-space layout: how far below the circle the swatch / hex block ends.
        float saveSpaceSwatchDrop = 0.0f;
        bool showValueSpinners = false;
        bool slidersCollapsible = false;
        bool slidersExpanded = true;
        bool showWheelStyleSelector = false;
        bool autoHeight = false;

        // ----- Interaction state -----
        // No TextDrag member: selecting text by dragging is the editor
        // child's own gesture, not one the picker tracks.
        enum class DragTarget { NoneTarget, HueRing, HueBar, SVSquare,
                                HLField, LightnessBar, AlphaBar,
                                Channel0, Channel1, Channel2, Alpha };
        DragTarget dragTarget = DragTarget::NoneTarget;
        // A press on the marker of the SV area or the hue x lightness field
        // grabs it where it was hit: the drag moves it by the pointer's
        // movement instead of first jumping its centre to the pointer.
        Point2Df dragGrabOffset;

        // Right-button (Adjust) colour edits target the background instead of
        // the foreground. While such an edit is in progress the working HSV
        // state (hue/sat/val/alpha) temporarily holds the background colour so
        // every edit/render path operates on it; the foreground is saved here
        // and restored when the edit finishes.
        bool editingBackground = false;
        float fgSaveHue = 0.0f, fgSaveSat = 1.0f, fgSaveVal = 1.0f;
        uint8_t fgSaveAlpha = 255;

        enum class EditField { NoEdit, Hex, Channel0, Channel1, Channel2, Alpha };
        EditField editField = EditField::NoEdit;
        // One editor, moved onto whichever field is being typed into. It
        // exists only while an edit is running, like the Filer's inline
        // rename editor, and brings caret, selection, clipboard and undo.
        std::shared_ptr<UltraCanvasTextInput> fieldEditor;
        bool filteringEditorText = false;   // guard: re-entrant onTextChanged
        void BuildFieldEditor(EditField field, const Point2Df* clickAt);
        void DestroyFieldEditor();
        void PositionFieldEditor();

        // The HSV/HSL/RGB selector in Dropdown mode: a real dropdown child,
        // built on first use, placed on modeButtonRect and drawn by this
        // widget. Each entry's tooltip explains the model.
        std::shared_ptr<UltraCanvasDropdown> modelDropdown;
        void BuildModelDropdown();
        // Select the current model and show it in Dropdown mode only.
        void SyncModelDropdown();
        // The child dropdowns wear the picker's colours, font and scale.
        DropdownStyle ChildDropdownStyle(const DropdownStyle& base) const;

        // The design selector (SetShowWheelStyleSelector): a real dropdown
        // child, built on first use, placed and drawn by this widget.
        std::shared_ptr<UltraCanvasDropdown> styleSelector;
        void BuildStyleSelector();
        // Restyle, place, select the current design and show or hide it.
        void SyncStyleSelector();
        // True while a drag on the colour area / bars of a rectangular design
        // runs: the selector over the area's corner is hidden then.
        bool StyleSelectorHiddenByDrag() const;

        // Built-in eyedropper: true while waiting for the sampling click. The
        // window event filter is installed once (lazily) and stays installed,
        // guarded by screenPickActive — removing it from inside its own
        // invocation would destroy the running lambda.
        bool screenPickActive = false;
        bool screenPickFilterInstalled = false;
        UCMouseCursor screenPickCursor = UCMouseCursor::Cross;

        // Live preview while the eyedropper is armed: as the pointer moves, the
        // pixel under it is sampled and shown in the target swatch tile so the
        // user sees the colour before committing it with a click. The value is
        // only a preview (no HSV/callback commit) and is discarded on cancel.
        // screenPickForeground records which swatch is the target (chosen by the
        // mouse button used on the eyedropper icon): true = foreground swatch,
        // false = background swatch.
        bool screenPickForeground = true;
        bool screenPickPreviewValid = false;
        Color screenPickPreview;

        // Which swatch the pointer is hovering; drives the full-surface colour
        // preview (the whole widget background is flooded with that colour).
        enum class HoverSwatch { NoneSwatch, Foreground, Background };
        HoverSwatch hoverSwatch = HoverSwatch::NoneSwatch;
        // The same flood for a colour hovered outside the picker
        // (SetSurfacePreview); a hovered swatch of its own goes first.
        bool surfacePreviewActive = false;
        Color surfacePreview;

        // ----- Cached layout (recomputed on resize) -----
        bool layoutValid = false;
        float cachedW = -1, cachedH = -1;
        Rect2Df wheelRect;          // bounding box of the hue ring (Ring style)
        Point2Df wheelCenter;
        float ringOuter = 0, ringInner = 0;
        Rect2Df svRect;             // saturation/value square / rectangle
        Rect2Df hueBarRect;         // hue bar (Bar / HueLightnessSliders)
        Rect2Df hlFieldRect;        // hue x lightness field (HueLightnessField)
        Rect2Df lightBarRect;       // intensity bar (HueLightnessSliders)
        Rect2Df alphaBarRect;       // transparency bar (HueLightnessSliders + alpha)
        Rect2Df currentSwatchRect;
        Rect2Df previousSwatchRect;
        Rect2Df swapArrowRect;
        // Transparent tile, bottom-left between the foreground and background
        // swatches: a click sets that swatch's alpha to 0. Empty while the
        // alpha channel is hidden.
        Rect2Df transparentRect;
        Rect2Df screenPickRect;     // eyedropper (screen colour picker) button
        Rect2Df modeButtonRect;     // dropdown selector (Dropdown mode only)
        Rect2Df hexLabelRect;
        Rect2Df hexFieldRect;
        Rect2Df tabRect;            // tab bar (TabBar mode only)
        std::array<Rect2Df, 3> tabRects;
        Rect2Df slidersHeaderRect;  // disclosure row (collapsible mode only)
        // Four channel rows: label, slider track, value box (index 3 = alpha)
        std::array<Rect2Df, 4> rowLabelRects;
        std::array<Rect2Df, 4> rowSliderRects;
        std::array<Rect2Df, 4> rowValueRects;
        int channelCount = 3;       // 3 colour channels (+ alpha handled separately)

        // ----- Layout -----
        void RecalculateLayout();
        float CornerRadius() const { return Scaled(ThemeCorners(style.cornerRadius)); }
        float Scaled(float v) const { return v * std::max(0.1f, style.uiScale); }
        bool SlidersVisible() const { return !slidersCollapsible || slidersExpanded; }
        // The HSV/HSL/RGB tab bar belongs to the channel section: shown in
        // TabBar mode while the section is (collapsible pickers: open).
        bool TabsVisible() const {
            return modeSelector == ColorPickerModeSelector::TabBar && SlidersVisible();
        }
        // Height for `width`; reserveCollapsedSliders keeps room for the
        // sliders of a collapsed PixelExact picker (PreferredHeightForWidth).
        float HeightForWidth(float width, bool reserveCollapsedSliders) const;
        // SetAutoHeight: take the height the content needs, in the layout too.
        void FitHeightToContent();
        // Height of everything below the wheel: swatches / hex, the mode tabs
        // and the channel sliders.
        float ControlsHeight() const;
        // Side of a Square / PixelExact SV area in the room given (whole pixels).
        float SquareSVSide(float roomW, float roomH) const;
        // SetSaveSpace in effect: the flag, the wheel shown, the Ring design.
        bool SaveSpaceActive() const;
        // Side of one preview swatch.
        float SwatchSide() const;
        // Save-space: how far below the circle (wheelSize across, centred in
        // innerW) the swatch / hex block ends once each of its boxes has
        // risen into the circle's bottom corners as far as keeps the ring a
        // row gap clear.
        float SaveSpaceDrop(float wheelSize, float innerW) const;

        // ----- Rendering helpers -----
        void RenderHueRing(IRenderContext* ctx);
        void RenderHueBar(IRenderContext* ctx);
        void RenderSVSquare(IRenderContext* ctx);
        void RenderHueLightnessField(IRenderContext* ctx);
        void RenderLightnessBar(IRenderContext* ctx);
        void RenderAlphaBar(IRenderContext* ctx);
        // The slider design shows the transparency bar with the alpha channel.
        bool HasAlphaBar() const {
            return wheelStyle == ColorPickerWheelStyle::HueLightnessSliders && showAlpha;
        }
        // Thick rounded bar filled with `stops`, with a round handle of
        // `handleColor` at position t (0..1) travelling inside it.
        void RenderGradientBar(IRenderContext* ctx, const Rect2Df& rect,
                               const std::vector<GradientStop>& stops,
                               float t, const Color& handleColor,
                               bool checkerUnder = false);
        float GradientBarPosition(const Rect2Df& rect, const Point2Df& p) const;
        void RenderSwatches(IRenderContext* ctx);
        void RenderScreenPickButton(IRenderContext* ctx);
        void RenderHexField(IRenderContext* ctx);
        void RenderTabs(IRenderContext* ctx);
        void RenderSlidersHeader(IRenderContext* ctx);
        void RenderChannelRow(IRenderContext* ctx, int row);
        void RenderAlphaRow(IRenderContext* ctx);
        void RenderSliderTrackAndHandle(IRenderContext* ctx, int row, float t,
                                        const std::shared_ptr<IPaintPattern>& gradient,
                                        bool checkerUnder);
        void RenderValueBox(IRenderContext* ctx, int row, bool editing,
                            const std::string& text);
        void DrawCheckerboard(IRenderContext* ctx, const Rect2Df& rect, float cell);

        // ----- Event helpers -----
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        bool HandleMouseUp(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);

        // Sets the drag target and captures the mouse, so the drag keeps
        // receiving moves and its release when the pointer leaves the picker.
        void StartDrag(DragTarget target);
        void ApplyDrag(const Point2Df& p, bool finished);
        void UpdateHueFromPoint(const Point2Df& p);

        // The selection marker of the SV area / hue x lightness field: its
        // centre (in pointer coordinates, the point that maps back to the
        // current colour) and its outer radius. The marker overhangs the area
        // at the edges, so a press is taken within MarkerGrabMargin() of the
        // area, and one on the marker grabs it (StartAreaDrag).
        Point2Df SVMarkerPoint() const;
        Point2Df HLMarkerPoint() const;
        float MarkerRadius() const { return Scaled(7.5f); }
        float MarkerGrabMargin() const { return MarkerRadius() + 1.0f; }
        bool InAreaGrabZone(const Rect2Df& area, const Point2Df& p) const;
        void StartAreaDrag(DragTarget target, const Point2Df& marker, const Point2Df& p);

        // ----- Background (Adjust) editing -----
        // Swap the working HSV state to the background colour for the duration
        // of a right-button colour edit, then commit + restore on release.
        void BeginBackgroundEdit();
        void EndBackgroundEdit();

        // ----- Hover tooltips -----
        // Explain the model choices (HSV/HSL/RGB) and the channel / hex labels
        // (H, S, V, A, L, R, G, B, Hex) when the pointer rests over them.
        void UpdateHoverTooltip(const UCEvent& event);
        std::string ModelTooltip(ColorPickerModel m) const;
        std::string ChannelTooltip(const std::string& label) const;
        void UpdateHueFromBar(const Point2Df& p);
        void UpdateSVFromPoint(const Point2Df& p);
        void UpdateHLFromPoint(const Point2Df& p);
        void UpdateLightnessFromBar(const Point2Df& p);
        void UpdateAlphaFromBar(const Point2Df& p);
        // HSL lightness of the working colour, and setting hue + lightness at
        // full HSL saturation (the two hue x lightness styles pick this way).
        float CurrentLightness() const { return val * (1.0f - sat * 0.5f); }
        void SetHueLightness(float h, float l);
        bool IsHueLightnessStyle() const {
            return wheelStyle == ColorPickerWheelStyle::HueLightnessField ||
                   wheelStyle == ColorPickerWheelStyle::HueLightnessSliders;
        }
        void UpdateSwatchHover(const Point2Df& p);           // full-surface preview

        // Value-field spinner zones (< and > arrows). Row 0..3 (3 = alpha).
        Rect2Df SpinnerDownRect(int row) const;
        Rect2Df SpinnerUpRect(int row) const;
        void StepChannel(int row, float direction);          // direction = +1/-1

        // ----- Built-in eyedropper -----
        std::string ScreenPickFilterId() const;
        void EndScreenPick(bool restoreCursor = true);
        void HandleScreenPickClick(const UCEvent& event);
        // Sample the pixel under the pointer into the live preview swatch.
        void UpdateScreenPickPreview(const UCEvent& event);

        // ----- Channel model glue -----
        // Returns the labels, current values and ranges for the active model.
        void GetChannelInfo(int row, std::string& label, float& value,
                            float& minV, float& maxV) const;
        void SetChannelValue(int row, float value);          // from slider/edit
        std::string FormatChannel(int row) const;            // display text
        std::shared_ptr<IPaintPattern> MakeChannelGradient(IRenderContext* ctx, int row) const;

        // ----- Editing -----
        // clickAt places the caret at that point; without it the whole text is
        // selected (keyboard/Tab entry).
        void BeginEdit(EditField field, const Point2Df* clickAt = nullptr);
        void CommitEdit();
        void CancelEdit();
        // The colour's code as the hex field shows it: #RRGGBBAA, #RRGGBB
        // while the alpha channel is hidden.
        std::string HexText() const;
        std::string CurrentFieldText(EditField field) const;

        // ----- Inline text editor -----
        // Caret, selection, clipboard and undo all come from the editor child;
        // what stays here is where it sits and which field it edits.
        bool EditAcceptsChar(char c) const;          // per-field character filter
        void EditMoveToNextField(bool backwards);    // Tab / Shift+Tab
        Rect2Df EditFieldRect(EditField field) const;
        Rect2Df EditTextRect(EditField field) const; // inner text area
        bool EditTextCentered(EditField field) const;
        void RenderFieldEditor(IRenderContext* ctx); // draws the editor child
        // This widget paints its own content and never its children: draws
        // one child (the editor, the design selector) at its bounds.
        void RenderChild(IRenderContext* ctx, UltraCanvasUIElement& child);

        // ----- Notification -----
        void Changed(bool finished);
        void SetFont(IRenderContext* ctx, bool muted = false) const;
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasColorPicker> CreateColorPicker(
            const std::string& identifier, float x, float y, float w, float h) {
        return std::make_shared<UltraCanvasColorPicker>(identifier, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasColorPicker> CreateColorPicker(
            const std::string& identifier, const Color& initial,
            float x = -1, float y = -1, float w = 290, float h = 470) {
        auto picker = std::make_shared<UltraCanvasColorPicker>(identifier, x, y, w, h);
        picker->SetColor(initial, false);
        picker->SetPreviousColor(initial);
        return picker;
    }

} // namespace UltraCanvas
