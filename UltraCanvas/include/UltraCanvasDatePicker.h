// include/UltraCanvasDatePicker.h
// Version: 1.8.0 - 2026-12-31 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.7.1 - 2026-12-30 - Super+Space, Ctrl+Space and Alt+Space choose no day
// Version: 1.7.0 - 2026-12-30 - the bar beside the scrolling strip of months is the theme's (CalendarStyle::scrollbarStyle)
// Version: 1.6.1 - 2026-12-24 - a right-to-left hint (Arabic, Hebrew) keeps the field's margin from the line
//                  beside the button; it touched it
// Version: 1.6.0 - 2026-12-24 - the picker's own hint ("Select a date") is translated and follows a language
//                  switched at run time; one set with SetPlaceholder stays. The range picker's "Check-in" and
//                  "Check-out" too, until SetFieldLabels
// Version: 1.3.0 - 2026-12-14 - ForgetDestroyedWindow reaches its calendar, which SetWindow reaches too
// Version: 1.2.0 - CalendarStyle::FromTheme, DatePickerStyle::FromTheme, ApplyTheme on the calendar view and the
//                  two pickers: they follow the theme; a SetStyle by hand stops the following
// Version: 1.1.0 - the calendar names follow a language switched at run time
// Calendar / date-selection widgets for UltraCanvas.
//
// This header provides two complementary widgets that cover the common
// date-selection philosophies (see Docs/UltraCanvas/UltraCanvasDatePicker.md
// for the full design rationale):
//
//   * UltraCanvasCalendarView  - a reusable, always-visible month calendar
//                                grid. Supports single-date, date-range,
//                                multiple-date and whole-week selection, plus
//                                drill-up navigation (days -> months -> years)
//                                and full keyboard control. Use it directly
//                                when the calendar should be permanently
//                                on-screen (the "inline" philosophy).
//
//   * UltraCanvasDatePicker    - a compact combobox-style field that shows the
//                                selected date as editable text and pops up a
//                                UltraCanvasCalendarView on demand (the
//                                "dropdown" philosophy). Combines fast keyboard
//                                entry with point-and-click browsing.
//
// Version: 1.4.0 - 2026-10-20 - SetPlaceholder reaches the field after it was built (it kept
//                  "Select a date" whatever was set later); GetPlaceholder reads it back
// Version: 1.3.2 - 2026-10-11 - the range field's separator is an en dash: the bundled UI
//                  font has no arrow glyph
// Version: 1.3.1 - 2026-09-25 - the calendar is kept inside the window vertically too
//                  (CalculatePopupPosition): pinned to the top edge where it fits neither
//                  below nor above the field, so its header stays reachable
// Version: 1.3.0 - 2026-08-09 - the typed field is a real UltraCanvasTextInput child and both
//                  widgets derive from UltraCanvasContainer; the popup takes the keyboard off
//                  the field while open; range, week and multiple modes are read-only
// Version: 1.1.0 - 2026-06-17 - several months per view, stacked or side by side (SetMonthsPerView,
//                  CalendarOrientation)
// Version: 1.0.0 - 2026-06-14 - UltraCanvasCalendarView and UltraCanvasDatePicker
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include <string>
#include <vector>
#include <set>
#include <functional>
#include <memory>

namespace UltraCanvas {
    class UltraCanvasTextInput;

// ===== UCDate: lightweight calendar date value =====
// A pure value type (no time-of-day). month is 1-12, day is 1-31.
// A default-constructed UCDate (year == 0) is treated as "empty/invalid".
    struct UCDate {
        int year = 0;
        int month = 0;
        int day = 0;

        UCDate() = default;
        UCDate(int y, int m, int d) : year(y), month(m), day(d) {}

        bool IsValid() const;
        bool IsEmpty() const { return year == 0 && month == 0 && day == 0; }

        // 0 = Sunday .. 6 = Saturday
        int DayOfWeek() const;
        // ISO-8601 week number (1-53)
        int ISOWeek() const;

        // Proleptic Gregorian day count relative to 1970-01-01 (can be negative).
        long ToOrdinal() const;
        static UCDate FromOrdinal(long ordinal);

        UCDate AddDays(int n) const { return FromOrdinal(ToOrdinal() + n); }
        UCDate AddMonths(int n) const;
        UCDate AddYears(int n) const { return AddMonths(n * 12); }

        static bool IsLeapYear(int y);
        static int DaysInMonth(int y, int m);
        static UCDate Today();

        // Format using tokens: yyyy, yy, MM, M, dd, d. Anything else is literal.
        std::string Format(const std::string& fmt) const;
        // Parse "loosely": split on any non-digit run and map the numeric groups
        // according to the order of y/M/d tokens found in fmt. Returns false on
        // failure (out is left untouched).
        static bool Parse(const std::string& text, const std::string& fmt, UCDate& out);

        bool operator==(const UCDate& o) const { return year == o.year && month == o.month && day == o.day; }
        bool operator!=(const UCDate& o) const { return !(*this == o); }
        bool operator<(const UCDate& o) const {
            if (year != o.year) return year < o.year;
            if (month != o.month) return month < o.month;
            return day < o.day;
        }
        bool operator>(const UCDate& o) const { return o < *this; }
        bool operator<=(const UCDate& o) const { return !(o < *this); }
        bool operator>=(const UCDate& o) const { return !(*this < o); }
    };

// ===== SELECTION PHILOSOPHY =====
    enum class DateSelectionMode {
        Single,     // one date
        Range,      // a contiguous start..end span (two clicks)
        Multiple,   // an arbitrary set of individual dates (toggle)
        Week        // clicking any day selects its entire week (a 7-day span)
    };

// ===== INTERNAL DRILL-NAVIGATION LEVEL =====
    enum class CalendarViewLevel {
        Days,       // day grid for one month
        Months,     // month grid for one year
        Years       // year grid for one decade
    };

// ===== MONTH NAVIGATION MODE =====
    enum class CalendarNavMode {
        Paged,      // a fixed block of months; chevrons step forward/back
        Scrolling   // a scrollable strip of months driven by a scrollbar (chevrons kept too)
    };

// ===== MULTI-MONTH LAYOUT ORIENTATION =====
    enum class CalendarOrientation {
        Vertical,   // months stacked top-to-bottom (vertical scrollbar)
        Horizontal  // months side-by-side left-to-right (horizontal scrollbar)
    };

// ===== TRIGGER PHILOSOPHY (UltraCanvasDatePicker) =====
    enum class DatePickerVariant {
        DropdownCalendar    // editable text field + button -> popup calendar
    };

// ===== CALENDAR STYLE =====
    struct CalendarStyle {
        // Panel
        Color backgroundColor       = Colors::White;
        Color borderColor           = Color(180, 180, 180, 255);
        float borderWidth           = 1.0f;
        float cornerRadius          = ThemeRadius::Surface;   // or a number of pixels, as the cells'

        // Header / navigation bar
        Color headerBackgroundColor = Colors::White;
        Color headerTextColor       = Color(30, 30, 30, 255);
        Color headerHoverColor      = Color(235, 242, 255, 255);
        Color navArrowColor         = Color(90, 90, 90, 255);
        Color navArrowHoverColor    = Colors::Selection;

        // Weekday header row
        Color weekdayTextColor      = Color(130, 130, 130, 255);
        Color weekendWeekdayColor   = Color(196, 90, 90, 255);

        // Day / month / year cells
        Color cellTextColor         = Color(40, 40, 40, 255);
        Color adjacentMonthColor    = Color(185, 185, 185, 255);
        Color weekendTextColor      = Color(196, 90, 90, 255);
        Color disabledTextColor     = Color(210, 210, 210, 255);
        Color hoverColor            = Color(230, 240, 255, 255);
        Color selectedColor         = Colors::Selection;
        Color selectedTextColor     = Colors::White;
        Color todayBorderColor      = Colors::Selection;
        Color focusBorderColor      = Color(120, 170, 255, 255);
        Color rangeFillColor        = Color(224, 238, 255, 255);
        Color weekNumberColor       = Color(170, 170, 170, 255);
        Color blockedStrikeColor    = Color(200, 110, 110, 200);  // strike over blocked days

        // Footer (Today / Clear shortcuts)
        Color footerTextColor       = Colors::Selection;
        Color footerHoverColor      = Color(235, 242, 255, 255);
        Color footerSeparatorColor  = Color(225, 225, 225, 255);

        // Metrics (logical pixels)
        float cellWidth             = 36.0f;
        float cellHeight            = 32.0f;
        float headerHeight          = 40.0f;
        float weekdayRowHeight      = 22.0f;
        float footerHeight          = 32.0f;
        float panelPadding          = 8.0f;
        float weekNumberColumnWidth = 26.0f;
        float cellCornerRadius      = ThemeRadius::Mark;

        // Fonts
        std::string fontFamily;
        float fontSize              = 12.0f;
        float headerFontSize        = 13.0f;

        // The bar beside the scrolling strip of months
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        // The theme's roles: the raised surface for the panel and its header
        // with hairlines, ink for the cells and the header, muted ink for
        // the weekday row and the arrows, faint ink for the days of the
        // months beside and the week numbers, the hover fill, the accent
        // with text on it for the selected day, today's ring and the
        // footer, the soft accent for a range, the focus ring, danger for a
        // blocked day's strike; the weekend colour is the element role
        // "calendar.weekend" where a theme names it, else the base's; the
        // interface font at the body size - over a base's own shape
        // (metrics), or a default one
        static CalendarStyle FromTheme(const UltraCanvasTheme& theme, const CalendarStyle& base);
        static CalendarStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, CalendarStyle()); }
        static CalendarStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== CALENDAR VIEW =====
// A standalone, always-visible calendar grid. Can be embedded in any container
// (inline philosophy) or hosted inside an UltraCanvasDatePicker popup.
    class UltraCanvasCalendarView : public UltraCanvasUIElement {
    public:
        // ===== CALLBACKS =====
        std::function<void(const UCDate&)> onDateSelected;                 // Single/Multiple: a date was (de)selected
        std::function<void(const UCDate&, const UCDate&)> onRangeSelected; // Range/Week: a span was completed
        std::function<void(const std::vector<UCDate>&)> onMultipleChanged; // Multiple: full set after a toggle
        std::function<void(const UCDate&)> onDateActivated;                // commit gesture (host should close popup)
        std::function<void(int, int)> onVisibleMonthChanged;               // (year, month) when the visible month changes

        UltraCanvasCalendarView(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasCalendarView(const std::string& identifier, float w, float h)
            : UltraCanvasCalendarView(identifier, -1, -1, w, h) {}
        explicit UltraCanvasCalendarView(const std::string& identifier)
            : UltraCanvasCalendarView(identifier, -1, -1, -1, -1) {}
        ~UltraCanvasCalendarView() override;

        // ===== SELECTION MODE =====
        void SetSelectionMode(DateSelectionMode mode);
        DateSelectionMode GetSelectionMode() const { return selectionMode; }

        // ===== SINGLE / MULTIPLE =====
        void SetSelectedDate(const UCDate& date, bool runCallbacks = false);
        UCDate GetSelectedDate() const { return selectedDate; }
        void ClearSelection(bool runCallbacks = false);

        void SetSelectedDates(const std::vector<UCDate>& dates);
        std::vector<UCDate> GetSelectedDates() const;

        // ===== RANGE / WEEK =====
        void SetRange(const UCDate& start, const UCDate& end, bool runCallbacks = false);
        UCDate GetRangeStart() const { return rangeStart; }
        UCDate GetRangeEnd() const { return rangeEnd; }

        // ===== VISIBLE MONTH =====
        void SetVisibleMonth(int year, int month);
        int GetVisibleYear() const { return visibleYear; }
        int GetVisibleMonth() const { return visibleMonth; }
        void GoToToday();

        // ===== CONSTRAINTS =====
        void SetMinDate(const UCDate& d) { minDate = d; RequestRedraw(); }
        void SetMaxDate(const UCDate& d) { maxDate = d; RequestRedraw(); }
        void SetDateEnabledPredicate(std::function<bool(const UCDate&)> pred) { dateEnabledPredicate = std::move(pred); RequestRedraw(); }
        bool IsDateSelectable(const UCDate& d) const;

        // ===== BLOCKED DATES =====
        // An explicit set of unavailable dates (e.g. already-booked nights).
        // Blocked dates cannot be selected, and — crucially for range/week
        // selection — a span may not stretch across a blocked date.
        void SetBlockedDates(const std::vector<UCDate>& dates);
        void AddBlockedDate(const UCDate& d);
        void BlockDateRange(const UCDate& start, const UCDate& end);
        void ClearBlockedDates();
        bool IsDateBlocked(const UCDate& d) const;
        // True if any date in the closed interval [a, b] is not selectable.
        bool RangeHasBlocked(const UCDate& a, const UCDate& b) const;
        // Furthest date reachable from 'start' toward 'target' without crossing
        // an unselectable/blocked day (used to cap a range's live preview).
        UCDate ClampRangeEnd(const UCDate& start, const UCDate& target) const;

        // ===== LOCALISATION / APPEARANCE =====
        // firstDayOfWeek: 0 = Sunday (default), 1 = Monday, ...
        void SetFirstDayOfWeek(int dow) { firstDayOfWeek = ((dow % 7) + 7) % 7; RequestRedraw(); }
        int GetFirstDayOfWeek() const { return firstDayOfWeek; }
        // The names come from the standard set's "weekday|Mo", "month|May"
        // and "month-short|May" entries in the current language, and follow
        // a language switched at run time (UltraLocalisation::SetLanguage)
        // without the picker being rebuilt. Names set here replace them and
        // stay through a switch; a size other than 7 / 12 is ignored.
        void SetWeekdayNames(const std::vector<std::string>& shortNames); // size 7, Sunday-first
        void SetMonthNames(const std::vector<std::string>& longNames,
                           const std::vector<std::string>& shortNames);   // size 12
        const std::vector<std::string>& GetWeekdayNames() const { return weekdayNames; }
        const std::vector<std::string>& GetMonthNamesLong() const { return monthNamesLong; }
        const std::vector<std::string>& GetMonthNamesShort() const { return monthNamesShort; }
        void SetShowWeekNumbers(bool show);
        void SetShowAdjacentMonthDays(bool show) { showAdjacentDays = show; RequestRedraw(); }
        void SetShowFooter(bool show) { showFooter = show; RequestRedraw(); }
        void SetWeekendDays(int dow1, int dow2) { weekendDay1 = dow1; weekendDay2 = dow2; RequestRedraw(); }

        // ===== MULTI-MONTH / SCROLL NAVIGATION =====
        // Number of month panels shown in one display block (default 1). With
        // n > 1, or with Scrolling navigation, the calendar renders a strip of
        // month panels laid out per the orientation.
        void SetMonthsPerView(int n);
        int GetMonthsPerView() const { return monthsPerView; }
        // Paged: chevrons step the block. Scrolling: a scrollbar moves through
        // the month range (chevrons are kept as an extra control).
        void SetNavigationMode(CalendarNavMode m);
        CalendarNavMode GetNavigationMode() const { return navMode; }
        // Orientation of the month strip / scroll axis.
        void SetOrientation(CalendarOrientation o);
        CalendarOrientation GetOrientation() const { return orientation; }
        // Explicit month range for Scrolling mode (defaults to min/max date, or
        // the visible month +/- 5 years when those are unbounded).
        void SetScrollMonthRange(const UCDate& from, const UCDate& to);

        // ===== STYLE =====
        void SetStyle(const CalendarStyle& s) { StyleSetByHand(); style = s; RequestRedraw(); }
        const CalendarStyle& GetStyle() const { return style; }
        CalendarStyle& GetStyle() { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(CalendarStyle::FromTheme(theme, style)); }

        // Preferred size for the current style/configuration (used when hosted
        // in a popup or to size an inline calendar).
        Size2Df GetPreferredSize() const;

        // ===== OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        bool AcceptsFocus() const override { return true; }

    private:
        // ----- internal layout description (recomputed from bounds) -----
        struct Layout {
            Rect2Df header;
            Rect2Df prevButton;
            Rect2Df titleButton;
            Rect2Df nextButton;
            Rect2Df weekdayRow;
            Rect2Df body;       // grid area (days/months/years)
            Rect2Df footer;     // valid only when showFooter
            Rect2Df todayButton;
            Rect2Df clearButton;
            float gridOriginX = 0;
            float gridOriginY = 0;
            float cellW = 0;
            float cellH = 0;
            float weekColW = 0; // 0 when week numbers hidden
            int cols = 7;
            int rows = 6;
        };
        Layout ComputeLayout() const;

        UCDate FirstVisibleCell() const;           // top-left day cell of the day grid
        UCDate DateForDayCell(int index) const;    // index 0..41
        int DayCellAtPoint(const Layout& l, const Point2Df& p) const; // -1 if none
        int GridCellAtPoint(const Layout& l, const Point2Df& p, int cols, int rows) const;

        void DrawDaysLevel(IRenderContext* ctx, const Layout& l);
        void DrawMonthsLevel(IRenderContext* ctx, const Layout& l);
        void DrawYearsLevel(IRenderContext* ctx, const Layout& l);
        void DrawHeader(IRenderContext* ctx, const Layout& l);
        void DrawFooter(IRenderContext* ctx, const Layout& l);
        void DrawCenteredText(IRenderContext* ctx, const std::string& text,
                              const Rect2Df& rect, const Color& color, float fontSize, FontWeight weight);
        // Shared day-cell renderer (single- and multi-month). visY/visM identify
        // the panel's month so out-of-month days can be dimmed.
        void DrawDayCell(IRenderContext* ctx, const Rect2Df& cell, const UCDate& d,
                         int visY, int visM, float cellW, float cellH);

        // ----- multi-month / scrolling -----
        bool UsesMultiMonth() const { return monthsPerView > 1 || navMode == CalendarNavMode::Scrolling; }
        // Whether out-of-month ("adjacent") days should be drawn / be selectable.
        // In multi-month layouts adjacent days are always suppressed: the same
        // date would otherwise appear in two panels (as an in-month day in one
        // and a faded adjacent day in the other), so a selection or range would
        // visibly highlight the day twice. Each panel therefore shows only its
        // own month's days.
        bool ShowAdjacentDaysEffective() const { return showAdjacentDays && !UsesMultiMonth(); }
        static long MonthIndex(int y, int m) { return static_cast<long>(y) * 12 + (m - 1); }
        static void FromMonthIndex(long idx, int& y, int& m) {
            y = static_cast<int>(idx / 12); m = static_cast<int>(idx % 12);
            if (m < 0) { m += 12; --y; } ++m;
        }
        void GetScrollRange(long& fromIdx, long& toIdx) const;

        struct PanelLayout {
            Rect2Df title, weekdayRow;
            float gridX = 0, gridY = 0, cellW = 0, cellH = 0, weekColW = 0;
        };
        PanelLayout PanelLayoutFor(const Rect2Df& panel) const;

        struct MultiLayout {
            Rect2Df panelsArea;
            Rect2Df footer, todayButton, clearButton;
            Rect2Df scrollStrip;          // the scrollbar's room beside the months
            bool hasScrollbar = false;
            float panelMain = 0;
        };
        MultiLayout ComputeMultiLayout() const;
        Rect2Df PanelRectAt(const MultiLayout& ml, float mainPos, float mainLen) const;
        float ViewportMain(const MultiLayout& ml) const;
        float ContentMain(const MultiLayout& ml) const;
        std::vector<std::pair<Rect2Df, long>> VisiblePanels(const MultiLayout& ml) const;
        void LayoutScrollbar(const MultiLayout& ml);
        void ClampScroll(const MultiLayout& ml);
        void AnimateScrollBy(float delta, const MultiLayout& ml);
        UCDate FirstCellFor(int year, int month) const;
        void DrawMonthPanel(IRenderContext* ctx, const Rect2Df& panel, int year, int month,
                            bool firstChevron, bool lastChevron);
        void DrawMultiMonth(IRenderContext* ctx);
        void DrawChevron(IRenderContext* ctx, const Rect2Df& r, bool left, bool hovered);
        bool OnEventMultiMonth(const UCEvent& event);
        void NavigateMulti(int monthDelta);
        void ScrollToMonth(int year, int month);

        bool InRangeHighlight(const UCDate& d) const;   // for fill between endpoints
        bool IsRangeEndpoint(const UCDate& d) const;
        bool IsSelected(const UCDate& d) const;

        void HandleDayClick(const UCDate& d);
        void NavigatePrev();
        void NavigateNext();
        void CycleTitle();        // drill up: Days -> Months -> Years
        void MoveFocus(int days); // keyboard focus movement within day grid
        void EnsureFocusVisible();
        bool HandleKeyDown(const UCEvent& event);

        std::string HeaderTitle() const;
        int DecadeStartYear() const { return (visibleYear / 10) * 10 - 1; }

        // ----- state -----
        DateSelectionMode selectionMode = DateSelectionMode::Single;
        CalendarViewLevel level = CalendarViewLevel::Days;

        UCDate selectedDate;                 // Single
        std::set<long> selectedOrdinals;     // Multiple (stored as ordinals for ordering)
        UCDate rangeStart, rangeEnd;         // Range / Week (completed span)
        bool selectingRange = false;         // Range: first endpoint chosen, awaiting second
        UCDate rangeHoverEnd;                // Range: live preview endpoint under cursor

        UCDate focusedDate;                  // keyboard focus cell (day grid)
        bool hasFocusCell = false;

        int visibleYear = 2026;
        int visibleMonth = 6;

        UCDate minDate, maxDate;             // empty = unbounded
        std::function<bool(const UCDate&)> dateEnabledPredicate;
        std::set<long> blockedOrdinals;      // explicitly unavailable dates

        int firstDayOfWeek = 0;              // 0 = Sunday
        int weekendDay1 = 0;                 // Sunday
        int weekendDay2 = 6;                 // Saturday
        bool showWeekNumbers = false;
        bool showAdjacentDays = true;
        bool showFooter = true;

        // multi-month / scrolling
        int monthsPerView = 1;
        CalendarNavMode navMode = CalendarNavMode::Paged;
        CalendarOrientation orientation = CalendarOrientation::Vertical;
        float scrollOffset = 0.0f;           // pixels along the scroll axis
        // The wheel and the track's page steps glide the month strip to their
        // target (see UltraCanvasSmoothScroll.h); dragging the thumb, revealing
        // a month and switching navigation mode position it directly.
        UltraCanvasSmoothScroll scrollAnim;
        UCDate scrollFrom, scrollTo;         // explicit scroll range (empty = derive)
        PaintedScrollbar scrollbar;

        std::vector<std::string> weekdayNames;   // Sunday-first, short
        std::vector<std::string> monthNamesLong;
        std::vector<std::string> monthNamesShort;
        bool customCalendarNames = false;        // set through SetWeekdayNames / SetMonthNames: kept through a language switch
        int languageHandler = 0;                 // UltraLocalisation change handler, removed in the destructor
        void ResolveCalendarNames();             // the current language's names into the three vectors

        // hover tracking (for hover highlight + range preview)
        UCDate hoverDate;
        int hoverNavRegion = 0;  // 0 none, 1 prev, 2 next, 3 title, 4 today, 5 clear
        int hoverCellIndex = -1; // hovered cell in Months/Years grids (-1 none)

        CalendarStyle style;

        bool IsWeekend(int dow) const { return dow == weekendDay1 || dow == weekendDay2; }
    };

// ===== DATE PICKER STYLE =====
    struct DatePickerStyle {
        Color backgroundColor   = Colors::White;
        Color hoverColor        = Color(247, 250, 255, 255);
        Color disabledColor     = Color(245, 245, 245, 255);
        Color borderColor       = Color(180, 180, 180, 255);
        Color focusBorderColor  = Colors::Selection;
        Color textColor         = Colors::Black;
        Color placeholderColor  = Color(160, 160, 160, 255);
        Color disabledTextColor = Color(150, 150, 150, 255);
        Color iconColor         = Color(90, 90, 90, 255);
        Color caretColor        = Colors::Black;

        float borderWidth   = 1.0f;
        float cornerRadius   = ThemeRadius::Control;   // or a number of pixels
        float paddingLeft    = 8.0f;
        float buttonWidth    = 28.0f;

        std::string fontFamily;
        float fontSize       = 12.0f;

        CalendarStyle calendarStyle;

        // The theme's roles: the well for the field with the control border
        // and the focus ring, the hover fill, the panel disabled, ink and the
        // caret in ink, faint ink for the hint, muted ink for the glyph; the
        // interface font at the body size; the calendar from
        // CalendarStyle::FromTheme - over a base's own shape (metrics), or a
        // default one
        static DatePickerStyle FromTheme(const UltraCanvasTheme& theme, const DatePickerStyle& base);
        static DatePickerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, DatePickerStyle()); }
        static DatePickerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// ===== DATE PICKER (dropdown calendar) =====
    // A container, not a bare element: the editable field is a real
    // UltraCanvasTextInput child (caret, selection, clipboard, undo, IME)
    // rather than a private buffer painted by hand.
    class UltraCanvasDatePicker : public UltraCanvasContainer {
    public:
        // ===== CALLBACKS =====
        std::function<void(const UCDate&)> onDateChanged;
        std::function<void(const UCDate&, const UCDate&)> onRangeChanged;
        std::function<void()> onCalendarOpened;
        std::function<void()> onCalendarClosed;

        UltraCanvasDatePicker(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasDatePicker(const std::string& identifier, float w, float h)
            : UltraCanvasDatePicker(identifier, -1, -1, w, h) {}
        explicit UltraCanvasDatePicker(const std::string& identifier)
            : UltraCanvasDatePicker(identifier, -1, -1, -1, -1) {}
        ~UltraCanvasDatePicker() override;

        // ===== CONFIG =====
        void SetSelectionMode(DateSelectionMode mode);
        DateSelectionMode GetSelectionMode() const;

        void SetSelectedDate(const UCDate& date, bool runCallbacks = false);
        UCDate GetSelectedDate() const;
        void SetRange(const UCDate& start, const UCDate& end, bool runCallbacks = false);
        UCDate GetRangeStart() const;
        UCDate GetRangeEnd() const;
        void Clear(bool runCallbacks = false);

        void SetDateFormat(const std::string& fmt) { dateFormat = fmt; SyncTextFromValue(); RequestRedraw(); }
        const std::string& GetDateFormat() const { return dateFormat; }
        // The hint shown while no date is in: reaches the field, whenever it
        // is set (until 2026-10 the field kept the hint it was made with).
        // Until one is set it is "Select a date" in the current language,
        // again when that changes.
        void SetPlaceholder(const std::string& text);
        const std::string& GetPlaceholder() const { return placeholder; }

        // Whether the user may type the date directly into the field.
        void SetAllowTextInput(bool allow);
        bool GetAllowTextInput() const { return allowTextInput; }

        // Constraints / localisation forwarded to the calendar.
        void SetMinDate(const UCDate& d) { calendar->SetMinDate(d); }
        void SetMaxDate(const UCDate& d) { calendar->SetMaxDate(d); }
        void SetDateEnabledPredicate(std::function<bool(const UCDate&)> pred) { calendar->SetDateEnabledPredicate(std::move(pred)); }
        void SetFirstDayOfWeek(int dow) { calendar->SetFirstDayOfWeek(dow); }

        // Blocked / unavailable dates (forwarded to the calendar). For a Range
        // picker these also prevent a span from crossing a blocked date.
        void SetBlockedDates(const std::vector<UCDate>& v) { calendar->SetBlockedDates(v); }
        void AddBlockedDate(const UCDate& d) { calendar->AddBlockedDate(d); }
        void BlockDateRange(const UCDate& s, const UCDate& e) { calendar->BlockDateRange(s, e); }
        void ClearBlockedDates() { calendar->ClearBlockedDates(); }

        // Multi-month / scroll configuration of the pop-up calendar. The popup
        // is sized from the calendar's preferred size, so it adapts automatically.
        void SetMonthsPerView(int n) { calendar->SetMonthsPerView(n); }
        void SetCalendarOrientation(CalendarOrientation o) { calendar->SetOrientation(o); }
        void SetCalendarNavigationMode(CalendarNavMode m) { calendar->SetNavigationMode(m); }
        void SetScrollMonthRange(const UCDate& from, const UCDate& to) { calendar->SetScrollMonthRange(from, to); }

        UltraCanvasCalendarView* GetCalendar() const { return calendar.get(); }

        // ===== POPUP STATE =====
        void OpenCalendar();
        void CloseCalendar();
        bool IsCalendarOpen() const { return calendarOpen; }

        // ===== STYLE =====
        void SetStyle(const DatePickerStyle& s);
        const DatePickerStyle& GetStyle() const { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(DatePickerStyle::FromTheme(theme, style)); }

        // ===== OVERRIDES =====
        void SetWindow(UltraCanvasWindowBase* win) override;
        void ForgetDestroyedWindow() override;
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        bool AcceptsFocus() const override { return true; }
        bool SetFocus(bool focus = true) override;

    private:
        void RenderField(IRenderContext* ctx);
        void RenderCalendarIcon(IRenderContext* ctx, const Rect2Df& rect, const Color& color);
        Rect2Df ButtonRect() const;
        Rect2Df TextRect() const;
        Point2Df CalculatePopupPosition() const;

        std::string BuildDisplayText() const;   // formatted value (or empty)
        void SyncTextFromValue();             // refresh the field from the value
        void CommitTextInput();               // parse the field -> value
        // Free text is only meaningful for a single date; the range / week /
        // multiple modes show a computed summary the user cannot type.
        bool CanTypeInField() const;
        void BuildTextInput();
        void PositionTextInput();
        void UpdateTextInputEditability();
        void SetValueFromCalendarSingle(const UCDate& d);

        bool HandleMouseDown(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);

        std::shared_ptr<UltraCanvasCalendarView> calendar;
        bool calendarOpen = false;

        std::string dateFormat = "yyyy-MM-dd";
        std::string placeholder;         // "Select a date", translated, until the application sets one
        bool customPlaceholder = false;
        int languageHandler = 0;         // UltraLocalisation change handler, removed in the destructor
        bool allowTextInput = true;

        // The editable field. Always present; read-only when typing does
        // not apply (SetAllowTextInput(false), or a non-Single mode).
        std::shared_ptr<UltraCanvasTextInput> textInput;
        bool syncingText = false;        // guard: suppress field feedback

        DatePickerStyle style;
    };

// ===== DATE RANGE PICKER =====
// How a from-to span (e.g. a hotel stay) is entered.
    enum class DateRangePickerMode {
        SingleField,   // one field; start and end chosen in one process (two clicks in one calendar)
        TwoFields      // separate check-in and check-out fields, each with its own calendar
    };

// A composite from-to picker built on top of UltraCanvasDatePicker. It links
// the endpoints (end >= start + minNights, capped by maxNights) and honours a
// shared set of blocked dates so a stay can never span an unavailable night.
    class UltraCanvasDateRangePicker : public UltraCanvasContainer {
    public:
        std::function<void(const UCDate&)> onStartChanged;
        std::function<void(const UCDate&)> onEndChanged;
        std::function<void(const UCDate&, const UCDate&)> onRangeChanged; // both endpoints valid

        UltraCanvasDateRangePicker(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasDateRangePicker(const std::string& identifier, float w, float h)
            : UltraCanvasDateRangePicker(identifier, -1, -1, w, h) {}
        ~UltraCanvasDateRangePicker() override;

        // ===== MODE =====
        void SetMode(DateRangePickerMode m);
        DateRangePickerMode GetMode() const { return mode; }

        // ===== VALUES =====
        void SetStartDate(const UCDate& d, bool runCallbacks = false);
        void SetEndDate(const UCDate& d, bool runCallbacks = false);
        void SetRange(const UCDate& start, const UCDate& end, bool runCallbacks = false);
        UCDate GetStartDate() const { return startDate; }
        UCDate GetEndDate() const { return endDate; }
        void Clear(bool runCallbacks = false);

        // ===== CONFIG =====
        void SetDateFormat(const std::string& fmt);
        // The hints of the empty field(s). Until they are set they are
        // "Check-in" and "Check-out" in the current language, again when
        // that changes.
        void SetFieldLabels(const std::string& startLbl, const std::string& endLbl);
        void SetMinNights(int n);             // end >= start + n (default 1)
        void SetMaxNights(int n);             // <= 0 means unlimited
        void SetFirstDayOfWeek(int dow);

        // Multi-month / scroll configuration applied to the pop-up calendars.
        // A 2-month scrolling calendar is the typical hotel-stay layout.
        void SetMonthsPerView(int n);
        void SetCalendarOrientation(CalendarOrientation o);
        void SetCalendarNavigationMode(CalendarNavMode m);

        // ===== CONSTRAINTS / BLOCKED DATES =====
        void SetMinDate(const UCDate& d);
        void SetMaxDate(const UCDate& d);
        void SetDateEnabledPredicate(std::function<bool(const UCDate&)> pred);
        void SetBlockedDates(const std::vector<UCDate>& dates);
        void AddBlockedDate(const UCDate& d);
        void BlockDateRange(const UCDate& start, const UCDate& end);
        void ClearBlockedDates();

        // ===== STYLE =====
        void SetStyle(const DatePickerStyle& s);
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(DatePickerStyle::FromTheme(theme, style)); }

        // ===== OVERRIDES =====
        void SetBounds(const Rect2Df& b) override;

    private:
        void Rebuild();
        void ResolveFieldLabels();       // the picker's own labels, in the current language
        void ShowFieldLabels();          // startLabel / endLabel -> the fields' hints
        void LayoutFields();
        void ApplyConstraintsToCalendars();
        bool BaseSelectable(const UCDate& d) const;     // min/max + blocked + user predicate
        bool IntervalAllSelectable(const UCDate& a, const UCDate& b) const;
        std::vector<UCDate> BlockedList() const;
        void HandleStartChosen(const UCDate& d);
        void HandleEndChosen(const UCDate& d);
        void HandleSingleRange(const UCDate& s, const UCDate& e);
        void FireRangeIfComplete();

        DateRangePickerMode mode = DateRangePickerMode::TwoFields;
        UCDate startDate, endDate;
        UCDate minDate, maxDate;
        int minNights = 1;
        int maxNights = 0;        // <= 0 = unlimited
        int firstDayOfWeek = 0;
        int calMonthsPerView = 1;
        CalendarOrientation calOrientation = CalendarOrientation::Vertical;
        CalendarNavMode calNavMode = CalendarNavMode::Paged;
        std::string dateFormat = "yyyy-MM-dd";
        std::string startLabel;          // "Check-in", translated, until SetFieldLabels
        std::string endLabel;            // "Check-out", the same
        bool customFieldLabels = false;
        int languageHandler = 0;         // UltraLocalisation change handler, removed in the destructor
        std::set<long> blockedOrdinals;
        std::function<bool(const UCDate&)> userPredicate;
        DatePickerStyle style;

        std::shared_ptr<UltraCanvasDatePicker> startPicker;
        std::shared_ptr<UltraCanvasDatePicker> endPicker;
        std::shared_ptr<UltraCanvasDatePicker> singlePicker;
        std::shared_ptr<UltraCanvasUIElement> sepLabel;
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasDatePicker> CreateDatePicker(
            const std::string& identifier, float x, float y, float w, float h = 26) {
        return std::make_shared<UltraCanvasDatePicker>(identifier, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasDateRangePicker> CreateDateRangePicker(
            const std::string& identifier, float x, float y, float w, float h = 28,
            DateRangePickerMode mode = DateRangePickerMode::TwoFields) {
        auto p = std::make_shared<UltraCanvasDateRangePicker>(identifier, x, y, w, h);
        p->SetMode(mode);
        return p;
    }

    inline std::shared_ptr<UltraCanvasCalendarView> CreateCalendarView(
            const std::string& identifier, float x, float y) {
        auto cal = std::make_shared<UltraCanvasCalendarView>(identifier, x, y, 0, 0);
        Size2Df pref = cal->GetPreferredSize();
        cal->SetElementSize(pref);
        return cal;
    }

// ===== PREDEFINED CALENDAR STYLES =====
    namespace CalendarStyles {
        inline CalendarStyle Default() { return CalendarStyle(); }

        inline CalendarStyle Compact() {
            CalendarStyle s;
            s.cellWidth = 28.0f;
            s.cellHeight = 26.0f;
            s.headerHeight = 32.0f;
            s.weekdayRowHeight = 18.0f;
            s.footerHeight = 28.0f;
            s.panelPadding = 6.0f;
            s.fontSize = 11.0f;
            s.headerFontSize = 12.0f;
            return s;
        }

        inline CalendarStyle Dark() {
            CalendarStyle s;
            s.backgroundColor       = Color(43, 47, 54, 255);
            s.borderColor           = Color(70, 76, 86, 255);
            s.headerBackgroundColor = Color(43, 47, 54, 255);
            s.headerTextColor       = Color(230, 232, 236, 255);
            s.headerHoverColor      = Color(58, 64, 74, 255);
            s.navArrowColor         = Color(170, 176, 186, 255);
            s.navArrowHoverColor    = Color(120, 170, 255, 255);
            s.weekdayTextColor      = Color(140, 146, 156, 255);
            s.weekendWeekdayColor   = Color(225, 130, 130, 255);
            s.cellTextColor         = Color(220, 224, 230, 255);
            s.adjacentMonthColor    = Color(95, 101, 111, 255);
            s.weekendTextColor      = Color(225, 130, 130, 255);
            s.disabledTextColor     = Color(80, 85, 94, 255);
            s.hoverColor            = Color(58, 64, 74, 255);
            s.selectedColor         = Color(70, 130, 230, 255);
            s.selectedTextColor     = Colors::White;
            s.todayBorderColor      = Color(120, 170, 255, 255);
            s.focusBorderColor      = Color(120, 170, 255, 255);
            s.rangeFillColor        = Color(54, 72, 102, 255);
            s.weekNumberColor       = Color(110, 116, 126, 255);
            s.footerTextColor       = Color(120, 170, 255, 255);
            s.footerHoverColor      = Color(58, 64, 74, 255);
            s.footerSeparatorColor  = Color(70, 76, 86, 255);
            return s;
        }
    }

} // namespace UltraCanvas
