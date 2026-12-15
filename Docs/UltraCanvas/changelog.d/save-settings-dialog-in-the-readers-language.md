- **The save settings dialog was English in every language.** A format's
  settings carry their caption, help and choices as English text, and the
  dialog showed them as they were: "Size:", "Compression:", "Colours:",
  "Interlaced", "Keep transparency" and every tooltip in a German window,
  beside a translated "Keep proportions" and "Defaults". The dialog now shows
  each through `Tr`, with its title ("PNG-Einstellungen"), the Size row and
  its tooltips; a proper name (LZW, PIZ) or a plugin's own text shows as
  written. The built-in formats' 59 texts joined the standard catalogue, with
  a draft in all 30 languages (machine drafts, as the rest; German read
  through).
  - "Quality" and "Bit depth" moved from the Video and Audio base sets into
    the standard set, each language keeping the wording it had.
  - `SaveSettingsLanguageTest` reads every built-in format and fails on a
    caption, help text or choice the catalogue lacks.
