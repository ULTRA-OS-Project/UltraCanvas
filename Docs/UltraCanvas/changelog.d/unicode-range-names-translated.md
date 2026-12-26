- **The font viewer's ranges are named in the person's language.** The range
  picker and UltraCharMap's detail pane showed the Unicode block in English
  in every language ("Basic Latin (100)"). `FontCoverageRange` has a `label`
  beside its `name`: the block's name from the standard catalogue (75
  blocks, `Unicode block|Cyrillic`, in all 30 languages), a run of glyph
  numbers through `TrF("Glyphs {0}-{1}")`, codepoints as they are. `name`
  stays English for code that compares it. `UnicodeBlockName(codepoint)` and
  `UnicodeBlockLabel(codepoint)` give the two for any codepoint.
- **The block names were judged against GNOME Character Map's.** Its
  translations are the work of GNOME's language teams and what Linux users
  already see. Language by language, each difference was decided: GNOME's
  name where it is the established one or ours was a calque or a wrong term
  ("Spacing Modifiers" had become letters "with spaces" in several
  languages, "pictographs" hieroglyphs in Chinese), ours where GNOME's is
  dated or left in English. 261 of the 2,175 names changed, and FontFinder's
  names for the same scripts follow in six languages.
