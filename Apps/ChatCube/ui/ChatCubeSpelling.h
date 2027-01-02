// Apps/ChatCube/ui/ChatCubeSpelling.h
// The spelling of the message field: misspelled words are marked, corrected as
// they are typed when that is on, and checked in the language the message is
// written in - found by itself, or the one the owner chose.
//
// At the right end of the status line stand the two controls: the box
// "Auto-correct", and the language in use, "Auto: Deutsch" while it is found
// automatically and "Deutsch" when it was chosen. A click on it opens the list.
//
// The checking itself is the framework's (UltraCanvasSpellChecker and the text
// area); the dictionaries are the computer's. Code, addresses, @names and the
// like are left alone (PartsNotSpelled, ChatCubeLinks.h). On a phone there is
// none of this: its keyboard corrects and suggests by itself.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
struct MenuItemData;
class UltraCanvasButton;
class UltraCanvasCheckbox;
class UltraCanvasContainer;
class UltraCanvasMenu;
class UltraCanvasTextArea;
class UltraCanvasWindowBase;
}

namespace ChatCube {

// What is kept between starts (Settings).
struct SpellingChoices {
    bool        check = true;            // mark misspelled words
    bool        autoCorrect = false;     // correct a word once it is typed
    bool        autoLanguage = true;     // follow the language the message is written in
    std::string language;                // a dictionary's code, the one used last; "" = the desktop's language
};

class ComposerSpelling {
public:
    // `choices` are the window's, which outlive this; `changed` is called
    // after one of them was changed here, to keep them.
    ComposerSpelling(SpellingChoices& choices, std::function<void()> changed);
    ~ComposerSpelling();
    ComposerSpelling(const ComposerSpelling&) = delete;
    ComposerSpelling& operator=(const ComposerSpelling&) = delete;

    // The two controls, for the status line of `window`. Hidden until Start.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildControls(UltraCanvas::UltraCanvasWindowBase& window);

    // Checks `input` from now on. It looks for the computer's dictionaries
    // and loads one, so it is called once the window is up. Again: nothing.
    void Start(const std::shared_ptr<UltraCanvas::UltraCanvasTextArea>& input);

    // What a click on the language opens: Check spelling, the replacement
    // list, then "Detect Language Automatically" and the languages, one of
    // which is chosen.
    std::vector<UltraCanvas::MenuItemData> LanguageMenuItems();

private:
    bool Ready();                                       // the checker runs and has a dictionary
    void Apply();                                       // the choices, onto the checker and the field
    void ShowState();                                   // ... and onto the two controls
    void Keep();
    void SetChecking(bool on);
    void SetAutoCorrect(bool on);
    void ChooseAutomatic();
    void ChooseLanguage(const std::string& code);       // by hand: no longer automatic
    void FollowLanguage(const std::string& code);       // found in what is written
    void OpenLanguageMenu();

    SpellingChoices&      choices_;
    std::function<void()> changed_;
    bool                  started_ = false;
    bool                  showing_ = false;             // ShowState sets the box: no click of the owner's
    std::string           firstWord_;                   // of the message last checked: another one, another message
    std::weak_ptr<UltraCanvas::UltraCanvasTextArea>    input_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> controls_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  correct_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    language_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu>      menu_;
    UltraCanvas::UltraCanvasWindowBase*                window_ = nullptr;
};

} // namespace ChatCube
