// Apps/UltraMail/ui/UltraMailSpellCheck.cpp
// Version: 0.3.0 - the subject line
// Version: 0.2.1 - the menu offers a word together with its neighbour: "mor eintelligent"
// Version: 0.2.0 - Correct Spelling as You Type, Replacement List
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailSpellCheck.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraMailTheme.h"

#include <algorithm>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

using ByteRanges = std::vector<std::pair<std::size_t, std::size_t>>;

SpellSettings& Current() {
    static SpellSettings settings;
    return settings;
}

std::function<void(const SpellSettings&)>& Changed() {
    static std::function<void(const SpellSettings&)> changed;
    return changed;
}

void SettingsChanged() {
    if (Changed()) Changed()(Current());
}

// The open compose windows (UI thread only).
std::vector<ComposeSpelling*>& Live() {
    static std::vector<ComposeSpelling*> live;
    return live;
}

UltraCanvasSpellChecker& Service() { return UltraCanvasSpellChecker::Instance(); }

void ApplyLanguageDetection() {
    SpellLanguageDetectionOptions options = Service().GetLanguageDetectionOptions();
    if (options.enabled == Current().autoLanguage) return;
    options.enabled = Current().autoLanguage;
    Service().SetLanguageDetectionOptions(options);
}

// Loads the dictionaries and restores the chosen one, without turning checking
// on: the Dictionary menu needs the list either way. False when the computer
// has none.
bool DictionariesAvailable() {
    // Read before Initialize(): the service picks a default while it starts and
    // reports it, which is stored as the language in use.
    const std::string chosen = Current().language;
    if (!Service().IsInitialized() && !Service().Initialize()) return false;
    if (Service().GetAvailableLanguages().empty()) return false;
    if (!chosen.empty()) {
        if (chosen != Service().GetLanguage()) Service().SetLanguage(chosen);
    } else {
        Current().language = Service().GetLanguage();   // the desktop's
    }
    ApplyLanguageDetection();
    return true;
}

// Whether messages are being checked: switched on, with a dictionary.
bool Checking() {
    if (!Current().enabled || !DictionariesAvailable()) return false;
    Service().SetMode(SpellCheckMode::AsYouType);
    Service().SetAutoCorrectEnabled(Current().autoCorrect);
    return true;
}

std::string LanguageName(const std::string& code) {
    const SpellLanguageInfo info = Service().GetLanguageInfo(code);
    return !info.nativeName.empty() ? info.nativeName : !info.displayName.empty() ? info.displayName : code;
}

// Called on the spell worker's thread, so it holds the ranges themselves.
void SkipRanges(SpellCheckOptions& options, ByteRanges ranges) {
    if (ranges.empty()) return;
    options.shouldSkipRange = [ranges = std::move(ranges)](std::size_t start, std::size_t length) {
        // The first range that ends after the word starts: it overlaps the
        // word when it begins before the word ends.
        const auto it = std::upper_bound(ranges.begin(), ranges.end(), start,
            [](std::size_t at, const std::pair<std::size_t, std::size_t>& r) { return at < r.second; });
        return it != ranges.end() && it->first < start + length;
    };
}

// The quoted paragraphs of a formatted message, in the text its editor hands
// to the checker: every block's text, joined by line breaks.
ByteRanges QuotedBlocks(const UltraCanvasRichTextEdit& edit, const std::string& text) {
    ByteRanges ranges;
    const UCRichDocumentEditor& editor = edit.GetEditor();
    const auto& document = editor.GetDocument();
    if (!document) return ranges;
    std::size_t at = 0;
    for (int i = 0; i < editor.GetBlockCount(); ++i) {
        const std::size_t length = editor.BlockText(i).size();
        if (document->blocks[static_cast<std::size_t>(i)].quoteLevel > 0 && length > 0)
            ranges.emplace_back(at, at + length);
        at += length + 1;
    }
    // Another text than the one put together here: check all of it rather
    // than leave out the wrong words.
    if (at != text.size() + 1) ranges.clear();
    return ranges;
}

} // namespace

void ComposeSpelling::SetSettings(const SpellSettings& settings,
                                  std::function<void(const SpellSettings&)> changed) {
    Current() = settings;
    Changed() = std::move(changed);
}

const SpellSettings& ComposeSpelling::Settings() { return Current(); }

ComposeSpelling::~ComposeSpelling() {
    std::vector<ComposeSpelling*>& live = Live();
    live.erase(std::remove(live.begin(), live.end(), this), live.end());
}

ByteRanges ComposeSpelling::QuotedLines(const std::string& text) {
    ByteRanges ranges;
    for (std::size_t start = 0; start < text.size();) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        if (text[start] == '>') ranges.emplace_back(start, end);
        start = end + 1;
    }
    return ranges;
}

ByteRanges ComposeSpelling::AnsweredSubject(const std::string& text, const std::string& opened) {
    // "Re: ", "AW: ", "Antw: ": two to four letters and a colon.
    const auto mark = [](const std::string& subject) -> std::size_t {
        const std::size_t colon = subject.find(':');
        if (colon == std::string::npos || colon < 2 || colon > 4) return 0;
        return std::all_of(subject.begin(), subject.begin() + static_cast<std::ptrdiff_t>(colon), [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        }) ? colon + 1 : 0;
    };
    ByteRanges ranges;
    if (const std::size_t end = mark(text)) ranges.emplace_back(0, end);
    if (mark(opened) != 0) {
        const std::size_t at = text.find(opened);
        if (at != std::string::npos) ranges.assign(1, { at, at + opened.size() });
    }
    return ranges;
}

void ComposeSpelling::CheckSubject(const std::shared_ptr<UltraCanvasTextInput>& subject) {
    subject_ = subject;
    if (!subject) return;
    subject->onPrepareSpellCheck = [opened = subject->GetText()](SpellCheckOptions& options, const std::string& text) {
        SkipRanges(options, AnsweredSubject(text, opened));
    };
    subject->SetSpellCheckEnabled(Checking());
}

void ComposeSpelling::Attach(const std::shared_ptr<UltraCanvasTextArea>& plain,
                             const std::shared_ptr<UltraCanvasRichTextEdit>& formatted,
                             const std::shared_ptr<UltraCanvasButton>& button,
                             UltraCanvasWindowBase* window) {
    plain_ = plain;
    rich_ = formatted;
    button_ = button;
    window_ = window;
    if (std::find(Live().begin(), Live().end(), this) == Live().end()) Live().push_back(this);

    // The service has one of each, for the whole program: they speak to
    // whichever compose windows are open when they are called.
    Service().onSpellLanguageChange = [](const std::string& code) {
        const bool same = Current().language == code;
        Current().language = code;
        if (!same) SettingsChanged();
        for (ComposeSpelling* s : Live()) { s->Recheck(); s->UpdateButton(); }
    };
    // A word added to the dictionary, or ignored: it is right in every window.
    Service().onSpellDictionaryChange = [](const std::string&) {
        for (ComposeSpelling* s : Live()) s->Recheck();
    };

    const std::weak_ptr<ComposeSpelling> weak = weak_from_this();
    const auto menu = [weak](const UCEvent& event) {
        auto self = weak.lock();
        return self && self->ShowContextMenu(event);
    };
    const auto suggested = [weak](const std::string& code) {
        if (auto self = weak.lock()) self->LanguageSuggested(code);
    };
    if (plain) {
        plain->onContextMenu = menu;
        plain->onSpellLanguageSuggested = suggested;
        plain->onPrepareSpellCheck = [](SpellCheckOptions& options, const std::string& text) {
            SkipRanges(options, QuotedLines(text));
        };
    }
    if (formatted) {
        formatted->onContextMenu = menu;
        formatted->onSpellLanguageSuggested = suggested;
        const std::weak_ptr<UltraCanvasRichTextEdit> weakEdit = formatted;
        formatted->onPrepareSpellCheck = [weakEdit](SpellCheckOptions& options, const std::string& text) {
            if (auto edit = weakEdit.lock()) SkipRanges(options, QuotedBlocks(*edit, text));
        };
    }
    if (button) {
        button->onClick = [weak]() {
            if (auto self = weak.lock()) self->ShowSpellingMenu();
        };
    }
    Apply();
}

void ComposeSpelling::SetFormatted(bool formatted) {
    if (formatted_ == formatted) return;
    formatted_ = formatted;
    Apply();
}

void ComposeSpelling::Apply() {
    const bool checking = Checking();
    if (auto plain = plain_.lock()) plain->SetSpellCheckEnabled(checking && !formatted_);
    if (auto rich = rich_.lock()) rich->SetSpellCheckEnabled(checking && formatted_);
    if (auto subject = subject_.lock()) subject->SetSpellCheckEnabled(checking);
    UpdateButton();
}

void ComposeSpelling::Recheck() {
    // The subject line checks itself again when the dictionary changes.
    if (auto plain = plain_.lock(); plain && plain->IsSpellCheckEnabled()) plain->RunSpellCheck();
    if (auto rich = rich_.lock(); rich && rich->IsSpellCheckEnabled()) rich->RunSpellCheck();
}

void ComposeSpelling::UpdateButton() {
    auto button = button_.lock();
    if (!button) return;
    std::string text, tooltip;
    const std::string code = Service().IsInitialized() ? Service().GetLanguage() : std::string();
    if (!Current().enabled) {
        text = Tr("Spelling: off");
        tooltip = Tr("Spell checking is off - click to turn it on or pick a dictionary");
    } else if (code.empty()) {
        text = Tr("Spelling: no dictionary");
        tooltip = Tr("No spell check dictionary is loaded - click to pick one");
    } else {
        const std::string name = LanguageName(code);
        text = TrF("Spelling: {0}", name);
        tooltip = Current().autoLanguage
            ? TrF("Spell checked against {0} ({1}), detected automatically - click to change", name, code)
            : TrF("Spell checked against {0} ({1}) - click to change", name, code);
    }
    if (button->GetText() != text) button->SetText(text);
    button->SetTooltip(tooltip);
}

// ===== THE SPELLING MENU =====

void ComposeSpelling::ShowSpellingMenu() {
    auto button = button_.lock();
    if (!button || !window_) return;
    // Built on every opening: the check marks and the list are as they are now.
    menu_ = std::make_shared<UltraCanvasMenu>("cSpellingMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    for (MenuItemData& item : SpellingMenuItems()) menu_->AddItem(std::move(item));
    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    menu_->OpenMenuAnchored(button->GetBoundsInWindow(), *window_, settings);
}

std::vector<MenuItemData> ComposeSpelling::SpellingMenuItems() {
    const std::weak_ptr<ComposeSpelling> weak = weak_from_this();
    std::vector<MenuItemData> items;
    items.push_back(MenuItemData::Checkbox(Tr("Check Spelling"), Current().enabled, [weak](bool on) {
        if (auto self = weak.lock()) self->Toggle(on);
    }));
    MenuItemData correct = MenuItemData::Checkbox(Tr("Correct Spelling as You Type"), Current().autoCorrect,
        [](bool on) {
            Current().autoCorrect = on;
            SettingsChanged();
            Service().SetAutoCorrectEnabled(on);   // one for the program: every compose window follows
        });
    correct.enabled = Current().enabled;   // it corrects what the check finds
    items.push_back(std::move(correct));
    items.push_back(UltraCanvasSpellChecker::BuildReplacementListMenuItem());
    items.push_back(MenuItemData::Separator());
    // Built when it opens, so the dictionaries are only looked for then.
    items.push_back(MenuItemData::Submenu(Tr("Dictionary"), [weak]() {
        auto self = weak.lock();
        return self ? self->DictionaryMenuItems() : std::vector<MenuItemData>();
    }));
    items.push_back(MenuItemData::Checkbox(Tr("Detect Language Automatically"), Current().autoLanguage,
        [](bool on) {
            Current().autoLanguage = on;
            SettingsChanged();
            if (Service().IsInitialized()) ApplyLanguageDetection();
            for (ComposeSpelling* s : Live()) {
                if (on) s->Recheck();
                s->UpdateButton();
            }
        }));
    MenuItemData recheck = MenuItemData::Action(Tr("Recheck Document"), []() {
        Service().RequestRecheck();   // reaches every window (onSpellDictionaryChange)
    });
    recheck.enabled = Current().enabled;   // off, there would be nothing to mark
    items.push_back(std::move(recheck));
    return items;
}

std::vector<MenuItemData> ComposeSpelling::DictionaryMenuItems() {
    std::vector<MenuItemData> languages;
    if (DictionariesAvailable()) {
        const std::weak_ptr<ComposeSpelling> weak = weak_from_this();
        languages = UltraCanvasSpellChecker::BuildLanguageMenuItems(true, [weak](const std::string& code) {
            if (auto self = weak.lock()) self->ChooseDictionary(code);
        });
    }
    if (languages.empty()) {
        MenuItemData none = MenuItemData::Action(Tr("(no dictionaries installed)"), []() {});
        none.enabled = false;
        languages.push_back(std::move(none));
    }
    return languages;
}

void ComposeSpelling::Toggle(bool on) {
    if (on && !DictionariesAvailable()) {
        UltraCanvasDialogManager::ShowInformation(
            Tr("No spell check dictionaries were found on this system.\n\n"
               "Install a dictionary for your language (for example the "
               "hunspell or myspell package for it) and try again."),
            Tr("Spell Check Unavailable"), nullptr, window_);
        UpdateButton();
        return;
    }
    Current().enabled = on;
    SettingsChanged();
    for (ComposeSpelling* s : Live()) s->Apply();
}

// Picking a dictionary says "check my spelling, in this language": it turns
// checking on as well when it is off.
void ComposeSpelling::ChooseDictionary(const std::string& languageCode) {
    if (!Service().SetLanguage(languageCode)) {
        // Said, because keeping the old one silently looks like a spell
        // checker that has stopped working.
        const std::string current = Service().GetLanguage();
        const std::string message = current.empty()
            ? TrF("The {0} dictionary could not be loaded.\n\n"
                  "Spell checking has no dictionary loaded.", LanguageName(languageCode))
            : TrF("The {0} dictionary could not be loaded.\n\n"
                  "Spell checking is still using {1}.", LanguageName(languageCode), LanguageName(current));
        UltraCanvasDialogManager::ShowInformation(message, Tr("Spell Check Dictionary"), nullptr, window_);
        return;
    }
    if (!Current().enabled) Toggle(true);
}

// The dictionary is one for every window, so only the window being written in
// may change it: two messages in different languages would otherwise take
// turns, each finding the other's dictionary wrong.
void ComposeSpelling::LanguageSuggested(const std::string& languageCode) {
    if (!Current().enabled || !Current().autoLanguage) return;
    if (languageCode.empty() || languageCode == Service().GetLanguage()) return;
    static UltraCanvasWindowBase* writing = nullptr;   // the compose window active last
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        UltraCanvasWindowBase* active = app->GetFocusedWindow();
        for (ComposeSpelling* s : Live())
            if (s->window_ && s->window_ == active) writing = active;
    }
    if (Live().size() > 1 && writing != window_) return;
    Service().SetLanguage(languageCode);   // tells every window (onSpellLanguageChange)
}

// ===== THE RIGHT-CLICK MENU =====

bool ComposeSpelling::ShowContextMenu(const UCEvent& event) {
    if (!window_) return false;
    std::vector<MenuItemData> items = ContextMenuItems(event);
    if (items.empty()) return false;
    menu_ = std::make_shared<UltraCanvasMenu>("cEditMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    for (MenuItemData& item : items) menu_->AddItem(std::move(item));
    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    menu_->OpenMenu(event.pointerWindow, *window_, settings);
    return true;
}

namespace {

// The two editors name their commands differently.
void DoCut(UltraCanvasTextArea& e)   { e.CutSelection(); }
void DoCopy(UltraCanvasTextArea& e)  { e.CopySelection(); }
void DoPaste(UltraCanvasTextArea& e) { e.PasteClipboard(); }
void DoCut(UltraCanvasRichTextEdit& e)   { e.Cut(); }
void DoCopy(UltraCanvasRichTextEdit& e)  { e.Copy(); }
void DoPaste(UltraCanvasRichTextEdit& e) { e.Paste(); }

template <typename Editor>
std::vector<MenuItemData> EditorMenuItems(const std::shared_ptr<Editor>& editor, const UCEvent& event) {
    std::vector<MenuItemData> items;
    const std::weak_ptr<Editor> weak = editor;
    // The suggestions first. The error is copied: the menu outlives this call,
    // and applying a suggestion rebuilds the list the pointer is into.
    if (const SpellError* hit = editor->GetSpellErrorAtPosition(event.pointer.x, event.pointer.y)) {
        const SpellError error = *hit;
        for (MenuItemData& item : UltraCanvasSpellChecker::BuildCorrectionMenuItems(error,
                 [weak](const SpellError& replaced, const std::string& replacement) {
                     if (auto e = weak.lock()) e->ApplySpellSuggestion(replaced, replacement);
                 },
                 [weak]() { if (auto e = weak.lock()) e->RunSpellCheck(); }))
            items.push_back(std::move(item));
        items.push_back(MenuItemData::Separator());
    }
    const auto add = [&items, &weak](const std::string& label, const char* keys, bool enabled,
                                     std::function<void(Editor&)> action) {
        MenuItemData item = MenuItemData::ActionWithShortcut(label, keys, [weak, action]() {
            if (auto e = weak.lock()) action(*e);
        });
        item.enabled = enabled;
        items.push_back(std::move(item));
    };
    const bool selected = editor->HasSelection();
    add(Tr("Undo"), "Ctrl+Z", editor->CanUndo(), [](Editor& e) { e.Undo(); });
    add(Tr("Redo"), "Ctrl+Y", editor->CanRedo(), [](Editor& e) { e.Redo(); });
    items.push_back(MenuItemData::Separator());
    add(Tr("Cut"), "Ctrl+X", selected, [](Editor& e) { DoCut(e); });
    add(Tr("Copy"), "Ctrl+C", selected, [](Editor& e) { DoCopy(e); });
    add(Tr("Paste"), "Ctrl+V", true, [](Editor& e) { DoPaste(e); });
    items.push_back(MenuItemData::Separator());
    add(Tr("Select All"), "Ctrl+A", true, [](Editor& e) { e.SelectAll(); });
    return items;
}

} // namespace

std::vector<MenuItemData> ComposeSpelling::ContextMenuItems(const UCEvent& event) {
    std::vector<MenuItemData> items;
    if (formatted_) {
        if (auto rich = rich_.lock()) items = EditorMenuItems(rich, event);
    } else if (auto plain = plain_.lock()) {
        items = EditorMenuItems(plain, event);
    }
    if (items.empty()) return items;
    items.push_back(MenuItemData::Separator());
    const std::weak_ptr<ComposeSpelling> weak = weak_from_this();
    items.push_back(MenuItemData::Submenu(Tr("Spelling"), [weak]() {
        auto self = weak.lock();
        return self ? self->SpellingMenuItems() : std::vector<MenuItemData>();
    }));
    return items;
}

} // namespace UltraMail
