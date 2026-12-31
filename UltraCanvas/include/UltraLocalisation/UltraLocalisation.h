// include/UltraLocalisation/UltraLocalisation.h
// UltraLocalisation - the text of every UltraCanvas application in the
// person's language. Tr("Save") gives the translation of the English text
// written at the site, from three layers of catalogues:
//
//   the application's own set        media/locale/<lang>/<App>.json
//   the base sets of its kind        media/locale/<lang>/base/Video.json ...
//   the standard set, every app's    media/locale/<lang>/Standard.json
//
// looked up in that order, the English itself when none has it, so an
// untranslated string is always shown, never empty. A file of the same
// name under <settings>/locale/<lang>/ - the UltraCanvas settings folder,
// where a translator drops a draft and the editor saves on a packaged
// build - is read before the shipped one. A regional tag walks down
// ("zh-Hant-TW" -> "zh-Hant" -> "zh") and the more specific file wins per
// key. The design is Docs/UltraCanvas/UltraCanvasLocalisationProposal.md;
// this is its phase L1.
//
// UI-free and self-contained (the vendored JSON engine and the header-only
// path helpers, nothing of the core), so a headless engine links it as it
// links UltraVault, and the shared core absorbs it whole so an application
// and its plugins share one loaded set. The folders and the desktop's
// languages are handed in - SetFolders, Initialize - because the module
// knows neither the resources dir nor the settings folder; the application
// base passes them in Initialize(), a test passes a temporary folder.
//
// Keys are the English text, with an optional context: TrC("button",
// "Open") is the entry "button|Open". Plurals are TrN(singular, plural,
// count), one entry keyed on the singular whose translation is an object
// of CLDR categories ("one", "few", "many", "other"); "{n}" in it is the
// count. Placeholders are "{0}", "{1}", ... filled by TrF.
//
// doc-check: int count = 3; int done = 1;
// doc-check: example
//   std::string save = UltraCanvas::Tr("Save");                                      // "Speichern"
//   std::string open = UltraCanvas::TrC("button", "Open");                           // the "button|Open" entry
//   std::string files = UltraCanvas::TrN("{n} file", "{n} files", count);            // "3 Dateien"
//   std::string progress = UltraCanvas::TrF("Deleted {0} of {1}", done, count);      // "1 von 3 gelöscht"
//   std::string language = UltraCanvas::UltraLocalisation::CurrentLanguage();        // "de"
//
// Version: 1.7.0 - LanguageName: a language's name in the person's language
// Version: 1.6.0 - ContainsText, StartsWithText: a list's filter
// Version: 1.5.0 - CompareText, CompareNatural: the order of names in the person's language
// Version: 1.4.0 - TrBoth, LocalisedText: a message in English for the log and in the person's
//                  language for the screen
// Version: 1.3.0 - TrNC: a plural text with a context
// Version: 1.2.0 - LocaleFormats from the operating system (Windows, macOS, POSIX, the browser) or CLDR's
//                  for the language (FormatSource, Language.conf's formats=); FormatInteger, FormatPercent,
//                  FormatFileSize, FormatDate, FormatTime, FormatDateTime, FormatDatePattern
// Version: 1.1.0 - DecimalSeparator, GroupSeparator, FormatNumber, ParseNumber: numbers as the language
//                  writes them (CLDR's symbols); TrF's floating point argument with the language's
//                  decimal separator
// Version: 1.0.0 - phase L1: the three layers, the fallback walk, plurals, Language.conf
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include <functional>
#include <map>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace UltraCanvas {

    // ===== THE CALLS AT THE SITE =====

    // The text for `source` in the current language; `source` itself when no
    // set has it.
    std::string Tr(std::string_view source);

    // The same, disambiguated: "button|Open" and "state|Open" are two entries.
    std::string TrC(std::string_view context, std::string_view source);

    // Singular or plural by `count`, "{n}" replaced by the count. The entry
    // is keyed on `singular`; a language with more forms than two lists them
    // under the CLDR category names. Untranslated, the English singular for
    // 1 and the plural otherwise.
    std::string TrN(std::string_view singular, std::string_view plural, long long count);

    // TrN, disambiguated like TrC: the entry is keyed on "context|singular",
    // so mail's "{n} message" and a chat's are two entries.
    std::string TrNC(std::string_view context, std::string_view singular, std::string_view plural,
                     long long count);

    namespace LocalisationDetail {
        std::string Substitute(std::string_view text, const std::vector<std::string>& args);
        // The text an argument becomes: strings as they are, integers as
        // digits, floating point with the language's decimal separator and
        // the trailing zeros dropped (UltraLocalisation::FormatNumber, not
        // grouped).
        std::string ArgText(std::string_view value);
        inline std::string ArgText(const std::string& value) { return value; }
        inline std::string ArgText(const char* value) { return value ? std::string(value) : std::string(); }
        std::string ArgText(long long value);
        std::string ArgText(unsigned long long value);
        std::string ArgText(double value);
        inline std::string ArgText(bool value) { return value ? "true" : "false"; }
        template <typename T>
        std::string ArgTextOf(const T& value) {
            if constexpr (std::is_same_v<T, bool>) return ArgText(static_cast<bool>(value));
            else if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) return ArgText(static_cast<long long>(value));
            else if constexpr (std::is_integral_v<T>) return ArgText(static_cast<unsigned long long>(value));
            else if constexpr (std::is_floating_point_v<T>) return ArgText(static_cast<double>(value));
            else return ArgText(value);
        }
    }

    // Tr with "{0}", "{1}", ... replaced by the arguments in order. A
    // translation may use them in any order, or leave one out.
    template <typename... Args>
    std::string TrF(std::string_view source, const Args&... args) {
        return LocalisationDetail::Substitute(Tr(source), {LocalisationDetail::ArgTextOf(args)...});
    }

    // A message twice: in English, for what outlives the screen - a log, a
    // bug report, code and tests that compare it - and in the person's
    // language, for the screen. What is no text of ours (a file name, a
    // server's own words) converts as it is and reads the same in both.
    struct LocalisedText {
        std::string english;
        std::string local;

        LocalisedText() = default;
        LocalisedText(const std::string& text) : english(text), local(text) {}
        LocalisedText(const char* text) : LocalisedText(std::string(text ? text : "")) {}
        LocalisedText(std::string englishText, std::string localText)
                : english(std::move(englishText)), local(std::move(localText)) {}
    };

    namespace LocalisationDetail {
        template <typename T>
        std::string EnglishArg(const T& value) {
            if constexpr (std::is_same_v<T, LocalisedText>) return value.english;
            else return ArgTextOf(value);
        }
        template <typename T>
        std::string LocalArg(const T& value) {
            if constexpr (std::is_same_v<T, LocalisedText>) return value.local;
            else return ArgTextOf(value);
        }
    }

    // TrF, keeping the English beside the translation. An argument may be a
    // LocalisedText itself, and goes into each in its own language:
    //   const LocalisedText what = TrBoth("upload {0}", path);
    //   TrBoth("{0}: cannot write {1}", what, file)
    template <typename... Args>
    LocalisedText TrBoth(std::string_view source, const Args&... args) {
        return LocalisedText(LocalisationDetail::Substitute(source, {LocalisationDetail::EnglishArg(args)...}),
                             LocalisationDetail::Substitute(Tr(source), {LocalisationDetail::LocalArg(args)...}));
    }

    // ===== THE CATALOGUE FILE =====

    // Which layer answered a key - for the editor's marking and for a
    // start-up report of what an application still shows in English.
    enum class LocalisationOrigin { Application, Library, Base, Standard, Source };

    // One catalogue file: the entries of one set in one language. Keys are
    // the source text (with its context prefix); a plural entry's forms are
    // keyed by CLDR category. Metadata keys start with '@'.
    struct LocalisationCatalogue {
        std::string language;                              // "@language"
        std::string nativeName;                            // "@name": "Deutsch"
        std::string sourceLanguage;                        // "@source-language": "de" for a program written in German
        std::string translatedBy;                          // "@translated-by"
        std::vector<std::string> bases;                    // "@bases": the base sets an application takes, most specific first
        std::vector<std::string> inherited;                // "@inherited": keys a set below has, listed by the extraction
        std::map<std::string, std::string> entries;        // key -> translation
        std::map<std::string, std::map<std::string, std::string>> plurals;   // key -> category -> form

        // The file's text and back. Parse keeps what it does not know out
        // and says why in `error` when the text is not a JSON object.
        static bool Parse(const std::string& text, LocalisationCatalogue& out, std::string& error);
        std::string Serialize() const;   // pretty, keys in order, metadata first
        bool Empty() const { return entries.empty() && plurals.empty(); }
    };

    // ===== THE LANGUAGE SETTING =====

    // Language.conf in the UltraCanvas settings folder, shared by every
    // application and written by UOS-Settings: one language for all, and
    // the translator's name the editor writes into a catalogue.
    struct LanguageSettings {
        std::string language = "system";   // "system", or a tag: "de", "pt-BR"
        std::string translator;            // for "@translated-by"
        std::string formats = "system";    // numbers, dates and times: "system" (the regional settings) or "language"

        bool operator==(const LanguageSettings&) const = default;
        static LanguageSettings Parse(const std::string& text);
        std::string Serialize() const;
        // <settingsFolder>/Language.conf; empty when the folder is empty.
        static std::string FilePath(const std::string& settingsFolder);
        // A missing or unreadable file is the defaults.
        static LanguageSettings Load(const std::string& settingsFolder);
        // Written beside the file and renamed over it.
        bool Save(const std::string& settingsFolder) const;
    };

    // ===== THE MODULE =====

    class UltraLocalisation {
    public:
        // Where the catalogues are: the shipped tree (GetResourcesDir() +
        // "media/locale/" in an application) and the UltraCanvas settings
        // folder, whose locale/ holds the overrides and which holds
        // Language.conf. UTF-8, with or without a trailing separator; either
        // may be empty.
        static void SetFolders(const std::string& shippedLocaleDir, const std::string& settingsFolder);
        static std::string ShippedFolder();
        static std::string SettingsFolder();

        // A language given on the command line (--lang=de), which beats
        // everything; empty to drop it.
        static void SetLanguageOverride(const std::string& language);

        // The language to load, first answer wins: the override, the
        // ULTRACANVAS_LANG variable, Language.conf, the first of
        // `systemLanguages` (the desktop's, best first) that a catalogue
        // exists for - walking "de-AT" down to "de" - and "en".
        static std::string ChooseLanguage(const std::vector<std::string>& systemLanguages);

        // ChooseLanguage, then Load. What UltraCanvasApplicationBase::Initialize
        // calls with the application's name and SystemLanguageTags().
        static bool Initialize(const std::string& application, const std::vector<std::string>& systemLanguages);

        // Loads the sets for the language: the application's, the library
        // sets added with AddSet, its base sets (UseBaseSets, else the
        // "@bases" of its catalogue), the standard set - each from the
        // settings folder over the shipped tree, each tag of the fallback
        // walk, the more specific first. True when the language is English
        // or any set was found; false, with everything English, otherwise.
        static bool Load(const std::string& language, const std::string& application);

        // Load for the current application, then every change handler.
        static bool SetLanguage(const std::string& language);
        static std::string CurrentLanguage();
        static std::string CurrentApplication();

        using ChangeHandler = std::function<void(const std::string& language)>;
        static int AddChangeHandler(ChangeHandler handler);
        static void RemoveChangeHandler(int id);

        // The languages a catalogue exists for in either folder (a folder
        // under locale/ with any .json in it), "en" always, sorted.
        static std::vector<std::string> AvailableLanguages();
        // The language's own name for itself from its standard set's
        // "@name"; the tag when it has none.
        static std::string NativeName(const std::string& language);
        // The language's name in the person's language, for a list to choose
        // from: "de" is "German", or "Alemán". Of the languages the
        // framework is translated into; NativeName of any other. Sort such a
        // list with CompareText.
        static std::string LanguageName(const std::string& language);

        // The base sets the application takes, most specific first - set
        // here for an application without a catalogue, read from its
        // catalogue's "@bases" otherwise. Takes effect at the next Load.
        static void UseBaseSets(const std::vector<std::string>& bases);
        static std::vector<std::string> BaseSets();
        // A library's own set (a plugin with strings of its own), looked up
        // after the application's and before its bases. Takes effect at the
        // next Load.
        static void AddSet(const std::string& name);
        static std::vector<std::string> LibrarySets();

        // Which layer has `source` in the current language.
        static LocalisationOrigin OriginOf(std::string_view source);
        // Every key the standard set knows in the current language.
        static std::vector<std::string> StandardKeys();
        // How many entries each loaded layer has, for a start-up report.
        static size_t EntryCount(LocalisationOrigin origin);

        // The CLDR plural category of an integer count in a language:
        // "zero", "one", "two", "few", "many" or "other". Pure.
        static std::string PluralCategory(const std::string& language, long long count);

        // ===== NUMBERS, DATES, TIMES AND SIZES (proposal §6) =====
        // For text a person reads: "1.234,5", "12,5 %", "1,2 MB",
        // "28.11.2026", "14:05" on a German desktop. The formats come from
        // the operating system's regional settings (FormatSource::System, the
        // default: Windows' Region, macOS' Language & Region, the POSIX
        // LC_NUMERIC / LC_TIME, the browser's Intl), or from CLDR's for the
        // language the interface is in (FormatSource::Language, or when the
        // system states none, as the C locale does). Month and weekday names
        // are always the interface language's - the standard set's "month|",
        // "month-of|", "weekday|" and "weekday-long|" entries - so a German
        // interface reads "28. November 2026" whatever the clock's shape.
        // File formats stay dot-decimal (FormatFloatClassic / TryParseFloat).

        // The shape of everything below. A date or time pattern is CLDR's
        // (Unicode TR35): d dd M MM MMM MMMM yy yyyy E(EE) EEEE H HH h hh m mm
        // s ss a, text in 'quotes', '' an apostrophe; L, c, K, k and B are
        // read as M, E, h, H and a, an era or a zone is left out.
        struct LocaleFormats {
            std::string tag = "en";             // whose formats: "de-DE", "en"
            std::string decimal = ".";
            std::string group = ",";             // ".", ",", U+00A0, U+202F, "’"
            int minimumGrouping = 1;             // 2: 1234 stays ungrouped (Spanish, Polish)
            bool indian = false;                 // 12,34,567
            std::string percent = "#%";          // '#' is the number: "# %", "%#"
            std::string shortDate = "M/d/yyyy";
            std::string mediumDate = "MMM d, yyyy";
            std::string longDate = "MMMM d, yyyy";
            std::string fullDate = "EEEE, MMMM d, yyyy";
            std::string shortTime = "h:mm a";
            std::string mediumTime = "h:mm:ss a";
            std::string am = "AM";
            std::string pm = "PM";
            bool operator==(const LocaleFormats&) const = default;
        };
        enum class FormatSource { System, Language };
        enum class DateStyle { Short, Medium, Long, Full };   // 28.11.2026 · 28. Nov. 2026 · 28. November 2026 · Samstag, 28. November 2026
        enum class TimeStyle { Short, Medium };               // 14:05 · 14:05:09

        // Language.conf's "formats=" line, read by Initialize;
        // ULTRACANVAS_FORMATS=system|language overrides it.
        static void SetFormatSource(FormatSource source);
        static FormatSource GetFormatSource();
        // CLDR's formats for a language and region ("de", "de-CH", "pt_PT");
        // English's for one not known.
        static LocaleFormats LanguageFormats(std::string_view language);
        // The operating system's, read once; none when it states none (the C
        // or POSIX locale, Android, a browser without Intl).
        static std::optional<LocaleFormats> SystemFormats();
        // Read them again (the person changed the Region settings).
        static void RefreshSystemFormats();
        // Stands in for the operating system's (a test, a settings preview);
        // nullopt reads the platform again.
        static void OverrideSystemFormats(std::optional<LocaleFormats> formats);
        // What the calls below use: the system's or the language's, by the
        // source.
        static LocaleFormats CurrentFormats();

        // "," or "." - what a numeric field shows and inserts for the
        // decimal key. With a `language`, CLDR's for it; else the current.
        static std::string DecimalSeparator(std::string_view language = {});
        // ",", ".", a no-break space (U+00A0), a narrow one (U+202F) or "’".
        static std::string GroupSeparator(std::string_view language = {});
        // `decimals` places (rounded), or with a negative count up to six with
        // the trailing zeros dropped ("2,5"); grouped as the formats group
        // (Spanish and Polish not below 10 000, Hindi in lakhs).
        static std::string FormatNumber(double value, int decimals = -1, bool grouped = true,
                                        std::string_view language = {});
        // The same in given formats (a settings page's example).
        static std::string FormatNumber(double value, int decimals, bool grouped, const LocaleFormats& formats);
        // A whole number, grouped: "1.234.567".
        static std::string FormatInteger(long long value);
        // 0.125 as "12,5 %", "12.5%", "%12,5": a fraction, `decimals` places
        // (negative: up to six, trailing zeros dropped).
        static std::string FormatPercent(double fraction, int decimals = -1);
        // "28 B", "512 KB", "1,5 MB", "96 MB", "2,3 GB": units of 1024, one
        // decimal below 100 units and none on a whole one; the unit names the
        // standard set's "file size|{0} KB" entries ("1,5 Mo" in French).
        // With `decimals`, every size that many places ("100,9 KB", "28,0 B"),
        // for a column whose numbers line up.
        static std::string FormatFileSize(unsigned long long bytes, int decimals = -1);
        // A moment in local time, or a calendar time as given.
        static std::string FormatDate(std::time_t when, DateStyle style = DateStyle::Short);
        static std::string FormatDate(const std::tm& when, DateStyle style = DateStyle::Short);
        static std::string FormatTime(std::time_t when, TimeStyle style = TimeStyle::Short);
        static std::string FormatTime(const std::tm& when, TimeStyle style = TimeStyle::Short);
        // The date, a space, the time.
        static std::string FormatDateTime(std::time_t when, DateStyle date = DateStyle::Short,
                                          TimeStyle time = TimeStyle::Short);
        // A calendar time in a TR35 pattern (above) with the formats' AM / PM
        // and the interface language's month and weekday names.
        static std::string FormatDatePattern(const std::tm& when, std::string_view pattern,
                                             const LocaleFormats& formats);
        // What a person typed: the formats' decimal separator, or the other
        // of "." and "," on its own (either key works in a field), a
        // grouping separator before three digits or repeated, spaces and
        // apostrophes of grouping, a leading sign ("-" or U+2212). False,
        // `out` untouched, for anything else.
        static bool ParseNumber(std::string_view text, double& out, std::string_view language = {});

        // ===== THE ORDER OF NAMES =====
        // For a list a person reads, sorted: <0, 0 or >0 as `left` is before,
        // like or after `right`. "Übersetzer" is with the names in U, "Élan"
        // with those in E, small and capital letters alike; the letters the
        // language has of its own are where it has them - ä after z in
        // Swedish and Finnish, ł after l in Polish. Of two names that differ
        // in their accents alone ("resume", "résumé") the plain one is first;
        // 0 is for those that differ in capitals at most, however their
        // accents are written (macOS' file names have them as characters of
        // their own). With a `language`, in that one's order; else in the
        // interface's. Not for a key a program looks up, whose order must not
        // change with the language.
        static int CompareText(std::string_view left, std::string_view right, std::string_view language = {});
        // The same with a run of digits as the number it is: "Part 2" before
        // "Part 10".
        static int CompareNatural(std::string_view left, std::string_view right, std::string_view language = {});
        // Whether `part`, as typed into a filter or a search field, is in
        // `text`: "über" in "Übersetzer", "ПРИВЕТ" in "Привет" - capitals make
        // no difference in any script in use, nor how an accent is written.
        // An accent may be left out, but one that is typed has to be there:
        // "uber" is in "Übersetzer" and "strasse" in "Straße", "über" is not
        // in "Ubersetzer". The same in every language; an empty part is in
        // every text.
        static bool ContainsText(std::string_view text, std::string_view part);
        // The same, at the beginning of `text`: for a suggestion that completes
        // what is typed.
        static bool StartsWithText(std::string_view text, std::string_view part);

        // Reads one catalogue file as Load does; false when it is not there
        // or not a catalogue.
        static bool ReadCatalogue(const std::string& path, LocalisationCatalogue& out, std::string& error);

        // Everything back to the start: no folders, no sets, English. For
        // tests.
        static void Reset();
    };

}  // namespace UltraCanvas
