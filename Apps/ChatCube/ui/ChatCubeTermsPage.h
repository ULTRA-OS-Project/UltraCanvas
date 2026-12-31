// Apps/ChatCube/ui/ChatCubeTermsPage.h
// The two pages between somebody's name and their ChatCube ID, in the main
// window: the terms of service and the privacy declaration to read, the terms
// to accept; then the house rules, one card each, every one to be ticked.
//
//   +----------------------------------------------------------------+
//   |                    Step 3 of 4: our house rules                |
//   |                         Our house rules                        |
//   |            What nobody does here. Tick every one ...           |
//   |  +---------------------------+  +---------------------------+  |
//   |  | (i) No violence       [x] |  | (i) No racism, ...    [ ] |  |
//   |  |     No threats, and no ...|  |     Nobody is attacked ...|  |
//   |  +---------------------------+  +---------------------------+  |
//   |  ...                                                           |
//   +----------------------------------------------------------------+
//   | [Back]           5 of 8 rules ticked               [Continue]  |
//   +----------------------------------------------------------------+
//
// A rule is ticked by a click anywhere on its card, or with its box from the
// keyboard. There is no "tick all": each is read. Continue waits for the last
// one. Nothing is ticked beforehand, and Back keeps what was ticked.
//
// Somebody who has an ID and has not accepted this version of the terms - an
// ID from before there were any, or newer terms - gets the same two pages
// once ChatCube is connected, with Later in the place of Back.
//
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeRules.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasCheckbox;
class UltraCanvasContainer;
class UltraCanvasLabel;
}

namespace ChatCube {

class ChatCubeTermsPage {
public:
    enum class Step { Terms, Rules };
    // For a new ID (steps 2 and 3 of 4), or for one that is here already:
    // with the terms it accepted before, "" for none.
    enum class Reason { NewId, FirstTerms, NewerTerms };

    // The element for the window, hidden until Show.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build();
    void Show(Step step, Reason reason);
    void Hide();
    // The step before; before the first one, onLeave (a phone's back key does what Back does).
    void GoBack();
    bool IsVisible() const;
    Step GetStep() const { return step_; }
    Reason GetReason() const { return reason_; }
    // As wide as the window has room for: two columns of rules, or one.
    void Layout(int windowWidth);
    // Nothing accepted, nothing ticked: for the next ID.
    void Reset();

    std::function<void(LegalText)> onRead;      // Read was clicked
    std::function<void()>          onLeave;     // back from the terms, or Later
    std::function<void()>          onAccepted;  // the terms accepted, every rule ticked

private:
    struct RuleCard {
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> card;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> words;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel>     title;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel>     phrase;
        std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  box;
    };
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTerms();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildRules();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildFoot();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> TextCard(LegalText text, const std::string& icon,
                                                                const std::string& title, const std::string& about);
    void AddRule(const HouseRule& rule);
    void Update();              // the words of the step, the progress, Continue
    void GoOn();
    size_t Ticked() const;
    void BringIntoView(UltraCanvas::UltraCanvasContainer& card);

    Step   step_ = Step::Terms;
    Reason reason_ = Reason::NewId;
    bool   narrow_ = false;     // a phone
    int    pressed_ = -1;       // the card the mouse went down on

    std::shared_ptr<UltraCanvas::UltraCanvasContainer> page_, scroll_, terms_, rules_, foot_, progress_, track_, progressDone_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     stepLabel_, title_, intro_, footnote_, count_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>  accept_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    back_, next_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasLabel>> textAbouts_;    // in the two texts' cards
    std::vector<RuleCard> cards_;
};

} // namespace ChatCube
