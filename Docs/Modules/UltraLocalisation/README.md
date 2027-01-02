# UltraLocalisation — The Text of Every Application in the Person's Language

<!-- doc-check: int count = 3; int done = 1; std::vector<std::string> systemLanguages; -->

**Status:** Phases L1 to L3 of [`UltraCanvasLocalisationProposal.md`](../../UltraCanvas/UltraCanvasLocalisationProposal.md) implemented: the module, the three layers of catalogues, the override folder, the fallback walk, plurals, `Language.conf`, the language choice, the start-up wiring (L1); the English standard set and the sixteen base sets under `media/locale/en/`, the framework's own dialogs wrapped in `Tr`, and the three scripts with their CI check (L2); the drafting tool over UltraAI with its script, the first drafts of the standard and base sets in German, French, Spanish, Italian, Dutch, Portuguese, Japanese and Simplified Chinese, and the UOS-Settings Language page (L3); the localisation editor - every set in one grid, the merge operations, the two save paths, the compare column, the drafting button - as an element, a dialog, the UOS-Settings Translations page and a DemoApp page (L4, [`UltraCanvasLocalisationEditor.md`](../../UltraCanvas/UltraCanvasLocalisationEditor.md)). Numbers, dates, times and sizes as the person writes them, from the operating system's regional settings or the language's (L6, [below](#numbers-dates-times-and-sizes)); names in the order the language has them ([below](#the-order-of-names)). The applications (L5) follow.
**Version:** 1.6.0
**Author:** UltraCanvas Framework / ULTRA OS
**Last Modified:** 2026-12-29

`Tr("Save")` gives the translation of the English text written at the
site, in the language the person's desktop is set to, from three layers of
catalogues that the application's start-up loads for it. Nothing changes
in how an element stores text: `Tr` is a hash lookup when a label is
built, and the element keeps the string it is given.

- Header: `UltraCanvas/include/UltraLocalisation/UltraLocalisation.h`
- Implementation: `UltraCanvas/core/UltraLocalisation/UltraLocalisation.cpp`, `UltraLocalisationOrder.cpp`
- Build: the `uc-localisation` archive, absorbed whole into the shared core;
  linked by its public name `UltraLocalisation` (a headless engine links it
  alone, as it links UltraVault)
- Tests: `Tests/UltraLocalisationTest.cpp` (target `UltraLocalisationTest`, no display)
- Registry: `Masterfile_modules.md` §18
- Wired in: `UltraCanvasApplicationBase::Initialize` (the step "translation catalogues")

```cpp
std::string save = Tr("Save");                                    // "Speichern" on a German desktop
std::string open = TrC("button", "Open");                         // the "button|Open" entry: "Öffnen"
std::string files = TrN("{n} file", "{n} files", count);          // "3 Dateien": the language's plural rule
std::string mails = TrNC("mail", "{n} message", "{n} messages", count);   // the "mail|{n} message" entry: a plural with a context
std::string progress = TrF("Deleted {0} of {1}", done, count);    // "1 von 3 gelöscht"
LocalisedText why = TrBoth("cannot read {0}", path);              // why.english for the log, why.local for the window
```

`TrBoth` is for a library that reports a failure to both a person and a log.
A log, a bug report and a test compare the English text; the window shows the
person's. It gives a `LocalisedText` with the two, and takes one as an
argument, so a reason put into a sentence stays in its own language in each:

```cpp
LocalisedText full = TrBoth("the storage is full ({0})", "HTTP 507");
LocalisedText text = TrBoth("{0} - the server said \"{1}\"", full, reply);   // a plain string is the same in both
```

## Contents

- [The three layers](#the-three-layers)
- [The catalogue file](#the-catalogue-file)
- [The language](#the-language)
- [Numbers, dates, times and sizes](#numbers-dates-times-and-sizes)
- [The order of names](#the-order-of-names)
- [The catalogues and the scripts](#the-catalogues-and-the-scripts)
- [Drafting a language](#drafting-a-language)
- [Related](#related)

## The three layers

| Layer | File | Holds |
|---|---|---|
| The application's own set | `media/locale/<lang>/<App>.json` (`<App>` is the name given to `Initialize`) | what only this application says, and amendments of the layers below |
| The base sets of its kind | `media/locale/<lang>/base/<Base>.json` | the vocabulary of video editing, banking, shopping, ... (the proposal's Appendix B); the application names the ones it takes |
| The standard set | `media/locale/<lang>/Standard.json` | the framework's own dialogs and the words every application needs (Appendix A) |

A key is looked up in that order and the English itself is the answer
when no layer has it, so an untranslated string is always shown. A file
of the same name under `<settings>/locale/<lang>/` - the UltraCanvas
settings folder, `~/.config/UltraCanvas` on Linux - is read before the
shipped one for the same layer: that is where a translator drops a draft
and sees it on the next start, and where the editor will save on a
packaged build. A regional tag walks down, `zh-Hant-TW` → `zh-Hant` →
`zh`, and the more specific file wins per key. Chinese named by the country,
as Linux and Windows do it, is in that country's script: `zh_TW` is
`zh-Hant`, `zh-CN` is `zh-Hans`.

An application names its base sets in its catalogue's metadata, most
specific first, or in code when it has no catalogue yet; a plugin with
strings of its own adds a library set, looked up after the application's
and before the bases:

```json
{ "@language": "en", "@bases": ["Video", "Audio", "Image"], "Fade out the audio": "Fade out the audio" }
```

```cpp
UltraLocalisation::UseBaseSets({"Video", "Audio"});     // instead of the catalogue's "@bases"
UltraLocalisation::AddSet("UltraCanvasCharts");          // a library's own set
std::vector<std::string> bases = UltraLocalisation::BaseSets();
LocalisationOrigin origin = UltraLocalisation::OriginOf("Trim");   // Application, Library, Base, Standard or Source
```

## The catalogue file

One JSON object per language and set. Keys are the source text, with a
context prefix when there is one; values are the translation; a plural
entry is an object keyed by CLDR category; entries starting with `@` are
metadata. `LocalisationCatalogue` reads and writes it:

```json
{
  "@language": "de",
  "@name": "Deutsch",
  "@translated-by": "UltraAI draft 2026-11-02, reviewed by -",
  "Save": "Speichern",
  "button|Open": "Öffnen",
  "Deleted {0} of {1}": "{0} von {1} gelöscht",
  "{n} file": { "one": "{n} Datei", "other": "{n} Dateien" }
}
```

```cpp
LocalisationCatalogue catalogue;
std::string error;
bool ok = UltraLocalisation::ReadCatalogue("media/locale/de/Standard.json", catalogue, error);
std::string text = catalogue.Serialize();                          // pretty, metadata first, keys in order
bool parsed = LocalisationCatalogue::Parse(text, catalogue, error);
```

`TrN` picks the category from the count with the language's rule -
`UltraLocalisation::PluralCategory("ru", 22)` is `"few"` - from a table of
the CLDR rules for some forty languages (the one-form East Asian
languages, French's zero-as-singular, the Slavic three and four forms,
Arabic's six, Irish, Welsh, Maltese, Latvian, Lithuanian, Romanian,
Slovenian, Hebrew). A language with one form keeps a plain string entry.
Placeholders are `{0}`, `{1}`, ... and `{n}`; a translation may reorder
them or leave one out. `TrF` formats integers as digits and floating
point dot-decimal; the locale's own number and date formatting is phase
L6.

## The language

`Initialize` chooses the language in this order, first answer wins, and
loads it:

1. `UltraLocalisation::SetLanguageOverride` - what an application parsed
   from `--lang=de`.
2. The `ULTRACANVAS_LANG` environment variable, for a script or a CI
   screenshot.
3. `Language.conf` in the UltraCanvas settings folder (`language=de`;
   `language=system` or no file means the next step), which UOS-Settings
   will write; `LanguageSettings` reads and writes it, with the
   `translator=` line the editor puts into a catalogue's `@translated-by`.
4. The desktop's languages, best first
   ([`UltraCanvasSystemLanguage.md`](../../UltraCanvas/UltraCanvasSystemLanguage.md)):
   the first one a catalogue exists for, each walked down (`de-CH` finds
   `de`).
5. `en`, which needs no catalogue.

```cpp
UltraLocalisation::SetFolders("/usr/share/ultracanvas/media/locale/", "/home/erika/.config/UltraCanvas");
UltraLocalisation::Initialize("UltraMail", systemLanguages);         // what the application base does
std::string language = UltraLocalisation::CurrentLanguage();          // "de"
std::vector<std::string> available = UltraLocalisation::AvailableLanguages();   // {"de", "en", "fr", ...}
std::string name = UltraLocalisation::NativeName("de");               // "Deutsch", from the standard set's "@name"
std::string inMine = UltraLocalisation::LanguageName("de");             // "German", or "Alemán": for a list to choose from
int handler = UltraLocalisation::AddChangeHandler([](const std::string& now) { (void)now; });
UltraLocalisation::SetLanguage("fr");                                 // reloads, then every handler runs
UltraLocalisation::RemoveChangeHandler(handler);
LanguageSettings settings = LanguageSettings::Load("/home/erika/.config/UltraCanvas");
settings.language = "de";
settings.Save("/home/erika/.config/UltraCanvas");
```

A language change reaches applications started after it; a running one
that wants to follow rebuilds what it built from strings in a change
handler, as the proposal's §7 says, since elements store text, not keys.

## Numbers, dates, times and sizes

Text a person reads writes its numbers the way they do: `1.234,5` and
`28.11.2026` on a German desktop, `1,234.5` and `11/28/2026` on an American
one. The same header formats them:

```cpp
std::string amount = UltraLocalisation::FormatNumber(1234.5, 1);        // "1.234,5"
std::string count = UltraLocalisation::FormatInteger(1234567);           // "1.234.567"
std::string share = UltraLocalisation::FormatPercent(0.125);             // "12,5 %"
std::string size = UltraLocalisation::FormatFileSize(1536 * 1024);       // "1,5 MB"
std::string column = UltraLocalisation::FormatFileSize(1536 * 1024, 1);  // "1,5 MB" - always one place, for a column
std::time_t now = std::time(nullptr);
std::string day = UltraLocalisation::FormatDate(now);                                        // "28.11.2026"
std::string spelled = UltraLocalisation::FormatDate(now, UltraLocalisation::DateStyle::Full); // "Samstag, 28. November 2026"
std::string clock = UltraLocalisation::FormatTime(now);                                      // "14:05"
std::string stamp = UltraLocalisation::FormatDateTime(now);                                  // "28.11.2026 14:05"
double typed = 0.0;
bool ok = UltraLocalisation::ParseNumber("1,5", typed);                  // true, 1.5 - "1.5" too
std::string point = UltraLocalisation::DecimalSeparator();               // "," - what a numeric field inserts
```

**Where the formats come from.** `UltraLocalisation::CurrentFormats()` is a
`LocaleFormats` record - the separators, the grouping, the percent shape,
four date patterns, two time patterns, AM and PM - read from one of two
places, chosen by `Language.conf`'s `formats=` line (UOS-Settings, Language >
Formats; the `ULTRACANVAS_FORMATS=system|language` variable overrides it for
one start):

| `formats=` | The formats |
|---|---|
| `system` (the default) | The operating system's regional settings, read once: `GetLocaleInfoEx` on Windows (Region), `CFLocale` and `CFDateFormatter` on macOS and iOS (Language & Region), `nl_langinfo_l` over `LC_NUMERIC` and `LC_TIME` on Linux and the other POSIX systems, the browser's `Intl` on WebAssembly. A C or POSIX locale, and Android, state none: then the language's. |
| `language` | CLDR's for the interface language and its region (`de-CH` groups with `’`, `pt-PT` with a space, `es` and `pl` only from 10 000, `hi` in lakhs). |

`LanguageFormats("fr")` gives a language's whatever the setting, and
`SystemFormats()` the operating system's (`std::nullopt` where it states
none); `RefreshSystemFormats()` reads them again after a change, and
`OverrideSystemFormats` stands in for them in a test or a settings page's
preview.

**The names are the interface language's.** A date's shape comes from the
formats, its month and weekday names from the standard set in the language
the person chose - `month|`, `month-short|`, `month-of|` (the month as a date
says it: "28 listopada", "d’abril"), `weekday|` and `weekday-long|` - so a
German interface on a Swiss desktop reads `2026-11-28` or `28. November 2026`
as the person set it, never an English "November" from the C locale. The
patterns are Unicode TR35's (`d MMMM yyyy`, `h:mm a`); `FormatDatePattern`
formats a `std::tm` with any of them:

```cpp
UltraLocalisation::LocaleFormats formats = UltraLocalisation::CurrentFormats();
std::tm when{};
when.tm_year = 2026 - 1900;
when.tm_mon = 10;
when.tm_mday = 28;
std::string heading = UltraLocalisation::FormatDatePattern(when, "LLLL yyyy", formats);   // "November 2026"
```

A floating-point `TrF` argument takes the decimal separator too
(`TrF("{0} pt", 10.5)` is "10,5 pt"); an integer argument stays plain digits,
because a line number or a year is not grouped. **File formats are the
opposite case** and keep `FormatFloatClassic` / `TryParseFloat`:
`scripts/check_locale_numbers.py` reports one of these calls in a format
writer.

## The order of names

A list a person reads is sorted with `CompareText`, or with `CompareNatural`
where names have numbers in them - never with `<` or a comparison of
`std::tolower`: those take a name with an accent for one after Z.

```cpp
std::vector<std::string> names = {"Zoom", "Übersetzer", "Uhr", "Élan", "Editor"};
std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
    return UltraLocalisation::CompareText(a, b) < 0;
});                                                                          // Editor, Élan, Übersetzer, Uhr, Zoom
bool earlier = UltraLocalisation::CompareNatural("Part 2", "Part 10") < 0;    // true
int swedish = UltraLocalisation::CompareText("Ängel", "Zebra", "sv");         // > 0: ä is after z there
```

- **An accent is a small difference.** The letters decide; only of two names
  with the same letters is the plain one first (`resume`, `résumé`). Capitals
  make none: the result is 0, so a stable sort leaves such names as they were.
- **A language's own letters are where it has them**: å ä ö after z in Swedish
  and Finnish, æ ø å in Danish and Norwegian, ñ after n in Spanish, ą ć ł ... in
  Polish, č ř š ž in Czech, and those of Hungarian, Romanian, Turkish, Ukrainian,
  Vietnamese and Arabic. The language is the interface's, or the one given.
- **The same everywhere.** The order is the module's own, after Unicode's CLDR,
  and not the operating system's; plain ASCII names are in the order of their
  codes, small and capital letters alike.
- **An accent written as a character of its own** (`U` + `U+0308`, as macOS writes
  file names) is the same as the letter with it.

A filter or a search field asks `ContainsText`, with the text as it was typed -
never a lowered copy: `std::tolower` knows A to Z alone.

```cpp
bool hit = UltraLocalisation::ContainsText("Übersetzer", "über");      // true, and for "ÜBER"
bool plain = UltraLocalisation::ContainsText("Übersetzer", "uber");    // true: an accent may be left out
bool other = UltraLocalisation::ContainsText("Ubersetzer", "über");    // false: one that is typed has to be there
bool first = UltraLocalisation::StartsWithText("Übersetzer", "uber");  // true: the same, at the beginning
```

- **Capitals make no difference** in any script in use, in every language alike (the
  Turkish `İ` and `ı` are an `i` to it).
- **An accent may be left out**, for a keyboard that does not have it: `lodz` finds
  `Łódź`, `strasse` finds `Straße` and `aero` finds `Ærø`. The other way round it
  counts: `ß` does not find `ss`.
- **A letter with a key of its own is another letter**, also where Unicode writes it
  with a mark: й is not и, ї not і, が not か.
- The points of Hebrew and Arabic, which most texts leave out, are not looked at.

Not covered: pairs of letters that are one letter in an alphabet (Czech `ch`,
Hungarian `cs`, Danish `aa`), and a reading order for Chinese and Japanese
characters, which are in the order of their codes. A Turkish capital `I` is with
`i`, as in every other language. For a key a program looks up, whose order must
not change with the language, compare the bytes.

A sort on a worker thread takes the language once and passes it, so that a
language chosen meanwhile does not change the order under it. The letters'
table, `UltraLocalisationLetters.h`, is written by
`scripts/generate_text_order_letters.py`; the test is `Tests/TextOrderTest.cpp`.

## The catalogues and the scripts

`media/locale/en/Standard.json` is the English standard set: the
framework's own strings, collected from the `Tr` sites in
`UltraCanvas/`, and the application vocabulary of the proposal's
Appendix A, curated by hand. `media/locale/en/base/<Base>.json` are the
sixteen base sets of Appendix B: Computer, Web, Audio, Image, Video, Text,
Spreadsheet, Presentation, Planning, CAD, Banking, Games, Shopping,
Fashion, Communication and Security. An English file's value is its key;
a translation (`de/Standard.json`, `de/base/Video.json`) is the same file
with the values in its language.

| Script | Does |
|---|---|
| `scripts/extract_ui_strings.py` | rewrites the English catalogues from the sources: adds the framework's `Tr` keys to `Standard.json` (never removes one, so the vocabulary stays), with the texts a program shows through `Tr` but keeps in a data file (`DATA_TEXTS`: the descriptions of UltraAI's built-in models), and rewrites each application's `en/<Name>.json` from its sites, keeping its metadata and listing what it inherits under `@inherited`; `--check` is the CI sync test |
| `scripts/check_locale_catalogues.py` | the CI gate (`source-checks.yml`): every translation parses, has no stale key, keeps the source's placeholders, has the plural forms its language needs, repeats no entry of a set below it, names only base sets that exist; every language translates every entry of the English standard set (a regional variant counts its parent's); and the English files are in sync. Findings that predate it are in `scripts/locale_catalogues_baseline.txt` |
| `scripts/tests/test_extract_ui_strings.py` | the extractor's reading rules, held without a checkout: a literal's escapes (`\xHH` a byte of the UTF-8 text, `\uXXXX` a code point), comments stripped without a `"/*"` in a string swallowing the code after it, a call's literal arguments (continued literals joined, a variable stopping the list), the sites a file yields - `python3 -m unittest discover -s scripts/tests`, run by `source-checks.yml` |
| `scripts/wrap_ui_strings.py` | the migration tool: wraps the literal in the text-taking parameter of every known entry point in `Tr(...)` and writes the file (or, with `--diff`, prints the change) for a person to review; a sentence built from pieces is rewritten as `TrF` by hand |

## Drafting a language

`ultralocalisation-draft` (`Apps/UltraLocalisationDraft`, built when the
UltraAI module is) reads an English source catalogue, translates every
entry the target lacks through UltraAI's translator - any text-LLM
provider the person has configured, or a translation provider - and
writes the target marked `"@translated-by": "UltraAI draft <date> ...,
reviewed by -"` until a person changes it. A context key sends its text
alone; a plural entry sends its singular for the `one` form and its
plural for every other form the language's rule needs; a translation
that lost a placeholder is left untranslated and reported, so the
catalogue check never sees it. `scripts/translate_catalogue.py` runs the
tool over a language's sets - the standard set first, then the base
sets, then the applications' - with a one-line context per set:

```
python3 scripts/translate_catalogue.py de fr --provider anthropic --api-key-env ANTHROPIC_API_KEY
python3 scripts/translate_catalogue.py ja --sets Standard base/Video --dry-run
```

The editor's drafting button (`UltraCanvasLocalisationEditor::SetDrafter`, L4) is this same step, through a drafter the host wires to UltraAI. The first drafts of
the standard and base sets ship in thirty languages - `de`, `fr`, `es`,
`it`, `nl`, `pt`, `ja`, `zh-Hans`, and since 2026-11-03 `ru`, `uk`, `pl`,
`cs`, `sv`, `da`, `nb`, `fi`, `tr`, `el`, `ko`, `zh-Hant`, `ar`, `he`,
`hu`, `ro`, `hi`, `id`, `vi`, `th`, `ca` and `pt-BR` - each file marked
as a machine draft in `@translated-by` until reviewed; the UOS-Settings
Language page lists a language as soon as its `Standard.json` is there.
`pt-BR` is a regional variant: it holds only the entries whose Brazilian
wording differs, and everything else comes from `pt` through the
fallback walk.

The framework's own dialogs - the modal dialogs' buttons and titles, the
file dialog, the filer widget's menus and messages, the colour, date,
time and new-document dialogs, the progress dialog, the spell-check
menu, the media viewer - are wrapped, so they show in the person's
language as soon as a translation of `Standard.json` exists. The date
picker's weekday and month names are the standard set's context entries
(`"weekday|Mo"`, `"month|May"`, `"month-short|May"`), re-read when the
language changes while a picker is open, and they are what phase L6's
date formatting will take the names from: the platform gives a date's
shape, the chosen language its words.

## Related

- DemoApp, *ULTRA OS modules > Localisation* (`Apps/DemoApp/UltraCanvasLocalisationExamples.cpp`) - the four calls live in a picked language, with the layer that answered each, and the catalogue files of the three layers; *Widgets > Localisation Editor* is the editor over the sets
- [`UltraCanvasLocalisationProposal.md`](../../UltraCanvas/UltraCanvasLocalisationProposal.md) - the design, the standard set (Appendix A) and the base sets (Appendix B)
- [`UltraCanvasSystemLanguage.md`](../../UltraCanvas/UltraCanvasSystemLanguage.md) - the desktop's languages
- [`UltraCanvasEmojiSettings.md`](../../UltraCanvas/UltraCanvasEmojiSettings.md) - the shared-setting pattern `Language.conf` follows
