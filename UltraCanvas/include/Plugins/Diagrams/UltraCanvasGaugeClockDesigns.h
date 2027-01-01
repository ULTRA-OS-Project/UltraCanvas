// include/Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h
// The clock's designs: what UltraCanvasGaugeDiagramElement draws in
// GaugeMode::AnalogClock (SetClockDesign), their names for a list of them,
// their ids for a settings file, and the time in figures as a clock writes it.
//
//   Classic        the gauge's clock from the start: ticks, numbers, three hands
//   Station        a railway station's clock: a white dial with bars for the
//                  hours and the minutes, broad hands, a red second hand
//   Minimal        a thin ring, a mark at each quarter, two round-ended hands,
//                  the seconds as a dot on the ring
//   Roman          an ivory dial, Roman numerals, slender hands, no seconds
//   Pilot          an airman's watch: a black dial, a triangle at twelve,
//                  luminous numbers and broad pointed hands
//   Bauhaus        a cream dial and three plain shapes: the hours a red disc,
//                  the minutes a blue bar, the seconds a yellow triangle
//   DayAndNight    the sky of the hour as the dial: the sun crosses it by day,
//                  the moon among stars by night, white hands over it
//   Rings          the hours, minutes and seconds as three rings that fill,
//                  the time in the middle
//   Digital        the hours and the minutes on two tiles, the seconds a line
//   SevenSegments  a clock radio's red segments on black, the unlit ones faint
//   Lcd            a digital watch: dark segments on a grey-green display
//   Figures        the time as text, as large as it fits, and nothing else
//
// Version: 1.1.0 - Lcd; SevenSegments readable at 50 pixels
// Version: 1.0.0 - the designs, from UltraDesktop's clock card, and Pilot, Bauhaus, DayAndNight,
//                  SevenSegments and Figures
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"

#include <ctime>
#include <string>
#include <vector>

namespace UltraCanvas {

class IRenderContext;

enum class GaugeClockDesign {
    Classic,
    Station,
    Minimal,
    Roman,
    Pilot,
    Bauhaus,
    DayAndNight,
    Rings,
    Digital,
    SevenSegments,
    Lcd,
    Figures
};

// How a clock that shows figures counts the hours.
enum class GaugeClockHours {
    AsRegion,       // as the current formats write a time (UltraLocalisation::CurrentFormats)
    TwentyFour,     // 0 to 23
    Twelve          // 12, 1 to 11, with AM and PM
};

// Every design, in the order a list shows them, the dials first.
const std::vector<GaugeClockDesign>& GetGaugeClockDesigns();
// "classic", "station", "minimal", "roman", "pilot", "bauhaus", "daynight",
// "rings", "digital", "segments", "lcd", "figures": for a settings file.
// False, `design` untouched, for an id that is none of them.
std::string GetGaugeClockDesignId(GaugeClockDesign design);
bool GetGaugeClockDesignById(const std::string& id, GaugeClockDesign& design);
// The design's name in the person's language: "Station clock".
std::string GetGaugeClockDesignName(GaugeClockDesign design);

// A dial, as wide as high; false for the ones that are a line of figures.
bool IsGaugeClockDial(GaugeClockDesign design);
// Whether the design can show the seconds (all but Roman), and whether it
// writes the time in figures, for which 12 or 24 hours make a difference.
bool HasGaugeClockSeconds(GaugeClockDesign design);
bool HasGaugeClockFigures(GaugeClockDesign design);
// How high a clock `width` wide needs to be for its design to fill it: the
// width for a dial, less for a line of figures.
float GetGaugeClockHeight(GaugeClockDesign design, float width, bool seconds = true);

// The parts of a time in figures: "2", "05", "09" and "PM"; `half` is empty
// with 24 hours, whose hours have two digits.
struct GaugeClockFigures {
    std::string hours;
    std::string minutes;
    std::string seconds;
    std::string half;
};
GaugeClockFigures GetGaugeClockFigures(const std::tm& time, GaugeClockHours hours = GaugeClockHours::AsRegion);
// "14:05", "14:05:09", "2:05 PM".
std::string FormatGaugeClockTime(const std::tm& time, GaugeClockHours hours = GaugeClockHours::AsRegion,
                                 bool seconds = false);

// What a design is drawn with. Minimal, Rings, Digital and Figures take all
// of the colours; Station, Roman, Pilot, Bauhaus, DayAndNight, SevenSegments
// and Lcd have their own, the same on a light and on a dark ground.
struct GaugeClockLook {
    Color hands = Color(60, 60, 75, 255);        // the hands, the figures
    Color ticks = Color(180, 180, 195, 220);     // marks, the thin ring, AM / PM
    Color background = Color(238, 239, 245, 255);// what the clock lies on (not painted): the tiles' fold
    Color track = Color(220, 221, 230, 255);     // the part of a ring or line not filled yet
    Color accent = Color(0, 122, 255, 255);      // the seconds
    bool darkLook = false;
    bool seconds = true;
    GaugeClockHours hours = GaugeClockHours::AsRegion;
};

// Draws `design` at `time` as large as `box` lets it be, in its middle.
// Classic is the gauge element's own and draws nothing here.
void DrawGaugeClock(IRenderContext* ctx, GaugeClockDesign design, const Rect2Dd& box, const std::tm& time,
                    const GaugeClockLook& look);

} // namespace UltraCanvas
