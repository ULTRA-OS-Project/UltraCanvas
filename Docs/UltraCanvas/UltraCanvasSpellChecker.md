# UltraCanvasSpellChecker Documentation

<!-- doc-check: void ShowWordCount(); void OnDictionaryPicked(const std::string& code); std::string GetConfigDir(); struct TextByteSpan { size_t startByte = 0; size_t byteLength = 0; }; std::vector<TextByteSpan> ScanMarkdownNoSpellRanges(const std::string& text); bool SpanCoversRange(const std::vector<TextByteSpan>& spans, size_t startByte, size_t byteLength); std::shared_ptr<UltraCanvasMenu> menuBar; bool darkMode; -->

## Contents

- [Overview](#overview)
- [Backends](#backends)
  - [Dictionary discovery (Hunspell backend)](#dictionary-discovery-hunspell-backend)
- [Quick start](#quick-start)
  - [Host application menu](#host-application-menu)
  - [Spelling menu of one element](#spelling-menu-of-one-element)
  - [Settings and style](#settings-and-style)
  - [Callbacks](#callbacks)
- [The order of the suggestions](#the-order-of-the-suggestions)
- [Correcting words as they are typed](#correcting-words-as-they-are-typed)
  - [A space in the wrong place](#a-space-in-the-wrong-place)
  - [The replacement list](#the-replacement-list)
  - [In an element of your own](#in-an-element-of-your-own)
- [Choosing a correction by keyboard](#choosing-a-correction-by-keyboard)
- [Threading model](#threading-model)
  - [What a backend must survive](#what-a-backend-must-survive)
  - [Diagnosing "nothing is marked"](#diagnosing-nothing-is-marked)
- [Types](#types)
  - [Skip rules](#skip-rules)
- [API summary](#api-summary)
  - [Lifecycle](#lifecycle)
  - [Language](#language)
  - [Automatic language detection](#automatic-language-detection)
  - [Mode and style](#mode-and-style)
  - [Checking](#checking)
  - [Correcting and the suggestion key](#correcting-and-the-suggestion-key)
  - [Replacement list](#replacement-list)
  - [Dictionary](#dictionary)
  - [Menus](#menus)
  - [Text utilities — `namespace SpellCheckText`](#text-utilities--namespace-spellchecktext)
  - [Rendering — `namespace SpellCheckRendering`](#rendering--namespace-spellcheckrendering)
- [Using it in a text element](#using-it-in-a-text-element)
  - [Taking over the right-click menu](#taking-over-the-right-click-menu)
  - [Skipping regions the check should not see](#skipping-regions-the-check-should-not-see)
- [Following the theme](#following-the-theme)
- [Testing](#testing)
- [See also](#see-also)

## Overview
**UltraCanvasSpellChecker** is the framework's cross-platform spell checking
service. It owns a backend, a user dictionary, a session ignore list and one
worker thread, and it builds ready-to-insert menus for the host application.

Checking never runs on the render thread: text is queued, a worker checks it,
and the element drains the finished result while it draws.

**Header:** `UltraCanvasSpellChecker.h`
**Implementation:** `UltraCanvasSpellChecker.cpp`
**Its windows:** `UltraCanvasSpellCheckDialogs.h` (the replacement list; "no dictionary")
**Backend interface:** `ISpellCheckBackend.h`
**Version:** 1.7.0 - a space in the wrong place is put right
**Last Modified:** 2026-12-26
**Author:** UltraCanvas Framework

## Backends

One native backend is compiled per platform, with Hunspell as the portable
fallback. `Initialize()` tries the native one and falls back automatically, so
an application never has to care which is in use.

| Platform | Backend | Source | Build flag |
|---|---|---|---|
| Linux / BSD | enchant-2 | `OS/Linux/UltraCanvasSpellCheckSupport.cpp` | `ULTRACANVAS_HAS_ENCHANT` |
| Windows 8+ | ISpellChecker (COM) | `OS/MSWindows/UltraCanvasSpellCheckSupport.cpp` | `ULTRACANVAS_HAS_WINSPELLCHECK` |
| macOS | NSSpellChecker | `OS/MacOS/UltraCanvasSpellCheckSupport.mm` | none needed |
| Android, WASM | none — Hunspell only | `OS/<Platform>/UltraCanvasSpellCheckSupport.cpp` | — |
| all | Hunspell (fallback) | `core/SpellCheckBackendHunspell.cpp` | `ULTRACANVAS_HAS_HUNSPELL` |

Every dependency is optional. With none present the module still compiles and
reports zero dictionaries — the build never fails over a missing one.

Exactly one translation unit per platform defines
`CreateNativeSpellCheckBackend()`. A new platform directory needs its own
(returning `nullptr` is a complete implementation) or the link fails.

### Dictionary discovery (Hunspell backend)

`<code>.aff` / `<code>.dic` pairs are searched in priority order; the first
directory holding a given code wins.

1. `$ULTRACANVAS_DICT_PATH` (`:` separated, `;` on Windows)
2. `$XDG_DATA_HOME/UltraCanvas/dictionaries`
3. `$HOME/.local/share/UltraCanvas/dictionaries`, `$HOME/.local/share/hunspell`, `$HOME/Library/Spelling`
4. `$APPDATA\UltraCanvas\dictionaries`
5. `./dictionaries`, `./Resources/dictionaries`
6. `/usr/share/hunspell`, `/usr/share/myspell`, `/usr/local/share/hunspell`, `/Library/Spelling`, `/System/Library/Spelling`

Hunspell expects words in the encoding the dictionary declares in its `SET`
directive, not UTF-8. That directive is read during discovery: UTF-8,
ISO-8859-1 and ISO-8859-15 dictionaries are converted as needed, and one in any
other encoding is reported `isAvailable = false` rather than loaded and left to
flag every accented word.

## Quick start

To see it at work, open *Tools > Spell checker and auto-correction* in the demo
app (`Apps/DemoApp/UltraCanvasSpellCheckerExamples.cpp`): it types example
mistakes by itself, in the language of the dictionary you pick.

```cpp
#include "UltraCanvasSpellChecker.h"

UltraCanvasSpellChecker& spell = UltraCanvasSpellChecker::Instance();
spell.Initialize();   // native backend, else Hunspell; language from LANG/LC_ALL
```

### Host application menu

```cpp
menuBar->AddItem(MenuItemData::Submenu("Tools", {
    UltraCanvasSpellChecker::BuildSpellCheckMenu(),
    MenuItemData::Separator(),
    MenuItemData::Action("Word Count", [this] { ShowWordCount(); }),
}));
```

Produces:

```
Tools
└── Spell Check
    ├── ☑ Enable Spell Check
    ├── ☐ Correct Spelling as You Type
    ├── Replacement List...
    ├── ─────────────────────
    ├── ○ Deutsch (Germany)          ← only dictionaries actually installed
    ├── ● English (United States)
    ├── ○ Français (France)
    ├── ─────────────────────
    └── Recheck Document
```

The submenu is lambda-provided, so it is rebuilt every time it opens: the
enable and correct check marks and the active-language radio always show live
state. The host does **not** need to rebuild its menu bar when the language changes.

Language entries are radio items sharing one group, so `UltraCanvasMenu`
enforces exclusivity itself.

To customise labels, or to splice the entries into a menu of your own:

```cpp
SpellMenuOptions options;
options.menuLabel  = "Rechtschreibung";
options.enableLabel = "Rechtschreibprüfung aktivieren";
options.useNativeLanguageNames = true;
options.iconPath = NormalizePath(GetResourcesDir() + "media/icons/spellcheck.svg");
menuBar->AddItem(UltraCanvasSpellChecker::BuildSpellCheckMenu(options));

std::vector<MenuItemData> items = UltraCanvasSpellChecker::BuildSpellCheckMenuItems(options);
std::vector<MenuItemData> languages = UltraCanvasSpellChecker::BuildLanguageMenuItems(true);

// With a handler, the application decides what picking a dictionary means.
// UltraTexter switches checking on at the same time, because a language chosen
// on a document that stays unmarked reads as a broken spell checker.
std::vector<MenuItemData> ownLanguages = UltraCanvasSpellChecker::BuildLanguageMenuItems(
    true, [this](const std::string& code) { OnDictionaryPicked(code); });
```

### Spelling menu of one element

`BuildSpellCheckMenu()` switches the service, for the whole application. The
menu of one element, or of one document, that has a switch of its own is
`BuildSpellingMenuItems()`: *Check spelling*, *Correct Spelling as You Type*,
*Replacement List...*, *Dictionary* (picking one turns checking on), *Detect
Language Automatically* and *Recheck Document*, in the user's language.
`UltraCanvasSpreadsheet` and `UltraCanvasRichTextEdit` return it, filled in, as
their own `BuildSpellingMenuItems()`; for another element:

<!-- doc-check: struct Note { bool checked = false; void Check(bool on); void CheckAgain(); }; std::shared_ptr<Note> note; -->
```cpp
SpellingMenuTarget target;
target.isChecking = note->checked;
target.check = [note = note](bool on) { note->Check(on); };
target.onSettingsChange = [note = note]() { note->CheckAgain(); };   // correcting or detection was switched
std::vector<MenuItemData> spelling = UltraCanvasSpellChecker::BuildSpellingMenuItems(target);
```

`MakeReady()` starts the service with checking as you type on, and returns false
when there is no dictionary; `ShowSpellCheckUnavailable(window)`
(`UltraCanvasSpellCheckDialogs.h`) tells the user so.

### Settings and style

```cpp
spell.SetMode(SpellCheckMode::AsYouType);
spell.SetLanguage("de_DE");
spell.SetUserDictionaryPath(GetConfigDir() + "/UltraTexterDictionary.txt");

SpellCheckStyle style;
style.markStyle = SpellErrorMarkStyle::WavyUnderline;
style.markColor = darkMode ? Color(248, 113, 113, 255) : Color(220, 38, 38, 255);
style.waveAmplitude = 1.6f;
spell.SetStyle(style);
```

`GetStyle()` returns **by value** — the style is mutex-guarded and another
thread may replace it while a render pass reads it.

### Callbacks

```cpp
spell.onSpellLanguageChange   = [](const std::string& code) { /* new dictionary */ };
spell.onSpellModeChange       = [](SpellCheckMode mode)     { /* enabled/disabled */ };
spell.onSpellDictionaryChange = [](const std::string& word) { /* word added/removed */ };
spell.onSpellAutoCorrectChange = [](bool on)                { /* correcting switched on/off */ };
spell.onSpellReplacementsChange = []()                      { /* the replacement list changed */ };
```

`RequestRecheck()` (what the menu's "Recheck Document" calls) clears the ignore
list and every cached result, then fires `onSpellDictionaryChange` so open
documents re-queue.

An element that keeps its results by word or by text, as the spreadsheet does
for its cells, compares `GetDictionaryGeneration()` when it draws: the number
rises whenever a word may be judged differently - another language, a word
added, ignored or taken away, a recheck. It takes no lock.

## The order of the suggestions

`GetSuggestions()`, and with it every menu, lists the closest word first, so the
one that was meant is usually the one Enter takes: `wich` offers *which*,
*winch*, *witch* - the dictionary's own order starts with *wite*. For a word with
a capital the suggestions for the ordinary word are looked up as well (`Teh`:
*The*).

A hyphenated word is replaced as a whole, so its suggestions are whole words too:
`cross-platfrom` offers *cross-platform*. The checkers of macOS and Windows look
at each side of a hyphen by itself and answer *platform*; the service puts a
corrected half back where it stood, corrects several (`corss-platfrom`), and
leaves one that resembles nothing in the dictionary as typed (`UltraCanvas-baesd`:
*UltraCanvas-based*).

`SpellCheckText::SortByCloseness(typed, suggestions, language)` does the sorting,
for a list from elsewhere too. It weighs the slips as `CorrectionDistance()` does -
[the numbers](#correcting-words-as-they-are-typed) - and where that is the same
for several puts the likelier one first: a letter left out, above all a silent
*h*, then one vowel typed for another. Two words for one come behind the rest.
With a language, a common word comes before a rare one about as close (27
languages have a list of them: `SpellCheckCommonWords.cpp`). What is still equal
keeps the dictionary's order.

The very letters that were typed, in another order, are one slip, also when they
are mixed up over up to four places: `fitler` offers *filter* before *fitter*,
`dymanic` *dynamic*. As *many* letters as were typed is no reason by itself: the
most frequent slips are a letter left out and one typed twice. On 3754
misspellings that people had corrected in their own texts (GitHub Typo Corpus,
English) the word meant is the first one for 71 of 100, and would be for 47 if
the words of the same length came first.

## Correcting words as they are typed

Off by default; one switch for every element, like the dictionary:

```cpp
spell.SetAutoCorrectEnabled(true);          // from now on "teh " becomes "the "
spell.onSpellAutoCorrectChange = [](bool on) { /* keep it in the settings */ };
```

`BuildSpellCheckMenu()` has the same switch as *Correct Spelling as You Type*
(`SpellMenuOptions::showAutoCorrectToggle`, `autoCorrectLabel`). That is all an
application has to do: `UltraCanvasTextArea`, `UltraCanvasTextInput`,
`UltraCanvasRichTextEdit` and `UltraCanvasSpreadsheet` correct while their own
spell check is on. One of them is left out with `SetAutoCorrectEnabled(false)` on the element - UltraTexter
does so for source code.

**When.** At the character that ends the word: a space, a line break, or
closing punctuation (`,` `;` `!` `?`, closing brackets and quotes). A full stop,
colon or apostrophe waits for the character after it, because `example.com` and
`don't` are not finished there. The spreadsheet also takes the end of the entry
for one. Text that is pasted, or was there before, is only marked.

**What.** Only a word where there is no doubt what was meant; anything else
stays marked, for the user to choose. The correction must be

- closer to what was typed than any other suggestion, by the way typing goes
  wrong: a missing apostrophe or accent (0.25), two neighbouring letters
  swapped or a doubled letter typed once (0.5), another letter wrong, missing
  or extra (1; 1.5 for the first one). Of several as close the one that is far
  more common is taken - five times as far up the list of common words, or the
  only one in it - and where none is in it, from five letters on, the only one
  with the letters that were typed;
- not a word where a far more common one is nearly as close: `fiter` may be
  *fitter* or *filter*. The typed letters in another order weigh more than that
  if they make a common word (`thye`: *they*, not *the*) or the other word has a
  wrong letter (German `Schritf`: *Schrift*, not *Schritt*);
- the first suggestion of the dictionary, or closer by far than that one;
- no further away than `maximumDistance` - unless it has the typed letters in
  another order over up to four places, in a word of six letters or more, and
  nothing else is close - and at most 0.5 for a word of up to
  four letters, a capitalised word - a name, more often than not - and one that
  may be two words run together - `itcomes` is not made into *incomes*;
- or the words that a misplaced space would have made of it:
  [see below](#a-space-in-the-wrong-place).

| Typed | Becomes | |
|---|---|---|
| `teh`, `recieve`, `fitler`, `fliter` | `the`, `receive`, `filter` | letters swapped |
| `dymanic`, `envorinment` | `dynamic`, `environment` | the same letters, mixed up |
| `glas`, `wierd` | `glass`, `weird` | the far more common word, not *gals* or *wired* |
| `dont`; German `fuer` | `don't`; `für` | apostrophe, accent |
| `adress`, `begining` | `address`, `beginning` | a doubled letter typed once |
| `mor eintelligent`, `t he`, `ofthe` | `more intelligent`, `the`, `of the` | the space in the wrong place |
| `wich`, `fiter` | stays, marked | *which*, *wish*, *with*, …; *fitter*, *filter* |
| `Lenz`, `frontend` | stays, marked | a name; two words |
| `HTTP`, `camelCase`, `abc123` | stays | skipped by the check as well |

The capitals of the word are kept: `Teh` becomes `The`. Words the options skip
(`shouldSkipRange` included), added or ignored words are never corrected, nor is
any while most of the text is flagged: it is in another language than the
dictionary. With automatic language detection on, a word that another installed
dictionary knows is not corrected either while the text has no more than
`minimumWords` words: *danke* is not made *dance* at the start of a German text
that is still checked against English. `GetAutoCorrection(word)` tells what a
word would become.

```cpp
SpellAutoCorrectOptions correcting = spell.GetAutoCorrectOptions();
correcting.enabled = true;
correcting.minimumWordLength = 4;     // default 3
correcting.maximumDistance = 0.5;     // default 1.0; 0.5: swapped and doubled letters, accents, no wrong letter
spell.SetAutoCorrectOptions(correcting);
```

**Taking it back.** Every correction is an undo step of its own: Ctrl+Z right
after it brings back the word as typed, and that word is not corrected again
until the program ends (`RejectAutoCorrection`, `ClearRejectedAutoCorrections`).
It stays marked until it is ignored or added to the dictionary.

### A space in the wrong place

The thumb is a letter too early or too late, comes down inside a word, or
misses. Once the second word is ended the two are corrected together:

| Typed | Becomes | |
|---|---|---|
| `mor eintelligent`, `morei ntelligent` | `more intelligent` | the space a letter too early, too late |
| `int he`, `lessp owerful` | `in the`, `less powerful` | also when one half, or both, happen to be words |
| `t he`, `recei ve` | `the`, `receive` | a space inside a word |
| `ofthe`, `alot` | `of the`, `a lot` | no space |
| `Walloons and`, `base don` | stays | right as it stands, or may be |
| `forhead` | stays, marked | *forehead* is as close as *for head* |

A dictionary alone cannot tell: *sand* is a word, and so is almost anything two
letters long. What was typed and what would stand there are weighed by how
common the words are, and replaced only when the repair is a thousand times
likelier, and clearly likelier than any other. Two words must become of one that
is no word itself, both of them common ones.

That takes a list of the most common words of the language, which 27
languages have: Bulgarian, Catalan, Croatian, Czech, Danish, Dutch, English,
Estonian, French, German, Greek, Hungarian, Italian, Latvian, Lithuanian,
Norwegian, Polish, Portuguese, Romanian, Russian, Slovak, Slovenian, Spanish,
Swedish, Turkish, Ukrainian and Vietnamese. In any other language only the
clearest case is put right: two halves that both are no words, and become words.

How well it does, on web text the lists were not made from: 80 to 90 % of the
moved spaces are put right (Danish and Hungarian over 70 %, Estonian 50 %), 60
to 90 % of the words with a space inside, and up to 25 % of the missing spaces -
most pairs are too rare to be sure, and those stay marked. Of 100 000 words, two to
twenty places are changed, most of them slips the author left.

- The first half has often been corrected by itself by the time the second is
  there: `importantn` is `important` when `ews` follows. It is remembered as it
  was typed, so both become `important news`.
- Half a word may also look like the end of the one before it: `for th` becomes
  `forth`, and with the `e` that follows `for the`. `error` then covers what
  stands there, `forth e`.
- One undo step takes both words back, and neither is touched again.
- The words of the user - added, ignored, in the replacement list - stay as they
  are. So do two English words in a text of another language ("such as").
- Digits, hyphens, a comma or a line break between the two: nothing is done.
- `correctSpaces = false` in `SpellAutoCorrectOptions` switches all of it off.

The menu of a misspelled word offers these as well, whether or not correcting is
on: *more intelligent* is the first entry at `mor` and at `eintelligent`, and
replaces both.

The lists are `UltraCanvas/core/SpellCheckCommonWords.cpp` (1.2 MB), written by
`scripts/generate_common_words.py` from any large text of the language. They have
5000 words each; a misplaced space is weighed by the first 3000, by the rules in
`UltraCanvas/core/SpellCheckSpacing.cpp`.

### The replacement list

Pairs of the user's own, for the same mechanism: `mfg` becomes *Mit freundlichen
Grüßen* at the space after it. They work wherever words are corrected as they are
typed, under the same switch, and before anything the dictionary says.

*Replacement List...* in the spelling menus opens the window they are kept in,
and *Add to Replacement List...* below the suggestions of a misspelled word opens
it with that word filled in. An application with a menu of its own takes
`BuildReplacementListMenuItem()`, or opens the window:

<!-- doc-check: UltraCanvasWindowBase* window; -->
```cpp
#include "UltraCanvasSpellCheckDialogs.h"

ShowSpellReplacementsDialog(window);                       // the list
ShowSpellReplacementsDialog(window, "wich", "which");      // with a pair to add filled in

UltraCanvasSpellChecker::Instance().SetReplacement("mfg", "Mit freundlichen Grüßen");
std::string text = UltraCanvasSpellChecker::Instance().GetReplacement("mfg");
UltraCanvasSpellChecker::Instance().RemoveReplacement("mfg");
```

- What is typed is one word without white space; it may hold digits and signs
  (`co2`, `(c)`). The replacement is one line of any text.
- A pair in lower case also answers a capital at the start of a sentence, which
  the replacement then gets: `btw` / *by the way* turns `Btw` into *By the way*.
  `MFG` is another word. A pair with capitals of its own (`USt`) is matched as it
  is written.
- It applies in a text of another language than the dictionary's too, but not
  where the check is told to skip (`shouldSkipRange`: code), nor in the middle of
  something longer (`info@mfg`).
- A replacement that ends in its own word (`gmbh` / *Muster gmbh*) is made once,
  not again at the next comma, and the words of a replacement are never
  "corrected" by the dictionary.
- Undo gives back what was typed, which is then left alone until the program ends
  or the pair is changed.

One list serves every application of the user's: `ReplacementList.txt` beside
the user dictionary, a pair a line with a tab between, saved at each change and
read again before it, so two open applications do not undo each other's changes.
An application that is already running reads another's change when it opens the
list's window or changes the list itself, else at its next start.
`SetReplacementListPath()` gives an application a list of its own.

### In an element of your own

The dictionary takes a while to work out its suggestions, so the word is looked
up on the worker thread, ahead of any check, and the answer comes back while the
user types on. Call `QueueAutoCorrection()` after each typed character; it finds
out itself whether that character ended a word (`FindWordToCorrect()`), and
answers for the replacement list as well:

<!-- doc-check: struct NoteField : std::enable_shared_from_this<NoteField> { uint64_t spellContext = 1; std::string text; SpellCheckOptions options; void ReplaceRange(size_t startByte, size_t byteLength, const std::string& with); void AfterTyping(size_t caretByte); }; -->
```cpp
void NoteField::AfterTyping(size_t caretByte) {
    std::weak_ptr<NoteField> weak = weak_from_this();
    UltraCanvasSpellChecker::Instance().QueueAutoCorrection(
        spellContext, text, caretByte, options,
        [weak](const SpellAutoCorrection& found) {
            // The worker thread: do nothing here but hand it over.
            UltraCanvasApplication::GetInstance()->PostToUIThread([weak, found]() {
                auto field = weak.lock();
                if (!field) return;
                SpellError word = found.error;
                // The text went on meanwhile; false when the word was changed.
                if (!SpellCheckText::RelocateError(word, found.text, field->text)) return;
                field->ReplaceRange(word.startByte, word.byteLength, found.correction);
            });
        });
}
```

Replace the word as an undo step of its own that leaves the caret where it is,
and call `RejectAutoCorrection(found.error.word)` when that step is undone. The
"word" may be two with a space between them.

## Choosing a correction by keyboard

**F7** opens the menu a right-click on a misspelled word opens, with the first
suggestion highlighted: the arrow keys choose another, Enter takes it, Escape
leaves the word as it is. The mouse is not needed, the caret stays where it was,
and the menu opens below the word or above it, never over it. The word is the one
the caret is in or behind; else the last one before the caret - usually the one
just typed; else the first one after it. F7 again goes back to the one before.

The context-menu key, and Shift+F10 on a keyboard without one, open the context
menu at the caret, which begins with the suggestions when the caret is at a
misspelled word.

Both work in `UltraCanvasTextArea`, `UltraCanvasRichTextEdit` and
`UltraCanvasSpreadsheet` while their spell check is on, also with the
application's own menu (`onContextMenu`); F7 also in a one-line
`UltraCanvasTextInput`. The key is one setting for all:

```cpp
SpellSuggestionShortcut shortcut;          // F7
shortcut.key = UCKeys::Period;
shortcut.ctrl = true;                      // Ctrl+. as in many code editors
spell.SetSuggestionShortcut(shortcut);     // key = UCKeys::Unknown: no key at all

// Named in a menu of the application's own, which opens it as well:
MenuItemData entry = MenuItemData::ActionWithShortcut(
    "Spelling Suggestions", spell.GetSuggestionShortcut().ToText(),
    [this]() { textArea->OpenSpellSuggestions(); });
```

An element of your own asks `IsSuggestionShortcut(event)`, picks the word with
`SpellCheckText::FindErrorNearCaret()` and `FindPreviousError()`, opens its menu
and calls `UltraCanvasMenu::HighlightFirstItemOf(window, word)`; see
[Opened by a key](UltraCanvasMenuExamples.md#opened-by-a-key).

## Threading model

```
Edit lands
    ↓
QueueCheckText(contextId, text)     ← render thread, returns immediately
    ↓                                  (a pending job for the same element is
    ↓                                   replaced, so typing builds no backlog)
Worker thread: CheckText()          ← backend locked PER WORD, never per document
    ↓
completedResults[contextId]  →  context notifier fires
    ↓
TryTakeResult(contextId, result)    ← render thread, while drawing
    ↓
Store errors, redraw
```

Stale results are discarded automatically: the worker compares its `jobId`
against the newest job for that context before publishing, so a slow check that
finishes after a newer edit is dropped rather than painting marks at old
positions.

### What a backend must survive

Because the UI thread manages the language and the worker thread runs the
checks, **every backend is entered from two threads**. On Windows that is not
just a locking question: COM objects belong to the apartment of the thread that
created them, and UltraCanvas calls `OleInitialize` on the UI thread, so
anything created there is single-threaded-apartment bound. The Windows backend
therefore keeps its `ISpellCheckerFactory` and `ISpellChecker` **per thread**,
created in that thread's own apartment and released when it exits; only the
selected language is shared, with a generation counter telling each thread when
its checker is stale.

Sharing one checker across the two threads is the failure this design exists to
prevent: the cross-apartment call fails, `IsWordCorrect()` answers "correct" to
every word, and the application shows a spell checker whose menus all work and
whose documents are never marked.

### Diagnosing "nothing is marked"

`debugOutput` (see `UltraCanvasDebug.h`; set `ULTRACANVAS_DEBUG_LOG=1` or a file
path in any build) carries two lines that separate the possible causes:

```
UltraCanvasSpellChecker: backend Windows ISpellChecker, dictionaries: 41, language: 'de-DE'
TextArea: spell check of 4821 bytes returned 7 error(s), language 'de-DE'
```

An empty `language` means no dictionary is loaded and every word will look
correct. `0 error(s)` on text that clearly has typos means the backend answered
"correct" to everything - a dictionary that failed to load, or a backend being
used from the wrong thread.

Because results are drained while rendering, a check that finishes *after* the
edit's repaint would otherwise sit undelivered. `SetContextNotifier()` closes
that gap — it fires on the worker thread once a result is published so the
caller can ask for a frame. `UltraCanvasTextArea` registers one automatically.

> **`SpellCheckOptions::shouldSkipRange` runs on the worker thread.** It must
> not touch state the render thread mutates. Capture an immutable snapshot when
> the options are built.

```cpp
SpellCheckOptions options;
options.shouldSkipRange = [snapshot](size_t startByte, size_t byteLength) -> bool {
    return snapshot->IsInsideCodeOrLinkOrMath(startByte, byteLength);
};
```

## Types

| Type | Description |
|---|---|
| `SpellCheckMode` | `Disabled`, `AsYouType`, `OnDemand`. No `None` — X11 defines it as a macro |
| `SpellErrorKind` | `Misspelled`, `RepeatedWord`, `Capitalization` |
| `SpellErrorMarkStyle` | `WavyUnderline`, `DottedUnderline`, `SolidUnderline`, `Highlight` |
| `SpellError` | One flagged word: byte, codepoint **and** line/column offsets, plus `word`, `kind`, `suggestions`, and the words that stand a single space before and behind it: `wordBefore`, `wordAfter` |
| `SpellCheckOptions` | Skip rules, suggestion policy, and the `shouldSkipRange` veto hook |
| `SpellCheckResult` | Async result: `contextId`, `jobId`, `languageCode`, `errors`, `checkedWordCount`, `misspelledCount`, and `suggestedLanguage` when automatic detection found a better dictionary |
| `SpellLanguageDetectionOptions` | Automatic language detection: `enabled` (off by default), `triggerErrorRate` (0.70), `acceptErrorRate` (0.15), `minimumWords`, `maximumSampleWords` |
| `SpellLanguageGuess` | What `DetectLanguage()` found: `languageCode`, `errorRate`, `sampledWords` |
| `SpellCheckStyle` | Mark style, colours, wave geometry, stroke width |
| `SpellAutoCorrectOptions` | Correcting as you type: `enabled` (off by default), `minimumWordLength` (3), `maximumDistance` (1.0), `correctSpaces` (on) |
| `SpellAutoCorrection` | What `QueueAutoCorrection()` hands back: `contextId`, `text`, `error` (the word as typed; two with the space between them when that was in the wrong place), `correction` |
| `SpellSuggestionShortcut` | The key that opens the suggestions: `key` (F7), `ctrl`, `shift`, `alt`, `meta`; `Matches(event)`, `ToText()` |
| `SpellReplacement` | A pair of the replacement list: `typed`, `replacement` |
| `SpellMenuOptions` | Labels and section toggles for `BuildSpellCheckMenu()` |
| `SpellingMenuTarget` | What `BuildSpellingMenuItems()` is about: `isChecking`, `check(on)`, `onSettingsChange()` |
| `SpellLanguageInfo` | Dictionary descriptor: `code`, `displayName`, `nativeName`, `isAvailable` |
| `SpellCheckText::WordSpan` | Tokenizer output: byte/char/line/column position of one candidate word |

### Skip rules

Defaults in `SpellCheckOptions`, all individually switchable:

| Option | Default | Skips |
|---|---|---|
| `skipWordsWithDigits` | `true` | `abc123`, `H2O` |
| `skipUpperCaseWords` | `true` | `HTTP`, `UTF` |
| `skipMixedCaseWords` | `true` | `camelCase` — but not `Berlin` |
| `skipUrlsAndEmails` | `true` | `http://…`, `name@host` |
| `skipWordsWithUnderscore` | `true` | `snake_case` |
| `detectRepeatedWords` | `true` | *reports* `the the` |
| `minimumWordLength` | `2` | single letters are never flagged |

## API summary

### Lifecycle
```cpp
static UltraCanvasSpellChecker& Instance();
bool Initialize();
bool MakeReady();                 // Initialize, a dictionary found, checking as typed on
void Shutdown();
bool IsInitialized() const;
void SetBackend(std::unique_ptr<ISpellCheckBackend> backend);
std::string GetBackendName() const;
```

### Language
```cpp
std::vector<SpellLanguageInfo> GetAvailableLanguages() const;
bool SetLanguage(const std::string& languageCode);
std::string GetLanguage() const;
SpellLanguageInfo GetLanguageInfo(const std::string& languageCode) const;
std::string DetectPreferredLanguage() const;
void SetPreferredLanguage(const std::string& languageCode);   // before Initialize
std::string ResolveAvailableLanguageCode(const std::string& requested) const;
```

Language codes are matched case-insensitively and with `-` and `_` treated as
the same separator, so a code saved on one machine selects the right dictionary
on another: enchant enumerates `en_US`, Windows and macOS enumerate `en-US`, and
the POSIX variables add a charset (`en_US.UTF-8`) on top. `SetLanguage()` runs
its argument through `ResolveAvailableLanguageCode()` first and reports the
resolved spelling through `onSpellLanguageChange`, so what a host stores in its
settings is what the backend enumerated.

`DetectPreferredLanguage()` asks, in order: the desktop's languages, best
first, from [`UltraCanvasSystemLanguage.md`](UltraCanvasSystemLanguage.md)
(the POSIX variables as gettext reads them, then the platform's own list -
Windows' preferred UI languages and default locale, macOS's Language &
Region); then the backend's `GetPreferredLanguageHint()` as a tie-breaker;
for each, the same base language with any region; then the first available
dictionary.

An application that remembers the dictionary says so with
`SetPreferredLanguage()`. It starts nothing, so it can be said while spelling is
turned off: whatever turns it on later - a menu, a toolbar button - starts in
that language, where there is a dictionary for it.

### Automatic language detection
```cpp
SpellLanguageGuess DetectLanguage(const std::string& text,
                                  const SpellCheckOptions& options = SpellCheckOptions(),
                                  int maximumSampleWords = 300) const;
void SetLanguageDetectionOptions(const SpellLanguageDetectionOptions& options);
SpellLanguageDetectionOptions GetLanguageDetectionOptions() const;
```

When most words of a text are flagged, it is almost certainly written in
another language than the dictionary in use. `DetectLanguage()` checks a sample
of the text's checkable words (the same ones `CheckText()` would look up,
spread over the whole text) against each installed language and returns the
one that flags the fewest. One dictionary is tried per base language, so
`en-US` and `en-GB` are not both loaded; the current language is tried first
and keeps a tie. The active language is left as it was. It loads every
candidate dictionary, so it is slow: call it off the UI thread.

With `SpellLanguageDetectionOptions::enabled`, the worker does this by itself:
a check that flags more than `triggerErrorRate` (70%) of at least
`minimumWords` checked words runs a detection, and when another dictionary
flags fewer than `acceptErrorRate` (15%) of the sample, the result carries it
as `suggestedLanguage`. The service never switches on its own - the language
is shared by every element - so the host decides:

```cpp
SpellLanguageDetectionOptions detection = UltraCanvasSpellChecker::Instance().GetLanguageDetectionOptions();
detection.enabled = true;
UltraCanvasSpellChecker::Instance().SetLanguageDetectionOptions(detection);

textArea->onSpellLanguageSuggested = [](const std::string& languageCode) {
    UltraCanvasSpellChecker::Instance().SetLanguage(languageCode);
};
```

A detection is not repeated at every keystroke: per element, its finding is
remembered until the text has grown by half or the language changes. One that
found no language while the last word was still being typed is repeated as soon
as that word is whole, because half a word is in no dictionary. Switch
only for the element the user is working in - two open documents in two
languages would otherwise take turns switching the shared dictionary back and
forth. UltraTexter acts only on the active tab.

### Mode and style
```cpp
void SetMode(SpellCheckMode mode);
SpellCheckMode GetMode() const;
bool IsEnabled() const;
void SetStyle(const SpellCheckStyle& style);
SpellCheckStyle GetStyle() const;         // by value - see above
```

### Checking
```cpp
bool IsCorrect(const std::string& word) const;
std::vector<std::string> GetSuggestions(const std::string& word, int maxCount = 8) const;   // closest first
std::vector<SpellError> CheckText(const std::string& text,
                                  const SpellCheckOptions& options = SpellCheckOptions()) const;

uint64_t QueueCheckText(uint64_t contextId, const std::string& text,
                        const SpellCheckOptions& options = SpellCheckOptions());
bool TryTakeResult(uint64_t contextId, SpellCheckResult& outResult);
void CancelContext(uint64_t contextId);
void SetContextNotifier(uint64_t contextId, std::function<void()> notifier);
bool HasPendingWork() const;
```

### Correcting and the suggestion key
```cpp
void SetAutoCorrectOptions(const SpellAutoCorrectOptions& options);
SpellAutoCorrectOptions GetAutoCorrectOptions() const;
void SetAutoCorrectEnabled(bool enabled);
bool IsAutoCorrectEnabled() const;            // switched on, and the checker is running
std::string GetAutoCorrection(const std::string& word) const;   // synchronous, slow
bool QueueAutoCorrection(uint64_t contextId, const std::string& text, size_t caretByte,
                         const SpellCheckOptions& options,
                         std::function<void(const SpellAutoCorrection&)> onCorrection);
bool FindWordToCorrect(const std::string& text, size_t caretByte, SpellCheckText::WordSpan& outWord) const;
void RejectAutoCorrection(const std::string& word, bool reject = true);
bool IsAutoCorrectionRejected(const std::string& word) const;
void ClearRejectedAutoCorrections();

void SetSuggestionShortcut(const SpellSuggestionShortcut& shortcut);
SpellSuggestionShortcut GetSuggestionShortcut() const;
bool IsSuggestionShortcut(const UCEvent& event) const;
```

### Replacement list
```cpp
bool SetReplacement(const std::string& typed, const std::string& replacement);   // saved at once
bool RemoveReplacement(const std::string& typed);
std::vector<SpellReplacement> GetReplacements() const;
std::string GetReplacement(const std::string& word) const;
static bool CanBeReplaced(const std::string& typed);
void SetReplacementListPath(const std::string& filePath);
std::string GetReplacementListPath() const;
bool LoadReplacementList();
bool SaveReplacementList() const;
```

### Dictionary
```cpp
bool AddToUserDictionary(const std::string& word);
bool RemoveFromUserDictionary(const std::string& word);
std::vector<std::string> GetUserDictionary() const;
void IgnoreWord(const std::string& word);     // session only
void ClearIgnoredWords();
bool IsWordIgnored(const std::string& word) const;
void RequestRecheck();
void SetUserDictionaryPath(const std::string& filePath);
std::string GetUserDictionaryPath() const;
bool LoadUserDictionary();
bool SaveUserDictionary() const;
```

A backend owning a persistent user dictionary (macOS, Windows, enchant) stores
the word itself and the service keeps no second copy; otherwise the word goes
to the on-disk list, whose parent directory is created on demand.

### Menus
```cpp
static MenuItemData BuildSpellCheckMenu(const SpellMenuOptions& = SpellMenuOptions());
static std::vector<MenuItemData> BuildSpellCheckMenuItems(const SpellMenuOptions& = SpellMenuOptions());
static std::vector<MenuItemData> BuildLanguageMenuItems(
    bool useNativeNames = true,
    std::function<void(const std::string&)> onSelect = nullptr);
static std::vector<MenuItemData> BuildSpellingMenuItems(const SpellingMenuTarget& target);
static MenuItemData BuildReplacementListMenuItem();
static std::vector<MenuItemData> BuildSuggestionMenuItems(
    const SpellError& error,
    std::function<void(const std::string&)> onApply,
    std::function<void()> onRecheck = nullptr);
static std::vector<MenuItemData> BuildCorrectionMenuItems(
    const SpellError& error,
    std::function<void(const SpellError& replaced, const std::string& replacement)> onApply,
    std::function<void()> onRecheck = nullptr);
```

`BuildCorrectionMenuItems` is the one to use: it also offers what the word was
meant to be [together with its neighbour](#a-space-in-the-wrong-place), and so
tells `onApply` what to replace - `error`, or one that covers both words. The
elements build their menus with it. `BuildSuggestionMenuItems` keeps to the word.

### Text utilities — `namespace SpellCheckText`
```cpp
namespace SpellCheckText {
std::vector<WordSpan> TokenizeWords(const std::string& text);
size_t ByteOffsetToCharIndex(const std::string& text, size_t byteOffset);
size_t CharIndexToByteOffset(const std::string& text, size_t charIndex);
size_t CountCodepoints(const std::string& text);
bool ContainsDigit(const std::string& word);
bool IsAllUpperCase(const std::string& word);
bool IsMixedCase(const std::string& word);
bool LooksLikeUrlOrEmail(const std::string& word);
std::string ToLowerAscii(const std::string& word);
const SpellError* FindErrorAtByteOffset(const std::vector<SpellError>& errors, size_t byteOffset);
bool RebaseErrors(std::vector<SpellError>& errors, const std::string& before, const std::string& after);
bool RelocateError(SpellError& error, const std::string& before, const std::string& after);
const SpellError* FindErrorNearCaret(const std::vector<SpellError>& errors, size_t caretByte);
const SpellError* FindPreviousError(const std::vector<SpellError>& errors, size_t startByte);
bool FindCompletedWord(const std::string& text, size_t caretByte, WordSpan& outWord);
double CorrectionDistance(const std::string& typed, const std::string& correction);
void SortByCloseness(const std::string& typed, std::vector<std::string>& suggestions,
                     const std::string& languageCode = std::string());
}
```

`RebaseErrors()` moves errors found in `before` onto `after`, the same text
after one edit: the errors following the edit shift with it (byte, codepoint,
line and column), the ones it touched are removed, and one merely adjacent to
it stays unless the edit extended its word. A text element calls it on every
edit, so the marks below the caret stay put until the next result arrives
instead of blinking off and on at each keystroke. It returns `true` when an
error was removed.

### Rendering — `namespace SpellCheckRendering`
```cpp
namespace SpellCheckRendering {
void DrawSpellErrorMark(IRenderContext* ctx, const Rect2Df& wordRect,
                        const SpellCheckStyle& style,
                        SpellErrorKind kind = SpellErrorKind::Misspelled);
void DrawWavyUnderline(IRenderContext* ctx, float x, float y, float width,
                       const Color& color, float amplitude, float waveLength, float strokeWidth);
void DrawDottedUnderline(IRenderContext* ctx, float x, float y, float width,
                         const Color& color, float strokeWidth);
}
```

Any component that can produce a word rectangle can call these — they know
nothing about elements.

## Using it in a text element

`UltraCanvasTextArea` has it wired in already; see
[UltraCanvasTextAreaExamples.md](UltraCanvasTextAreaExamples.md#spell-checking).

```cpp
textArea->SetSpellCheckEnabled(true);
```

That is the whole integration: the element queues on every edit, drains and
draws while rendering, and offers suggestions on right-click. Between an edit
and the result for it, the marks it already has are carried across the edit
with `SpellCheckText::RebaseErrors()`; a result for an older job than the last
one queued is ignored. `UltraCanvasRichTextEdit` does the same, and so does the
one-line `UltraCanvasTextInput`, whose right-click menu has Cut, Copy and Paste
below the suggestions; see
[UltraCanvasTextInputExamples.md](UltraCanvasTextInputExamples.md#spell-checking).

### Taking over the right-click menu

An application that already shows a context menu in its editor does not want
the element's suggestion popup opening on top of it. Set
`onContextMenu` and build one menu with the suggestions spliced in:

```cpp
textArea->onContextMenu = [this](const UCEvent& event) -> bool {
    std::vector<MenuItemData> items;

    if (const SpellError* hit = textArea->GetSpellErrorAtPosition(event.pointer.x,
                                                                  event.pointer.y)) {
        // Copy it: applying a suggestion rebuilds the list `hit` points into.
        const SpellError error = *hit;
        for (MenuItemData& item : UltraCanvasSpellChecker::BuildCorrectionMenuItems(
                 error,
                 [this](const SpellError& replaced, const std::string& replacement) {
                     textArea->ApplySpellSuggestion(replaced, replacement);
                 })) {
            items.push_back(std::move(item));
        }
        items.push_back(MenuItemData::Separator());
    }

    items.push_back(MenuItemData::ActionWithShortcut("Cut", "Ctrl+X", [this]{ textArea->CutSelection(); }));
    // ... the rest of the application's edit commands ...

    // build and open the menu, then:
    return true;    // false falls through to the element's own popup
};
```

The hook runs before the built-in popup. The caret moves to the click once the
hook returns `true` — not before, or the hit test above would resolve against
the previous caret line's layout — so a `Paste` entry acts where the user
clicked. A click inside the selection keeps it, so `Cut` and `Copy` still act on
what is highlighted, and `HasSelection()` inside the hook already reflects that.

### Skipping regions the check should not see

`SpellCheckOptions::shouldSkipRange` takes byte ranges of the text being
checked, so its ranges have to be recomputed whenever the text changes.
`onPrepareSpellCheck` is called with the exact text about to be checked, on the
UI thread, and hands over a copy of the options for that one check:

```cpp
textArea->onPrepareSpellCheck = [](SpellCheckOptions& options, const std::string& text) {
    auto skip = std::make_shared<std::vector<TextByteSpan>>(ScanMarkdownNoSpellRanges(text));
    options.shouldSkipRange = [skip](size_t startByte, size_t byteLength) {
        return SpanCoversRange(*skip, startByte, byteLength);
    };
};
```

Capture the precomputed ranges by value: the predicate itself runs on the
worker thread and must not read anything the UI thread can change.

UltraTexter does exactly this for markdown documents — `TextByteSpan`,
`ScanMarkdownNoSpellRanges` and `SpanCoversRange` above are its own, from
`Apps/Texter/UltraCanvasMarkdownSpellRanges.h`, a scanner that covers fenced
and indented code, inline code spans, link and image targets, autolinks, inline
HTML, math and YAML front matter.

## Following the theme

`SpellCheckStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's mark style and metrics: danger
for a misspelling and its highlight, the accent for a repeated word. The
checker is shared and not an element, so nothing applies it by itself: a
host that follows the theme sets it from its own `ApplyTheme`.

```cpp
UltraCanvasSpellChecker::Instance().SetStyle(SpellCheckStyle::FromTheme(UltraCanvasTheme::Current(), UltraCanvasSpellChecker::Instance().GetStyle()));
```

## Testing

| Test | What it covers |
|---|---|
| `Tests/SpellCheckerTest.cpp` | Tokenizer, skip rules, the order of the suggestions, which words are corrected and which are not, a space in the wrong place, the replacement list and its file, the suggestion key, language names, dictionary, async queue, rebasing errors across an edit, language detection (against a word-list backend, so no dictionary is needed), shutdown. Framework-independent |
| `Tests/TextAreaSpellCheckTest.cpp` | The element: results reaching it, byte-offset → screen-rectangle mapping, applying a suggestion, words corrected while typing and taken back, the suggestions by keyboard. Needs a display; runs under Xvfb. `RichTextEditElementTest` (with the replacement list's window) and `SpreadsheetEntryWindowTest` do the same for those elements |
| `Tests/TextInputSpellCheckTest.cpp` | The one-line field: marks, the menu by mouse and by F7, words corrected while typing and taken back, and what is never checked - a password above all. Has a dictionary of its own; needs a display |
| `Tests/TexterMarkdownSpellRangesTest.cpp` | UltraTexter's markdown skip scanner: what counts as code, a link target, math or front matter. No dictionary or display needed |

Both skip rather than fail when no dictionary (or no display) is present.

```bash
cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build
./build/bin/SpellCheckerTest
xvfb-run -a ./build/bin/TextAreaSpellCheckTest
```

## See also

- [UltraCanvasTextAreaExamples.md](UltraCanvasTextAreaExamples.md) — the element integration
- [UltraCanvasTextInputExamples.md](UltraCanvasTextInputExamples.md#spell-checking) — in a one-line field
- [UltraCanvasMenu.md](UltraCanvasMenuExamples.md) — `MenuItemData`, radio groups, lambda-provided submenus
- [../Dependencies.md](../Dependencies.md) — installing hunspell / enchant and dictionaries
