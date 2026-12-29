// Apps/UltraPaint/UltraPaintAdjustments.cpp
// The stack of adjustments behind the Adjust panel. See UltraPaintAdjustments.h.
// Version: 1.1.0 - Tint
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraPaintAdjustments.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace UltraCanvas {

namespace {

// The order the known steps are applied in; an adjustment the catalogue
// gains later goes after these and before Tint and Colour to Alpha.
const char* const kKnownOrder[] = {
    "auto-contrast", "equalize",
    "levels", "brightness-contrast", "gamma", "curves",
    "hue-saturation",
    "posterize", "threshold", "solarize",
    "desaturate", "sepia", "invert",
};

bool Same(float a, float b) { return std::fabs(a - b) < 1e-4f; }

} // namespace

Color PaintAdjustTint::ColourFor(const Color& foreground) {
    // Less than this between its strongest and its weakest channel and a
    // colour reads as a grey.
    constexpr int kLeastColour = 16;
    const int most = std::max({ foreground.r, foreground.g, foreground.b });
    const int least = std::min({ foreground.r, foreground.g, foreground.b });
    if (most - least < kLeastColour) return StartColour();
    return Color(foreground.r, foreground.g, foreground.b, 255);
}

PaintAdjustKind PaintAdjustStack::KindOf(const PaintFilter& filter) {
    if (!filter.HasParams()) return PaintAdjustKind::Toggle;
    // The three whose default values are not "nothing happens": four levels
    // of posterizing, a threshold or a solarizing at 128.
    if (filter.id == "posterize" || filter.id == "threshold" || filter.id == "solarize") return PaintAdjustKind::Effect;
    return PaintAdjustKind::Sliders;
}

PaintAdjustStack::PaintAdjustStack() {
    std::vector<const PaintFilter*> adjustments;
    for (const PaintFilter& f : PaintFilterCatalogue())
        if (f.category == "Adjust") adjustments.push_back(&f);
    auto take = [&](const std::string& id) {
        if (id == CurvesId()) { order.push_back(id); return; }
        auto it = std::find_if(adjustments.begin(), adjustments.end(), [&](const PaintFilter* f) { return f->id == id; });
        if (it == adjustments.end()) return;
        Step step;
        step.id = id;
        step.filter = *it;
        for (const PaintFilterParam& p : (*it)->params) step.values.push_back(p.value);
        steps.push_back(std::move(step));
        order.push_back(id);
        adjustments.erase(it);
    };
    for (const char* id : kKnownOrder) take(id);
    while (!adjustments.empty()) take(std::string(adjustments.front()->id));
    order.push_back(TintId());
    order.push_back(ColourToAlphaId());
}

PaintAdjustStack::Step* PaintAdjustStack::Find(const std::string& id) {
    for (Step& s : steps) if (s.id == id) return &s;
    return nullptr;
}

const PaintAdjustStack::Step* PaintAdjustStack::Find(const std::string& id) const {
    for (const Step& s : steps) if (s.id == id) return &s;
    return nullptr;
}

const PaintFilter* PaintAdjustStack::FilterOf(const std::string& id) const {
    const Step* s = Find(id);
    return s ? s->filter : nullptr;
}

float PaintAdjustStack::Value(const std::string& id, size_t param) const {
    const Step* s = Find(id);
    return s && param < s->values.size() ? s->values[param] : 0.0f;
}

void PaintAdjustStack::SetValue(const std::string& id, size_t param, float value) {
    Step* s = Find(id);
    if (!s || param >= s->values.size()) return;
    const PaintFilterParam& p = s->filter->params[param];
    s->values[param] = std::clamp(value, p.minValue, p.maxValue);
}

bool PaintAdjustStack::IsOn(const std::string& id) const {
    const Step* s = Find(id);
    if (!s) return false;
    return KindOf(*s->filter) == PaintAdjustKind::Sliders ? true : s->on;
}

void PaintAdjustStack::SetOn(const std::string& id, bool on) {
    if (Step* s = Find(id)) s->on = on;
}

bool PaintAdjustStack::IsNeutral(const std::string& id) const {
    if (id == CurvesId()) return curves.IsIdentity();
    if (id == TintId()) return tint.strength <= 0;
    if (id == ColourToAlphaId()) return !colourToAlpha.on || colourToAlpha.transparency <= 0;
    const Step* s = Find(id);
    if (!s) return true;
    if (KindOf(*s->filter) != PaintAdjustKind::Sliders) return !s->on;
    for (size_t i = 0; i < s->values.size(); ++i)
        if (!Same(s->values[i], s->filter->params[i].value)) return false;
    return true;
}

bool PaintAdjustStack::IsNeutral() const {
    for (const std::string& id : order) if (!IsNeutral(id)) return false;
    return true;
}

std::vector<std::string> PaintAdjustStack::ChangedSteps() const {
    std::vector<std::string> changed;
    for (const std::string& id : order) if (!IsNeutral(id)) changed.push_back(id);
    return changed;
}

void PaintAdjustStack::Reset(const std::string& id) {
    if (id == CurvesId()) { curves.Reset(); return; }
    if (id == TintId()) { tint.strength = 0; return; }   // the colour the user picked stays
    if (id == ColourToAlphaId()) {
        // Off, with the values a first use starts from - but the colour the user picked stays.
        const Color keep = colourToAlpha.colour;
        colourToAlpha = PaintAdjustColourToAlpha();
        colourToAlpha.colour = keep;
        return;
    }
    Step* s = Find(id);
    if (!s) return;
    for (size_t i = 0; i < s->values.size(); ++i) s->values[i] = s->filter->params[i].value;
    s->on = false;
}

void PaintAdjustStack::Reset() {
    for (const std::string& id : order) Reset(id);
}

#ifdef HAS_LIBVIPS
PaintAdjustStack::Op PaintAdjustStack::Compose() const {
    std::vector<Op> ops;
    for (const std::string& id : order) {
        if (IsNeutral(id)) continue;
        if (id == CurvesId()) {
            const ToneCurveSet set = curves;
            ops.push_back([set](const PixelFX::PFXImage& img) -> PixelFX::PFXImage {
                const std::array<std::array<uint8_t, 256>, 3> luts = set.BuildChannelLuts();
                std::vector<std::vector<uint8_t>> tables;
                for (const auto& l : luts) tables.emplace_back(l.begin(), l.end());
                return PaintFilterOnRGB(img, [&](const PixelFX::PFXImage& rgb) { return PixelFX::Colour::MapLut(rgb, tables); });
            });
        } else if (id == TintId()) {
            const PaintAdjustTint p = tint;
            ops.push_back([p](const PixelFX::PFXImage& img) -> PixelFX::PFXImage {
                return PixelFX::Colour::Tint(img,
                        { static_cast<double>(p.colour.r), static_cast<double>(p.colour.g), static_cast<double>(p.colour.b) },
                        p.strength / 100.0);
            });
        } else if (id == ColourToAlphaId()) {
            const PaintAdjustColourToAlpha p = colourToAlpha;
            ops.push_back([p](const PixelFX::PFXImage& img) -> PixelFX::PFXImage {
                return PixelFX::Colour::ColourToAlpha(img,
                        { static_cast<double>(p.colour.r), static_cast<double>(p.colour.g), static_cast<double>(p.colour.b) },
                        p.tolerance, p.softness, p.transparency / 100.0, p.despill);
            });
        } else if (const Step* s = Find(id)) {
            if (!s->filter->apply) continue;
            auto apply = s->filter->apply;
            const std::vector<float> values = s->values;
            ops.push_back([apply, values](const PixelFX::PFXImage& img) { return apply(img, values); });
        }
    }
    if (ops.empty()) return nullptr;
    return [ops](const PixelFX::PFXImage& img) -> PixelFX::PFXImage {
        PixelFX::PFXImage out = img;
        for (const Op& op : ops) out = op(out);
        return out;
    };
}
#endif

} // namespace UltraCanvas
