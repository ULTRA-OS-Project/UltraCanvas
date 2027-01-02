# UltraCanvas/include/UltraCanvasDatePicker.h

- **1.7.2** (2027-01-01) 2026-12-31 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.7.1** (2026-12-30) 2026-12-30 - Super+Space, Ctrl+Space and Alt+Space choose no day
- **1.7.0** 2026-12-30 - the bar beside the scrolling strip of months is the theme's (CalendarStyle::scrollbarStyle)
- **1.6.1** 2026-12-24 - a right-to-left hint (Arabic, Hebrew) keeps the field's margin from the line beside the button; it touched it
- **1.6.0** 2026-12-24 - the picker's own hint ("Select a date") is translated and follows a language switched at run time; one set with SetPlaceholder stays. The range picker's "Check-in" and "Check-out" too, until SetFieldLabels
- **1.3.0** 2026-12-14 - ForgetDestroyedWindow reaches its calendar, which SetWindow reaches too
- **1.2.0** CalendarStyle::FromTheme, DatePickerStyle::FromTheme, ApplyTheme on the calendar view and the two pickers: they follow the theme; a SetStyle by hand stops the following
- **1.1.0** the calendar names follow a language switched at run time
- **1.4.0** 2026-10-20 - SetPlaceholder reaches the field after it was built (it kept "Select a date" whatever was set later); GetPlaceholder reads it back
- **1.3.2** 2026-10-11 - the range field's separator is an en dash: the bundled UI font has no arrow glyph
- **1.3.1** 2026-09-25 - the calendar is kept inside the window vertically too (CalculatePopupPosition): pinned to the top edge where it fits neither below nor above the field, so its header stays reachable
- **1.3.0** 2026-08-09 - the typed field is a real UltraCanvasTextInput child and both widgets derive from UltraCanvasContainer; the popup takes the keyboard off the field while open; range, week and multiple modes are read-only
- **1.1.0** 2026-06-17 - several months per view, stacked or side by side (SetMonthsPerView, CalendarOrientation)
- **1.0.0** 2026-06-14 - UltraCanvasCalendarView and UltraCanvasDatePicker
