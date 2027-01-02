# UltraCanvas/core/UltraCanvasSpellChecker.cpp

- **1.10.2** (2027-01-02) a language search that found nothing in a text ending in half a word is repeated once the word is whole
- **1.10.1** (2027-01-02) with detection on, auto-correct leaves a word another installed dictionary knows while the text is too short to tell its language
- **1.10.0** (2026-12-28) the same letters in another order are one slip ("fliter": "filter", "dymanic": "dynamic"); between two as close the far more common word is meant ("wierd": "weird")
- **1.9.1** a new text's words are not judged by the check of the text it replaced; the neighbours of a misspelled word are found without counting through the text
- **1.9.0** a space in the wrong place (SpellCheckSpacing.h): two words corrected together, one parted, both offered in the menu
- **1.8.0** a hyphenated word keeps its other half: "cross-platfrom" is offered "cross-platform"
- **1.7.0** suggestions come closest first (SortByCloseness), a capitalised word's from its lower-case spelling too; the user's replacement list (SetReplacement), its file beside the user dictionary
- **1.6.0** words are corrected once they are typed (QueueAutoCorrection), the suggestion shortcut; punctuation outside ASCII - curly quotes, dashes, the ellipsis - no longer counts as part of the word next to it
- **1.5.0** the dictionary generation (RaiseDictionaryGeneration)
- **1.4.0** the suggestion menu's labels go through Tr
- **1.3.0** DetectPreferredLanguage asks the desktop (UltraCanvasSystemLanguage.h), not the POSIX variables alone
- **1.2.0** automatic language detection: DetectLanguage, and the worker suggests another dictionary when a check flags most words
- **1.1.1** the user dictionary lives in the framework's data folder rule (UltraCanvasDataFolder.h): Application Support on macOS, with the folder an earlier version left in ~/.local/share moved there once
- **1.1.0**
