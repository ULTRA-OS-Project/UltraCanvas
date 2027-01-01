// Apps/ChatCube/ui/ChatCubeSpelling.cpp
// The spelling of the message field (ChatCubeSpelling.h).
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeSpelling.h"

#include "ChatCubeControls.h"
#include "ChatCubeLinks.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextArea.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <utility>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr float kStatusFont = 9.0f;             // the status line's
constexpr int   kStatusControlHeight = 22;

// A message is short: the framework waits for ten words, and for most of them
// to be wrong, before it looks for another language. Few messages have ten, and
// languages share their short words ("in", "die", "was", "so"). Here four words
// are enough, and nearly half of them wrong; the other language has to know all
// of the four, or all but one of five. Tried on 46 messages in English, German,
// French and Spanish, each against the three other dictionaries: 130 of 138
// found, none as a wrong language (93 with the framework's share of 70 %), and
// 2 of 80 messages in the right language, full of names and English words, left it.
constexpr int    kWordsToDetect = 4;
constexpr double kWrongErrorRate = 0.45;
constexpr double kDetectedErrorRate = 0.21;

UltraCanvasSpellChecker& Service() { return UltraCanvasSpellChecker::Instance(); }

std::string LanguageName(const std::string& code) {
    const SpellLanguageInfo info = Service().GetLanguageInfo(code);
    return !info.nativeName.empty() ? info.nativeName : !info.displayName.empty() ? info.displayName : code;
}

} // namespace

ComposerSpelling::ComposerSpelling(SpellingChoices& choices, std::function<void()> changed)
    : choices_(choices), changed_(std::move(changed)) {}

ComposerSpelling::~ComposerSpelling() {
    if (auto input = input_.lock()) {
        input->onSpellLanguageSuggested = nullptr;
        input->onPrepareSpellCheck = nullptr;
    }
}

std::shared_ptr<UltraCanvasContainer> ComposerSpelling::BuildControls(UltraCanvasWindowBase& window) {
    window_ = &window;
    controls_ = MakeRow("cc-spelling", 6);
    controls_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);

    correct_ = MakeCheckbox("cc-auto-correct", Tr("Auto-correct"), 0);
    correct_->SetLabelWrap(false);                      // one line, as wide as its words
    correct_->size.width = CSSLayout::Dimension::Auto();
    correct_->boxConstraints.reset();
    OnLook(correct_, [](UltraCanvasCheckbox& box) {     // after MakeCheckbox's own: the status line's size and ink
        CheckboxVisualStyle style = box.GetVisualStyle();
        style.base.fontSize = kStatusFont;
        style.base.textColor = L().inkMuted;
        box.SetVisualStyle(style);
    });
    correct_->onStateChanged = [this](CheckedState, CheckedState now) {
        if (!showing_) SetAutoCorrect(now == CheckedState::Checked);
    };
    controls_->AddChild(correct_);

    language_ = MakeButton("cc-spelling-language", "", 0);
    language_->size.width = CSSLayout::Dimension::Auto();
    language_->size.height = CSSLayout::Dimension::Px(static_cast<float>(kStatusControlHeight));
    language_->SetFontSize(kStatusFont);
    language_->SetPadding(0, 8);
    language_->SetCornerRadius(kStatusControlHeight / 4.0f);
    language_->SetFocusOnClick(false);                  // the message goes on where it was
    language_->SetOnClick([this]() { OpenLanguageMenu(); });
    controls_->AddChild(language_);

    controls_->SetVisible(false);
    return controls_;
}

void ComposerSpelling::Start(const std::shared_ptr<UltraCanvasTextArea>& input) {
    if (started_ || !input) return;
    started_ = true;
    input_ = input;
    input->onPrepareSpellCheck = [this](SpellCheckOptions& options, const std::string& text) {
        // Another message: what was found of the last one's language does not
        // hold back the search in this one (setting the options forgets it).
        std::string firstWord = text.substr(0, text.find_first_of(" \n"));
        if (firstWord != firstWord_) {
            firstWord_ = std::move(firstWord);
            Service().SetLanguageDetectionOptions(Service().GetLanguageDetectionOptions());
        }
        std::vector<WordSpan> parts = PartsNotSpelled(text);
        if (parts.empty()) return;
        options.shouldSkipRange = [parts = std::move(parts)](size_t start, size_t length) {
            for (const WordSpan& part : parts) {
                if (part.begin >= start + length) return false;
                if (part.end > start) return true;
            }
            return false;
        };
    };
    input->onSpellLanguageSuggested = [this](const std::string& code) { FollowLanguage(code); };
    Apply();
    if (controls_) controls_->SetVisible(true);
}

bool ComposerSpelling::Ready() {
    if (!Service().IsInitialized()) Service().SetPreferredLanguage(choices_.language);
    return Service().MakeReady();
}

void ComposerSpelling::Apply() {
    const bool checking = choices_.check && Ready();
    SpellLanguageDetectionOptions detection = Service().GetLanguageDetectionOptions();
    detection.enabled = choices_.autoLanguage;
    detection.minimumWords = kWordsToDetect;
    detection.triggerErrorRate = kWrongErrorRate;
    detection.acceptErrorRate = kDetectedErrorRate;
    Service().SetLanguageDetectionOptions(detection);
    Service().SetAutoCorrectEnabled(choices_.autoCorrect);
    if (auto input = input_.lock()) {
        const bool was = input->IsSpellCheckEnabled();
        input->SetSpellCheckEnabled(checking);          // switched on, it checks at once
        if (checking && was) input->RunSpellCheck();
    }
    ShowState();
}

void ComposerSpelling::ShowState() {
    if (!correct_ || !language_) return;
    const std::string code = Service().IsInitialized() ? Service().GetLanguage() : std::string();
    std::string text, tooltip;
    if (!choices_.check) {
        text = Tr("Spelling: off");
        tooltip = Tr("Spell checking is off - click to turn it on or pick a dictionary");
    } else if (code.empty()) {
        text = Tr("Spelling: no dictionary");
        tooltip = Tr("No spell check dictionary is loaded - click to pick one");
    } else {
        const std::string name = LanguageName(code);
        text = choices_.autoLanguage ? TrF("{0}: {1}", Tr("Auto"), name) : name;
        tooltip = choices_.autoLanguage
            ? TrF("Spell checked against {0} ({1}), detected automatically - click to change", name, code)
            : TrF("Spell checked against {0} ({1}) - click to change", name, code);
    }
    if (language_->GetText() != text) language_->SetText(text);
    language_->SetTooltip(tooltip);
    language_->SetAccessibleName(tooltip);

    // Nothing is corrected that is not checked: the box says what happens.
    showing_ = true;
    correct_->SetChecked(choices_.autoCorrect && choices_.check && !code.empty());
    showing_ = false;
    correct_->SetTooltip(Tr("Correct Spelling as You Type"));
}

void ComposerSpelling::Keep() {
    if (changed_) changed_();
}

void ComposerSpelling::SetChecking(bool on) {
    if (on && !Ready()) {
        ShowSpellCheckUnavailable(window_);
        ShowState();
        return;
    }
    choices_.check = on;
    Keep();
    Apply();
}

void ComposerSpelling::SetAutoCorrect(bool on) {
    // It corrects what the check finds, so it turns checking on as well.
    if (on && !Ready()) {
        ShowSpellCheckUnavailable(window_);
        ShowState();
        return;
    }
    choices_.autoCorrect = on;
    if (on) choices_.check = true;
    Keep();
    Apply();
}

void ComposerSpelling::ChooseAutomatic() {
    choices_.autoLanguage = true;
    choices_.check = true;
    Keep();
    Apply();                                            // what is written is checked again, and its language found
}

void ComposerSpelling::ChooseLanguage(const std::string& code) {
    if (!Service().SetLanguage(code)) {
        // Said, because keeping the old one silently looks like a spell
        // checker that has stopped working.
        const std::string current = Service().GetLanguage();
        UltraCanvasDialogManager::ShowInformation(
            current.empty() ? TrF("The {0} dictionary could not be loaded.\n\n"
                                  "Spell checking has no dictionary loaded.", LanguageName(code))
                            : TrF("The {0} dictionary could not be loaded.\n\n"
                                  "Spell checking is still using {1}.", LanguageName(code), LanguageName(current)),
            Tr("Spell Check Dictionary"), nullptr, window_);
        return;
    }
    choices_.language = Service().GetLanguage();
    choices_.autoLanguage = false;
    choices_.check = true;
    Keep();
    Apply();
}

void ComposerSpelling::FollowLanguage(const std::string& code) {
    if (!choices_.autoLanguage || !choices_.check || code.empty() || code == Service().GetLanguage()) return;
    if (!Service().SetLanguage(code)) return;
    choices_.language = Service().GetLanguage();        // the next start begins with it
    Keep();
    Apply();
}

std::vector<MenuItemData> ComposerSpelling::LanguageMenuItems() {
    std::vector<MenuItemData> items;
    MenuItemData check = MenuItemData::Checkbox(Tr("Check spelling"), choices_.check, [this](bool on) { SetChecking(on); });
    check.closesMenu = true;
    items.push_back(std::move(check));
    items.push_back(UltraCanvasSpellChecker::BuildReplacementListMenuItem());
    items.push_back(MenuItemData::Separator());

    std::vector<MenuItemData> languages;
    if (Ready()) {
        languages = UltraCanvasSpellChecker::BuildLanguageMenuItems(
            true, [this](const std::string& code) { ChooseLanguage(code); });
    }
    if (languages.empty()) {
        MenuItemData none = MenuItemData::Action(Tr("(no dictionaries installed)"), []() {});
        none.enabled = false;
        items.push_back(std::move(none));
        return items;
    }
    // One choice of all of them: automatic, or that language.
    MenuItemData automatic = MenuItemData::Radio(Tr("Detect Language Automatically"), languages.front().radioGroup,
                                                 choices_.autoLanguage, [this]() { ChooseAutomatic(); });
    automatic.closesMenu = true;
    items.push_back(std::move(automatic));
    for (MenuItemData& language : languages) {
        if (choices_.autoLanguage) language.checked = false;
        language.closesMenu = true;
        items.push_back(std::move(language));
    }
    return items;
}

void ComposerSpelling::OpenLanguageMenu() {
    if (!window_ || !language_) return;
    // Built on every opening: the marks and the list are as they are now.
    menu_ = std::make_shared<UltraCanvasMenu>("cc-spelling-menu", 0, 0, 260, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    for (const MenuItemData& item : LanguageMenuItems()) menu_->AddItem(item);
    PopupElementSettings settings;
    settings.closeByEscapeKey = true;
    settings.closeByClickOutside = true;
    menu_->OpenMenuAnchored(language_->GetBoundsInWindow(), *window_, settings);
}

} // namespace ChatCube
