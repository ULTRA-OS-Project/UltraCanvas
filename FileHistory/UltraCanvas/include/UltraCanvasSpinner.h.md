# UltraCanvas/include/UltraCanvasSpinner.h

- **1.10.1** (2027-01-01) the corners are the theme's; the field and its buttons are one frame
- **1.10.0** (2026-12-22) SpinnerLayout::DropdownRight: a field to type in with an arrow that opens the list of values (an editable combo box; Alt+Down opens it too); SetDropdownValues: the values the list offers; SetUpdateWhileTyping: a typed value applies with every key
- **1.9.1** SpinnerVisualStyle::glyphSize is the glyph's extent at a 12-size text and follows the text size
- **1.9.0** SetFontSize: a size set by hand, kept when the theme changes
- **1.8.0** a Decimal value in the person's language: "2,5" in German, shown, typed (the "." and "," keys both put the decimal point in) and read back
- **1.7.0** SpinnerVisualStyle::FromTheme, ApplyTheme: the spinner follows the theme; a SetStyle by hand stops the following
- **1.6.0** a held arrow button repeats its step (SetButtonRepeat)
- **1.5.0** SpinnerLayout::FieldOnly: a field without step buttons
- **1.4.0** onStepsFinished: once when a run of steps ends (button or key released, the wheel at rest), not on every step
- **1.3.0** SetSnapToStep: a Decimal value off the step grid
- **1.2.0**
