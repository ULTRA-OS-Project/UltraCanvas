// SpellCheckerTest.cpp
// Test suite for the UltraCanvasSpellChecker service, tokenizer and backends
// Author: UltraCanvas Framework
//
// Framework-independent: builds straight from the spell sources, with the WASM
// backend stub supplying CreateNativeSpellCheckBackend() so the portable
// Hunspell path is the one under test on every platform.
//
// Dictionary-dependent checks are skipped (not failed) when no dictionary is
// installed, so the suite still passes on a machine without hunspell data.

#include "SpellCheckSpacing.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <cstdlib>
#include <memory>
#include <iostream>
#include <thread>
#include <string>
#include <utility>
#include <vector>

// The menus open the replacement list's window, which needs the framework; here
// it is only written down what they open it with.
static std::string openedReplacementList;
namespace UltraCanvas {
std::shared_ptr<UltraCanvasModalDialog> ShowSpellReplacementsDialog(UltraCanvasWindowBase*, const std::string& typed,
                                                                    const std::string& replacement) {
    openedReplacementList = "[" + typed + "|" + replacement + "]";
    return nullptr;
}
}

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;
static int skipCount = 0;

#define TEST(name, condition)                                               \
    do {                                                                    \
        bool passed = (condition);                                          \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                           \
        testCount++;                                                        \
    } while (0)

#define SKIP(name, reason)                                                  \
    do {                                                                    \
        std::cerr << "SKIP: " << name << " (" << reason << ")" << std::endl; \
        skipCount++;                                                        \
    } while (0)

namespace {

const SpellCheckText::WordSpan* FindSpan(
    const std::vector<SpellCheckText::WordSpan>& spans, const std::string& word) {
    for (const SpellCheckText::WordSpan& span : spans) {
        if (span.text == word) return &span;
    }
    return nullptr;
}

bool HasErrorForWord(const std::vector<SpellError>& errors, const std::string& word) {
    for (const SpellError& error : errors) {
        if (error.word == word) return true;
    }
    return false;
}

const SpellError* FindErrorForWord(const std::vector<SpellError>& errors,
                                   const std::string& word) {
    for (const SpellError& error : errors) {
        if (error.word == word) return &error;
    }
    return nullptr;
}

// Backends spell their dictionary codes differently - enchant uses "en_US",
// Windows and macOS use "en-US" - and the POSIX variables add a charset on top.
// A backend with a fixed, known list makes that matching testable without
// depending on which dictionaries the build machine happens to have.
class FakeSpellBackend : public ISpellCheckBackend {
public:
    FakeSpellBackend(std::vector<std::string> codes, std::string localeHint)
        : dictionaryCodes(std::move(codes)), localeHint(std::move(localeHint)) {}

    std::string GetBackendName() const override { return "fake"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}

    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        std::vector<SpellLanguageInfo> languages;
        for (const std::string& code : dictionaryCodes) {
            SpellLanguageInfo info = ResolveSpellLanguageNames(code);
            info.code = code;
            info.isAvailable = true;
            languages.push_back(std::move(info));
        }
        return languages;
    }

    // Accepts its own spelling and nothing else, exactly like a real backend:
    // enchant_broker_request_dict and ISpellCheckerFactory::IsSupported both
    // reject a code they did not enumerate.
    bool SetLanguage(const std::string& languageCode) override {
        for (const std::string& known : dictionaryCodes) {
            if (known == languageCode) {
                current = languageCode;
                return true;
            }
        }
        return false;
    }

    std::string GetLanguage() const override { return current; }
    std::string GetPreferredLanguageHint() override { return localeHint; }

    bool IsWordCorrect(const std::string& word) override { return word != "sentance"; }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return {}; }

private:
    std::vector<std::string> dictionaryCodes;
    std::string localeHint;
    std::string current;
};


// Holds the worker inside a check until the test lets it go, so "a newer job
// was queued while this one ran" happens every time instead of only when the
// scheduler happens to interleave the threads that way.
class GatedSpellBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "gated"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en-US");
        info.code = "en-US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en-US"; }
    std::string GetLanguage() const override { return "en-US"; }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return {}; }

    bool IsWordCorrect(const std::string& word) override {
        std::unique_lock<std::mutex> lock(mutex);
        entered = true;
        changed.notify_all();
        changed.wait(lock, [this] { return open; });
        return word != "sentance";
    }

    // True once the worker is inside a check, within the timeout.
    bool WaitUntilEntered() {
        std::unique_lock<std::mutex> lock(mutex);
        return changed.wait_for(lock, std::chrono::seconds(5), [this] { return entered; });
    }
    void Open() {
        std::lock_guard<std::mutex> lock(mutex);
        open = true;
        changed.notify_all();
    }

private:
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false;
    bool open = false;
};

// A checker that takes a hyphen for the end of a word, as those of macOS and
// Windows do: "cross-platfrom" is wrong because of "platfrom", and "platform"
// is all it suggests for the two of them.
class HalvesSpellBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "halves"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en-US");
        info.code = "en-US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en-US"; }
    std::string GetLanguage() const override { return "en-US"; }

    bool IsWordCorrect(const std::string& word) override { return WrongHalf(word).empty(); }
    std::vector<std::string> GetSuggestions(const std::string& word, int) override {
        static const std::map<std::string, std::vector<std::string>> suggestions = {
            {"platfrom", {"platform", "plat from", "playroom"}}, {"corss", {"cross", "corps"}},
            {"Corss", {"Corps"}}, {"freindly", {"friendly"}}, {"lwa", {"law", "Lea"}}, {"mial", {"mail", "meal"}},
            {"xyzzy", {}}};
        const auto found = suggestions.find(WrongHalf(word));
        return found == suggestions.end() ? std::vector<std::string>() : found->second;
    }

private:
    static std::string WrongHalf(const std::string& word) {
        static const std::set<std::string> known = {"cross", "platform", "user", "friendly", "mother", "in", "law",
                                                    "e", "mail", "meal", "corps", "lea", "playroom"};
        std::string half;
        for (size_t start = 0; start <= word.size(); start += half.size() + 1) {
            half = word.substr(start, word.find('-', start) - start);
            if (known.count(SpellCheckText::ToLowerAscii(half)) == 0) return half;
        }
        return std::string();
    }
};

// A backend with a small word list per language, so language detection can be
// tested without any dictionary installed. It records every language it was
// switched to, which is how the tests see which candidates were tried.
class LexiconSpellBackend : public ISpellCheckBackend {
public:
    explicit LexiconSpellBackend(std::map<std::string, std::set<std::string>> lexicons)
        : words(std::move(lexicons)) {}

    std::string GetBackendName() const override { return "lexicon"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}

    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        std::vector<SpellLanguageInfo> languages;
        for (const auto& entry : words) {
            SpellLanguageInfo info = ResolveSpellLanguageNames(entry.first);
            info.code = entry.first;
            info.isAvailable = true;
            languages.push_back(std::move(info));
        }
        return languages;
    }

    bool SetLanguage(const std::string& languageCode) override {
        if (words.count(languageCode) == 0) return false;
        current = languageCode;
        loaded.push_back(languageCode);
        return true;
    }

    std::string GetLanguage() const override { return current; }

    bool IsWordCorrect(const std::string& word) override {
        auto it = words.find(current);
        return it != words.end() && it->second.count(SpellCheckText::ToLowerAscii(word)) != 0;
    }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return {}; }

    std::vector<std::string> loaded;

private:
    std::map<std::string, std::set<std::string>> words;
    std::string current;
};

// A backend whose dictionary and suggestions the test writes down, in the order
// Hunspell gives them for the same word. Everything else is unknown to it.
class SuggestingSpellBackend : public ISpellCheckBackend {
public:
    SuggestingSpellBackend(std::set<std::string> correct,
                           std::map<std::string, std::vector<std::string>> suggestionsPerWord)
        : known(std::move(correct)), suggestions(std::move(suggestionsPerWord)) {}

    std::string GetBackendName() const override { return "suggesting"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en-US");
        info.code = "en-US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en-US"; }
    std::string GetLanguage() const override { return "en-US"; }
    bool IsWordCorrect(const std::string& word) override { return known.count(word) != 0; }
    std::vector<std::string> GetSuggestions(const std::string& word, int maxCount) override {
        ++lookups;
        auto it = suggestions.find(word);
        if (it == suggestions.end()) return {};
        std::vector<std::string> found = it->second;
        if (static_cast<int>(found.size()) > maxCount) found.resize(static_cast<size_t>(maxCount));
        return found;
    }

    std::atomic<int> lookups{0};

private:
    std::set<std::string> known;
    std::map<std::string, std::vector<std::string>> suggestions;
};

// The word FindCompletedWord finds in `text` with the caret at its end.
std::string CompletedWord(const std::string& text) {
    SpellCheckText::WordSpan word;
    return SpellCheckText::FindCompletedWord(text, text.size(), word) ? word.text : std::string();
}

bool Near(double a, double b) { return a > b - 0.001 && a < b + 0.001; }

// A SpellError for the `occurrence`-th appearance of `word` in `text`, with
// every position field filled the way CheckText fills it.
SpellError MakeError(const std::string& text, const std::string& word, int occurrence = 0) {
    size_t at = text.find(word);
    for (int i = 0; i < occurrence && at != std::string::npos; ++i) {
        at = text.find(word, at + 1);
    }
    SpellError error;
    error.startByte = at;
    error.byteLength = word.size();
    error.startChar = SpellCheckText::ByteOffsetToCharIndex(text, at);
    error.charLength = SpellCheckText::CountCodepoints(word);
    error.lineIndex = static_cast<int>(std::count(text.begin(), text.begin() + at, '\n'));
    const size_t lineStart = text.rfind('\n', at == 0 ? 0 : at - 1);
    const size_t from = (at == 0 || lineStart == std::string::npos) ? 0 : lineStart + 1;
    error.columnIndex = static_cast<int>(
        SpellCheckText::CountCodepoints(text.substr(from, at - from)));
    error.word = word;
    return error;
}

bool ErrorsIndex(const std::vector<SpellError>& errors, const std::string& text) {
    for (const SpellError& error : errors) {
        if (error.startByte + error.byteLength > text.size()) return false;
        if (text.compare(error.startByte, error.byteLength, error.word) != 0) return false;
        const SpellError expected = MakeError(text, error.word);
        if (error.startChar != expected.startChar || error.lineIndex != expected.lineIndex ||
            error.columnIndex != expected.columnIndex) {
            return false;
        }
    }
    return true;
}

void SetEnvironmentVariable(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value ? value : "");
#else
    if (value) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
#endif
}

void ClearLocaleEnvironment() {
    for (const char* key : { "LC_ALL", "LC_MESSAGES", "LANG", "LANGUAGE" }) {
        SetEnvironmentVariable(key, nullptr);
    }
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   UltraCanvas Spell Checker Test Suite" << std::endl;
    std::cerr << "========================================" << std::endl;

    // ===== TOKENIZER =====
    std::cerr << "\n--- Tokenizer ---" << std::endl;
    {
        const std::string text = "The quick brown fox";
        const auto spans = SpellCheckText::TokenizeWords(text);
        TEST("Splits a simple sentence into four words", spans.size() == 4);
        TEST("First word is 'The'", !spans.empty() && spans[0].text == "The");
        TEST("First word starts at byte 0", !spans.empty() && spans[0].startByte == 0);
        TEST("Second word starts at byte 4", spans.size() > 1 && spans[1].startByte == 4);
        TEST("Byte offsets index the original text",
             spans.size() > 3 &&
             text.substr(spans[3].startByte, spans[3].byteLength) == "fox");
    }
    {
        // Apostrophes and hyphens hold a word together; surrounding quotes do not.
        const auto spans = SpellCheckText::TokenizeWords("don't well-known 'quoted'");
        TEST("Keeps an internal apostrophe", FindSpan(spans, "don't") != nullptr);
        TEST("Keeps an internal hyphen", FindSpan(spans, "well-known") != nullptr);
        TEST("Strips surrounding quotes", FindSpan(spans, "quoted") != nullptr);
    }
    {
        const auto spans = SpellCheckText::TokenizeWords("alpha\nbeta\ngamma");
        TEST("Line index advances across newlines",
             spans.size() == 3 && spans[0].lineIndex == 0 &&
             spans[1].lineIndex == 1 && spans[2].lineIndex == 2);
        TEST("Column resets on a new line",
             spans.size() == 3 && spans[1].columnIndex == 0);
    }
    {
        // "Grüße" is UTF-8: byte length and codepoint length must differ.
        const std::string text = "Hallo Gr\xC3\xBC\xC3\x9F""e";
        const auto spans = SpellCheckText::TokenizeWords(text);
        const auto* span = spans.size() > 1 ? &spans[1] : nullptr;
        TEST("Multi-byte word survives tokenisation", span != nullptr);
        TEST("Byte length counts bytes", span && span->byteLength == 7);
        TEST("Char length counts codepoints", span && span->charLength == 5);
        TEST("Multi-byte word slices back out of the source",
             span && text.substr(span->startByte, span->byteLength) == "Gr\xC3\xBC\xC3\x9F""e");
    }

    // ===== UTF-8 OFFSET CONVERSION =====
    std::cerr << "\n--- UTF-8 offset conversion ---" << std::endl;
    {
        const std::string text = "a\xC3\xBC""b";   // a, u-umlaut, b
        TEST("CountCodepoints ignores continuation bytes",
             SpellCheckText::CountCodepoints(text) == 3);
        TEST("ByteOffsetToCharIndex maps past a 2-byte codepoint",
             SpellCheckText::ByteOffsetToCharIndex(text, 3) == 2);
        TEST("CharIndexToByteOffset is the inverse",
             SpellCheckText::CharIndexToByteOffset(text, 2) == 3);
        TEST("Round trip holds for every char index",
             SpellCheckText::ByteOffsetToCharIndex(
                 text, SpellCheckText::CharIndexToByteOffset(text, 1)) == 1);
    }

    // ===== WORD CLASSIFIERS =====
    std::cerr << "\n--- Word classifiers ---" << std::endl;
    {
        TEST("ContainsDigit finds a digit", SpellCheckText::ContainsDigit("H2O"));
        TEST("ContainsDigit rejects a plain word", !SpellCheckText::ContainsDigit("water"));
        TEST("IsAllUpperCase accepts an acronym", SpellCheckText::IsAllUpperCase("HTTP"));
        TEST("IsAllUpperCase rejects a normal word", !SpellCheckText::IsAllUpperCase("Http"));
        TEST("IsMixedCase accepts camelCase", SpellCheckText::IsMixedCase("camelCase"));
        TEST("IsMixedCase leaves a capitalised word checkable",
             !SpellCheckText::IsMixedCase("Berlin"));
        TEST("LooksLikeUrlOrEmail catches an address",
             SpellCheckText::LooksLikeUrlOrEmail("name@host.com"));
        TEST("LooksLikeUrlOrEmail catches a scheme",
             SpellCheckText::LooksLikeUrlOrEmail("https://example.com"));
        TEST("LooksLikeUrlOrEmail leaves prose alone",
             !SpellCheckText::LooksLikeUrlOrEmail("sentence"));
        TEST("ToLowerAscii lowers ASCII only",
             SpellCheckText::ToLowerAscii("AbC\xC3\x9F") == "abc\xC3\x9F");
    }

    // ===== LANGUAGE NAME RESOLUTION =====
    std::cerr << "\n--- Language names ---" << std::endl;
    {
        const SpellLanguageInfo german = ResolveSpellLanguageNames("de_DE");
        TEST("German display name", german.displayName == "German (Germany)");
        TEST("German native name", german.nativeName == "Deutsch (Germany)");

        const SpellLanguageInfo dashed = ResolveSpellLanguageNames("en-GB");
        TEST("Dash separator normalises like underscore",
             dashed.displayName == "English (United Kingdom)");

        const SpellLanguageInfo suffixed = ResolveSpellLanguageNames("fr_FR.UTF-8");
        TEST("Charset suffix is stripped",
             suffixed.displayName == "French (France)");

        // Regression: "\xC4\x8Ce" was parsed as one out-of-range hex escape, so
        // the Czech endonym decoded to garbage.
        const SpellLanguageInfo czech = ResolveSpellLanguageNames("cs_CZ");
        TEST("Czech endonym is well-formed UTF-8",
             czech.nativeName == "\xC4\x8C" "e\xC5\xA1tina (Czechia)");

        const SpellLanguageInfo unknown = ResolveSpellLanguageNames("zz_ZZ");
        TEST("Unknown code falls back to the code itself",
             unknown.displayName == "zz_ZZ" && unknown.nativeName == "zz_ZZ");

        const SpellLanguageInfo empty = ResolveSpellLanguageNames("");
        TEST("Empty code is handled", empty.displayName.empty());
    }

    // ===== SERVICE LIFECYCLE =====
    std::cerr << "\n--- Service lifecycle ---" << std::endl;
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    const bool initialized = service.Initialize();
    TEST("Initialize succeeds", initialized);
    TEST("IsInitialized reports true after Initialize", service.IsInitialized());
    service.SetReplacementListPath("");   // not the list of whoever runs this
    std::cerr << "   backend: " << service.GetBackendName() << std::endl;

    const std::vector<SpellLanguageInfo> languages = service.GetAvailableLanguages();
    std::cerr << "   dictionaries found: " << languages.size() << std::endl;

    bool haveEnglish = false;
    for (const SpellLanguageInfo& info : languages) {
        if (info.isAvailable && info.code.rfind("en", 0) == 0) {
            haveEnglish = service.SetLanguage(info.code);
            if (haveEnglish) {
                std::cerr << "   using: " << info.code << std::endl;
                break;
            }
        }
    }

    // ===== STYLE ACCESSOR =====
    std::cerr << "\n--- Style ---" << std::endl;
    {
        SpellCheckStyle custom;
        custom.markStyle = SpellErrorMarkStyle::DottedUnderline;
        custom.waveAmplitude = 3.5f;
        service.SetStyle(custom);
        const SpellCheckStyle readBack = service.GetStyle();
        TEST("SetStyle round-trips through GetStyle",
             readBack.markStyle == SpellErrorMarkStyle::DottedUnderline &&
             readBack.waveAmplitude == 3.5f);

        SpellCheckStyle restored;
        restored.markColor = Color(1, 2, 3, 255);
        service.SetStyle(restored);
        TEST("GetStyle returns a copy, not shared state",
             service.GetStyle().markColor.r == 1);
    }

    // ===== USER DICTIONARY AND IGNORE LIST =====
    std::cerr << "\n--- User dictionary ---" << std::endl;
    {
        service.IgnoreWord("Frobnicate");
        TEST("IgnoreWord is case-insensitive", service.IsWordIgnored("frobnicate"));
        TEST("An unrelated word is not ignored", !service.IsWordIgnored("elsewhere"));
        service.ClearIgnoredWords();
        TEST("ClearIgnoredWords empties the list", !service.IsWordIgnored("frobnicate"));
    }

    // ===== CHECKING =====
    std::cerr << "\n--- Checking ---" << std::endl;
    if (!haveEnglish) {
        SKIP("Dictionary-backed checks", "no English dictionary installed");
    } else {
        TEST("A correct word passes", service.IsCorrect("hello"));
        TEST("A misspelling is caught", !service.IsCorrect("teh"));

        const std::vector<std::string> suggestions = service.GetSuggestions("teh", 5);
        TEST("Suggestions are offered for a misspelling", !suggestions.empty());
        TEST("Suggestion count respects the cap", suggestions.size() <= 5);
        TEST("'the' is among the suggestions for 'teh'",
             std::find(suggestions.begin(), suggestions.end(), "the") != suggestions.end());

        // An ignored word must stop being reported without touching the backend.
        service.IgnoreWord("teh");
        TEST("An ignored word is treated as correct", service.IsCorrect("teh"));
        service.ClearIgnoredWords();

        SpellCheckOptions options;
        options.fetchSuggestions = true;

        const std::string text = "This sentance has a typo.";
        const std::vector<SpellError> errors = service.CheckText(text, options);
        TEST("CheckText flags the misspelling", HasErrorForWord(errors, "sentance"));
        TEST("CheckText leaves correct words alone", !HasErrorForWord(errors, "This"));

        const SpellError* error = FindErrorForWord(errors, "sentance");
        TEST("Error byte offset indexes the checked text",
             error && text.substr(error->startByte, error->byteLength) == "sentance");
        TEST("Error carries suggestions when asked", error && !error->suggestions.empty());
        TEST("Error kind is Misspelled",
             error && error->kind == SpellErrorKind::Misspelled);
        TEST("ContainsByte covers the word",
             error && error->ContainsByte(error->startByte) &&
             !error->ContainsByte(error->startByte + error->byteLength));

        TEST("FindErrorAtByteOffset locates the error",
             error && SpellCheckText::FindErrorAtByteOffset(errors, error->startByte) != nullptr);
        TEST("FindErrorAtByteOffset returns null off the word",
             SpellCheckText::FindErrorAtByteOffset(errors, 0) == nullptr);
    }

    // ===== SKIP RULES =====
    std::cerr << "\n--- Skip rules ---" << std::endl;
    if (!haveEnglish) {
        SKIP("Skip-rule checks", "no English dictionary installed");
    } else {
        SpellCheckOptions options;
        const std::vector<SpellError> errors = service.CheckText(
            "HTTP camelCase snake_case abc123 name@host.com", options);
        TEST("Acronyms are skipped", !HasErrorForWord(errors, "HTTP"));
        TEST("camelCase is skipped", !HasErrorForWord(errors, "camelCase"));
        TEST("snake_case is skipped", !HasErrorForWord(errors, "snake_case"));
        TEST("Words with digits are skipped", !HasErrorForWord(errors, "abc123"));
        TEST("Email addresses are skipped", !HasErrorForWord(errors, "name@host.com"));

        // With every skip rule off, the same input is flagged.
        SpellCheckOptions strict;
        strict.skipUpperCaseWords = false;
        strict.skipMixedCaseWords = false;
        strict.skipWordsWithUnderscore = false;
        strict.skipWordsWithDigits = false;
        strict.skipUrlsAndEmails = false;
        const std::vector<SpellError> strictErrors =
            service.CheckText("xyzzy_plugh", strict);
        TEST("Disabling a skip rule re-enables the check", !strictErrors.empty());

        // minimumWordLength must not flag single letters.
        const std::vector<SpellError> shortErrors = service.CheckText("a b c", options);
        TEST("Single letters are never flagged", shortErrors.empty());
    }

    // ===== REPEATED WORDS =====
    std::cerr << "\n--- Repeated words ---" << std::endl;
    {
        SpellCheckOptions options;
        const std::vector<SpellError> errors =
            service.CheckText("This is is a duplicate.", options);
        bool sawRepeat = false;
        for (const SpellError& error : errors) {
            if (error.kind == SpellErrorKind::RepeatedWord && error.word == "is") sawRepeat = true;
        }
        TEST("A repeated word is reported", sawRepeat);

        SpellCheckOptions off;
        off.detectRepeatedWords = false;
        const std::vector<SpellError> quiet = service.CheckText("This is is a duplicate.", off);
        bool sawRepeatOff = false;
        for (const SpellError& error : quiet) {
            if (error.kind == SpellErrorKind::RepeatedWord) sawRepeatOff = true;
        }
        TEST("Repeat detection can be turned off", !sawRepeatOff);

        // A repeat across a line break is two separate sentences, not a typo.
        const std::vector<SpellError> across = service.CheckText("end is\nis start", options);
        bool sawAcross = false;
        for (const SpellError& error : across) {
            if (error.kind == SpellErrorKind::RepeatedWord) sawAcross = true;
        }
        TEST("A repeat across a line break is not reported", !sawAcross);
    }

    // ===== SKIP RANGE HOOK =====
    std::cerr << "\n--- shouldSkipRange hook ---" << std::endl;
    if (!haveEnglish) {
        SKIP("shouldSkipRange", "no English dictionary installed");
    } else {
        const std::string text = "wrongwordone and wrongwordtwo";
        const size_t secondWordStart = text.find("wrongwordtwo");

        SpellCheckOptions options;
        options.shouldSkipRange = [secondWordStart](size_t startByte, size_t) {
            return startByte >= secondWordStart;
        };
        const std::vector<SpellError> errors = service.CheckText(text, options);
        TEST("Vetoed range is not checked", !HasErrorForWord(errors, "wrongwordtwo"));
        TEST("Text outside the vetoed range still is",
             HasErrorForWord(errors, "wrongwordone"));
    }

    // ===== ASYNCHRONOUS QUEUE =====
    std::cerr << "\n--- Asynchronous queue ---" << std::endl;
    if (!haveEnglish) {
        SKIP("Async queue", "no English dictionary installed");
    } else {
        service.SetMode(SpellCheckMode::AsYouType);
        const uint64_t contextId = 4242;

        SpellCheckOptions options;
        const uint64_t firstJob = service.QueueCheckText(contextId, "a sentance here", options);
        TEST("QueueCheckText returns a non-zero job id", firstJob != 0);

        const uint64_t secondJob = service.QueueCheckText(contextId, "another sentance", options);
        TEST("Each queued job gets a distinct id", secondJob != firstJob);
        TEST("Job ids increase monotonically", secondJob > firstJob);

        // Drain until the newest job's result arrives. The first job's may be
        // taken before it, and rightly: when the worker finished it before the
        // second was queued, it was the newest job at the time. Insisting the
        // first result taken is the second job's made this fail now and then
        // on a loaded machine. That a superseded job is never published once a
        // newer one is queued is tested deterministically with the gated
        // backend below.
        SpellCheckResult result;
        bool drained = false;
        bool sawOnlyKnownJobs = true;
        for (int attempt = 0; attempt < 300; ++attempt) {
            SpellCheckResult taken;
            if (service.TryTakeResult(contextId, taken)) {
                drained = true;
                if (taken.jobId != firstJob && taken.jobId != secondJob) sawOnlyKnownJobs = false;
                result = std::move(taken);
                if (result.jobId == secondJob) break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        TEST("A queued check produces a result", drained);
        TEST("Result carries the context id", !drained || result.contextId == contextId);
        TEST("Results come only from the jobs queued", sawOnlyKnownJobs);
        TEST("The newest job's result arrives",
             !drained || result.jobId == secondJob);
        TEST("Result reports the language it ran with",
             !drained || !result.languageCode.empty());
        TEST("Draining twice returns false",
             !service.TryTakeResult(contextId, result));

        service.QueueCheckText(contextId, "text to cancel", options);
        service.CancelContext(contextId);
        SpellCheckResult cancelled;
        TEST("CancelContext discards pending work",
             !service.TryTakeResult(contextId, cancelled));
    }

    // ===== MODE =====
    std::cerr << "\n--- Mode ---" << std::endl;
    {
        service.SetMode(SpellCheckMode::Disabled);
        TEST("Disabled mode reports not enabled", !service.IsEnabled());
        TEST("Queuing while disabled is a no-op",
             service.QueueCheckText(99, "some text", SpellCheckOptions()) == 0);

        service.SetMode(SpellCheckMode::AsYouType);
        TEST("Re-enabling restores IsEnabled", service.IsEnabled());
    }

    // ===== LANGUAGE CODE MATCHING =====
    // Regression: the codes a backend enumerates, the code stored in a settings
    // file and the value of LANG are three different spellings of the same
    // dictionary. When they failed to match, the backend was left with no
    // dictionary loaded - which downstream looks exactly like "every word is
    // spelled correctly", i.e. a spell checker that marks nothing at all.
    std::cerr << "\n--- Language code matching ---" << std::endl;
    {
        service.SetBackend(std::make_unique<FakeSpellBackend>(
            std::vector<std::string>{ "en-US", "en-GB", "de-DE" }, "de-DE"));

        TEST("Hyphenated code matches an underscored request",
             service.ResolveAvailableLanguageCode("de_DE") == "de-DE");
        TEST("Matching ignores case",
             service.ResolveAvailableLanguageCode("EN-us") == "en-US");
        TEST("A charset suffix is ignored",
             service.ResolveAvailableLanguageCode("de_DE.UTF-8") == "de-DE");
        TEST("A bare base language finds a regional dictionary",
             service.ResolveAvailableLanguageCode("de") == "de-DE");
        TEST("An unknown code is returned unchanged",
             service.ResolveAvailableLanguageCode("zz-ZZ") == "zz-ZZ");
        TEST("'en' does not match a longer base such as 'de'",
             service.ResolveAvailableLanguageCode("en").rfind("en", 0) == 0);

        // SetLanguage resolves before it reaches the backend, so a settings
        // file written on another platform still selects the dictionary.
        std::string announced;
        service.onSpellLanguageChange = [&announced](const std::string& code) {
            announced = code;
        };
        TEST("SetLanguage accepts a differently spelled code",
             service.SetLanguage("de_DE"));
        TEST("The backend ends up on its own spelling",
             service.GetLanguage() == "de-DE");
        TEST("The callback reports the resolved spelling", announced == "de-DE");
        service.onSpellLanguageChange = nullptr;

        // Detection: the POSIX variables first, then what the platform says.
        ClearLocaleEnvironment();
        SetEnvironmentVariable("LANG", "en_GB.UTF-8");
        TEST("LANG selects the matching dictionary",
             service.DetectPreferredLanguage() == "en-GB");

        SetEnvironmentVariable("LANG", "en_CA.UTF-8");
        TEST("An unstocked region falls back to the same language",
             service.DetectPreferredLanguage().rfind("en-", 0) == 0);

        // No POSIX variables is the normal case on Windows: without the
        // backend hint every user got whatever enumerated first, so a German
        // desktop came up checking against an English dictionary.
        ClearLocaleEnvironment();
        TEST("With no locale variables the platform hint decides",
             service.DetectPreferredLanguage() == "de-DE");

        service.SetBackend(std::make_unique<FakeSpellBackend>(
            std::vector<std::string>{ "en-US", "de-DE" }, ""));
        TEST("With no hint either, the first dictionary is used",
             service.DetectPreferredLanguage() == "en-US");
    }

    // ===== ASYNCHRONOUS QUEUE, BACKEND INDEPENDENT =====
    // The same drain the text area does once per frame, but against the fake
    // backend so it runs on every machine rather than only where hunspell data
    // happens to be installed. A regression here is the one the user sees:
    // checking is on, a dictionary is selected, and the document stays unmarked.
    std::cerr << "\n--- Asynchronous queue (fake backend) ---" << std::endl;
    {
        service.SetBackend(std::make_unique<FakeSpellBackend>(
            std::vector<std::string>{ "en-US" }, "en-US"));
        TEST("The fake dictionary loads", service.SetLanguage("en-US"));
        service.SetMode(SpellCheckMode::AsYouType);

        const uint64_t contextId = 7777;
        const std::string text = "This sentance needs checking";
        TEST("Queuing returns a job id",
             service.QueueCheckText(contextId, text, SpellCheckOptions()) != 0);

        SpellCheckResult result;
        bool drained = false;
        for (int attempt = 0; attempt < 200 && !drained; ++attempt) {
            drained = service.TryTakeResult(contextId, result);
            if (!drained) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        TEST("The worker publishes a result", drained);
        TEST("The misspelling reaches the caller",
             drained && HasErrorForWord(result.errors, "sentance"));
        TEST("The flagged span indexes the text that was checked",
             drained && !result.errors.empty() &&
             text.substr(result.errors[0].startByte, result.errors[0].byteLength) ==
                 result.errors[0].word);
        TEST("Correct words are left alone",
             drained && !HasErrorForWord(result.errors, "checking"));

        service.CancelContext(contextId);
    }

    // ===== A SUPERSEDED JOB IS NEVER PUBLISHED =====
    // The worker is held inside the first job while the second is queued, so
    // the first finishes after it was superseded - every run, not only when
    // the threads happen to interleave that way.
    std::cerr << "\n--- Superseded jobs (gated backend) ---" << std::endl;
    {
        auto gatedBackend = std::make_unique<GatedSpellBackend>();
        GatedSpellBackend* gate = gatedBackend.get();
        service.SetBackend(std::move(gatedBackend));
        service.SetMode(SpellCheckMode::AsYouType);

        const uint64_t contextId = 7878;
        const uint64_t firstJob = service.QueueCheckText(contextId, "first sentance", SpellCheckOptions());
        TEST("The worker starts on the first job", gate->WaitUntilEntered());
        const uint64_t secondJob = service.QueueCheckText(contextId, "second sentance", SpellCheckOptions());
        gate->Open();

        SpellCheckResult result;
        bool drained = false;
        for (int attempt = 0; attempt < 300 && !drained; ++attempt) {
            drained = service.TryTakeResult(contextId, result);
            if (!drained) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        TEST("Only the newest job is published",
             drained && result.jobId == secondJob && result.jobId != firstJob);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        SpellCheckResult late;
        TEST("The superseded job never turns up afterwards",
             !service.TryTakeResult(contextId, late));
        service.CancelContext(contextId);
    }

    // ===== REBASING ERRORS ACROSS AN EDIT =====
    // Regression: an element dropped every error whose bytes no longer matched
    // after an edit, which is all of them below the caret - typing in line 39
    // made every squiggle further down blink off and back on at each letter.
    std::cerr << "\n--- Rebasing errors across an edit ---" << std::endl;
    {
        const std::string before = "Erste Zeile mit Fehlr\nzweite Zeile hbe ich\ndritte Zeiel \xC3\xBC" "brig";
        auto errorsFor = [&before]() {
            return std::vector<SpellError>{ MakeError(before, "Fehlr"), MakeError(before, "hbe"),
                                            MakeError(before, "Zeiel") };
        };

        // A letter typed on the first line, ahead of every error.
        std::string after = before;
        after.insert(5, "n");
        std::vector<SpellError> errors = errorsFor();
        TEST("Typing ahead of the errors removes none",
             !SpellCheckText::RebaseErrors(errors, before, after) && errors.size() == 3);
        TEST("The errors after the edit index the edited text", ErrorsIndex(errors, after));

        // A line break inserted above two of them.
        after = before;
        after.insert(after.find("zweite"), "neu\n");
        errors = errorsFor();
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("A new line moves the later errors down a line",
             errors.size() == 3 && errors[1].lineIndex == 2 && ErrorsIndex(errors, after));

        // A line break splitting the line in front of an error.
        after = before;
        after.insert(before.find("Zeile hbe"), "\n");
        errors = errorsFor();
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("Splitting the line in front of an error gives it a new line and column",
             errors.size() == 3 && errors[1].columnIndex == 6 && ErrorsIndex(errors, after));

        // An error that does not even fit the old text is dropped, not read past.
        errors = errorsFor();
        SpellError bogus = errors[2];
        bogus.startByte = before.size() + 4;
        errors.push_back(bogus);
        TEST("An error outside the old text is dropped",
             SpellCheckText::RebaseErrors(errors, before, before + "!") && errors.size() == 3);

        // A letter typed onto a misspelled word: its mark goes, the rest stay.
        after = before;
        after.insert(before.find("hbe") + 3, "n");
        errors = errorsFor();
        TEST("Extending a flagged word drops its error",
             SpellCheckText::RebaseErrors(errors, before, after) && errors.size() == 2 &&
             !HasErrorForWord(errors, "hbe") && ErrorsIndex(errors, after));

        // A space typed right after it leaves it alone.
        after = before;
        after.insert(before.find("hbe") + 3, " ");
        errors = errorsFor();
        TEST("A space after a flagged word keeps its error",
             !SpellCheckText::RebaseErrors(errors, before, after) && errors.size() == 3 &&
             ErrorsIndex(errors, after));

        // A letter typed earlier on the same line shifts its column.
        after = before;
        after.insert(before.find("Zeile hbe"), "ganz ");
        errors = errorsFor();
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("An error on the edited line gets its new column",
             errors.size() == 3 && ErrorsIndex(errors, after));

        // A deletion that joins a flagged word to the next one drops it.
        after = before;
        after.erase(before.find("hbe") + 3, 1);
        errors = errorsFor();
        TEST("Joining a flagged word to the next drops its error",
             SpellCheckText::RebaseErrors(errors, before, after) && !HasErrorForWord(errors, "hbe") &&
             ErrorsIndex(errors, after));

        // A selection replaced across two errors removes both.
        after = before;
        const size_t from = before.find("Fehlr");
        after.replace(from, before.find("ich") - from, "Text");
        errors = errorsFor();
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("A replaced selection drops the errors inside it",
             errors.size() == 1 && errors[0].word == "Zeiel" && ErrorsIndex(errors, after));

        // Multi-byte text in the edit keeps codepoint offsets right.
        after = before;
        after.insert(0, "\xC3\x84");
        errors = errorsFor();
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("Codepoint offsets follow a multi-byte insertion",
             errors.size() == 3 && ErrorsIndex(errors, after));
    }

    // ===== LANGUAGE DETECTION =====
    // Text that is mostly flagged is most likely in another language than the
    // dictionary in use. Detection tries the other installed languages and
    // names the one that fits.
    std::cerr << "\n--- Language detection ---" << std::endl;
    {
        auto lexicons = std::map<std::string, std::set<std::string>>{
            { "en-US", { "we", "cannot", "watch", "how", "this", "country", "is", "being",
                         "ruined", "the", "consequences", "will", "harm", "for", "decades" } },
            { "en-GB", { "we", "cannot", "watch", "how", "this", "country", "is", "being",
                         "ruined", "the", "consequences", "will", "harm", "for", "decades" } },
            { "de-DE", { "wir", "können", "dabei", "nicht", "zusehen", "wie", "deutschland",
                         "zugrunde", "gerichtet", "wird", "die", "folgen", "werden",
                         "für", "jahrzehnte", "schaden" } },
            { "fr-FR", { "nous", "ne", "pouvons", "pas", "regarder", "comment", "le", "pays" } },
        };
        auto backend = std::make_unique<LexiconSpellBackend>(lexicons);
        LexiconSpellBackend* lexicon = backend.get();
        service.SetBackend(std::move(backend));
        TEST("The lexicon backend loads English", service.SetLanguage("en-US"));
        service.SetMode(SpellCheckMode::AsYouType);

        const std::string german =
            "Wir k\xC3\xB6nnen dabei nicht zusehen, wie Deutschland zugrunde gerichtet wird! "
            "Die Folgen werden Deutschland f\xC3\xBCr Jahrzehnte schaden!";

        lexicon->loaded.clear();
        const SpellLanguageGuess guess = service.DetectLanguage(german);
        TEST("German text is detected as German", guess.languageCode == "de-DE");
        TEST("The detected dictionary flags nothing", guess.errorRate < 0.01);
        TEST("Every checkable word was sampled", guess.sampledWords == 17);
        TEST("The active language is restored afterwards", service.GetLanguage() == "en-US");
        TEST("Only one dictionary per base language is tried",
             std::count(lexicon->loaded.begin(), lexicon->loaded.end(), "en-GB") == 0);

        const SpellLanguageGuess english = service.DetectLanguage(
            "We cannot watch how this country is being ruined");
        TEST("English text keeps English", english.languageCode == "en-US");

        // The worker: a check that flags most words carries a suggestion.
        SpellLanguageDetectionOptions detection;
        detection.enabled = true;
        detection.minimumWords = 5;
        service.SetLanguageDetectionOptions(detection);

        auto checkOnWorker = [&service](uint64_t contextId, const std::string& text,
                                        SpellCheckResult& result) {
            service.QueueCheckText(contextId, text, SpellCheckOptions());
            bool drained = false;
            for (int attempt = 0; attempt < 300 && !drained; ++attempt) {
                drained = service.TryTakeResult(contextId, result);
                if (!drained) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            return drained;
        };

        SpellCheckResult result;
        TEST("A German check against English completes", checkOnWorker(8801, german, result));
        TEST("The result counts the checked words",
             result.checkedWordCount == 17 && result.misspelledCount == 17);
        TEST("The result suggests German", result.suggestedLanguage == "de-DE");
        TEST("The service does not switch by itself", service.GetLanguage() == "en-US");

        // Asked again for the same text, the remembered finding is repeated
        // rather than every dictionary being loaded once more.
        lexicon->loaded.clear();
        TEST("A repeated check completes", checkOnWorker(8801, german + " Die", result));
        TEST("The suggestion is repeated", result.suggestedLanguage == "de-DE");
        TEST("Without trying the dictionaries again", lexicon->loaded.empty());
        service.CancelContext(8801);

        TEST("A mostly correct text completes",
             checkOnWorker(8802, "We cannot watch how this country is being ruined, Zeitgeist", result));
        TEST("A mostly correct text suggests nothing", result.suggestedLanguage.empty());
        service.CancelContext(8802);

        TEST("Text no dictionary knows completes",
             checkOnWorker(8803, "Blorf quazzle mimbo trellak voozy sprindle", result));
        TEST("No dictionary fits, so nothing is suggested", result.suggestedLanguage.empty());
        service.CancelContext(8803);

        // Real text is never all dictionary words: names and technical terms
        // are flagged in the right language too. Two of nineteen (10.5%) must
        // not stop the switch.
        TEST("German text with names in it completes",
             checkOnWorker(8805, german + " Merz Habeck", result));
        TEST("A few names do not stop the suggestion", result.suggestedLanguage == "de-DE");
        service.CancelContext(8805);

        // The fifth word as it is typed: half of it is in no dictionary, which
        // says nothing of the language - and must not put the search off until
        // the text has grown by half.
        const std::string fourWords = "Wir k\xC3\xB6nnen dabei nicht ";
        TEST("German text with half a word at its end completes", checkOnWorker(8806, fourWords + "zuse", result));
        TEST("With half a word no other language fits yet", result.suggestedLanguage.empty());
        TEST("The same text with the word whole completes", checkOnWorker(8806, fourWords + "zusehen ", result));
        TEST("And is detected as German at once", result.suggestedLanguage == "de-DE");
        service.CancelContext(8806);

        detection.enabled = false;
        service.SetLanguageDetectionOptions(detection);
        TEST("With detection off a German check completes", checkOnWorker(8804, german, result));
        TEST("With detection off nothing is suggested", result.suggestedLanguage.empty());
        service.CancelContext(8804);
    }

    // ===== PUNCTUATION OUTSIDE ASCII =====
    // Regression: every non-ASCII byte counted as part of a word, so a word in
    // curly quotes was looked up quotes and all - and flagged.
    std::cerr << "\n--- Punctuation outside ASCII ---" << std::endl;
    {
        const std::string text =
            "\xE2\x80\x9Chello\xE2\x80\x9D word\xE2\x80\x94word wait\xE2\x80\xA6 "
            "\xC2\xABsalut\xC2\xBB don\xE2\x80\x99t \xE2\x82\xAC" "20 \xC3\x9C" "bung na\xC3\xAF" "ve";
        const std::vector<SpellCheckText::WordSpan> spans = SpellCheckText::TokenizeWords(text);
        TEST("Curly quotes are not part of the word", FindSpan(spans, "hello") != nullptr);
        TEST("A dash separates two words",
             std::count_if(spans.begin(), spans.end(),
                           [](const SpellCheckText::WordSpan& s) { return s.text == "word"; }) == 2);
        TEST("An ellipsis ends the word", FindSpan(spans, "wait") != nullptr);
        TEST("Guillemets are not part of the word", FindSpan(spans, "salut") != nullptr);
        TEST("A curly apostrophe keeps the word whole", FindSpan(spans, "don\xE2\x80\x99t") != nullptr);
        TEST("Accented words stay whole",
             FindSpan(spans, "\xC3\x9C" "bung") != nullptr && FindSpan(spans, "na\xC3\xAF" "ve") != nullptr);
        const SpellCheckText::WordSpan* hello = FindSpan(spans, "hello");
        TEST("The span starts behind the quote",
             hello && hello->startByte == 3 && hello->startChar == 1 && hello->columnIndex == 1);

        // The two curly quotes share their first two bytes: an edit from one
        // to the other is one whole character.
        const std::string before = "\xE2\x80\x9Cteh word";
        const std::string after = "\xE2\x80\x9Dteh word";
        std::vector<SpellError> errors{ MakeError(before, "teh") };
        SpellCheckText::RebaseErrors(errors, before, after);
        TEST("Changing the quote in front of an error keeps it",
             errors.size() == 1 && ErrorsIndex(errors, after));
        const std::string quoted = "\xE2\x80\x9Cteh\xE2\x80\x9D word";
        errors = { MakeError(before, "teh") };
        SpellCheckText::RebaseErrors(errors, before, quoted);
        TEST("A curly quote typed behind an error keeps it",
             errors.size() == 1 && ErrorsIndex(errors, quoted));
    }

    // ===== WHICH ERROR THE KEYBOARD MEANS =====
    std::cerr << "\n--- The error at the caret ---" << std::endl;
    {
        const std::string text = "teh cat adn a dgo";
        const std::vector<SpellError> errors{ MakeError(text, "teh"), MakeError(text, "adn"),
                                              MakeError(text, "dgo") };
        auto wordAt = [&errors](size_t caret) {
            const SpellError* error = SpellCheckText::FindErrorNearCaret(errors, caret);
            return error ? error->word : std::string();
        };
        TEST("The caret inside a word means that word", wordAt(9) == "adn");
        TEST("The caret right behind it does too", wordAt(11) == "adn");
        TEST("The caret right in front of it does too", wordAt(8) == "adn");
        TEST("Past a word it means the last one before", wordAt(6) == "teh" && wordAt(13) == "adn");
        const std::vector<SpellError> later{ errors[1], errors[2] };
        const SpellError* ahead = SpellCheckText::FindErrorNearCaret(later, 2);
        TEST("With none before, the first one after", ahead && ahead->word == "adn");
        TEST("With none at all, nothing",
             SpellCheckText::FindErrorNearCaret(std::vector<SpellError>(), 3) == nullptr);

        const SpellError* previous = SpellCheckText::FindPreviousError(errors, errors[1].startByte);
        TEST("The one before the second is the first", previous && previous->word == "teh");
        previous = SpellCheckText::FindPreviousError(errors, errors[0].startByte);
        TEST("Before the first comes the last", previous && previous->word == "dgo");

        SpellError moved = errors[1];
        TEST("A moved word is found again",
             SpellCheckText::RelocateError(moved, text, "Oh, " + text) && moved.startByte == 12);
        moved = errors[1];
        TEST("An unchanged text leaves it where it is",
             SpellCheckText::RelocateError(moved, text, text) && moved.startByte == 8);
        TEST("A word that was edited is not found",
             !SpellCheckText::RelocateError(moved, text, "teh cat and a dgo"));
    }

    // ===== THE WORD JUST COMPLETED =====
    std::cerr << "\n--- The completed word ---" << std::endl;
    {
        TEST("A space completes the word", CompletedWord("I saw teh ") == "teh");
        TEST("So does a line break", CompletedWord("I saw teh\n") == "teh");
        TEST("And the indentation after it", CompletedWord("I saw teh\n    ") == "teh");
        TEST("A letter completes nothing", CompletedWord("I saw teh").empty());
        TEST("Closing punctuation completes it",
             CompletedWord("teh,") == "teh" && CompletedWord("teh!") == "teh" &&
             CompletedWord("(teh)") == "teh" && CompletedWord("\"teh\"") == "teh");
        TEST("A closing curly quote completes it",
             CompletedWord("\xE2\x80\x9Cteh\xE2\x80\x9D") == "teh");
        TEST("An opening one completes nothing", CompletedWord("say \xE2\x80\x9C").empty());
        TEST("A full stop alone does not", CompletedWord("teh.").empty());
        TEST("The space after it does", CompletedWord("teh. ") == "teh" && CompletedWord("teh.\" ") == "teh");
        TEST("An apostrophe does not", CompletedWord("dont'").empty());
        TEST("Of two joined by a dash, the last", CompletedWord("one\xE2\x80\x94teh ") == "teh");
        TEST("A path is not a word", CompletedWord("C:/teh ").empty() && CompletedWord("/usr/teh ").empty());
        TEST("Nor is an address", CompletedWord("me@teh ").empty() && CompletedWord("http://teh ").empty());
        TEST("Nor an identifier or markup",
             CompletedWord("my_teh ").empty() && CompletedWord("**teh** ").empty() &&
             CompletedWord("`teh` ").empty() && CompletedWord("std::teh ").empty());
        TEST("Nor an option", CompletedWord("ls --teh ").empty() && CompletedWord("ls -teh ").empty());
        TEST("Nor a word with digits", CompletedWord("teh2 ").empty());
        TEST("An empty text has none", CompletedWord("").empty() && CompletedWord("   ").empty());

        SpellCheckText::WordSpan word;
        const std::string text = "\xC3\x9C" "ber\nund teh rest";
        TEST("Only the text before the caret counts",
             SpellCheckText::FindCompletedWord(text, text.find("rest"), word) && word.text == "teh");
        TEST("The word carries its positions",
             word.startByte == text.find("teh") && word.startChar == 9 && word.lineIndex == 1 &&
             word.columnIndex == 4 && word.byteLength == 3 && word.charLength == 3);
    }

    // ===== HOW FAR A CORRECTION IS =====
    std::cerr << "\n--- Correction distance ---" << std::endl;
    {
        using SpellCheckText::CorrectionDistance;
        TEST("The same word is at no distance", Near(CorrectionDistance("word", "word"), 0.0));
        TEST("Two swapped letters", Near(CorrectionDistance("teh", "the"), 0.5));
        TEST("A missing apostrophe", Near(CorrectionDistance("dont", "don't"), 0.25));
        TEST("A missing accent", Near(CorrectionDistance("fur", "f\xC3\xBCr"), 0.25));
        TEST("An umlaut spelled out", Near(CorrectionDistance("fuer", "f\xC3\xBCr"), 0.25));
        TEST("Sharp s spelled out", Near(CorrectionDistance("heissen", "hei\xC3\x9F" "en"), 0.25));
        TEST("Only the capital", Near(CorrectionDistance("monday", "Monday"), 0.25));
        TEST("Capitals outside ASCII", Near(CorrectionDistance("\xC3\xBC" "bung", "\xC3\x9C" "bung"), 0.25));
        TEST("A doubled letter typed once", Near(CorrectionDistance("untill", "until"), 0.5));
        TEST("And the reverse", Near(CorrectionDistance("occured", "occurred"), 0.5));
        TEST("A wrong letter", Near(CorrectionDistance("sentance", "sentence"), 1.0));
        TEST("A missing letter", Near(CorrectionDistance("goverment", "government"), 1.0));
        TEST("Another first letter", Near(CorrectionDistance("async", "sync"), 1.5));
        TEST("Several slips add up", Near(CorrectionDistance("tommorow", "tomorrow"), 1.0));
        TEST("Cyrillic letters swapped",
             Near(CorrectionDistance("\xD0\xBF\xD1\x80\xD0\xB2\xD0\xB8", "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2"), 0.5));
    }

    // ===== THE ORDER OF THE SUGGESTIONS =====
    std::cerr << "\n--- The order of the suggestions ---" << std::endl;
    {
        const auto sorted = [](const std::string& typed, std::vector<std::string> words) {
            SpellCheckText::SortByCloseness(typed, words);
            return words;
        };
        using Words = std::vector<std::string>;
        TEST("The closest comes first",
             sorted("teh", { "tech", "eh", "the" }).front() == "the");
        TEST("A silent h left out, before every other letter",
             sorted("wich", { "wite", "winch", "witch", "which", "wish", "rich", "with", "wick", "Rich" }).front() == "which");
        TEST("A letter left out comes before a wrong one",
             (sorted("goverment", { "governments", "goverdent", "government" }) ==
              Words{ "government", "goverdent", "governments" }));
        TEST("One vowel for another before another letter",
             (sorted("seperate", { "seperape", "separate" }) == Words{ "separate", "seperape" }));
        TEST("Another first letter comes last",
             sorted("adress", { "dress", "address", "cadres" }).front() == "address");
        TEST("Two words for one come behind", sorted("alot", { "a lot", "allot" }).front() == "allot");
        TEST("But not when two were typed", sorted("a lto", { "alto", "a lot" }).front() == "a lot");
        TEST("What is as close keeps the dictionary's order",
             (sorted("cst", { "cut", "cat", "cot" }) == Words{ "cut", "cat", "cot" }));
        TEST("Nothing to sort", sorted("teh", {}).empty());

        // As many letters say little; the very same ones say it all.
        TEST("The same letters in another order before one letter more or another one",
             (sorted("fitler", { "Hitler", "fitter", "filler", "filer", "filter" }).front() == "filter") &&
             (sorted("fliter", { "flitter", "flite", "filter" }).front() == "filter"));
        TEST("Also over a few places",
             sorted("dymanic", { "manic", "dynamic" }).front() == "dynamic" &&
             sorted("procotol", { "prolocutor", "protocol" }).front() == "protocol");
        TEST("A letter left out is not put behind for its length",
             sorted("tommorow", { "tommyrot", "tomorrow" }).front() == "tomorrow" &&
             sorted("goverment", { "goverdent", "government" }).front() == "government");
        std::vector<std::string> common{ "legacies", "lags", "legs" };
        SpellCheckText::SortByCloseness("lgs", common, "en-US");
        TEST("With a language, a common word before a rare one as close", common.front() == "legs");
        common = { "lags", "legs" };
        SpellCheckText::SortByCloseness("lgs", common, "xx");
        TEST("One without a list of them keeps the dictionary's order", common.front() == "lags");
        TEST("The distance itself stays what it was",
             Near(SpellCheckText::CorrectionDistance("wich", "which"), 1.0) &&
             Near(SpellCheckText::CorrectionDistance("wich", "wish"), 1.0));
    }

    // ===== WHAT IS CORRECTED =====
    // The suggestions are the ones Hunspell gives with its en_US dictionary.
    std::cerr << "\n--- What is corrected ---" << std::endl;
    const std::map<std::string, std::vector<std::string>> hunspellAnswers{
        { "teh", { "the", "eh", "tech", "t eh" } },
        { "Teh", { "Te", "Th", "Eh", "Tech", "T eh" } },
        { "adn", { "and", "ad n", "ad" } },
        { "dont", { "wont", "font", "don", "dent", "don't" } },
        { "don\xE2\x80\x99tt", { "don't" } },
        { "occured", { "occurred", "occur ed" } },
        { "Occured", { "Oc cured", "Oc-cured", "Occurred", "Occur" } },
        { "sentance", { "sentence", "sentience", "stance" } },
        { "Sentance", { "Sentence", "Sentience" } },
        { "adress", { "dress", "address", "a dress", "cadres" } },
        { "finaly", { "final", "finally", "finale", "final y" } },
        { "wierd", { "weird", "wired", "wider" } },
        { "Wierd", { "Weird", "Wired", "Wider" } },
        { "alot", { "a lot", "alto", "allot", "slot" } },
        { "wich", { "winch", "witch", "which", "wish" } },
        { "async", { "sync", "a sync" } },
        { "frontend", { "fronted", "front end", "front-end" } },
        { "monday", { "Monday", "mondays" } },
        { "github", { "git hub", "GitHub" } },
        { "Lenz", { "Lens", "Len", "Lent" } },
        { "lenz", { "lens", "Len" } },
        { "Zimmermann", { "Zimmerman", "Zimmerman n" } },
        { "zimmermann", { "impermanent" } },
        { "UltraText", { "Ultratext" } },
        { "TEH", { "THE" } },
        { "abc123d", { "abcd" } },
        { "blorfquaz", { "blockade" } },
        { "fitler", { "filter", "fitter", "filer", "filler", "Hitler" } },
        { "fliter", { "filter", "flitter", "flier", "flite" } },
        { "Fliter", { "Filter", "Flitter", "Flier", "Flite" } },
        { "fiter", { "fitter", "filter", "firer", "finer" } },
        { "glas", { "gals", "glass", "gas" } },
        { "dymanic", { "dynamic", "manic" } },
        { "Dymanic", { "Dynamic", "Manic" } },
        { "procotol", { "protocol", "prolocutor" } },
        { "coruse", { "course", "crouse", "ceruse" } },
        { "Marnis", { "Marsin", "Martins" } },
        { "wedling", { "welding", "wedding" } },
        { "thye", { "they", "thy", "the", "thyme", "thee" } },
        { "thinh", { "thin", "think", "thing" } },
    };
    {
        // A dictionary that answers for one half of a hyphenated word.
        service.SetBackend(std::make_unique<HalvesSpellBackend>());
        service.SetMode(SpellCheckMode::AsYouType);
        const auto first = [&service](const std::string& word) {
            const std::vector<std::string> suggestions = service.GetSuggestions(word);
            return suggestions.empty() ? std::string() : suggestions.front();
        };
        const std::vector<std::string> forPlatform = service.GetSuggestions("cross-platfrom");
        TEST("A hyphenated word keeps its other half",
             !forPlatform.empty() && forPlatform.front() == "cross-platform");
        TEST("One half is no suggestion for the whole",
             std::count(forPlatform.begin(), forPlatform.end(), "platform") == 0 &&
             std::count(forPlatform.begin(), forPlatform.end(), "playroom") == 0);
        TEST("The first half misspelled", first("corss-platform") == "cross-platform");
        TEST("Both halves misspelled", first("corss-platfrom") == "cross-platform");
        TEST("The capital stays", first("Cross-platfrom") == "Cross-platform" && first("Corss-platform") == "Cross-platform");
        TEST("The last of three", first("mother-in-lwa") == "mother-in-law");
        TEST("A hyphen that does not break the line stays one",
             first("cross\xE2\x80\x91platfrom") == "cross\xE2\x80\x91platform");
        TEST("Short halves", service.GetSuggestions("e-mial") == std::vector<std::string>({ "e-mail", "e-meal" }));
        TEST("A half that is a name stays as typed", first("xyzzy-platfrom") == "xyzzy-platform");
        TEST("Nothing to suggest for the wrong half", service.GetSuggestions("cross-xyzzy").empty());
        const std::vector<SpellError> found = service.CheckText("cross-platfrom user", SpellCheckOptions());
        TEST("The whole word is the one marked", found.size() == 1 && found[0].word == "cross-platfrom");
        TEST("Corrected as it is typed, it is the whole word again",
             service.GetAutoCorrection("cross-platfrom") == "cross-platform" &&
             service.GetAutoCorrection("user-freindly") == "user-friendly");
    }
    {
        service.SetPreferredLanguage("de_DE");
        service.SetBackend(std::make_unique<FakeSpellBackend>(std::vector<std::string>{ "en-US", "de-DE" }, ""));
        TEST("The checker starts in the language a program remembered", service.GetLanguage() == "de-DE");
        service.SetPreferredLanguage("");
        service.SetBackend(std::make_unique<SuggestingSpellBackend>(
            std::set<std::string>{ "the", "and", "correct" }, hunspellAnswers));
        service.SetMode(SpellCheckMode::AsYouType);
        const auto correction = [&service](const std::string& word) { return service.GetAutoCorrection(word); };

        const std::vector<std::string> forWich = service.GetSuggestions("wich");
        TEST("The suggestions come closest first", !forWich.empty() && forWich.front() == "which");
        TEST("The closest ones are left when fewer are asked for",
             service.GetSuggestions("dont", 1) == std::vector<std::string>{ "don't" });
        const std::vector<std::string> forTeh = service.GetSuggestions("Teh");
        TEST("A capitalised word gets the ordinary word's, with its capital",
             !forTeh.empty() && forTeh.front() == "The" &&
             std::count(forTeh.begin(), forTeh.end(), "Eh") == 1);
        SpellCheckOptions withSuggestions;
        withSuggestions.fetchSuggestions = true;
        withSuggestions.maxSuggestions = 2;
        const std::vector<SpellError> checked = service.CheckText("the wich", withSuggestions);
        TEST("A check hands them out in that order",
             checked.size() == 1 && checked[0].suggestions.size() == 2 && checked[0].suggestions[0] == "which");

        TEST("Correcting is off until it is switched on", !service.GetAutoCorrectOptions().enabled);
        TEST("Swapped letters", correction("teh") == "the" && correction("adn") == "and");
        TEST("A capitalised word keeps its capital", correction("Teh") == "The");
        TEST("An apostrophe, wherever the dictionary lists it", correction("dont") == "don't");
        TEST("A curly apostrophe stays curly",
             correction("don\xE2\x80\x99tt") == "don\xE2\x80\x99t");
        TEST("A doubled letter", correction("occured") == "occurred" && correction("Occured") == "Occurred");
        TEST("One wrong letter in a longer word", correction("sentance") == "sentence");
        TEST("But not when it is capitalised", correction("Sentance").empty());
        TEST("The dictionary's order gives way to the letters",
             correction("adress") == "address" && correction("finaly") == "finally");
        TEST("A missing capital", correction("monday") == "Monday");

        TEST("The same letters in another order", correction("fitler") == "filter" && correction("coruse") == "course");
        TEST("Of two as close, the common word", correction("glas") == "glass");
        TEST("Also one that is not among the most common", correction("wierd") == "weird" && correction("Wierd") == "Weird");
        TEST("Or the one with the letters that were typed",
             correction("fliter") == "filter" && correction("Fliter") == "Filter");
        TEST("Letters mixed up over a few places",
             correction("dymanic") == "dynamic" && correction("Dymanic") == "Dynamic" &&
             correction("procotol") == "protocol");
        TEST("But a name is not made into another", correction("Marnis").empty());
        TEST("A common word nearly as close leaves it to the user", correction("fiter").empty());
        TEST("Not where the letters are the very same",
             correction("wedling") == "welding" && correction("thye") == "they");

        TEST("Two equally good ones, both common: neither", correction("thinh").empty());
        TEST("Two words are not joined into another", correction("alot").empty());
        TEST("Short words with many neighbours are left", correction("wich").empty());
        TEST("Technical words are left", correction("async").empty() && correction("frontend").empty());
        TEST("A brand's capitals are left to the writer", correction("github").empty());
        TEST("Names are left", correction("Lenz").empty() && correction("Zimmermann").empty());
        TEST("Mixed capitals, capitals and digits are left",
             correction("UltraText").empty() && correction("TEH").empty() && correction("abc123d").empty());
        TEST("A far-off suggestion is not taken", correction("blorfquaz").empty());
        TEST("A correct word has no correction", correction("correct").empty() && correction("").empty());

        SpellAutoCorrectOptions options;
        options.minimumWordLength = 4;
        service.SetAutoCorrectOptions(options);
        TEST("Words below the minimum length are left", correction("teh").empty());
        options.minimumWordLength = 3;
        options.maximumDistance = 0.5;
        service.SetAutoCorrectOptions(options);
        TEST("A smaller distance is stricter",
             correction("sentance").empty() && correction("teh") == "the");
        service.SetAutoCorrectOptions(SpellAutoCorrectOptions());

        service.RejectAutoCorrection("teh");
        TEST("A correction taken back is not made again", correction("teh").empty() && correction("Teh").empty());
        TEST("The word is still misspelled", !service.IsCorrect("teh") && service.IsAutoCorrectionRejected("Teh"));
        service.ClearRejectedAutoCorrections();
        TEST("Until the list is cleared", correction("teh") == "the");

        service.IgnoreWord("teh");
        TEST("An ignored word is not corrected", correction("teh").empty());
        service.ClearIgnoredWords();
    }

    // ===== CORRECTING WHILE TYPING =====
    std::cerr << "\n--- Correcting while typing ---" << std::endl;
    {
        std::mutex answersMutex;
        std::vector<SpellAutoCorrection> answers;
        const auto take = [&answersMutex, &answers](const SpellAutoCorrection& correction) {
            std::lock_guard<std::mutex> lock(answersMutex);
            answers.push_back(correction);
        };
        // The answers once the worker has nothing left to do.
        const auto settled = [&answersMutex, &answers, &service]() {
            for (int attempt = 0; attempt < 300 && service.HasPendingWork(); ++attempt)
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));   // the word in hand
            std::lock_guard<std::mutex> lock(answersMutex);
            return std::exchange(answers, {});
        };
        const auto type = [&service, &take](const std::string& text,
                                            const SpellCheckOptions& options = SpellCheckOptions()) {
            return service.QueueAutoCorrection(9001, text, text.size(), options, take);
        };

        TEST("Nothing is queued while it is off", !type("I saw teh "));

        std::vector<bool> switched;
        service.onSpellAutoCorrectChange = [&switched](bool on) { switched.push_back(on); };
        service.SetAutoCorrectEnabled(true);
        service.SetAutoCorrectEnabled(true);
        TEST("Switching it on is announced once", switched == std::vector<bool>{ true });
        TEST("It is on", service.IsAutoCorrectEnabled());

        TEST("A completed word is queued", type("I saw teh "));
        std::vector<SpellAutoCorrection> found = settled();
        TEST("And corrected", found.size() == 1 && found[0].correction == "the");
        TEST("With where it stands",
             found.size() == 1 && found[0].error.word == "teh" && found[0].error.startByte == 6 &&
             found[0].error.byteLength == 3 && found[0].text == "I saw teh " && found[0].contextId == 9001);

        TEST("A word being typed is not queued", !type("I saw teh"));
        type("this is correct ");
        type("I saw blorfquaz ");
        TEST("No answer for a word that stays as it is", settled().empty());

        type("teh ");
        type("teh adn ");
        found = settled();
        TEST("Words typed in quick succession are all corrected",
             found.size() == 2 && found[0].correction == "the" && found[1].correction == "and");

        SpellCheckOptions veto;
        veto.shouldSkipRange = [](size_t startByte, size_t) { return startByte >= 6; };
        type("I saw teh ", veto);
        TEST("What a check skips is not corrected", settled().empty());

        service.RejectAutoCorrection("teh");
        TEST("A rejected word is not queued", !type("I saw teh "));
        service.ClearRejectedAutoCorrections();

        // Text the dictionary knows hardly a word of is in another language.
        service.QueueCheckText(9001, "dies sind lauter andere Worte teh", SpellCheckOptions());
        settled();
        type("dies sind lauter andere Worte teh ");
        TEST("Text in another language is left alone", settled().empty());
        service.QueueCheckText(9001, "the and the and correct teh", SpellCheckOptions());
        settled();
        type("the and the and correct teh ");
        TEST("Text in this one is corrected", settled().size() == 1);

        // The verdict is on the text that was checked. Another one is in its
        // place, and its first slip is there before it has been looked at: the
        // worker is still reading a long text, and takes the word in between.
        std::string longText;
        for (int i = 0; i < 20000; ++i) longText += "the and correct ";
        const auto typeUnread = [&](const std::string& last, const std::string& now) {
            service.QueueCheckText(9001, last, SpellCheckOptions());
            settled();
            service.QueueCheckText(9002, longText, SpellCheckOptions());
            while (service.HasPendingWork()) std::this_thread::yield();   // it has begun
            service.QueueCheckText(9001, now, SpellCheckOptions());
            type(now);
            return settled().size();
        };
        TEST("A new text is not judged by the last one", typeUnread("dies sind lauter andere Worte teh", "so teh ") == 1);
        TEST("Still in another language, it is left alone",
             typeUnread("dies sind lauter andere Worte teh", "dies sind lauter andere Worte teh ") == 0);
        service.CancelContext(9001);
        service.CancelContext(9002);

        // A word's neighbours are found from the word, not from the start of
        // the text: that took minutes for this one.
        std::string flaggedText;
        for (int i = 0; i < 40000; ++i) flaggedText += "the xqzzv and ";
        const auto begun = std::chrono::steady_clock::now();
        const std::vector<SpellError> flagged = service.CheckText(flaggedText, SpellCheckOptions());
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - begun;
        TEST("A long text full of misspelled words is checked", flagged.size() == 40000 &&
             flagged.back().wordBefore == "the" && flagged.back().wordAfter == "and");
        std::cerr << "      in " << took.count() << " s" << std::endl;
        TEST("And in no time worth speaking of", took.count() < 20.0);

        std::vector<MenuItemData> items = UltraCanvasSpellChecker::BuildSpellCheckMenuItems();
        const auto toggle = std::find_if(items.begin(), items.end(), [](const MenuItemData& item) {
            return item.label == "Correct Spelling as You Type";
        });
        TEST("The menu has the switch, and it shows it is on", toggle != items.end() && toggle->checked);
        if (toggle != items.end() && toggle->onToggle) toggle->onToggle(false);
        TEST("The menu's switch turns it off", !service.IsAutoCorrectEnabled());
        SpellMenuOptions menu;
        menu.showAutoCorrectToggle = false;
        items = UltraCanvasSpellChecker::BuildSpellCheckMenuItems(menu);
        TEST("A host may leave it out",
             std::none_of(items.begin(), items.end(), [](const MenuItemData& item) {
                 return item.label == "Correct Spelling as You Type";
             }));
        TEST("Switching it off is announced", switched == (std::vector<bool>{ true, false }));
        service.onSpellAutoCorrectChange = nullptr;

        service.SetAutoCorrectEnabled(true);
        service.SetMode(SpellCheckMode::Disabled);
        TEST("With the checker off nothing is corrected", !service.IsAutoCorrectEnabled() && !type("I saw teh "));
        service.SetMode(SpellCheckMode::AsYouType);
    }

    // ===== THE REPLACEMENT LIST =====
    std::cerr << "\n--- The replacement list ---" << std::endl;
    {
        const std::string greeting = "Mit freundlichen Gr\xC3\xBC\xC3\x9F" "en";
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() / PathFromUtf8("uc-spell-list-\xC3\xBC");
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
        const std::string file = PathToUtf8(folder / "ReplacementList.txt");

        int announced = 0;
        service.onSpellReplacementsChange = [&announced]() { ++announced; };
        service.SetReplacementListPath(file);
        announced = 0;
        TEST("Without a file the list is empty", service.GetReplacements().empty());
        TEST("A pair is added", service.SetReplacement("mfg", greeting) && announced == 1);
        TEST("The same again changes nothing", service.SetReplacement("mfg", greeting) && announced == 1);
        TEST("And answered", service.GetReplacement("mfg") == greeting);
        TEST("At the start of a sentence too", service.GetReplacement("Mfg") == greeting);
        TEST("Capitals are something else", service.GetReplacement("MFG").empty());
        TEST("As is another word", service.GetReplacement("mf").empty() && service.GetReplacement("").empty());

        service.SetReplacement("btw", "by the way");
        TEST("The replacement gets the capital", service.GetReplacement("Btw") == "By the way");
        service.SetReplacement("ip", "iPhone");
        TEST("But for a word with capitals of its own", service.GetReplacement("Ip") == "iPhone");
        service.SetReplacement("USt", "Umsatzsteuer");
        TEST("A pair with capitals is matched as written",
             service.GetReplacement("USt") == "Umsatzsteuer" && service.GetReplacement("ust").empty());
        service.SetReplacement("it's", "it is");
        TEST("A curly apostrophe is the straight one", service.GetReplacement("it\xE2\x80\x99s") == "it is");

        TEST("Two words cannot be replaced", !service.SetReplacement("m f g", greeting) &&
                                             !UltraCanvasSpellChecker::CanBeReplaced("a\tb") &&
                                             !UltraCanvasSpellChecker::CanBeReplaced("a\xC2\xA0" "b"));
        TEST("Nor nothing, nor by nothing, by itself or by two lines",
             !service.SetReplacement("", "x") && !service.SetReplacement("x", "") &&
             !service.SetReplacement("x", "x") && !service.SetReplacement("x", "one\ntwo"));

        std::vector<SpellReplacement> list = service.GetReplacements();
        TEST("The list is in alphabetical order",
             list.size() == 5 && list[0].typed == "btw" && list[1].typed == "ip" && list[2].typed == "it's" &&
             list[3].typed == "mfg" && list[4].typed == "USt");

        // Another application adds a pair and a comment to the same file.
        {
            std::ofstream other(PathFromUtf8(file), std::ios::app);
            other << "# a comment\nco2\tCO\xE2\x82\x82\r\nnotab\nempty\t\n";
        }
        TEST("What another program added is kept", service.SetReplacement("(c)", "\xC2\xA9") &&
                                                   service.GetReplacement("co2") == "CO\xE2\x82\x82" &&
                                                   service.GetReplacements().size() == 7);
        service.SetReplacementListPath("");
        TEST("Another path is another list", service.GetReplacements().empty());
        service.SetReplacementListPath(file);
        TEST("The file brings it back", service.GetReplacements().size() == 7 && service.GetReplacement("mfg") == greeting);
        TEST("A pair is removed", service.RemoveReplacement("ip") && !service.RemoveReplacement("ip") &&
                                  service.GetReplacement("ip").empty() && service.GetReplacements().size() == 6);

        // Which word the character in front of the caret has ended.
        const auto ended = [&service](const std::string& text) {
            SpellCheckText::WordSpan word;
            return service.FindWordToCorrect(text, text.size(), word) ? word.text : std::string();
        };
        TEST("A space ends a word of the list", ended("Danke, mfg ") == "mfg" && ended("mfg\n") == "mfg");
        TEST("So does punctuation", ended("mfg,") == "mfg" && ended("(mfg)") == "mfg" && ended("mfg. ") == "mfg");
        TEST("One with digits, or signs", ended("viel co2 ") == "co2" && ended("(c)") == "(c)" && ended("(c) ") == "(c)");
        TEST("Not in the middle of something else",
             ended("a@mfg ").empty() && ended("/tmp/mfg ").empty() && ended("mfg2 ").empty() && ended("mfg").empty());
        TEST("Other words are found as before", ended("I saw teh ") == "teh");
        SpellCheckText::WordSpan word;
        const std::string located = "\xC3\x9C" "ber\nund (mfg) rest";
        TEST("The word carries its positions",
             service.FindWordToCorrect(located, located.find(" rest"), word) && word.text == "mfg" &&
             word.startByte == located.find("mfg") && word.startChar == 10 && word.lineIndex == 1 &&
             word.columnIndex == 5 && word.byteLength == 3 && word.charLength == 3);

        // Typed.
        std::mutex answersMutex;
        std::vector<SpellAutoCorrection> answers;
        const auto type = [&](const std::string& text, const SpellCheckOptions& options = SpellCheckOptions()) {
            const bool queued = service.QueueAutoCorrection(9201, text, text.size(), options,
                [&answersMutex, &answers](const SpellAutoCorrection& correction) {
                    std::lock_guard<std::mutex> lock(answersMutex);
                    answers.push_back(correction);
                });
            for (int attempt = 0; attempt < 300 && service.HasPendingWork(); ++attempt)
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            std::lock_guard<std::mutex> lock(answersMutex);
            const std::vector<SpellAutoCorrection> found = std::exchange(answers, {});
            return !queued ? std::string("(not queued)") : found.size() == 1 ? found[0].correction : std::string();
        };
        service.SetBackend(std::make_unique<SuggestingSpellBackend>(
            std::set<std::string>{ "the", "and", "correct", "btw" }, hunspellAnswers));
        service.SetAutoCorrectEnabled(false);
        TEST("Nothing is replaced while correcting is off", type("mfg ") == "(not queued)");
        service.SetAutoCorrectEnabled(true);
        TEST("Typed, it is replaced", type("Danke, mfg ") == greeting);
        TEST("Also when the dictionary knows the word", type("btw ") == "by the way");
        TEST("Also a short one, and one with a digit", type("viel co2 ") == "CO\xE2\x82\x82");
        TEST("The dictionary still corrects the others", type("teh ") == "the");
        TEST("GetAutoCorrection says the same", service.GetAutoCorrection("mfg") == greeting);

        service.SetReplacement("gmbh", "Muster gmbh");
        TEST("A replacement that ends in its own word is made once",
             type("die gmbh ") == "Muster gmbh" && type("die Muster gmbh,").empty());
        service.SetReplacement("sig", "Teh Occured");
        TEST("The words of a replacement are the user's own", service.GetAutoCorrection("occured").empty());
        service.RemoveReplacement("sig");
        TEST("Until the pair goes", service.GetAutoCorrection("occured") == "occurred");

        service.QueueCheckText(9201, "dies sind lauter andere Worte teh", SpellCheckOptions());
        TEST("In a text of another language too", type("dies sind lauter andere Worte teh mfg ") == greeting);
        service.QueueCheckText(9201, "the " + greeting + ", " + greeting + " teh", SpellCheckOptions());
        for (int attempt = 0; attempt < 300 && service.HasPendingWork(); ++attempt)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));   // the check in hand
        TEST("Which the words of a replacement do not make it", type("the " + greeting + ", " + greeting + " teh ") == "the");
        SpellCheckOptions code;
        code.shouldSkipRange = [](size_t, size_t) { return true; };
        TEST("Not in code", type("mfg ", code).empty());
        service.CancelContext(9201);

        service.RejectAutoCorrection("mfg");
        TEST("Taken back, it is left alone", type("mfg ") == "(not queued)" || type("mfg ").empty());
        service.SetReplacement("mfg", "Mit freundlichem Gru\xC3\x9F");
        TEST("Until the pair is changed", type("mfg ") == "Mit freundlichem Gru\xC3\x9F");

        // In the menus.
        SpellError misspelled = MakeError("mfg", "mfg");
        misspelled.suggestions = { "mg", "Mit freundlichem Gru\xC3\x9F", "meg" };
        std::string applied;
        std::vector<MenuItemData> items = UltraCanvasSpellChecker::BuildSuggestionMenuItems(
            misspelled, [&applied](const std::string& text) { applied = text; });
        if (!items.empty() && items[0].onClick) items[0].onClick();
        TEST("The suggestion menu offers it first, once",
             applied == "Mit freundlichem Gru\xC3\x9F" && items.size() > 2 && items[1].label == "mg" && items[2].label == "meg");
        TEST("And ends with a way into the list", !items.empty() && items.back().label == "Add to Replacement List...");
        misspelled = MakeError("wich", "wich");
        items = UltraCanvasSpellChecker::BuildSuggestionMenuItems(misspelled, nullptr);
        if (!items.empty() && items.back().onClick) items.back().onClick();
        TEST("With the word and the closest suggestion filled in", openedReplacementList == "[wich|which]");
        const auto listEntry = [](const std::vector<MenuItemData>& menu) {
            return std::find_if(menu.begin(), menu.end(), [](const MenuItemData& item) {
                return item.label == "Replacement List...";
            });
        };
        items = UltraCanvasSpellChecker::BuildSpellCheckMenuItems();
        const auto entry = listEntry(items);
        if (entry != items.end() && entry->onClick) entry->onClick();
        TEST("The spell check menu opens the list", openedReplacementList == "[|]");

        // The menu of an element that checks its own text.
        std::vector<bool> switched;
        int settingsChanged = 0;
        SpellingMenuTarget target;
        target.check = [&switched](bool on) { switched.push_back(on); };
        target.onSettingsChange = [&settingsChanged]() { ++settingsChanged; };
        items = UltraCanvasSpellChecker::BuildSpellingMenuItems(target);
        TEST("An element's spelling menu starts with its switch",
             !items.empty() && items[0].label == "Check spelling" && !items[0].checked && listEntry(items) != items.end());
        if (!items.empty() && items[0].onToggle) items[0].onToggle(true);
        TEST("Which reaches the element", switched == std::vector<bool>{ true });
        TEST("Correcting waits for the checking", items.size() > 1 && !items[1].enabled && items[1].checked);
        target.isChecking = true;
        items = UltraCanvasSpellChecker::BuildSpellingMenuItems(target);
        if (items.size() > 1 && items[1].enabled && items[1].onToggle) items[1].onToggle(false);
        TEST("Switched there, the element hears of it",
             settingsChanged == 1 && !service.GetAutoCorrectOptions().enabled);

        service.onSpellReplacementsChange = nullptr;
        service.SetReplacementListPath("");
        service.SetAutoCorrectEnabled(true);
        std::filesystem::remove_all(folder, ignored);
    }

    // ===== A SPACE IN THE WRONG PLACE =====
    std::cerr << "\n--- A space in the wrong place ---" << std::endl;
    {
        using namespace SpellCheckSpacing;
        // Every word that is one, here; the rest is not.
        const std::set<std::string> english = {
            "more", "intelligent", "the", "he", "to", "of", "in", "a", "i", "it", "is", "and", "sand", "receive", "important",
            "news", "less", "powerful", "for", "head", "forehead", "than", "that", "this", "cells", "with", "base", "don",
            "based", "on", "just", "lot", "platform", "part", "party", "time", "times", "even", "event", "be", "we", "Bob",
            "said", "don't", "know", "cat", "saw", "well", "such", "as", "has", "suc", "one", "an", "other", "another",
            "am", "or", "word", "sword", "at", "comes", "incomes", "input", "forth"};
        const std::set<std::string> german = {"nur", "noch", "und", "die", "der", "das", "Haus", "Hund", "ist", "nicht", "mehr",
                                              "Parity", "Check", "Paritycheck", "wird", "auch", "immer"};
        const auto knows = [](const std::set<std::string>& words) {
            return [&words](const std::string& word) {
                return words.count(word) != 0 || words.count(SpellCheckText::ToLowerAscii(word)) != 0;
            };
        };
        const IsWord isEnglish = knows(english), isGerman = knows(german);
        const auto pair = [&isEnglish](const std::string& first, const std::string& second) {
            const std::vector<Repair> found = RepairPair(first, second, "en-US", isEnglish, Certainty::Correct);
            return found.empty() ? std::string() : found.front().text;
        };
        const auto part = [&isEnglish](const std::string& word) { return PartWord(word, "en-US", isEnglish, Certainty::Correct); };

        TEST("A letter too early", pair("mor", "eintelligent") == "more intelligent");
        TEST("A letter too late", pair("morei", "ntelligent") == "more intelligent");
        TEST("With a capital in front", pair("Mor", "eintelligent") == "More intelligent");
        TEST("One half may be a word by chance", pair("int", "he") == "in the" && pair("lessp", "owerful") == "less powerful");
        const IsWord isProgrammer = [&isEnglish](const std::string& word) { return word == "int" || word == "tot" || isEnglish(word); };
        const std::vector<Repair> bothWords = RepairPair("int", "he", "en-US", isProgrammer, Certainty::Correct);
        TEST("Or both, when what they make is far likelier", bothWords.size() == 1 && bothWords.front().text == "in the" &&
                                                                 RepairPair("tot", "he", "en-US", isProgrammer, Certainty::Correct).size() == 1);
        TEST("An apostrophe goes with its word", pair("don'", "tknow") == "don't know" && pair("don'tk", "now") == "don't know");
        TEST("One word in two", pair("t", "he") == "the" && pair("recei", "ve") == "receive" && pair("T", "he") == "The");
        TEST("Two words that are right stay", pair("the", "cat").empty() && pair("it", "is").empty() && pair("base", "don").empty());
        TEST("So do two that would make one", pair("for", "head").empty() && pair("an", "other").empty());
        TEST("A name keeps its last letter", pair("Walloons", "and").empty());
        TEST("A letter that means something stays", pair("a", "lot").empty() && pair("T", "cells").empty());
        TEST("An 's' has lost its apostrophe, not its place", pair("it", "s").empty());
        TEST("Half a word is left until the rest is there", pair("a", "mor").empty());
        TEST("A letter typed twice is not one of the next word", pair("thiss", "word").empty() && pair("att", "he") == "at the");
        TEST("Digits and signs are left", pair("mor", "e2").empty() && pair("mor-", "e").empty() && pair("", "the").empty());
        TEST("Unknown words that no space helps stay", pair("blorf", "quaz").empty());

        TEST("Two words in one", part("ofthe") == "of the" && part("Ofthe") == "Of the" && part("inthe") == "in the");
        TEST("With a letter that is a word", part("alot") == "a lot");
        TEST("A word is not parted", part("another").empty() && part("the").empty() && part("Bob").empty());
        TEST("Nor one that is closer to another", part("forhead").empty());
        TEST("Nor what is no word in either half", part("blorfthe").empty() && part("OFTHE").empty() && part("ofThe").empty());

        // The menu may be wrong, so it says more.
        const auto offered = [&isEnglish](const std::string& first, const std::string& second) {
            std::string all;
            for (const Repair& repair : RepairPair(first, second, "en-US", isEnglish, Certainty::Suggest)) all += "[" + repair.text + "]";
            return all;
        };
        TEST("The menu is offered the sure ones first", offered("mor", "eintelligent") == "[more intelligent]");
        TEST("And nothing for words that are right", offered("the", "cat").empty());
        TEST("Nor what is only likely by a hair", offered("thiss", "word").empty());
        TEST("What may be two words is known", PartWord("itcomes", "en-US", isEnglish, Certainty::Correct).empty() &&
                                                   PartWord("itcomes", "en-US", isEnglish, Certainty::Suggest) == "it comes" &&
                                                   PartWord("asa", "en-US", isEnglish, Certainty::Suggest) == "as a");

        // Other languages.
        const auto pairIn = [](const std::string& language, const IsWord& isWord, const std::string& first, const std::string& second) {
            const std::vector<Repair> found = RepairPair(first, second, language, isWord, Certainty::Correct);
            return found.empty() ? std::string() : found.front().text;
        };
        TEST("In German", pairIn("de-DE", isGerman, "nu", "rnoch") == "nur noch" && pairIn("de_AT", isGerman, "derH", "und") == "der Hund" &&
                              PartWord("istnicht", "de", isGerman, Certainty::Correct) == "ist nicht");
        TEST("Where any two words make one, an unlisted one is not made", pairIn("de", isGerman, "Parity", "check").empty());
        const IsWord isAnything = [](const std::string&) { return true; };
        TEST("English in a Spanish text is left", pairIn("es-ES", isAnything, "such", "as").empty() && PartWord("based", "es", isEnglish, Certainty::Correct).empty());
        TEST("Without a list only two halves that are no words are put right",
             pairIn("eo", isEnglish, "mor", "eintelligent") == "more intelligent" && pairIn("eo", isEnglish, "recei", "ve") == "receive" &&
                 pairIn("eo", isEnglish, "int", "he").empty() && PartWord("ofthe", "eo", isEnglish, Certainty::Correct).empty());

        // The lists themselves.
        TEST("English and its regions share a list",
             CommonWords::ForLanguage("en-GB").GetRank("the") == 1 && &CommonWords::ForLanguage("en_US") == &CommonWords::ForLanguage("EN"));
        TEST("Norwegian goes by three names", !CommonWords::ForLanguage("no").IsEmpty() && !CommonWords::ForLanguage("nn-NO").IsEmpty());
        TEST("A language without one has none", CommonWords::ForLanguage("eo").IsEmpty() && CommonWords::ForLanguage("").IsEmpty());
        bool allThere = commonWordListCount >= 27;
        for (size_t i = 0; i < commonWordListCount; ++i) {
            const CommonWords words(&commonWordLists[i]);
            const std::string all = commonWordLists[i].words;
            const std::string rarest = all.substr(all.rfind(' ') + 1);
            if (words.GetRank(all.substr(0, all.find(' '))) != 1 || words.GetRank(rarest) != 3000) allThere = false;
        }
        TEST("Every list has its 3000 words", allThere);

        // ----- As they are typed -----
        std::set<std::string> dictionary = english;
        for (const char* word : {"More", "The", "In", "Mor"}) dictionary.insert(word);
        dictionary.erase("Mor");
        service.SetBackend(std::make_unique<SuggestingSpellBackend>(
            dictionary, std::map<std::string, std::vector<std::string>>{
                            {"importantn", {"important"}}, {"teh", {"the"}}, {"mor", {"mot", "nor", "more"}}, {"ofthe", {"often", "of the"}},
                            {"itcomes", {"incomes", "it comes"}}, {"asa", {"Asa", "ass"}}}));
        service.ClearRejectedAutoCorrections();
        service.SetAutoCorrectEnabled(true);
        std::mutex answersMutex;
        std::vector<SpellAutoCorrection> answers;
        const auto type = [&](const std::string& text, const SpellCheckOptions& options = SpellCheckOptions()) {
            service.QueueAutoCorrection(9301, text, text.size(), options, [&](const SpellAutoCorrection& correction) {
                std::lock_guard<std::mutex> lock(answersMutex);
                answers.push_back(correction);
            });
            for (int attempt = 0; attempt < 300 && service.HasPendingWork(); ++attempt)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            std::this_thread::sleep_for(std::chrono::milliseconds(20));   // the word in hand
            std::lock_guard<std::mutex> lock(answersMutex);
            const std::vector<SpellAutoCorrection> found = std::exchange(answers, {});
            return found.empty() ? SpellAutoCorrection() : found.front();
        };
        SpellAutoCorrection found = type("this is mor eintelligent ");
        TEST("Typed, both words are corrected", found.correction == "more intelligent" && found.error.word == "mor eintelligent");
        TEST("With where they stand", found.error.startByte == 8 && found.error.byteLength == 16 && found.error.startChar == 8 &&
                                          found.error.charLength == 16 && found.error.lineIndex == 0 && found.error.columnIndex == 8);
        TEST("An element finds them again after more has been typed",
             SpellCheckText::RelocateError(found.error, found.text, "this is mor eintelligent th") && found.error.startByte == 8);
        TEST("But not once they were changed", !SpellCheckText::RelocateError(found.error, found.text, "this is more eintelligent th"));
        TEST("At a full stop too", type("it is mor eintelligent.\n").correction == "more intelligent");
        TEST("However short the second half is", type("I recei ve ").correction == "receive");
        TEST("One word in two", type("it is t he ").correction == "the");
        TEST("Two words in one", type("one ofthe ").correction == "of the");
        TEST("Not over a comma, a line or two spaces", type("mor, eintelligent ").correction.empty() && type("mor\neintelligent ").correction.empty() &&
                                                           type("mor  eintelligent ").correction.empty());
        TEST("Nor when there is nothing in front", type("he ").correction.empty() && type("(he ").correction.empty());
        TEST("Behind a bracket or a quote it is", type("(mor eintelligent ").correction == "more intelligent");

        // The first half is a word of its own when the space is typed, and
        // corrected as one before the second comes.
        TEST("The first half by itself", type("it is importantn ").correction == "important");
        found = type("it is important ews ");
        TEST("Is remembered as it was typed", found.correction == "important news" && found.error.word == "important ews");
        // So is one that has been parted too early.
        TEST("Two words by itself", type("Process andi ").correction == "and i");
        found = type("Process and i nput ");
        TEST("Until the rest of the second comes", found.correction == "and input" && found.error.word == "and i nput" &&
                                                       found.error.startByte == 8 && found.error.charLength == 10);
        TEST("Half a word may look like the end of the one before", type("so for th ").correction == "forth");
        found = type("so forth e ");
        TEST("And goes to the next as well", found.correction == "for the" && found.error.word == "forth e");
        type("so for th ");
        TEST("Not for a word that is one", type("so forth cat ").correction.empty());
        TEST("Not corrected to one word when two are as likely", type("When itcomes ").correction.empty() && type("used asa ").correction.empty());
        type("teh ");
        TEST("One corrected rightly is left", type("the cat ").correction.empty());

        service.RejectAutoCorrection("mor eintelligent");
        TEST("Taken back, it is not made again", type("mor eintelligent ").correction.empty());
        TEST("And both stay marked", service.CheckText("mor eintelligent").size() == 2);
        service.ClearRejectedAutoCorrections();
        service.IgnoreWord("mor");
        TEST("A word of the user's is not taken apart", type("mor eintelligent ").correction.empty());
        service.ClearIgnoredWords();
        SpellCheckOptions code;
        code.shouldSkipRange = [](size_t startByte, size_t) { return startByte == 0; };
        TEST("Nor is code", type("mor eintelligent ", code).correction.empty());
        SpellAutoCorrectOptions words;
        words.enabled = true;
        words.correctSpaces = false;
        service.SetAutoCorrectOptions(words);
        TEST("All of it can be switched off", type("mor eintelligent ").correction.empty() && type("one ofthe ").correction != "of the" &&
                                                  type("t he ").correction.empty());
        service.SetAutoCorrectOptions(SpellAutoCorrectOptions());

        // ----- In the menu -----
        const std::string text = "it is mor eintelligent, ofthe";
        std::vector<SpellError> errors = service.CheckText(text);
        TEST("A check says what stands beside a word",
             errors.size() == 3 && errors[0].wordBefore == "is" && errors[0].wordAfter == "eintelligent" &&
                 errors[1].wordBefore == "mor" && errors[1].wordAfter.empty() && errors[2].wordBefore.empty());
        errors.resize(3);
        std::string applied;
        const auto apply = [&applied](const SpellError& replaced, const std::string& replacement) {
            applied = std::to_string(replaced.startByte) + "+" + std::to_string(replaced.byteLength) + " " + replaced.word + ">" + replacement;
        };
        const auto pick = [&applied](const std::vector<MenuItemData>& menu, const std::string& label) {
            applied.clear();
            for (size_t i = 0; i < menu.size(); ++i) {
                if (menu[i].label != label || !menu[i].onClick) continue;
                menu[i].onClick();
                return static_cast<int>(i);
            }
            return -1;
        };
        std::vector<MenuItemData> menu = UltraCanvasSpellChecker::BuildCorrectionMenuItems(errors[0], apply);
        TEST("The menu of the first half offers both first",
             pick(menu, "more intelligent") == 0 && applied == "6+16 mor eintelligent>more intelligent");
        TEST("Then its own words, for it alone", pick(menu, "nor") > 0 && applied == "6+3 mor>nor");
        menu = UltraCanvasSpellChecker::BuildCorrectionMenuItems(errors[1], apply);
        TEST("So does the menu of the second", pick(menu, "more intelligent") == 0 && applied == "6+16 mor eintelligent>more intelligent");
        TEST("Without '(no suggestions)' below", pick(menu, "(no suggestions)") == -1);
        menu = UltraCanvasSpellChecker::BuildCorrectionMenuItems(errors[2], apply);
        TEST("Two words in one come first", pick(menu, "of the") == 0 && applied == "24+5 ofthe>of the");
        menu = UltraCanvasSpellChecker::BuildSuggestionMenuItems(errors[0], [&applied](const std::string& chosen) { applied = chosen; });
        TEST("The menu for one word keeps to it", pick(menu, "more intelligent") == -1 && pick(menu, "nor") >= 0 && applied == "nor");

        // The words beside it move with it, and are forgotten once they change.
        std::vector<SpellError> moved = errors;
        SpellCheckText::RebaseErrors(moved, text, "And " + text);
        TEST("An edit further up moves both", moved.size() == 3 && moved[0].startByte == 10 && moved[0].wordAfter == "eintelligent");
        moved = errors;
        SpellCheckText::RebaseErrors(moved, text, "it is mor intelligent, ofthe");
        TEST("One beside it parts them", moved.size() == 2 && moved[0].word == "mor" && moved[0].wordAfter.empty() && moved[0].wordBefore == "is");
        service.CancelContext(9301);
        service.SetAutoCorrectEnabled(true);
    }

    // The word just typed does not wait for a long check: it is looked up
    // between two of the check's words.
    {
        class CorrectingGate : public GatedSpellBackend {
        public:
            std::vector<std::string> GetSuggestions(const std::string&, int) override { return { "sentence" }; }
        };
        auto gatedBackend = std::make_unique<CorrectingGate>();
        CorrectingGate* gate = gatedBackend.get();
        service.SetBackend(std::move(gatedBackend));

        std::string document;
        for (int i = 0; i < 2000; ++i) document += "word another ";
        std::atomic<bool> corrected{ false };
        std::atomic<bool> checkWasRunning{ false };
        service.QueueCheckText(9101, document, SpellCheckOptions());
        TEST("The worker starts on the document", gate->WaitUntilEntered());
        service.QueueAutoCorrection(9102, "a sentance ", 11, SpellCheckOptions(),
                                    [&corrected, &checkWasRunning, &service](const SpellAutoCorrection&) {
                                        SpellCheckResult result;
                                        checkWasRunning = !service.TryTakeResult(9101, result);
                                        corrected = true;
                                    });
        gate->Open();
        for (int attempt = 0; attempt < 300 && !corrected; ++attempt)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        TEST("A correction does not wait for a long check", corrected && checkWasRunning);

        // Cancelled before the worker came to it.
        service.CancelContext(9101);
        service.CancelContext(9102);

        // The first word of a German text, with the English dictionary in use.
        class DanceBackend : public LexiconSpellBackend {
        public:
            using LexiconSpellBackend::LexiconSpellBackend;
            std::vector<std::string> GetSuggestions(const std::string& word, int) override {
                if (word == "danke") return { "dance" };
                if (word == "sentance") return { "sentence" };
                return {};
            }
        };
        service.SetBackend(std::make_unique<DanceBackend>(std::map<std::string, std::set<std::string>>{
            { "en-US", { "dance", "a", "sentence", "we", "meet", "today", "then", "go", "home" } },
            { "de-DE", { "danke", "wir", "treffen", "uns" } } }));
        service.SetLanguage("en-US");
        const auto correctionOf = [&service](const std::string& text) {
            std::mutex answerMutex;
            std::string answer;
            service.QueueAutoCorrection(9103, text, text.size(), SpellCheckOptions(),
                [&answerMutex, &answer](const SpellAutoCorrection& correction) {
                    std::lock_guard<std::mutex> lock(answerMutex);
                    answer = correction.correction;
                });
            for (int attempt = 0; attempt < 300 && service.HasPendingWork(); ++attempt)
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            service.CancelContext(9103);
            std::lock_guard<std::mutex> lock(answerMutex);
            return answer;
        };
        SpellLanguageDetectionOptions detection;
        detection.minimumWords = 4;
        service.SetLanguageDetectionOptions(detection);
        TEST("With one language only, a word of another is a slip", correctionOf("danke ") == "dance");
        detection.enabled = true;
        service.SetLanguageDetectionOptions(detection);
        TEST("Where languages are looked for, a word another one knows stays", correctionOf("danke ").empty());
        TEST("The dictionary in use is still the same", service.GetLanguage() == "en-US");
        TEST("A word none of them knows is corrected", correctionOf("a sentance ") == "sentence");
        TEST("So is every word once there is enough to tell the language",
             correctionOf("we meet today then go home danke ") == "dance");
        service.SetLanguageDetectionOptions(SpellLanguageDetectionOptions());
        service.SetAutoCorrectEnabled(false);
    }

    // ===== THE SHORTCUT =====
    std::cerr << "\n--- The suggestion shortcut ---" << std::endl;
    {
        UCEvent press;
        press.type = UCEventType::KeyDown;
        press.virtualKey = UCKeys::F7;
        TEST("F7 is the shortcut", service.IsSuggestionShortcut(press));
        TEST("And is called so", service.GetSuggestionShortcut().ToText() == "F7");
        press.shift = true;
        TEST("With another modifier it is another key", !service.IsSuggestionShortcut(press));
        press.shift = false;
        press.type = UCEventType::KeyUp;
        TEST("Letting it go is not a press", !service.IsSuggestionShortcut(press));

        SpellSuggestionShortcut own;
        own.key = UCKeys::Period;
        own.ctrl = true;
        service.SetSuggestionShortcut(own);
        press.type = UCEventType::KeyDown;
        TEST("An application's own replaces it", !service.IsSuggestionShortcut(press));
        press.virtualKey = UCKeys::Period;
        press.ctrl = true;
        TEST("And works", service.IsSuggestionShortcut(press) && own.ToText() == "Ctrl+.");

        own = SpellSuggestionShortcut();
        own.key = UCKeys::Unknown;
        service.SetSuggestionShortcut(own);
        press = UCEvent();
        press.type = UCEventType::KeyDown;
        TEST("None at all matches no key, not even an unknown one", !service.IsSuggestionShortcut(press));
        service.SetSuggestionShortcut(SpellSuggestionShortcut());
    }

    // ===== SHUTDOWN =====
    // Regression: clearing workerRunning outside jobMutex let the worker miss
    // the notify and block forever, so this call would hang instead of return.
    std::cerr << "\n--- Shutdown ---" << std::endl;
    service.Shutdown();
    TEST("Shutdown completes without deadlock", !service.IsInitialized());

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "  " << (testCount - failCount) << "/" << testCount << " passed";
    if (skipCount > 0) std::cerr << ", " << skipCount << " skipped";
    std::cerr << std::endl;
    std::cerr << "========================================" << std::endl;

    return failCount == 0 ? 0 : 1;
}
