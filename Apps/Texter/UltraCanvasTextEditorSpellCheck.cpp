// Apps/Texter/UltraCanvasTextEditorSpellCheck.cpp
// Spell checking and the editor context menu for UltraTexter
// Version: 1.8.1 - the menu offers a word together with its neighbour: "mor eintelligent"
// Version: 1.8.0 - Replacement List... in the Spelling menu
// Version: 1.7.0 - Correct Spelling as You Type and Spelling Suggestions (F7) in the Spelling menu
// Version: 1.6.0 - comments, a picture's alt text, captions, paragraphs, styles and a table's
//                  properties in the framework's document dialogs (UltraCanvasRichTextEditDialogs.h),
//                  the ones UltraOffice has; Previous Change
// Version: 1.5.1 - the "dictionary could not be loaded" message goes through TrF
// Version: 1.5.0 - the status bar shows the spell check language of the active
//                  document; a click on it opens the Spelling menu
// Version: 1.4.0 - "Picture Original Size" only for a picture, not a selected text frame or drawing
// Version: 1.3.0 - the spelling, review, section and table menus go through Tr / TrF
// Version: 1.2.0 - automatic language detection (Spelling > Detect Language
//                  Automatically): a document mostly flagged in the current
//                  dictionary switches to the installed language that fits it
// Version: 1.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
//
// The checking itself lives in the framework (UltraCanvasSpellChecker plus the
// UltraCanvasTextArea integration). What is here is the application half: when
// the service is started, which documents get squiggles, how the user turns it
// on and picks a dictionary, and the right-click menu the suggestions appear in.

#include "UltraCanvasTextEditor.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMarkdownSpellRanges.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRichTextEditDialogs.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <mutex>

namespace UltraCanvas {

namespace {

    // Holds one check's markdown skip ranges, scanned on first query rather
    // than when the options are built: that moves the pass off the UI thread,
    // which would otherwise re-scan the whole document on every keystroke.
    // shouldSkipRange runs on the spell worker thread, so the scan is guarded
    // by call_once rather than assuming one worker.
    struct MarkdownSkipRanges {
        explicit MarkdownSkipRanges(std::string documentText)
            : text(std::move(documentText)) {}

        bool Covers(size_t startByte, size_t byteLength) {
            std::call_once(scanned, [this]() {
                ranges = ScanMarkdownNoSpellRanges(text);
                std::string().swap(text);   // the scan is the only reader
            });
            return SpanCoversRange(ranges, startByte, byteLength);
        }

        std::string text;
        std::vector<TextByteSpan> ranges;
        std::once_flag scanned;
    };

} // namespace

// ===================================================================
// LIVE EDITOR REGISTRY
// ===================================================================

// UltraTexter runs several editor windows in one process ("Open in New
// Window", and every tab dragged out - see main.cpp), while the spell service
// is a singleton with one callback slot. Registering the windows here lets a
// language change or a newly learned word reach all of them instead of only
// whichever window installed its callback last.
//
// UI thread only: filled by the constructor, emptied by the destructor.
std::vector<UltraCanvasTextEditor*>& UltraCanvasTextEditor::LiveEditors() {
    static std::vector<UltraCanvasTextEditor*> editors;
    return editors;
}

void UltraCanvasTextEditor::InstallSpellServiceCallbacks() {
    static bool installed = false;
    if (installed) return;
    installed = true;

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();

    service.onSpellLanguageChange = [](const std::string& languageCode) {
        // Copy: a handler may open a window, which would invalidate the vector.
        std::vector<UltraCanvasTextEditor*> editors = LiveEditors();
        for (UltraCanvasTextEditor* editor : editors) {
            editor->OnSpellLanguageChanged(languageCode);
        }
    };

    service.onSpellDictionaryChange = [](const std::string&) {
        std::vector<UltraCanvasTextEditor*> editors = LiveEditors();
        for (UltraCanvasTextEditor* editor : editors) {
            editor->RecheckAllDocuments();
        }
    };

    // One switch for every window, as the dictionary is.
    service.onSpellAutoCorrectChange = [](bool enabled) {
        std::vector<UltraCanvasTextEditor*> editors = LiveEditors();
        for (UltraCanvasTextEditor* editor : editors) {
            editor->OnSpellAutoCorrectChanged(enabled);
        }
    };
}

// ===================================================================
// SERVICE LIFECYCLE
// ===================================================================

void UltraCanvasTextEditor::SetupSpellChecker() {
    LiveEditors().push_back(this);
    InstallSpellServiceCallbacks();

    // Only a setting: it needs no backend, and does nothing without one.
    UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(config.spellAutoCorrect);

    // The backend is only loaded once the user has actually asked for spell
    // checking, so a launch with the feature off costs nothing.
    if (!config.spellCheckEnabled) return;
    if (!EnsureSpellServiceReady()) {
        config.spellCheckEnabled = false;
    }
}

void UltraCanvasTextEditor::ShutdownSpellChecker() {
    std::vector<UltraCanvasTextEditor*>& editors = LiveEditors();
    editors.erase(std::remove(editors.begin(), editors.end(), this), editors.end());
}

// Loads the backend and restores the configured dictionary, without turning
// checking on: the Spelling menu needs the dictionary list whether or not the
// user has enabled checking yet, and offering an empty list reads as "this
// machine has no dictionaries installed".
bool UltraCanvasTextEditor::EnsureSpellDictionariesAvailable() {
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();

    // Read before Initialize(). The service picks a default dictionary while it
    // starts and raises onSpellLanguageChange for it, and this application's
    // handler writes that code straight into config.spellCheckLanguage - so by
    // the time Initialize() returns, the language the user chose last session
    // has already been overwritten unless it was copied out first.
    const std::string savedLanguage = config.spellCheckLanguage;

    if (!service.IsInitialized() && !service.Initialize()) {
        debugOutput << "UltraTexter: no spell check backend available" << std::endl;
        return false;
    }
    if (service.GetAvailableLanguages().empty()) {
        debugOutput << "UltraTexter: spell check backend has no dictionaries" << std::endl;
        return false;
    }

    if (!savedLanguage.empty()) {
        // SetLanguage resolves the spelling, so a code saved on another machine
        // ("en_US" against a backend that enumerates "en-US") still matches.
        if (savedLanguage != service.GetLanguage()) service.SetLanguage(savedLanguage);
    } else {
        // Nothing chosen yet: keep whatever the service derived from the
        // desktop locale, so the choice is stable across restarts.
        config.spellCheckLanguage = service.GetLanguage();
    }
    ApplySpellLanguageDetection();
    return true;
}

void UltraCanvasTextEditor::ApplySpellLanguageDetection() {
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    SpellLanguageDetectionOptions options = service.GetLanguageDetectionOptions();
    if (options.enabled == config.spellCheckAutoLanguage) return;
    options.enabled = config.spellCheckAutoLanguage;
    service.SetLanguageDetectionOptions(options);
}

// The dictionary is shared by every document and window, so only the document
// the user is working in may change it. Two tabs in different languages would
// otherwise take turns switching it back and forth, each re-check of one
// finding the other's language wrong.
void UltraCanvasTextEditor::OnSpellLanguageSuggested(const DocumentTab* doc,
                                                     const std::string& languageCode) {
    if (!config.spellCheckEnabled || !config.spellCheckAutoLanguage) return;
    if (!doc || doc != GetActiveDocument()) return;

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (languageCode.empty() || languageCode == service.GetLanguage()) return;

    debugOutput << "UltraTexter: switching spell check from '" << service.GetLanguage()
                << "' to detected language '" << languageCode << "'" << std::endl;

    // Raises onSpellLanguageChange, which stores the choice and re-checks every
    // open document - the same path as picking it from the Dictionary menu.
    service.SetLanguage(languageCode);
}

bool UltraCanvasTextEditor::EnsureSpellServiceReady() {
    if (!EnsureSpellDictionariesAvailable()) return false;

    UltraCanvasSpellChecker::Instance().SetMode(SpellCheckMode::AsYouType);
    return true;
}

// ===================================================================
// PER-DOCUMENT WIRING
// ===================================================================

// Hex view has no words and a PDF tab has no text to check, so neither is
// checked. Everything else is, including word-processing tabs (which check
// their own document, not the text area) and source files: the check already
// skips identifiers, ALL-CAPS words, camelCase and anything with a digit or an
// underscore, so what is left to flag in code is mostly comments and strings.
bool UltraCanvasTextEditor::DocumentWantsSpellCheck(const DocumentTab* doc) const {
    if (!doc) return false;
    if (doc->IsPdf()) return false;
    if (doc->IsRichDocument()) return doc->richEdit != nullptr;
    if (!doc->textArea) return false;
    return doc->textArea->GetEditingMode() != TextAreaEditingMode::Hex;
}

bool UltraCanvasTextEditor::DocumentWantsAutoCorrect(const DocumentTab* doc) const {
    if (!DocumentWantsSpellCheck(doc)) return false;
    return doc->IsRichDocument() || doc->language.empty() ||
           doc->language == "Plain Text" || doc->language == "Markdown";
}

void UltraCanvasTextEditor::ApplySpellCheckToDocument(int docIndex) {
    if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) return;

    auto doc = documents[docIndex];

    const bool enabled = config.spellCheckEnabled && DocumentWantsSpellCheck(doc.get());

    // A word-processing tab checks the document in its editor. There is no
    // markup to skip there — the formatting is structure, not text — so it
    // needs no prepare hook.
    if (doc->IsRichDocument()) {
        if (!doc->richEdit) return;
        const DocumentTab* tab = doc.get();
        doc->richEdit->onSpellLanguageSuggested = [this, tab](const std::string& languageCode) {
            OnSpellLanguageSuggested(tab, languageCode);
        };
        const bool wasChecking = doc->richEdit->IsSpellCheckEnabled();
        doc->richEdit->SetSpellCheckEnabled(enabled);
        if (enabled && wasChecking) {
            doc->richEdit->RunSpellCheck();
        }
        return;
    }

    if (!doc->textArea) return;
    const bool wasEnabled = doc->textArea->IsSpellCheckEnabled();

    // Markdown documents get a skip hook so fenced code, link targets and math
    // are left alone. It is rebuilt per check because its byte ranges describe
    // the text of that check (see UltraCanvasTextArea::onPrepareSpellCheck).
    if (enabled && doc->language == "Markdown") {
        doc->textArea->onPrepareSpellCheck =
            [](SpellCheckOptions& options, const std::string& text) {
                auto skipRanges = std::make_shared<MarkdownSkipRanges>(text);
                options.shouldSkipRange =
                    [skipRanges](size_t startByte, size_t byteLength) {
                        return skipRanges->Covers(startByte, byteLength);
                    };
            };
    } else {
        doc->textArea->onPrepareSpellCheck = nullptr;
    }

    // The tab is identified by address, not captured: it may be closed before
    // a suggestion arrives, and OnSpellLanguageSuggested only compares it with
    // the active one.
    const DocumentTab* tab = doc.get();
    doc->textArea->onSpellLanguageSuggested = [this, tab](const std::string& languageCode) {
        OnSpellLanguageSuggested(tab, languageCode);
    };

    doc->textArea->SetAutoCorrectEnabled(DocumentWantsAutoCorrect(doc.get()));
    doc->textArea->SetSpellCheckEnabled(enabled);

    // Turning it on queues a check by itself; a document that was already being
    // checked will not, and its errors were produced by the previous hook. That
    // is the common case here - a file opens as plain text and only becomes
    // markdown once its extension is known - so re-check explicitly.
    if (enabled && wasEnabled) {
        doc->textArea->RunSpellCheck();
    }
}

void UltraCanvasTextEditor::ApplySpellCheckToAllDocuments() {
    for (int i = 0; i < static_cast<int>(documents.size()); ++i) {
        ApplySpellCheckToDocument(i);
    }
}

void UltraCanvasTextEditor::RecheckAllDocuments() {
    for (auto& doc : documents) {
        if (doc->IsRichDocument()) {
            if (doc->richEdit && doc->richEdit->IsSpellCheckEnabled()) {
                doc->richEdit->RunSpellCheck();
            }
            continue;
        }
        if (doc->textArea && doc->textArea->IsSpellCheckEnabled()) {
            doc->textArea->RunSpellCheck();
        }
    }
}

// ===================================================================
// MENU ACTIONS
// ===================================================================

void UltraCanvasTextEditor::OnEditToggleSpellCheck(bool checked) {
    if (checked && !EnsureSpellServiceReady()) {
        config.spellCheckEnabled = false;
        ApplySpellCheckToAllDocuments();
        SaveConfig();
        UltraCanvasDialogManager::ShowInformation(
            Tr("No spell check dictionaries were found on this system.\n\n"
            "Install a dictionary for your language (for example the "
            "hunspell or myspell package for it) and try again."),
            Tr("Spell Check Unavailable"),
            nullptr, this);
        return;
    }

    config.spellCheckEnabled = checked;
    ApplySpellCheckToAllDocuments();
    SaveConfig();
    UpdateSpellLanguageIndicator();
}

void UltraCanvasTextEditor::OnSpellLanguageChanged(const std::string& languageCode) {
    config.spellCheckLanguage = languageCode;
    SaveConfig();
    RecheckAllDocuments();
    // Also reached when automatic detection switches the dictionary, which is
    // the case the indicator exists for: nothing else says it happened.
    UpdateSpellLanguageIndicator();
}

void UltraCanvasTextEditor::OnSpellAutoCorrectChanged(bool enabled) {
    if (config.spellAutoCorrect == enabled) return;
    config.spellAutoCorrect = enabled;
    SaveConfig();
}

void UltraCanvasTextEditor::OnEditSpellingSuggestions() {
    // After the menu this was chosen from has closed: closing it would take
    // the one opened here with it.
    auto* app = UltraCanvasApplication::GetInstance();
    if (!app) return;
    app->PostToUIThread([this]() {
        const std::vector<UltraCanvasTextEditor*>& editors = LiveEditors();
        if (std::find(editors.begin(), editors.end(), this) == editors.end()) return;   // closed meanwhile
        DocumentTab* doc = GetActiveDocument();
        if (!doc) return;
        if (doc->IsRichDocument()) {
            if (!doc->richEdit) return;
            doc->richEdit->SetFocus(true);
            doc->richEdit->OpenSpellSuggestions();
        } else if (doc->textArea) {
            doc->textArea->SetFocus(true);
            doc->textArea->OpenSpellSuggestions();
        }
    });
}

// ===================================================================
// STATUS BAR INDICATOR
// ===================================================================

void UltraCanvasTextEditor::UpdateSpellLanguageIndicator() {
    if (!spellLanguageButton) return;

    auto doc = GetActiveDocument();
    const bool checkable = DocumentWantsSpellCheck(doc);
    if (spellLanguageButton->IsVisible() != checkable) spellLanguageButton->SetVisible(checkable);
    if (!checkable) return;

    std::string text;
    std::string tooltip;
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    const std::string code = service.IsInitialized() ? service.GetLanguage() : std::string();
    if (!config.spellCheckEnabled) {
        text = Tr("Spelling: off");
        tooltip = Tr("Spell checking is off - click to turn it on or pick a dictionary");
    } else if (code.empty()) {
        text = Tr("Spelling: no dictionary");
        tooltip = Tr("No spell check dictionary is loaded - click to pick one");
    } else {
        const SpellLanguageInfo info = service.GetLanguageInfo(code);
        const std::string name = !info.nativeName.empty() ? info.nativeName
                               : !info.displayName.empty() ? info.displayName : code;
        text = TrF("Spelling: {0}", name);
        tooltip = config.spellCheckAutoLanguage
            ? TrF("Spell checked against {0} ({1}), detected automatically - click to change", name, code)
            : TrF("Spell checked against {0} ({1}) - click to change", name, code);
    }

    // The status bar refreshes on every tab switch and mode change; setting
    // the same text again would only ask the layout to measure it again.
    if (spellLanguageButton->GetText() != text) spellLanguageButton->SetText(text);
    spellLanguageButton->SetTooltip(tooltip);
}

void UltraCanvasTextEditor::ShowSpellLanguageMenu() {
    if (!spellLanguageButton || !window) return;

    // Rebuilt on every opening: the check marks and the dictionary list follow
    // the settings as they are now.
    spellLanguageMenu = std::make_shared<UltraCanvasMenu>("SpellLanguageMenu", 0, 0, 220, 0);
    spellLanguageMenu->SetMenuType(MenuType::PopupMenu);
    for (MenuItemData& item : BuildSpellingMenuItems()) {
        spellLanguageMenu->AddItem(std::move(item));
    }

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    spellLanguageMenu->OpenMenuAnchored(spellLanguageButton->GetBoundsInWindow(), *window, settings);
}

void UltraCanvasTextEditor::ApplySpellLanguageIndicatorTheme() {
    if (!spellLanguageButton) return;
    // The same faces as the status bar's dropdowns beside it.
    if (isDarkTheme) {
        spellLanguageButton->SetColors(Color(40, 40, 40, 255), Color(55, 55, 55, 255),
                                       Color(50, 50, 50, 255), Color(40, 40, 40, 255));
        spellLanguageButton->SetTextColors(Color(200, 200, 200, 255));
        spellLanguageButton->SetBorder(1.0f, Color(60, 60, 60, 255));
    } else {
        spellLanguageButton->SetColors(Color(240, 240, 240, 255), Color(225, 225, 225, 255),
                                       Color(225, 235, 255, 255), Color(240, 240, 240, 255));
        spellLanguageButton->SetTextColors(Color(80, 80, 80, 255));
        spellLanguageButton->SetBorder(1.0f, Color(200, 200, 200, 255));
    }
}

// Picking a dictionary is how a user says "check my spelling, in this
// language", so it turns checking on as well when it is off. The alternative -
// setting the language and leaving the document unmarked - looks exactly like a
// broken spell checker.
void UltraCanvasTextEditor::OnSpellDictionarySelected(const std::string& languageCode) {
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();

    if (!service.SetLanguage(languageCode)) {
        // A listed dictionary that will not load has to say so: silently
        // keeping the previous one is indistinguishable from a spell checker
        // that has stopped working.
        debugOutput << "UltraTexter: dictionary '" << languageCode
                    << "' could not be loaded" << std::endl;

        // Whole sentences, so a translation can order them its own way; the
        // dictionary in use is named the way the status bar names it.
        auto nameOf = [&service](const std::string& code) {
            const SpellLanguageInfo info = service.GetLanguageInfo(code);
            return info.nativeName.empty() ? code : info.nativeName;
        };
        const std::string current = service.GetLanguage();
        const std::string message = current.empty()
            ? TrF("The {0} dictionary could not be loaded.\n\n"
                  "Spell checking has no dictionary loaded.", nameOf(languageCode))
            : TrF("The {0} dictionary could not be loaded.\n\n"
                  "Spell checking is still using {1}.", nameOf(languageCode), nameOf(current));
        UltraCanvasDialogManager::ShowInformation(
            message, Tr("Spell Check Dictionary"), nullptr, this);
        return;
    }

    if (!config.spellCheckEnabled) OnEditToggleSpellCheck(true);
}

std::vector<MenuItemData> UltraCanvasTextEditor::BuildDictionaryMenuItems() {
    std::vector<MenuItemData> languages;

    // Loading the backend from here - when the menu opens - rather than at
    // startup keeps a session that never opens this menu from paying for the
    // dictionary scan, while still filling the list before checking is on.
    if (EnsureSpellDictionariesAvailable()) {
        languages = UltraCanvasSpellChecker::BuildLanguageMenuItems(
            true,
            [this](const std::string& languageCode) {
                OnSpellDictionarySelected(languageCode);
            });
    }

    if (languages.empty()) {
        MenuItemData none = MenuItemData::Action(Tr("(no dictionaries installed)"), []() {});
        none.enabled = false;
        languages.push_back(std::move(none));
    }
    return languages;
}

std::vector<MenuItemData> UltraCanvasTextEditor::BuildSpellingMenuItems() {
    std::vector<MenuItemData> items;

    items.push_back(MenuItemData::Checkbox(Tr("Check Spelling"), config.spellCheckEnabled,
        [this](bool checked) {
            OnEditToggleSpellCheck(checked);
        }));

    // Raises onSpellAutoCorrectChange, which stores it for every window.
    MenuItemData correct = MenuItemData::Checkbox(Tr("Correct Spelling as You Type"), config.spellAutoCorrect,
        [](bool checked) {
            UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(checked);
        });
    correct.enabled = config.spellCheckEnabled;
    items.push_back(std::move(correct));
    items.push_back(UltraCanvasSpellChecker::BuildReplacementListMenuItem());

    // The key itself is the editing element's; here it is found.
    const DocumentTab* active = GetActiveDocument();
    const bool misspelled = active && (active->IsRichDocument()
        ? active->richEdit && !active->richEdit->IsReadOnly() && !active->richEdit->GetSpellErrors().empty()
        : active->textArea && !active->textArea->IsReadOnly() && !active->textArea->GetSpellErrors().empty());
    MenuItemData suggestions = MenuItemData::ActionWithShortcut(Tr("Spelling Suggestions"),
        UltraCanvasSpellChecker::Instance().GetSuggestionShortcut().ToText(),
        [this]() { OnEditSpellingSuggestions(); });
    suggestions.enabled = config.spellCheckEnabled && misspelled;
    items.push_back(std::move(suggestions));

    items.push_back(MenuItemData::Separator());

    // Lambda-provided, so the active-language radio is right every time the
    // submenu opens even though the menu bar is built once at startup - and so
    // the backend is only loaded if the user actually looks at the list.
    items.push_back(MenuItemData::Submenu(Tr("Dictionary"), [this]() {
        return BuildDictionaryMenuItems();
    }));

    items.push_back(MenuItemData::Checkbox(Tr("Detect Language Automatically"),
        config.spellCheckAutoLanguage,
        [this](bool checked) {
            config.spellCheckAutoLanguage = checked;
            if (UltraCanvasSpellChecker::Instance().IsInitialized()) {
                ApplySpellLanguageDetection();
                if (checked) RecheckAllDocuments();
            }
            SaveConfig();
            UpdateSpellLanguageIndicator();
        }));

    // Re-checking with checking switched off would have nothing to draw on, so
    // the entry follows the toggle.
    MenuItemData recheck = MenuItemData::Action(Tr("Recheck Document"), [this]() {
        UltraCanvasSpellChecker::Instance().RequestRecheck();
        // RequestRecheck reaches every window through the service callback;
        // this window is re-checked directly as well so the entry still works
        // if the document was opened before the callbacks were installed.
        RecheckAllDocuments();
    });
    recheck.enabled = config.spellCheckEnabled;
    items.push_back(std::move(recheck));

    return items;
}

// ===================================================================
// EDITOR CONTEXT MENU
// ===================================================================

// Called from the text area's right-click hook. Returning true tells the text
// area the click is handled, which is what keeps its own spell popup from
// opening on top of this menu - and what makes it move the caret to the click
// afterwards, so Paste lands where the user clicked.
bool UltraCanvasTextEditor::ShowEditorContextMenu(int docIndex, const UCEvent& event) {
    if (docIndex < 0 || docIndex >= static_cast<int>(documents.size())) return false;
    if (!window) return false;

    auto doc = documents[docIndex];
    auto textArea = doc->textArea;
    if (!textArea) return false;

    editorContextMenu = std::make_shared<UltraCanvasMenu>("EditorContextMenu", 0, 0, 220, 0);
    editorContextMenu->SetMenuType(MenuType::PopupMenu);

    for (MenuItemData& item : BuildEditorContextMenuItems(doc.get(), event)) {
        editorContextMenu->AddItem(std::move(item));
    }

    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    editorContextMenu->OpenMenu(event.pointerWindow, *window, settings);
    return true;
}

std::vector<MenuItemData> UltraCanvasTextEditor::BuildEditorContextMenuItems(
        DocumentTab* doc, const UCEvent& event) {

    std::vector<MenuItemData> items;
    auto textArea = doc->textArea;
    // A word-processing tab answers all of this from its own editor; the text
    // area behind it is detached and empty.
    auto richEdit = doc->IsRichDocument() ? doc->richEdit : nullptr;

    // Suggestions first, so the reason the user right-clicked a squiggle is the
    // first thing under the pointer. The error is copied out in both branches:
    // the menu outlives this call, and applying a suggestion rebuilds the error
    // list the pointer refers into.
    const SpellError* hit =
        richEdit ? richEdit->GetSpellErrorAtPosition(event.pointer.x, event.pointer.y)
                 : textArea->GetSpellErrorAtPosition(event.pointer.x, event.pointer.y);
    if (hit) {
        const SpellError error = *hit;
        std::function<void(const SpellError&, const std::string&)> apply;
        std::function<void()> recheck;

        if (richEdit) {
            std::weak_ptr<UltraCanvasRichTextEdit> weakEdit = richEdit;
            apply = [weakEdit](const SpellError& replaced, const std::string& replacement) {
                if (auto edit = weakEdit.lock()) edit->ApplySpellSuggestion(replaced, replacement);
            };
            recheck = [weakEdit]() {
                if (auto edit = weakEdit.lock()) edit->RunSpellCheck();
            };
        } else {
            std::weak_ptr<UltraCanvasTextArea> weakArea = textArea;
            apply = [weakArea](const SpellError& replaced, const std::string& replacement) {
                if (auto area = weakArea.lock()) area->ApplySpellSuggestion(replaced, replacement);
            };
            recheck = [weakArea]() {
                if (auto area = weakArea.lock()) area->RunSpellCheck();
            };
        }

        for (MenuItemData& item : UltraCanvasSpellChecker::BuildCorrectionMenuItems(
                 error, std::move(apply), std::move(recheck))) {
            items.push_back(std::move(item));
        }
        items.push_back(MenuItemData::Separator());
    }

    const bool hasSelection = richEdit ? richEdit->HasSelection() : textArea->HasSelection();
    const bool editable = richEdit ? !richEdit->IsReadOnly() : !textArea->IsReadOnly();
    const bool canUndo = richEdit ? richEdit->CanUndo() : textArea->CanUndo();
    const bool canRedo = richEdit ? richEdit->CanRedo() : textArea->CanRedo();

    MenuItemData undo = MenuItemData::ActionWithShortcut(Tr("Undo"), "Ctrl+Z",
        [this]() { OnEditUndo(); });
    undo.enabled = editable && canUndo;
    items.push_back(std::move(undo));

    MenuItemData redo = MenuItemData::ActionWithShortcut(Tr("Redo"), "Ctrl+Y",
        [this]() { OnEditRedo(); });
    redo.enabled = editable && canRedo;
    items.push_back(std::move(redo));

    items.push_back(MenuItemData::Separator());

    MenuItemData cut = MenuItemData::ActionWithShortcut(Tr("Cut"), "Ctrl+X",
        [this]() { OnEditCut(); });
    cut.enabled = hasSelection && editable;
    items.push_back(std::move(cut));

    MenuItemData copy = MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C",
        [this]() { OnEditCopy(); });
    copy.enabled = hasSelection;
    items.push_back(std::move(copy));

    MenuItemData paste = MenuItemData::ActionWithShortcut(Tr("Paste"), "Ctrl+V",
        [this]() { OnEditPaste(); });
    paste.enabled = editable;
    items.push_back(std::move(paste));

    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::ActionWithShortcut(Tr("Select All"), "Ctrl+A",
        [this]() { OnEditSelectAll(); }));

    // How a text tab shows its text; the same switches as the View menu's.
    if (!richEdit) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Submenu(Tr("Display"), {
            MenuItemData::Checkbox(Tr("Hidden Characters"), config.showHiddenCharacters, [this](bool checked) {
                OnViewToggleHiddenCharacters(checked);
            }),
            MenuItemData::Checkbox(Tr("Line Numbers"), config.showLineNumbers, [this](bool checked) {
                OnViewToggleLineNumbers(checked);
            }),
            MenuItemData::Checkbox(Tr("Word Wrap"), config.wordWrap, [this](bool checked) {
                OnViewToggleWordWrap(checked);
            })
        }));
    }

    // Named styles: the paragraph's (a radio group) and the text's.
    if (richEdit && editable) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Submenu(Tr("Paragraph Style"), [this]() {
            return BuildStyleMenuItems(static_cast<int>(RichStyle::Kind::Paragraph));
        }));
        items.push_back(MenuItemData::Submenu(Tr("Character Style"), [this]() {
            return BuildStyleMenuItems(static_cast<int>(RichStyle::Kind::Character));
        }));
        items.push_back(MenuItemData::Action(Tr("Paragraph..."), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowParagraphDialog(*edit);
        }));
        items.push_back(MenuItemData::Action(Tr("Page Setup..."), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowPageSetupDialog(*edit);
        }));
        // Notes: the reference goes at the caret and the note opens for typing.
        items.push_back(MenuItemData::Action(Tr("Insert Footnote"), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->InsertFootnote();
        }));
        items.push_back(MenuItemData::Action(Tr("Insert Endnote"), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->InsertEndnote();
        }));
        items.push_back(MenuItemData::Submenu(Tr("References"), [this]() {
            return BuildReferenceMenuItems();
        }));
        items.push_back(MenuItemData::Action(richEdit->IsRightToLeft() ? Tr("Paragraph Left-to-Right") : Tr("Paragraph Right-to-Left"),
            [this]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->SetRightToLeft(!edit->IsRightToLeft());
            }));
        items.push_back(MenuItemData::Submenu(Tr("Columns and Sections"), [this]() {
            std::vector<MenuItemData> section;
            UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
            if (!edit) return section;
            const int current = edit->GetCurrentSection().columns;
            for (int count = 1; count <= 3; count++) {
                const std::string labels[] = {"", Tr("One Column"), Tr("Two Columns"), Tr("Three Columns")};
                section.push_back(MenuItemData::Radio(labels[count], 7301, current == count, [this, count]() {
                    if (UltraCanvasRichTextEdit* target = GetActiveRichEdit()) target->SetSectionColumns(count);
                }));
            }
            section.push_back(MenuItemData::Separator());
            section.push_back(MenuItemData::Action(Tr("Insert Section Break (Continuous)"), [this]() {
                if (UltraCanvasRichTextEdit* target = GetActiveRichEdit()) target->InsertSectionBreak(false);
            }));
            section.push_back(MenuItemData::Action(Tr("Insert Section Break (New Page)"), [this]() {
                if (UltraCanvasRichTextEdit* target = GetActiveRichEdit()) target->InsertSectionBreak(true);
            }));
            return section;
        }));
        items.push_back(MenuItemData::Submenu(Tr("Track Changes"), [this]() {
            std::vector<MenuItemData> review;
            UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
            if (!edit) return review;
            const bool any = edit->GetDocument()->HasTrackedChanges();
            review.push_back(MenuItemData::Action(edit->IsTrackingChanges() ? Tr("Stop Tracking Changes") : Tr("Track Changes"),
                [this]() {
                    if (UltraCanvasRichTextEdit* target = GetActiveRichEdit()) {
                        target->SetTrackChanges(!target->IsTrackingChanges());
                    }
                }));
            review.push_back(MenuItemData::Separator());
            auto action = [&](const std::string& label, bool (UltraCanvasRichTextEdit::*op)()) {
                MenuItemData item = MenuItemData::Action(label, [this, op]() {
                    if (UltraCanvasRichTextEdit* target = GetActiveRichEdit()) (target->*op)();
                });
                item.enabled = any;
                review.push_back(std::move(item));
            };
            action(Tr("Previous Change"), &UltraCanvasRichTextEdit::GoToPreviousChange);
            action(Tr("Next Change"), &UltraCanvasRichTextEdit::GoToNextChange);
            action(Tr("Accept Change"), &UltraCanvasRichTextEdit::AcceptChangeAtCaret);
            action(Tr("Reject Change"), &UltraCanvasRichTextEdit::RejectChangeAtCaret);
            action(Tr("Accept All Changes"), &UltraCanvasRichTextEdit::AcceptAllChanges);
            action(Tr("Reject All Changes"), &UltraCanvasRichTextEdit::RejectAllChanges);
            return review;
        }));
        // Comments on the selection (or the word at the caret), and on the
        // one the caret is in.
        items.push_back(MenuItemData::Action(Tr("New Comment..."), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowCommentDialog(*edit, -1);
        }));
        if (!richEdit->GetDocument()->ActiveComments().empty()) {
            items.push_back(MenuItemData::Action(Tr("All Comments..."), [this]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowCommentsDialog(*edit);
            }));
        }
        const std::vector<int> here = richEdit->GetCommentsAtCaret();
        if (!here.empty()) {
            const int index = here.back();
            const bool resolved = richEdit->GetDocument()->comments[static_cast<size_t>(index)].resolved;
            items.push_back(MenuItemData::Action(Tr("Edit Comment..."), [this, index]() { EditRichComment(index); }));
            items.push_back(MenuItemData::Action(resolved ? Tr("Reopen Comment") : Tr("Resolve Comment"), [this, index, resolved]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->SetCommentResolved(index, !resolved);
            }));
            items.push_back(MenuItemData::Action(Tr("Delete Comment"), [this, index]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->RemoveComment(index);
            }));
        }
    }

    // A right-clicked picture is selected by the element before this runs, so
    // its items apply to the picture under the pointer.
    if (richEdit && richEdit->HasSelectedImage()) {
        items.push_back(MenuItemData::Separator());
        // Its alt text, how the text wraps round it and its size.
        MenuItemData altText = MenuItemData::Action(Tr("Picture Properties..."), [this]() {
            UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
            if (!edit || !edit->HasSelectedImage()) return;
            ShowPictureDialog(*edit);
        });
        altText.enabled = editable;
        items.push_back(std::move(altText));
        MenuItemData original = MenuItemData::Action(Tr("Picture Original Size"), [this]() {
            UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
            if (!edit || !edit->HasSelectedImage()) return;
            // The picture's own pixels at 96 DPI, which is how it was inserted.
            const RichDocPosition image = edit->GetSelectedImage();
            float w = 0, h = 0;
            std::string alt;
            int media = -1;
            if (!edit->GetEditor().GetImageInfo(image, w, h, alt, media) || media < 0) return;
            const auto& document = edit->GetDocument();
            if (media >= static_cast<int>(document->media.size())) return;
            int pw = 0, ph = 0;
            if (!UCRichDocument::SniffImagePixelSize(document->media[static_cast<size_t>(media)].data, pw, ph)) return;
            edit->SetSelectedImageSize(static_cast<float>(pw) * 72.0f / 96.0f, static_cast<float>(ph) * 72.0f / 96.0f);
        });
        // A text frame or drawing is selected like a picture but has no
        // pixels of its own to go back to.
        float w = 0, h = 0;
        std::string alt;
        int media = -1;
        richEdit->GetEditor().GetImageInfo(richEdit->GetSelectedImage(), w, h, alt, media);
        original.enabled = editable && media >= 0;
        items.push_back(std::move(original));
    }

    // Table items only where there is a table: offered in every document they
    // would be a menu full of things that cannot be done.
    if (richEdit && richEdit->IsCaretInTable()) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Submenu(Tr("Table"), [this]() {
            return BuildTableMenuItems();
        }));
    }

    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Submenu(Tr("Spelling"), [this]() {
        return BuildSpellingMenuItems();
    }));

    return items;
}

std::vector<MenuItemData> UltraCanvasTextEditor::BuildStyleMenuItems(int kindValue) {
    const RichStyle::Kind kind = static_cast<RichStyle::Kind>(kindValue);
    std::vector<MenuItemData> items;
    UltraCanvasRichTextEdit* richEdit = GetActiveRichEdit();
    if (!richEdit) return items;
    const std::string current = kind == RichStyle::Kind::Paragraph ? richEdit->GetCurrentParagraphStyle()
                                                                   : richEdit->GetCurrentCharacterStyle();
    const int group = kind == RichStyle::Kind::Paragraph ? 7101 : 7102;
    if (kind == RichStyle::Kind::Character) {
        items.push_back(MenuItemData::Radio(Tr("(None)"), group, current.empty(), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->ApplyCharacterStyle("");
        }));
    }
    for (const RichStyle& style : richEdit->GetStyles()) {
        if (style.kind != kind) continue;
        const std::string id = style.id;
        items.push_back(MenuItemData::Radio(style.name.empty() ? id : style.name, group, id == current, [this, id, kind]() {
            UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
            if (!edit) return;
            if (kind == RichStyle::Kind::Paragraph) edit->ApplyParagraphStyle(id);
            else edit->ApplyCharacterStyle(id);
            UpdateMarkdownToolbarState();
        }));
    }
    if (kind == RichStyle::Kind::Paragraph) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Action(Tr("New Style from Paragraph..."), [this]() {
            UltraCanvasDialogManager::ShowInputDialog(
                Tr("Name of the new paragraph style:"), Tr("New Style"), "", InputType::Text,
                [this](DialogResult result, const std::string& name) {
                    if (result != DialogResult::OK || name.empty()) return;
                    if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->NewStyleFromCaret(name);
                },
                GetWindow());
        }));
        items.push_back(MenuItemData::Action(Tr("Update Style to Match Paragraph"), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->UpdateStyleFromCaret();
        }));
        items.push_back(MenuItemData::Action(Tr("Styles..."), [this]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowStylesDialog(*edit);
        }));
    }
    return items;
}

std::vector<MenuItemData> UltraCanvasTextEditor::BuildTableMenuItems() {
    std::vector<MenuItemData> items;
    auto richEdit = GetActiveRichEdit();
    if (!richEdit || !richEdit->IsCaretInTable()) return items;

    const bool editable = !richEdit->IsReadOnly();
    int rows = 0, columns = 0, row = 0, column = 0;
    richEdit->CaretTableGeometry(rows, columns, row, column);

    // The row and column are named, because "Delete row" over a table of eight
    // is a question about which one.
    auto action = [&](const std::string& label, std::function<void()> fn, bool enabled = true) {
        MenuItemData item = MenuItemData::Action(label, std::move(fn));
        item.enabled = editable && enabled;
        items.push_back(std::move(item));
    };
    // The menu outlives this call and the tab it belongs to can be closed in
    // the meantime, so the actions re-resolve the active document rather than
    // capturing the element they were built from. This is the same reason the
    // rest of this file captures a document id instead of an index.
    auto run = [this](bool (UltraCanvasRichTextEdit::*op)()) {
        return [this, op]() {
            if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) {
                (edit->*op)();
                UpdateStatusBar();
            }
        };
    };

    action(Tr("Insert Row Above"), run(&UltraCanvasRichTextEdit::InsertRowAbove));
    action(Tr("Insert Row Below"), run(&UltraCanvasRichTextEdit::InsertRowBelow));
    action(Tr("Insert Column Left"), run(&UltraCanvasRichTextEdit::InsertColumnLeft));
    action(Tr("Insert Column Right"), run(&UltraCanvasRichTextEdit::InsertColumnRight));
    items.push_back(MenuItemData::Separator());
    action(TrF("Delete Row {0} of {1}", row + 1, rows),
           run(&UltraCanvasRichTextEdit::DeleteCurrentRow));
    action(TrF("Delete Column {0} of {1}", column + 1, columns),
           run(&UltraCanvasRichTextEdit::DeleteCurrentColumn));
    items.push_back(MenuItemData::Separator());
    // Merging needs somewhere to merge into; splitting needs something merged.
    // A block of cells selected by dragging merges in one go.
    action(Tr("Merge Selected Cells"), run(&UltraCanvasRichTextEdit::MergeSelectedCells),
           richEdit->HasCellSelection());
    action(Tr("Merge With Cell Right"), run(&UltraCanvasRichTextEdit::MergeWithCellRight),
           column + 1 < columns);
    action(Tr("Merge With Cell Below"), run(&UltraCanvasRichTextEdit::MergeWithCellBelow),
           row + 1 < rows);
    action(Tr("Split Cell"), run(&UltraCanvasRichTextEdit::SplitCurrentCell),
           richEdit->CanSplitCurrentCell());
    items.push_back(MenuItemData::Separator());
    action(Tr("Table Properties..."), [this]() {
        if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowTablePropertiesDialog(*edit);
    });
    return items;
}

void UltraCanvasTextEditor::EditRichComment(int index) {
    UltraCanvasRichTextEdit* edit = GetActiveRichEdit();
    if (!edit || index < 0 || index >= static_cast<int>(edit->GetDocument()->comments.size())) return;
    ShowCommentDialog(*edit, index);
}

// Contents, captions, bookmarks and cross-references for a word-processing
// tab. A caption is a Figure under a picture and a Table under a table.
std::vector<MenuItemData> UltraCanvasTextEditor::BuildReferenceMenuItems() {
    std::vector<MenuItemData> items;
    UltraCanvasRichTextEdit* richEdit = GetActiveRichEdit();
    if (!richEdit) return items;
    bool hasContents = false;
    for (const RichDocBlock& block : richEdit->GetDocument()->blocks) hasContents = hasContents || block.tocLevel > 0;
    items.push_back(MenuItemData::Action(Tr("Insert Table of Contents"), [this]() {
        if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->InsertTableOfContents();
    }));
    MenuItemData update = MenuItemData::Action(Tr("Update Table of Contents"), [this]() {
        if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->UpdateTableOfContents();
    });
    update.enabled = hasContents;
    items.push_back(std::move(update));
    items.push_back(MenuItemData::Separator());

    const RichDocPosition caret = richEdit->GetEditor().GetCaret();
    const bool onTable = caret.InCell() || (caret.blockIndex >= 0 && caret.blockIndex < richEdit->GetEditor().GetBlockCount()
                                            && richEdit->GetEditor().GetBlock(caret.blockIndex).type == RichBlockType::Table);
    const std::string label = onTable ? Tr("Table") : Tr("Figure");
    items.push_back(MenuItemData::Action(TrF("Insert Caption ({0})...", label), [this]() {
        if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) ShowCaptionDialog(*edit);
    }));
    items.push_back(MenuItemData::Action(Tr("Add Bookmark..."), [this]() {
        UltraCanvasDialogManager::ShowInputDialog(
            Tr("Name for a bookmark on this paragraph:"), Tr("Add Bookmark"), "", InputType::Text,
            [this](DialogResult result, const std::string& name) {
                if (result != DialogResult::OK) return;
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->AddBookmark(name);
            },
            GetWindow());
    }));

    // Cross-references: the document's bookmarks and captions (not the
    // contents' own heading marks), each as its text or its page.
    std::vector<MenuItemData> targets;
    const auto& document = richEdit->GetDocument();
    for (const UCRichDocument::BookmarkInfo& bookmark : document->Bookmarks()) {
        if (bookmark.name.rfind("_Toc", 0) == 0) continue;
        std::string shown = bookmark.name;
        if (shown.rfind("_Ref", 0) == 0) {
            shown = UCRichDocument::ConcatenateRunText(document->blocks[static_cast<size_t>(bookmark.blockIndex)].runs);
            if (shown.size() > 40) shown = shown.substr(0, 40) + "...";
        }
        const std::string name = bookmark.name;
        targets.push_back(MenuItemData::Submenu(shown, [this, name]() {
            std::vector<MenuItemData> kinds;
            kinds.push_back(MenuItemData::Action(Tr("Its Text"), [this, name]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->InsertCrossReference(name, false);
            }));
            kinds.push_back(MenuItemData::Action(Tr("Its Page Number"), [this, name]() {
                if (UltraCanvasRichTextEdit* edit = GetActiveRichEdit()) edit->InsertCrossReference(name, true);
            }));
            return kinds;
        }));
    }
    if (targets.empty()) {
        MenuItemData none = MenuItemData::Action(Tr("Insert Cross-Reference"), []() {});
        none.enabled = false;
        items.push_back(std::move(none));
    } else {
        items.push_back(MenuItemData::Submenu(Tr("Insert Cross-Reference"), targets));
    }
    return items;
}

} // namespace UltraCanvas
