# UltraCanvas Date Picker & Calendar

<!-- doc-check: std::shared_ptr<UltraCanvasCalendarView> calendar; -->

`UltraCanvasDatePicker.h` provides date-selection widgets for UltraCanvas. The
design brief was *good usability above all*, so this document first surveys the
common date-selection philosophies, explains the trade-offs, and then documents
the API that was chosen.

**File Location**: `include/UltraCanvasDatePicker.h`
**Version**: 1.6.0 - the empty fields' own hints are translated and follow the language
**Version**: 1.5.0 - `FromTheme` on both styles, `ApplyTheme`: the pickers and the calendar follow the theme
**Author**: UltraCanvas Framework

## Contents

- [1. Selection philosophies surveyed](#1-selection-philosophies-surveyed)
  - [Key usability findings baked into this widget](#key-usability-findings-baked-into-this-widget)
- [2. The two widgets](#2-the-two-widgets)
- [3. `UCDate`](#3-ucdate)
- [4. `UltraCanvasDatePicker` (dropdown + text entry)](#4-ultracanvasdatepicker-dropdown--text-entry)
- [5. `UltraCanvasCalendarView` (inline)](#5-ultracanvascalendarview-inline)
- [6. Date range picking & blocked dates](#6-date-range-picking--blocked-dates)
  - [Blocking dates from selection](#blocking-dates-from-selection)
- [6b. Multi-month blocks & scroll navigation](#6b-multi-month-blocks--scroll-navigation)
- [7. Keyboard reference (day grid)](#7-keyboard-reference-day-grid)
- [8. Demo](#8-demo)

## 1. Selection philosophies surveyed

Picking a date sounds trivial but the "right" UI depends heavily on **what kind
of date** the user is entering. The classic usability research (Nielsen Norman
Group, GOV.UK Design System, Material Design) repeatedly lands on the same
conclusions:

| Philosophy | Strength | Weakness | Best for |
|---|---|---|---|
| **Free text field** (`yyyy-MM-dd`) | Fastest for someone who *knows* the date; fully keyboard-driven; tiny footprint | Ambiguous formats (is `03/04` Mar-4 or Apr-3?); needs forgiving parsing & validation | Birthdays, far-past/future dates |
| **Three dropdowns / spinners** (D, M, Y) | Unambiguous; no calendar logic; touch-friendly | Slow (3 interactions); poor for "which day-of-week?" | Birthdays, fixed forms |
| **Pop-up calendar grid** (dropdown) | Visual; great for near-term dates; shows weekdays & context | Hides behind a click; slow for distant dates unless navigation is good | Appointments, bookings |
| **Inline calendar** (always visible) | No discovery cost; ideal when the date *is* the task | Takes permanent screen space | Booking flows, dashboards |
| **Range pickers** (two endpoints) | Natural for "from–to" | Two-step mental model; needs live preview | Reports, hotel stays |

### Key usability findings baked into this widget

1. **Don't force one philosophy.** The single biggest usability win is letting
   the user *both* type a date *and* pick it from a calendar. Keyboard users get
   speed; mouse/touch users get visual context. The `UltraCanvasDatePicker`
   field is therefore editable by default and also opens a calendar.
2. **Make distant navigation cheap.** A calendar that only steps one month at a
   time is painful for "1987". The calendar supports **drill-up navigation**:
   click the title to go *Days → Months → Years (decade)* and back down. Mouse
   wheel steps the month.
3. **Forgiving parsing.** Typed input is split on any separator (`/`, `-`, `.`,
   space) and mapped onto the configured format's field order, so `2026/6/7`,
   `2026-06-07` and `7.6.26` all work for the appropriate format. Invalid input
   reverts to the last good value instead of throwing it away.
4. **Strong affordances & feedback.** Today is ringed, the selection is filled,
   hover is highlighted, out-of-range / disabled days are greyed and ignored,
   weekends are tinted, and a range shows a live highlight band while you drag
   the second endpoint.
5. **Full keyboard control / accessibility.** The day grid follows the
   WAI-ARIA date-picker pattern: arrows move by day/week, `PageUp`/`PageDown`
   move by month (with `Shift` = year), `Home`/`End` jump to the start/end of
   the week, and `Enter`/`Space` selects. `Esc` closes the pop-up.
6. **Localisation hooks.** First-day-of-week (Sunday vs Monday), weekday and
   month names, weekend days and an optional ISO week-number column are all
   configurable.

## 2. The two widgets

Rather than overloading one class with a "mode" switch, the philosophies are
split across two widgets with a shared calendar engine:

* **`UltraCanvasCalendarView`** — the reusable, always-visible calendar grid
  (the *inline* philosophy). Use it directly when the calendar should be
  permanently on screen.
* **`UltraCanvasDatePicker`** — a compact, editable field with a calendar button
  that pops up an `UltraCanvasCalendarView` (the *dropdown* philosophy, combined
  with free-text entry).

Both support all four selection modes via `DateSelectionMode`:
`Single`, `Range`, `Multiple`, `Week`.

## 3. `UCDate`

A lightweight, dependency-free date value (`{year, month, day}`, no time):

```cpp
UCDate d(2026, 6, 13);
d.DayOfWeek();              // 0=Sun..6=Sat  (Sakamoto's algorithm)
d.AddDays(30);             // proleptic-Gregorian day arithmetic
d.AddMonths(-2);           // clamps day to the target month length
d.ISOWeek();               // ISO-8601 week number
d.Format("dd/MM/yyyy");    // "13/06/2026"
UCDate out;
UCDate::Parse("13.6.26", "dd-MM-yy", out);   // forgiving parse
UCDate::Today();
```

Date arithmetic uses Howard Hinnant's *days-from-civil* algorithm, so it is
correct across leap years and century boundaries (verified by round-trip tests
over ±1000 years).

## 4. `UltraCanvasDatePicker` (dropdown + text entry)

```cpp
auto picker = CreateDatePicker("dueDate", 30, 30, 200, 28);
picker->SetDateFormat("yyyy-MM-dd");
picker->SetSelectedDate(UCDate::Today());
picker->SetMinDate(UCDate::Today());          // no past dates
picker->onDateChanged = [](const UCDate& d) {
    /* d.IsEmpty() when cleared */
};
```

Useful methods:

| Method | Purpose |
|---|---|
| `SetSelectionMode(mode)` | `Single` (typeable) / `Range` / `Multiple` / `Week` |
| `SetDateFormat(fmt)` | Display & parse format (`yyyy MM dd` tokens) |
| `SetAllowTextInput(bool)` | Toggle free-text entry (default on for `Single`) |
| `SetPlaceholder(text)` / `GetPlaceholder()` | Empty-state hint, set at any time. Until one is set it is "Select a date" in the current language, following a language switch |
| `SetMinDate/SetMaxDate` | Hard bounds |
| `SetDateEnabledPredicate(fn)` | Arbitrary per-date enable/disable |
| `SetFirstDayOfWeek(0..6)` | 0=Sunday (default), 1=Monday |
| `GetCalendar()` | Access the underlying `UltraCanvasCalendarView` |

Interaction: click the field to type, click the button (or press ↑/↓) to open
the calendar; selecting a single date commits and closes; completing a range
commits and closes; `Esc` cancels.

**Following the theme.** `DatePickerStyle::FromTheme` and
`CalendarStyle::FromTheme` put the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's metrics: the well with the
control border and the focus ring for the field, ink and the caret in ink,
faint ink for the hint, muted ink for the glyph; the raised panel for the
calendar with ink for the cells, the accent with text on it for the
selected day, today's ring and the footer, the soft accent for a range,
danger for a blocked day's strike; the weekends keep their red unless the
theme names `calendar.weekend`; the interface font at the body size. Under
the theme policy a new picker, range picker or calendar view follows the
theme by itself (`ApplyTheme`); a `SetStyle` by hand stops that,
`SetFollowTheme(true)` after it keeps both.

```cpp
auto when = std::make_shared<UltraCanvasDatePicker>("when");
DatePickerStyle compact = when->GetStyle();
compact.calendarStyle = CalendarStyles::Compact();
when->SetStyle(DatePickerStyle::FromTheme(UltraCanvasTheme::Current(), compact));   // the roles over the compact calendar
when->SetFollowTheme(true);
calendar->SetStyle(CalendarStyle::FromTheme());                                     // an inline calendar, the current theme
```

## 5. `UltraCanvasCalendarView` (inline)

```cpp
auto cal = CreateCalendarView("cal", 30, 30);   // auto-sized to its style
cal->SetSelectionMode(DateSelectionMode::Range);
cal->SetShowWeekNumbers(true);
cal->onRangeSelected = [](const UCDate& s, const UCDate& e) { /* ... */ };
```

Selection callbacks:

* `onDateSelected(UCDate)` — Single/Multiple (empty `UCDate` ⇒ cleared)
* `onRangeSelected(UCDate start, UCDate end)` — Range/Week, span completed
* `onMultipleChanged(vector<UCDate>)` — Multiple, full set after each toggle
* `onDateActivated(UCDate)` — commit gesture (the date picker uses this to close)
* `onVisibleMonthChanged(year, month)`

Appearance: `SetStyle(CalendarStyle)` with predefined `CalendarStyles::Default()`,
`CalendarStyles::Compact()` and `CalendarStyles::Dark()`; or tweak any colour /
metric on `CalendarStyle` directly. `SetShowFooter`, `SetShowAdjacentMonthDays`,
`SetWeekdayNames`, `SetMonthNames`, `SetWeekendDays` cover the rest. Without them the names are the standard set's `weekday|Mo`, `month|May` and `month-short|May` entries in the current language (UltraLocalisation), and a language switched at run time re-reads them in every open picker; names the application set stay through a switch; `GetWeekdayNames`, `GetMonthNamesLong` and `GetMonthNamesShort` read the names in use (`Tests/DatePickerLanguageTest.cpp` holds the rule).

## 6. Date range picking & blocked dates

Ranges (a hotel stay, a report period) are entered through
`UltraCanvasDateRangePicker`, which offers the **two interaction philosophies**
users expect:

* `DateRangePickerMode::TwoFields` — separate **check-in** and **check-out**
  fields, each with its own pop-up calendar. The endpoints are entered with
  separate gestures; the end field only offers legal check-outs.
* `DateRangePickerMode::SingleField` — one field whose calendar is in `Range`
  mode, so the start and end are chosen **in one process** (click start, click
  end, with a live highlight band in between).

```cpp
auto stay = CreateDateRangePicker("stay", 30, 30, 320, 28,
                                  DateRangePickerMode::TwoFields);
stay->SetMinDate(UCDate::Today());      // no past dates
stay->SetMinNights(1);                  // check-out strictly after check-in
stay->SetBlockedDates(alreadyBooked);   // unavailable nights
stay->onRangeChanged = [](const UCDate& in, const UCDate& out) { /* ... */ };
```

The empty fields say "Check-in" and "Check-out" in the current language and
follow a language switch; `SetFieldLabels("From", "To")` gives them texts of
your own, which stay as they are.

`SetMinNights` / `SetMaxNights` bound the stay length; `onStartChanged`,
`onEndChanged` and `onRangeChanged` report progress. The two modes are
interchangeable at runtime via `SetMode`.

### Blocking dates from selection

Every calendar supports an explicit set of **blocked / unavailable dates**, in
addition to `SetMinDate`/`SetMaxDate` and the arbitrary `SetDateEnabledPredicate`:

```cpp
calendar->SetBlockedDates({ UCDate(2026, 12, 24), UCDate(2026, 12, 25) });   // replace the whole set
calendar->AddBlockedDate(UCDate(2026, 7, 4));
calendar->BlockDateRange(start, end);        // e.g. an existing reservation
calendar->ClearBlockedDates();
```

Blocked dates are **struck through**, cannot be selected, and — the key rule
for stays — **a range may not stretch across a blocked date**. While the user
drags the second endpoint the highlight is capped at the last available day
before the first blocked night (`ClampRangeEnd`); clicking past a blocked date
simply starts a new range. The same blocking API is exposed on
`UltraCanvasDatePicker` and `UltraCanvasDateRangePicker`, which propagate it to
their internal calendars. In the two-field mode the check-out field's
availability is derived from the chosen check-in so that the whole stay stays on
free nights.

## 6b. Multi-month blocks & scroll navigation

By default the calendar shows **one** month navigated with the `‹ ›` chevrons.
Two parameters change how many months are shown and how you move between them:

```cpp
cal->SetMonthsPerView(2);                          // months in one display block (default 1)
cal->SetOrientation(CalendarOrientation::Horizontal); // or Vertical (default)
cal->SetNavigationMode(CalendarNavMode::Scrolling);   // scrollbar instead of paging
cal->SetScrollMonthRange(from, to);                // optional bounds for the scroll strip
cal->SetElementSize(cal->GetPreferredSize());      // re-size after configuring
```

* **`SetMonthsPerView(n)`** — render `n` month panels in one block (e.g. the
  classic 2-up booking layout). `1` keeps the original single-month view.
* **Orientation** — `Vertical` stacks the panels (vertical scrollbar);
  `Horizontal` lays them side by side (horizontal scrollbar).
* **Navigation mode** — `Paged` (default) steps a block of months with the
  chevrons; `Scrolling` shows a scrollbar and lets the wheel/thumb move
  continuously through the month range. **The chevrons are kept in both
  modes**, and in scroll mode they nudge by one month.
* **Scroll range** — defaults to `min`/`max` date when set, otherwise the
  visible month ±5 years; override with `SetScrollMonthRange`.

`GetPreferredSize()` accounts for the months-per-view, orientation and
scrollbar, so re-applying it after configuration sizes the widget correctly.
The drill-up months/years grids remain available only in the single-month
paged view; multi-month/scroll blocks are day grids.

In a multi-month layout each panel shows **only its own month's days** — the
leading/trailing "adjacent" days from the previous and next month are always
suppressed (regardless of `SetShowAdjacentMonthDays`). This avoids the same
calendar date appearing in two neighbouring panels at once, which is especially
important for selection and range modes where a shared day would otherwise be
highlighted twice. The single-month view is unaffected and still honours
`SetShowAdjacentMonthDays`.

The same layout is available on the pop-up widgets directly — the popup is
sized from the calendar's preferred size, so it adapts automatically:

```cpp
datePicker->SetMonthsPerView(2);
datePicker->SetCalendarNavigationMode(CalendarNavMode::Scrolling);

// On a hotel range picker, a two-month scrolling pop-up is the natural layout:
stay->SetMonthsPerView(2);
stay->SetCalendarNavigationMode(CalendarNavMode::Scrolling);
```

`UltraCanvasDatePicker` also exposes `SetCalendarOrientation` and
`SetScrollMonthRange`; `UltraCanvasDateRangePicker` exposes `SetMonthsPerView`,
`SetCalendarOrientation` and `SetCalendarNavigationMode`, applied to all of its
internal calendars.

## 7. Keyboard reference (day grid)

| Key | Action |
|---|---|
| ← / → | Previous / next day |
| ↑ / ↓ | Previous / next week |
| PageUp / PageDown | Previous / next month |
| Shift+PageUp / PageDown | Previous / next year |
| Home / End | First / last day of the focused week |
| Enter / Space | Select the focused date (Space not with Super, Ctrl or Alt held: a shortcut) |
| Esc | Close the pop-up (date picker) |
| Mouse wheel | Step the visible month |

## 8. Demo

`Apps/DemoApp/UltraCanvasDatePickerExamples.cpp` (Basic UI → *Date Picker /
Calendar*) shows: dropdown picker with text entry, US & European formats, an
inline calendar, range + week calendars with week numbers, multiple-date
selection, a min/max + predicate-constrained dark-themed calendar, a
hotel-style range section demonstrating both two-field and single-field range
picking with blocked (already-booked) dates, and a multi-month section showing a
horizontal paged two-up block and a vertical scrolling block.
