- **The font viewer's ranges are named in the person's language.** The range
  picker and UltraCharMap's detail pane showed the Unicode block in English
  in every language ("Basic Latin (100)"). `FontCoverageRange` has a `label`
  beside its `name`: the block's name from the standard catalogue (75
  blocks, `Unicode block|Cyrillic`, in all 30 languages), a run of glyph
  numbers through `TrF("Glyphs {0}-{1}")`, codepoints as they are. `name`
  stays English for code that compares it. `UnicodeBlockName(codepoint)` and
  `UnicodeBlockLabel(codepoint)` give the two for any codepoint.
