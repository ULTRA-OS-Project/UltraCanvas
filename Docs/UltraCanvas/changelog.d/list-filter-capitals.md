- **The text filter of a list ignores capitals in every script.** "über" found no
  "Übersetzer" in a list behind `UltraCanvasListSortFilterProxy`, nor "привет" a
  "Привет": only A to Z were taken alike. `GetFilterText()` now returns the text
  as it was typed.
- **Accents may be left out of a search**, for a keyboard that does not have them:
  "uber" finds "Übersetzer", "strasse" finds "Straße". An accent that is typed has
  to be there.
- **`UltraLocalisation::ContainsText`** is that search for any other field, and
  `StartsWithText` the same at the beginning of a text.
- **The suggestions under a text field, the message centre and the translation
  editor search this way too** (`UltraCanvasAutoComplete`, `UltraCanvasMessageCenter`,
  `UltraCanvasLocalisationEditor`).
