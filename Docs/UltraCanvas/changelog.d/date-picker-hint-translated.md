- **The hints of the date, range and time pickers are translated.** An empty
  `UltraCanvasDatePicker` said "Select a date", an empty
  `UltraCanvasTimePicker` "Select time" and an `UltraCanvasDateRangePicker`
  "Check-in" and "Check-out" in English in every language, unless the
  application set hints of its own. They are in the person's language now
  and follow a language switched while the field is there; what
  `SetPlaceholder` or `SetFieldLabels` set stays as it is.
- **A time picker shows the hint an application sets.**
  `UltraCanvasTimePicker::SetPlaceholder` never reached the field, which kept
  "Select time" whatever was set.
- **An Arabic or Hebrew hint no longer touches the date picker's button.** It
  starts at the right, and did so on the line beside the button. It keeps the
  field's margin from it now, also in the range picker's fields.
