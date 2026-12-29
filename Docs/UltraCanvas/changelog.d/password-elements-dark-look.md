- **The password checklist and the strength meter were unreadable in a dark
  look.** `UltraCanvasPasswordRuleLegend` and
  `UltraCanvasPasswordStrengthMeter` never read the theme: dark grey text on a
  dark panel, and a nearly white empty track. Both now follow it as every other
  element does (`PasswordRuleLegendConfig::FromTheme`,
  `StrengthMeterConfig::FromTheme`, `ApplyTheme`) - ink for the text, the
  theme's red for an unmet rule, a quiet grey track; the colours of the
  strength levels stay. A `SetConfig` that only sets the style or the sizes
  keeps them following, one that chooses a colour stops it. The meter in
  UltraPassword's vault and entry dialogs changes with it.
- **DemoApp, *Text Input*: the page in a dark look.** The *Filter / Search* box
  was white, with the typed text white on it; the text areas' frames were
  brighter than the other fields'. They take the theme's field colours now, and
  the *Search* button its accent.
