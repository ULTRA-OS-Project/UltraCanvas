// Apps/UltraMail/ui/UltraMailSpellCheck.h
// Spell checking in the compose window, with the features UltraTexter has: the
// words that are misspelled are marked while the message is written, a right
// click offers the suggestions (and Add to Dictionary / Ignore), and the
// "Spelling: English" button opens the Spelling menu - Check Spelling, Correct
// Spelling as You Type, the user's Replacement List, the Dictionary list,
// Detect Language Automatically, Recheck Document.
//
// The checking itself is the framework's (UltraCanvasSpellChecker and the two
// editors). The dictionary in use is one for the whole program, so the settings
// here are too: a change made in one compose window reaches the others.
//
// The text a reply quotes is neither checked nor corrected: it is someone
// else's, and often in another language than the answer. Nor is the subject it
// answers, "Re:" and "Fwd:" included.
// Version: 0.3.0 - the subject line is checked and corrected too (CheckSubject)
// Version: 0.2.0 - Correct Spelling as You Type, Replacement List
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraMail {

// What is remembered between runs (Preferences keeps it).
struct SpellSettings {
    bool        enabled = true;
    std::string language;            // a dictionary's code; empty = the desktop's language
    bool        autoLanguage = true; // switch to the installed language the text is written in
    bool        autoCorrect = false; // correct a word, and apply the replacement list, once it is typed
};

// One compose window's share of it. Create it with std::make_shared.
class ComposeSpelling : public std::enable_shared_from_this<ComposeSpelling> {
public:
    // The settings every compose window follows. Set at startup; `changed` is
    // told when a menu - or the automatic detection - changes them.
    static void SetSettings(const SpellSettings& settings,
                            std::function<void(const SpellSettings&)> changed);
    static const SpellSettings& Settings();

    ComposeSpelling() = default;
    ~ComposeSpelling();
    ComposeSpelling(const ComposeSpelling&) = delete;
    ComposeSpelling& operator=(const ComposeSpelling&) = delete;

    // The window's two editors - one shows at a time - and the button that
    // names the language and opens the menu. Starts checking when it is on.
    void Attach(const std::shared_ptr<UltraCanvas::UltraCanvasTextArea>& plain,
                const std::shared_ptr<UltraCanvas::UltraCanvasRichTextEdit>& formatted,
                const std::shared_ptr<UltraCanvas::UltraCanvasButton>& button,
                UltraCanvas::UltraCanvasWindowBase* window);
    // The window's subject line, checked along with the message. Call it after
    // the subject the message opens with has been set.
    void CheckSubject(const std::shared_ptr<UltraCanvas::UltraCanvasTextInput>& subject);
    // Which of the two holds the message: only that one is checked.
    void SetFormatted(bool formatted);

    // The Spelling menu, as the button opens it and as the right-click menu's
    // last entry.
    std::vector<UltraCanvas::MenuItemData> SpellingMenuItems();
    // The right-click menu at `event` in the editor that shows: the misspelled
    // word's suggestions first, then Undo ... Select All, then Spelling.
    std::vector<UltraCanvas::MenuItemData> ContextMenuItems(const UltraCanvas::UCEvent& event);

    // The byte ranges [start, end) of `text` that are quoted: the lines that
    // start with '>'.
    static std::vector<std::pair<std::size_t, std::size_t>> QuotedLines(const std::string& text);
    // The part of the subject line `text` that is not the writer's: of a
    // message that opened with the subject `opened`, a "Re: ..." or "Fwd: ...",
    // that whole subject where it still stands, else the short word and colon.
    static std::vector<std::pair<std::size_t, std::size_t>> AnsweredSubject(const std::string& text, const std::string& opened);

private:
    void Apply();                    // the settings onto the two editors and the subject
    void Recheck();                  // the message again, against the dictionary in use
    void UpdateButton();
    void ShowSpellingMenu();
    bool ShowContextMenu(const UltraCanvas::UCEvent& event);
    void Toggle(bool on);
    void ChooseDictionary(const std::string& languageCode);
    void LanguageSuggested(const std::string& languageCode);
    std::vector<UltraCanvas::MenuItemData> DictionaryMenuItems();

    std::weak_ptr<UltraCanvas::UltraCanvasTextArea>     plain_;
    std::weak_ptr<UltraCanvas::UltraCanvasRichTextEdit> rich_;
    std::weak_ptr<UltraCanvas::UltraCanvasTextInput>    subject_;
    std::weak_ptr<UltraCanvas::UltraCanvasButton>       button_;
    UltraCanvas::UltraCanvasWindowBase* window_ = nullptr;
    bool formatted_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;   // the one open last
};

} // namespace UltraMail
