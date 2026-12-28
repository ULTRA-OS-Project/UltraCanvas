- **The text filter of a list ignores capitals in every script.** "über" found no
  "Übersetzer" in a list behind `UltraCanvasListSortFilterProxy`, nor "привет" a
  "Привет": only A to Z were taken alike. `GetFilterText()` now returns the text
  as it was typed.
- **`UltraLocalisation::ContainsText`** is that search for any other field: capitals
  make no difference, nor does the way an accent is written; the accent itself
  does.
