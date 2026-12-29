// Apps/UltraDesktop/ui/UltraDesktopToolbarClock.h
// The toolbar's clock as one piece: the framework's gauge element in the
// design, with the seconds and the hours that ClockSettings say, and the name
// of the day and the date where the bar has room for them - under the clock
// on an upright bar, beside a dial or under a line of figures on a lying one
// and in the panel's head. The bars show it, and the clock's settings window
// shows the same one larger, so what is seen there is what the bar gets.
// Also the words of a date as the desktop writes them.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopSettings.h"

#include "Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h"
#include "UltraCanvasCommonTypes.h"

#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace UltraCanvas {
class UltraCanvasContainer;
class UltraCanvasGaugeDiagramElement;
class UltraCanvasLabel;
class UltraCanvasUIElement;
struct UCEvent;
}

namespace UltraDesktop {

// Where the clock sits: at the head of an upright bar (48 px wide), at the
// end of a lying one (52 px high), or in the head of the panel layout.
enum class ClockPlace { Upright, Lying, Panel };

struct ClockColors {
    UltraCanvas::Color back;    // the clock's box
    UltraCanvas::Color ink;     // the hands, the figures, the words
    UltraCanvas::Color ticks;
    UltraCanvas::Color accent;  // the seconds
};

class UltraDesktopToolbarClock {
public:
    // `scale`: how much larger than on the bar.
    UltraDesktopToolbarClock(const std::string& id, ClockPlace place, const ClockColors& colors, float scale = 1);

    // The clock's box; put it on the bar. Empty until Show.
    const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& Element() const { return box_; }
    // Builds the clock anew as `settings` say.
    void Show(const ClockSettings& settings);
    // The words, when the minute has changed; the clock keeps time by itself.
    void Update();
    // A press on any part of it; set it before Show.
    std::function<bool(const UltraCanvas::UCEvent&)> onPress;

private:
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> box_;
    std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement> face_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> weekday_;   // the name of the day, where it has its own line
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> date_;      // the date, or both in one line
    ClockSettings settings_;
    ClockPlace place_;
    ClockColors colors_;
    float scale_;
    bool oneLine_ = false;
    std::string id_;
    std::string stamp_;

    std::shared_ptr<UltraCanvas::UltraCanvasLabel> AddWords(UltraCanvas::UltraCanvasContainer& to,
                                                            const std::string& name, float fontSize, float height,
                                                            float width);
};

// Settings in the framework's terms: Classic and AsRegion for what it does not know.
UltraCanvas::GaugeClockDesign ClockDesignOf(const ClockSettings& settings);
UltraCanvas::GaugeClockHours ClockHoursOf(const ClockSettings& settings);

// Now, in local time.
std::tm ClockNow();
// Today, written out as the region does: "Thursday, October 30, 2026",
// "Donnerstag, 30. Oktober 2026".
std::string TodayInWords();
// `date` and `weekday` as ClockSettings has them: "28 Dec", "28.12.",
// "28.12.2026"; "Mo", "Monday". "" for "none".
std::string ClockDateWords(const std::string& date, const std::tm& day);
std::string ClockWeekdayWords(const std::string& weekday, const std::tm& day);
// A date pattern (UltraLocalisation::LocaleFormats) less its year:
// "dd.MM.yyyy" is "dd.MM.", "MMM d, yyyy" is "MMM d".
std::string DatePatternWithoutYear(std::string_view pattern);

} // namespace UltraDesktop
