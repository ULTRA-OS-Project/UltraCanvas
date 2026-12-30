// core/UltraCanvasDatePicker.cpp
// Implementation of UCDate, UltraCanvasCalendarView and UltraCanvasDatePicker.
// The history is in the header (include/UltraCanvasDatePicker.h).
// Version: 1.6.2 - Super+Space, Ctrl+Space and Alt+Space choose no day
// Version: 1.6.1 - a right-to-left hint keeps the field's margin from the button
// Version: 1.6.0 - the picker's own hint is translated and follows the language, the range picker's two as well
// Version: 1.5.0 - ForgetDestroyedWindow reaches its calendar, which SetWindow reaches too
// Version: 1.4.0 - SetPlaceholder reaches the field after it was built
// Version: 1.3.2 - the range field's separator is an en dash
// Version: 1.3.1 - the calendar is kept inside the window vertically
// Version: 1.3.0 - the typed field is an UltraCanvasTextInput child
// Author: UltraCanvas Framework
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <ctime>
#include <cstdio>
#include <cctype>
#include <algorithm>

namespace UltraCanvas {

// =====================================================================
//  UCDate
// =====================================================================

    bool UCDate::IsLeapYear(int y) {
        return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    }

    int UCDate::DaysInMonth(int y, int m) {
        static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (m < 1 || m > 12) return 30;
        if (m == 2 && IsLeapYear(y)) return 29;
        return d[m - 1];
    }

    bool UCDate::IsValid() const {
        if (year == 0 || month < 1 || month > 12) return false;
        return day >= 1 && day <= DaysInMonth(year, month);
    }

    // Sakamoto's algorithm: 0 = Sunday .. 6 = Saturday.
    int UCDate::DayOfWeek() const {
        static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
        int y = year;
        if (month < 3) y -= 1;
        int r = (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7;
        return (r + 7) % 7;
    }

    // Days from civil (Howard Hinnant), shifted so 1970-01-01 == 0.
    long UCDate::ToOrdinal() const {
        long y = year;
        y -= (month <= 2);
        long era = (y >= 0 ? y : y - 399) / 400;
        long yoe = y - era * 400;
        long mp = (month + (month > 2 ? -3 : 9));
        long doy = (153 * mp + 2) / 5 + day - 1;
        long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + doe - 719468;
    }

    UCDate UCDate::FromOrdinal(long z) {
        z += 719468;
        long era = (z >= 0 ? z : z - 146096) / 146097;
        long doe = z - era * 146097;
        long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        long y = yoe + era * 400;
        long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        long mp = (5 * doy + 2) / 153;
        long d = doy - (153 * mp + 2) / 5 + 1;
        long m = mp < 10 ? mp + 3 : mp - 9;
        return UCDate(static_cast<int>(y + (m <= 2)), static_cast<int>(m), static_cast<int>(d));
    }

    UCDate UCDate::AddMonths(int n) const {
        long zeroBased = static_cast<long>(year) * 12 + (month - 1) + n;
        long y = zeroBased / 12;
        long m = zeroBased % 12;
        if (m < 0) { m += 12; y -= 1; }
        int mm = static_cast<int>(m) + 1;
        int yy = static_cast<int>(y);
        int dd = std::min(day, DaysInMonth(yy, mm));
        return UCDate(yy, mm, dd);
    }

    int UCDate::ISOWeek() const {
        long ord = ToOrdinal();
        int dowMon = (DayOfWeek() + 6) % 7;      // 0 = Monday .. 6 = Sunday
        long thursdayOrd = ord - dowMon + 3;     // Thursday of this week
        UCDate th = FromOrdinal(thursdayOrd);
        long jan1 = UCDate(th.year, 1, 1).ToOrdinal();
        return static_cast<int>((thursdayOrd - jan1) / 7 + 1);
    }

    UCDate UCDate::Today() {
        std::time_t t = std::time(nullptr);
        std::tm tmv {};
#if defined(_WIN32) || defined(_WIN64)
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        return UCDate(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
    }

    std::string UCDate::Format(const std::string& fmt) const {
        if (IsEmpty()) return "";
        std::string out;
        size_t i = 0;
        auto run = [&](char c) {
            size_t n = 0;
            while (i + n < fmt.size() && fmt[i + n] == c) ++n;
            return n;
        };
        char buf[16];
        while (i < fmt.size()) {
            char c = fmt[i];
            if (c == 'y') {
                size_t n = run('y');
                if (n <= 2) snprintf(buf, sizeof buf, "%02d", (year % 100 + 100) % 100);
                else        snprintf(buf, sizeof buf, "%04d", year);
                out += buf; i += n;
            } else if (c == 'M') {
                size_t n = run('M');
                if (n >= 2) snprintf(buf, sizeof buf, "%02d", month);
                else        snprintf(buf, sizeof buf, "%d", month);
                out += buf; i += n;
            } else if (c == 'd') {
                size_t n = run('d');
                if (n >= 2) snprintf(buf, sizeof buf, "%02d", day);
                else        snprintf(buf, sizeof buf, "%d", day);
                out += buf; i += n;
            } else {
                out += c; ++i;
            }
        }
        return out;
    }

    bool UCDate::Parse(const std::string& text, const std::string& fmt, UCDate& out) {
        // Field order from the format string.
        std::vector<char> order;
        for (size_t i = 0; i < fmt.size();) {
            char c = fmt[i];
            if (c == 'y' || c == 'M' || c == 'd') {
                order.push_back(c);
                while (i < fmt.size() && fmt[i] == c) ++i;
            } else {
                ++i;
            }
        }
        if (order.empty()) return false;

        // Numeric groups from the input.
        std::vector<int> nums;
        for (size_t i = 0; i < text.size();) {
            if (std::isdigit(static_cast<unsigned char>(text[i]))) {
                int v = 0;
                while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
                    v = v * 10 + (text[i] - '0');
                    ++i;
                }
                nums.push_back(v);
            } else {
                ++i;
            }
        }
        if (nums.size() < order.size()) return false;

        int y = 0, m = 0, d = 0;
        for (size_t k = 0; k < order.size(); ++k) {
            int v = nums[k];
            switch (order[k]) {
                case 'y': y = v; break;
                case 'M': m = v; break;
                case 'd': d = v; break;
            }
        }
        if (y > 0 && y < 100) y += 2000;
        UCDate candidate(y, m, d);
        if (!candidate.IsValid()) return false;
        out = candidate;
        return true;
    }

// =====================================================================
//  UltraCanvasCalendarView
// =====================================================================

    UltraCanvasCalendarView::UltraCanvasCalendarView(const std::string& identifier,
                                                     float x, float y, float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        // The current language's calendar names, and again whenever the
        // language changes while the picker is open - unless the
        // application set names of its own.
        ResolveCalendarNames();
        languageHandler = UltraLocalisation::AddChangeHandler([this](const std::string&) {
            if (customCalendarNames) return;
            ResolveCalendarNames();
            RequestRedraw();
        });
        UCDate today = UCDate::Today();
        visibleYear = today.year;
        visibleMonth = today.month;
        ApplyThemeIfFollowing();
    }

    Size2Df UltraCanvasCalendarView::GetPreferredSize() const {
        float panelW = (showWeekNumbers ? style.weekNumberColumnWidth : 0.0f) + 7.0f * style.cellWidth;
        float panelH = style.headerHeight + style.weekdayRowHeight + 6.0f * style.cellHeight;
        float pad = style.panelPadding * 2.0f;
        float footer = showFooter ? style.footerHeight : 0.0f;

        if (!UsesMultiMonth()) {
            return Size2Df(panelW + pad, pad + panelH + footer);
        }

        int n = monthsPerView < 1 ? 1 : monthsPerView;
        float scrollbar = (navMode == CalendarNavMode::Scrolling) ? 12.0f : 0.0f;
        if (orientation == CalendarOrientation::Vertical) {
            return Size2Df(panelW + pad + scrollbar, pad + n * panelH + footer);
        }
        return Size2Df(pad + n * panelW + scrollbar, pad + panelH + footer);
    }

    void UltraCanvasCalendarView::SetSelectionMode(DateSelectionMode mode) {
        selectionMode = mode;
        selectingRange = false;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetSelectedDate(const UCDate& date, bool runCallbacks) {
        selectedDate = date;
        if (date.IsValid()) {
            visibleYear = date.year;
            visibleMonth = date.month;
            focusedDate = date;
            hasFocusCell = true;
        }
        if (runCallbacks && onDateSelected) onDateSelected(selectedDate);
        RequestRedraw();
    }

    void UltraCanvasCalendarView::ClearSelection(bool runCallbacks) {
        selectedDate = UCDate();
        selectedOrdinals.clear();
        rangeStart = rangeEnd = UCDate();
        selectingRange = false;
        if (runCallbacks) {
            if (onDateSelected) onDateSelected(UCDate());
            if (onMultipleChanged) onMultipleChanged({});
        }
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetSelectedDates(const std::vector<UCDate>& dates) {
        selectedOrdinals.clear();
        for (const auto& d : dates) {
            if (d.IsValid()) selectedOrdinals.insert(d.ToOrdinal());
        }
        RequestRedraw();
    }

    std::vector<UCDate> UltraCanvasCalendarView::GetSelectedDates() const {
        std::vector<UCDate> result;
        result.reserve(selectedOrdinals.size());
        for (long ord : selectedOrdinals) result.push_back(UCDate::FromOrdinal(ord));
        return result;
    }

    void UltraCanvasCalendarView::SetRange(const UCDate& start, const UCDate& end, bool runCallbacks) {
        UCDate s = start, e = end;
        if (s.IsValid() && e.IsValid() && e < s) std::swap(s, e);
        rangeStart = s;
        rangeEnd = e;
        selectingRange = false;
        if (s.IsValid()) { visibleYear = s.year; visibleMonth = s.month; }
        if (runCallbacks && onRangeSelected && s.IsValid() && e.IsValid()) onRangeSelected(s, e);
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetVisibleMonth(int year, int month) {
        while (month < 1) { month += 12; year--; }
        while (month > 12) { month -= 12; year++; }
        if (year == visibleYear && month == visibleMonth) return;
        visibleYear = year;
        visibleMonth = month;
        if (onVisibleMonthChanged) onVisibleMonthChanged(visibleYear, visibleMonth);
        RequestRedraw();
    }

    void UltraCanvasCalendarView::GoToToday() {
        UCDate t = UCDate::Today();
        SetVisibleMonth(t.year, t.month);
    }

    UltraCanvasCalendarView::~UltraCanvasCalendarView() {
        if (languageHandler != 0) UltraLocalisation::RemoveChangeHandler(languageHandler);
    }

    void UltraCanvasCalendarView::ResolveCalendarNames() {
        weekdayNames = {TrC("weekday", "Su"), TrC("weekday", "Mo"), TrC("weekday", "Tu"), TrC("weekday", "We"),
                        TrC("weekday", "Th"), TrC("weekday", "Fr"), TrC("weekday", "Sa")};
        monthNamesLong = {TrC("month", "January"), TrC("month", "February"), TrC("month", "March"),
                          TrC("month", "April"), TrC("month", "May"), TrC("month", "June"),
                          TrC("month", "July"), TrC("month", "August"), TrC("month", "September"),
                          TrC("month", "October"), TrC("month", "November"), TrC("month", "December")};
        monthNamesShort = {TrC("month-short", "Jan"), TrC("month-short", "Feb"), TrC("month-short", "Mar"),
                           TrC("month-short", "Apr"), TrC("month-short", "May"), TrC("month-short", "Jun"),
                           TrC("month-short", "Jul"), TrC("month-short", "Aug"), TrC("month-short", "Sep"),
                           TrC("month-short", "Oct"), TrC("month-short", "Nov"), TrC("month-short", "Dec")};
    }

    void UltraCanvasCalendarView::SetWeekdayNames(const std::vector<std::string>& shortNames) {
        if (shortNames.size() == 7) { weekdayNames = shortNames; customCalendarNames = true; RequestRedraw(); }
    }

    void UltraCanvasCalendarView::SetMonthNames(const std::vector<std::string>& longNames,
                                                const std::vector<std::string>& shortNames) {
        if (longNames.size() == 12) { monthNamesLong = longNames; customCalendarNames = true; }
        if (shortNames.size() == 12) { monthNamesShort = shortNames; customCalendarNames = true; }
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetShowWeekNumbers(bool show) {
        showWeekNumbers = show;
        RequestRedraw();
    }

    bool UltraCanvasCalendarView::IsDateSelectable(const UCDate& d) const {
        if (!d.IsValid()) return false;
        if (minDate.IsValid() && d < minDate) return false;
        if (maxDate.IsValid() && d > maxDate) return false;
        if (IsDateBlocked(d)) return false;
        if (dateEnabledPredicate && !dateEnabledPredicate(d)) return false;
        return true;
    }

    // ---- blocked dates ----------------------------------------------

    void UltraCanvasCalendarView::SetBlockedDates(const std::vector<UCDate>& dates) {
        blockedOrdinals.clear();
        for (const auto& d : dates)
            if (d.IsValid()) blockedOrdinals.insert(d.ToOrdinal());
        RequestRedraw();
    }

    void UltraCanvasCalendarView::AddBlockedDate(const UCDate& d) {
        if (d.IsValid()) { blockedOrdinals.insert(d.ToOrdinal()); RequestRedraw(); }
    }

    void UltraCanvasCalendarView::BlockDateRange(const UCDate& start, const UCDate& end) {
        if (!start.IsValid() || !end.IsValid()) return;
        long a = start.ToOrdinal(), b = end.ToOrdinal();
        if (b < a) std::swap(a, b);
        for (long o = a; o <= b; ++o) blockedOrdinals.insert(o);
        RequestRedraw();
    }

    void UltraCanvasCalendarView::ClearBlockedDates() {
        blockedOrdinals.clear();
        RequestRedraw();
    }

    bool UltraCanvasCalendarView::IsDateBlocked(const UCDate& d) const {
        return d.IsValid() && blockedOrdinals.count(d.ToOrdinal()) > 0;
    }

    bool UltraCanvasCalendarView::RangeHasBlocked(const UCDate& a, const UCDate& b) const {
        long lo = a.ToOrdinal(), hi = b.ToOrdinal();
        if (hi < lo) std::swap(lo, hi);
        for (long o = lo; o <= hi; ++o)
            if (!IsDateSelectable(UCDate::FromOrdinal(o))) return true;
        return false;
    }

    UCDate UltraCanvasCalendarView::ClampRangeEnd(const UCDate& start, const UCDate& target) const {
        if (!start.IsValid()) return target;
        if (target == start) return start;
        int dir = (target < start) ? -1 : 1;
        UCDate cur = start, last = start;
        while (!(cur == target)) {
            UCDate nxt = cur.AddDays(dir);
            if (!IsDateSelectable(nxt)) break;
            last = nxt;
            cur = nxt;
        }
        return last;
    }

    UCDate UltraCanvasCalendarView::FirstVisibleCell() const {
        UCDate first(visibleYear, visibleMonth, 1);
        int offset = (first.DayOfWeek() - firstDayOfWeek + 7) % 7;
        return first.AddDays(-offset);
    }

    UCDate UltraCanvasCalendarView::DateForDayCell(int index) const {
        return FirstVisibleCell().AddDays(index);
    }

    bool UltraCanvasCalendarView::IsSelected(const UCDate& d) const {
        switch (selectionMode) {
            case DateSelectionMode::Single:
                return d == selectedDate;
            case DateSelectionMode::Multiple:
                return selectedOrdinals.count(d.ToOrdinal()) > 0;
            case DateSelectionMode::Range:
            case DateSelectionMode::Week:
                return (rangeStart.IsValid() && d == rangeStart) ||
                       (rangeEnd.IsValid() && d == rangeEnd) ||
                       (selectingRange && rangeHoverEnd.IsValid() && d == rangeHoverEnd);
        }
        return false;
    }

    bool UltraCanvasCalendarView::InRangeHighlight(const UCDate& d) const {
        if (selectionMode != DateSelectionMode::Range && selectionMode != DateSelectionMode::Week)
            return false;
        UCDate lo = rangeStart, hi = rangeEnd;
        if (selectingRange && rangeStart.IsValid()) {
            lo = rangeStart;
            hi = rangeHoverEnd.IsValid() ? rangeHoverEnd : rangeStart;
        }
        if (!lo.IsValid() || !hi.IsValid()) return false;
        if (hi < lo) std::swap(lo, hi);
        return !(d < lo) && !(hi < d);
    }

    bool UltraCanvasCalendarView::IsRangeEndpoint(const UCDate& d) const {
        return IsSelected(d);
    }

    // ---- layout -----------------------------------------------------

    UltraCanvasCalendarView::Layout UltraCanvasCalendarView::ComputeLayout() const {
        Rect2Df b = GetLocalBounds();
        Layout L;
        float pad = style.panelPadding;
        float innerX = pad;
        float innerW = b.width - pad * 2.0f;

        L.header = Rect2Df(innerX, pad, innerW, style.headerHeight);
        float navW = style.headerHeight;
        L.prevButton = Rect2Df(L.header.x, L.header.y, navW, L.header.height);
        L.nextButton = Rect2Df(L.header.Right() - navW, L.header.y, navW, L.header.height);
        L.titleButton = Rect2Df(L.prevButton.Right(), L.header.y,
                                L.nextButton.x - L.prevButton.Right(), L.header.height);

        float footerH = showFooter ? style.footerHeight : 0.0f;
        L.footer = Rect2Df(innerX, b.height - pad - footerH, innerW, footerH);
        L.todayButton = Rect2Df(L.footer.x, L.footer.y, L.footer.width / 2.0f, L.footer.height);
        L.clearButton = Rect2Df(L.footer.x + L.footer.width / 2.0f, L.footer.y,
                                L.footer.width / 2.0f, L.footer.height);

        L.weekColW = showWeekNumbers ? style.weekNumberColumnWidth : 0.0f;

        float bodyBottom = showFooter ? L.footer.y : (b.height - pad);
        float bodyTop;
        if (level == CalendarViewLevel::Days) {
            L.weekdayRow = Rect2Df(innerX, L.header.Bottom(), innerW, style.weekdayRowHeight);
            bodyTop = L.weekdayRow.Bottom();
            L.cols = 7; L.rows = 6;
            L.body = Rect2Df(innerX, bodyTop, innerW, bodyBottom - bodyTop);
            L.cellW = (L.body.width - L.weekColW) / 7.0f;
            L.cellH = L.body.height / 6.0f;
            L.gridOriginX = L.body.x + L.weekColW;
            L.gridOriginY = L.body.y;
        } else {
            L.weekdayRow = Rect2Df(innerX, L.header.Bottom(), innerW, 0.0f);
            bodyTop = L.header.Bottom();
            L.cols = 4; L.rows = 3;
            L.body = Rect2Df(innerX, bodyTop, innerW, bodyBottom - bodyTop);
            L.cellW = L.body.width / 4.0f;
            L.cellH = L.body.height / 3.0f;
            L.gridOriginX = L.body.x;
            L.gridOriginY = L.body.y;
        }
        return L;
    }

    int UltraCanvasCalendarView::DayCellAtPoint(const Layout& l, const Point2Df& p) const {
        if (p.x < l.gridOriginX || p.y < l.gridOriginY) return -1;
        int col = static_cast<int>((p.x - l.gridOriginX) / l.cellW);
        int row = static_cast<int>((p.y - l.gridOriginY) / l.cellH);
        if (col < 0 || col > 6 || row < 0 || row > 5) return -1;
        return row * 7 + col;
    }

    int UltraCanvasCalendarView::GridCellAtPoint(const Layout& l, const Point2Df& p, int cols, int rows) const {
        if (p.x < l.gridOriginX || p.y < l.gridOriginY) return -1;
        int col = static_cast<int>((p.x - l.gridOriginX) / l.cellW);
        int row = static_cast<int>((p.y - l.gridOriginY) / l.cellH);
        if (col < 0 || col >= cols || row < 0 || row >= rows) return -1;
        return row * cols + col;
    }

    // ---- rendering --------------------------------------------------

    void UltraCanvasCalendarView::DrawCenteredText(IRenderContext* ctx, const std::string& text,
                                                   const Rect2Df& rect, const Color& color,
                                                   float fontSize, FontWeight weight) {
        if (text.empty()) return;
        ctx->SetFontFace(style.fontFamily, weight, FontSlant::Normal);
        ctx->SetFontSize(fontSize);
        ctx->SetTextPaint(color);
        Size2Di ts = ctx->GetTextLineDimensions(text);
        float tx = rect.x + (rect.width - ts.width) / 2.0f;
        float ty = rect.y + (rect.height - ts.height) / 2.0f;
        ctx->DrawText(text, Point2Dd(tx, ty));
    }

    void UltraCanvasCalendarView::DrawHeader(IRenderContext* ctx, const Layout& l) {
        // Title (with hover background)
        if (hoverNavRegion == 3) {
            ctx->DrawFilledRectangle(l.titleButton, style.headerHoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
        }
        DrawCenteredText(ctx, HeaderTitle(), l.titleButton, style.headerTextColor,
                         style.headerFontSize, FontWeight::Bold);

        // Navigation chevrons
        DrawChevron(ctx, l.prevButton, true, hoverNavRegion == 1);
        DrawChevron(ctx, l.nextButton, false, hoverNavRegion == 2);
    }

    void UltraCanvasCalendarView::DrawChevron(IRenderContext* ctx, const Rect2Df& r, bool left, bool hovered) {
        Color c = hovered ? style.navArrowHoverColor : style.navArrowColor;
        ctx->SetStrokePaint(c);
        ctx->SetStrokeWidth(1.6f);
        float cx = r.x + r.width / 2.0f;
        float cy = r.y + r.height / 2.0f;
        float s = 4.0f;
        if (left) {
            ctx->DrawLine(Point2Dd(cx + s * 0.5, cy - s), Point2Dd(cx - s * 0.5, cy));
            ctx->DrawLine(Point2Dd(cx - s * 0.5, cy), Point2Dd(cx + s * 0.5, cy + s));
        } else {
            ctx->DrawLine(Point2Dd(cx - s * 0.5, cy - s), Point2Dd(cx + s * 0.5, cy));
            ctx->DrawLine(Point2Dd(cx + s * 0.5, cy), Point2Dd(cx - s * 0.5, cy + s));
        }
    }

    void UltraCanvasCalendarView::DrawFooter(IRenderContext* ctx, const Layout& l) {
        if (!showFooter || l.footer.height <= 0) return;
        ctx->SetStrokePaint(style.footerSeparatorColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(l.footer.x, l.footer.y), Point2Dd(l.footer.Right(), l.footer.y));

        if (hoverNavRegion == 4)
            ctx->DrawFilledRectangle(l.todayButton, style.footerHoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
        if (hoverNavRegion == 5)
            ctx->DrawFilledRectangle(l.clearButton, style.footerHoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);

        DrawCenteredText(ctx, Tr("Today"), l.todayButton, style.footerTextColor, style.fontSize, FontWeight::Normal);
        DrawCenteredText(ctx, Tr("Clear"), l.clearButton, style.footerTextColor, style.fontSize, FontWeight::Normal);
    }

    void UltraCanvasCalendarView::DrawDaysLevel(IRenderContext* ctx, const Layout& l) {
        // Weekday header row
        for (int col = 0; col < 7; ++col) {
            int dow = (firstDayOfWeek + col) % 7;
            Rect2Df r(l.gridOriginX + col * l.cellW, l.weekdayRow.y, l.cellW, l.weekdayRow.height);
            Color c = IsWeekend(dow) ? style.weekendWeekdayColor : style.weekdayTextColor;
            DrawCenteredText(ctx, weekdayNames[dow], r, c, style.fontSize, FontWeight::Normal);
        }

        UCDate today = UCDate::Today();

        // Week numbers
        if (showWeekNumbers) {
            for (int row = 0; row < 6; ++row) {
                UCDate d = DateForDayCell(row * 7);
                Rect2Df r(l.body.x, l.gridOriginY + row * l.cellH, l.weekColW, l.cellH);
                DrawCenteredText(ctx, std::to_string(d.ISOWeek()), r, style.weekNumberColor,
                                 style.fontSize - 1.0f, FontWeight::Normal);
            }
        }

        // Day cells
        for (int i = 0; i < 42; ++i) {
            UCDate d = DateForDayCell(i);
            bool inMonth = (d.month == visibleMonth && d.year == visibleYear);
            if (!inMonth && !showAdjacentDays) continue;

            int col = i % 7, row = i / 7;
            Rect2Df cell(l.gridOriginX + col * l.cellW, l.gridOriginY + row * l.cellH, l.cellW, l.cellH);
            DrawDayCell(ctx, cell, d, visibleYear, visibleMonth, l.cellW, l.cellH);
        }
    }

    UCDate UltraCanvasCalendarView::FirstCellFor(int year, int month) const {
        UCDate first(year, month, 1);
        int offset = (first.DayOfWeek() - firstDayOfWeek + 7) % 7;
        return first.AddDays(-offset);
    }

    void UltraCanvasCalendarView::DrawDayCell(IRenderContext* ctx, const Rect2Df& cell, const UCDate& d,
                                              int visY, int visM, float cellW, float cellH) {
        bool inMonth = (d.month == visM && d.year == visY);
        if (!inMonth && !ShowAdjacentDaysEffective()) return;

        bool selectable = IsDateSelectable(d);
        bool selected = IsSelected(d);
        bool inRange = InRangeHighlight(d);
        bool isToday = (d == UCDate::Today());
        bool isFocus = hasFocusCell && d == focusedDate && IsFocused();
        bool isHover = (d == hoverDate);

        if (inRange && !selected) {
            ctx->DrawFilledRectangle(cell, style.rangeFillColor, 0.0f, Colors::Transparent, 0.0f);
        }

        float side = std::min(cellW, cellH) - 4.0f;
        if (side < 6.0f) side = std::min(cellW, cellH);
        Rect2Df hi(cell.x + (cell.width - side) / 2.0f, cell.y + (cell.height - side) / 2.0f, side, side);

        if (selected) {
            ctx->DrawFilledRectangle(hi, style.selectedColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
        } else if (isHover && selectable) {
            ctx->DrawFilledRectangle(hi, style.hoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
        }
        if (isToday && !selected) {
            ctx->DrawFilledRectangle(hi, Colors::Transparent, 1.0f, style.todayBorderColor, style.cellCornerRadius);
        }
        if (isFocus && !selected) {
            ctx->DrawFilledRectangle(hi, Colors::Transparent, 1.0f, style.focusBorderColor, style.cellCornerRadius);
        }

        Color tc;
        if (selected)            tc = style.selectedTextColor;
        else if (!selectable)    tc = style.disabledTextColor;
        else if (!inMonth)       tc = style.adjacentMonthColor;
        else if (IsWeekend(d.DayOfWeek())) tc = style.weekendTextColor;
        else                     tc = style.cellTextColor;

        DrawCenteredText(ctx, std::to_string(d.day), cell, tc, style.fontSize, FontWeight::Normal);

        if (IsDateBlocked(d) && (inMonth || ShowAdjacentDaysEffective())) {
            float my = cell.y + cell.height / 2.0f;
            float inset = std::min(cellW, cellH) * 0.30f;
            ctx->SetStrokePaint(style.blockedStrikeColor);
            ctx->SetStrokeWidth(1.2f);
            ctx->DrawLine(Point2Dd(cell.x + inset, my), Point2Dd(cell.Right() - inset, my));
        }
    }

    void UltraCanvasCalendarView::DrawMonthsLevel(IRenderContext* ctx, const Layout& l) {
        for (int i = 0; i < 12; ++i) {
            int col = i % 4, row = i / 4;
            Rect2Df cell(l.gridOriginX + col * l.cellW, l.gridOriginY + row * l.cellH, l.cellW, l.cellH);
            int month = i + 1;
            bool current = (month == visibleMonth);
            bool hover = (hoverCellIndex == i);

            float padX = 6.0f, padY = 5.0f;
            Rect2Df hi(cell.x + padX, cell.y + padY, cell.width - padX * 2, cell.height - padY * 2);
            if (current)      ctx->DrawFilledRectangle(hi, style.selectedColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
            else if (hover)   ctx->DrawFilledRectangle(hi, style.hoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);

            Color tc = current ? style.selectedTextColor : style.cellTextColor;
            DrawCenteredText(ctx, monthNamesShort[i], cell, tc, style.fontSize, FontWeight::Normal);
        }
    }

    void UltraCanvasCalendarView::DrawYearsLevel(IRenderContext* ctx, const Layout& l) {
        int startYear = DecadeStartYear();
        for (int i = 0; i < 12; ++i) {
            int col = i % 4, row = i / 4;
            Rect2Df cell(l.gridOriginX + col * l.cellW, l.gridOriginY + row * l.cellH, l.cellW, l.cellH);
            int year = startYear + i;
            bool current = (year == visibleYear);
            bool hover = (hoverCellIndex == i);
            bool outside = (i == 0 || i == 11);  // padding years from adjacent decades

            float padX = 6.0f, padY = 5.0f;
            Rect2Df hi(cell.x + padX, cell.y + padY, cell.width - padX * 2, cell.height - padY * 2);
            if (current)      ctx->DrawFilledRectangle(hi, style.selectedColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
            else if (hover)   ctx->DrawFilledRectangle(hi, style.hoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);

            Color tc = current ? style.selectedTextColor
                               : (outside ? style.adjacentMonthColor : style.cellTextColor);
            DrawCenteredText(ctx, std::to_string(year), cell, tc, style.fontSize, FontWeight::Normal);
        }
    }

    std::string UltraCanvasCalendarView::HeaderTitle() const {
        switch (level) {
            case CalendarViewLevel::Days: {
                std::string mn = (visibleMonth >= 1 && visibleMonth <= 12) ? monthNamesLong[visibleMonth - 1] : "";
                return mn + " " + std::to_string(visibleYear);
            }
            case CalendarViewLevel::Months:
                return std::to_string(visibleYear);
            case CalendarViewLevel::Years: {
                int s = DecadeStartYear();
                return std::to_string(s + 1) + " - " + std::to_string(s + 10);
            }
        }
        return "";
    }

    void UltraCanvasCalendarView::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        Rect2Df b = GetLocalBounds();
        ctx->DrawFilledRectangle(b, style.backgroundColor, style.borderWidth, style.borderColor, style.cornerRadius);

        if (UsesMultiMonth()) {
            DrawMultiMonth(ctx);
            return;
        }

        Layout l = ComputeLayout();
        DrawHeader(ctx, l);
        switch (level) {
            case CalendarViewLevel::Days:   DrawDaysLevel(ctx, l);   break;
            case CalendarViewLevel::Months: DrawMonthsLevel(ctx, l); break;
            case CalendarViewLevel::Years:  DrawYearsLevel(ctx, l);  break;
        }
        DrawFooter(ctx, l);
    }

    // ---- interaction ------------------------------------------------

    void UltraCanvasCalendarView::HandleDayClick(const UCDate& d) {
        if (!IsDateSelectable(d)) return;
        focusedDate = d;
        hasFocusCell = true;

        switch (selectionMode) {
            case DateSelectionMode::Single:
                selectedDate = d;
                if (onDateSelected) onDateSelected(d);
                if (onDateActivated) onDateActivated(d);
                break;

            case DateSelectionMode::Multiple: {
                long ord = d.ToOrdinal();
                if (selectedOrdinals.count(ord)) selectedOrdinals.erase(ord);
                else                              selectedOrdinals.insert(ord);
                if (onDateSelected) onDateSelected(d);
                if (onMultipleChanged) onMultipleChanged(GetSelectedDates());
                break;
            }

            case DateSelectionMode::Range:
                if (!selectingRange || !rangeStart.IsValid()) {
                    rangeStart = d;
                    rangeEnd = UCDate();
                    rangeHoverEnd = d;
                    selectingRange = true;
                } else {
                    UCDate s = rangeStart, e = d;
                    if (e < s) std::swap(s, e);
                    if (RangeHasBlocked(s, e)) {
                        // The span would cross an unavailable date — start over
                        // from the new click instead of selecting across it.
                        rangeStart = d;
                        rangeEnd = UCDate();
                        rangeHoverEnd = d;
                        selectingRange = true;
                    } else {
                        rangeStart = s;
                        rangeEnd = e;
                        selectingRange = false;
                        if (onRangeSelected) onRangeSelected(s, e);
                    }
                }
                break;

            case DateSelectionMode::Week: {
                int offset = (d.DayOfWeek() - firstDayOfWeek + 7) % 7;
                UCDate ws = d.AddDays(-offset);
                UCDate we = ws.AddDays(6);
                rangeStart = ws;
                rangeEnd = we;
                selectingRange = false;
                if (onRangeSelected) onRangeSelected(ws, we);
                break;
            }
        }
        RequestRedraw();
    }

    void UltraCanvasCalendarView::NavigatePrev() {
        if (level == CalendarViewLevel::Days)        SetVisibleMonth(visibleYear, visibleMonth - 1);
        else if (level == CalendarViewLevel::Months) { visibleYear--; RequestRedraw(); }
        else                                         { visibleYear -= 10; RequestRedraw(); }
    }

    void UltraCanvasCalendarView::NavigateNext() {
        if (level == CalendarViewLevel::Days)        SetVisibleMonth(visibleYear, visibleMonth + 1);
        else if (level == CalendarViewLevel::Months) { visibleYear++; RequestRedraw(); }
        else                                         { visibleYear += 10; RequestRedraw(); }
    }

    void UltraCanvasCalendarView::CycleTitle() {
        if (level == CalendarViewLevel::Days)        level = CalendarViewLevel::Months;
        else if (level == CalendarViewLevel::Months) level = CalendarViewLevel::Years;
        // Years is the top level.
        hoverCellIndex = -1;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::EnsureFocusVisible() {
        if (navMode == CalendarNavMode::Scrolling) {
            ScrollToMonth(focusedDate.year, focusedDate.month);
            return;
        }
        if (UsesMultiMonth()) {
            // Keep the focused month within the visible block of panels.
            long fIdx = MonthIndex(focusedDate.year, focusedDate.month);
            long vIdx = MonthIndex(visibleYear, visibleMonth);
            if (fIdx < vIdx) SetVisibleMonth(focusedDate.year, focusedDate.month);
            else if (fIdx > vIdx + monthsPerView - 1) {
                int y, m; FromMonthIndex(fIdx - (monthsPerView - 1), y, m);
                SetVisibleMonth(y, m);
            }
            return;
        }
        if (focusedDate.year != visibleYear || focusedDate.month != visibleMonth) {
            SetVisibleMonth(focusedDate.year, focusedDate.month);
        }
    }

    void UltraCanvasCalendarView::MoveFocus(int days) {
        if (!hasFocusCell) {
            if (selectedDate.IsValid()) focusedDate = selectedDate;
            else {
                UCDate t = UCDate::Today();
                focusedDate = (t.year == visibleYear && t.month == visibleMonth)
                              ? t : UCDate(visibleYear, visibleMonth, 1);
            }
            hasFocusCell = true;
        } else {
            focusedDate = focusedDate.AddDays(days);
        }
        EnsureFocusVisible();
        RequestRedraw();
    }

    bool UltraCanvasCalendarView::HandleKeyDown(const UCEvent& event) {
        // Super+Space and the like are somebody's shortcut (the keyboard
        // layout's), no choice of a day.
        if (event.virtualKey == UCKeys::Space && (event.ctrl || event.alt || event.meta)) return false;

        if (level != CalendarViewLevel::Days) {
            switch (event.virtualKey) {
                case UCKeys::Left:
                    if (level == CalendarViewLevel::Months) visibleMonth = std::max(1, visibleMonth - 1);
                    else visibleYear--;
                    RequestRedraw(); return true;
                case UCKeys::Right:
                    if (level == CalendarViewLevel::Months) visibleMonth = std::min(12, visibleMonth + 1);
                    else visibleYear++;
                    RequestRedraw(); return true;
                case UCKeys::Up:
                    if (level == CalendarViewLevel::Months) visibleMonth = std::max(1, visibleMonth - 4);
                    else visibleYear -= 4;
                    RequestRedraw(); return true;
                case UCKeys::Down:
                    if (level == CalendarViewLevel::Months) visibleMonth = std::min(12, visibleMonth + 4);
                    else visibleYear += 4;
                    RequestRedraw(); return true;
                case UCKeys::Return:
                case UCKeys::Space:
                    level = (level == CalendarViewLevel::Years) ? CalendarViewLevel::Months : CalendarViewLevel::Days;
                    RequestRedraw(); return true;
                default:
                    return false;
            }
        }

        // Days level
        switch (event.virtualKey) {
            case UCKeys::Left:  MoveFocus(-1); return true;
            case UCKeys::Right: MoveFocus(1);  return true;
            case UCKeys::Up:    MoveFocus(-7); return true;
            case UCKeys::Down:  MoveFocus(7);  return true;
            case UCKeys::PageUp:
                if (!hasFocusCell) MoveFocus(0);
                focusedDate = focusedDate.AddMonths(event.shift ? -12 : -1);
                EnsureFocusVisible(); RequestRedraw(); return true;
            case UCKeys::PageDown:
                if (!hasFocusCell) MoveFocus(0);
                focusedDate = focusedDate.AddMonths(event.shift ? 12 : 1);
                EnsureFocusVisible(); RequestRedraw(); return true;
            case UCKeys::Home:
                if (!hasFocusCell) MoveFocus(0);
                focusedDate = focusedDate.AddDays(-((focusedDate.DayOfWeek() - firstDayOfWeek + 7) % 7));
                EnsureFocusVisible(); RequestRedraw(); return true;
            case UCKeys::End:
                if (!hasFocusCell) MoveFocus(0);
                focusedDate = focusedDate.AddDays(6 - ((focusedDate.DayOfWeek() - firstDayOfWeek + 7) % 7));
                EnsureFocusVisible(); RequestRedraw(); return true;
            case UCKeys::Return:
            case UCKeys::Space:
                if (!hasFocusCell) { MoveFocus(0); return true; }
                HandleDayClick(focusedDate);
                return true;
            default:
                return false;
        }
    }

    bool UltraCanvasCalendarView::OnEvent(const UCEvent& event) {
        if (UsesMultiMonth()) return OnEventMultiMonth(event);
        switch (event.type) {
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the prev/next navigation arrows and day cells must
            // react to every click.
            case UCEventType::MouseDoubleClick:
            case UCEventType::MouseDown: {
                Layout l = ComputeLayout();
                Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
                if (l.prevButton.Contains(p)) { NavigatePrev(); return true; }
                if (l.nextButton.Contains(p)) { NavigateNext(); return true; }
                if (l.titleButton.Contains(p)) { CycleTitle(); return true; }
                if (showFooter && l.footer.height > 0) {
                    if (l.todayButton.Contains(p)) { GoToToday(); HandleDayClick(UCDate::Today()); return true; }
                    if (l.clearButton.Contains(p)) { ClearSelection(true); return true; }
                }
                if (level == CalendarViewLevel::Days) {
                    int i = DayCellAtPoint(l, p);
                    if (i >= 0) {
                        UCDate d = DateForDayCell(i);
                        if (showAdjacentDays || (d.month == visibleMonth && d.year == visibleYear))
                            HandleDayClick(d);
                        return true;
                    }
                } else {
                    int i = GridCellAtPoint(l, p, 4, 3);
                    if (i >= 0 && i < 12) {
                        if (level == CalendarViewLevel::Months) {
                            visibleMonth = i + 1;
                            level = CalendarViewLevel::Days;
                            if (onVisibleMonthChanged) onVisibleMonthChanged(visibleYear, visibleMonth);
                        } else {
                            visibleYear = DecadeStartYear() + i;
                            level = CalendarViewLevel::Months;
                        }
                        hoverCellIndex = -1;
                        RequestRedraw();
                        return true;
                    }
                }
                return false;
            }

            case UCEventType::MouseMove: {
                Layout l = ComputeLayout();
                Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
                int region = 0;
                UCDate newHover;
                int newHoverIndex = -1;
                if (l.prevButton.Contains(p)) region = 1;
                else if (l.nextButton.Contains(p)) region = 2;
                else if (l.titleButton.Contains(p)) region = 3;
                else if (showFooter && l.todayButton.Contains(p)) region = 4;
                else if (showFooter && l.clearButton.Contains(p)) region = 5;
                else if (level == CalendarViewLevel::Days) {
                    int i = DayCellAtPoint(l, p);
                    if (i >= 0) {
                        UCDate d = DateForDayCell(i);
                        if (showAdjacentDays || (d.month == visibleMonth && d.year == visibleYear))
                            newHover = d;
                    }
                } else {
                    newHoverIndex = GridCellAtPoint(l, p, 4, 3);
                }
                bool changed = (region != hoverNavRegion) || (newHover != hoverDate) || (newHoverIndex != hoverCellIndex);
                hoverNavRegion = region;
                hoverDate = newHover;
                hoverCellIndex = newHoverIndex;
                if (selectingRange && newHover.IsValid()) {
                    // Cap the live preview so it cannot stretch across a blocked date.
                    UCDate capped = ClampRangeEnd(rangeStart, newHover);
                    if (!(capped == rangeHoverEnd)) {
                        rangeHoverEnd = capped;
                        changed = true;
                    }
                }
                bool overClickable = region != 0 || newHover.IsValid() || newHoverIndex >= 0;
                SetMouseCursor(overClickable ? UCMouseCursor::Hand : UCMouseCursor::Default);
                if (changed) RequestRedraw();
                return false;
            }

            case UCEventType::MouseLeave: {
                if (hoverNavRegion != 0 || hoverDate.IsValid() || hoverCellIndex >= 0) {
                    hoverNavRegion = 0;
                    hoverDate = UCDate();
                    hoverCellIndex = -1;
                    RequestRedraw();
                }
                return false;
            }

            case UCEventType::MouseWheel: {
                if (event.wheelDelta > 0) NavigatePrev();
                else if (event.wheelDelta < 0) NavigateNext();
                return true;
            }

            case UCEventType::KeyDown:
                return HandleKeyDown(event);

            default:
                return false;
        }
    }

    // ---- multi-month / scrolling ------------------------------------

    void UltraCanvasCalendarView::SetMonthsPerView(int n) {
        monthsPerView = n < 1 ? 1 : n;
        scrollAnim.Cancel();
        scrollOffset = 0.0f;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetNavigationMode(CalendarNavMode m) {
        navMode = m;
        scrollAnim.Cancel();
        scrollOffset = 0.0f;
        if (m == CalendarNavMode::Scrolling) level = CalendarViewLevel::Days;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetOrientation(CalendarOrientation o) {
        orientation = o;
        scrollAnim.Cancel();
        scrollOffset = 0.0f;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::SetScrollMonthRange(const UCDate& from, const UCDate& to) {
        scrollFrom = from;
        scrollTo = to;
        scrollAnim.Cancel();
        scrollOffset = 0.0f;
        RequestRedraw();
    }

    void UltraCanvasCalendarView::GetScrollRange(long& fromIdx, long& toIdx) const {
        if (scrollFrom.IsValid() && scrollTo.IsValid()) {
            fromIdx = MonthIndex(scrollFrom.year, scrollFrom.month);
            toIdx = MonthIndex(scrollTo.year, scrollTo.month);
        } else {
            long center = MonthIndex(visibleYear, visibleMonth);
            fromIdx = minDate.IsValid() ? MonthIndex(minDate.year, minDate.month) : center - 60;
            toIdx = maxDate.IsValid() ? MonthIndex(maxDate.year, maxDate.month) : center + 60;
        }
        if (toIdx < fromIdx) toIdx = fromIdx;
    }

    UltraCanvasCalendarView::MultiLayout UltraCanvasCalendarView::ComputeMultiLayout() const {
        MultiLayout ml;
        Rect2Df b = GetLocalBounds();
        float pad = style.panelPadding;
        float innerX = pad, innerY = pad;
        float innerW = b.width - pad * 2.0f;
        float innerH = b.height - pad * 2.0f;
        float footerH = showFooter ? style.footerHeight : 0.0f;

        ml.footer = Rect2Df(innerX, b.height - pad - footerH, innerW, footerH);
        ml.todayButton = Rect2Df(ml.footer.x, ml.footer.y, ml.footer.width / 2.0f, ml.footer.height);
        ml.clearButton = Rect2Df(ml.footer.x + ml.footer.width / 2.0f, ml.footer.y,
                                 ml.footer.width / 2.0f, ml.footer.height);

        Rect2Df area(innerX, innerY, innerW, innerH - footerH);
        ml.hasScrollbar = (navMode == CalendarNavMode::Scrolling);
        float t = 12.0f;
        if (ml.hasScrollbar) {
            if (orientation == CalendarOrientation::Vertical) {
                ml.scrollTrack = Rect2Df(area.Right() - t, area.y, t, area.height);
                ml.panelsArea = Rect2Df(area.x, area.y, area.width - t, area.height);
            } else {
                ml.scrollTrack = Rect2Df(area.x, area.Bottom() - t, area.width, t);
                ml.panelsArea = Rect2Df(area.x, area.y, area.width, area.height - t);
            }
        } else {
            ml.panelsArea = area;
        }

        int n = monthsPerView < 1 ? 1 : monthsPerView;
        ml.panelMain = (orientation == CalendarOrientation::Vertical)
                       ? ml.panelsArea.height / n
                       : ml.panelsArea.width / n;
        return ml;
    }

    Rect2Df UltraCanvasCalendarView::PanelRectAt(const MultiLayout& ml, float mainPos, float mainLen) const {
        if (orientation == CalendarOrientation::Vertical)
            return Rect2Df(ml.panelsArea.x, ml.panelsArea.y + mainPos, ml.panelsArea.width, mainLen);
        return Rect2Df(ml.panelsArea.x + mainPos, ml.panelsArea.y, mainLen, ml.panelsArea.height);
    }

    float UltraCanvasCalendarView::ViewportMain(const MultiLayout& ml) const {
        return (orientation == CalendarOrientation::Vertical) ? ml.panelsArea.height : ml.panelsArea.width;
    }

    float UltraCanvasCalendarView::ContentMain(const MultiLayout& ml) const {
        long fromIdx, toIdx;
        GetScrollRange(fromIdx, toIdx);
        long total = toIdx - fromIdx + 1;
        if (total < 1) total = 1;
        return total * ml.panelMain;
    }

    void UltraCanvasCalendarView::ClampScroll(const MultiLayout& ml) {
        float maxOff = std::max(0.0f, ContentMain(ml) - ViewportMain(ml));
        if (scrollOffset < 0.0f) scrollOffset = 0.0f;
        if (scrollOffset > maxOff) scrollOffset = maxOff;
    }

    // Glides the month strip by `delta` pixels. Each eased step is written
    // straight to scrollOffset and repaints, so a wheel notch or a track page
    // moves the same way an instant scroll did — just over ~150 ms.
    void UltraCanvasCalendarView::AnimateScrollBy(float delta, const MultiLayout& ml) {
        if (!scrollAnim.IsBound()) {
            scrollAnim.Bind([this] { return static_cast<double>(scrollOffset); },
                            [this](double v) {
                                scrollOffset = static_cast<float>(v);
                                RequestRedraw();
                            });
        }
        float maxOff = std::max(0.0f, ContentMain(ml) - ViewportMain(ml));
        scrollAnim.AnimateBy(delta, 0.0, maxOff);
    }

    std::vector<std::pair<Rect2Df, long>> UltraCanvasCalendarView::VisiblePanels(const MultiLayout& ml) const {
        std::vector<std::pair<Rect2Df, long>> out;
        if (navMode == CalendarNavMode::Paged) {
            long start = MonthIndex(visibleYear, visibleMonth);
            int n = monthsPerView < 1 ? 1 : monthsPerView;
            for (int i = 0; i < n; ++i)
                out.emplace_back(PanelRectAt(ml, i * ml.panelMain, ml.panelMain), start + i);
        } else {
            long fromIdx, toIdx;
            GetScrollRange(fromIdx, toIdx);
            long total = toIdx - fromIdx + 1;
            float vp = ViewportMain(ml);
            int first = (ml.panelMain > 0) ? static_cast<int>(scrollOffset / ml.panelMain) : 0;
            if (first < 0) first = 0;
            for (long i = first; i < total; ++i) {
                float pos = i * ml.panelMain - scrollOffset;
                if (pos >= vp) break;
                if (pos + ml.panelMain <= 0) continue;
                out.emplace_back(PanelRectAt(ml, pos, ml.panelMain), fromIdx + i);
            }
        }
        return out;
    }

    Rect2Df UltraCanvasCalendarView::ThumbRect(const MultiLayout& ml) const {
        float vp = ViewportMain(ml), content = ContentMain(ml);
        float trackLen = (orientation == CalendarOrientation::Vertical) ? ml.scrollTrack.height : ml.scrollTrack.width;
        if (content <= vp || trackLen <= 0) return ml.scrollTrack;
        float thumbLen = std::max(24.0f, trackLen * vp / content);
        float maxOff = content - vp;
        float t = (maxOff > 0) ? (scrollOffset / maxOff) * (trackLen - thumbLen) : 0.0f;
        if (orientation == CalendarOrientation::Vertical)
            return Rect2Df(ml.scrollTrack.x + 1, ml.scrollTrack.y + t, ml.scrollTrack.width - 2, thumbLen);
        return Rect2Df(ml.scrollTrack.x + t, ml.scrollTrack.y + 1, thumbLen, ml.scrollTrack.height - 2);
    }

    UltraCanvasCalendarView::PanelLayout UltraCanvasCalendarView::PanelLayoutFor(const Rect2Df& panel) const {
        PanelLayout p;
        float titleH = style.headerHeight;
        float wkH = style.weekdayRowHeight;
        p.weekColW = showWeekNumbers ? style.weekNumberColumnWidth : 0.0f;
        p.title = Rect2Df(panel.x, panel.y, panel.width, titleH);
        p.weekdayRow = Rect2Df(panel.x, panel.y + titleH, panel.width, wkH);
        float gridTop = panel.y + titleH + wkH;
        float gridH = panel.Bottom() - gridTop;
        p.gridX = panel.x + p.weekColW;
        p.gridY = gridTop;
        p.cellW = (panel.width - p.weekColW) / 7.0f;
        p.cellH = gridH / 6.0f;
        return p;
    }

    void UltraCanvasCalendarView::DrawMonthPanel(IRenderContext* ctx, const Rect2Df& panel,
                                                 int year, int month, bool firstChevron, bool lastChevron) {
        PanelLayout p = PanelLayoutFor(panel);

        // Title
        std::string mn = (month >= 1 && month <= 12) ? monthNamesLong[month - 1] : "";
        DrawCenteredText(ctx, mn + " " + std::to_string(year), p.title,
                         style.headerTextColor, style.headerFontSize, FontWeight::Bold);

        // Chevrons live on the first/last visible panels.
        float ch = p.title.height;
        if (firstChevron)
            DrawChevron(ctx, Rect2Df(p.title.x, p.title.y, ch, ch), true, hoverNavRegion == 1);
        if (lastChevron)
            DrawChevron(ctx, Rect2Df(p.title.Right() - ch, p.title.y, ch, ch), false, hoverNavRegion == 2);

        // Weekday row
        for (int col = 0; col < 7; ++col) {
            int dow = (firstDayOfWeek + col) % 7;
            Rect2Df r(p.gridX + col * p.cellW, p.weekdayRow.y, p.cellW, p.weekdayRow.height);
            Color c = IsWeekend(dow) ? style.weekendWeekdayColor : style.weekdayTextColor;
            DrawCenteredText(ctx, weekdayNames[dow], r, c, style.fontSize, FontWeight::Normal);
        }

        UCDate firstCell = FirstCellFor(year, month);

        // Week numbers
        if (showWeekNumbers) {
            for (int row = 0; row < 6; ++row) {
                UCDate d = firstCell.AddDays(row * 7);
                Rect2Df r(panel.x, p.gridY + row * p.cellH, p.weekColW, p.cellH);
                DrawCenteredText(ctx, std::to_string(d.ISOWeek()), r, style.weekNumberColor,
                                 style.fontSize - 1.0f, FontWeight::Normal);
            }
        }

        // Day cells
        for (int i = 0; i < 42; ++i) {
            UCDate d = firstCell.AddDays(i);
            int col = i % 7, row = i / 7;
            Rect2Df cell(p.gridX + col * p.cellW, p.gridY + row * p.cellH, p.cellW, p.cellH);
            DrawDayCell(ctx, cell, d, year, month, p.cellW, p.cellH);
        }
    }

    void UltraCanvasCalendarView::DrawMultiMonth(IRenderContext* ctx) {
        MultiLayout ml = ComputeMultiLayout();
        if (navMode == CalendarNavMode::Scrolling) ClampScroll(ml);

        auto panels = VisiblePanels(ml);

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(ml.panelsArea.x, ml.panelsArea.y, ml.panelsArea.width, ml.panelsArea.height));
        for (size_t k = 0; k < panels.size(); ++k) {
            int y, m;
            FromMonthIndex(panels[k].second, y, m);
            DrawMonthPanel(ctx, panels[k].first, y, m, k == 0, k + 1 == panels.size());
        }
        ctx->PopState();

        // Scrollbar
        if (ml.hasScrollbar) {
            ctx->DrawFilledRectangle(ml.scrollTrack, style.footerHoverColor, 0.0f, Colors::Transparent, 4.0f);
            ctx->DrawFilledRectangle(ThumbRect(ml), style.navArrowColor, 0.0f, Colors::Transparent, 4.0f);
        }

        // Footer
        if (showFooter && ml.footer.height > 0) {
            ctx->SetStrokePaint(style.footerSeparatorColor);
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawLine(Point2Dd(ml.footer.x, ml.footer.y), Point2Dd(ml.footer.Right(), ml.footer.y));
            if (hoverNavRegion == 4)
                ctx->DrawFilledRectangle(ml.todayButton, style.footerHoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
            if (hoverNavRegion == 5)
                ctx->DrawFilledRectangle(ml.clearButton, style.footerHoverColor, 0.0f, Colors::Transparent, style.cellCornerRadius);
            DrawCenteredText(ctx, Tr("Today"), ml.todayButton, style.footerTextColor, style.fontSize, FontWeight::Normal);
            DrawCenteredText(ctx, Tr("Clear"), ml.clearButton, style.footerTextColor, style.fontSize, FontWeight::Normal);
        }
    }

    void UltraCanvasCalendarView::NavigateMulti(int monthDelta) {
        if (navMode == CalendarNavMode::Paged) {
            SetVisibleMonth(visibleYear, visibleMonth + monthDelta);
        } else {
            MultiLayout ml = ComputeMultiLayout();
            AnimateScrollBy(monthDelta * ml.panelMain, ml);
        }
    }

    void UltraCanvasCalendarView::ScrollToMonth(int year, int month) {
        if (navMode != CalendarNavMode::Scrolling) {
            SetVisibleMonth(year, month);
            return;
        }
        long fromIdx, toIdx;
        GetScrollRange(fromIdx, toIdx);
        long idx = MonthIndex(year, month);
        if (idx < fromIdx) idx = fromIdx;
        if (idx > toIdx) idx = toIdx;
        MultiLayout ml = ComputeMultiLayout();
        float target = (idx - fromIdx) * ml.panelMain;
        float vp = ViewportMain(ml);
        // A month asked for by name is positioned, not scrolled to.
        scrollAnim.Cancel();
        if (target < scrollOffset) scrollOffset = target;
        else if (target + ml.panelMain > scrollOffset + vp) scrollOffset = target + ml.panelMain - vp;
        ClampScroll(ml);
        RequestRedraw();
    }

    bool UltraCanvasCalendarView::OnEventMultiMonth(const UCEvent& event) {
        MultiLayout ml = ComputeMultiLayout();
        if (navMode == CalendarNavMode::Scrolling) ClampScroll(ml);
        Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));

        // Helper: resolve a date under the pointer across the visible panels.
        auto dateAtPoint = [&](UCDate& outDate) -> bool {
            auto panels = VisiblePanels(ml);
            for (auto& pr : panels) {
                int y, m;
                FromMonthIndex(pr.second, y, m);
                PanelLayout pl = PanelLayoutFor(pr.first);
                if (p.x >= pl.gridX && p.y >= pl.gridY) {
                    int col = static_cast<int>((p.x - pl.gridX) / pl.cellW);
                    int row = static_cast<int>((p.y - pl.gridY) / pl.cellH);
                    if (col >= 0 && col < 7 && row >= 0 && row < 6) {
                        UCDate d = FirstCellFor(y, m).AddDays(row * 7 + col);
                        if (ShowAdjacentDaysEffective() || (d.month == m && d.year == y)) { outDate = d; return true; }
                    }
                }
            }
            return false;
        };

        switch (event.type) {
            // See OnEvent: a rapid second click arrives as a double-click and
            // must still act as a press (month navigation arrows, day cells).
            case UCEventType::MouseDoubleClick:
            case UCEventType::MouseDown: {
                if (showFooter && ml.footer.height > 0) {
                    if (ml.todayButton.Contains(p)) {
                        UCDate t = UCDate::Today();
                        ScrollToMonth(t.year, t.month);
                        HandleDayClick(t);
                        return true;
                    }
                    if (ml.clearButton.Contains(p)) { ClearSelection(true); return true; }
                }

                auto panels = VisiblePanels(ml);
                if (!panels.empty()) {
                    PanelLayout pf = PanelLayoutFor(panels.front().first);
                    if (Rect2Df(pf.title.x, pf.title.y, pf.title.height, pf.title.height).Contains(p)) {
                        NavigateMulti(-1); return true;
                    }
                    PanelLayout plast = PanelLayoutFor(panels.back().first);
                    if (Rect2Df(plast.title.Right() - plast.title.height, plast.title.y,
                                plast.title.height, plast.title.height).Contains(p)) {
                        NavigateMulti(1); return true;
                    }
                }

                if (ml.hasScrollbar) {
                    Rect2Df thumb = ThumbRect(ml);
                    if (thumb.Contains(p)) {
                        draggingThumb = true;
                        dragStartPos = p;
                        // The strip follows the grabbed thumb exactly.
                        scrollAnim.Cancel();
                        dragStartOffset = scrollOffset;
                        return true;
                    }
                    if (ml.scrollTrack.Contains(p)) {
                        float vp = ViewportMain(ml);
                        bool after = (orientation == CalendarOrientation::Vertical)
                                     ? (p.y > thumb.y + thumb.height) : (p.x > thumb.x + thumb.width);
                        AnimateScrollBy(after ? vp : -vp, ml);
                        return true;
                    }
                }

                UCDate d;
                if (dateAtPoint(d)) { HandleDayClick(d); return true; }
                return false;
            }

            case UCEventType::MouseMove: {
                if (draggingThumb) {
                    float vp = ViewportMain(ml), content = ContentMain(ml);
                    float trackLen = (orientation == CalendarOrientation::Vertical)
                                     ? ml.scrollTrack.height : ml.scrollTrack.width;
                    float thumbLen = std::max(24.0f, trackLen * vp / std::max(vp, content));
                    float delta = (orientation == CalendarOrientation::Vertical)
                                  ? (p.y - dragStartPos.y) : (p.x - dragStartPos.x);
                    float maxOff = std::max(0.0f, content - vp);
                    float denom = (trackLen - thumbLen);
                    if (denom <= 0) denom = 1.0f;
                    scrollOffset = dragStartOffset + delta * (maxOff / denom);
                    ClampScroll(ml);
                    RequestRedraw();
                    return true;
                }

                int region = 0;
                UCDate newHover;
                auto panels = VisiblePanels(ml);
                if (!panels.empty()) {
                    PanelLayout pf = PanelLayoutFor(panels.front().first);
                    PanelLayout plast = PanelLayoutFor(panels.back().first);
                    if (Rect2Df(pf.title.x, pf.title.y, pf.title.height, pf.title.height).Contains(p)) region = 1;
                    else if (Rect2Df(plast.title.Right() - plast.title.height, plast.title.y,
                                     plast.title.height, plast.title.height).Contains(p)) region = 2;
                }
                if (region == 0 && showFooter) {
                    if (ml.todayButton.Contains(p)) region = 4;
                    else if (ml.clearButton.Contains(p)) region = 5;
                }
                if (region == 0) dateAtPoint(newHover);

                bool changed = (region != hoverNavRegion) || (newHover != hoverDate);
                hoverNavRegion = region;
                hoverDate = newHover;
                if (selectingRange && newHover.IsValid()) {
                    UCDate capped = ClampRangeEnd(rangeStart, newHover);
                    if (!(capped == rangeHoverEnd)) { rangeHoverEnd = capped; changed = true; }
                }
                SetMouseCursor((region != 0 || newHover.IsValid()) ? UCMouseCursor::Hand : UCMouseCursor::Default);
                if (changed) RequestRedraw();
                return false;
            }

            case UCEventType::MouseUp:
                if (draggingThumb) { draggingThumb = false; return true; }
                return false;

            case UCEventType::MouseLeave:
                if (hoverNavRegion != 0 || hoverDate.IsValid()) {
                    hoverNavRegion = 0;
                    hoverDate = UCDate();
                    RequestRedraw();
                }
                return false;

            case UCEventType::MouseWheel:
                if (navMode == CalendarNavMode::Scrolling) {
                    AnimateScrollBy(-(event.wheelDelta > 0 ? 1.0f : -1.0f)
                                    * (ml.panelMain * 0.34f), ml);
                } else {
                    NavigateMulti(event.wheelDelta > 0 ? -1 : 1);
                }
                return true;

            case UCEventType::KeyDown:
                return HandleKeyDown(event);

            default:
                return false;
        }
    }

// =====================================================================
//  UltraCanvasDatePicker
// =====================================================================

    UltraCanvasDatePicker::UltraCanvasDatePicker(const std::string& identifier,
                                                 float x, float y, float w, float h)
            : UltraCanvasContainer(identifier, x, y, w, h) {
        // The field's own hint in the current language, and again whenever
        // that changes - unless the application set one.
        placeholder = Tr("Select a date");
        languageHandler = UltraLocalisation::AddChangeHandler([this](const std::string&) {
            if (customPlaceholder) return;
            placeholder = Tr("Select a date");
            if (textInput) textInput->SetPlaceholder(placeholder);
            RequestRedraw();
        });
        BuildTextInput();
        calendar = std::make_shared<UltraCanvasCalendarView>(identifier + "_calendar", 0, 0, 0, 0);
        calendar->SetStyle(style.calendarStyle);

        // Wire calendar -> picker.
        calendar->onDateActivated = [this](const UCDate& d) {
            SetValueFromCalendarSingle(d);
            CloseCalendar();
        };
        calendar->onDateSelected = [this](const UCDate& d) {
            // Live update / clear (does not close the popup).
            if (calendar->GetSelectionMode() == DateSelectionMode::Single) {
                SyncTextFromValue();
                if (d.IsEmpty() && onDateChanged) onDateChanged(UCDate());
                RequestRedraw();
            }
        };
        calendar->onRangeSelected = [this](const UCDate& s, const UCDate& e) {
            SyncTextFromValue();
            if (onRangeChanged) onRangeChanged(s, e);
            RequestRedraw();
            CloseCalendar();
        };
        calendar->onMultipleChanged = [this](const std::vector<UCDate>&) {
            SyncTextFromValue();
            RequestRedraw();
        };

        SyncTextFromValue();
        ApplyThemeIfFollowing();
    }

    UltraCanvasDatePicker::~UltraCanvasDatePicker() {
        if (languageHandler != 0) UltraLocalisation::RemoveChangeHandler(languageHandler);
    }

    void UltraCanvasDatePicker::SetPlaceholder(const std::string& text) {
        placeholder = text;
        customPlaceholder = true;
        // The field is built once, with the hint of that moment; a hint set
        // later has to be handed on, or the first one stays.
        if (textInput) textInput->SetPlaceholder(placeholder);
        RequestRedraw();
    }

    bool UltraCanvasDatePicker::CanTypeInField() const {
        return allowTextInput &&
               calendar->GetSelectionMode() == DateSelectionMode::Single;
    }

    void UltraCanvasDatePicker::BuildTextInput() {
        textInput = CreateTextInput(GetIdentifier() + "-field", 0, 0, 10, 10);
        TextInputStyle ts;
        // The picker paints the field box, the divider and the calendar glyph;
        // the editor contributes the text, caret and selection only.
        ts.backgroundColor = Colors::Transparent;
        ts.borderWidth = 0;
        ts.borderRadius = 0;
        ts.textColor = style.textColor;
        ts.caretColor = style.caretColor;
        ts.placeholderColor = style.placeholderColor;
        ts.fontStyle.fontFamily = style.fontFamily;
        ts.fontStyle.fontSize = style.fontSize;
        ts.paddingLeft = 0;
        ts.paddingRight = 0;
        ts.paddingTop = 0;
        ts.paddingBottom = 0;
        textInput->SetStyle(ts);
        textInput->SetShowValidationState(false);
        textInput->SetPlaceholder(placeholder);
        textInput->onEnterPressed = [this](const std::string&) {
            if (calendarOpen) { CloseCalendar(); return true; }
            CommitTextInput();
            return true;
        };
        textInput->onFocusLost = [this]() { CommitTextInput(); };
        AddChild(textInput);
    }

    void UltraCanvasDatePicker::UpdateTextInputEditability() {
        if (textInput) textInput->SetReadOnly(!CanTypeInField());
    }

    void UltraCanvasDatePicker::PositionTextInput() {
        if (!textInput) return;
        PlaceChildAt(textInput, TextRect());
    }

    void UltraCanvasDatePicker::SetSelectionMode(DateSelectionMode mode) {
        calendar->SetSelectionMode(mode);
        // Free-text typing only makes sense for a single date.
        UpdateTextInputEditability();
        SyncTextFromValue();
        RequestRedraw();
    }

    DateSelectionMode UltraCanvasDatePicker::GetSelectionMode() const {
        return calendar->GetSelectionMode();
    }

    void UltraCanvasDatePicker::SetSelectedDate(const UCDate& date, bool runCallbacks) {
        calendar->SetSelectedDate(date, false);
        SyncTextFromValue();
        if (runCallbacks && onDateChanged) onDateChanged(date);
        RequestRedraw();
    }

    UCDate UltraCanvasDatePicker::GetSelectedDate() const { return calendar->GetSelectedDate(); }

    void UltraCanvasDatePicker::SetRange(const UCDate& start, const UCDate& end, bool runCallbacks) {
        calendar->SetRange(start, end, false);
        SyncTextFromValue();
        if (runCallbacks && onRangeChanged) onRangeChanged(calendar->GetRangeStart(), calendar->GetRangeEnd());
        RequestRedraw();
    }

    UCDate UltraCanvasDatePicker::GetRangeStart() const { return calendar->GetRangeStart(); }
    UCDate UltraCanvasDatePicker::GetRangeEnd() const { return calendar->GetRangeEnd(); }

    void UltraCanvasDatePicker::Clear(bool runCallbacks) {
        calendar->ClearSelection(false);
        SyncTextFromValue();
        if (runCallbacks && onDateChanged) onDateChanged(UCDate());
        RequestRedraw();
    }

    void UltraCanvasDatePicker::SetAllowTextInput(bool allow) {
        allowTextInput = allow;
        UpdateTextInputEditability();
        RequestRedraw();
    }

    void UltraCanvasDatePicker::SetStyle(const DatePickerStyle& s) {
        StyleSetByHand();
        style = s;
        calendar->SetStyle(style.calendarStyle);
        if (textInput) {
            TextInputStyle ts = textInput->GetStyle();
            ts.textColor = style.textColor;
            ts.caretColor = style.caretColor;
            ts.placeholderColor = style.placeholderColor;
            ts.fontStyle.fontFamily = style.fontFamily;
            ts.fontStyle.fontSize = style.fontSize;
            textInput->SetStyle(ts);
        }
        RequestRedraw();
    }

    void UltraCanvasDatePicker::SetWindow(UltraCanvasWindowBase* win) {
        UltraCanvasContainer::SetWindow(win);
        if (calendar) calendar->SetWindow(win);
    }

    void UltraCanvasDatePicker::ForgetDestroyedWindow() {
        UltraCanvasContainer::ForgetDestroyedWindow();
        if (calendar) calendar->ForgetDestroyedWindow();
    }

    std::string UltraCanvasDatePicker::BuildDisplayText() const {
        DateSelectionMode mode = calendar->GetSelectionMode();
        if (mode == DateSelectionMode::Single) {
            return calendar->GetSelectedDate().Format(dateFormat);
        }
        if (mode == DateSelectionMode::Range || mode == DateSelectionMode::Week) {
            UCDate s = calendar->GetRangeStart(), e = calendar->GetRangeEnd();
            if (s.IsValid() && e.IsValid()) return s.Format(dateFormat) + "  -  " + e.Format(dateFormat);
            if (s.IsValid()) return s.Format(dateFormat) + "  -  ...";
            return "";
        }
        // Multiple
        auto dates = calendar->GetSelectedDates();
        if (dates.empty()) return "";
        if (dates.size() == 1) return dates[0].Format(dateFormat);
        return std::to_string(dates.size()) + " dates selected";
    }

    void UltraCanvasDatePicker::SyncTextFromValue() {
        if (!textInput) return;
        syncingText = true;
        // SetText() is a no-op on a read-only field, so a summary-mode field
        // (range / multiple) is filled with the guard lifted.
        bool wasReadOnly = textInput->IsReadOnly();
        if (wasReadOnly) textInput->SetReadOnly(false);
        textInput->SetText(BuildDisplayText());
        // Show the value from its first character: SetText leaves the caret
        // where the typing left it, which would keep the field scrolled.
        textInput->SetSelection(0, 0);
        if (wasReadOnly) textInput->SetReadOnly(true);
        syncingText = false;
    }

    void UltraCanvasDatePicker::CommitTextInput() {
        // Only meaningful for single-date mode.
        if (calendar->GetSelectionMode() != DateSelectionMode::Single) {
            SyncTextFromValue();
            return;
        }
        if (!textInput || syncingText) return;
        std::string trimmed = textInput->GetText();
        // strip surrounding whitespace
        size_t a = trimmed.find_first_not_of(" \t");
        size_t b = trimmed.find_last_not_of(" \t");
        trimmed = (a == std::string::npos) ? "" : trimmed.substr(a, b - a + 1);

        if (trimmed.empty()) {
            if (!calendar->GetSelectedDate().IsEmpty()) {
                calendar->ClearSelection(false);
                if (onDateChanged) onDateChanged(UCDate());
            }
            SyncTextFromValue();
            return;
        }

        UCDate parsed;
        if (UCDate::Parse(trimmed, dateFormat, parsed) && calendar->IsDateSelectable(parsed)) {
            calendar->SetSelectedDate(parsed, false);
            SyncTextFromValue();
            if (onDateChanged) onDateChanged(parsed);
        } else {
            // Revert to the last valid value.
            SyncTextFromValue();
        }
    }

    void UltraCanvasDatePicker::SetValueFromCalendarSingle(const UCDate& d) {
        SyncTextFromValue();
        if (onDateChanged) onDateChanged(d);
        RequestRedraw();
    }

    Rect2Df UltraCanvasDatePicker::ButtonRect() const {
        Rect2Df b = GetLocalBounds();
        return Rect2Df(b.Right() - style.buttonWidth, b.y, style.buttonWidth, b.height);
    }

    Rect2Df UltraCanvasDatePicker::TextRect() const {
        Rect2Df b = GetLocalBounds();
        float width = b.width - style.paddingLeft - style.buttonWidth;
        // A right-to-left hint starts at the right end of this area, where
        // the line beside the button is: the same margin there as a
        // left-to-right one has on its side. Only for the hint - a date is
        // digits, starts on the left and keeps the whole width.
        if (textInput && textInput->GetText().empty() && UCRichDocumentEditor::FirstStrongDirection(placeholder) > 0)
            width -= style.paddingLeft;
        return Rect2Df(b.x + style.paddingLeft, b.y, std::max(0.0f, width), b.height);
    }

    void UltraCanvasDatePicker::RenderCalendarIcon(IRenderContext* ctx, const Rect2Df& rect, const Color& color) {
        // Small calendar glyph centred in rect.
        float w = 14.0f, h = 14.0f;
        float x = rect.x + (rect.width - w) / 2.0f;
        float y = rect.y + (rect.height - h) / 2.0f;
        ctx->SetStrokePaint(color);
        ctx->SetStrokeWidth(1.2f);
        // body
        ctx->DrawFilledRectangle(Rect2Df(x, y + 2, w, h - 2), Colors::Transparent, 1.2f, color, 1.5f);
        // top binding bar
        ctx->DrawLine(Point2Dd(x, y + 5), Point2Dd(x + w, y + 5));
        // hanger ticks
        ctx->DrawLine(Point2Dd(x + 3.5, y), Point2Dd(x + 3.5, y + 3));
        ctx->DrawLine(Point2Dd(x + w - 3.5, y), Point2Dd(x + w - 3.5, y + 3));
    }

    void UltraCanvasDatePicker::RenderField(IRenderContext* ctx) {
        Rect2Df b = GetLocalBounds();

        Color bg = style.backgroundColor;
        Color border = style.borderColor;
        if (IsDisabled()) bg = style.disabledColor;
        else if (IsHovered()) bg = style.hoverColor;
        if ((IsFocused() || calendarOpen)) border = style.focusBorderColor;

        ctx->DrawFilledRectangle(b, bg, style.borderWidth, border, style.cornerRadius);

        // The text, caret and selection belong to the editor child; this
        // widget renders its own content, so it draws the child itself.
        PositionTextInput();
        if (textInput) {
            TextInputStyle ts = textInput->GetStyle();
            Color wanted = IsDisabled() ? style.disabledTextColor : style.textColor;
            if (ts.textColor != wanted) {
                ts.textColor = wanted;
                textInput->SetStyle(ts);
            }
            Rect2Df cb = textInput->GetBounds();
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(cb.x, cb.y, cb.width, cb.height));
            ctx->Translate(Point2Df(cb.x, cb.y));
            textInput->Render(ctx, Rect2Df(0, 0, cb.width, cb.height));
            ctx->PopState();
        }

        // Button + calendar icon
        Rect2Df btn = ButtonRect();
        ctx->SetStrokePaint(style.borderColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawLine(Point2Dd(btn.x, btn.y + 3), Point2Dd(btn.x, btn.Bottom() - 3));
        RenderCalendarIcon(ctx, btn, IsDisabled() ? style.disabledTextColor : style.iconColor);
    }

    void UltraCanvasDatePicker::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        RenderField(ctx);
    }

    Point2Df UltraCanvasDatePicker::CalculatePopupPosition() const {
        Point2Df globalPos = GetPositionInWindow();
        Size2Df fieldSize = const_cast<UltraCanvasDatePicker*>(this)->GetSize();

        float windowHeight = window ? window->GetHeight() : 9999.0f;
        float windowWidth = window ? window->GetWidth() : 9999.0f;

        float popupW = calendar->GetBounds().width;
        float popupH = calendar->GetBounds().height;

        float spaceBelow = windowHeight - (globalPos.y + fieldSize.height);
        float spaceAbove = globalPos.y;

        float py;
        if (popupH <= spaceBelow || spaceBelow >= spaceAbove)
            py = globalPos.y + fieldSize.height;   // below
        else
            py = globalPos.y - popupH;              // above

        // Kept inside the window vertically as it already was horizontally. A
        // calendar that fits neither below nor above the field used to be
        // placed at a negative y, which cut off its header - the month name
        // and the arrows to change it - so no other month could be reached.
        // Pinned to the top instead, the navigation stays usable even when the
        // grid covers the field.
        if (py + popupH > windowHeight) py = windowHeight - popupH;
        if (py < 0.0f) py = 0.0f;

        float px = globalPos.x;
        if (px + popupW > windowWidth) px = std::max(0.0f, windowWidth - popupW);

        return Point2Df(px, py);
    }

    void UltraCanvasDatePicker::OpenCalendar() {
        if (isPopup || !window || calendarOpen) return;

        Size2Df pref = calendar->GetPreferredSize();
        calendar->SetElementSize(pref);

        Point2Df pos = CalculatePopupPosition();

        PopupElementSettings settings;
        settings.popupOwner = shared_from_this();
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;

        calendarOpen = true;
        // Take the keyboard off the field editor for as long as the month grid
        // is up, so the arrow keys navigate dates instead of the text.
        UltraCanvasContainer::SetFocus(true);
        window->OpenPopup(Point2Di(static_cast<int>(pos.x), static_cast<int>(pos.y)), *calendar, settings);

        calendar->onPopupClosed = [this](ClosePopupReason) {
            calendarOpen = false;
            // Hand the keyboard back to the field.
            if (CanTypeInField() && textInput) textInput->SetFocus(true);
            if (onCalendarClosed) onCalendarClosed();
            RequestRedraw();
        };

        if (onCalendarOpened) onCalendarOpened();
        RequestRedraw();
    }

    void UltraCanvasDatePicker::CloseCalendar() {
        if (window && calendar && calendarOpen) {
            window->ClosePopup(*calendar);
        }
    }

    bool UltraCanvasDatePicker::HandleMouseDown(const UCEvent& event) {
        Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        Rect2Df b = GetLocalBounds();
        if (!b.Contains(p)) return false;

        bool onButton = ButtonRect().Contains(p);

        if (onButton || !CanTypeInField()) {
            SetFocus(true);
            // Toggle the calendar.
            if (calendarOpen) CloseCalendar();
            else OpenCalendar();
        } else if (textInput) {
            // Hand the press to the editor so it places the caret (and can
            // start a drag selection) exactly where the user clicked.
            textInput->SetFocus(true);
            UCEvent forwarded = event;
            Rect2Df tr = textInput->GetBounds();
            forwarded.pointer.x = event.pointer.x - static_cast<int>(tr.x);
            forwarded.pointer.y = event.pointer.y - static_cast<int>(tr.y);
            textInput->OnEvent(forwarded);
        }
        RequestRedraw();
        return true;
    }

    bool UltraCanvasDatePicker::HandleKeyDown(const UCEvent& event) {
        // Text editing — caret movement, selection, clipboard, undo — belongs
        // to the field editor and reaches it directly while it holds the
        // focus. What is left here drives the picker, and while the calendar
        // is open the focus sits on the picker itself so the arrows navigate
        // the month instead of the text.
        if (calendarOpen) {
            switch (event.virtualKey) {
                case UCKeys::Up: case UCKeys::Down: case UCKeys::Left: case UCKeys::Right:
                case UCKeys::PageUp: case UCKeys::PageDown: case UCKeys::Home: case UCKeys::End:
                case UCKeys::Return: case UCKeys::Space:
                    return calendar->OnEvent(event);
                case UCKeys::Escape:
                    CloseCalendar();
                    return true;
                default:
                    return false;
            }
        }

        switch (event.virtualKey) {
            case UCKeys::Down:
            case UCKeys::Up:
                OpenCalendar();
                return true;
            case UCKeys::Return:
                CommitTextInput();
                return true;
            case UCKeys::Escape:
                SyncTextFromValue();   // abandon a half-typed date
                RequestRedraw();
                return true;
            default:
                return false;
        }
    }

    bool UltraCanvasDatePicker::OnEvent(const UCEvent& event) {
        switch (event.type) {
            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the calendar toggle button must react to every click.
            case UCEventType::MouseDoubleClick:
                return HandleMouseDown(event);
            case UCEventType::MouseMove: {
                Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
                SetMouseCursor(GetLocalBounds().Contains(p)
                               ? (ButtonRect().Contains(p) ? UCMouseCursor::Hand : UCMouseCursor::Text)
                               : UCMouseCursor::Default);
                return false;
            }
            case UCEventType::KeyDown:
                return HandleKeyDown(event);
            case UCEventType::FocusLost:
                CommitTextInput();
                RequestRedraw();
                return false;
            default:
                return false;
        }
    }

    bool UltraCanvasDatePicker::SetFocus(bool focus) {
        // Focusing the picker means focusing its field — that is where the
        // keyboard belongs. While the calendar is open the picker keeps the
        // focus itself, so the arrow keys navigate the month.
        if (focus && !calendarOpen && CanTypeInField() && textInput) {
            bool r = textInput->SetFocus(true);
            RequestRedraw();
            return r;
        }
        bool r = UltraCanvasContainer::SetFocus(focus);
        RequestRedraw();
        return r;
    }

// =====================================================================
//  UltraCanvasDateRangePicker
// =====================================================================

    UltraCanvasDateRangePicker::UltraCanvasDateRangePicker(const std::string& identifier,
                                                           float x, float y, float w, float h)
            : UltraCanvasContainer(identifier, x, y, w, h) {
        // The two labels in the current language, and again whenever that
        // changes - unless the application set its own.
        ResolveFieldLabels();
        languageHandler = UltraLocalisation::AddChangeHandler([this](const std::string&) {
            if (customFieldLabels) return;
            ResolveFieldLabels();
            ShowFieldLabels();
        });
        Rebuild();
        ApplyThemeIfFollowing();
    }

    UltraCanvasDateRangePicker::~UltraCanvasDateRangePicker() {
        if (languageHandler != 0) UltraLocalisation::RemoveChangeHandler(languageHandler);
    }

    void UltraCanvasDateRangePicker::ResolveFieldLabels() {
        // With a context: the first and the last day of a stay, not the
        // check-in of a flight.
        startLabel = TrC("stay", "Check-in");
        endLabel = TrC("stay", "Check-out");
    }

    void UltraCanvasDateRangePicker::ShowFieldLabels() {
        if (startPicker) startPicker->SetPlaceholder(startLabel);
        if (endPicker) endPicker->SetPlaceholder(endLabel);
        if (singlePicker) singlePicker->SetPlaceholder(startLabel + " - " + endLabel);
        RequestRedraw();
    }

    std::vector<UCDate> UltraCanvasDateRangePicker::BlockedList() const {
        std::vector<UCDate> v;
        v.reserve(blockedOrdinals.size());
        for (long o : blockedOrdinals) v.push_back(UCDate::FromOrdinal(o));
        return v;
    }

    bool UltraCanvasDateRangePicker::BaseSelectable(const UCDate& d) const {
        if (!d.IsValid()) return false;
        if (minDate.IsValid() && d < minDate) return false;
        if (maxDate.IsValid() && d > maxDate) return false;
        if (blockedOrdinals.count(d.ToOrdinal()) > 0) return false;
        if (userPredicate && !userPredicate(d)) return false;
        return true;
    }

    bool UltraCanvasDateRangePicker::IntervalAllSelectable(const UCDate& a, const UCDate& b) const {
        long lo = a.ToOrdinal(), hi = b.ToOrdinal();
        if (hi < lo) std::swap(lo, hi);
        for (long o = lo; o <= hi; ++o)
            if (!BaseSelectable(UCDate::FromOrdinal(o))) return false;
        return true;
    }

    void UltraCanvasDateRangePicker::Rebuild() {
        ClearChildren();
        startPicker = endPicker = singlePicker = nullptr;
        sepLabel = nullptr;

        if (mode == DateRangePickerMode::TwoFields) {
            startPicker = std::make_shared<UltraCanvasDatePicker>(GetIdentifier() + "_start", 0, 0, 10, 10);
            startPicker->SetSelectionMode(DateSelectionMode::Single);
            startPicker->SetDateFormat(dateFormat);
            startPicker->onDateChanged = [this](const UCDate& d) {
                if (d.IsEmpty()) {
                    startDate = UCDate();
                    if (onStartChanged) onStartChanged(UCDate());
                } else {
                    HandleStartChosen(d);
                }
            };

            endPicker = std::make_shared<UltraCanvasDatePicker>(GetIdentifier() + "_end", 0, 0, 10, 10);
            endPicker->SetSelectionMode(DateSelectionMode::Single);
            endPicker->SetDateFormat(dateFormat);
            endPicker->onDateChanged = [this](const UCDate& d) {
                if (d.IsEmpty()) {
                    endDate = UCDate();
                    if (onEndChanged) onEndChanged(UCDate());
                } else {
                    HandleEndChosen(d);
                }
            };

            auto sep = std::make_shared<UltraCanvasLabel>(GetIdentifier() + "_sep", 0, 0, 10, 10);
            sep->SetText("\xE2\x80\x93"); // – (en dash; the bundled UI font has no "→")
            sep->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
            sep->SetTextColor(Color(120, 120, 120, 255));
            sepLabel = sep;

            AddChild(startPicker);
            AddChild(sepLabel);
            AddChild(endPicker);
        } else {
            singlePicker = std::make_shared<UltraCanvasDatePicker>(GetIdentifier() + "_single", 0, 0, 10, 10);
            singlePicker->SetSelectionMode(DateSelectionMode::Range);
            singlePicker->SetDateFormat(dateFormat);
            singlePicker->onRangeChanged = [this](const UCDate& s, const UCDate& e) {
                HandleSingleRange(s, e);
            };
            AddChild(singlePicker);
        }

        ShowFieldLabels();
        ApplyConstraintsToCalendars();
        LayoutFields();

        // Restore current values into the freshly built fields.
        if (startPicker && startDate.IsValid()) startPicker->SetSelectedDate(startDate, false);
        if (endPicker && endDate.IsValid()) endPicker->SetSelectedDate(endDate, false);
        if (singlePicker && startDate.IsValid() && endDate.IsValid())
            singlePicker->SetRange(startDate, endDate, false);
    }

    void UltraCanvasDateRangePicker::LayoutFields() {
        float w = GetWidth();
        float h = GetHeight();
        if (w <= 0) w = 320;
        if (h <= 0) h = 28;

        if (mode == DateRangePickerMode::TwoFields) {
            float sepW = 26.0f;
            float fieldW = (w - sepW) / 2.0f;
            if (fieldW < 1.0f) fieldW = 1.0f;
            if (startPicker) {
                startPicker->SetElementSize(Size2Df(fieldW, h));
                startPicker->SetElementAbsolutePosition(Point2Df(0, 0));
            }
            if (sepLabel) {
                sepLabel->SetElementSize(Size2Df(sepW, h));
                sepLabel->SetElementAbsolutePosition(Point2Df(fieldW, 0));
            }
            if (endPicker) {
                endPicker->SetElementSize(Size2Df(fieldW, h));
                endPicker->SetElementAbsolutePosition(Point2Df(fieldW + sepW, 0));
            }
        } else if (singlePicker) {
            singlePicker->SetElementSize(Size2Df(w, h));
            singlePicker->SetElementAbsolutePosition(Point2Df(0, 0));
        }
    }

    void UltraCanvasDateRangePicker::ApplyConstraintsToCalendars() {
        std::vector<UCDate> blocked = BlockedList();

        // Multi-month / scroll layout of the pop-up calendars.
        auto applyView = [&](UltraCanvasDatePicker* p) {
            if (!p) return;
            auto* c = p->GetCalendar();
            c->SetMonthsPerView(calMonthsPerView);
            c->SetOrientation(calOrientation);
            c->SetNavigationMode(calNavMode);
        };
        applyView(singlePicker.get());
        applyView(startPicker.get());
        applyView(endPicker.get());

        if (singlePicker) {
            singlePicker->SetMinDate(minDate);
            singlePicker->SetMaxDate(maxDate);
            singlePicker->SetFirstDayOfWeek(firstDayOfWeek);
            singlePicker->SetBlockedDates(blocked);
            singlePicker->SetDateEnabledPredicate(userPredicate ? userPredicate : std::function<bool(const UCDate&)>());
        }
        if (startPicker) {
            startPicker->SetMinDate(minDate);
            startPicker->SetMaxDate(maxDate);
            startPicker->SetFirstDayOfWeek(firstDayOfWeek);
            startPicker->SetBlockedDates(blocked);
            startPicker->SetDateEnabledPredicate(userPredicate ? userPredicate : std::function<bool(const UCDate&)>());
        }
        if (endPicker) {
            endPicker->SetMaxDate(maxDate);
            endPicker->SetFirstDayOfWeek(firstDayOfWeek);
            endPicker->SetBlockedDates(blocked);
            // End candidate is valid only if the whole stay [start, end] is free
            // and within the nights bounds.
            endPicker->SetDateEnabledPredicate([this](const UCDate& e) {
                if (!BaseSelectable(e)) return false;
                if (!startDate.IsValid()) return true;
                long nights = e.ToOrdinal() - startDate.ToOrdinal();
                if (nights < minNights) return false;
                if (maxNights > 0 && nights > maxNights) return false;
                return IntervalAllSelectable(startDate, e);
            });
            if (startDate.IsValid())
                endPicker->SetMinDate(startDate.AddDays(minNights > 0 ? minNights : 0));
            else
                endPicker->SetMinDate(minDate);
        }
    }

    void UltraCanvasDateRangePicker::HandleStartChosen(const UCDate& d) {
        startDate = d;

        // Invalidate an end that no longer forms a legal stay.
        if (endDate.IsValid()) {
            long nights = endDate.ToOrdinal() - startDate.ToOrdinal();
            bool ok = nights >= minNights &&
                      (maxNights <= 0 || nights <= maxNights) &&
                      IntervalAllSelectable(startDate, endDate);
            if (!ok) {
                endDate = UCDate();
                if (endPicker) endPicker->Clear(false);
            }
        }

        // Refresh the end field's constraints and point it near the start.
        ApplyConstraintsToCalendars();
        if (endPicker) endPicker->GetCalendar()->SetVisibleMonth(d.year, d.month);

        if (onStartChanged) onStartChanged(d);
        FireRangeIfComplete();
    }

    void UltraCanvasDateRangePicker::HandleEndChosen(const UCDate& d) {
        endDate = d;
        if (onEndChanged) onEndChanged(d);
        FireRangeIfComplete();
    }

    void UltraCanvasDateRangePicker::HandleSingleRange(const UCDate& s, const UCDate& e) {
        startDate = s;
        endDate = e;
        if (onStartChanged) onStartChanged(s);
        if (onEndChanged) onEndChanged(e);
        FireRangeIfComplete();
    }

    void UltraCanvasDateRangePicker::FireRangeIfComplete() {
        if (startDate.IsValid() && endDate.IsValid() && onRangeChanged)
            onRangeChanged(startDate, endDate);
    }

    // ---- public configuration ---------------------------------------

    void UltraCanvasDateRangePicker::SetMode(DateRangePickerMode m) {
        if (m == mode && (startPicker || singlePicker)) return;
        mode = m;
        Rebuild();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetStartDate(const UCDate& d, bool runCallbacks) {
        startDate = d;
        if (startPicker) startPicker->SetSelectedDate(d, false);
        if (singlePicker && endDate.IsValid()) singlePicker->SetRange(d, endDate, false);
        ApplyConstraintsToCalendars();
        if (runCallbacks && onStartChanged) onStartChanged(d);
        if (runCallbacks) FireRangeIfComplete();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetEndDate(const UCDate& d, bool runCallbacks) {
        endDate = d;
        if (endPicker) endPicker->SetSelectedDate(d, false);
        if (singlePicker && startDate.IsValid()) singlePicker->SetRange(startDate, d, false);
        if (runCallbacks && onEndChanged) onEndChanged(d);
        if (runCallbacks) FireRangeIfComplete();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetRange(const UCDate& start, const UCDate& end, bool runCallbacks) {
        startDate = start;
        endDate = end;
        if (startPicker) startPicker->SetSelectedDate(start, false);
        if (endPicker) endPicker->SetSelectedDate(end, false);
        if (singlePicker) singlePicker->SetRange(start, end, false);
        ApplyConstraintsToCalendars();
        if (runCallbacks) {
            if (onStartChanged) onStartChanged(start);
            if (onEndChanged) onEndChanged(end);
            FireRangeIfComplete();
        }
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::Clear(bool runCallbacks) {
        startDate = endDate = UCDate();
        if (startPicker) startPicker->Clear(false);
        if (endPicker) endPicker->Clear(false);
        if (singlePicker) singlePicker->Clear(false);
        ApplyConstraintsToCalendars();
        if (runCallbacks) {
            if (onStartChanged) onStartChanged(UCDate());
            if (onEndChanged) onEndChanged(UCDate());
        }
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetDateFormat(const std::string& fmt) {
        dateFormat = fmt;
        if (startPicker) startPicker->SetDateFormat(fmt);
        if (endPicker) endPicker->SetDateFormat(fmt);
        if (singlePicker) singlePicker->SetDateFormat(fmt);
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetFieldLabels(const std::string& startLbl, const std::string& endLbl) {
        startLabel = startLbl;
        endLabel = endLbl;
        customFieldLabels = true;
        ShowFieldLabels();
    }

    void UltraCanvasDateRangePicker::SetMinNights(int n) { minNights = n < 0 ? 0 : n; ApplyConstraintsToCalendars(); }
    void UltraCanvasDateRangePicker::SetMaxNights(int n) { maxNights = n; ApplyConstraintsToCalendars(); }

    void UltraCanvasDateRangePicker::SetFirstDayOfWeek(int dow) {
        firstDayOfWeek = ((dow % 7) + 7) % 7;
        ApplyConstraintsToCalendars();
    }

    void UltraCanvasDateRangePicker::SetMonthsPerView(int n) {
        calMonthsPerView = n < 1 ? 1 : n;
        ApplyConstraintsToCalendars();
    }

    void UltraCanvasDateRangePicker::SetCalendarOrientation(CalendarOrientation o) {
        calOrientation = o;
        ApplyConstraintsToCalendars();
    }

    void UltraCanvasDateRangePicker::SetCalendarNavigationMode(CalendarNavMode m) {
        calNavMode = m;
        ApplyConstraintsToCalendars();
    }

    void UltraCanvasDateRangePicker::SetMinDate(const UCDate& d) { minDate = d; ApplyConstraintsToCalendars(); }
    void UltraCanvasDateRangePicker::SetMaxDate(const UCDate& d) { maxDate = d; ApplyConstraintsToCalendars(); }

    void UltraCanvasDateRangePicker::SetDateEnabledPredicate(std::function<bool(const UCDate&)> pred) {
        userPredicate = std::move(pred);
        ApplyConstraintsToCalendars();
    }

    void UltraCanvasDateRangePicker::SetBlockedDates(const std::vector<UCDate>& dates) {
        blockedOrdinals.clear();
        for (const auto& d : dates)
            if (d.IsValid()) blockedOrdinals.insert(d.ToOrdinal());
        ApplyConstraintsToCalendars();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::AddBlockedDate(const UCDate& d) {
        if (d.IsValid()) {
            blockedOrdinals.insert(d.ToOrdinal());
            ApplyConstraintsToCalendars();
            RequestRedraw();
        }
    }

    void UltraCanvasDateRangePicker::BlockDateRange(const UCDate& start, const UCDate& end) {
        if (!start.IsValid() || !end.IsValid()) return;
        long a = start.ToOrdinal(), b = end.ToOrdinal();
        if (b < a) std::swap(a, b);
        for (long o = a; o <= b; ++o) blockedOrdinals.insert(o);
        ApplyConstraintsToCalendars();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::ClearBlockedDates() {
        blockedOrdinals.clear();
        ApplyConstraintsToCalendars();
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetStyle(const DatePickerStyle& s) {
        StyleSetByHand();
        style = s;
        if (startPicker) startPicker->SetStyle(s);
        if (endPicker) endPicker->SetStyle(s);
        if (singlePicker) singlePicker->SetStyle(s);
        RequestRedraw();
    }

    void UltraCanvasDateRangePicker::SetBounds(const Rect2Df& b) {
        UltraCanvasContainer::SetBounds(b);
        LayoutFields();
    }

// ===== THE THEME =====
    CalendarStyle CalendarStyle::FromTheme(const UltraCanvasTheme& theme, const CalendarStyle& base) {
        CalendarStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.headerFontSize = s.fontSize;
        s.backgroundColor = r.raised;
        s.borderColor = r.line;
        s.headerBackgroundColor = r.raised;
        s.headerTextColor = r.ink;
        s.headerHoverColor = r.hover;
        s.navArrowColor = r.inkMuted;
        s.navArrowHoverColor = r.accent;
        s.weekdayTextColor = r.inkMuted;
        // the element's own role, for a design whose weekends are not red
        const Color weekend = theme.Role("calendar.weekend", base.weekendTextColor);
        s.weekendWeekdayColor = weekend;
        s.weekendTextColor = weekend;
        s.cellTextColor = r.ink;
        s.adjacentMonthColor = r.inkFaint;
        s.disabledTextColor = r.inkFaint;
        s.hoverColor = r.hover;
        s.selectedColor = r.accent;
        s.selectedTextColor = r.onAccent;
        s.todayBorderColor = r.accent;
        s.focusBorderColor = r.focus;
        s.rangeFillColor = r.accentSoft;
        s.weekNumberColor = r.inkFaint;
        s.blockedStrikeColor = r.danger.WithAlpha(200);
        s.footerTextColor = r.accent;
        s.footerHoverColor = r.hover;
        s.footerSeparatorColor = r.line;
        return s;
    }

    DatePickerStyle DatePickerStyle::FromTheme(const UltraCanvasTheme& theme, const DatePickerStyle& base) {
        DatePickerStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.backgroundColor = r.well;
        s.hoverColor = r.hover;
        s.disabledColor = r.panel;
        s.borderColor = r.lineStrong;
        s.focusBorderColor = r.focus;
        s.textColor = r.ink;
        s.placeholderColor = r.inkFaint;
        s.disabledTextColor = r.inkFaint;
        s.iconColor = r.inkMuted;
        s.caretColor = r.ink;
        s.calendarStyle = CalendarStyle::FromTheme(theme, base.calendarStyle);
        return s;
    }

} // namespace UltraCanvas
