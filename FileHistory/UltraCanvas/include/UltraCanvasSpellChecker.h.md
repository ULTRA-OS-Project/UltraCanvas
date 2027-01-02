# UltraCanvas/include/UltraCanvasSpellChecker.h

- **1.8.1** (2027-01-02) a language search that found nothing in a text ending in half a word is repeated once the word is whole
- **1.8.0** (2026-12-28) SortByCloseness takes the language: a common word before a rare one as close; the same letters in another order are one slip
- **1.7.1** a new text's words are not judged by the check of the text it replaced
- **1.7.0** a space in the wrong place: "mor eintelligent", "t he", "ofthe" - corrected as typed (SpellAutoCorrectOptions::correctSpaces), offered in the menu (BuildCorrectionMenuItems); SpellError says which words stand next to it
- **1.6.1** suggestions for a hyphenated word keep its other half
- **1.6.0** suggestions closest first (SpellCheckText::SortByCloseness); the user's own replacement list (SetReplacement, SpellReplacement), FindWordToCorrect
- **1.5.0** words are corrected once they are typed (SpellAutoCorrectOptions, QueueAutoCorrection, GetAutoCorrection) and the key that opens the suggestions at a misspelled word (SpellSuggestionShortcut)
- **1.4.0** GetDictionaryGeneration: an element that keeps results by word or text sees when they are stale
- **1.3.0** SpellCheckStyle::FromTheme: the marks from the theme (danger, the accent)
- **1.2.0** automatic language detection (DetectLanguage, SpellLanguageDetectionOptions)
- **1.1.0**
