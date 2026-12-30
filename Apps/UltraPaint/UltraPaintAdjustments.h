// Apps/UltraPaint/UltraPaintAdjustments.h
// The stack of adjustments behind UltraPaint's Adjust panel: every
// adjustment of the filter catalogue (category "Adjust"), the tone curves,
// Tint and Colour to Alpha, each at the values the panel's controls hold, applied
// in one fixed order as one operation. The panel shows the stack and changes
// it; the window previews what Compose() returns and applies it as one undo
// step. No user interface in here, so the stack is tested on its own
// (Tests/UltraPaintAdjustStackTest.cpp).
// Version: 1.1.0 - Tint: the picture in the hue of a chosen colour, its lightness kept
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraPaintFilters.h"
#include "UltraCanvasToneCurve.h"
#include "UltraCanvasCommonTypes.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraCanvas {

// How one of the catalogue's adjustments takes part in the stack.
enum class PaintAdjustKind {
    Sliders,   // at its defaults it leaves the picture as it is: always in the stack, neutral until a value moves
    Effect,    // its defaults already change the picture (Posterize, Threshold, Solarize): it has a switch
    Toggle     // no parameters (Invert, Sepia ...): on or off
};

// Tint as the stack holds it: nothing at strength 0, shades of the one colour
// at 100, a cast over the picture's own colours between them.
struct PaintAdjustTint {
    Color colour = StartColour();
    int strength = 0;         // 0..100 %

    // What a colour picked at strength 0 raises it to: it is wanted then.
    static constexpr int PickedStrength = 50;
    // The warm orange of a photographer's filter: the colour to start with
    // where the program has none to offer.
    static Color StartColour() { return Color(236, 138, 0, 255); }
    // The colour to start with for this foreground colour: itself, opaque -
    // but StartColour() for black, white or a grey, which have no hue to tint
    // with (they would only take the picture's colours out), and black is what
    // the program starts with.
    static Color ColourFor(const Color& foreground);

    bool operator==(const PaintAdjustTint&) const = default;
};

// Colour to Alpha as the stack holds it: off until switched on.
struct PaintAdjustColourToAlpha {
    bool on = false;
    Color colour = Colors::White;
    int tolerance = 0;        // 0..255
    int softness = 32;        // 0..255
    int transparency = 100;   // 0..100 %
    bool despill = true;

    bool operator==(const PaintAdjustColourToAlpha&) const = default;
};

class PaintAdjustStack {
public:
    // The three steps that are not catalogue filters.
    static const char* CurvesId() { return "curves"; }
    static const char* TintId() { return "tint"; }
    static const char* ColourToAlphaId() { return "colour-to-alpha"; }

    PaintAdjustStack();

    // Every step's id in the order the steps are applied: first what mends
    // the picture as a whole (Auto Contrast, Equalize), then tone (Levels,
    // Brightness / Contrast, Gamma, Curves), colour (Hue / Saturation), the
    // effects, the conversions (Desaturate, Sepia, Invert), any adjustment
    // the catalogue gains later, Tint - after those, so that a greyed or
    // inverted picture still takes the colour that was picked - and Colour to
    // Alpha last, on the result.
    const std::vector<std::string>& Order() const { return order; }

    // A catalogue step: nullptr for an id that is none (the curves, Tint,
    // Colour to Alpha, an unknown id).
    const PaintFilter* FilterOf(const std::string& id) const;
    static PaintAdjustKind KindOf(const PaintFilter& filter);

    // A catalogue step's values, one per parameter of its filter, and its
    // switch (an Effect's or a Toggle's; a Sliders step is always on).
    float Value(const std::string& id, size_t param) const;
    void SetValue(const std::string& id, size_t param, float value);   // clamped to the parameter's range
    bool IsOn(const std::string& id) const;
    void SetOn(const std::string& id, bool on);

    ToneCurveSet curves;
    PaintAdjustTint tint;
    PaintAdjustColourToAlpha colourToAlpha;

    // That step changes nothing as it stands.
    bool IsNeutral(const std::string& id) const;
    bool IsNeutral() const;
    // The steps that change something, in the order they are applied.
    std::vector<std::string> ChangedSteps() const;
    void Reset(const std::string& id);
    void Reset();

#ifdef HAS_LIBVIPS
    using Op = std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>;
    // Every changed step, in order, as one operation on a 4-band sRGB image;
    // null when the stack is neutral. It holds copies: the stack may change
    // or go while the operation is still in use.
    Op Compose() const;
#endif

private:
    struct Step {
        std::string id;
        const PaintFilter* filter = nullptr;   // in the catalogue, which lives as long as the program
        std::vector<float> values;
        bool on = false;
    };
    Step* Find(const std::string& id);
    const Step* Find(const std::string& id) const;

    std::vector<Step> steps;
    std::vector<std::string> order;
};

} // namespace UltraCanvas
