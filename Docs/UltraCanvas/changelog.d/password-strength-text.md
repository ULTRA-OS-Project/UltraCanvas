- **The password strength meter's text shows.** `UltraCanvasPasswordStrengthMeter`
  drew "Weak (45%)" below its own edge in every meter lower than bar and text
  together, so it was never seen. The text stands under the bar where there is
  room, beside it in a low meter, and is left out where there is none
  (`LayoutBar`); `GetContentHeight()` says how high the meter has to be for
  the text under the bar. The round meter keeps its word inside the element
  too. The words are translated ("Schwach", "Gut"); `GetStrengthLabel()` and
  `onStrengthLevelChanged` keep the English ones. `SetStrength` brings the
  word and the colour of its strength, not only the length of the bar.
