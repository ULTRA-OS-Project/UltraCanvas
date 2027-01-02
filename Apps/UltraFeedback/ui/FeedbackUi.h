// Apps/UltraFeedback/ui/FeedbackUi.h
// What the window and the form share: the small element helpers (a line, a
// wrapped text, a pill button, a row, a column), the texts a person reads for
// the service's kinds, statuses and field names, and the worker that keeps a
// call to the service off the UI thread.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_FEEDBACKUI_H
#define ULTRAFEEDBACK_FEEDBACKUI_H

#include "../core/FeedbackClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTheme.h"
#include "UltraNet/UltraNetCore.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraFeedback {

// ----- the texts -----
std::string KindLabel(const std::string& kind);        // "Error report"
std::string KindPlural(const std::string& kind);       // "Error reports"
std::string StatusLabel(const std::string& status);    // "In progress"
// The same of an item: a question to the team waits for somebody, and who
// that is reads differently on the two sides.
std::string StatusLabel(const Item& item, bool forTheTeam = false);
std::string HelpStatusLabel(const std::string& status, bool forTheTeam);
UltraCanvas::BadgeVariant StatusVariant(const std::string& status);
std::string FieldLabel(const std::string& name);       // "Steps to reproduce"
// A field answered from a short list: what is sent (`value`, the same in
// every language, so the team reads one word) and what the person reads.
struct Choice {
    std::string value, label;
};
std::vector<Choice> ChoicesOf(const std::string& field);   // empty: the field is typed
// What a question to the team can be about, and what one is about: the
// purchase by its name, else the choice's label.
std::vector<Choice> AboutChoices();
std::string AboutText(const Help& help);
// A field's answer as a person reads it: a choice's label, anything else as it is.
std::string FieldValueText(const std::string& field, const std::string& value);
// "UltraMail", "UltraCanvas (framework) - Menus and dialogs", the name typed for Other, or "".
std::string ProductText(const std::vector<Product>& products, const Item& item);
// The day of an ISO time ("2026-12-02T10:11:12Z") in the person's format.
std::string DayText(const std::string& iso);
// This machine, for an error report: the system and this application's version.
std::string SystemText();

// ----- the elements -----
namespace Ui {

constexpr float kPagePadding = 14.0f;
constexpr float kGap = 10.0f;
constexpr float kInnerGap = 8.0f;
constexpr float kControlHeight = 30.0f;

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline float FontSizeOf(UltraCanvas::ThemeTextRole role) {
    return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(role));
}
inline float SizeTitle()   { return FontSizeOf(UltraCanvas::ThemeTextRole::Title); }
inline float SizeHeading() { return FontSizeOf(UltraCanvas::ThemeTextRole::Heading); }
inline float SizeBody()    { return FontSizeOf(UltraCanvas::ThemeTextRole::Body); }
inline float SizeSmall()   { return FontSizeOf(UltraCanvas::ThemeTextRole::Small); }

// One line of text that follows the theme.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeLine(const std::string& id, const std::string& text, float size,
         UltraCanvas::LabelVariant variant = UltraCanvas::LabelVariant::Body,
         UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal) {
    auto label = UltraCanvas::CreateLabel(id, 0, 0, 0, size + 12.0f, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    return label;
}

// A text that wraps and is as tall as its lines.
inline std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeWrapped(const std::string& id, const std::string& text, float size,
            UltraCanvas::LabelVariant variant = UltraCanvas::LabelVariant::Body,
            UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal) {
    auto label = MakeLine(id, text, size, variant, weight);
    label->SetWrap(UltraCanvas::TextWrap::WrapWord);
    label->size.height = UltraCanvas::CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexShrink(0);
    return label;
}

// A tick with its text over as many lines as it needs. One line cut off at its
// end says less than it should, or the opposite: "the sender does not see it".
inline std::shared_ptr<UltraCanvas::UltraCanvasCheckbox>
MakeCheck(const std::string& id, const std::string& text, bool checked) {
    auto check = UltraCanvas::UltraCanvasCheckbox::CreateCheckbox(id, 0, 0, 0, kControlHeight, text, checked);
    check->SetLabelWrap(true);
    check->size.height = UltraCanvas::CSSLayout::Dimension::Auto();
    UltraCanvas::CSSLayout::BoxConstraints limits = check->boxConstraints.value_or(UltraCanvas::CSSLayout::BoxConstraints{});
    limits.minHeight = UltraCanvas::CSSLayout::Dimension::Px(kControlHeight);
    check->boxConstraints = limits;
    return check;
}

// A card of a list: its title at the body size in bold and the line under
// it small, so a list reads as a list rather than as a row of headlines. The
// colours stay the theme's; the sizes are set again when the theme changes
// (the windows rebuild their lists then).
inline void QuietCard(const std::shared_ptr<UltraCanvas::UltraCanvasCard>& card) {
    if (auto title = card->GetTitleLabel()) {
        title->SetFontSize(SizeBody());
        title->SetFontWeight(UltraCanvas::FontWeight::Bold);
    }
    if (auto subtitle = card->GetSubtitleLabel()) subtitle->SetFontSize(SizeSmall());
}

// A badge at a card's top right corner, beside the first line of its title
// however many lines the card has.
inline void SetCardBadge(const std::shared_ptr<UltraCanvas::UltraCanvasCard>& card,
                         const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& badge) {
    badge->layoutItem.SetAlignSelf(UltraCanvas::CSSLayout::AlignSelf::Start);
    card->SetTrailing(badge);
}

// A button as wide as its text, and never narrower than `minWidth`.
inline std::shared_ptr<UltraCanvas::UltraCanvasButton>
MakePill(const std::string& id, const std::string& text, float minWidth = 72.0f,
         UltraCanvas::ButtonVariant variant = UltraCanvas::ButtonVariant::Standard) {
    auto button = UltraCanvas::CreateButton(id, 0, 0, minWidth, kControlHeight, text);
    button->size.width = UltraCanvas::CSSLayout::Dimension::Auto();
    UltraCanvas::CSSLayout::BoxConstraints limits =
        button->boxConstraints.value_or(UltraCanvas::CSSLayout::BoxConstraints{});
    limits.minWidth = UltraCanvas::CSSLayout::Dimension::Px(minWidth);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    button->SetThemeVariant(variant);
    button->SetFollowTheme(true);
    return button;
}

inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeRow(const std::string& id, float height = kControlHeight) {
    auto row = UltraCanvas::CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(kInnerGap).SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

// A column as tall as what is in it.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeColumn(const std::string& id, float gap = kInnerGap) {
    auto column = UltraCanvas::CreateContainer(id, 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
    column->size.height = UltraCanvas::CSSLayout::Dimension::Auto();
    column->layoutItem.SetFlexShrink(0);
    return column;
}

// A column that scrolls, taking the room its parent has left.
inline std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeScrollColumn(const std::string& id, float gap = kInnerGap) {
    // The bar comes when the content is taller than the pane, and only then.
    auto column = UltraCanvas::CreateContainer(id, 0, 0, 0, 0);
    UltraCanvas::ContainerStyle style = column->GetContainerStyle();
    style.autoShowScrollbars = true;
    style.autoShowHorizontalScrollbar = false;   // the content wraps to the pane's width
    column->SetContainerStyle(style);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(UltraCanvas::CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(UltraCanvas::CSSLayout::Dimension::Px(0));
    column->SetPadding(2);
    return column;
}

} // namespace Ui

// ----- the worker -----
// A call to the service runs on a thread of its own and its answer comes
// back on the UI thread - unless the window is gone by then, or the `guard`
// the caller handed in has been switched off (a dialog that closed).
class Async {
public:
    explicit Async(UltraCanvas::UltraCanvasApplication& app) : app_(app), alive_(std::make_shared<std::atomic<bool>>(true)) {}
    ~Async() {
        *alive_ = false;
        for (auto& job : jobs_) job.wait();
    }
    Async(const Async&) = delete;
    Async& operator=(const Async&) = delete;

    template <typename Work, typename Then>
    void Run(Work work, Then then, std::shared_ptr<bool> guard = nullptr) {
        jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(),
                                   [](std::future<void>& job) {
                                       return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
                                   }),
                    jobs_.end());
        jobs_.push_back(std::async(std::launch::async,
            [app = &app_, alive = alive_, guard = std::move(guard), work = std::move(work), then = std::move(then)]() mutable {
                auto result = std::make_shared<decltype(work())>(work());
                app->PostToUIThread([alive, guard, result, then = std::move(then)]() mutable {
                    if (*alive && (!guard || *guard)) then(*result);
                });
            }));
    }

    // A file, which may take minutes: it is given up when the window goes. What
    // is sent is not - see Run: it is waited for.
    template <typename Work, typename Then>
    void Fetch(Work work, Then then, std::shared_ptr<bool> guard = nullptr) {
        Run([work = std::move(work), alive = alive_]() mutable {
                struct Stopping {
                    std::function<bool()> before;
                    ~Stopping() { ::UltraNet_SetThreadAbortCheck(std::move(before)); }
                } stopping{::UltraNet_SetThreadAbortCheck([alive]() { return !alive->load(); })};
                return work();
            },
            std::move(then), std::move(guard));
    }

private:
    UltraCanvas::UltraCanvasApplication& app_;
    std::shared_ptr<std::atomic<bool>> alive_;
    std::vector<std::future<void>> jobs_;
};

} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_FEEDBACKUI_H
