# UltraCanvas/core/UltraCanvasSpinner.cpp

- **1.8.1** (2027-01-01) one frame around the field and its buttons, with the theme's corners and focus line
- **1.8.0** (2026-12-22) SpinnerLayout::DropdownRight, SetDropdownValues, SetUpdateWhileTyping; a double click types into a numeric field whose click opens the list, as documented
- **1.7.1** the step buttons' glyph follows the text size (glyphSize is its extent at a 12-size text): at Windows' smaller body text the arrows stood as tall as the digits
- **1.7.0** a Decimal value as the person's language writes it ("2,5"): shown, typed (either key is the decimal point) and read back (UltraLocalisation::FormatNumber / ParseNumber)
- **1.6.0** SpinnerLayout::FieldOnly: the field takes the whole control, no buttons
- **1.5.0** onStepsFinished: once per run of steps (held button or key, wheel)
- **1.4.0** SetSnapToStep(false): a Decimal value keeps its own places off the step grid
- **1.3.0** the value list opens anchored to the field: above it when there is no room below, never over it
- **1.2.0**
