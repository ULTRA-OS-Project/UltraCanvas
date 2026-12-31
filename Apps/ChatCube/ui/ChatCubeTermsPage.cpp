// Apps/ChatCube/ui/ChatCubeTermsPage.cpp
// The terms and the house rules before a ChatCube ID - see the header.
// Version: 0.1.2 - the corners are the theme's
// Version: 0.1.1 - the room beside the cards is ScrollbarStyle::Gutter(), the theme's
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeTermsPage.h"
#include "ChatCubeControls.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr float kPagePadding = 20;
constexpr float kTermsWidth = 560;          // the terms' cards
constexpr float kRulesWidth = 860;          // the rules', two beside each other
constexpr float kTwoColumns = 700;          // from this width on
constexpr float kCardGap = 10;
constexpr float kCardPadding = 14;
constexpr float kIconSide = 40;             // the round field an icon is on
constexpr float kInCard = 12;               // between icon, words and box
constexpr float kBoxSide = 28;              // a box of 20 and its focus ring
constexpr float kReadWidth = 84;
constexpr float kProgressWidth = 160;
constexpr float kProgressNarrow = 80;         // on a phone

void SetWidth(const std::shared_ptr<UltraCanvasUIElement>& element, float width) {
    if (!element || element->size.width.value == width) return;
    element->size.width = CSSLayout::Dimension::Px(width);
    element->InvalidateLayout();
}

// An icon on a round field in the soft accent.
std::shared_ptr<UltraCanvasContainer> RoundIcon(const std::string& id, const std::string& icon) {
    auto field = std::make_shared<UltraCanvasContainer>(id);
    field->layout.SetFlexRow()
        .SetFlexAlignItems(CSSLayout::AlignItems::Center)
        .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    field->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    field->size.width = CSSLayout::Dimension::Px(kIconSide);
    field->size.height = CSSLayout::Dimension::Px(kIconSide);
    OnLook(field, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().accentSoft);
        c.SetBorders(0.0f, L().accentSoft, kIconSide / 2);
    });
    field->AddChild(MakeIcon(id + "-icon", icon, 22, &Look::accent));
    return field;
}

// A card at rest, and one that is ticked.
void PaintCard(UltraCanvasContainer& card, bool ticked) {
    card.SetBackgroundColor(L().panel);
    // (One width for both: a card that grew would push the ones after it.)
    card.SetBorders(1.5f, ticked ? L().accent : L().line, 12.0f);
}

std::shared_ptr<UltraCanvasContainer> MakeCard(const std::string& id) {
    auto card = MakeRow(id, static_cast<int>(kInCard));
    card->SetPadding(12, kCardPadding, 12, kCardPadding);
    return card;
}

std::shared_ptr<UltraCanvasLabel> Words(const std::string& id, const std::string& text, float size, LookRole role) {
    auto label = MakeLabel(id, text, size, role);
    label->SetWrap(TextWrap::WrapWord);
    return label;
}

std::shared_ptr<UltraCanvasContainer> WordsColumn(const std::string& id) {
    auto column = std::make_shared<UltraCanvasContainer>(id);
    column->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    return column;
}

} // namespace

std::shared_ptr<UltraCanvasContainer> ChatCubeTermsPage::Build() {
    page_ = std::make_shared<UltraCanvasContainer>("cc-terms");
    page_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    scroll_ = MakeScrollPage("cc-terms-scroll", 8);
    // (The room at its edges is the children's: a padding is where a scrolled
    // page is cut off, and the cards would end in the middle of the window.)
    scroll_->SetPadding(0);
    page_->AddChild(scroll_);
    // In the middle of a window with room to spare; at the top of any other.
    scroll_->AddStretchSpacer();
    stepLabel_ = MakeLabel("cc-terms-step", "", 9.0f, &Look::inkMuted);
    stepLabel_->SetAlignment(TextAlignment::Center);
    stepLabel_->SetMargin(22, 0, 0, 0);
    scroll_->AddChild(stepLabel_);
    title_ = Words("cc-terms-title", "", 20.0f, &Look::ink);
    title_->SetFontWeight(FontWeight::Bold);
    title_->SetAlignment(TextAlignment::Center);
    scroll_->AddChild(title_);
    intro_ = Words("cc-terms-intro", "", 11.0f, &Look::inkMuted);
    intro_->SetAlignment(TextAlignment::Center);
    intro_->SetMargin(0, 0, 10, 0);
    scroll_->AddChild(intro_);
    scroll_->AddChild(BuildTerms());
    scroll_->AddChild(BuildRules());
    footnote_ = Words("cc-terms-footnote", "", 9.0f, &Look::inkMuted);
    footnote_->SetAlignment(TextAlignment::Center);
    footnote_->SetMargin(6, 0, 18, 0);
    scroll_->AddChild(footnote_);
    scroll_->AddStretchSpacer();

    page_->AddChild(BuildFoot());
    page_->SetVisible(false);
    return page_;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeTermsPage::BuildTerms() {
    terms_ = std::make_shared<UltraCanvasContainer>("cc-terms-texts");
    terms_->layout.SetFlexColumn().SetFlexGap(kCardGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    terms_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    terms_->AddChild(TextCard(LegalText::Terms, "terms", Tr("Terms of service"),
                              Tr("What ChatCube is, what you may do with it, and what you can expect from us.")));
    terms_->AddChild(TextCard(LegalText::Privacy, "privacy", Tr("Privacy declaration"),
                              Tr("What the relay keeps about you and for how long - and what nobody but you and "
                                 "your contacts can read.")));
    accept_ = MakeCheckbox("cc-terms-accept", Tr("I accept the terms of service"), static_cast<int>(kTermsWidth));
    accept_->SetMargin(8, 0, 0, 0);
    accept_->onStateChanged = [this](CheckedState, CheckedState) { Update(); };
    terms_->AddChild(accept_);
    return terms_;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeTermsPage::TextCard(LegalText text, const std::string& icon,
                                                                  const std::string& title, const std::string& about) {
    const std::string id = "cc-terms-" + icon;
    auto card = MakeCard(id);
    OnLook(card, [](UltraCanvasContainer& c) { PaintCard(c, false); });
    card->AddChild(RoundIcon(id + "-field", icon));
    auto words = WordsColumn(id + "-words");
    auto heading = MakeLabel(id + "-title", title, 11.0f);
    heading->SetFontWeight(FontWeight::Bold);
    words->AddChild(heading);
    auto phrase = Words(id + "-about", about, kTextFont, &Look::inkMuted);
    words->AddChild(phrase);
    textAbouts_.push_back(phrase);
    card->AddChild(words);
    auto read = MakeButton(id + "-read", TrC("a text", "Read"), static_cast<int>(kReadWidth));
    read->SetAccessibleName(TrC("a text", "Read") + ": " + title);
    read->SetOnClick([this, text]() { if (onRead) onRead(text); });
    card->AddChild(read);
    return card;
}

std::shared_ptr<UltraCanvasContainer> ChatCubeTermsPage::BuildRules() {
    rules_ = std::make_shared<UltraCanvasContainer>("cc-rules");
    rules_->layout.SetFlexRow().SetFlexGap(kCardGap).SetFlexWrap(CSSLayout::FlexWrap::Wrap)
        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rules_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    const std::vector<HouseRule> rules = HouseRules();
    cards_.reserve(rules.size());
    for (const HouseRule& rule : rules) AddRule(rule);
    return rules_;
}

void ChatCubeTermsPage::AddRule(const HouseRule& rule) {
    const int index = static_cast<int>(cards_.size());
    const std::string id = "cc-rule-" + rule.id;
    RuleCard c;
    c.card = MakeCard(id);
    c.card->AddChild(RoundIcon(id + "-field", rule.icon));
    c.words = WordsColumn(id + "-words");
    c.title = Words(id + "-title", rule.title, 11.0f, &Look::ink);
    c.title->SetFontWeight(FontWeight::Bold);
    c.words->AddChild(c.title);
    c.phrase = Words(id + "-phrase", rule.phrase, kTextFont, &Look::inkMuted);
    c.words->AddChild(c.phrase);
    c.card->AddChild(c.words);
    c.box = MakeCheckbox(id + "-box", "", static_cast<int>(kBoxSide));
    OnLook(c.box, [](UltraCanvasCheckbox& box) {
        CheckboxVisualStyle style = box.GetVisualStyle();
        style.boxSize = 20.0f;
        style.cornerRadius = ThemeRadius::Control;
        style.checkmarkThickness = 2.6f;
        box.SetVisualStyle(style);
    });
    // Read out with its rule: the box itself has no words.
    c.box->SetAccessibleName(rule.title + ". " + rule.phrase);
    c.card->AddChild(c.box);

    c.box->onStateChanged = [this, index](CheckedState, CheckedState now) {
        PaintCard(*cards_[static_cast<size_t>(index)].card, now == CheckedState::Checked);
        Update();
    };
    // Reached with Tab, a card below the window's edge comes into sight. (On
    // the key's way up, which is the new box's: a click that moved the page
    // under itself would miss.)
    c.box->eventCallback = [this, index](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Tab)
            BringIntoView(*cards_[static_cast<size_t>(index)].card);
        return false;
    };
    // The rest of the card ticks it too (the box takes its own clicks).
    UltraCanvasContainer* card = c.card.get();
    card->eventCallback = [this, index, card](const UCEvent& event) {
        if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Left) {
            pressed_ = index;
            return false;                   // a finger may yet scroll the page
        }
        if (event.type != UCEventType::MouseUp || event.button != UCMouseButton::Left) return false;
        const bool here = pressed_ == index && card->Contains(event.pointer);
        pressed_ = -1;
        if (!here) return false;
        UltraCanvasCheckbox& box = *cards_[static_cast<size_t>(index)].box;
        box.SetChecked(!box.IsChecked());
        return true;
    };
    for (UltraCanvasUIElement* part : {static_cast<UltraCanvasUIElement*>(c.card.get()),
                                       static_cast<UltraCanvasUIElement*>(c.words.get()),
                                       static_cast<UltraCanvasUIElement*>(c.title.get()),
                                       static_cast<UltraCanvasUIElement*>(c.phrase.get()),
                                       static_cast<UltraCanvasUIElement*>(c.box.get())})
        part->SetMouseCursor(UCMouseCursor::Hand);
    rules_->AddChild(c.card);
    cards_.push_back(c);
    OnLook(c.card, [this, index](UltraCanvasContainer& e) {
        PaintCard(e, cards_[static_cast<size_t>(index)].box->IsChecked());
    });
}

std::shared_ptr<UltraCanvasContainer> ChatCubeTermsPage::BuildFoot() {
    auto bar = std::make_shared<UltraCanvasContainer>("cc-terms-bar");
    bar->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    bar->SetPadding(12, kPagePadding, 14, kPagePadding);
    OnLook(bar, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorderTop(1, L().line);
    });
    foot_ = MakeRow("cc-terms-foot", 12);
    foot_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    foot_->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    back_ = MakeButton("cc-terms-back", Tr("Back"), 100);
    back_->SetOnClick([this]() { GoBack(); });
    foot_->AddChild(back_);

    // How far one is: "5 of 8 rules ticked", over a bar.
    progress_ = std::make_shared<UltraCanvasContainer>("cc-terms-progress");
    progress_->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    progress_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    count_ = MakeLabel("cc-terms-count", "", 9.0f, &Look::inkMuted);
    count_->SetAlignment(TextAlignment::Center);
    progress_->AddChild(count_);
    track_ = std::make_shared<UltraCanvasContainer>("cc-terms-track");
    track_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    track_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    track_->size.width = CSSLayout::Dimension::Px(kProgressWidth);
    track_->size.height = CSSLayout::Dimension::Px(4);
    OnLook(track_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().line);
        c.SetBorders(0.0f, L().line, 2.0f);
    });
    progressDone_ = std::make_shared<UltraCanvasContainer>("cc-terms-done");
    progressDone_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    progressDone_->size.width = CSSLayout::Dimension::Px(0);
    OnLook(progressDone_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().accent);
        c.SetBorders(0.0f, L().accent, 2.0f);
    });
    track_->AddChild(progressDone_);
    progress_->AddChild(track_);
    foot_->AddChild(progress_);

    next_ = MakeButton("cc-terms-next", Tr("Continue"), 130, true);
    next_->SetOnClick([this]() { GoOn(); });
    foot_->AddChild(next_);
    bar->AddChild(foot_);
    return bar;
}

void ChatCubeTermsPage::Show(Step step, Reason reason) {
    if (!page_) return;
    step_ = step;
    reason_ = reason;
    terms_->SetVisible(step == Step::Terms);
    rules_->SetVisible(step == Step::Rules);
    progress_->SetVisible(step == Step::Rules);
    if (reason == Reason::NewId)
        stepLabel_->SetText(step == Step::Terms ? Tr("Step 2 of 4: the terms") : Tr("Step 3 of 4: our house rules"));
    stepLabel_->SetVisible(reason == Reason::NewId);
    if (step == Step::Terms) {
        title_->SetText(reason == Reason::NewerTerms ? Tr("The terms have changed") : Tr("Terms and privacy"));
        intro_->SetText(reason == Reason::NewId ? Tr("What you and we agree on, before your ID is made.")
                                                : Tr("What you and we agree on. Your ID and your chats stay as they are."));
        footnote_->SetText(TrF("Version {0}. Both texts are always in Settings > Extras > About.", LegalVersion()));
    } else {
        title_->SetText(Tr("Our house rules"));
        intro_->SetText(Tr("What nobody does on ChatCube. Please read and tick each one."));
        footnote_->SetText(Tr("We cannot read your messages: they are end-to-end encrypted. But anyone can report what "
                              "breaks these rules, and we block the IDs that do."));
    }
    back_->SetText(step == Step::Terms && reason != Reason::NewId ? Tr("Later") : Tr("Back"));
    page_->SetVisible(true);
    scroll_->ScrollToVertical(0);
    Update();
    page_->InvalidateLayout();
    // The first thing to do on it, for the keyboard.
    if (step == Step::Terms) accept_->SetFocus(true);
    else if (!cards_.empty()) cards_.front().box->SetFocus(true);
}

void ChatCubeTermsPage::Hide() {
    if (page_) page_->SetVisible(false);
}

void ChatCubeTermsPage::GoBack() {
    if (step_ == Step::Rules) return Show(Step::Terms, reason_);
    if (onLeave) onLeave();
}

bool ChatCubeTermsPage::IsVisible() const { return page_ && page_->IsVisible(); }

void ChatCubeTermsPage::Reset() {
    if (!page_) return;
    accept_->SetChecked(false);
    for (RuleCard& c : cards_) c.box->SetChecked(false);
}

void ChatCubeTermsPage::BringIntoView(UltraCanvasContainer& card) {
    const float top = card.GetYInWindow() - scroll_->GetYInWindow() - kCardGap;
    const float below = top + card.GetHeight() + 2 * kCardGap - scroll_->GetHeight();
    if (top < 0) scroll_->ScrollByVertical(static_cast<int>(top));
    else if (below > 0) scroll_->ScrollByVertical(static_cast<int>(below));
}

size_t ChatCubeTermsPage::Ticked() const {
    return static_cast<size_t>(std::count_if(cards_.begin(), cards_.end(),
                                             [](const RuleCard& c) { return c.box->IsChecked(); }));
}

void ChatCubeTermsPage::Update() {
    if (!next_) return;
    const size_t ticked = Ticked();
    count_->SetText(narrow_ ? TrF("{0} of {1}", ticked, cards_.size())
                    : ticked == cards_.size() ? Tr("All rules ticked")
                                              : TrF("{0} of {1} rules ticked", ticked, cards_.size()));
    const float whole = narrow_ ? kProgressNarrow : kProgressWidth;
    SetWidth(track_, whole);
    SetWidth(progressDone_, cards_.empty() ? 0.0f : whole * static_cast<float>(ticked) /
                                                        static_cast<float>(cards_.size()));
    next_->SetDisabled(step_ == Step::Terms ? !accept_->IsChecked() : ticked < cards_.size());
    page_->RequestRedraw();
}

void ChatCubeTermsPage::GoOn() {
    if (step_ == Step::Terms) {
        if (accept_->IsChecked()) Show(Step::Rules, reason_);
        return;
    }
    if (accept_->IsChecked() && Ticked() == cards_.size() && onAccepted) onAccepted();
}

void ChatCubeTermsPage::Layout(int windowWidth) {
    if (!page_ || windowWidth <= 0) return;
    // A phone: less room at the edges, and few words between the two buttons.
    narrow_ = windowWidth < 520;
    const float edge = narrow_ ? 12.0f : kPagePadding;
    // (The page's scroll bar takes its room beside the cards.)
    const float bar = static_cast<float>(scroll_->GetContainerStyle().scrollbarStyle.Gutter());
    const float room = std::max(220.0f, static_cast<float>(windowWidth) - 2 * edge - bar);
    const float terms = std::min(room, kTermsWidth);
    const float rules = std::min(room, kRulesWidth);
    const bool two = rules >= kTwoColumns;
    // Whole pixels: two halves and the gap must not be wider than the row.
    const float card = two ? static_cast<float>(static_cast<int>((rules - kCardGap) / 2)) : rules;
    for (const auto& label : {title_, intro_, footnote_}) SetWidth(label, terms);
    SetWidth(terms_, terms);
    SetWidth(accept_, terms);
    for (const auto& about : textAbouts_)
        SetWidth(about, terms - 2 * kCardPadding - kIconSide - kReadWidth - 2 * kInCard - 2);
    SetWidth(rules_, rules);
    for (RuleCard& c : cards_) {
        const float words = card - 2 * kCardPadding - kIconSide - kBoxSide - 2 * kInCard - 3;
        SetWidth(c.card, card);
        SetWidth(c.title, words);
        SetWidth(c.phrase, words);
    }
    foot_->GetParentContainer()->SetPadding(12, edge, 14, edge);
    SetWidth(foot_, std::min(static_cast<float>(windowWidth) - 2 * edge, rules + (two ? 0.0f : bar)));
    Update();
    page_->InvalidateLayout();
}

} // namespace ChatCube
