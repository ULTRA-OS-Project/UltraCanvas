# UltraCanvas/include/UltraCanvasPasswordRuleLegend.h

- **1.4.0** (2026-12-29) PasswordRuleLegendConfig::FromTheme, ApplyTheme: the legend follows the theme (its text was dark grey under a dark look too)
- **1.3.0** tick, cross and circle icons are drawn as shapes, not typed; the bundled UI font has no "✓" or "✗", which showed as hex boxes on Windows.
- **1.2.0** GetContentHeight() reports the height the rule list actually paints, so callers can size the element instead of guessing (a too-short box used to let the last rules spill over whatever was placed underneath).
