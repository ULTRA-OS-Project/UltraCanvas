// Plugins/Gauges/UltraCanvasGaugeDiagramElement.h
// Comprehensive gauge element supporting analog, digital, progress, and specialized gauge modes
// Version: 2.8.0 - the clock's designs: SetClockDesign (GaugeClockDesign, UltraCanvasGaugeClockDesigns.h),
//                  SetClockSeconds, SetClockHours, SetClockCompact; a clock is drawn again when the
//                  second (without seconds the minute) changes, at most a fifth of a second late
// Version: 2.7.0 - follows the theme: in a dark one its neutral greys and the default text,
//                  background, track and clock colours take the dark look
//                  (UltraCanvasTheme::ForDarkLook); a colour set by hand is kept
// Version: 2.6.0 - LinearBar's track takes SetTrackColor too
// Version: 2.5.0 - SetRingCompact / SetRingValueText: CircularRing as a small inline marker
// Version: 2.4.0 - SetClockHandColor / SetClockTickColor: an analog clock on a dark face
// Version: 2.3.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
// V2.3.0 changelog: the six linear (bar) modes fit the box they are given.
//   One layout for all of them: the full card (title, bar, value line) where
//   there is room, then a tight one, then the bar alone - nothing is drawn
//   outside the element any more, in either orientation. LinearSegmented runs
//   vertically too; LinearWithArrow's label sits under its arrow and carries
//   the unit; MultiPointer and WithArrow no longer keep 80 / 60 px empty on
//   the right. The value is clamped to the range whenever the range changes,
//   not only when the value is set: SetValue(150) then SetMaxValue(200) shows
//   150 (it showed 100), and a range shrunk under the value no longer draws
//   past the track.
// V2.2.0 changelog: SetIndeterminate - a LinearBar can say "busy, total
//   unknown" by sliding a block along its track, on a timer it owns. Also:
//   a LinearBar fits the box it is given. Below the height
//   its caption and value line need, it drops both and draws the bar across
//   the whole element - which is what makes it usable as the progress bar of
//   a status line or a list row, and changes nothing for a gauge with the
//   room to be a dashboard gauge.
// V2.1.0 changelog: LinearBar low-value options — SetShowZeroValueWarning
//   (red circle at the empty/zero position), SetLowLevelWarning +
//   SetLowLevelLimit (blinking fill while the value is at or below the
//   limit) and SetWarningColor.
#pragma once

#include "Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasApplication.h"
#include <vector>
#include <string>
#include <functional>
#include <cmath>

namespace UltraCanvas {

// =============================================================================
// GAUGE TYPE ENUMERATIONS
// =============================================================================

enum class GaugeMode {
    // ===== ANALOG GAUGES =====
    Speedometer,        // 270-degree circular gauge with needle (e.g., car speedometer)
    Semicircular,       // 180-degree arc gauge with needle (e.g., temperature, sales)
    Quadrant,           // 90-degree arc gauge
    Compass,            // 360-degree compass with cardinal directions
    AnalogClock,        // A clock that keeps time: hands or figures, in one of GaugeClockDesign
    Stopwatch,          // Stopwatch with main display and optional sub-dial

    // ===== PROGRESS / BAR GAUGES =====
    LinearBar,          // Horizontal or vertical bar (e.g., download progress)
    LinearLED,          // Segmented LED-style bar (e.g., VU meter, signal strength)
    LinearSegmented,    // Brick-style segmented bar (e.g., business metrics)
    LinearMultiPointer, // Bar with multiple external pointers (e.g., recipe layers)
    LinearWithArrow,    // Bar with external arrow pointer and value label (e.g., blood test)
    LinearScale,        // Linear scale with multiple markers (e.g., radio tuner)
    CircularRing,       // 360-degree progress ring
    Battery,            // Battery shape with terminal
    Thermometer,        // Vertical thermometer with bulb
    Cylinder,           // 3D-style cylindrical bar

    // ===== DIGITAL GAUGES =====
    Digital             // LED/LCD numeric display
};

enum class GaugeNeedleStyle {
    Classic,
    Thin,
    Arrow,
    Triangle,
    NoNeedle        // 'None' avoided — X11 #defines None as a macro
};

enum class GaugeTickPosition {
    NoTicks,        // 'None' avoided — X11 #defines None as a macro
    Inside,
    Outside,
    Both
};

enum class GaugeOrientation {
    Horizontal,
    Vertical
};

enum class GaugeBatteryStyle {
    BarPointer,
    LedPointer
};

// ===== ROUND-GAUGE (CircularRing) STYLE ENUMS =====

// How the progress indicator around a circular ring is drawn.
enum class GaugeRingStyle {
    SolidArc,       // one smooth continuous arc (the classic ring)
    Segmented,      // a series of discrete chunks separated by small gaps
    Dashed,         // many fine ticks/dashes around the circle (tachymeter look)
    SegmentedRing,  // a few chunky arc segments around the circle with a large
                    // centre value and an optional icon/text label (battery look).
                    // Honours ringSegmentCount, ringSegmentRounded, ringBorder and
                    // the ring centre-content options below.
    Spectrum        // a smooth fade through up to 100 user colours (see
                    // SetRingGradientColors). The whole ring shows the colour
                    // scale faintly; the arc up to the value is drawn at full
                    // opacity, so the leading-edge colour pinpoints the value
                    // among up to 100 distinct levels (maximum-indication option).
};

// Content shown in the centre of a round gauge, beneath the value.
enum class GaugeRingCenterContent {
    NoContent,      // value only ('None' avoided — X11 #defines None as a macro)
    TextLabel,      // a short text label (e.g. "Battery")
    Icon            // a small icon glyph (e.g. a battery or bolt)
};

// Built-in icon glyphs usable as round-gauge centre content.
enum class GaugeRingIcon {
    Battery,        // horizontal battery body with a terminal and a level fill
    Bolt            // lightning bolt
};

// Shape of an individual segment when GaugeRingStyle is Segmented or Dashed.
enum class GaugeRingSegmentStyle {
    Bars,           // thin radial bars / ticks (e.g. the "62% ON TRACK" reference)
    Dots,           // rounded dots spaced around the ring
    Blocks          // chunky rounded arc blocks (e.g. the activity-ring look)
};

// Optional liquid-style fill that covers the disc surface inside the ring.
enum class GaugeFillStyle {
    NoFill,         // empty centre (classic ring)
    StraightLevel,  // flat liquid surface rising with the value
    WavedLevel      // wavy liquid surface (e.g. the "18 %" battery reference)
};

// =============================================================================
// GAUGE DATA STRUCTURES
// =============================================================================

struct GaugeRangeSegment {
    double startValue;
    double endValue;
    Color color;
    std::string label;

    GaugeRangeSegment() : startValue(0.0), endValue(0.0), color(128, 128, 128, 255) {}
    GaugeRangeSegment(double s, double e, const Color& c, const std::string& l = "")
        : startValue(s), endValue(e), color(c), label(l) {}
};

struct GaugeThreshold {
    double value;
    Color color;
    std::string label;

    GaugeThreshold() : value(0.0), color(255, 0, 0, 255) {}
    GaugeThreshold(double v, const Color& c, const std::string& l = "")
        : value(v), color(c), label(l) {}
};

struct GaugeExternalPointer {
    double value;
    Color color;
    std::string label;
    bool showOnLeft;

    GaugeExternalPointer() : value(0.0), color(80, 80, 90, 255), showOnLeft(false) {}
    GaugeExternalPointer(double v, const Color& c, const std::string& l, bool left = false)
        : value(v), color(c), label(l), showOnLeft(left) {}
};

struct GaugeSubDial {
    bool enabled = false;
    GaugeMode mode = GaugeMode::Semicircular;
    double currentValue = 0.0;
    double minValue = 0.0;
    double maxValue = 100.0;
    std::string title;
    std::string unit;
    double relativeSize = 0.3;
    double offsetXRatio = 0.0;
    double offsetYRatio = 0.2;
};

// =============================================================================
// MAIN GAUGE ELEMENT CLASS
// =============================================================================

class UltraCanvasGaugeDiagramElement : public UltraCanvasUIElement {
public:
    UltraCanvasGaugeDiagramElement(const std::string& id, float x, float y, float width, float height);
    ~UltraCanvasGaugeDiagramElement() override;

    bool AcceptsFocus() const override { return true; }
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;

    // ===== MODE & VALUE =====
    void SetMode(GaugeMode m);
    GaugeMode GetMode() const { return mode; }

    // Clamped to min..max for display. The value asked for is kept, so a
    // range set after the value (or changed later) shows it correctly.
    void SetValue(double val);
    double GetValue() const { return currentValue; }
    void SetMinValue(double v);
    double GetMinValue() const { return minValue; }
    void SetMaxValue(double v);
    double GetMaxValue() const { return maxValue; }

    // ===== TITLE & UNIT =====
    void SetTitle(const std::string& t);
    const std::string& GetTitle() const { return title; }
    void SetUnit(const std::string& u);
    const std::string& GetUnit() const { return unit; }

    // ===== VISUAL STYLE =====
    void SetNeedleStyle(GaugeNeedleStyle s);
    GaugeNeedleStyle GetNeedleStyle() const { return needleStyle; }
    void SetTickPosition(GaugeTickPosition p);
    GaugeTickPosition GetTickPosition() const { return tickPos; }
    // The linear modes run horizontally or vertically (LinearScale, a tuner
    // dial, is horizontal only); the round modes ignore it.
    void SetOrientation(GaugeOrientation o);
    GaugeOrientation GetOrientation() const { return orientation; }
    void SetBatteryStyle(GaugeBatteryStyle s);
    GaugeBatteryStyle GetBatteryStyle() const { return batteryStyle; }

    // ===== ROUND-GAUGE (CircularRing) STYLE =====
    void SetRingThickness(float t);
    float GetRingThickness() const { return ringThickness; }
    // CircularRing as an inline marker - a ring of 12 to 40 px in a row of
    // text or buttons. Compact: the ring fills the element, with no title,
    // no padding and no minimum radius (the radius is half the shorter side
    // less half the ring and its outline); off, the ring keeps the card
    // layout, which needs about 60 px. Off by default.
    void SetRingCompact(bool compact);
    bool GetRingCompact() const { return ringCompact; }
    // Whether CircularRing draws its value in the centre (on by default).
    // Off: the ring alone, for a marker whose colour and fill say enough;
    // a centre label or icon, when set, is centred on its own.
    void SetRingValueText(bool show);
    bool GetRingValueText() const { return ringValueText; }
    void SetRingStyle(GaugeRingStyle s);
    GaugeRingStyle GetRingStyle() const { return ringStyle; }
    void SetRingSegmentStyle(GaugeRingSegmentStyle s);
    GaugeRingSegmentStyle GetRingSegmentStyle() const { return ringSegmentStyle; }
    void SetRingSegmentCount(int count);
    int GetRingSegmentCount() const { return ringSegmentCount; }
    void SetRingSegmentRounded(bool rounded);
    bool GetRingSegmentRounded() const { return ringSegmentRounded; }
    void SetRingBorder(bool enabled);
    bool GetRingBorder() const { return ringBorder; }
    void SetRingBorderColor(const Color& c);
    const Color& GetRingBorderColor() const { return ringBorderColor; }
    void SetFillStyle(GaugeFillStyle s);
    GaugeFillStyle GetFillStyle() const { return fillStyle; }
    void SetTrackColor(const Color& c);
    const Color& GetTrackColor() const { return trackColor; }
    // Faded (soft, lightened) colours for the indicator ring and the centre fill.
    void SetRingFaded(bool faded);
    bool GetRingFaded() const { return ringFaded; }
    void SetFillFaded(bool faded);
    bool GetFillFaded() const { return fillFaded; }
    // Colour stops for the Spectrum ring style — set up to 100 colours that the
    // ring fades through (evenly spaced across the value range). More colours give
    // finer value indication. Lists longer than 100 are truncated.
    void SetRingGradientColors(const std::vector<Color>& colors);
    const std::vector<Color>& GetRingGradientColors() const { return ringGradientColors; }

    // Centre content for round gauges (value-only, text label or icon glyph).
    void SetRingCenterContent(GaugeRingCenterContent c);
    GaugeRingCenterContent GetRingCenterContent() const { return ringCenterContent; }
    void SetRingCenterLabel(const std::string& label);
    const std::string& GetRingCenterLabel() const { return ringCenterLabel; }
    void SetRingCenterIcon(GaugeRingIcon icon);
    GaugeRingIcon GetRingCenterIcon() const { return ringCenterIcon; }

    // Start angle of the round-gauge ring, in degrees, screen convention
    // (0 = 3 o'clock, +90 = 6 o'clock / bottom, -90 = 12 o'clock / top). The
    // value-zero ("null") position sits here and the indicator fills clockwise
    // from it. Defaults to -90 (top) to match the classic round gauge.
    void SetRingStartAngleDeg(float deg);
    float GetRingStartAngleDeg() const { return ringStartAngleDeg; }
    // When enabled, the lit indicator colour is derived from the current value
    // as a health band (green high -> yellow -> orange -> red low) instead of
    // the flat gauge colour. Useful for battery / dot-ring style indicators.
    void SetRingValueColorBands(bool enabled);
    bool GetRingValueColorBands() const { return ringValueColorBands; }

    // ===== ARC ANGLES =====
    void SetArcAngles(double startDeg, double endDeg);
    double GetArcStartAngle() const { return arcStartDeg; }
    double GetArcEndAngle() const { return arcEndDeg; }

    // ===== COLORS =====
    void SetGaugeColor(const Color& c);
    const Color& GetGaugeColor() const { return gaugeColor; }
    void SetBackgroundColor(const Color& c);
    const Color& GetBackgroundColor() const { return bgColor; }
    void SetTextColor(const Color& c);
    const Color& GetTextColor() const { return textColor; }
    // AnalogClock: the hands (hour hand and hub; the minute hand too), and
    // the ticks, the rim and the hour numbers. The defaults are for the
    // light face; a dark face (SetBackgroundColor) takes light ones - a
    // desktop's clock white on black. The second hand stays red.
    void SetClockHandColor(const Color& c);
    const Color& GetClockHandColor() const { return clockHandColor; }
    void SetClockTickColor(const Color& c);
    const Color& GetClockTickColor() const { return clockTickColor; }

    // ===== CLOCK (AnalogClock) =====
    // What the clock looks like - UltraCanvasGaugeClockDesigns.h lists the
    // designs and names them for a menu. Classic, the default, is the dial
    // this mode always had, with its card layout (room for a title and a
    // value line). Every other design fills the element, under the title if
    // there is one. Minimal, Rings, Digital and Figures take the clock's
    // colours (hands, ticks, background, the track colour, the gauge colour
    // for the seconds); the rest have their own.
    void SetClockDesign(GaugeClockDesign design);
    GaugeClockDesign GetClockDesign() const { return clockDesign; }
    // Whether the seconds show, in the Digital mode's clock too (on by default;
    // Roman never has them).
    void SetClockSeconds(bool show);
    bool GetClockSeconds() const { return clockSeconds; }
    // 12 or 24 hours, for the designs that write the time in figures: as the
    // region writes a time by default. The Digital mode's clock counts 24
    // unless this says Twelve.
    void SetClockHours(GaugeClockHours hours);
    GaugeClockHours GetClockHours() const { return clockHours; }
    // Classic as a small clock in a bar or a row: the dial fills the element,
    // with no title and no padding. The other designs do so anyway.
    void SetClockCompact(bool compact);
    bool GetClockCompact() const { return clockCompact; }

    // ===== RANGES & THRESHOLDS =====
    void AddRange(const GaugeRangeSegment& range);
    void ClearRanges();
    const std::vector<GaugeRangeSegment>& GetRanges() const { return ranges; }

    void AddThreshold(const GaugeThreshold& t);
    void ClearThresholds();
    const std::vector<GaugeThreshold>& GetThresholds() const { return thresholds; }

    // ===== EXTERNAL POINTERS =====
    void AddExternalPointer(const GaugeExternalPointer& p);
    void ClearExternalPointers();
    const std::vector<GaugeExternalPointer>& GetExternalPointers() const { return externalPointers; }

    // ===== SUB-DIAL =====
    void SetSubDial(const GaugeSubDial& sub);
    const GaugeSubDial& GetSubDial() const { return subDial; }
    void SetSubDialValue(double val);
    void SetSubDialEnabled(bool en);

    // ===== DISPLAY OPTIONS =====
    void SetDecimalPlaces(int places);
    int GetDecimalPlaces() const { return decimalPlaces; }
    void SetShowGlow(bool glow);
    bool GetShowGlow() const { return showGlow; }
    void SetShowBolt(bool show);
    bool GetShowBolt() const { return showBolt; }
    void SetShowLabels(bool show);
    bool GetShowLabels() const { return showLabels; }

    // ===== DIGITAL DISPLAY =====
    // When enabled (Digital mode), the panel shows the live wall-clock time
    // (HH:MM:SS) instead of the value, ticking once a second.
    void SetDigitalClock(bool en);
    bool GetDigitalClock() const { return digitalClock; }
    // Font family used by the Digital panel. Accepts a comma-separated fallback
    // list (e.g. "DSEG7 Classic,Monospace") so an LED-style font is used when
    // installed and a guaranteed family is used otherwise.
    void SetDigitalFontFamily(const std::string& family);
    const std::string& GetDigitalFontFamily() const { return digitalFontFamily; }

    // ===== STOPWATCH CONTROLS =====
    void StopwatchStart();
    void StopwatchStop();
    void StopwatchReset();
    bool IsStopwatchRunning() const { return stopwatchRunning; }

    // ===== TICK CONFIGURATION =====
    void SetMajorTickCount(int count);
    int GetMajorTickCount() const { return majorTickCount; }
    void SetMinorTickCount(int count);
    int GetMinorTickCount() const { return minorTickCount; }

    // ===== LED SEGMENTS =====
    void SetSegmentCount(int count);
    int GetSegmentCount() const { return segmentCount; }

    // ===== LINEAR-BAR LOW-VALUE WARNINGS =====
    // ===== INDETERMINATE (LinearBar) =====
    // "Something is happening and nobody knows how much of it": a download
    // whose server sent no length, a queue still being counted. The bar drops
    // its value entirely and slides a block along the track instead, so it
    // reads as activity rather than as progress that is stuck.
    //
    // Unlike the value fill this animates itself, on a timer the gauge owns
    // and runs only while the flag is on - a caller reporting bytes has
    // nothing to report when the total is unknown, and asking it to drive the
    // animation would mean a bar that freezes whenever the transfer is
    // between chunks.
    //
    // LinearBar only; other modes ignore it. Turning it off returns the bar to
    // the value it was last given.
    void SetIndeterminate(bool on);
    bool IsIndeterminate() const { return indeterminate; }

    // At the gauge minimum a LinearBar draws no fill at all. With this option
    // enabled a circle in the warning colour marks the empty gauge instead.
    void SetShowZeroValueWarning(bool enabled);
    bool GetShowZeroValueWarning() const { return showZeroValueWarning; }
    // When enabled, the LinearBar fill turns to the warning colour and blinks
    // while the current value is at or below the low-level limit.
    void SetLowLevelWarning(bool enabled);
    bool GetLowLevelWarning() const { return lowLevelWarning; }
    // Value (in gauge units, not percent) at or below which the low-level
    // warning activates. Defaults to 10.
    void SetLowLevelLimit(double limit);
    double GetLowLevelLimit() const { return lowLevelLimit; }
    // Colour used by both warnings (default red).
    // ===== THEME =====
    // Under a dark theme the gauge's own greys - captions, ticks, unlit
    // segments, the face - and its default text, background, track, ring
    // border and clock colours are drawn in the dark look. A colour given
    // with its setter is drawn as given; the value colours (the gauge
    // colour, ranges, warnings) are kept either way.
    void ApplyTheme(const UltraCanvasTheme& theme) override;
    bool IsDarkLook() const { return darkLook; }

    void SetWarningColor(const Color& c);
    const Color& GetWarningColor() const { return warningColor; }

    // ===== CALLBACKS =====
    std::function<void(double)> onGaugeValueChange;

private:
    GaugeMode mode = GaugeMode::Speedometer;
    double currentValue = 0.0;
    double requestedValue = 0.0;     // what SetValue was given, before clamping
    double minValue = 0.0;
    double maxValue = 100.0;

    GaugeNeedleStyle needleStyle = GaugeNeedleStyle::Classic;
    GaugeTickPosition tickPos = GaugeTickPosition::Both;
    GaugeOrientation orientation = GaugeOrientation::Horizontal;
    GaugeBatteryStyle batteryStyle = GaugeBatteryStyle::BarPointer;

    // Round-gauge (CircularRing) styling
    float ringThickness = 6.0f;
    bool ringCompact = false;      // SetRingCompact: the ring fills the element
    bool ringValueText = true;     // SetRingValueText: the value in the ring's centre
    GaugeRingStyle ringStyle = GaugeRingStyle::SolidArc;
    GaugeRingSegmentStyle ringSegmentStyle = GaugeRingSegmentStyle::Blocks;
    int ringSegmentCount = 36;
    bool ringSegmentRounded = true;                  // rounded vs sharp segment ends
    bool ringBorder = false;                         // draw an outline around segments
    Color ringBorderColor = Color(40, 40, 50, 255);  // colour of that outline
    GaugeFillStyle fillStyle = GaugeFillStyle::NoFill;
    Color trackColor = Color(220, 221, 230, 255);
    bool ringFaded = false;   // draw the indicator with a soft lightened gradient
    bool fillFaded = false;   // draw the centre fill with a pale lightened tint
    float ringStartAngleDeg = -90.0f;  // ring zero/null position (-90 = top)
    bool ringValueColorBands = false;  // colour the indicator by value (green->red)
    std::vector<Color> ringGradientColors;  // Spectrum-style colour stops (<=100)

    // Round-gauge centre content (drawn beneath the centre value).
    GaugeRingCenterContent ringCenterContent = GaugeRingCenterContent::NoContent;
    std::string ringCenterLabel;
    GaugeRingIcon ringCenterIcon = GaugeRingIcon::Battery;

    std::string title;
    std::string unit;

    double arcStartDeg = 135.0;
    double arcEndDeg = 405.0;

    Color gaugeColor = Color(0, 122, 255, 255);
    Color bgColor = Color(238, 239, 245, 255);
    Color textColor = Color(55, 55, 70, 255);
    Color clockHandColor = Color(60, 60, 75, 255);
    Color clockMinuteHandColor = Color(80, 80, 95, 255);
    Color clockTickColor = Color(180, 180, 195, 220);
    Color clockRimColor = Color(200, 200, 215, 255);
    Color clockLabelColor = Color(100, 100, 115, 255);

    std::vector<GaugeRangeSegment> ranges;
    std::vector<GaugeThreshold> thresholds;
    std::vector<GaugeExternalPointer> externalPointers;
    GaugeSubDial subDial;

    int decimalPlaces = 0;
    bool digitalClock = false;
    std::string digitalFontFamily = "Sans";
    bool showGlow = true;
    bool showBolt = false;
    bool showLabels = true;
    int majorTickCount = 6;
    int minorTickCount = 4;
    int segmentCount = 10;
    uint32_t clockTimerId = 0;
    GaugeClockDesign clockDesign = GaugeClockDesign::Classic;
    GaugeClockHours clockHours = GaugeClockHours::AsRegion;
    bool clockSeconds = true;
    bool clockCompact = false;
    long long clockDrawnAt = -1;   // the second (or the minute) the clock last showed
    bool stopwatchRunning = false;
    float stopwatchAccumulated = 0.0f;
    uint32_t stopwatchTimerId = 0;

    // LinearBar low-value warnings
    bool showZeroValueWarning = false;   // circle at the zero/empty position
    bool lowLevelWarning = false;        // blink the fill at/below the limit
    double lowLevelLimit = 10.0;         // limit (gauge units) for the blink
    Color warningColor = Color(230, 55, 45, 255);

    // Theme: whether the dark look is on, and which colours the
    // application set (kept as given whatever the look)
    enum : unsigned {
        ByHandText = 1u << 0, ByHandBackground = 1u << 1, ByHandTrack = 1u << 2,
        ByHandClockHand = 1u << 3, ByHandClockTick = 1u << 4, ByHandRingBorder = 1u << 5
    };
    bool darkLook = false;
    unsigned coloursByHand = 0;
    // A colour chosen for the light look, in the current one
    Color Look(const Color& lightLookColour) const {
        return darkLook ? UltraCanvasTheme::ForDarkLook(lightLookColour) : lightLookColour;
    }
    // A colour field: as set by hand, or its default in the current look
    Color Own(const Color& colour, unsigned byHandBit) const {
        return (coloursByHand & byHandBit) ? colour : Look(colour);
    }
    uint32_t warningBlinkTimerId = 0;
    bool warningBlinkOn = true;          // current blink phase (true = shown)

    // LinearBar indeterminate ("busy") state
    bool indeterminate = false;
    uint32_t indeterminateTimerId = 0;
    // Where the sliding block sits, 0..1 along the track, advanced by the
    // timer below.
    float indeterminateOffset = 0.0f;

    // ===== HELPERS =====
    double ValueToAngle(double val) const;
    double ValueToRatio(double val) const;
    Point2Df AngleToPoint(double angleDeg, double radius, const Point2Df& center) const;
    Point2Df GetGaugeCenter() const;
    float GetGaugeRadius() const;
    Color GetColorForValue(double val) const;

    // ===== MODE-SPECIFIC RENDERERS =====
    void RenderSpeedometer(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderSemicircular(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderQuadrant(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderCompass(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderAnalogClock(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderClockDesign(IRenderContext* ctx);
    void RenderStopwatch(IRenderContext* ctx, const Point2Df& center, float radius);
    void RenderLinearBar(IRenderContext* ctx);
    void RenderLinearLED(IRenderContext* ctx);
    void RenderLinearSegmented(IRenderContext* ctx);
    void RenderLinearMultiPointer(IRenderContext* ctx);
    void RenderLinearWithArrow(IRenderContext* ctx);
    void RenderLinearScale(IRenderContext* ctx);

    // Where a linear mode puts its bar in the box it has. `thickness` is the
    // bar's preferred cross size; the extras are room the mode needs around
    // the bar for its own marks (arrows, pointer labels, tuner labels), in
    // screen directions. `valueLine`: the mode draws the value under the bar.
    struct LinearLayout {
        Rect2Df bar;
        int level = 0;             // 0 the full card, 1 tight, 2 the bar alone
        bool showTitle = false;
        bool showValue = false;
        bool showExtras = false;   // the room asked for around the bar was given
        float titleTop = 0.0f;     // top of the title text
        float titleBottom = 0.0f;  // below it, 0 without a title
        float valueTop = 0.0f;     // top of the value text
    };
    LinearLayout ComputeLinearLayout(IRenderContext* ctx, float thickness, bool valueLine,
                                     float extraLeft = 0.0f, float extraRight = 0.0f,
                                     float extraTop = 0.0f, float extraBottom = 0.0f) const;
    void DrawLinearTitle(IRenderContext* ctx, const LinearLayout& layout);
    void DrawLinearValue(IRenderContext* ctx, const LinearLayout& layout);
    // Re-applies min..max to the value asked for, after a range change.
    void ReclampValue();
    void RenderCircularRing(IRenderContext* ctx, const Point2Df& center, float radius);
    // CircularRing sub-renderers (round-gauge style system)
    void DrawRingTrackAndValue(IRenderContext* ctx, const Point2Df& center, float radius);
    void DrawRingLiquidFill(IRenderContext* ctx, const Point2Df& center, float innerRadius);
    void DrawRingCenterIcon(IRenderContext* ctx, const Point2Df& center, float size);
    // Builds a soft "faded" two-tone linear-gradient paint (light tint -> darker
    // shade) spanning the gauge circle, used when ringFaded / fillFaded is enabled.
    // The gradient is sized to the circle (center +/- radius) so the full light->dark
    // sweep is visible across the ring/disc rather than washed out over the whole card.
    std::shared_ptr<IPaintPattern> MakeFadedPaint(IRenderContext* ctx, const Color& base,
                                                  const Point2Df& center, float radius) const;
    // Samples the Spectrum colour list at t in [0,1] (linear interpolation between
    // adjacent stops). Falls back to gaugeColor when no colours are configured.
    Color SampleGradientColor(double t) const;
    void RenderBattery(IRenderContext* ctx);
    void RenderThermometer(IRenderContext* ctx);
    void RenderCylinder(IRenderContext* ctx);
    void RenderDigital(IRenderContext* ctx);

    // ===== DRAWING PRIMITIVES =====
    void DrawArcSection(IRenderContext* ctx, const Point2Df& center, float radius,
                        float startA, float endA, const Color& color, float thickness);
    void DrawNeedle(IRenderContext* ctx, const Point2Df& center, double angleDeg, float length);
    void DrawArcTicks(IRenderContext* ctx, const Point2Df& center, float radius,
                      double startAngle, double endAngle);
    void DrawValueText(IRenderContext* ctx, const std::string& text, const Point2Df& pos,
                       float fontSize, const Color& color, bool centered = true);
    void DrawTitleText(IRenderContext* ctx, const Point2Df& pos);
    void DrawUnitText(IRenderContext* ctx, const Point2Df& pos);
    void DrawSubDial(IRenderContext* ctx, const Point2Df& mainCenter, float mainRadius);
    void DrawExternalPointers(IRenderContext* ctx, float barX, float barY, float barW, float barH);
    void DrawThresholdMarkers(IRenderContext* ctx, const Point2Df& center, float radius);

    std::string FormatValue(double val) const;

    // Starts/stops the timer that keeps the live displays going
    // (AnalogClock, and Digital when in clock mode) based on current state.
    void UpdateClockTimer();
    // Starts/stops the blink timer for the LinearBar low-level warning based
    // on the current mode, value and warning settings.
    void UpdateWarningBlinkTimer();
    // Starts / stops the timer that slides the indeterminate block, so it runs
    // only while a LinearBar is actually busy.
    void UpdateIndeterminateTimer();
};

// =============================================================================
// FACTORY FUNCTION
// =============================================================================

std::shared_ptr<UltraCanvasGaugeDiagramElement> CreateGaugeDiagramElement(
    const std::string& id, long x, long y, long width, long height);

} // namespace UltraCanvas
