- **The spell checker puts a space right that is in the wrong place.** With
  *Correct Spelling as You Type* on, "mor eintelligent" becomes "more
  intelligent", "t he" "the" and "ofthe" "of the", in every element that corrects
  as you type; one undo takes it back. The menu of a misspelled word (right-click
  or F7) offers it first, also with correcting off.
  - Decided by how common the words are, so "Walloons and" stays: lists of the
    3000 most common words of 27 languages (`SpellCheckCommonWords.cpp`, from
    FineWeb-2, ODC-BY). In other languages only two halves that both are no words
    are put right.
  - New: `SpellAutoCorrectOptions::correctSpaces` (on),
    `BuildCorrectionMenuItems()`, whose callback is told what to replace - the
    word, or it and its neighbour - and `SpellError::wordBefore` / `wordAfter`.
    An `error` handed out by `QueueAutoCorrection` may cover two words.
