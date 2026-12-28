// include/UltraCanvasSpellChecker.h
// Cross-platform spell checking service with runtime language switching and menu integration
// Version: 1.8.0 - SortByCloseness takes the language: a common word before a rare one as close;
//                  the same letters in another order are one slip
// Version: 1.7.1 - a new text's words are not judged by the check of the text it replaced
// Version: 1.7.0 - a space in the wrong place: "mor eintelligent", "t he", "ofthe" - corrected as
//                  typed (SpellAutoCorrectOptions::correctSpaces), offered in the menu
//                  (BuildCorrectionMenuItems); SpellError says which words stand next to it
// Version: 1.6.1 - suggestions for a hyphenated word keep its other half
// Version: 1.6.0 - suggestions closest first (SpellCheckText::SortByCloseness); the user's own
//                  replacement list (SetReplacement, SpellReplacement), FindWordToCorrect
// Version: 1.5.0 - words are corrected once they are typed (SpellAutoCorrectOptions,
//                  QueueAutoCorrection, GetAutoCorrection) and the key that opens
//                  the suggestions at a misspelled word (SpellSuggestionShortcut)
// Version: 1.4.0 - GetDictionaryGeneration: an element that keeps results by word or text sees when they are stale
// Version: 1.3.0 - SpellCheckStyle::FromTheme: the marks from the theme (danger, the accent)
// Version: 1.2.0 - automatic language detection (DetectLanguage, SpellLanguageDetectionOptions)
// Version: 1.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasTheme.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasMenu.h"
#include "ISpellCheckBackend.h"

#include <string>
#include <vector>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <functional>
#include <condition_variable>
#include <unordered_map>
#include <unordered_set>

namespace UltraCanvas {

// ===== SPELL CHECK ENUMS =====
// NOTE: no value is named "None" - X11 defines None as a macro (Rule 3).

enum class SpellCheckMode {
    Disabled,      // No checking at all
    AsYouType,     // Re-check after each edit, debounced, on the worker thread
    OnDemand       // Only when CheckNow() is called by the host application
};

enum class SpellErrorKind {
    Misspelled,        // Word not found in dictionary
    RepeatedWord,      // "the the"
    Capitalization     // Sentence not capitalised (reserved, backend dependent)
};

enum class SpellErrorMarkStyle {
    WavyUnderline,     // Classic red squiggle
    DottedUnderline,
    SolidUnderline,
    Highlight          // Tinted background behind the word
};

// ===== SPELL ERROR =====
// Offsets are given three ways so both TextInput (byte/char based) and
// TextArea (line/column based) can consume the same result without conversion.
struct SpellError {
    size_t startByte = 0;      // Byte offset into the checked text
    size_t byteLength = 0;     // Length in bytes
    size_t startChar = 0;      // UTF-8 codepoint offset into the checked text
    size_t charLength = 0;     // Length in codepoints
    int lineIndex = -1;        // 0-based line, -1 when text has no newlines
    int columnIndex = -1;      // 0-based codepoint column within that line
    std::string word;
    SpellErrorKind kind = SpellErrorKind::Misspelled;
    std::vector<std::string> suggestions;   // Empty unless fetchSuggestions was set
    // The words next to it, where one space is all there is between them: a
    // misspelled word may be the half of two ("mor eintelligent").
    std::string wordBefore;
    std::string wordAfter;

    bool ContainsByte(size_t byteOffset) const {
        return byteOffset >= startByte && byteOffset < startByte + byteLength;
    }
};

// ===== CHECK OPTIONS =====
struct SpellCheckOptions {
    bool skipWordsWithDigits = true;      // "abc123", "H2O"
    bool skipUpperCaseWords = true;       // "HTTP", "UTF"
    bool skipMixedCaseWords = true;       // "camelCase", "UltraCanvas"
    bool skipUrlsAndEmails = true;        // http://..., name@host
    bool skipWordsWithUnderscore = true;  // snake_case identifiers
    bool detectRepeatedWords = true;      // "the the"
    bool fetchSuggestions = false;        // Pre-fill suggestions (slow - use lazily instead)
    int maxSuggestions = 8;
    int minimumWordLength = 2;            // Single letters are never flagged

    // Optional veto hook. Return true to skip the byte range [start, start+len).
    // UltraTexter uses this to skip fenced code, inline code, links and math
    // without the spell module needing to know anything about markdown.
    //
    // THREADING: invoked on the spell worker thread, never on the render
    // thread. It must not touch element state that the render thread mutates -
    // capture an immutable snapshot when the options are built instead.
    std::function<bool(size_t /*startByte*/, size_t /*byteLength*/)> shouldSkipRange;
};

// ===== ASYNC RESULT =====
struct SpellCheckResult {
    uint64_t contextId = 0;      // Caller-supplied element identity
    uint64_t jobId = 0;          // Monotonic, lets callers discard stale results
    std::string languageCode;    // Language the check actually ran with
    std::vector<SpellError> errors;

    // Words that were looked up in the dictionary (the skipped ones - too
    // short, URLs, identifiers, ... - are not counted) and how many of those
    // were misspelled. Their ratio is what automatic detection keys on.
    int checkedWordCount = 0;
    int misspelledCount = 0;

    // Set only when automatic language detection is on, this check flagged
    // more words than SpellLanguageDetectionOptions::triggerErrorRate allows,
    // and another installed dictionary fits the text well enough. The service
    // never switches by itself: the host decides, normally by calling
    // SetLanguage(suggestedLanguage).
    std::string suggestedLanguage;
    double suggestedLanguageErrorRate = 0.0;
};

// ===== AUTOMATIC LANGUAGE DETECTION =====
// When most words of a text are flagged, the likeliest explanation is that it
// is written in another language than the dictionary in use. The worker then
// re-checks a sample of the words against every other installed language and
// suggests the one that flags the fewest - provided it flags fewer than
// acceptErrorRate. Off by default.
struct SpellLanguageDetectionOptions {
    bool enabled = false;
    double triggerErrorRate = 0.70;   // more misspelled than this starts a detection
    // The best dictionary must flag fewer than this. Not lower: names, brands
    // and technical terms are in no dictionary, so real text in the right
    // language routinely has a tenth of its words flagged.
    double acceptErrorRate = 0.15;
    int minimumWords = 10;            // fewer checked words never start a detection
    int maximumSampleWords = 300;     // words looked up per candidate dictionary
};

struct SpellLanguageGuess {
    std::string languageCode;   // best-fitting dictionary, empty when none could be tried
    double errorRate = 1.0;     // share of the sampled words it flags
    int sampledWords = 0;       // words the guess is based on
};

// ===== AUTOMATIC CORRECTION =====
// A misspelled word is replaced as soon as it has been typed - at the space,
// line break or closing punctuation after it - when there is no doubt what was
// meant: "teh" becomes "the", "dont" becomes "don't". One switch for every
// element, like the dictionary. Off by default.
//
// "No doubt" is decided by SpellCheckText::CorrectionDistance: no other
// suggestion is as close as the correction, the dictionary puts it first (or
// it is closer by far), and it is within maximumDistance of what was typed.
// Are several as close, the one that is far more common is meant ("wierd":
// "weird", not "wired"), or where none of them is common the only one with the
// letters that were typed. A rare word is left to the user where a common one is
// nearly as close ("fiter"). The typed letters in another order over up to four places are one
// slip: "dymanic" becomes "dynamic".
// Words of up to four letters, capitalised ones (a name, more often than not)
// and those that may be two words run together get half a point at most, so
// "Lenz" does not become "Lens" nor "frontend" "fronted"; and a capitalised
// word never loses a letter ("Zimmermann", "Weiss"). Words the checker skips -
// URLs, identifiers, capitals, words with digits - and ignored ones are never
// corrected.
//
// Two words are corrected together where the space between them is in the
// wrong place: "mor eintelligent" becomes "more intelligent", "t he" "the";
// and "ofthe" becomes "of the". "No doubt" is that the words this gives are a
// thousand times as common as the ones typed, which needs the common words of
// the language (27 have them: SpellCheckCommonWords.cpp). In another language
// only two halves that both are no words are put right.
struct SpellAutoCorrectOptions {
    bool enabled = false;
    int minimumWordLength = 3;       // shorter words are left as typed
    double maximumDistance = 1.0;    // one wrong, missing or extra letter; 0.5: two letters swapped
    bool correctSpaces = true;       // a space too early, too late, in a word or missing
};

// What QueueAutoCorrection hands back.
struct SpellAutoCorrection {
    uint64_t contextId = 0;
    std::string text;         // the text the word was found in, as it was queued
    SpellError error;         // the word as typed, and where it stands in `text`; two words with the
                              // space between them where that is what is corrected
    std::string correction;   // what belongs there
};

// ===== REPLACEMENT LIST =====
// The user's own pairs, applied where words are corrected as they are typed:
// "mfg" becomes "Mit freundlichen Grüßen". One list for every application of
// the user's, kept beside the user dictionary.
struct SpellReplacement {
    std::string typed;         // without white space: "mfg", "co2", "(c)"
    std::string replacement;   // one line of text
};

// ===== SUGGESTION SHORTCUT =====
// The key that opens the context menu with the suggestions at a misspelled
// word, to pick one without the mouse: F7, the spelling key of word
// processors, unless the application chooses another. UCKeys::Unknown: none.
struct SpellSuggestionShortcut {
    UCKeys key = UCKeys::F7;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    bool meta = false;

    // True when `event` is a press of exactly this combination.
    bool Matches(const UCEvent& event) const {
        return key != UCKeys::Unknown && event.type == UCEventType::KeyDown && event.virtualKey == key &&
               event.ctrl == ctrl && event.shift == shift && event.alt == alt && event.meta == meta;
    }
    // As a menu item shows it: "F7", "Ctrl+Shift+S". Empty for a key without
    // a printable name, and for none.
    std::string ToText() const;
};

// ===== VISUAL STYLE =====
struct SpellCheckStyle {
    SpellErrorMarkStyle markStyle = SpellErrorMarkStyle::WavyUnderline;
    Color markColor = Color(220, 38, 38, 255);       // Misspelling
    Color repeatedWordColor = Color(37, 99, 235, 255); // Repeated word
    Color highlightColor = Color(220, 38, 38, 40);   // Used by Highlight style
    float waveAmplitude = 1.6f;    // Peak height of the squiggle in px
    float waveLength = 4.0f;       // Horizontal px per half-cycle
    float strokeWidth = 1.3f;
    float verticalOffset = 1.0f;   // px below the text baseline box

    Color ColorForKind(SpellErrorKind kind) const {
        return (kind == SpellErrorKind::RepeatedWord) ? repeatedWordColor : markColor;
    }

    // The theme's roles over a base's own mark style and metrics: danger
    // for a misspelling and its highlight, the accent for a repeated word.
    // The checker is shared, not an element: a host that follows the theme
    // sets this from its own ApplyTheme
    static SpellCheckStyle FromTheme(const UltraCanvasTheme& theme, const SpellCheckStyle& base) {
        SpellCheckStyle s = base;
        s.markColor = theme.roles.danger;
        s.repeatedWordColor = theme.roles.accent;
        s.highlightColor = theme.roles.danger.WithAlpha(base.highlightColor.a);
        return s;
    }
    static SpellCheckStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, SpellCheckStyle()); }
    static SpellCheckStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// ===== MENU BUILD OPTIONS =====
struct SpellMenuOptions {
    std::string menuLabel = "Spell Check";
    std::string enableLabel = "Enable Spell Check";
    std::string addToDictionaryLabel = "Add to Dictionary...";
    std::string recheckLabel = "Recheck Document";
    std::string autoCorrectLabel;         // empty: "Correct Spelling as You Type", in the user's language
    std::string noDictionaryLabel = "(no dictionaries installed)";
    bool showEnableToggle = true;
    bool showLanguageList = true;
    bool showDictionaryActions = true;
    bool showAutoCorrectToggle = true;    // the switch of SpellAutoCorrectOptions
    bool showReplacementList = true;      // "Replacement List...", which opens the user's own pairs
    bool useNativeLanguageNames = true;   // "Deutsch" instead of "German"
    std::string iconPath;                 // Optional icon for the submenu
};

namespace SpellCheckText { struct WordSpan; }   // below, with the text utilities

// What BuildSpellingMenuItems needs to know of the element, or the document,
// whose spelling the menu is about. The functions may outlive it: they are
// called when an entry is chosen.
struct SpellingMenuTarget {
    bool isChecking = false;                   // its spelling is checked now
    std::function<void(bool on)> check;        // the user switched that on or off
    std::function<void()> onSettingsChange;    // correcting or detection was switched: check again, remember it
};

// ===== SPELL CHECKER SERVICE =====
// Singleton. Owns the backend, the user dictionary, the ignore list and one
// worker thread. All public methods are safe to call from the render thread.
class UltraCanvasSpellChecker {
public:
    static UltraCanvasSpellChecker& Instance();

    // ===== LIFECYCLE =====
    // Whether spelling can be checked: starts the service when it is not
    // running, with checking as the user types on. False when this system has
    // no backend or no dictionary (ShowSpellCheckUnavailable says so).
    bool MakeReady();

    // Selects the native backend for the current platform and falls back to
    // Hunspell when that fails. Safe to call more than once.
    bool Initialize();
    void Shutdown();
    bool IsInitialized() const;

    // Replaces the active backend. Ownership is transferred.
    void SetBackend(std::unique_ptr<ISpellCheckBackend> backend);
    std::string GetBackendName() const;

    // ===== LANGUAGE MANAGEMENT =====
    std::vector<SpellLanguageInfo> GetAvailableLanguages() const;
    bool SetLanguage(const std::string& languageCode);
    std::string GetLanguage() const;
    SpellLanguageInfo GetLanguageInfo(const std::string& languageCode) const;

    // Picks a sensible startup language from LANG / LC_ALL, then from what the
    // backend says the platform is set to, falling back to the first available
    // dictionary.
    std::string DetectPreferredLanguage() const;

    // The language to start in where there is a dictionary for it, in place of
    // the desktop's: the one a program remembered. Said before the service
    // starts, which nothing here does - a program can say it with its spelling
    // turned off, and whatever turns it on later starts in it.
    void SetPreferredLanguage(const std::string& languageCode);

    // Maps a language code onto the way the active backend spells it, so a code
    // out of a settings file ("en_US") still selects the enumerated dictionary
    // ("en-US"). Returns the input unchanged when nothing in the list matches.
    std::string ResolveAvailableLanguageCode(const std::string& requested) const;

    // ===== MODE =====
    void SetMode(SpellCheckMode mode);
    SpellCheckMode GetMode() const;
    bool IsEnabled() const;

    // ===== SYNCHRONOUS CHECKING =====
    bool IsCorrect(const std::string& word) const;
    // The words the dictionary offers for `word`, the closest to it first
    // (SpellCheckText::SortByCloseness). For a hyphenated word they are whole:
    // "cross-platform" for "cross-platfrom", never "platform" alone.
    std::vector<std::string> GetSuggestions(const std::string& word, int maxCount = 8) const;
    std::vector<SpellError> CheckText(const std::string& text,
                                      const SpellCheckOptions& options = SpellCheckOptions()) const;

    // ===== LANGUAGE DETECTION =====
    // Checks up to maximumSampleWords of the text's checkable words against
    // each installed language (one dictionary per base language, so en-US and
    // en-GB are not both tried) and returns the one that flags the fewest. The
    // current language is tried first and wins ties. The active language is
    // left as it was. Synchronous and slow - every candidate dictionary is
    // loaded - so call it off the UI thread; the worker does when automatic
    // detection is on.
    SpellLanguageGuess DetectLanguage(const std::string& text,
                                      const SpellCheckOptions& options = SpellCheckOptions(),
                                      int maximumSampleWords = 300) const;

    void SetLanguageDetectionOptions(const SpellLanguageDetectionOptions& options);
    SpellLanguageDetectionOptions GetLanguageDetectionOptions() const;

    // ===== ASYNCHRONOUS CHECKING =====
    // Queues text for the worker thread. A pending job for the same contextId
    // is replaced, so fast typing never builds a backlog. Returns the job id.
    uint64_t QueueCheckText(uint64_t contextId,
                            const std::string& text,
                            const SpellCheckOptions& options = SpellCheckOptions());

    // Called from the render thread, once per frame. Returns false when nothing
    // finished for that context. Mirrors the markdown prescan drain pattern.
    bool TryTakeResult(uint64_t contextId, SpellCheckResult& outResult);
    void CancelContext(uint64_t contextId);
    bool HasPendingWork() const;

    // Called once a result for `contextId` has been published, so a caller that
    // only drains while rendering knows a frame is now worth drawing. Without
    // it a check that finishes after the edit's repaint would sit undelivered
    // until something unrelated caused the element to redraw.
    //
    // THREADING: invoked on the worker thread. It must be cheap and thread
    // safe - marshal to the UI thread rather than touching element state, and
    // guard against the caller having been destroyed in the meantime.
    // Passing an empty function clears the registration; CancelContext also
    // clears it.
    void SetContextNotifier(uint64_t contextId, std::function<void()> notifier);

    // ===== AUTOMATIC CORRECTION =====
    // The elements call QueueAutoCorrection as their text is typed, so an
    // application only has to switch this on. Changing `enabled` calls
    // onSpellAutoCorrectChange.
    void SetAutoCorrectOptions(const SpellAutoCorrectOptions& options);
    SpellAutoCorrectOptions GetAutoCorrectOptions() const;
    void SetAutoCorrectEnabled(bool enabled);
    // Switched on, and the checker itself is running.
    bool IsAutoCorrectEnabled() const;

    // What `word` would be corrected to, or an empty string: what the
    // replacement list has for it, else the dictionary's word. Empty when it is spelled
    // correctly, it is one the checker skips, a correction of it was rejected,
    // or it is not certain what was meant. Answers whether or not correcting
    // is switched on. Synchronous and slow (the dictionary works out its
    // suggestions) - use QueueAutoCorrection while the user types.
    std::string GetAutoCorrection(const std::string& word) const;

    // An element calls this after each character the user types, with the text
    // and the caret behind that character. When the character has completed a
    // word (FindWordToCorrect), the word is looked up on the
    // worker thread, ahead of any queued check, and `onCorrection` is called
    // when it is to be replaced - never otherwise. With the word before it,
    // when the space between the two is in the wrong place: `error` then covers
    // both. Returns whether a word was queued. `options` are the ones the element checks with, so what is
    // skipped there (code, links) is not corrected either; and while most of
    // a context's words are flagged - the text is in another language than
    // the dictionary - none is corrected.
    //
    // The text may have changed by the time the answer arrives:
    // SpellCheckText::RelocateError finds the word again. Replace it as an
    // undo step of its own, and call RejectAutoCorrection when that step is
    // undone.
    //
    // THREADING: `onCorrection` is invoked on the worker thread, under the
    // same terms as SetContextNotifier's function. CancelContext drops what is
    // still queued.
    bool QueueAutoCorrection(uint64_t contextId,
                             const std::string& text,
                             size_t caretByte,
                             const SpellCheckOptions& options,
                             std::function<void(const SpellAutoCorrection&)> onCorrection);

    // The user took a correction back, so this word means what it says: it is
    // not corrected again until the program ends. It stays marked - ignoring
    // it is a separate decision. `reject` false takes that back, for an undone
    // step that is redone.
    void RejectAutoCorrection(const std::string& word, bool reject = true);
    bool IsAutoCorrectionRejected(const std::string& word) const;
    void ClearRejectedAutoCorrections();

    // The word that the character in front of the caret has completed and that
    // QueueAutoCorrection would look at: one of the replacement list, which may
    // hold digits and signs ("co2", "(c)"), or the one
    // SpellCheckText::FindCompletedWord finds. An element asks this before it
    // goes to any trouble: most keys complete no word.
    bool FindWordToCorrect(const std::string& text, size_t caretByte, SpellCheckText::WordSpan& outWord) const;

    // ===== REPLACEMENT LIST =====
    // A word typed as `typed` is replaced by `replacement` where words are
    // corrected as they are typed, whatever the dictionary says about it, and
    // the suggestion menu offers it first. A pair in lower case also answers a
    // capital at the start of a sentence, which the replacement then gets
    // ("Teh": "The"); "MFG" is not "mfg". Undoing a replacement leaves that
    // word alone until the program ends, as with any other correction.
    //
    // Saved at once. False when nothing was changed: `typed` has white space in
    // it (CanBeReplaced), `replacement` is empty, more than one line or the same.
    bool SetReplacement(const std::string& typed, const std::string& replacement);
    bool RemoveReplacement(const std::string& typed);
    std::vector<SpellReplacement> GetReplacements() const;   // in alphabetical order of what is typed
    // What `word` is replaced by, with its capital; empty when it is not.
    std::string GetReplacement(const std::string& word) const;
    static bool CanBeReplaced(const std::string& typed);

    // The list's file: "ReplacementList.txt" beside the user dictionary, a pair
    // a line with a tab between. Setting the path reads the list there.
    void SetReplacementListPath(const std::string& filePath);
    std::string GetReplacementListPath() const;
    bool LoadReplacementList();
    bool SaveReplacementList() const;

    // ===== SUGGESTION SHORTCUT =====
    // The key every element with spell checking opens its suggestions by.
    void SetSuggestionShortcut(const SpellSuggestionShortcut& shortcut);
    SpellSuggestionShortcut GetSuggestionShortcut() const;
    bool IsSuggestionShortcut(const UCEvent& event) const;

    // ===== DICTIONARY MANAGEMENT =====
    bool AddToUserDictionary(const std::string& word);
    bool RemoveFromUserDictionary(const std::string& word);
    std::vector<std::string> GetUserDictionary() const;
    void IgnoreWord(const std::string& word);          // Session only, not persisted
    void ClearIgnoredWords();

    // Drops the session ignore list and every cached result, then fires
    // onSpellDictionaryChange so open documents re-queue a check. This is what
    // the menu's "Recheck Document" entry calls.
    void RequestRecheck();
    bool IsWordIgnored(const std::string& word) const;

    // Rises whenever a word checked before may be judged differently now:
    // another language, a word added to or taken from the user dictionary,
    // ignored, or a recheck asked for. An element that keeps its results
    // compares it when it draws - it takes no lock, so it never waits for the
    // worker - and every context's notifier is called when it rises, so each
    // gets to draw.
    uint64_t GetDictionaryGeneration() const { return dictionaryGeneration.load(); }

    void SetUserDictionaryPath(const std::string& filePath);
    std::string GetUserDictionaryPath() const;
    bool LoadUserDictionary();
    bool SaveUserDictionary() const;

    // ===== STYLE =====
    void SetStyle(const SpellCheckStyle& style);
    // Returned by value: the style is guarded by an internal mutex and may be
    // replaced by another thread while a render pass is reading it.
    SpellCheckStyle GetStyle() const;

    // ===== HOST APPLICATION MENU INTEGRATION =====
    // Returns a complete submenu the host can drop into its menu bar:
    //
    //   menuBar->AddItem(MenuItemData::Submenu("Tools", {
    //       UltraCanvasSpellChecker::BuildSpellCheckMenu(),
    //   }));
    //
    // The submenu is lambda-provided, so it rebuilds every time it opens and
    // the enable check mark and active-language radio always show live state.
    // The host does not need to rebuild its menu bar when the language changes.
    static MenuItemData BuildSpellCheckMenu(const SpellMenuOptions& options = SpellMenuOptions());

    // The same items without the enclosing submenu, for applications splicing
    // them into a menu of their own.
    static std::vector<MenuItemData> BuildSpellCheckMenuItems(
        const SpellMenuOptions& options = SpellMenuOptions());

    // Language entries only, for applications that build their own layout.
    // Emitted as radio items in one shared group, so the menu enforces
    // exclusivity and shows which dictionary is active.
    //
    // onSelect receives the code of the entry the user picked. Applications
    // that have to do more than switch dictionary - UltraTexter turns checking
    // on when the user picks one while it is off - pass one and call
    // SetLanguage() themselves; the default simply switches the dictionary.
    static std::vector<MenuItemData> BuildLanguageMenuItems(
        bool useNativeNames = true,
        std::function<void(const std::string&)> onSelect = nullptr);

    // The Spelling menu of an element that checks its own text: the switch,
    // correcting as typed, the replacement list, the dictionaries (picking one
    // turns checking on), automatic detection and a recheck. In the user's
    // language. UltraCanvasSpreadsheet and UltraCanvasRichTextEdit return it as
    // their BuildSpellingMenuItems().
    static std::vector<MenuItemData> BuildSpellingMenuItems(const SpellingMenuTarget& target);

    // "Replacement List...", for a menu an application builds by itself.
    static MenuItemData BuildReplacementListMenuItem();

    // Suggestion items for a right-click context menu on a misspelled word:
    // what the replacement list has for it, then the dictionary's words, the
    // closest first. onApply receives the replacement text chosen by the user,
    // for that word alone - BuildCorrectionMenuItems knows more.
    static std::vector<MenuItemData> BuildSuggestionMenuItems(
        const SpellError& error,
        std::function<void(const std::string&)> onApply,
        std::function<void()> onRecheck = nullptr);

    // The same items, and before them what the word was meant to be together
    // with the one next to it: "more intelligent" at "mor" and at
    // "eintelligent". So onApply is told what to replace as well: `error`, or
    // one that covers both words. Every element of the framework shows these.
    static std::vector<MenuItemData> BuildCorrectionMenuItems(
        const SpellError& error,
        std::function<void(const SpellError& replaced, const std::string& replacement)> onApply,
        std::function<void()> onRecheck = nullptr);

    // ===== CALLBACKS =====
    // Base verb forms per Rule 6.
    std::function<void(const std::string&)> onSpellLanguageChange;  // new language code
    std::function<void(SpellCheckMode)> onSpellModeChange;
    std::function<void(const std::string&)> onSpellDictionaryChange; // word added/removed
    std::function<void(bool)> onSpellAutoCorrectChange;              // correcting switched on or off
    std::function<void()> onSpellReplacementsChange;                 // the replacement list was changed

    UltraCanvasSpellChecker(const UltraCanvasSpellChecker&) = delete;
    UltraCanvasSpellChecker& operator=(const UltraCanvasSpellChecker&) = delete;

private:
    UltraCanvasSpellChecker();
    ~UltraCanvasSpellChecker();

    struct SpellCheckJob {
        uint64_t contextId = 0;
        uint64_t jobId = 0;
        std::string text;
        SpellCheckOptions options;
    };

    struct AutoCorrectJob {
        SpellAutoCorrection correction;   // `correction.correction` is empty until looked up, but for a replacement
        SpellCheckOptions options;
        SpellError before;                // the word in front of it, one space between them; or none
        uint64_t awaitedJobId = 0;        // the check it waited for, once it has (waitingCorrections)
        std::function<void(const SpellAutoCorrection&)> onCorrection;
    };

    void StartWorker();
    void StopWorker();
    void WorkerLoop();
    // Takes the oldest queued word and answers it. Worker thread only; false
    // when none was queued.
    bool ServeAutoCorrection();
    // Drops every word waiting to be corrected. With jobMutex held.
    void ClearCorrectionsLocked();

    bool IsWordAcceptable(const std::string& word) const;
    // The backend's suggestions in its own order; for "cross-platfrom" always
    // the whole of it, whichever half the backend answers for.
    std::vector<std::string> LookUpSuggestions(const std::string& word, int maxCount) const;
    // As it stands, or each of the words its hyphens join.
    bool IsHyphenatedCorrect(const std::string& word) const;
    // SetPreferredLanguage's, if one was said and its dictionary is there.
    bool StartInPreferredLanguage();
    // What two words in a row were meant to be with the space elsewhere, or empty.
    std::string LookUpSpaceCorrection(const std::string& leftWord, const std::string& rightWord) const;
    // GetAutoCorrection without the replacement list.
    std::string LookUpCorrection(const std::string& word) const;
    // The word of the replacement list the character in front of the caret has completed.
    bool FindReplacement(const std::string& text, size_t caretByte,
                         SpellCheckText::WordSpan& outWord, std::string& outReplacement) const;
    void CollectReplacementWords();   // with dictionaryMutex held
    bool IsInReplacement(const std::string& word) const;
    std::vector<SpellError> CheckTextCounted(const std::string& text,
                                             const SpellCheckOptions& options,
                                             int& checkedWordCount,
                                             const std::function<void()>& betweenWords = nullptr) const;
    // Fills result.suggestedLanguage when automatic detection applies to it.
    void SuggestLanguageForResult(const SpellCheckJob& job, SpellCheckResult& result);
    std::vector<std::string> LanguageDetectionCandidates() const;
    std::string ResolveDefaultUserDictionaryPath() const;
    void RaiseDictionaryGeneration();

    mutable std::mutex backendMutex;
    std::unique_ptr<ISpellCheckBackend> backend;

    mutable std::mutex dictionaryMutex;
    std::unordered_set<std::string> userDictionary;
    std::unordered_set<std::string> ignoredWords;
    std::unordered_set<std::string> rejectedCorrections;   // lower case, as typed
    std::string userDictionaryPath;
    std::unordered_map<std::string, std::string> replacements;   // by what is typed
    std::unordered_set<std::string> replacementWords;            // the words of the replacements, lower case: the user's own
    std::string replacementListPath;

    mutable std::mutex stateMutex;
    SpellCheckMode mode = SpellCheckMode::AsYouType;
    SpellCheckStyle style;
    SpellLanguageDetectionOptions detectionOptions;
    SpellAutoCorrectOptions autoCorrectOptions;
    SpellSuggestionShortcut suggestionShortcut;
    std::vector<SpellLanguageInfo> cachedLanguages;
    std::string preferredLanguage;
    std::atomic<bool> initialized{false};
    std::atomic<uint64_t> dictionaryGeneration{1};

    mutable std::mutex jobMutex;
    std::condition_variable jobSignal;
    std::deque<SpellCheckJob> pendingJobs;
    // Words waiting to be corrected. Served before the next check and between
    // the words of a running one: a correction that arrives a second later,
    // three words on, is worse than none.
    std::deque<AutoCorrectJob> pendingCorrections;
    std::atomic<int> pendingCorrectionCount{0};   // of the above, readable without the lock
    // Taken out of the queue until the check of the text they stand in is done:
    // the last one was of another text, and found it in another language.
    std::deque<AutoCorrectJob> waitingCorrections;
    // Per context, how its last check came out. Guarded by jobMutex.
    struct CheckTally {
        uint64_t jobId = 0;
        int checked = 0;
        int misspelled = 0;
    };
    std::unordered_map<uint64_t, CheckTally> checkTallies;
    // Per context, the last word corrected. It may be the first half of two:
    // "importantn" was "important" before "ews" was typed. Guarded by jobMutex.
    struct LastCorrection {
        size_t startByte = 0;
        std::string typed;
        std::string correction;
    };
    std::unordered_map<uint64_t, LastCorrection> lastCorrections;
    std::unordered_map<uint64_t, uint64_t> latestJobPerContext;
    // Per context, the last detection: the language it ran against, how many
    // words the text had and what it found. A detection loads every
    // dictionary, so it is not repeated at every keystroke - only once the
    // text has grown by half, or the language has changed. Guarded by jobMutex.
    struct LanguageDetectionMemo {
        std::string checkedLanguage;
        int checkedWordCount = 0;
        std::string suggestedLanguage;
        double suggestedErrorRate = 0.0;
    };
    std::unordered_map<uint64_t, LanguageDetectionMemo> detectionMemos;
    std::atomic<uint64_t> nextJobId{1};
    std::atomic<bool> workerRunning{false};
    std::thread workerThread;

    mutable std::mutex resultMutex;
    std::unordered_map<uint64_t, SpellCheckResult> completedResults;
    std::unordered_map<uint64_t, std::function<void()>> contextNotifiers;
};

// ===== TEXT UTILITIES =====
// Public because both text components and the host application need them.
namespace SpellCheckText {

    // Splits UTF-8 text into candidate words. Returned ranges carry byte,
    // codepoint and line/column positions.
    struct WordSpan {
        size_t startByte = 0;
        size_t byteLength = 0;
        size_t startChar = 0;
        size_t charLength = 0;
        int lineIndex = 0;
        int columnIndex = 0;
        std::string text;
    };

    std::vector<WordSpan> TokenizeWords(const std::string& text);

    // Byte offset -> codepoint index, and back. Used when mapping a mouse hit
    // on a rendered glyph run to a SpellError.
    size_t ByteOffsetToCharIndex(const std::string& text, size_t byteOffset);
    size_t CharIndexToByteOffset(const std::string& text, size_t charIndex);
    size_t CountCodepoints(const std::string& text);

    bool ContainsDigit(const std::string& word);
    bool IsAllUpperCase(const std::string& word);
    bool IsMixedCase(const std::string& word);
    bool LooksLikeUrlOrEmail(const std::string& word);
    std::string ToLowerAscii(const std::string& word);

    // Moves errors found in `before` onto `after`, the same text after one
    // edit: the ones following the edit shift with it (byte, codepoint, line
    // and column), the ones the edit touched are removed. An element calls it
    // when its text changes, so its marks stay put until the next result
    // arrives instead of vanishing from the caret down. Returns true when any
    // error was removed.
    bool RebaseErrors(std::vector<SpellError>& errors,
                      const std::string& before,
                      const std::string& after);

    // One error moved the same way. False when the edit touched its word; the
    // error is then left as it was.
    bool RelocateError(SpellError& error, const std::string& before, const std::string& after);

    // Returns the error under a byte offset, or nullptr. For context menus.
    const SpellError* FindErrorAtByteOffset(const std::vector<SpellError>& errors,
                                            size_t byteOffset);

    // The error the suggestion shortcut means with the caret at `caretByte`:
    // the one the caret is in or at either end of, else the last one before
    // it - the word just typed - else the first one after it. nullptr when
    // there are none. `errors` in text order, as CheckText returns them.
    const SpellError* FindErrorNearCaret(const std::vector<SpellError>& errors,
                                         size_t caretByte);
    // The error before the one at `startByte`, the last one before the first:
    // where pressing the shortcut again goes.
    const SpellError* FindPreviousError(const std::vector<SpellError>& errors,
                                        size_t startByte);

    // The word that the character typed in front of the caret has completed:
    // the one before the white space, or before closing punctuation (, ; ! ?
    // and closing brackets and quotes). A full stop, colon or apostrophe does
    // not complete a word by itself ("example.com", "don't") but the space
    // after it does. False when nothing was completed, or when the word is
    // part of a path, an address, a markup or code token.
    bool FindCompletedWord(const std::string& text, size_t caretByte, WordSpan& outWord);

    // How far `correction` is from what was typed, by how such slips happen: 0
    // the same, 0.25 for an apostrophe, an accent (also one spelled out,
    // "fuer") or the capitals, 0.5 for two
    // neighbouring letters swapped or a doubled letter typed once (or the
    // reverse), 1 for any other letter wrong, missing or extra (1.5 for the
    // first one, which is seldom the slip); the sum of them where there are
    // several.
    double CorrectionDistance(const std::string& typed, const std::string& correction);

    // Sorts what a dictionary suggests for `typed` by how close it is to it:
    // CorrectionDistance, with the likelier slip first where that is the same
    // for several - a letter left out, above all a silent "h" ("wich":
    // "which"), one vowel for another, the typed letters in another order - and
    // two words for one behind the rest. With a language ("en-US") a common word
    // of it comes before a rare one about as close. What is still equal keeps
    // the dictionary's order.
    void SortByCloseness(const std::string& typed, std::vector<std::string>& suggestions,
                         const std::string& languageCode = std::string());

} // namespace SpellCheckText

// ===== SQUIGGLE RENDERING =====
// Pure IRenderContext drawing - no element knowledge, so any component that can
// produce a word rectangle can call these. Built on DrawLinePath(), which is
// unambiguous in Master_functions_V4_1 (Rule 2 compliance).
namespace SpellCheckRendering {

    // Draws the mark under one word. wordRect is the glyph run box in element
    // coordinates; the mark is drawn just below it.
    void DrawSpellErrorMark(IRenderContext* ctx,
                            const Rect2Df& wordRect,
                            const SpellCheckStyle& style,
                            SpellErrorKind kind = SpellErrorKind::Misspelled);

    // Lower-level: a wavy line from x to x+width at baseline y.
    void DrawWavyUnderline(IRenderContext* ctx,
                           float x, float y, float width,
                           const Color& color,
                           float amplitude, float waveLength, float strokeWidth);

    void DrawDottedUnderline(IRenderContext* ctx,
                             float x, float y, float width,
                             const Color& color, float strokeWidth);

} // namespace SpellCheckRendering

} // namespace UltraCanvas
