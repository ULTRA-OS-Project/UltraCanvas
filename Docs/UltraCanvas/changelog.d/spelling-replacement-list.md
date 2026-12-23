- **The suggestions for a misspelled word come closest first.** "wich" offers
  *which* at the top, not *wite*, so F7 and Enter are usually enough: on 10 400
  known misspellings the word meant is the first one for 95 of 100, against 90 in
  the dictionary's order (short, common words: 93 against 76). A word with a
  capital also gets the ordinary word's suggestions ("Teh": *The*).
  `GetSuggestions` returns them so; `SpellCheckText::SortByCloseness` sorts a
  list of your own.
- **A misspelled hyphenated word keeps its other half.** On macOS and Windows
  "cross-platfrom" was offered only *platform*, which replaced both halves; it is
  offered *cross-platform* now, and corrected to that as you type. A half the
  dictionary does not know stays as typed: "UltraCanvas-baesd" becomes
  *UltraCanvas-based*.
- **The user's own replacement list.** Pairs such as "mfg" → "Mit freundlichen
  Grüßen" are applied while words are corrected as they are typed, in the text
  area, the rich text editor and the spreadsheet. *Replacement List...* in the
  spelling menus edits them, *Add to Replacement List...* below a word's
  suggestions adds that word, and all applications share one list.
  `SetReplacement`, `GetReplacements`, `ShowSpellReplacementsDialog`
  (`UltraCanvasSpellCheckDialogs.h`).
- **`UltraCanvasRichTextEdit` has a Spelling menu for a host's own menu**:
  `BuildSpellingMenuItems`, `BuildSpellSuggestionItems`, `RequestSpellCheck` and
  `onSpellCheckChange`, as the spreadsheet has them. It checks its document again
  by itself when the dictionary changes. For other elements:
  `UltraCanvasSpellChecker::BuildSpellingMenuItems`.
- `SetPreferredLanguage` tells the spell checker which dictionary to start in,
  without starting it.
