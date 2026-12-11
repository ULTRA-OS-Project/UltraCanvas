- **The dark text area hid punctuation.** `UltraCanvasTextArea::ApplyDarkTheme`
  set most syntax colours but not punctuation, assembly or register, which
  stayed at `TokenStyle`'s black. On the dark ground, the `,` `;` `?` and `:`
  of every line of code disappeared, and so did a whole assembly listing. The dark preset now sets
  them; `ApplyTheme` draws punctuation in the theme's ink, as it does plain
  text; and `ApplyLightTheme` sets them and the default text colour back to black,
  so a switch back from dark leaves no light grey on white.
  `Tests/TextAreaSyntaxColoursTest.cpp` covers it.
