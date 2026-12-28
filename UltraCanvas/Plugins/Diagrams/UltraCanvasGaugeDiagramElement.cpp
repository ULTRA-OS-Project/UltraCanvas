// Plugins/Diagrams/UltraCanvasGaugeDiagramElement.cpp
// Implementation of comprehensive gauge element with 17 visual modes
// Version: 2.15.0 - the clock's designs (RenderClockDesign; the drawing in UltraCanvasGaugeClockDesigns.cpp),
//                  its seconds on or off, a compact Classic; the clock looks at the time five times a
//                  second and is drawn when it has changed
// Version: 2.14.0 - the dark look: ApplyTheme, Look / Own on the greys and the colour fields
// Version: 2.13.0 - LinearBar's track takes SetTrackColor (it was a fixed light grey)
// Version: 2.12.0 - SetRingCompact / SetRingValueText: CircularRing as a small inline marker (the ring
//                  fills the element, no padding or minimum radius; the centre value can be left out)
// Version: 2.11.0 - the analog clock's hands, ticks, rim and numbers in settable colours
// Version: 2.10.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
// V2.10.0 changelog: LinearBar low-value fixes and warnings:
//   - The fill pill keeps the bar's full corner radius at every value: it
//     starts as a full-radius circle just above the minimum and grows
//     lengthwise from there. Previously the radius was clamped to the fill
//     length, so values below ~10% rendered as a squashed sliver and the
//     full circle only appeared once the fill length reached the bar height.
//   - At the exact minimum nothing is drawn; with the new
//     SetShowZeroValueWarning option a circle in the warning colour (default
//     red) marks the empty gauge instead.
//   - New SetLowLevelWarning + SetLowLevelLimit options: while the value is
//     at or below the limit the fill turns to the warning colour and blinks
//     (500ms phase). SetWarningColor customizes the colour of both warnings.
// V2.9.1 changelog: Round-gauge (CircularRing) fixes:
//   - Ring radius reduced by 5% (applied after the size clamp, so even
//     clamp-limited gauges like the playground ring shrink).
//   - Rounded segment caps no longer spill outside their segment slot: arc
//     endpoints are inset by the cap overhang (thickness/2 + border), so
//     chunky SegmentedRing segments and rounded Blocks stop overlapping
//     their neighbours at large thickness / high segment counts.
// V2.9.0 changelog: Round-gauge (CircularRing) enhancements:
//   - Configurable ring start/null angle (SetRingStartAngleDeg) so the zero
//     position can sit anywhere (e.g. the bottom of the circle); the indicator
//     still fills a full 360° clockwise from there.
//   - Value-driven indicator colour bands (SetRingValueColorBands): green when
//     high, fading through yellow then orange to red when low.
//   - Dots indicator style now draws a small border around each dot.
//   - CircularRing reclaims the dial-mode top/bottom padding (it has no external
//     tick labels), letting the ring roughly double in compact cards.
// V2.7.1 changelog: Fixed CircularRing (round gauge) sizing — the value is drawn
//   in the centre of the ring, so the layout no longer reserves a value/unit zone
//   below it (and trims tick clearance), letting the ring grow to fill its card
//   (~2x larger). The centre value text now scales to the inner ring diameter and
//   shrinks to fit, so it never spills outside the ring on small gauges.
// V2.7.0 changelog: Round-gauge (CircularRing) style system for the new "Round
//   Gauges" demo tab. Adds configurable ring thickness, indicator style
//   (SolidArc / Segmented / Dashed), segment shape (Bars / Dots / Blocks),
//   liquid disc fill (NoFill / StraightLevel / WavedLevel) and a track colour.
//   RenderCircularRing rewritten around DrawRingTrackAndValue + DrawRingLiquidFill.
// V2.6.3 changelog: Speedometer value display normalized to match other cards
//   - Removed the dark LCD box + "0" inside the disc.
//   - Value + unit now render below the disc in the standard card style
//     (large grey number + small unit), like Sales/Wind cards.
// V2.6.2 changelog: Speedometer display tweaks per design request
//   - Tick numeric labels smaller (font 12→10).
//   - LCD value box moved lower (0.46→0.58 radius) so it sits below the disc.
//   - Odometer "km:" strip removed entirely.
// V2.6.1 changelog: Speedometer dark-look refinements (Option B)
//   - Removed sub-dial from the Speedometer disc (shared DrawSubDial is a light
//     180° semicircle that reads poorly on black; other modes still use it).
//   - Brighter near-white amber ticks at top, deeper orange toward bottom.
//   - Numeric labels pulled inward (radius-32) + smaller font (12) to stop the
//     120/160 (top) and 0/240 (bottom) labels from crowding.
//   - LCD value box nudged lower (0.40→0.46 radius) to clear the 0/240 labels.
// V2.6.0 changelog: Speedometer dark automotive redesign (Option A)
//   - RenderSpeedometer fully rewritten as a self-contained DARK disc that floats
//     inside the existing LIGHT card (card bgColor/textColor untouched).
//   - Glossy black bezel via 3 concentric solid discs + top rim highlight.
//   - Graduated tick marks: per-tick color interpolated by vertical position
//     (bright amber/white at top, deep orange toward 0/240) — mimics the
//     reference photo's warm gradient without needing gradient primitives.
//   - White numeric labels moved INSIDE the tick ring.
//   - Tapered orange needle (quad with short back-tail) + orange glow underlay,
//     white-ringed center hub.
//   - Dark LCD value box with bold orange digits + odometer strip ("km: ...")
//     placed in the lower disc, replacing the old below-card value/unit text.
//   - Inner sub-dial (MPH/RPM) recentred (offsetYRatio -0.06) and slightly larger.
//   - Uses only primitives already proven in this file (FillCircle, Fill/Draw-
//     RoundedRectangle, strokes, triangles); no header/registry changes.
// V2.5.2 changelog: Speed gauge size fix
//   - Realization: the Speedometer gauge was being made TOO SMALL by aggressive
//     tickLabelClearance (50). Wind Direction (Compass) uses only 36 and looks great
//     with proper size. Reverted Speedometer to base clearance (20) so the gauge
//     uses the full available space, like Wind Direction does.
//   - Title is still pushed up via kPaddingTop=32 from V2.5.1, providing
//     breathing room from the card top.
// V2.5.1 changelog: Speed card breathing room (kPaddingTop 26->32, clearance arch fix)
// V2.5.0 changelog: RADICAL sub-dial redesign — text moved OUTSIDE the circle
// V2.4 changelog: Fixed 6 residual visual problems:
//   1) Speed sub-dial overlap with tick "30" - reduced sub-dial size and repositioned
//   2,4,7) Title overlap with tick labels - added extraTopClearance for tick label modes
//   3) Sales range labels overlap with tick numbers - moved range labels inward + smaller font
//   5) Stopwatch sub-dial numbers cluttered - simplified to only 0 and 30 at extremes
//   6) Stopwatch digital readout crossed by needle - moved readout above the gauge proper
//   8) Ring 75/% overlap - max separation: value at -14, unit at +28 with bigger gap
// V2.3 changelog: Fixed 5 residual visual problems (tick labels invading title,
// value/unit overlap in circular gauges, Stopwatch sub-dial empty, Ring value/% overlap,
// LED Display title cut off).

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasApplication.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <ctime>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace UltraCanvas {

// =============================================================================
// LAYOUT CONSTANTS (V2.1: tuned for proper title/value/unit spacing)
// =============================================================================

namespace {
    constexpr float kTitleHeight   = 30.0f;   // V2.3: Increased from 22 to clear tick labels invading from top
    constexpr float kValueHeight   = 28.0f;   // V2.3: Slightly increased
    constexpr float kUnitHeight    = 18.0f;
    constexpr float kValueUnitGap  = 14.0f;   // V2.3: Increased from 4 to give real separation
    constexpr float kPaddingSide   = 12.0f;
    constexpr float kPaddingTop    = 32.0f;
    constexpr float kTitleRaise    = 34.0f;   // V2.8: title raised a further 12px (was 22) to free room for the larger gauge
    constexpr float kPaddingBottom = 22.0f;
    constexpr float kGaugeScale    = 1.30f;   // V2.8: enlarge round example gauges by 30%
    constexpr float kRingShrink    = 0.95f;   // V2.9.1: round (CircularRing) gauges 5% smaller
    constexpr float kClockTitle    = 24.0f;   // a clock design's title, over the clock
    constexpr float kClockMargin   = 2.0f;    // around a clock design that fills its element
    constexpr uint32_t kClockLookMs = 200;    // how late a second hand can be

    std::tm LocalNow() {
        const std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        return local;
    }
}

// =============================================================================
// CONSTRUCTOR
// =============================================================================

UltraCanvasGaugeDiagramElement::UltraCanvasGaugeDiagramElement(
    const std::string& id, float x, float y, float width, float height)
    : UltraCanvasUIElement(id, x, y,width, height) {
    ApplyThemeIfFollowing();
}

void UltraCanvasGaugeDiagramElement::ApplyTheme(const UltraCanvasTheme& theme) {
    darkLook = theme.dark;
    RequestRedraw();
}

UltraCanvasGaugeDiagramElement::~UltraCanvasGaugeDiagramElement() {
    StopwatchStop();
    auto app = UltraCanvasApplication::GetInstance();

    if (clockTimerId) {
        app->StopTimer(clockTimerId);
        clockTimerId = 0;
    }
    if (warningBlinkTimerId) {
        app->StopTimer(warningBlinkTimerId);
        warningBlinkTimerId = 0;
    }
    if (indeterminateTimerId) {
        app->StopTimer(indeterminateTimerId);
        indeterminateTimerId = 0;
    }
}

// =============================================================================
// PUBLIC SETTERS
// =============================================================================

void UltraCanvasGaugeDiagramElement::SetMode(GaugeMode m) {
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        // Stop stopwatch timer if leaving Stopwatch mode
        if (mode == GaugeMode::Stopwatch && m != GaugeMode::Stopwatch && stopwatchTimerId) {
            app->StopTimer(stopwatchTimerId);
            stopwatchTimerId = 0;
        }
    }
    // Reset stopwatch state when entering Stopwatch mode
    if (m == GaugeMode::Stopwatch) {
        stopwatchRunning = false;
        stopwatchAccumulated = 0.0f;
    }
    mode = m;
    if (m == GaugeMode::Speedometer || m == GaugeMode::Stopwatch) {
        arcStartDeg = 135.0;
        arcEndDeg = 405.0;
    } else if (m == GaugeMode::Semicircular) {
        arcStartDeg = 180.0;
        arcEndDeg = 360.0;
    } else if (m == GaugeMode::Quadrant) {
        arcStartDeg = 180.0;
        arcEndDeg = 270.0;
    } else if (m == GaugeMode::Compass) {
        arcStartDeg = 0.0;
        arcEndDeg = 360.0;
    }
    // Start/stop the 1-second redraw timer for live displays.
    UpdateClockTimer();
    UpdateWarningBlinkTimer();
    // Leaving LinearBar leaves the only mode that can be indeterminate, so
    // the slide timer goes with it.
    UpdateIndeterminateTimer();
    RequestRedraw();
}

// Starts the live displays' timer when one is active (AnalogClock, or Digital
// in clock mode) and stops it otherwise. It looks at the time more often than
// once a second, so the second hand moves with the second and not up to one
// late, and redraws only when what shows has changed.
void UltraCanvasGaugeDiagramElement::UpdateClockTimer() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    bool needTimer = (mode == GaugeMode::AnalogClock) ||
                     (mode == GaugeMode::Digital && digitalClock);
    if (needTimer && !clockTimerId) {
        clockTimerId = app->StartTimer(kClockLookMs, true, [this](TimerId) {
            if (!IsVisible()) return;
            const bool seconds = clockSeconds && (mode == GaugeMode::Digital || HasGaugeClockSeconds(clockDesign));
            const long long stamp = static_cast<long long>(std::time(nullptr)) / (seconds ? 1 : 60);
            if (stamp == clockDrawnAt) return;
            clockDrawnAt = stamp;
            RequestRedraw();
        });
    } else if (!needTimer && clockTimerId) {
        app->StopTimer(clockTimerId);
        clockTimerId = 0;
    }
}

// Runs the blink timer only while the low-level warning is actually showing
// (LinearBar mode, warning enabled, value at or below the limit). When it
// stops, the phase resets to "shown" so the bar renders solid again.
void UltraCanvasGaugeDiagramElement::UpdateWarningBlinkTimer() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    bool needTimer = (mode == GaugeMode::LinearBar) && lowLevelWarning &&
                     currentValue <= lowLevelLimit;
    if (needTimer && !warningBlinkTimerId) {
        warningBlinkOn = true;
        warningBlinkTimerId = app->StartTimer(500, true, [this](TimerId) {
            warningBlinkOn = !warningBlinkOn;
            if (IsVisible()) RequestRedraw();
        });
    } else if (!needTimer && warningBlinkTimerId) {
        app->StopTimer(warningBlinkTimerId);
        warningBlinkTimerId = 0;
        warningBlinkOn = true;
    }
}

// Runs the slide timer only while a LinearBar is actually indeterminate. When
// it stops, the block returns to the left so the next busy spell starts from
// the beginning rather than wherever the last one was interrupted.
void UltraCanvasGaugeDiagramElement::UpdateIndeterminateTimer() {
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    const bool needTimer = (mode == GaugeMode::LinearBar) && indeterminate;
    if (needTimer && !indeterminateTimerId) {
        // ~16 fps: enough for the eye to read it as movement, little enough
        // that a bar nobody is watching costs almost nothing.
        indeterminateTimerId = app->StartTimer(60, true, [this](TimerId) {
            indeterminateOffset += 0.04f;
            if (indeterminateOffset > 1.0f) indeterminateOffset -= 1.0f;
            if (IsVisible()) RequestRedraw();
        });
    } else if (!needTimer && indeterminateTimerId) {
        app->StopTimer(indeterminateTimerId);
        indeterminateTimerId = 0;
        indeterminateOffset = 0.0f;
    }
}

void UltraCanvasGaugeDiagramElement::SetIndeterminate(bool on) {
    if (indeterminate == on) return;
    indeterminate = on;
    UpdateIndeterminateTimer();
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetValue(double val) {
    requestedValue = val;
    ReclampValue();
}

void UltraCanvasGaugeDiagramElement::ReclampValue() {
    // The value asked for, inside the range as it is now. Clamping only at
    // SetValue made the result depend on call order: SetValue(150) before
    // SetMaxValue(200) showed 100, and a range shrunk under the value left it
    // outside, drawn past the end of the track.
    const double lo = std::min(minValue, maxValue), hi = std::max(minValue, maxValue);
    double clamped = std::max(lo, std::min(hi, requestedValue));
    if (std::abs(clamped - currentValue) < 0.0001) return;
    currentValue = clamped;
    if (onGaugeValueChange) onGaugeValueChange(currentValue);
    UpdateWarningBlinkTimer();
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::StopwatchStart() {
    if (stopwatchRunning || mode != GaugeMode::Stopwatch) return;
    stopwatchRunning = true;
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        stopwatchTimerId = app->StartTimer(16, true, [this](TimerId) {
            if (!stopwatchRunning) return;
            stopwatchAccumulated += 0.016f;
            SetValue(stopwatchAccumulated);
            if (IsVisible()) RequestRedraw();
        });
    }
}

void UltraCanvasGaugeDiagramElement::StopwatchStop() {
    stopwatchRunning = false;
    if (stopwatchTimerId) {
        if (auto* app = UltraCanvasApplication::GetInstance()) {
            app->StopTimer(stopwatchTimerId);
            stopwatchTimerId = 0;
        }
    }
}

void UltraCanvasGaugeDiagramElement::StopwatchReset() {
    StopwatchStop();
    stopwatchAccumulated = 0.0f;
    SetValue(0.0);
}

void UltraCanvasGaugeDiagramElement::SetMinValue(double v) { minValue = v; ReclampValue(); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetMaxValue(double v) { maxValue = v; ReclampValue(); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetTitle(const std::string& t) { title = t; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetUnit(const std::string& u) { unit = u; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetNeedleStyle(GaugeNeedleStyle s) { needleStyle = s; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetTickPosition(GaugeTickPosition p) { tickPos = p; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetOrientation(GaugeOrientation o) { orientation = o; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetBatteryStyle(GaugeBatteryStyle s) { batteryStyle = s; RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::SetRingCompact(bool compact) {
    ringCompact = compact;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetRingValueText(bool show) {
    ringValueText = show;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetRingThickness(float t) { ringThickness = std::max(1.0f, t); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingStyle(GaugeRingStyle s) { ringStyle = s; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingSegmentStyle(GaugeRingSegmentStyle s) { ringSegmentStyle = s; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingSegmentCount(int count) { ringSegmentCount = std::max(4, count); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingSegmentRounded(bool rounded) { ringSegmentRounded = rounded; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingBorder(bool enabled) { ringBorder = enabled; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingBorderColor(const Color& c) { ringBorderColor = c; coloursByHand |= ByHandRingBorder; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetFillStyle(GaugeFillStyle s) { fillStyle = s; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetTrackColor(const Color& c) { trackColor = c; coloursByHand |= ByHandTrack; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingFaded(bool faded) { ringFaded = faded; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetFillFaded(bool faded) { fillFaded = faded; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingGradientColors(const std::vector<Color>& colors) {
    ringGradientColors = colors;
    if (ringGradientColors.size() > 100) ringGradientColors.resize(100);  // cap at 100 stops
    RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetRingCenterContent(GaugeRingCenterContent c) { ringCenterContent = c; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingCenterLabel(const std::string& label) { ringCenterLabel = label; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingCenterIcon(GaugeRingIcon icon) { ringCenterIcon = icon; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingStartAngleDeg(float deg) { ringStartAngleDeg = deg; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetRingValueColorBands(bool enabled) { ringValueColorBands = enabled; RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::SetArcAngles(double startDeg, double endDeg) {
    arcStartDeg = startDeg;
    arcEndDeg = endDeg;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetGaugeColor(const Color& c) { gaugeColor = c; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetBackgroundColor(const Color& c) { bgColor = c; coloursByHand |= ByHandBackground; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetTextColor(const Color& c) { textColor = c; coloursByHand |= ByHandText; RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::AddRange(const GaugeRangeSegment& range) {
    ranges.push_back(range); RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockHandColor(const Color& c) {
    clockHandColor = c;
    clockMinuteHandColor = c;
    coloursByHand |= ByHandClockHand;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockTickColor(const Color& c) {
    clockTickColor = c;
    clockRimColor = c;
    clockLabelColor = c;
    coloursByHand |= ByHandClockTick;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockDesign(GaugeClockDesign design) {
    clockDesign = design;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockSeconds(bool show) {
    clockSeconds = show;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockHours(GaugeClockHours hours) {
    clockHours = hours;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::SetClockCompact(bool compact) {
    clockCompact = compact;
    RequestRedraw();
}

void UltraCanvasGaugeDiagramElement::ClearRanges() { ranges.clear(); RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::AddThreshold(const GaugeThreshold& t) {
    thresholds.push_back(t); RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::ClearThresholds() { thresholds.clear(); RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::AddExternalPointer(const GaugeExternalPointer& p) {
    externalPointers.push_back(p); RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::ClearExternalPointers() { externalPointers.clear(); RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::SetSubDial(const GaugeSubDial& sub) { subDial = sub; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetSubDialValue(double val) {
    subDial.currentValue = std::max(subDial.minValue, std::min(subDial.maxValue, val));
    RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetSubDialEnabled(bool en) { subDial.enabled = en; RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::SetDecimalPlaces(int places) { decimalPlaces = std::max(0, places); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetShowGlow(bool glow) { showGlow = glow; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetShowBolt(bool show) { showBolt = show; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetShowLabels(bool show) { showLabels = show; RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetDigitalClock(bool en) { digitalClock = en; UpdateClockTimer(); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetDigitalFontFamily(const std::string& family) {
    digitalFontFamily = family.empty() ? "Sans" : family; RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetMajorTickCount(int count) { majorTickCount = std::max(1, count); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetMinorTickCount(int count) { minorTickCount = std::max(0, count); RequestRedraw(); }
void UltraCanvasGaugeDiagramElement::SetSegmentCount(int count) { segmentCount = std::max(2, count); RequestRedraw(); }

void UltraCanvasGaugeDiagramElement::SetShowZeroValueWarning(bool enabled) {
    showZeroValueWarning = enabled;
    RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetLowLevelWarning(bool enabled) {
    lowLevelWarning = enabled;
    UpdateWarningBlinkTimer();
    RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetLowLevelLimit(double limit) {
    lowLevelLimit = limit;
    UpdateWarningBlinkTimer();
    RequestRedraw();
}
void UltraCanvasGaugeDiagramElement::SetWarningColor(const Color& c) {
    warningColor = c;
    RequestRedraw();
}

// =============================================================================
// HELPER METHODS
// =============================================================================

double UltraCanvasGaugeDiagramElement::ValueToAngle(double val) const {
    double range = maxValue - minValue;
    if (std::abs(range) < 1e-10) return arcStartDeg;
    double ratio = (val - minValue) / range;
    return arcStartDeg + ratio * (arcEndDeg - arcStartDeg);
}

double UltraCanvasGaugeDiagramElement::ValueToRatio(double val) const {
    double range = maxValue - minValue;
    if (std::abs(range) < 1e-10) return 0.0;
    // A range, a pointer or a threshold outside min..max sits at the end of
    // the scale rather than past it.
    return std::max(0.0, std::min(1.0, (val - minValue) / range));
}

Point2Df UltraCanvasGaugeDiagramElement::AngleToPoint(
    double angleDeg, double radius, const Point2Df& center) const {
    double rad = angleDeg * M_PI / 180.0;
    return Point2Df(
        static_cast<float>(center.x + radius * std::cos(rad)),
        static_cast<float>(center.y + radius * std::sin(rad)));
}

// V2.1 FIX: Center now accounts for title at top + value/unit at bottom
// V2.3 FIX: Include kValueUnitGap in bottomSpace so gauge moves up enough
// V2.5.1 FIX: Also subtract tickLabelClearance from the available height so the
//             center shifts DOWN proportionally, keeping the gauge visually centered
//             in the actually-available space (between title-zone and value-zone).
Point2Df UltraCanvasGaugeDiagramElement::GetGaugeCenter() const {
    const auto b = GetLocalBounds();
    // A compact ring (SetRingCompact) and a compact clock (SetClockCompact)
    // sit in the middle of the element.
    if ((mode == GaugeMode::CircularRing && ringCompact) || (mode == GaugeMode::AnalogClock && clockCompact))
        return Point2Df(static_cast<float>(b.x) + static_cast<float>(b.width) / 2.0f,
                        static_cast<float>(b.y) + static_cast<float>(b.height) / 2.0f);
    float titleSpace = title.empty() ? 0.0f : kTitleHeight;
    // V2.7.1: CircularRing draws the value in the centre of the ring, not in a
    // separate zone below it, so it must not reserve bottomSpace — doing so was
    // shrinking the ring (height-limited) and pushing the value text out of it.
    float bottomSpace = (mode == GaugeMode::CircularRing)
        ? 0.0f
        : kValueHeight + (unit.empty() ? 0.0f : (kUnitHeight + kValueUnitGap));
    // V2.5.1: Match the clearance used in GetGaugeRadius so center is consistent
    // V2.5.2: Speedometer back to base clearance — was being made too small.
    //         Compass uses 36 and looks great with proper size, so Speedometer
    //         (similar geometry) should also stay at base 20.
    float tickLabelClearance = 0.0f;
    if (mode == GaugeMode::Semicircular || mode == GaugeMode::Compass) {
        tickLabelClearance = 36.0f;
    } else if (mode == GaugeMode::CircularRing) {
        tickLabelClearance = 8.0f;  // V2.7.1: keep consistent with GetGaugeRadius
    }
    // V2.9: CircularRing has no external tick labels, so it needs far less top/
    // bottom breathing than the dial modes (kPaddingTop=32 exists to clear the
    // tick numbers the dials draw above the arc). Reclaiming it lets the ring
    // roughly double in the compact showcase cards.
    float padTop    = (mode == GaugeMode::CircularRing) ? 12.0f : kPaddingTop;
    float padBottom = (mode == GaugeMode::CircularRing) ? 10.0f : kPaddingBottom;
    float availH = static_cast<float>(b.height) - titleSpace - bottomSpace
                   - padTop - padBottom - tickLabelClearance;
    // Center the gauge in the available (clearance-adjusted) space, with the clearance
    // half going to the TOP (between title and arc) — this is the side that needs the gap
    float cy = static_cast<float>(b.y) + padTop + titleSpace
               + tickLabelClearance + availH / 2.0f;
    return Point2Df(static_cast<float>(b.x + b.width / 2), cy);
}

// V2.1 FIX: Radius is based on AVAILABLE space (excluding title/value/unit zones)
// V2.3 FIX: Include kValueUnitGap in bottomSpace + bigger safety margin for tick labels
// V2.4 FIX: Per-mode extra clearance for modes with external tick labels — they extend
//           outward from the radius by ~18px, so we need to shrink radius accordingly
float UltraCanvasGaugeDiagramElement::GetGaugeRadius() const {
    const auto b = GetLocalBounds();
    // A compact ring fills the element: half the shorter side, less half the
    // stroke, the outline a SegmentedRing draws round it, and a pixel for
    // the antialiasing - so nothing is drawn past the element's edge.
    if (mode == GaugeMode::CircularRing && ringCompact) {
        const float outline = ringBorder ? std::max(1.5f, ringThickness * 0.16f) : 0.0f;
        const float half = static_cast<float>(std::min(b.width, b.height)) / 2.0f;
        return std::max(1.0f, half - ringThickness / 2.0f - outline - 1.0f);
    }
    // A compact clock's face, whose ground reaches 4 px past the dial.
    if (mode == GaugeMode::AnalogClock && clockCompact) {
        return std::max(1.0f, static_cast<float>(std::min(b.width, b.height)) / 2.0f - 4.0f);
    }
    float titleSpace = title.empty() ? 0.0f : kTitleHeight;
    // V2.7.1: CircularRing centres its value inside the ring, so it reserves no
    // bottom value/unit zone — this lets the ring grow to fill the card.
    float bottomSpace = (mode == GaugeMode::CircularRing)
        ? 0.0f
        : kValueHeight + (unit.empty() ? 0.0f : (kUnitHeight + kValueUnitGap));

    // V2.4: Modes that draw tick labels OUTSIDE the arc need extra room
    // V2.4.1: Added Speedometer — its tick labels (120, 150) at the top of the
    //         270° arc were invading the title zone above
    // V2.5.2: Speedometer back to base clearance — was being made too small.
    //         Wind Direction (Compass) uses only 36 and looks great, Speedometer
    //         was using 50 which made the gauge significantly smaller. Title
    //         breathing room is provided by kPaddingTop=32, not by shrinking the gauge.
    float tickLabelClearance = 20.0f;  // base safety
    if (mode == GaugeMode::Semicircular || mode == GaugeMode::Compass) {
        tickLabelClearance = 36.0f;  // labels at radius+18 stick out further
    } else if (mode == GaugeMode::CircularRing) {
        tickLabelClearance = 8.0f;   // V2.7.1: no external labels, only short radial bars
    }

    // V2.9: CircularRing reclaims the dial top/bottom padding (see GetGaugeCenter)
    // and needs only stroke-overhang room on the sides, not the dials' 40px tick-
    // label allowance — so the ring fills the card.
    float padTop    = (mode == GaugeMode::CircularRing) ? 12.0f : kPaddingTop;
    float padBottom = (mode == GaugeMode::CircularRing) ? 10.0f : kPaddingBottom;
    float sideExtra = (mode == GaugeMode::CircularRing) ? 18.0f : 40.0f;
    float availH = static_cast<float>(b.height) - titleSpace - bottomSpace
                   - padTop - padBottom - tickLabelClearance;
    float availW = static_cast<float>(b.width) - 2.0f * kPaddingSide - sideExtra;
    float r = std::min(availW, availH) / 2.0f;

    // V2.8: Enlarge every round example gauge by 30%. The previous size left the
    // segmented-ring centre content (battery icon / "Battery" label) sitting too
    // close to the outer ring, so it overlapped the bottom segments. A bigger ring
    // gives the centred value + icon/label real breathing room inside the circle.
    r *= kGaugeScale;
    // Clamp so the enlarged gauge can grow into the reserved margins but never
    // spills past the card's padding box (width or the title-adjusted height).
    float hardMaxR = std::min(
        (static_cast<float>(b.width)  - 2.0f * kPaddingSide) / 2.0f,
        (static_cast<float>(b.height) - padTop - padBottom - titleSpace) / 2.0f);
    r = std::min(r, hardMaxR);
    // V2.9.1: round gauges 5% smaller — after the clamp, so gauges whose size
    // is limited by hardMaxR (e.g. the playground ring) shrink too.
    if (mode == GaugeMode::CircularRing) r *= kRingShrink;
    return std::max(20.0f, r);
}

Color UltraCanvasGaugeDiagramElement::GetColorForValue(double val) const {
    for (const auto& r : ranges) {
        if (val >= r.startValue && val <= r.endValue) {
            return r.color;
        }
    }
    return gaugeColor;
}

std::string UltraCanvasGaugeDiagramElement::FormatValue(double val) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimalPlaces) << val;
    return oss.str();
}

// =============================================================================
// MAIN RENDER DISPATCH
// =============================================================================

void UltraCanvasGaugeDiagramElement::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    if (!ctx) return;

    ctx->PushState();

    // The linear modes keep to their box (ComputeLinearLayout); the clip is
    // the guarantee, for any text wider than the element.
    switch (mode) {
        case GaugeMode::LinearBar: case GaugeMode::LinearLED: case GaugeMode::LinearSegmented:
        case GaugeMode::LinearMultiPointer: case GaugeMode::LinearWithArrow: case GaugeMode::LinearScale:
            {
                const auto local = GetLocalBounds();
                ctx->ClipRect(Rect2Dd(local.x, local.y, local.width, local.height));
            }
            break;
        default:
            break;
    }

    switch (mode) {
        case GaugeMode::Speedometer:
            RenderSpeedometer(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::Semicircular:
            RenderSemicircular(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::Quadrant:
            RenderQuadrant(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::Compass:
            RenderCompass(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::AnalogClock:
            if (clockDesign == GaugeClockDesign::Classic) RenderAnalogClock(ctx, GetGaugeCenter(), GetGaugeRadius());
            else RenderClockDesign(ctx);
            break;
        case GaugeMode::Stopwatch:
            RenderStopwatch(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::LinearBar:
            RenderLinearBar(ctx);
            break;
        case GaugeMode::LinearLED:
            RenderLinearLED(ctx);
            break;
        case GaugeMode::LinearSegmented:
            RenderLinearSegmented(ctx);
            break;
        case GaugeMode::LinearMultiPointer:
            RenderLinearMultiPointer(ctx);
            break;
        case GaugeMode::LinearWithArrow:
            RenderLinearWithArrow(ctx);
            break;
        case GaugeMode::LinearScale:
            RenderLinearScale(ctx);
            break;
        case GaugeMode::CircularRing:
            RenderCircularRing(ctx, GetGaugeCenter(), GetGaugeRadius());
            break;
        case GaugeMode::Battery:
            RenderBattery(ctx);
            break;
        case GaugeMode::Thermometer:
            RenderThermometer(ctx);
            break;
        case GaugeMode::Cylinder:
            RenderCylinder(ctx);
            break;
        case GaugeMode::Digital:
            RenderDigital(ctx);
            break;
    }

    ctx->PopState();
}

// =============================================================================
// EVENT HANDLING
// =============================================================================

bool UltraCanvasGaugeDiagramElement::OnEvent(const UCEvent& event) {
    if (IsDisabled() || !IsVisible()) return false;

    if (mode == GaugeMode::Speedometer || mode == GaugeMode::Semicircular ||
        mode == GaugeMode::Quadrant || mode == GaugeMode::CircularRing) {
        if (event.type == UCEventType::MouseDown) {
            Point2Df center = GetGaugeCenter();
            double dx = static_cast<double>(event.pointer.x) - center.x;
            double dy = static_cast<double>(event.pointer.y) - center.y;
            double clickAngle = std::atan2(dy, dx) * 180.0 / M_PI;
            if (clickAngle < 0) clickAngle += 360.0;
            double sweep = arcEndDeg - arcStartDeg;
            if (std::abs(sweep) < 1e-10) return false;
            double normalizedAngle = clickAngle;
            double startMod = std::fmod(arcStartDeg, 360.0);
            if (startMod < 0) startMod += 360.0;
            double diff = normalizedAngle - startMod;
            if (diff < 0) diff += 360.0;
            double ratio = diff / sweep;
            ratio = std::max(0.0, std::min(1.0, ratio));
            SetValue(minValue + ratio * (maxValue - minValue));
            return true;
        }
    }

    if (mode == GaugeMode::Thermometer || mode == GaugeMode::Cylinder ||
        mode == GaugeMode::LinearLED || mode == GaugeMode::LinearSegmented) {
        if (event.type == UCEventType::MouseDown) {
            const auto b = GetLocalBounds();
            double ratio;
            if (orientation == GaugeOrientation::Vertical ||
                mode == GaugeMode::Thermometer || mode == GaugeMode::Cylinder) {
                ratio = 1.0 - static_cast<double>(event.pointer.y - b.y) / static_cast<double>(b.height);
            } else {
                ratio = static_cast<double>(event.pointer.x - b.x) / static_cast<double>(b.width);
            }
            ratio = std::max(0.0, std::min(1.0, ratio));
            SetValue(minValue + ratio * (maxValue - minValue));
            return true;
        }
    }

    return UltraCanvasUIElement::OnEvent(event);
}

// =============================================================================
// COMMON DRAWING PRIMITIVES
// =============================================================================

void UltraCanvasGaugeDiagramElement::DrawArcSection(
    IRenderContext* ctx, const Point2Df& center, float radius,
    float startA, float endA, const Color& color, float thickness) {
    ctx->ClearPath();
    ctx->Arc(center.x, center.y, radius, startA, endA);
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(thickness);
    ctx->SetLineCap(LineCap::Butt);
    ctx->Stroke();
}

void UltraCanvasGaugeDiagramElement::DrawNeedle(
    IRenderContext* ctx, const Point2Df& center, double angleDeg, float length) {
    if (needleStyle == GaugeNeedleStyle::NoNeedle) return;

    double rad = angleDeg * M_PI / 180.0;
    float tipX = static_cast<float>(center.x + length * std::cos(rad));
    float tipY = static_cast<float>(center.y + length * std::sin(rad));

    if (needleStyle == GaugeNeedleStyle::Classic || needleStyle == GaugeNeedleStyle::Thin) {
        ctx->SetStrokePaint(gaugeColor);
        ctx->SetStrokeWidth(needleStyle == GaugeNeedleStyle::Thin ? 1.2f : 2.0f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        ctx->MoveTo(center.x, center.y);
        ctx->LineTo(tipX, tipY);
        ctx->Stroke();
    } else if (needleStyle == GaugeNeedleStyle::Arrow ||
               needleStyle == GaugeNeedleStyle::Triangle) {
        double perpAngle = rad + M_PI / 2.0;
        float baseHalfWidth = 4.0f;
        float bx1 = static_cast<float>(center.x + baseHalfWidth * std::cos(perpAngle));
        float by1 = static_cast<float>(center.y + baseHalfWidth * std::sin(perpAngle));
        float bx2 = static_cast<float>(center.x - baseHalfWidth * std::cos(perpAngle));
        float by2 = static_cast<float>(center.y - baseHalfWidth * std::sin(perpAngle));
        ctx->SetFillPaint(gaugeColor);
        ctx->ClearPath();
        ctx->MoveTo(tipX, tipY);
        ctx->LineTo(bx1, by1);
        ctx->LineTo(bx2, by2);
        ctx->ClosePath();
        ctx->Fill();
    }

    ctx->SetFillPaint(gaugeColor);
    ctx->FillCircle(center, 3.0f);
}

void UltraCanvasGaugeDiagramElement::DrawValueText(
    IRenderContext* ctx, const std::string& text, const Point2Df& pos,
    float fontSize, const Color& color, bool centered) {
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(fontSize);
    ctx->SetTextPaint(color);
    ctx->SetFontWeight(FontWeight::Light);
    Size2Di dims = ctx->GetTextLineDimensions(text);
    float x = centered ? (pos.x - dims.width / 2.0f) : pos.x;
    ctx->DrawText(text, Point2Df(x, pos.y));
}

void UltraCanvasGaugeDiagramElement::DrawTitleText(IRenderContext* ctx, const Point2Df& pos) {
    if (title.empty()) return;
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));
    ctx->SetFontWeight(FontWeight::Normal);
    Size2Di dims = ctx->GetTextLineDimensions(title);
    ctx->DrawText(title, Point2Df(pos.x - dims.width / 2.0f, pos.y + dims.height));
}

void UltraCanvasGaugeDiagramElement::DrawUnitText(IRenderContext* ctx, const Point2Df& pos) {
    if (unit.empty()) return;
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(10.0f);
    ctx->SetTextPaint(Look(Color(150, 150, 160, 255)));
    Size2Di dims = ctx->GetTextLineDimensions(unit);
    ctx->DrawText(unit, Point2Df(pos.x - dims.width / 2.0f, pos.y));
}

void UltraCanvasGaugeDiagramElement::DrawArcTicks(
    IRenderContext* ctx, const Point2Df& center, float radius,
    double startAngle, double endAngle) {
    if (tickPos == GaugeTickPosition::NoTicks) return;

    double totalSweep = endAngle - startAngle;
    int majorCount = std::max(majorTickCount, 1);
    double valRange = maxValue - minValue;
    double majorStep = std::abs(valRange) > 1e-10 ? valRange / static_cast<double>(majorCount) : 10.0;
    double degStep = totalSweep / static_cast<double>(majorCount);

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(9.0f);
    ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));

    for (int i = 0; i <= majorCount; i++) {
        double deg = startAngle + i * degStep;
        double rad = deg * M_PI / 180.0;
        float innerR = radius - 8.0f;
        float outerR = radius - 1.0f;

        ctx->SetStrokePaint(Look(Color(160, 160, 175, 200)));
        ctx->SetStrokeWidth(1.5f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(center.x + innerR * std::cos(rad)),
            static_cast<float>(center.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(center.x + outerR * std::cos(rad)),
            static_cast<float>(center.y + outerR * std::sin(rad)));
        ctx->Stroke();

        if (showLabels) {
            float labelR = radius + 14.0f;
            double val = minValue + i * majorStep;
            std::string txt = FormatValue(val);
            Size2Di dims = ctx->GetTextLineDimensions(txt);
            float lx = static_cast<float>(center.x + labelR * std::cos(rad) - dims.width / 2);
            float ly = static_cast<float>(center.y + labelR * std::sin(rad) - dims.height / 2);
            ctx->DrawText(txt, Point2Df(lx, ly));
        }

        if (i < majorCount && minorTickCount > 0) {
            for (int j = 1; j <= minorTickCount; j++) {
                double mDeg = deg + j * degStep / (minorTickCount + 1);
                double mRad = mDeg * M_PI / 180.0;
                float mInnerR = radius - 5.0f;
                ctx->SetStrokePaint(Look(Color(180, 180, 195, 150)));
                ctx->SetStrokeWidth(0.8f);
                ctx->ClearPath();
                ctx->MoveTo(
                    static_cast<float>(center.x + mInnerR * std::cos(mRad)),
                    static_cast<float>(center.y + mInnerR * std::sin(mRad)));
                ctx->LineTo(
                    static_cast<float>(center.x + outerR * std::cos(mRad)),
                    static_cast<float>(center.y + outerR * std::sin(mRad)));
                ctx->Stroke();
            }
        }
    }
}

void UltraCanvasGaugeDiagramElement::DrawExternalPointers(
    IRenderContext* ctx, float barX, float barY, float barW, float barH) {
    if (externalPointers.empty()) return;

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(10.0f);
    ctx->SetTextPaint(Own(textColor, ByHandText));

    bool vertical = (orientation == GaugeOrientation::Vertical);
    float arrowSize = 6.0f;
    const auto bounds = GetLocalBounds();
    // Labels are placed in order, each kept inside the element and left out
    // when it would cover one already drawn - two pointers close together
    // keep their arrows, and the first keeps its words.
    std::vector<Rect2Df> placed;
    for (const auto& p : externalPointers) {
        double ratio = ValueToRatio(p.value);
        ratio = std::max(0.0, std::min(1.0, ratio));

        float pX, pY;
        if (vertical) {
            pX = barX + barW;
            pY = barY + barH - static_cast<float>(ratio * barH);
            // V2.2 FIX: Clamp Y so arrow tip stays visually within the bar (not overshooting top/bottom)
            float halfArrow = arrowSize / 2.0f + 1.0f;
            if (pY < barY + halfArrow) pY = barY + halfArrow;
            if (pY > barY + barH - halfArrow) pY = barY + barH - halfArrow;
        } else {
            pX = barX + static_cast<float>(ratio * barW);
            pY = barY + barH / 2.0f;
        }

        ctx->SetFillPaint(p.color);
        ctx->ClearPath();
        if (vertical) {
            ctx->MoveTo(pX + 2.0f, pY);
            ctx->LineTo(pX + 2.0f + arrowSize, pY - arrowSize / 2.0f);
            ctx->LineTo(pX + 2.0f + arrowSize, pY + arrowSize / 2.0f);
        } else {
            ctx->MoveTo(pX, pY - barH / 2.0f - 2.0f);
            ctx->LineTo(pX - arrowSize / 2.0f, pY - barH / 2.0f - 2.0f - arrowSize);
            ctx->LineTo(pX + arrowSize / 2.0f, pY - barH / 2.0f - 2.0f - arrowSize);
        }
        ctx->ClosePath();
        ctx->Fill();

        if (!p.label.empty()) {
            // V2.1 FIX: Show value AND label, e.g. "1500 ml - Pointer 1"
            std::ostringstream lbl;
            lbl << std::fixed << std::setprecision(decimalPlaces) << p.value;
            if (!unit.empty()) lbl << " " << unit;
            lbl << " - " << p.label;
            Size2Di d = ctx->GetTextLineDimensions(lbl.str());
            float lx = vertical ? (pX + arrowSize + 6.0f) : (pX - d.width / 2.0f);
            // Above the arrow, which stands above the bar - DrawText takes the top.
            float ly = vertical ? (pY - d.height / 2.0f) : (pY - barH / 2.0f - 2.0f - arrowSize - 2.0f - d.height);
            // 3 px inside the edge: a glyph's ink can stand a pixel past its
            // advance, text flush with the clip loses its last column of
            // subpixel antialiasing, and older cairo (1.16) paints that
            // column one pixel past the clip.
            constexpr float kInset = 3.0f;
            lx = std::max(static_cast<float>(bounds.x) + kInset,
                          std::min(lx, static_cast<float>(bounds.x + bounds.width) - kInset - d.width));
            ly = std::max(static_cast<float>(bounds.y),
                          std::min(ly, static_cast<float>(bounds.y + bounds.height) - d.height));
            const Rect2Df box(lx - 2.0f, ly, d.width + 4.0f, static_cast<float>(d.height));
            bool covers = false;
            for (const auto& other : placed) covers = covers || box.Intersects(other);
            if (covers) continue;
            placed.push_back(box);
            ctx->DrawText(lbl.str(), Point2Df(lx, ly));
        }
    }
}

void UltraCanvasGaugeDiagramElement::DrawSubDial(
    IRenderContext* ctx, const Point2Df& mainCenter, float mainRadius) {
    if (!subDial.enabled) return;

    float subRadius = mainRadius * static_cast<float>(subDial.relativeSize);
    Point2Df subCenter(
        mainCenter.x + mainRadius * static_cast<float>(subDial.offsetXRatio),
        mainCenter.y + mainRadius * static_cast<float>(subDial.offsetYRatio));

    double subRange = subDial.maxValue - subDial.minValue;
    double subRatio = std::abs(subRange) < 1e-10 ? 0.0
                    : (subDial.currentValue - subDial.minValue) / subRange;

    int subTicks = 4;
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(7.0f);
    ctx->SetTextPaint(Own(textColor, ByHandText));

    for (int i = 0; i <= subTicks; i++) {
        double a = 180.0 + (180.0 * i / subTicks);
        double rad = a * M_PI / 180.0;
        float innerR = subRadius - 4.0f;
        float outerR = subRadius - 1.0f;
        ctx->SetStrokePaint(Look(Color(180, 180, 195, 150)));
        ctx->SetStrokeWidth(0.8f);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(subCenter.x + innerR * std::cos(rad)),
            static_cast<float>(subCenter.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(subCenter.x + outerR * std::cos(rad)),
            static_cast<float>(subCenter.y + outerR * std::sin(rad)));
        ctx->Stroke();
    }

    if (mode != GaugeMode::Stopwatch) {
        constexpr float subTextFontSize = 6.0f;
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(subTextFontSize);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));
        std::string subVal = "0";
        if (!subDial.unit.empty()) subVal += " " + subDial.unit;
        Size2Di sd = ctx->GetTextLineDimensions(subVal);
        float tx = subCenter.x - sd.width / 2.0f;
        float ty = subCenter.y + subRadius * 0.35f;
        ctx->DrawText(subVal, Point2Df(tx, ty));
    } else {
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(7.0f);
        ctx->SetTextPaint(Look(Color(130, 130, 145, 200)));
        ctx->SetFontWeight(FontWeight::Normal);
        const char* edgeMarks[] = {"0", "30"};
        const double edgeAngles[] = {180.0, 360.0};
        for (int i = 0; i < 2; i++) {
            double rad = edgeAngles[i] * M_PI / 180.0;
            float labelR = subRadius - 9.0f;
            Size2Di sd = ctx->GetTextLineDimensions(edgeMarks[i]);
            float lx = static_cast<float>(subCenter.x + labelR * std::cos(rad) - sd.width / 2.0f);
            float ly = static_cast<float>(subCenter.y + labelR * std::sin(rad) - sd.height / 2.0f);
            ctx->DrawText(edgeMarks[i], Point2Df(lx, ly));
        }
    }

    double subAngle = 180.0 + 180.0 * subRatio;
    double subRad = subAngle * M_PI / 180.0;
    float tipX = static_cast<float>(subCenter.x + (subRadius - 6.0f) * std::cos(subRad));
    float tipY = static_cast<float>(subCenter.y + (subRadius - 6.0f) * std::sin(subRad));
    ctx->SetStrokePaint(gaugeColor);
    ctx->SetStrokeWidth(1.5f);
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(subCenter.x, subCenter.y);
    ctx->LineTo(tipX, tipY);
    ctx->Stroke();
    ctx->SetFillPaint(gaugeColor);
    ctx->FillCircle(subCenter, 1.5f);
}

void UltraCanvasGaugeDiagramElement::DrawThresholdMarkers(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    if (thresholds.empty()) return;
    for (const auto& t : thresholds) {
        double angle = ValueToAngle(t.value);
        double rad = angle * M_PI / 180.0;
        float innerR = radius - 16.0f;
        float outerR = radius - 2.0f;
        ctx->SetStrokePaint(t.color);
        ctx->SetStrokeWidth(2.0f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(center.x + innerR * std::cos(rad)),
            static_cast<float>(center.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(center.x + outerR * std::cos(rad)),
            static_cast<float>(center.y + outerR * std::sin(rad)));
        ctx->Stroke();
    }
}

// =============================================================================
// ANALOG MODE RENDERERS
// =============================================================================

// V2.6.0: Dark automotive redesign — self-contained dark disc inside a light card.
//   Mimics a glossy black dashboard speedometer: orange→amber graduated ticks
//   (warm/light toward the top), white numeric labels, blue inner sub-dial,
//   tapered orange needle with white-ringed hub, dark LCD value box + odometer
//   strip. Intentionally ignores the shared light-card bgColor/textColor/tick
//   helpers so the surrounding card stays light while the disc is dark.
void UltraCanvasGaugeDiagramElement::RenderSpeedometer(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();
    double totalSweep = arcEndDeg - arcStartDeg;

    // --- Dark glossy bezel (concentric solid discs, no gradients needed) ---
    const Color kBezelOuter(18, 18, 22, 255);
    const Color kBezelRim  (60, 62, 70, 255);
    const Color kFaceColor (28, 29, 34, 255);
    const Color kAccentOrange(255, 120, 0, 255);

    ctx->SetFillPaint(kBezelOuter);
    ctx->FillCircle(center, radius + 6.0f);
    ctx->SetFillPaint(kBezelRim);
    ctx->FillCircle(center, radius + 2.0f);
    ctx->SetFillPaint(kFaceColor);
    ctx->FillCircle(center, radius);

    // Subtle top rim highlight
    ctx->SetStrokePaint(Color(120, 124, 135, 70));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawCircle(center, radius - 1.0f);

    // --- Graduated tick marks (orange at top, fading amber toward 0/240) ---
    if (tickPos != GaugeTickPosition::NoTicks) {
        int majorCount = std::max(majorTickCount, 1);
        double valRange = maxValue - minValue;
        double majorStep = std::abs(valRange) > 1e-10
                           ? valRange / static_cast<double>(majorCount) : 10.0;
        double degStep = totalSweep / static_cast<double>(majorCount);

        // Helper: interpolate tick color by vertical position (top = brightest)
        auto tickColorFor = [&](double deg) -> Color {
            double rad = deg * M_PI / 180.0;
            // sin(deg) ranges -1 (top) .. +1 (bottom) in screen coords (y grows down)
            double t = (std::sin(rad) + 1.0) / 2.0;   // 0 at top, 1 at bottom
            // V2.6.1: brighter near-white amber at top, deep orange toward bottom
            int gg = static_cast<int>(170 + (1.0 - t) * 85.0);   // 255 top → 170 bottom
            int bb = static_cast<int>(40 + (1.0 - t) * 175.0);   // 215 top → 40 bottom
            return Color(255, std::min(gg, 255), std::min(bb, 255), 255);
        };

        for (int i = 0; i <= majorCount; i++) {
            double deg = arcStartDeg + i * degStep;
            double rad = deg * M_PI / 180.0;
            Color tc = tickColorFor(deg);

            // Major tick (thick)
            float innerR = radius - 14.0f;
            float outerR = radius - 3.0f;
            ctx->SetStrokePaint(tc);
            ctx->SetStrokeWidth(3.0f);
            ctx->SetLineCap(LineCap::Round);
            ctx->ClearPath();
            ctx->MoveTo(static_cast<float>(center.x + innerR * std::cos(rad)),
                        static_cast<float>(center.y + innerR * std::sin(rad)));
            ctx->LineTo(static_cast<float>(center.x + outerR * std::cos(rad)),
                        static_cast<float>(center.y + outerR * std::sin(rad)));
            ctx->Stroke();

            // White numeric label, inside the ticks
            // V2.6.1: pulled further inward (radius-32) + smaller font (12) so the
            //   top labels (120/160) and bottom labels (0/240) stop crowding.
            if (showLabels) {
                float labelR = radius - 32.0f;
                double val = minValue + i * majorStep;
                std::string txt = FormatValue(val);
                ctx->SetFontFamily("Sans");
                ctx->SetFontSize(10.0f);
                ctx->SetFontWeight(FontWeight::Normal);
                ctx->SetTextPaint(Color(235, 236, 240, 255));
                Size2Di dims = ctx->GetTextLineDimensions(txt);
                float lx = static_cast<float>(center.x + labelR * std::cos(rad) - dims.width / 2.0f);
                float ly = static_cast<float>(center.y + labelR * std::sin(rad) - dims.height / 2.0f);
                ctx->DrawText(txt, Point2Df(lx, ly));
            }

            // Minor ticks (thin, dimmer)
            if (i < majorCount && minorTickCount > 0) {
                for (int j = 1; j <= minorTickCount; j++) {
                    double mDeg = deg + j * degStep / (minorTickCount + 1);
                    double mRad = mDeg * M_PI / 180.0;
                    Color mc = tickColorFor(mDeg);
                    mc.a = 180;
                    float mInnerR = radius - 9.0f;
                    ctx->SetStrokePaint(mc);
                    ctx->SetStrokeWidth(1.4f);
                    ctx->ClearPath();
                    ctx->MoveTo(static_cast<float>(center.x + mInnerR * std::cos(mRad)),
                                static_cast<float>(center.y + mInnerR * std::sin(mRad)));
                    ctx->LineTo(static_cast<float>(center.x + (radius - 3.0f) * std::cos(mRad)),
                                static_cast<float>(center.y + (radius - 3.0f) * std::sin(mRad)));
                    ctx->Stroke();
                }
            }
        }
    }

    DrawThresholdMarkers(ctx, center, radius);

    // --- Optional range arcs (kept, drawn just inside the ticks) ---
    if (!ranges.empty() && std::abs(totalSweep) > 1e-10) {
        for (const auto& r : ranges) {
            double rs = (r.startValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            double re = (r.endValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            float rsRad = static_cast<float>(rs * M_PI / 180.0);
            float reRad = static_cast<float>(re * M_PI / 180.0);
            DrawArcSection(ctx, center, radius - 18.0f, rsRad, reRad, r.color, 3.0f);
        }
    }

    // V2.6.1: Sub-dial intentionally NOT drawn for the dark automotive look —
    //   the shared DrawSubDial is a light-themed 180° semicircle that reads poorly
    //   on black and clutters the disc. (Stopwatch/other modes still use it.)

    // --- Tapered orange needle ---
    double curAngle = ValueToAngle(currentValue);
    double curRad = curAngle * M_PI / 180.0;
    float needleLen = radius * 0.74f;
    float tipX = static_cast<float>(center.x + needleLen * std::cos(curRad));
    float tipY = static_cast<float>(center.y + needleLen * std::sin(curRad));

    // Back-tail (short, opposite direction)
    float tailLen = radius * 0.12f;
    float tailX = static_cast<float>(center.x - tailLen * std::cos(curRad));
    float tailY = static_cast<float>(center.y - tailLen * std::sin(curRad));

    // Glow underlay
    ctx->SetStrokePaint(Color(255, 120, 0, 70));
    ctx->SetStrokeWidth(7.0f);
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(tailX, tailY);
    ctx->LineTo(tipX, tipY);
    ctx->Stroke();

    // Solid needle as a tapered quad (wide at hub, point at tip)
    double perp = curRad + M_PI / 2.0;
    float halfW = 4.0f;
    float baseX1 = static_cast<float>(center.x + halfW * std::cos(perp));
    float baseY1 = static_cast<float>(center.y + halfW * std::sin(perp));
    float baseX2 = static_cast<float>(center.x - halfW * std::cos(perp));
    float baseY2 = static_cast<float>(center.y - halfW * std::sin(perp));
    ctx->SetFillPaint(kAccentOrange);
    ctx->ClearPath();
    ctx->MoveTo(tipX, tipY);
    ctx->LineTo(baseX1, baseY1);
    ctx->LineTo(tailX, tailY);
    ctx->LineTo(baseX2, baseY2);
    ctx->ClosePath();
    ctx->Fill();

    // --- Center hub with white ring ---
    ctx->SetFillPaint(Color(60, 62, 70, 255));
    ctx->FillCircle(center, 9.0f);
    ctx->SetFillPaint(kAccentOrange);
    ctx->FillCircle(center, 5.5f);
    ctx->SetFillPaint(Color(255, 255, 255, 230));
    ctx->FillCircle(center, 2.0f);

    // --- Title (on the light card, above the disc) ---
    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(center.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    // --- Value + unit below the disc, styled like the other cards (V2.6.3) ---
    float unitH = unit.empty() ? 0.0f : kUnitHeight;
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - unitH
                   - (unit.empty() ? 0.0f : kValueUnitGap);
    DrawValueText(ctx, FormatValue(currentValue),
                  Point2Df(center.x, valueY), 24.0f,
                  // the speedometer's face is dark in either look: light text
                  // on it, unless the application chose one
                  (coloursByHand & ByHandText) ? textColor : Color(235, 236, 240, 255));
    if (!unit.empty()) {
        DrawUnitText(ctx, Point2Df(center.x, valueY + kValueUnitGap + 24.0f));
    }
}

void UltraCanvasGaugeDiagramElement::RenderSemicircular(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();
    Point2Df adjCenter = center;
    adjCenter.y += radius * 0.35f;
    float adjRadius = radius * 1.20f;
    double totalSweep = arcEndDeg - arcStartDeg;

    // Background semicircle
    ctx->SetFillPaint(Own(bgColor, ByHandBackground));
    float startRadBg = static_cast<float>(arcStartDeg * M_PI / 180.0);
    float endRadBg = static_cast<float>(arcEndDeg * M_PI / 180.0);
    ctx->ClearPath();
    ctx->Arc(adjCenter.x, adjCenter.y, adjRadius + 4.0f, startRadBg, endRadBg);
    ctx->LineTo(adjCenter.x, adjCenter.y);
    ctx->ClosePath();
    ctx->Fill();

    // Range arcs — thin strokes
    if (!ranges.empty() && std::abs(totalSweep) > 1e-10) {
        for (const auto& r : ranges) {
            double rs = (r.startValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            double re = (r.endValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            float rsRad = static_cast<float>(rs * M_PI / 180.0);
            float reRad = static_cast<float>(re * M_PI / 180.0);
            DrawArcSection(ctx, adjCenter, adjRadius - 2.0f, rsRad, reRad, r.color, 5.0f);

            if (!r.label.empty() && showLabels) {
                double midAngle = (rs + re) / 2.0;
                double midRad = midAngle * M_PI / 180.0;
                float lx = static_cast<float>(adjCenter.x + (adjRadius * 0.55f) * std::cos(midRad));
                float ly = static_cast<float>(adjCenter.y + (adjRadius * 0.55f) * std::sin(midRad));
                ctx->SetFontFamily("Sans");
                ctx->SetFontSize(9.0f);
                ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));
                Size2Di d = ctx->GetTextLineDimensions(r.label);
                ctx->DrawText(r.label, Point2Df(lx - d.width / 2.0f, ly - d.height / 2.0f));
            }
        }
    }

    // Tick labels outside arc
    if (showLabels && tickPos != GaugeTickPosition::NoTicks) {
        int majorCount = std::max(majorTickCount, 1);
        double valRange = maxValue - minValue;
        double majorStep = std::abs(valRange) > 1e-10 ? valRange / static_cast<double>(majorCount) : 10.0;
        double degStep = totalSweep / static_cast<double>(majorCount);

        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(9.0f);
        ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));

        for (int i = 0; i <= majorCount; i++) {
            double deg = arcStartDeg + i * degStep;
            double rad = deg * M_PI / 180.0;

            float innerR = adjRadius + 2.0f;
            float outerR = adjRadius + 6.0f;
            ctx->SetStrokePaint(Look(Color(160, 160, 175, 200)));
            ctx->SetStrokeWidth(1.2f);
            ctx->ClearPath();
            ctx->MoveTo(
                static_cast<float>(adjCenter.x + innerR * std::cos(rad)),
                static_cast<float>(adjCenter.y + innerR * std::sin(rad)));
            ctx->LineTo(
                static_cast<float>(adjCenter.x + outerR * std::cos(rad)),
                static_cast<float>(adjCenter.y + outerR * std::sin(rad)));
            ctx->Stroke();

            float labelR = adjRadius + 16.0f;
            double val = minValue + i * majorStep;
            std::string txt = FormatValue(val);
            Size2Di dims = ctx->GetTextLineDimensions(txt);
            float lx = static_cast<float>(adjCenter.x + labelR * std::cos(rad) - dims.width / 2);
            float ly = static_cast<float>(adjCenter.y + labelR * std::sin(rad) - dims.height / 2);
            ctx->DrawText(txt, Point2Df(lx, ly));
        }
    }

    DrawThresholdMarkers(ctx, adjCenter, adjRadius);
    DrawNeedle(ctx, adjCenter, ValueToAngle(currentValue), adjRadius * 0.7f);

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(adjCenter.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    float unitH = unit.empty() ? 0.0f : kUnitHeight;
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - unitH
                   - (unit.empty() ? 0.0f : kValueUnitGap);
    DrawValueText(ctx, FormatValue(currentValue),
                  Point2Df(adjCenter.x, valueY), 22.0f, Own(textColor, ByHandText));
    if (!unit.empty()) {
        DrawUnitText(ctx, Point2Df(adjCenter.x, valueY + kValueUnitGap + 22.0f));
    }
}

void UltraCanvasGaugeDiagramElement::RenderQuadrant(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();
    Point2Df c = center;
    c.x += radius * 0.20f;
    c.y += radius * 0.40f;
    radius *= 1.30f;
    double totalSweep = arcEndDeg - arcStartDeg;

    // Background wedge
    ctx->SetFillPaint(Own(bgColor, ByHandBackground));
    float startRadBg = static_cast<float>(arcStartDeg * M_PI / 180.0);
    float endRadBg = static_cast<float>(arcEndDeg * M_PI / 180.0);
    ctx->ClearPath();
    ctx->MoveTo(c.x, c.y);
    ctx->Arc(c.x, c.y, radius + 4.0f, startRadBg, endRadBg);
    ctx->ClosePath();
    ctx->Fill();

    // Range arcs — thin strokes
    if (!ranges.empty() && std::abs(totalSweep) > 1e-10) {
        for (const auto& r : ranges) {
            double rs = (r.startValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            double re = (r.endValue - minValue) / (maxValue - minValue) * totalSweep + arcStartDeg;
            float rsRad = static_cast<float>(rs * M_PI / 180.0);
            float reRad = static_cast<float>(re * M_PI / 180.0);
            DrawArcSection(ctx, c, radius - 2.0f, rsRad, reRad, r.color, 5.0f);
        }
    }

    // Tick labels inside arc
    if (showLabels && tickPos != GaugeTickPosition::NoTicks) {
        int majorCount = std::max(majorTickCount, 1);
        double valRange = maxValue - minValue;
        double majorStep = std::abs(valRange) > 1e-10 ? valRange / static_cast<double>(majorCount) : 10.0;
        double degStep = totalSweep / static_cast<double>(majorCount);

        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(9.0f);
        ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));

        for (int i = 0; i <= majorCount; i++) {
            double deg = arcStartDeg + i * degStep;
            double rad = deg * M_PI / 180.0;

            float innerR = radius - 9.0f;
            float outerR = radius - 2.0f;
            ctx->SetStrokePaint(Look(Color(160, 160, 175, 200)));
            ctx->SetStrokeWidth(1.2f);
            ctx->ClearPath();
            ctx->MoveTo(
                static_cast<float>(c.x + innerR * std::cos(rad)),
                static_cast<float>(c.y + innerR * std::sin(rad)));
            ctx->LineTo(
                static_cast<float>(c.x + outerR * std::cos(rad)),
                static_cast<float>(c.y + outerR * std::sin(rad)));
            ctx->Stroke();

            float labelR = radius - 20.0f;
            double val = minValue + i * majorStep;
            std::string txt = FormatValue(val);
            Size2Di dims = ctx->GetTextLineDimensions(txt);
            float lx = static_cast<float>(c.x + labelR * std::cos(rad) - dims.width / 2);
            float ly = static_cast<float>(c.y + labelR * std::sin(rad) - dims.height / 2);
            ctx->DrawText(txt, Point2Df(lx, ly));
        }
    }

    DrawThresholdMarkers(ctx, c, radius);
    DrawNeedle(ctx, c, ValueToAngle(currentValue), radius * 0.7f);

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(center.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    float unitH = unit.empty() ? 0.0f : kUnitHeight;
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - unitH
                   - (unit.empty() ? 0.0f : kValueUnitGap);
    DrawValueText(ctx, FormatValue(currentValue),
                  Point2Df(center.x, valueY), 20.0f, Own(textColor, ByHandText));
    if (!unit.empty()) {
        DrawUnitText(ctx, Point2Df(center.x, valueY + kValueUnitGap + 20.0f));
    }
}

void UltraCanvasGaugeDiagramElement::RenderCompass(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();
    Point2Df adjCenter = center;
    adjCenter.y -= radius * 0.25f;

    ctx->SetFillPaint(Own(bgColor, ByHandBackground));
    ctx->FillCircle(adjCenter, radius + 6.0f);
    ctx->SetStrokePaint(Look(Color(200, 200, 215, 255)));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawCircle(adjCenter, radius);

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(8.0f);
    ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));

    for (int deg = 0; deg < 360; deg += 30) {
        double mathDeg = deg - 90.0;
        double rad = mathDeg * M_PI / 180.0;
        bool isMajor = (deg % 90) == 0;
        float innerR = isMajor ? radius - 12.0f : radius - 7.0f;
        float outerR = radius - 2.0f;

        ctx->SetStrokePaint(Color(160, 160, 175, isMajor ? 220 : 150));
        ctx->SetStrokeWidth(isMajor ? 1.2f : 0.8f);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(adjCenter.x + innerR * std::cos(rad)),
            static_cast<float>(adjCenter.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(adjCenter.x + outerR * std::cos(rad)),
            static_cast<float>(adjCenter.y + outerR * std::sin(rad)));
        ctx->Stroke();

        if (showLabels) {
            std::ostringstream oss;
            oss << deg;
            std::string label = oss.str() + "\xC2\xB0";
            float labelR = radius + 12.0f;
            Size2Di d = ctx->GetTextLineDimensions(label);
            float lx = static_cast<float>(adjCenter.x + labelR * std::cos(rad) - d.width / 2);
            float ly = static_cast<float>(adjCenter.y + labelR * std::sin(rad) - d.height / 2);
            ctx->DrawText(label, Point2Df(lx, ly));
        }
    }

    const char* dirs[] = {"N", "E", "S", "W"};
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(13.0f);
    ctx->SetFontWeight(FontWeight::Normal);
    for (int i = 0; i < 4; i++) {
        double deg = i * 90.0 - 90.0;
        double rad = deg * M_PI / 180.0;
        float labelR = radius - 24.0f;
        ctx->SetTextPaint((i == 0) ? Color(220, 60, 60, 255) : Look(Color(100, 100, 115, 255)));
        Size2Di d = ctx->GetTextLineDimensions(dirs[i]);
        float lx = static_cast<float>(adjCenter.x + labelR * std::cos(rad) - d.width / 2);
        float ly = static_cast<float>(adjCenter.y + labelR * std::sin(rad) - d.height / 2);
        ctx->DrawText(dirs[i], Point2Df(lx, ly));
    }

    double heading = currentValue;
    double headingRad = (heading - 90.0) * M_PI / 180.0;
    float needleLen = radius * 0.62f;
    float tipX = static_cast<float>(adjCenter.x + needleLen * std::cos(headingRad));
    float tipY = static_cast<float>(adjCenter.y + needleLen * std::sin(headingRad));
    float backX = static_cast<float>(adjCenter.x - needleLen * 0.3 * std::cos(headingRad));
    float backY = static_cast<float>(adjCenter.y - needleLen * 0.3 * std::sin(headingRad));

    ctx->SetStrokePaint(Color(220, 60, 60, 255));
    ctx->SetStrokeWidth(2.0f);
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(adjCenter.x, adjCenter.y);
    ctx->LineTo(tipX, tipY);
    ctx->Stroke();
    ctx->SetStrokePaint(Look(Color(160, 160, 175, 255)));
    ctx->ClearPath();
    ctx->MoveTo(adjCenter.x, adjCenter.y);
    ctx->LineTo(backX, backY);
    ctx->Stroke();
    ctx->SetFillPaint(Look(Color(160, 160, 175, 255)));
    ctx->FillCircle(adjCenter, 3.0f);

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(adjCenter.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(0) << heading << "\xC2\xB0";
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - kValueHeight + 18.0f;
    DrawValueText(ctx, oss.str(), Point2Df(adjCenter.x, valueY), 20.0f, Own(textColor, ByHandText));
}

void UltraCanvasGaugeDiagramElement::RenderAnalogClock(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();

    ctx->SetFillPaint(Own(bgColor, ByHandBackground));
    ctx->FillCircle(center, radius + 4.0f);
    ctx->SetStrokePaint(Own(clockRimColor, ByHandClockTick));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawCircle(center, radius);

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetFontWeight(FontWeight::Normal);
    ctx->SetTextPaint(Own(clockLabelColor, ByHandClockTick));

    for (int h = 1; h <= 12; h++) {
        double deg = h * 30.0 - 90.0;
        double rad = deg * M_PI / 180.0;
        float innerR = radius - 10.0f;
        float outerR = radius - 2.0f;
        ctx->SetStrokePaint(Own(clockTickColor, ByHandClockTick));
        ctx->SetStrokeWidth(1.2f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(center.x + innerR * std::cos(rad)),
            static_cast<float>(center.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(center.x + outerR * std::cos(rad)),
            static_cast<float>(center.y + outerR * std::sin(rad)));
        ctx->Stroke();

        if (showLabels) {
            std::ostringstream oss;
            oss << h;
            float labelR = radius - 22.0f;
            Size2Di d = ctx->GetTextLineDimensions(oss.str());
            float lx = static_cast<float>(center.x + labelR * std::cos(rad) - d.width / 2);
            float ly = static_cast<float>(center.y + labelR * std::sin(rad) - d.height / 2);
            ctx->DrawText(oss.str(), Point2Df(lx, ly));
        }
    }

    const std::tm lt = LocalNow();
    int hour = lt.tm_hour % 12;
    int minute = lt.tm_min;
    int second = lt.tm_sec;

    double hourAngle = (hour + minute / 60.0) * 30.0 - 90.0;
    double hourRad = hourAngle * M_PI / 180.0;
    ctx->SetStrokePaint(Own(clockHandColor, ByHandClockHand));
    ctx->SetStrokeWidth(3.0f);
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(center.x, center.y);
    ctx->LineTo(
        static_cast<float>(center.x + (radius * 0.5f) * std::cos(hourRad)),
        static_cast<float>(center.y + (radius * 0.5f) * std::sin(hourRad)));
    ctx->Stroke();

    double minAngle = minute * 6.0 - 90.0;
    double minRad = minAngle * M_PI / 180.0;
    ctx->SetStrokePaint(Own(clockMinuteHandColor, ByHandClockHand));
    ctx->SetStrokeWidth(1.8f);
    ctx->ClearPath();
    ctx->MoveTo(center.x, center.y);
    ctx->LineTo(
        static_cast<float>(center.x + (radius * 0.72f) * std::cos(minRad)),
        static_cast<float>(center.y + (radius * 0.72f) * std::sin(minRad)));
    ctx->Stroke();

    if (clockSeconds) {
        double secAngle = second * 6.0 - 90.0;
        double secRad = secAngle * M_PI / 180.0;
        ctx->SetStrokePaint(Color(220, 60, 60, 255));
        ctx->SetStrokeWidth(1.2f);
        ctx->ClearPath();
        ctx->MoveTo(center.x, center.y);
        ctx->LineTo(
            static_cast<float>(center.x + (radius * 0.82f) * std::cos(secRad)),
            static_cast<float>(center.y + (radius * 0.82f) * std::sin(secRad)));
        ctx->Stroke();
    }

    ctx->SetFillPaint(Own(clockHandColor, ByHandClockHand));
    ctx->FillCircle(center, 3.0f);
    if (clockSeconds) {
        ctx->SetFillPaint(Color(220, 60, 60, 255));
        ctx->FillCircle(center, 1.5f);
    }

    if (!title.empty() && !clockCompact) {
        DrawTitleText(ctx, Point2Df(center.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }
}

// The designs beside Classic (UltraCanvasGaugeClockDesigns.cpp draws them):
// the whole element, less the title's line and a hair around.
void UltraCanvasGaugeDiagramElement::RenderClockDesign(IRenderContext* ctx) {
    const auto b = GetLocalBounds();
    const float above = title.empty() ? 0.0f : kClockTitle;
    if (above > 0.0f) {
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(13.0f);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetTextPaint(Own(textColor, ByHandText));
        const Size2Di size = ctx->GetTextLineDimensions(title);
        ctx->DrawText(title, Point2Df(static_cast<float>(b.x) + (static_cast<float>(b.width) - size.width) / 2.0f,
                                      static_cast<float>(b.y) + 2.0f));
    }
    GaugeClockLook look;
    look.hands = Own(clockHandColor, ByHandClockHand);
    look.ticks = Own(clockTickColor, ByHandClockTick);
    look.background = Own(bgColor, ByHandBackground);
    look.track = Own(trackColor, ByHandTrack);
    look.accent = gaugeColor;
    look.darkLook = darkLook;
    look.seconds = clockSeconds;
    look.hours = clockHours;
    const Rect2Dd box(b.x + kClockMargin, b.y + above + kClockMargin, b.width - 2.0 * kClockMargin,
                      b.height - above - 2.0 * kClockMargin);
    DrawGaugeClock(ctx, clockDesign, box, LocalNow(), look);
}

void UltraCanvasGaugeDiagramElement::RenderStopwatch(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();
    Point2Df c = center;

    ctx->SetFillPaint(Own(bgColor, ByHandBackground));
    ctx->FillCircle(c, radius + 4.0f);
    ctx->SetStrokePaint(Look(Color(200, 200, 215, 255)));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawCircle(c, radius);

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(9.0f);
    ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));

    for (int i = 0; i < 60; i++) {
        double deg = i * 6.0 - 90.0;
        double rad = deg * M_PI / 180.0;
        bool isMajor = (i % 5) == 0;
        float innerR = isMajor ? radius - 10.0f : radius - 5.0f;
        float outerR = radius - 2.0f;
        ctx->SetStrokePaint(isMajor ? Look(Color(160, 160, 175, 220)) : Look(Color(190, 190, 205, 150)));
        ctx->SetStrokeWidth(isMajor ? 1.2f : 0.7f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        ctx->MoveTo(
            static_cast<float>(c.x + innerR * std::cos(rad)),
            static_cast<float>(c.y + innerR * std::sin(rad)));
        ctx->LineTo(
            static_cast<float>(c.x + outerR * std::cos(rad)),
            static_cast<float>(c.y + outerR * std::sin(rad)));
        ctx->Stroke();

        if (isMajor && showLabels) {
            std::ostringstream oss;
            int label = (i == 0) ? 60 : i;
            oss << std::setw(2) << std::setfill('0') << label;
            float labelR = radius - 20.0f;
            Size2Di d = ctx->GetTextLineDimensions(oss.str());
            float lx = static_cast<float>(c.x + labelR * std::cos(rad) - d.width / 2);
            float ly = static_cast<float>(c.y + labelR * std::sin(rad) - d.height / 2);
            ctx->DrawText(oss.str(), Point2Df(lx, ly));
        }
    }

    int minutes = static_cast<int>(currentValue) / 60;
    double sec = currentValue - minutes * 60;
    std::ostringstream timeStr;
    timeStr << std::setw(2) << std::setfill('0') << minutes << ":"
            << std::fixed << std::setprecision(2) << std::setw(5) << std::setfill('0') << sec;

    if (subDial.enabled) {
        GaugeSubDial original = subDial;
        const_cast<GaugeSubDial&>(subDial).offsetXRatio = 0.0;
        const_cast<GaugeSubDial&>(subDial).offsetYRatio = 0.40;
        const_cast<GaugeSubDial&>(subDial).relativeSize = 0.22;
        DrawSubDial(ctx, c, radius);
        const_cast<GaugeSubDial&>(subDial) = original;
    }

    double secValue = std::fmod(currentValue, 60.0);
    double secAngle = secValue * 6.0 - 90.0;
    double secRad = secAngle * M_PI / 180.0;
    float tipX = static_cast<float>(c.x + (radius * 0.85f) * std::cos(secRad));
    float tipY = static_cast<float>(c.y + (radius * 0.85f) * std::sin(secRad));
    float backX = static_cast<float>(c.x - (radius * 0.15f) * std::cos(secRad));
    float backY = static_cast<float>(c.y - (radius * 0.15f) * std::sin(secRad));

    ctx->SetStrokePaint(gaugeColor);
    ctx->SetStrokeWidth(2.0f);
    ctx->SetLineCap(LineCap::Round);
    ctx->ClearPath();
    ctx->MoveTo(backX, backY);
    ctx->LineTo(tipX, tipY);
    ctx->Stroke();

    ctx->SetFillPaint(gaugeColor);
    ctx->FillCircle(c, 4.0f);
    ctx->SetFillPaint(Look(Color(238, 239, 245, 255)));
    ctx->FillCircle(c, 2.0f);

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetFontWeight(FontWeight::Light);
    Size2Di d = ctx->GetTextLineDimensions(timeStr.str());
    float textX = c.x - d.width / 2.0f;
    float textY = c.y - radius * 0.55f;
    ctx->SetTextPaint(gaugeColor);
    ctx->DrawText(timeStr.str(), Point2Df(textX, textY));

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(c.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }
}

// =============================================================================
// LINEAR / PROGRESS RENDERERS
// =============================================================================

// V2.1 FIX: Title at top with proper padding, bar in center, value below
// ===== LINEAR LAYOUT =====
// Every linear mode used to lay out for the box it wanted: a 28 px bar under
// a caption and over a value line needs some 150 px of height, an LED strip
// 44 px, MultiPointer kept 80 px empty on the right and WithArrow 60. Given
// less, they drew outside the element - over a status line's neighbours, a
// list row's next row. This works out what fits in the box there is, in
// three steps: the full card (as it always looked), a tight one (title and
// value hugging the edges), and the bar alone.
UltraCanvasGaugeDiagramElement::LinearLayout UltraCanvasGaugeDiagramElement::ComputeLinearLayout(
    IRenderContext* ctx, float thickness, bool valueLine,
    float extraLeft, float extraRight, float extraTop, float extraBottom) const {
    const auto b = GetLocalBounds();
    const float w = static_cast<float>(b.width), h = static_cast<float>(b.height);
    // A tuner dial is a horizontal thing.
    const bool vertical = orientation == GaugeOrientation::Vertical && mode != GaugeMode::LinearScale;

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetFontWeight(FontWeight::Normal);
    const float titleH = static_cast<float>(ctx->GetTextLineDimensions("Ag").height);
    ctx->SetFontSize(13.0f);
    ctx->SetFontWeight(FontWeight::Light);
    const float valueH = static_cast<float>(ctx->GetTextLineDimensions("Ag").height);

    // In order of preference: the full card with the mode's marks around the
    // bar, a tight card with them, the full and the tight card without them
    // (a pointer's label matters less than the title and the value), and
    // last the bar alone.
    const int steps[][2] = {{0, 1}, {1, 1}, {0, 0}, {1, 0}, {2, 0}};
    LinearLayout layout;
    for (const auto& step : steps) {
        const int level = step[0];
        const bool hasTitle = !title.empty() && level < 2;
        const bool hasValue = valueLine && level < 2;
        const bool extras = step[1] != 0;
        float top, bottom, side;
        if (level == 0) {
            top = kPaddingTop + (title.empty() ? 0.0f : kTitleHeight + 8.0f);
            bottom = valueLine ? kPaddingBottom + kValueHeight + 4.0f : kPaddingBottom;
            side = kPaddingSide;
        } else if (level == 1) {
            top = hasTitle ? titleH + 4.0f : 0.0f;
            bottom = hasValue ? valueH + 2.0f : 0.0f;
            side = 2.0f;
        } else {
            top = bottom = side = 0.0f;
        }
        const float l = extras ? extraLeft : 0.0f, r = extras ? extraRight : 0.0f;
        const float t = extras ? extraTop : 0.0f, bt = extras ? extraBottom : 0.0f;
        const float availW = w - 2.0f * side - l - r;
        const float availH = h - top - bottom - t - bt;

        bool fits;
        if (level == 2) fits = true;
        else if (!vertical) fits = availW >= 24.0f && availH >= (level == 0 ? thickness : std::min(thickness, 6.0f));
        else fits = availH >= (level == 0 ? 60.0f : 24.0f) && availW >= (level == 0 ? std::min(thickness, 16.0f) : 4.0f);
        if (!fits) continue;

        layout.level = level;
        layout.showTitle = hasTitle;
        layout.showValue = hasValue;
        layout.showExtras = extras;
        if (!vertical) {
            const float thick = std::max(1.0f, std::min(thickness, availH));
            layout.bar = Rect2Df(side + l, top + t + (availH - thick) / 2.0f, std::max(1.0f, availW), thick);
        } else {
            const float thick = std::max(1.0f, std::min(thickness, availW));
            layout.bar = Rect2Df(side + l + (availW - thick) / 2.0f, top + t, thick, std::max(1.0f, availH));
        }
        // Level 0 puts the texts where the card always had them.
        layout.titleTop = level == 0 ? kPaddingTop - kTitleRaise + titleH : 1.0f;
        layout.titleBottom = hasTitle ? layout.titleTop + titleH : 0.0f;
        layout.valueTop = level == 0 ? h - kPaddingBottom - 4.0f : h - valueH - 1.0f;
        break;
    }
    return layout;
}

void UltraCanvasGaugeDiagramElement::DrawLinearTitle(IRenderContext* ctx, const LinearLayout& layout) {
    if (!layout.showTitle || title.empty()) return;
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetTextPaint(Look(Color(130, 130, 145, 255)));
    ctx->SetFontWeight(FontWeight::Normal);
    const Size2Di dims = ctx->GetTextLineDimensions(title);
    ctx->DrawText(title, Point2Df(static_cast<float>(GetLocalBounds().width) / 2.0f - dims.width / 2.0f, layout.titleTop));
}

void UltraCanvasGaugeDiagramElement::DrawLinearValue(IRenderContext* ctx, const LinearLayout& layout) {
    if (!layout.showValue) return;
    const std::string vt = FormatValue(currentValue) + (unit.empty() ? "" : (" " + unit));
    DrawValueText(ctx, vt, Point2Df(static_cast<float>(GetLocalBounds().width) / 2.0f, layout.valueTop),
                  13.0f, Own(textColor, ByHandText));
}

void UltraCanvasGaugeDiagramElement::RenderLinearBar(IRenderContext* ctx) {
    const bool vertical = (orientation == GaugeOrientation::Vertical);

    // A LinearBar is a dashboard gauge (caption, 28 px bar, value) where
    // there is room, and the progress bar of a status line or a list row
    // where there is not: then it is the bar, across the whole element, and
    // the caller's own label says what is happening.
    const LinearLayout layout = ComputeLinearLayout(ctx, vertical ? 36.0f : 28.0f, true);
    DrawLinearTitle(ctx, layout);
    const float barX = layout.bar.x, barY = layout.bar.y, barW = layout.bar.width, barH = layout.bar.height;

    // The track's ends are half circles of the bar's thickness - the shorter
    // side. Half the longer side, as the vertical bar used, is more than a
    // rectangle can round and drew past the element.
    // SetTrackColor: a fixed light grey glared on a dark status bar.
    ctx->SetFillPaint(Own(trackColor, ByHandTrack));
    ctx->FillRoundedRectangle(Rect2Df(barX, barY, barW, barH), std::min(barW, barH) / 2.0f);

    // Diameter of a rounded end = the bar's cross dimension, no more than its length.
    const float trackLen = vertical ? barH : barW;
    const float capD = std::min(vertical ? barW : barH, trackLen);

    // Busy, total unknown: a block sliding along the track rather than a fill
    // that would have to pretend to a value nobody has. Clipped at both ends
    // instead of wrapping round - a block reappearing at one end while its
    // tail is still at the other reads as two blocks.
    if (indeterminate) {
        float blockLen = trackLen * 0.30f;
        if (blockLen < capD) blockLen = std::min(capD, trackLen);
        float start = indeterminateOffset * trackLen;
        if (start + blockLen > trackLen) blockLen = trackLen - start;
        if (blockLen <= 0.0f) return;
        ctx->SetFillPaint(gaugeColor);
        if (vertical) {
            // Vertical bars fill upwards, so the block slides up from the foot.
            const float y = barY + barH - start - blockLen;
            ctx->FillRoundedRectangle(Rect2Df(barX, y, barW, blockLen),
                                      std::min(barW, blockLen) / 2.0f);
        } else {
            ctx->FillRoundedRectangle(Rect2Df(barX + start, barY, blockLen, barH),
                                      std::min(blockLen, barH) / 2.0f);
        }
        // No value text: there is no value. The caller's own label says what
        // is happening, which is all there is to say.
        return;
    }

    // Fill. The pill keeps the bar's full corner radius at every value: just
    // above the minimum it is a full-radius circle and it grows lengthwise
    // from there (never a squashed sliver). At the exact minimum nothing is
    // drawn — or, with ShowZeroValueWarning, a circle in the warning colour
    // marks the empty gauge. With LowLevelWarning enabled the fill switches
    // to the warning colour and blinks while the value is at or below
    // LowLevelLimit (the blink timer drives warningBlinkOn).
    double ratio = ValueToRatio(currentValue);
    bool atZero = ratio <= 0.00001;
    bool lowWarn = lowLevelWarning && currentValue <= lowLevelLimit;
    bool blinkVisible = !lowWarn || warningBlinkOn;

    if (atZero) {
        if (showZeroValueWarning && blinkVisible) {
            ctx->SetFillPaint(warningColor);
            Point2Df capCenter = vertical
                ? Point2Df(barX + barW / 2.0f, barY + barH - capD / 2.0f)
                : Point2Df(barX + capD / 2.0f, barY + barH / 2.0f);
            ctx->FillCircle(capCenter, capD / 2.0f);
        }
    } else if (blinkVisible) {
        ctx->SetFillPaint(lowWarn ? warningColor : GetColorForValue(currentValue));
        const float fillLen = capD + static_cast<float>((trackLen - capD) * ratio);
        if (vertical) {
            ctx->FillRoundedRectangle(Rect2Df(barX, barY + barH - fillLen, barW, fillLen),
                                      std::min(barW, fillLen) / 2.0f);
        } else {
            ctx->FillRoundedRectangle(Rect2Df(barX, barY, fillLen, barH),
                                      std::min(fillLen, barH) / 2.0f);
        }
    }

    // The value below, where there is a below: a status line says
    // "3.2 MB of 8.0 MB" in its own label, which is more than a number
    // squeezed under a 6 px bar could ever be.
    DrawLinearValue(ctx, layout);
}

// Lit segments, and segments that fit: a gap of 2 px, less when the bar is
// too short for that.
namespace {
float SegmentGap(float length, int count) {
    return std::max(0.0f, std::min(2.0f, length / (count * 3.0f)));
}
}

void UltraCanvasGaugeDiagramElement::RenderLinearLED(IRenderContext* ctx) {
    const bool vertical = (orientation == GaugeOrientation::Vertical);
    const LinearLayout layout = ComputeLinearLayout(ctx, vertical ? 50.0f : 44.0f, true);
    DrawLinearTitle(ctx, layout);
    const float barX = layout.bar.x, barY = layout.bar.y, barW = layout.bar.width, barH = layout.bar.height;

    double ratio = ValueToRatio(currentValue);
    int litSegments = static_cast<int>(ratio * segmentCount);
    const float gap = SegmentGap(vertical ? barH : barW, segmentCount);

    for (int i = 0; i < segmentCount; i++) {
        bool lit = (i < litSegments);
        Color segColor;
        if (lit) {
            double segValue = minValue + (i + 0.5) * (maxValue - minValue) / segmentCount;
            segColor = GetColorForValue(segValue);
        } else {
            segColor = Look(Color(225, 226, 235, 255));
        }
        ctx->SetFillPaint(segColor);

        if (vertical) {
            float segH = (barH - gap * (segmentCount - 1)) / segmentCount;
            float sy = barY + barH - (i + 1) * (segH + gap) + gap;
            ctx->FillRectangle(Rect2Df(barX, sy, barW, segH));
        } else {
            float segW = (barW - gap * (segmentCount - 1)) / segmentCount;
            float sx = barX + i * (segW + gap);
            ctx->FillRectangle(Rect2Df(sx, barY, segW, barH));
        }
    }

    DrawLinearValue(ctx, layout);
}

void UltraCanvasGaugeDiagramElement::RenderLinearSegmented(IRenderContext* ctx) {
    // Bricks along the bar, and beside them a thin line to the exact value
    // (the bricks only count whole steps). Horizontal: the line above the
    // bar; vertical, which this mode now does too: the line on its left.
    const bool vertical = (orientation == GaugeOrientation::Vertical);
    const LinearLayout layout = vertical ? ComputeLinearLayout(ctx, 28.0f, true, 8.0f, 0.0f, 0.0f, 0.0f)
                                         : ComputeLinearLayout(ctx, 28.0f, true, 0.0f, 0.0f, 8.0f, 0.0f);
    DrawLinearTitle(ctx, layout);
    const float barX = layout.bar.x, barY = layout.bar.y, barW = layout.bar.width, barH = layout.bar.height;

    double ratio = ValueToRatio(currentValue);
    int litSegments = static_cast<int>(ratio * segmentCount);
    const float length = vertical ? barH : barW;
    const float gap = SegmentGap(length, segmentCount);
    const float segLen = (length - gap * (segmentCount - 1)) / segmentCount;
    const float corner = std::min(3.0f, std::min(segLen, vertical ? barW : barH) / 2.0f);

    for (int i = 0; i < segmentCount; i++) {
        bool lit = (i < litSegments);
        double segValue = minValue + (i + 0.5) * (maxValue - minValue) / segmentCount;
        Color segColor = lit ? GetColorForValue(segValue) : Look(Color(225, 226, 235, 255));
        ctx->SetFillPaint(segColor);
        if (vertical) {
            float sy = barY + barH - (i + 1) * (segLen + gap) + gap;
            ctx->FillRoundedRectangle(Rect2Df(barX, sy, barW, segLen), corner);
        } else {
            float sx = barX + i * (segLen + gap);
            ctx->FillRoundedRectangle(Rect2Df(sx, barY, segLen, barH), corner);
        }
    }

    if (layout.showExtras) {
        ctx->SetStrokePaint(gaugeColor);
        ctx->SetStrokeWidth(2.0f);
        ctx->SetLineCap(LineCap::Round);
        ctx->ClearPath();
        if (vertical) {
            const float actualY = barY + barH - static_cast<float>(barH * ratio);
            ctx->MoveTo(barX - 6.0f, barY + barH);
            ctx->LineTo(barX - 6.0f, actualY);
        } else {
            const float actualX = barX + static_cast<float>(barW * ratio);
            ctx->MoveTo(barX, barY - 6.0f);
            ctx->LineTo(actualX, barY - 6.0f);
        }
        ctx->Stroke();
    }

    DrawLinearValue(ctx, layout);
}

// The widest label an external pointer draws, for the room beside a vertical bar.
namespace {
float WidestPointerLabel(IRenderContext* ctx, const std::vector<GaugeExternalPointer>& pointers,
                         const std::string& unit, int decimals) {
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(10.0f);
    float widest = 0.0f;
    for (const auto& p : pointers) {
        if (p.label.empty()) continue;
        std::ostringstream lbl;
        lbl << std::fixed << std::setprecision(decimals) << p.value;   // locale-ok: a label the person reads
        if (!unit.empty()) lbl << " " << unit;
        lbl << " - " << p.label;
        widest = std::max(widest, static_cast<float>(ctx->GetTextLineDimensions(lbl.str()).width));
    }
    return widest;
}
}

void UltraCanvasGaugeDiagramElement::RenderLinearMultiPointer(IRenderContext* ctx) {
    const bool vertical = (orientation == GaugeOrientation::Vertical);

    // Room for the pointers, measured: horizontally their arrows and labels
    // stand above the bar; vertically they point in from the right.
    bool anyLabel = false;
    for (const auto& p : externalPointers) anyLabel = anyLabel || !p.label.empty();
    LinearLayout layout;
    if (vertical) {
        const float labels = WidestPointerLabel(ctx, externalPointers, unit, decimalPlaces);
        const float right = externalPointers.empty() ? 0.0f : 2.0f + 6.0f + (anyLabel ? 6.0f + labels : 0.0f);
        layout = ComputeLinearLayout(ctx, 50.0f, true, 0.0f, right, 0.0f, 0.0f);
    } else {
        const float top = externalPointers.empty() ? 0.0f : 2.0f + 6.0f + (anyLabel ? 22.0f : 0.0f);
        layout = ComputeLinearLayout(ctx, 28.0f, true, 0.0f, 0.0f, top, 0.0f);
    }
    DrawLinearTitle(ctx, layout);
    const float barX = layout.bar.x, barY = layout.bar.y, barW = layout.bar.width, barH = layout.bar.height;

    ctx->SetFillPaint(Look(Color(225, 226, 235, 255)));
    ctx->FillRectangle(Rect2Df(barX, barY, barW, barH));

    double ratio = ValueToRatio(currentValue);
    Color fillC = GetColorForValue(currentValue);
    ctx->SetFillPaint(fillC);
    if (vertical) {
        float fillH = static_cast<float>(barH * ratio);
        if (fillH > 1.0f) {
            ctx->FillRectangle(Rect2Df(barX, barY + barH - fillH, barW, fillH));
        }
    } else {
        float fillW = static_cast<float>(barW * ratio);
        if (fillW > 1.0f) {
            ctx->FillRectangle(Rect2Df(barX, barY, fillW, barH));
        }
    }

    if (layout.showExtras) DrawExternalPointers(ctx, barX, barY, barW, barH);
    DrawLinearValue(ctx, layout);
}

void UltraCanvasGaugeDiagramElement::RenderLinearWithArrow(IRenderContext* ctx) {
    const bool vertical = (orientation == GaugeOrientation::Vertical);
    const auto b = GetLocalBounds();
    const float arrowSize = 8.0f;

    // The arrow's label is the value, with its unit, so there is no value
    // line under the card: the label sits under its arrow (horizontal) or
    // beside it (vertical), and the room for it is measured, not a fixed
    // 60 px kept empty on the right.
    const std::string label = FormatValue(currentValue) + (unit.empty() ? "" : (" " + unit));
    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetFontWeight(FontWeight::Light);
    const Size2Di labelSize = ctx->GetTextLineDimensions(label);
    const std::string minLabel = FormatValue(minValue) + (unit.empty() ? "" : (" " + unit));
    const std::string maxLabel = FormatValue(maxValue) + (unit.empty() ? "" : (" " + unit));
    ctx->SetFontSize(9.0f);
    const float rangeLabels = static_cast<float>(std::max(ctx->GetTextLineDimensions(minLabel).width,
                                                          ctx->GetTextLineDimensions(maxLabel).width));
    LinearLayout layout;
    bool rangeLabelsShown = showLabels;
    if (vertical) {
        const float right = 2.0f + arrowSize + 4.0f + static_cast<float>(labelSize.width);
        layout = ComputeLinearLayout(ctx, 38.0f, false, showLabels ? rangeLabels + 6.0f : 0.0f, right, 0.0f, 0.0f);
        // Too narrow for both: the arrow and its value matter more than the
        // min and max beside the bar.
        if (showLabels && !layout.showExtras) {
            layout = ComputeLinearLayout(ctx, 38.0f, false, 0.0f, right, 0.0f, 0.0f);
            rangeLabelsShown = false;
        }
    } else {
        layout = ComputeLinearLayout(ctx, 28.0f, false, 0.0f, 0.0f, 0.0f,
                                     2.0f + arrowSize + 2.0f + static_cast<float>(labelSize.height));
    }
    DrawLinearTitle(ctx, layout);
    const float barX = layout.bar.x, barY = layout.bar.y, barW = layout.bar.width, barH = layout.bar.height;

    // Multicolor bar from ranges
    if (!ranges.empty()) {
        for (const auto& r : ranges) {
            double rs = ValueToRatio(r.startValue);
            double re = ValueToRatio(r.endValue);
            ctx->SetFillPaint(r.color);
            if (vertical) {
                float rsY = barY + barH - static_cast<float>(re * barH);
                float reY = barY + barH - static_cast<float>(rs * barH);
                ctx->FillRectangle(Rect2Df(barX, rsY, barW, reY - rsY));
            } else {
                float rsX = barX + static_cast<float>(rs * barW);
                float reX = barX + static_cast<float>(re * barW);
                ctx->FillRectangle(Rect2Df(rsX, barY, reX - rsX, barH));
            }
        }
    } else {
        ctx->SetFillPaint(gaugeColor);
        ctx->FillRectangle(Rect2Df(barX, barY, barW, barH));
    }

    // Arrow + label: only where the room for them was given.
    if (!layout.showExtras) return;
    double ratio = ValueToRatio(currentValue);
    float arrowX, arrowY;
    if (vertical) {
        arrowX = barX + barW + 2.0f;
        arrowY = barY + barH - static_cast<float>(ratio * barH);
    } else {
        arrowX = barX + static_cast<float>(ratio * barW);
        arrowY = barY + barH + 2.0f;
    }

    ctx->SetFillPaint(gaugeColor);
    ctx->ClearPath();
    if (vertical) {
        ctx->MoveTo(arrowX, arrowY);
        ctx->LineTo(arrowX + arrowSize, arrowY - arrowSize / 2.0f);
        ctx->LineTo(arrowX + arrowSize, arrowY + arrowSize / 2.0f);
    } else {
        ctx->MoveTo(arrowX, arrowY);
        ctx->LineTo(arrowX - arrowSize / 2.0f, arrowY + arrowSize);
        ctx->LineTo(arrowX + arrowSize / 2.0f, arrowY + arrowSize);
    }
    ctx->ClosePath();
    ctx->Fill();

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(12.0f);
    ctx->SetFontWeight(FontWeight::Light);
    ctx->SetTextPaint(Own(textColor, ByHandText));
    if (vertical) {
        // Beside the arrow, kept inside the element at the ends of the bar.
        float ly = arrowY - labelSize.height / 2.0f;
        ly = std::max(0.0f, std::min(ly, static_cast<float>(b.height) - labelSize.height));
        ctx->DrawText(label, Point2Df(arrowX + arrowSize + 4.0f, ly));
    } else {
        // Under the arrow - DrawText takes the top - and kept inside the
        // element when the arrow is at either end.
        float lx = arrowX - labelSize.width / 2.0f;
        lx = std::max(0.0f, std::min(lx, static_cast<float>(b.width) - labelSize.width));
        ctx->DrawText(label, Point2Df(lx, arrowY + arrowSize + 2.0f));
    }

    // Min/max labels for vertical mode (left side)
    if (rangeLabelsShown && vertical) {
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(9.0f);
        ctx->SetTextPaint(Look(Color(140, 140, 150, 255)));
        Size2Di dMax = ctx->GetTextLineDimensions(maxLabel);
        Size2Di dMin = ctx->GetTextLineDimensions(minLabel);
        const float maxY = std::max(0.0f, barY - dMax.height / 2.0f);
        const float minY = std::min(static_cast<float>(b.height) - dMin.height, barY + barH - dMin.height / 2.0f);
        ctx->DrawText(maxLabel, Point2Df(barX - dMax.width - 6.0f, maxY));
        ctx->DrawText(minLabel, Point2Df(barX - dMin.width - 6.0f, minY));
    }
}

// V2.1 FIX: Radio tuner - more padding, labels positioned to fit
// V2.2 FIX: Detect label overlaps and alternate stations between two label rows
//           (top row for label, bottom row for value, OR staircase if too dense)
void UltraCanvasGaugeDiagramElement::RenderLinearScale(IRenderContext* ctx) {
    const auto b = GetLocalBounds();

    // 20 px more each side so station names at the ends are not cut, and
    // the pointer's 6 px above and below the dial. Station labels and their
    // values stand in the card's margins, so they are drawn only in the full
    // card, and a row is left out when it would fall outside the element.
    const LinearLayout layout = ComputeLinearLayout(ctx, 16.0f, true, 20.0f, 20.0f, 6.0f, 6.0f);
    DrawLinearTitle(ctx, layout);
    const bool stationLabels = layout.level == 0;
    float barX = layout.bar.x;
    float barW = layout.bar.width;
    float barH = layout.bar.height;
    float barY = layout.bar.y;

    ctx->SetFillPaint(Look(Color(225, 226, 235, 255)));
    ctx->FillRoundedRectangle(Rect2Df(barX, barY, barW, barH), 4.0f);

    // V2.6: Piecewise ratio — each segment between consecutive thresholds gets equal bar width
    auto segmentRatio = [&](double val) -> double {
        if (thresholds.size() < 2) return ValueToRatio(val);
        if (val <= thresholds.front().value) return 0.0;
        if (val >= thresholds.back().value) return 1.0;
        double segCount = static_cast<double>(thresholds.size() - 1);
        for (size_t i = 0; i < thresholds.size() - 1; ++i) {
            if (val >= thresholds[i].value && val <= thresholds[i + 1].value) {
                double segPos = (val - thresholds[i].value) / (thresholds[i + 1].value - thresholds[i].value);
                return (static_cast<double>(i) + segPos) / segCount;
            }
        }
        return ValueToRatio(val);
    };

    // V2.2: Pre-compute label dimensions to detect overlaps
    struct LabelInfo {
        float centerX;
        float labelHalfW;
        float valHalfW;
        bool useUpperRow;  // staircase: alternate above/below
        bool valUpperRow;  // separate staircase for value labels below bar
    };
    std::vector<LabelInfo> labelInfos;
    labelInfos.reserve(thresholds.size());

    ctx->SetFontFamily("Sans");
    ctx->SetFontSize(10.0f);
    for (const auto& t : thresholds) {
        double ratio = segmentRatio(t.value);
        float mx = barX + static_cast<float>(ratio * barW);
        Size2Di d = ctx->GetTextLineDimensions(t.label);
        std::string valLabel = FormatValue(t.value) + (unit.empty() ? "" : (" " + unit));
        Size2Di dv = ctx->GetTextLineDimensions(valLabel);
        labelInfos.push_back({mx, d.width / 2.0f, dv.width / 2.0f, false, false});
    }

    // V2.2: Detect overlap with previous label, alternate to staircase row if needed
    // V2.6: Prefer upper row so all labels sit at Simpsons' height
    if (!labelInfos.empty()) labelInfos[0].useUpperRow = true;
    for (size_t i = 1; i < labelInfos.size(); ++i) {
        // Find last label on row 0
        float prevRow0X = 0, prevRow0HalfW = 0;
        bool foundRow0 = false;
        for (int j = static_cast<int>(i) - 1; j >= 0; --j) {
            if (!labelInfos[j].useUpperRow) {
                prevRow0X = labelInfos[j].centerX;
                prevRow0HalfW = labelInfos[j].labelHalfW;
                foundRow0 = true;
                break;
            }
        }
        float gapRow0 = foundRow0 ? (labelInfos[i].centerX - prevRow0X - prevRow0HalfW - labelInfos[i].labelHalfW) : 1e10f;

        // Find last label on row 1
        float prevRow1X = 0, prevRow1HalfW = 0;
        bool foundRow1 = false;
        for (int j = static_cast<int>(i) - 1; j >= 0; --j) {
            if (labelInfos[j].useUpperRow) {
                prevRow1X = labelInfos[j].centerX;
                prevRow1HalfW = labelInfos[j].labelHalfW;
                foundRow1 = true;
                break;
            }
        }
        float gapRow1 = foundRow1 ? (labelInfos[i].centerX - prevRow1X - prevRow1HalfW - labelInfos[i].labelHalfW) : 1e10f;

        if (gapRow1 >= 4.0f) {
            labelInfos[i].useUpperRow = true;
        } else if (gapRow0 >= 4.0f) {
            labelInfos[i].useUpperRow = false;
        } else {
            labelInfos[i].useUpperRow = (gapRow1 > gapRow0);
        }
    }

    // V2.6: Separate overlap detection for value labels below the bar
    // V2.6: Prefer upper row so value labels align with station labels
    if (!labelInfos.empty()) labelInfos[0].valUpperRow = true;
    for (size_t i = 1; i < labelInfos.size(); ++i) {
        float prevRow0X = 0, prevRow0HalfW = 0;
        bool foundRow0 = false;
        for (int j = static_cast<int>(i) - 1; j >= 0; --j) {
            if (!labelInfos[j].valUpperRow) {
                prevRow0X = labelInfos[j].centerX;
                prevRow0HalfW = labelInfos[j].valHalfW;
                foundRow0 = true;
                break;
            }
        }
        float gapRow0 = foundRow0 ? (labelInfos[i].centerX - prevRow0X - prevRow0HalfW - labelInfos[i].valHalfW) : 1e10f;

        float prevRow1X = 0, prevRow1HalfW = 0;
        bool foundRow1 = false;
        for (int j = static_cast<int>(i) - 1; j >= 0; --j) {
            if (labelInfos[j].valUpperRow) {
                prevRow1X = labelInfos[j].centerX;
                prevRow1HalfW = labelInfos[j].valHalfW;
                foundRow1 = true;
                break;
            }
        }
        float gapRow1 = foundRow1 ? (labelInfos[i].centerX - prevRow1X - prevRow1HalfW - labelInfos[i].valHalfW) : 1e10f;

        if (gapRow1 >= 4.0f) {
            labelInfos[i].valUpperRow = true;
        } else if (gapRow0 >= 4.0f) {
            labelInfos[i].valUpperRow = false;
        } else {
            labelInfos[i].valUpperRow = (gapRow1 > gapRow0);
        }
    }

    size_t idx = 0;
    for (const auto& t : thresholds) {
        double ratio = segmentRatio(t.value);
        float mx = barX + static_cast<float>(ratio * barW);
        ctx->SetFillPaint(t.color);
        ctx->FillRectangle(Rect2Df(mx - 1.0f, barY - 4.0f, 2.0f, barH + 8.0f));

        if (!t.label.empty() && showLabels && stationLabels) {
            ctx->SetFontFamily("Sans");
            ctx->SetFontSize(10.0f);
            ctx->SetTextPaint(Own(textColor, ByHandText));
            ctx->SetFontWeight(FontWeight::Bold);
            Size2Di d = ctx->GetTextLineDimensions(t.label);
            float labelX = mx - d.width / 2.0f;
            // Clamp to card bounds (not bar bounds — labels can extend over padding zone)
            if (labelX < static_cast<float>(b.x) + 2.0f) labelX = static_cast<float>(b.x) + 2.0f;
            if (labelX + d.width > static_cast<float>(b.x + b.width) - 2.0f) {
                labelX = static_cast<float>(b.x + b.width) - 2.0f - d.width;
            }
            // V2.2: Staircase Y — upper row is even higher (above bar - 24)
            float labelY = labelInfos[idx].useUpperRow ? (barY - 34.0f) : (barY - 18.0f);
            // Not over the title, not above the element.
            if (labelY >= std::max(static_cast<float>(b.y), layout.titleBottom)) {
                ctx->DrawText(t.label, Point2Df(labelX, labelY));
            }

            std::string valLabel = FormatValue(t.value) + (unit.empty() ? "" : (" " + unit));
            ctx->SetFontFamily("Sans");
            ctx->SetFontSize(9.0f);
            ctx->SetTextPaint(Look(Color(140, 140, 155, 255)));
            Size2Di dv = ctx->GetTextLineDimensions(valLabel);
            float valLabelX = mx - dv.width / 2.0f;
            if (valLabelX < static_cast<float>(b.x) + 2.0f) valLabelX = static_cast<float>(b.x) + 2.0f;
            if (valLabelX + dv.width > static_cast<float>(b.x + b.width) - 2.0f) {
                valLabelX = static_cast<float>(b.x + b.width) - 2.0f - dv.width;
            }
            // V2.2: Staircase Y for value labels too — alternate rows below bar
            float valLabelY = labelInfos[idx].valUpperRow ? (barY + barH + 38.0f) : (barY + barH + 22.0f);
            // Not over the value line, not below the element.
            const float floor = layout.showValue ? layout.valueTop : static_cast<float>(b.y + b.height);
            if (valLabelY + dv.height <= floor) {
                ctx->DrawText(valLabel, Point2Df(valLabelX, valLabelY));
            }
        }
        ++idx;
    }

    double ratio = segmentRatio(currentValue);
    float ptrX = barX + static_cast<float>(ratio * barW);
    ctx->SetFillPaint(gaugeColor);
    ctx->FillRoundedRectangle(Rect2Df(ptrX - 2.0f, barY - 6.0f, 4.0f, barH + 12.0f), 2.0f);

    DrawLinearValue(ctx, layout);
}

// V2.7.0: Configurable round-gauge renderer.
//   The CircularRing now honours a small style system so a dedicated demo tab can
//   showcase the breadth of round gauges:
//     * ringThickness     — width of the indicator (slider-driven)
//     * ringStyle         — SolidArc | Segmented | Dashed
//     * ringSegmentStyle  — Bars | Dots | Blocks (shape of each segment)
//     * fillStyle         — NoFill | StraightLevel | WavedLevel (liquid disc fill)
//     * trackColor        — colour of the unfilled portion
//   Order of drawing: liquid fill (behind) → track → value indicator → centre text.
void UltraCanvasGaugeDiagramElement::RenderCircularRing(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    const auto b = GetLocalBounds();

    // Liquid fill sits on the disc surface, inside the indicator ring.
    if (fillStyle != GaugeFillStyle::NoFill) {
        float innerR = std::max(6.0f, radius - ringThickness - 3.0f);
        DrawRingLiquidFill(ctx, center, innerR);
    }

    DrawRingTrackAndValue(ctx, center, radius);

    // The ring alone (SetRingValueText(false)): a centre label or icon,
    // when one is set, sits in the middle by itself.
    if (!ringValueText) {
        if (ringCenterContent == GaugeRingCenterContent::TextLabel && !ringCenterLabel.empty()) {
            const float innerR = std::max(4.0f, radius - ringThickness);
            ctx->SetFontFamily("Sans");
            ctx->SetFontWeight(FontWeight::Bold);
            ctx->SetTextPaint(Own(textColor, ByHandText));
            ctx->SetFontSize(std::min(13.0f, std::max(7.0f, innerR * 0.7f)));
            const Size2Di ld = ctx->GetTextLineDimensions(ringCenterLabel);
            ctx->DrawText(ringCenterLabel, Point2Df(center.x - ld.width / 2.0f, center.y - ld.height / 2.0f));
        } else if (ringCenterContent == GaugeRingCenterContent::Icon) {
            DrawRingCenterIcon(ctx, center, std::min(13.0f, std::max(4.0f, radius - ringThickness)));
        }
    } else
    // Centre value text. When a liquid fill covers the disc the configured
    // textColor is used as-is (the demo picks a contrasting colour per card).
    {
        std::string label = FormatValue(currentValue) + (unit.empty() ? "" : unit);
        ctx->SetFontFamily("Sans");
        ctx->SetTextPaint(Own(textColor, ByHandText));
        ctx->SetFontWeight(FontWeight::Light);

        // V2.7.1: Scale the value text to the ring so it always fits inside the
        // open centre. Start from a radius-proportional size, then measure and
        // shrink if the rendered width would spill past the inner diameter.
        float innerR   = std::max(8.0f, radius - ringThickness);
        float fontSize = std::min(40.0f, std::max(10.0f, innerR * 0.78f));
        ctx->SetFontSize(fontSize);
        Size2Di d = ctx->GetTextLineDimensions(label);
        float maxTextW = innerR * 1.7f;   // fit within the inner circle with margin
        if (d.width > maxTextW && d.width > 0) {
            fontSize = std::max(8.0f, fontSize * (maxTextW / static_cast<float>(d.width)));
            ctx->SetFontSize(fontSize);
            d = ctx->GetTextLineDimensions(label);
        }

        // When a centre icon/label is shown the value is lifted to make room,
        // so the value + content read as a single vertically-centred stack.
        bool hasContent =
            (ringCenterContent == GaugeRingCenterContent::TextLabel && !ringCenterLabel.empty()) ||
            (ringCenterContent == GaugeRingCenterContent::Icon);
        float valueTop = center.y - d.height / 2.0f;
        if (hasContent) valueTop -= d.height * 0.32f;
        ctx->DrawText(label, Point2Df(center.x - d.width / 2.0f, valueTop));

        if (ringCenterContent == GaugeRingCenterContent::TextLabel && !ringCenterLabel.empty()) {
            ctx->SetFontSize(std::min(13.0f, std::max(9.0f, fontSize * 0.5f)));
            ctx->SetFontWeight(FontWeight::Bold);
            ctx->SetTextPaint(Own(textColor, ByHandText));
            Size2Di ld = ctx->GetTextLineDimensions(ringCenterLabel);
            ctx->DrawText(ringCenterLabel,
                          Point2Df(center.x - ld.width / 2.0f, valueTop + d.height + 6.0f));
        } else if (ringCenterContent == GaugeRingCenterContent::Icon) {
            DrawRingCenterIcon(ctx, Point2Df(center.x, valueTop + d.height + 12.0f), 13.0f);
        }
    }

    // A compact ring has no room for a title.
    if (!title.empty() && !ringCompact) {
        DrawTitleText(ctx, Point2Df(center.x, static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }
}

// Health-band colour for a 0..1 value ratio: green (high) -> yellow -> orange
// -> red (low). The 30%..70% band fades smoothly between yellow and green so
// the indicator "turns into yellow" as the value drops.
static Color RingValueBandColor(double ratio) {
    auto lerp = [](const Color& a, const Color& b, float t) {
        return Color(static_cast<uint8_t>(a.r + (b.r - a.r) * t),
                     static_cast<uint8_t>(a.g + (b.g - a.g) * t),
                     static_cast<uint8_t>(a.b + (b.b - a.b) * t), 255);
    };
    const Color green (40, 200, 80, 255);
    const Color yellow(240, 210, 40, 255);
    const Color orange(245, 150, 40, 255);
    const Color red   (230, 55, 45, 255);
    double pct = ratio * 100.0;
    if (pct >= 70.0) return green;                                   // 100..70%
    if (pct >= 30.0) return lerp(yellow, green,
                                 static_cast<float>((pct - 30.0) / 40.0)); // 69..30%
    if (pct >= 11.0) return orange;                                 // 29..11%
    return red;                                                     // <=10%
}

// Draws the unfilled track plus the value indicator using the active ring style.
void UltraCanvasGaugeDiagramElement::DrawRingTrackAndValue(
    IRenderContext* ctx, const Point2Df& center, float radius) {
    // Ring zero/null position is configurable (default -90° = 12 o'clock); the
    // indicator always fills a full 360° clockwise from there.
    const float startRad = static_cast<float>(ringStartAngleDeg * M_PI / 180.0);
    const float sweep    = static_cast<float>(2.0 * M_PI);     // full 360°
    const float endRad   = startRad + sweep;
    const double ratio   = std::max(0.0, std::min(1.0, ValueToRatio(currentValue)));
    const Color fillC    = ringValueColorBands ? RingValueBandColor(ratio)
                                               : GetColorForValue(currentValue);
    const float thickness = ringThickness;

    // When faded, lit portions of the indicator use a soft lightened gradient
    // instead of the flat colour; the track stays as configured.
    std::shared_ptr<IPaintPattern> fadePat = ringFaded ? MakeFadedPaint(ctx, fillC, center, radius) : nullptr;
    auto setLitStroke = [&]() {
        if (fadePat) ctx->SetStrokePaint(fadePat); else ctx->SetStrokePaint(fillC);
    };

    if (ringStyle == GaugeRingStyle::SolidArc) {
        // Continuous track + rounded value arc.
        DrawArcSection(ctx, center, radius, startRad, endRad, Own(trackColor, ByHandTrack), thickness);
        if (ratio > 0.0001) {
            float fillEnd = startRad + static_cast<float>(ratio * sweep);
            ctx->ClearPath();
            ctx->Arc(center.x, center.y, radius, startRad, fillEnd);
            setLitStroke();
            ctx->SetStrokeWidth(thickness);
            ctx->SetLineCap(LineCap::Round);
            ctx->Stroke();
        }
        return;
    }

    if (ringStyle == GaugeRingStyle::Spectrum) {
        // A smooth fade through up to 100 user colours. The whole ring shows the
        // colour scale faintly (the available indication range); the arc up to the
        // current value is drawn at full opacity, so the leading-edge colour
        // pinpoints the value among up to 100 distinct levels.
        const int stopCount = std::max(2, static_cast<int>(ringGradientColors.size()));
        const int steps = std::max(stopCount, 120);   // enough sub-arcs for a smooth blend
        const float segSweep = sweep / static_cast<float>(steps);
        const float overlap  = segSweep * 0.6f;        // overlap butt-capped arcs to hide seams
        for (int i = 0; i < steps; i++) {
            float s = startRad + i * segSweep;
            float e = s + segSweep + overlap;
            double t = (i + 0.5) / static_cast<double>(steps);
            Color col = SampleGradientColor(t);
            if (t > ratio) col.a = static_cast<uint8_t>(col.a * 0.20f);  // faint scale past the value
            ctx->ClearPath();
            ctx->Arc(center.x, center.y, radius, s, e);
            ctx->SetStrokePaint(col);
            ctx->SetStrokeWidth(thickness);
            ctx->SetLineCap(LineCap::Butt);
            ctx->Stroke();
        }
        // Round the lit leading edge so the value tip reads cleanly.
        if (ratio > 0.0001) {
            float tipEnd = startRad + static_cast<float>(ratio * sweep);
            ctx->ClearPath();
            ctx->Arc(center.x, center.y, radius, std::max(startRad, tipEnd - segSweep), tipEnd);
            ctx->SetStrokePaint(SampleGradientColor(ratio));
            ctx->SetStrokeWidth(thickness);
            ctx->SetLineCap(LineCap::Round);
            ctx->Stroke();
        }
        return;
    }

    if (ringStyle == GaugeRingStyle::SegmentedRing) {
        // A few chunky arc segments around the circle (the battery / activity-ring
        // look). Honours: segment count, rounded vs sharp ends, and an optional
        // border drawn as a slightly wider outline beneath each segment.
        int count = std::max(4, ringSegmentCount);   // floor of 4 (matches SetRingSegmentCount)
        int litCount = static_cast<int>(std::ceil(ratio * count - 1e-6));
        LineCap cap = ringSegmentRounded ? LineCap::Round : LineCap::Butt;
        float gapFrac = 0.30f;                       // generous gaps between chunks
        float segSweep = sweep / static_cast<float>(count);
        float gap = segSweep * gapFrac;
        float borderW = ringBorder ? std::max(1.5f, thickness * 0.16f) : 0.0f;
        // V2.9.1: rounded caps overhang the arc endpoints by the stroke's cap
        // radius (the border pass is wider by borderW per side). Inset the
        // endpoints by that overhang — converted to radians at this radius —
        // so each chunk stays inside its segment slot instead of spilling
        // into, and overlapping, its neighbours.
        float capInset = (cap == LineCap::Round)
            ? (thickness * 0.5f + borderW) / radius : 0.0f;
        for (int i = 0; i < count; i++) {
            float s = startRad + i * segSweep + gap * 0.5f + capInset;
            float e = startRad + (i + 1) * segSweep - gap * 0.5f - capInset;
            if (e < s) {   // caps ate the whole slot: collapse to a round dot
                float mid = startRad + (i + 0.5f) * segSweep;
                s = mid - 1e-3f;
                e = mid + 1e-3f;
            }
            bool lit = (i < litCount);
            if (borderW > 0.0f) {
                ctx->ClearPath();
                ctx->Arc(center.x, center.y, radius, s, e);
                ctx->SetStrokePaint(Own(ringBorderColor, ByHandRingBorder));
                ctx->SetStrokeWidth(thickness + 2.0f * borderW);
                ctx->SetLineCap(cap);
                ctx->Stroke();
            }
            ctx->ClearPath();
            ctx->Arc(center.x, center.y, radius, s, e);
            if (lit) setLitStroke(); else ctx->SetStrokePaint(Own(trackColor, ByHandTrack));
            ctx->SetStrokeWidth(thickness);
            ctx->SetLineCap(cap);
            ctx->Stroke();
        }
        return;
    }

    // ----- Segmented / Dashed: a series of discrete marks around the circle -----
    int count = std::max(4, ringSegmentCount);
    int litCount = static_cast<int>(std::ceil(ratio * count - 1e-6));

    if (ringSegmentStyle == GaugeRingSegmentStyle::Blocks) {
        // Chunky rounded arc blocks with a small gap between them.
        float gapFrac = (ringStyle == GaugeRingStyle::Dashed) ? 0.55f : 0.25f;
        float segSweep = sweep / static_cast<float>(count);
        float gap = segSweep * gapFrac;
        // V2.9.1: same rounded-cap overhang correction as SegmentedRing above,
        // so thick blocks don't bleed past their slot and overlap neighbours.
        float capInset = (thickness * 0.5f) / radius;
        for (int i = 0; i < count; i++) {
            float s = startRad + i * segSweep + gap * 0.5f + capInset;
            float e = startRad + (i + 1) * segSweep - gap * 0.5f - capInset;
            if (e < s) {   // caps ate the whole slot: collapse to a round dot
                float mid = startRad + (i + 0.5f) * segSweep;
                s = mid - 1e-3f;
                e = mid + 1e-3f;
            }
            ctx->ClearPath();
            ctx->Arc(center.x, center.y, radius, s, e);
            if (i < litCount) setLitStroke(); else ctx->SetStrokePaint(Own(trackColor, ByHandTrack));
            ctx->SetStrokeWidth(thickness);
            ctx->SetLineCap(LineCap::Round);
            ctx->Stroke();
        }
    } else if (ringSegmentStyle == GaugeRingSegmentStyle::Bars) {
        // Thin radial bars / ticks (tachymeter look). Bars straddle the radius.
        float halfLen = thickness * 0.5f + 4.0f;
        float barW = std::max(1.5f, (2.0f * static_cast<float>(M_PI) * radius)
                                    / static_cast<float>(count) * 0.45f);
        for (int i = 0; i < count; i++) {
            float a = startRad + (i + 0.5f) * (sweep / static_cast<float>(count));
            float cosA = std::cos(a), sinA = std::sin(a);
            float ix = center.x + (radius - halfLen) * cosA;
            float iy = center.y + (radius - halfLen) * sinA;
            float ox = center.x + (radius + halfLen) * cosA;
            float oy = center.y + (radius + halfLen) * sinA;
            if (i < litCount) setLitStroke(); else ctx->SetStrokePaint(Own(trackColor, ByHandTrack));
            ctx->SetStrokeWidth(barW);
            ctx->SetLineCap(LineCap::Butt);
            ctx->ClearPath();
            ctx->MoveTo(ix, iy);
            ctx->LineTo(ox, oy);
            ctx->Stroke();
        }
    } else { // Dots
        float dotR = std::max(2.0f, thickness * 0.5f);
        // A small outline around each dot makes them read crisply, especially
        // the lit value-coloured dots against the pale track dots.
        float borderW = std::max(1.0f, dotR * 0.22f);
        for (int i = 0; i < count; i++) {
            float a = startRad + (i + 0.5f) * (sweep / static_cast<float>(count));
            Point2Df p(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
            Color dotColor = (i < litCount) ? fillC : Own(trackColor, ByHandTrack);
            ctx->DrawFilledCircle(p, dotR, dotColor, Own(ringBorderColor, ByHandRingBorder), borderW);
        }
    }
}

// Fills the disc surface up to the current value, clipped to a circle, with either
// a flat (StraightLevel) or sinusoidal (WavedLevel) surface — the liquid-gauge look.
void UltraCanvasGaugeDiagramElement::DrawRingLiquidFill(
    IRenderContext* ctx, const Point2Df& center, float innerRadius) {
    double ratio = std::max(0.0, std::min(1.0, ValueToRatio(currentValue)));
    Color fillC = GetColorForValue(currentValue);
    // Faded fill: a soft two-tone gradient across the disc (light tint -> darker
    // shade) so the liquid clearly reads as faded. A flat lightened colour (the
    // old behaviour) showed no visible fading.
    std::shared_ptr<IPaintPattern> fillFadePat =
        fillFaded ? MakeFadedPaint(ctx, fillC, center, innerRadius) : nullptr;

    ctx->PushState();
    // Clip everything that follows to the inner disc.
    ctx->ClearPath();
    ctx->Circle(center.x, center.y, innerRadius);
    ctx->ClipPath();

    // Soft track behind the liquid so an empty area still reads as a disc.
    Color discBg = Own(trackColor, ByHandTrack);
    discBg.a = 60;
    ctx->SetFillPaint(discBg);
    ctx->FillCircle(center, innerRadius);

    float top = center.y - innerRadius;
    float bottom = center.y + innerRadius;
    float level = bottom - static_cast<float>(ratio) * (bottom - top);
    float left = center.x - innerRadius - 4.0f;
    float right = center.x + innerRadius + 4.0f;

    float amp = (fillStyle == GaugeFillStyle::WavedLevel)
                ? std::max(3.0f, innerRadius * 0.10f) : 0.0f;
    float wavelength = std::max(20.0f, innerRadius); // ~2 crests across the disc

    if (fillFadePat) ctx->SetFillPaint(fillFadePat); else ctx->SetFillPaint(fillC);
    ctx->ClearPath();
    ctx->MoveTo(left, bottom + 4.0f);
    ctx->LineTo(left, level);
    if (amp > 0.0f) {
        const int steps = 48;
        for (int i = 0; i <= steps; i++) {
            float x = left + (right - left) * (static_cast<float>(i) / steps);
            float phase = (x - left) / wavelength * 2.0f * static_cast<float>(M_PI);
            float y = level + amp * std::sin(phase);
            ctx->LineTo(x, y);
        }
    } else {
        ctx->LineTo(right, level);
    }
    ctx->LineTo(right, bottom + 4.0f);
    ctx->ClosePath();
    ctx->Fill();

    ctx->PopState();
}

// Draws a small built-in icon glyph centred at `center`, sized so its height is
// roughly `size` pixels. Used as round-gauge centre content beneath the value.
// The glyph is tinted with the current value colour to match the indicator.
void UltraCanvasGaugeDiagramElement::DrawRingCenterIcon(
    IRenderContext* ctx, const Point2Df& center, float size) {
    Color c = GetColorForValue(currentValue);

    if (ringCenterIcon == GaugeRingIcon::Battery) {
        // Horizontal battery: body outline + terminal nub + a level fill that
        // tracks the current value.
        float h = size;
        float w = h * 2.0f;
        float x = center.x - (w + 3.0f) / 2.0f;  // include the terminal in centring
        float y = center.y - h / 2.0f;
        float termW = std::max(2.0f, h * 0.22f);
        float termH = h * 0.5f;

        ctx->SetStrokePaint(c);
        ctx->SetStrokeWidth(std::max(1.2f, h * 0.12f));
        ctx->DrawRoundedRectangle(Rect2Df(x, y, w, h), std::max(1.5f, h * 0.16f));

        ctx->SetFillPaint(c);
        ctx->FillRectangle(Rect2Df(x + w + 1.0f, y + (h - termH) / 2.0f, termW, termH));

        float pad = std::max(1.5f, h * 0.18f);
        double ratio = std::max(0.0, std::min(1.0, ValueToRatio(currentValue)));
        float fillW = (w - 2.0f * pad) * static_cast<float>(ratio);
        if (fillW > 0.5f) {
            ctx->SetFillPaint(c);
            ctx->FillRectangle(Rect2Df(x + pad, y + pad, fillW, h - 2.0f * pad));
        }
    } else { // Bolt
        float cx = center.x, cy = center.y;
        float s = size / 12.0f;  // scale relative to the original 24px bolt
        ctx->SetFillPaint(c);
        ctx->ClearPath();
        ctx->MoveTo(cx - 5.0f * s, cy - 12.0f * s);
        ctx->LineTo(cx + 3.0f * s, cy - 2.0f * s);
        ctx->LineTo(cx - 1.0f * s, cy);
        ctx->LineTo(cx + 5.0f * s, cy + 12.0f * s);
        ctx->LineTo(cx - 3.0f * s, cy + 2.0f * s);
        ctx->LineTo(cx + 1.0f * s, cy);
        ctx->ClosePath();
        ctx->Fill();
    }
}

// Builds a soft diagonal linear gradient that runs from a lightened tint of the
// base colour to the full colour across the element bounds. Used for the "faded"
// ring look — strokes/segments at different positions pick up different shades,
// giving a gentle two-tone sweep around the ring.
std::shared_ptr<IPaintPattern> UltraCanvasGaugeDiagramElement::MakeFadedPaint(
    IRenderContext* ctx, const Color& base, const Point2Df& center, float radius) const {
    // A diagonal two-tone sweep from a pale tint to a darker shade of the base
    // colour. The gradient spans the gauge circle (not the whole element), so the
    // full light->dark range is actually visible across the ring/disc — spanning
    // the element bounds previously left only a near-uniform sliver on the ring.
    std::vector<GradientStop> stops{
        GradientStop(0.0, base.Lighten(0.70f)),
        GradientStop(1.0, base.Darken(0.30f)),
    };
    return ctx->CreateLinearGradientPattern(
        static_cast<double>(center.x - radius), static_cast<double>(center.y - radius),
        static_cast<double>(center.x + radius), static_cast<double>(center.y + radius),
        stops);
}

// Linear-interpolates the Spectrum colour list at t in [0,1]. With N colours the
// stops sit at 0, 1/(N-1), ... 1, so the ring fades smoothly through all of them.
Color UltraCanvasGaugeDiagramElement::SampleGradientColor(double t) const {
    if (ringGradientColors.empty()) return gaugeColor;
    if (ringGradientColors.size() == 1) return ringGradientColors.front();
    t = std::max(0.0, std::min(1.0, t));
    const int last = static_cast<int>(ringGradientColors.size()) - 1;
    double pos = t * last;
    int i = static_cast<int>(std::floor(pos));
    if (i >= last) return ringGradientColors.back();
    double f = pos - i;
    const Color& a = ringGradientColors[i];
    const Color& b = ringGradientColors[i + 1];
    auto lerp = [f](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(std::lround(x + (static_cast<double>(y) - x) * f));
    };
    return Color(lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a));
}

// V2.1 FIX: Battery title at top with reserved space, bolt + percent visible
void UltraCanvasGaugeDiagramElement::RenderBattery(IRenderContext* ctx) {
    const auto b = GetLocalBounds();

    // Title at top FIRST
    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(static_cast<float>(b.x + b.width / 2),
                                     static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    float topReserved = kPaddingTop + (title.empty() ? 0.0f : kTitleHeight + 12.0f);
    float bottomReserved = kPaddingBottom + kValueHeight + 4.0f;
    float availH = static_cast<float>(b.height) - topReserved - bottomReserved;

    float batW = std::min(static_cast<float>(b.width) - 2.0f * kPaddingSide, 180.0f);
    float batH = std::min(availH - 8.0f, 90.0f);
    float batX = static_cast<float>(b.x) + (static_cast<float>(b.width) - batW) / 2.0f;
    float batY = static_cast<float>(b.y) + topReserved + (availH - batH) / 2.0f;
    float terminalW = 6.0f;
    float terminalH = batH / 3.0f;

    double ratio = ValueToRatio(currentValue);

    ctx->SetStrokePaint(Look(Color(180, 180, 195, 255)));
    ctx->SetStrokeWidth(2.0f);
    ctx->DrawRoundedRectangle(Rect2Df(batX, batY, batW, batH), 4.0f);

    ctx->SetFillPaint(Look(Color(180, 180, 195, 255)));
    ctx->FillRectangle(Rect2Df(batX + batW, batY + (batH - terminalH) / 2.0f, terminalW, terminalH));

    Color fillC = GetColorForValue(currentValue);
    if (ranges.empty()) {
        if (ratio < 0.2) fillC = Color(255, 80, 80, 255);
        else if (ratio < 0.5) fillC = Color(255, 190, 60, 255);
        else fillC = Color(80, 200, 120, 255);
    }

    float fillMargin = 4.0f;

    if (batteryStyle == GaugeBatteryStyle::BarPointer) {
        float fillW = (batW - 2.0f * fillMargin) * static_cast<float>(ratio);
        if (fillW > 0.5f) {
            ctx->SetFillPaint(fillC);
            ctx->FillRectangle(Rect2Df(batX + fillMargin, batY + fillMargin,
                                       fillW, batH - 2.0f * fillMargin));
        }
    } else {
        int segs = std::max(2, segmentCount);
        int litSegs = static_cast<int>(ratio * segs);
        float gap = 2.0f;
        float segW = (batW - 2.0f * fillMargin - gap * (segs - 1)) / segs;
        for (int i = 0; i < segs; i++) {
            if (i < litSegs) ctx->SetFillPaint(fillC);
            else ctx->SetFillPaint(Look(Color(225, 226, 235, 255)));
            float sx = batX + fillMargin + i * (segW + gap);
            ctx->FillRectangle(Rect2Df(sx, batY + fillMargin, segW, batH - 2.0f * fillMargin));
        }
    }

    // Bolt
    if (showBolt && ratio > 0.1) {
        float cx = batX + batW / 2.0f;
        float cy = batY + batH / 2.0f;
        ctx->SetFillPaint(Color(255, 255, 255, 220));
        ctx->ClearPath();
        ctx->MoveTo(cx - 5.0f, cy - 12.0f);
        ctx->LineTo(cx + 3.0f, cy - 2.0f);
        ctx->LineTo(cx - 1.0f, cy);
        ctx->LineTo(cx + 5.0f, cy + 12.0f);
        ctx->LineTo(cx - 3.0f, cy + 2.0f);
        ctx->LineTo(cx + 1.0f, cy);
        ctx->ClosePath();
        ctx->Fill();
    }

    // Percent below
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(0) << (ratio * 100.0) << "%";
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - 4.0f;
    DrawValueText(ctx, oss.str(),
                  Point2Df(static_cast<float>(b.x + b.width / 2), valueY),
                  16.0f, Own(textColor, ByHandText));
}

// V2.1 FIX: Thermometer with proper layout for tube + bulb + value below
void UltraCanvasGaugeDiagramElement::RenderThermometer(IRenderContext* ctx) {
    const auto b = GetLocalBounds();

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(static_cast<float>(b.x + b.width / 2),
                                     static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    float topReserved = kPaddingTop + (title.empty() ? 0.0f : kTitleHeight + 8.0f);
    float bottomReserved = kPaddingBottom + kValueHeight + 4.0f;

    float bulbR = 18.0f;
    float tubeW = 22.0f;
    float availH = static_cast<float>(b.height) - topReserved - bottomReserved;
    float tubeH = availH - bulbR * 2.0f - 6.0f;
    float tubeX = static_cast<float>(b.x + b.width / 2) - tubeW / 2.0f;
    float tubeY = static_cast<float>(b.y) + topReserved;
    float bulbY = tubeY + tubeH;

    double ratio = ValueToRatio(currentValue);
    float fillH = static_cast<float>(tubeH * ratio);

    ctx->SetStrokePaint(Look(Color(180, 180, 195, 255)));
    ctx->SetStrokeWidth(1.2f);
    ctx->DrawRoundedRectangle(Rect2Df(tubeX, tubeY, tubeW, tubeH), 6.0f);

    ctx->SetStrokePaint(Look(Color(180, 180, 195, 255)));
    ctx->DrawCircle(Point2Df(tubeX + tubeW / 2.0f, bulbY + bulbR), bulbR);

    // Fill
    Color fillC = GetColorForValue(currentValue);
    ctx->SetFillPaint(fillC);
    float fillStartY = tubeY + tubeH - fillH;
    ctx->FillRectangle(Rect2Df(tubeX + 3.0f, fillStartY, tubeW - 6.0f, fillH));
    ctx->FillCircle(Point2Df(tubeX + tubeW / 2.0f, bulbY + bulbR), bulbR - 3.0f);

    if (showLabels) {
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(9.0f);
        ctx->SetTextPaint(Look(Color(140, 140, 150, 255)));
        int marks = std::max(2, majorTickCount);
        for (int i = 0; i <= marks; i++) {
            double val = minValue + (maxValue - minValue) * i / marks;
            float my = tubeY + tubeH - static_cast<float>(static_cast<double>(tubeH) * i / marks);
            ctx->SetStrokePaint(Look(Color(180, 180, 195, 200)));
            ctx->SetStrokeWidth(0.8f);
            ctx->ClearPath();
            ctx->MoveTo(tubeX + tubeW + 2.0f, my);
            ctx->LineTo(tubeX + tubeW + 7.0f, my);
            ctx->Stroke();
            std::string lbl = FormatValue(val) + (unit.empty() ? "" : "\xC2\xB0");
            Size2Di ld = ctx->GetTextLineDimensions(lbl);
            ctx->DrawText(lbl, Point2Df(tubeX + tubeW + 11.0f, my - ld.height / 2.0f));
        }
    }

    // Value below bulb
    std::string vt = FormatValue(currentValue) + (unit.empty() ? "" : (" " + unit));
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - 4.0f;
    DrawValueText(ctx, vt,
                  Point2Df(static_cast<float>(b.x + b.width / 2), valueY),
                  13.0f, Own(textColor, ByHandText));
}

// V2.1 FIX: Cylinder with proper layout - title top, cylinder middle, value bottom
// V2.2 FIX: Increased top reservation so title isn't covered by top ellipse arc
void UltraCanvasGaugeDiagramElement::RenderCylinder(IRenderContext* ctx) {
    const auto b = GetLocalBounds();

    if (!title.empty()) {
        DrawTitleText(ctx, Point2Df(static_cast<float>(b.x + b.width / 2),
                                     static_cast<float>(b.y) + kPaddingTop - kTitleRaise));
    }

    // V2.2: Add extra space to clear the top ellipse rim above cylY
    float topReserved = kPaddingTop + (title.empty() ? 0.0f : kTitleHeight + 20.0f);
    float bottomReserved = kPaddingBottom + kValueHeight + 4.0f;
    float availH = static_cast<float>(b.height) - topReserved - bottomReserved;

    float cylW = std::min(static_cast<float>(b.width) - 2.0f * kPaddingSide, 100.0f);
    float cylH = availH;
    float cylX = static_cast<float>(b.x + b.width / 2) - cylW / 2.0f;
    float cylY = static_cast<float>(b.y) + topReserved;
    float ellipseH = 16.0f;

    double ratio = ValueToRatio(currentValue);

    ctx->SetStrokePaint(Look(Color(180, 180, 195, 255)));
    ctx->SetStrokeWidth(1.0f);
    ctx->DrawRoundedRectangle(Rect2Df(cylX, cylY, cylW, cylH), ellipseH / 2.0f);

    Color fillC = GetColorForValue(currentValue);
    float fillH = static_cast<float>((cylH - ellipseH) * ratio);
    if (fillH > 0.5f) {
        Color fillDark(
            static_cast<uint8_t>(std::max(0, static_cast<int>(fillC.r) - 30)),
            static_cast<uint8_t>(std::max(0, static_cast<int>(fillC.g) - 30)),
            static_cast<uint8_t>(std::max(0, static_cast<int>(fillC.b) - 30)),
            fillC.a);
        float fillTop = cylY + cylH - ellipseH - fillH;
        ctx->SetFillPaint(fillC);
        ctx->FillRectangle(Rect2Df(cylX, fillTop + ellipseH / 2.0f, cylW, fillH));
        ctx->SetFillPaint(fillDark);
        ctx->FillEllipse(Rect2Df(cylX, fillTop, cylW, ellipseH));
        ctx->SetFillPaint(fillC);
        ctx->FillEllipse(Rect2Df(cylX, cylY + cylH - ellipseH, cylW, ellipseH));
    }

    // Value label at bottom (clear position)
    std::string vt = FormatValue(currentValue) + (unit.empty() ? "" : (" " + unit));
    float valueY = static_cast<float>(b.y + b.height) - kPaddingBottom - 4.0f;
    DrawValueText(ctx, vt,
                  Point2Df(static_cast<float>(b.x + b.width / 2), valueY),
                  13.0f, Own(textColor, ByHandText));
}

// V2.1 FIX: Digital - value centered, title at bottom (LCD style)
void UltraCanvasGaugeDiagramElement::RenderDigital(IRenderContext* ctx) {
    const auto b = GetLocalBounds();
    float margin = 8.0f;
    float dispX = static_cast<float>(b.x) + margin;
    float dispY = static_cast<float>(b.y) + margin;
    float dispW = static_cast<float>(b.width) - 2.0f * margin;
    float dispH = static_cast<float>(b.height) - 2.0f * margin;

    ctx->SetFillPaint(Color(20, 20, 25, 240));
    ctx->FillRoundedRectangle(Rect2Df(dispX, dispY, dispW, dispH), 6.0f);

    if (showGlow) {
        Color glowC = GetColorForValue(currentValue);
        Color softGlow(glowC.r, glowC.g, glowC.b, 25);
        ctx->SetFillPaint(softGlow);
        ctx->FillRoundedRectangle(Rect2Df(dispX + 2.0f, dispY + 2.0f, dispW - 4.0f, dispH - 4.0f), 4.0f);
    }

    std::string displayText;
    if (digitalClock) {
        displayText = FormatGaugeClockTime(LocalNow(), clockHours == GaugeClockHours::Twelve ? GaugeClockHours::Twelve
                                                                                               : GaugeClockHours::TwentyFour,
                                           clockSeconds);
    } else {
        displayText = FormatValue(currentValue);
        if (!unit.empty()) displayText += " " + unit;
    }

    Color dispColor = GetColorForValue(currentValue);
    // No ranges: clock uses the configured gauge colour (so an LED green/red can
    // be picked); a plain numeric readout keeps the classic cyan.
    if (ranges.empty()) dispColor = digitalClock ? gaugeColor : Color(0, 180, 255, 255);

    // V2.1 FIX: Better font sizing logic with title space reservation
    float titleSpace = title.empty() ? 0.0f : 18.0f;
    float fontSize = std::min(dispH - 24.0f - titleSpace, 44.0f);
    ctx->SetFontFamily(digitalFontFamily);
    ctx->SetFontSize(fontSize);
    ctx->SetFontWeight(FontWeight::Light);
    ctx->SetTextPaint(dispColor);
    Size2Di dims = ctx->GetTextLineDimensions(displayText);

    while (dims.width > dispW - 16.0f && fontSize > 10.0f) {
        fontSize -= 2.0f;
        ctx->SetFontSize(fontSize);
        dims = ctx->GetTextLineDimensions(displayText);
    }

    // Center vertically with offset for title
    float textY = dispY + (dispH - titleSpace - dims.height) / 2.0f;
    ctx->DrawText(displayText, Point2Df(dispX + (dispW - dims.width) / 2.0f, textY));

    if (!title.empty()) {
        ctx->SetFontFamily("Sans");
        ctx->SetFontSize(10.0f);
        ctx->SetTextPaint(Look(Color(140, 140, 150, 255)));
        ctx->SetFontWeight(FontWeight::Normal);
        Size2Di td = ctx->GetTextLineDimensions(title);
        ctx->DrawText(title, Point2Df(
            dispX + (dispW - td.width) / 2.0f,
            dispY + dispH - 22.0f));
    }
}

// =============================================================================
// FACTORY FUNCTION
// =============================================================================

std::shared_ptr<UltraCanvasGaugeDiagramElement> CreateGaugeDiagramElement(
    const std::string& id, long x, long y, long width, long height) {
    return std::make_shared<UltraCanvasGaugeDiagramElement>(id, x, y, width, height);
}

} // namespace UltraCanvas