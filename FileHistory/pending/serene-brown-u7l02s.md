## Apps/ChatCube/ui/ChatCubeWindow.cpp
## Apps/ChatCube/ui/ChatCubeWindow.h
the status line has the message field's spelling at its right end: Auto-correct and the language (ChatCubeSpelling)

## Apps/ChatCube/ui/ChatCubeSettings.cpp
## Apps/ChatCube/ui/ChatCubeSettings.h
keeps the spelling choices under messages.spelling.*

## Apps/ChatCube/ui/ChatCubeLinks.cpp
## Apps/ChatCube/ui/ChatCubeLinks.h
## Tests/ChatCubeLinksTest.cpp
PartsNotSpelled: the code, addresses, names and tags a spell check leaves alone

## Apps/ChatCube/ui/ChatCubeSpelling.cpp
## Apps/ChatCube/ui/ChatCubeSpelling.h
## Tests/ChatCubeSpellingTest.cpp
new: the message field's spelling, corrected as it is typed, in the language found or chosen

## UltraCanvas/core/UltraCanvasSpellChecker.cpp
## Tests/SpellCheckerTest.cpp
with detection on, auto-correct leaves a word another installed dictionary knows while the text is too short to tell its language

## UltraCanvas/include/UltraCanvasSpellChecker.h
## UltraCanvas/core/UltraCanvasSpellChecker.cpp
## Tests/SpellCheckerTest.cpp
a language search that found nothing in a text ending in half a word is repeated once the word is whole

## Tests/ChatCubeSpellingTest.cpp
the message whose language is looked for anew is typed letter by letter
