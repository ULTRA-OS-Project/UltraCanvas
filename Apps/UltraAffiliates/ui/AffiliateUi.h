// Apps/UltraAffiliates/ui/AffiliateUi.h
// What the window's pages share: the texts a person reads for the service's
// states, amounts, percentages, days and refusals; the small element helpers
// (a line, a wrapped text, a pill button, a section, a tile, a table); the
// form whose fields can carry what is wrong with them; and the worker that
// keeps a call to the store off the UI thread.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAAFFILIATES_AFFILIATEUI_H
#define ULTRAAFFILIATES_AFFILIATEUI_H

#include "../core/AffiliateClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAffiliates {

// ----- the texts -----
std::string Trimmed(const std::string& text);
std::string StateLabel(const std::string& state);          // an affiliate's: "Active"
UltraCanvas::BadgeVariant StateVariant(const std::string& state);
std::string SanctionLabel(const std::string& kind);        // "Blocked", "Banned", "Lifted"
std::string MoneyText(const Money& amount);                // "1.234,50 EUR"
std::string MoneyList(const std::vector<Money>& amounts);  // "12,00 EUR, 3,00 USD", "-" for none
std::string PercentText(const std::string& percent);       // "12.5" as "12,5 %"
std::string DaysText(int days);                            // "30 days"
std::string DayText(const std::string& iso);               // "2026-12-26" in the person's format
std::string WeekText(const std::string& iso);              // the day and month a week starts: "21.12."
std::string PriceText(const Product& product);             // "19,90 EUR a month"
std::string SourceText(const Commission& line);            // what earned it: "Your link", "Customer 12"
std::string CommissionText(const Commission& line);        // where it stands: "Pending until 12.01.2027"
std::string HeldText(const Commission& line);              // what is held back of it and until when; empty for nothing
// What a refusal means for the person; the service's own sentence where there is no text for it.
std::string ErrorText(const Error& error);
std::string FieldErrorText(const std::string& field, const FieldError& error);

// ----- the elements -----
namespace Ui {

constexpr float kPagePadding = 14.0f;
constexpr float kGap = 12.0f;
constexpr float kInnerGap = 8.0f;
constexpr float kControlHeight = 30.0f;
constexpr int kRowHeight = 28;
constexpr int kHeaderHeight = 28;

inline const UltraCanvas::ThemeRoles& Roles() { return UltraCanvas::UltraCanvasTheme::Current().roles; }
inline float FontSizeOf(UltraCanvas::ThemeTextRole role) {
    return static_cast<float>(UltraCanvas::UltraCanvasTheme::Current().FontSize(role));
}
inline float SizeTitle()   { return FontSizeOf(UltraCanvas::ThemeTextRole::Title); }
inline float SizeHeading() { return FontSizeOf(UltraCanvas::ThemeTextRole::Heading); }
inline float SizeBody()    { return FontSizeOf(UltraCanvas::ThemeTextRole::Body); }
inline float SizeSmall()   { return FontSizeOf(UltraCanvas::ThemeTextRole::Small); }

// One line of text that follows the theme.
std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeLine(const std::string& id, const std::string& text, float size,
         UltraCanvas::LabelVariant variant = UltraCanvas::LabelVariant::Body,
         UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal);
// A text that wraps and is as tall as its lines.
std::shared_ptr<UltraCanvas::UltraCanvasLabel>
MakeWrapped(const std::string& id, const std::string& text, float size,
            UltraCanvas::LabelVariant variant = UltraCanvas::LabelVariant::Body,
            UltraCanvas::FontWeight weight = UltraCanvas::FontWeight::Normal);
// A button as wide as its text, and never narrower than `minWidth`.
std::shared_ptr<UltraCanvas::UltraCanvasButton>
MakePill(const std::string& id, const std::string& text, float minWidth = 72.0f,
         UltraCanvas::ButtonVariant variant = UltraCanvas::ButtonVariant::Standard);
// A few lines to type in, with the border of a line of text.
std::shared_ptr<UltraCanvas::UltraCanvasTextArea> MakeArea(const std::string& id, const std::string& name, const std::string& text = {});
std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeRow(const std::string& id, float height = kControlHeight);
// A column as tall as what is in it.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeColumn(const std::string& id, float gap = kInnerGap);
// A column that scrolls, taking the room its parent has left.
std::shared_ptr<UltraCanvas::UltraCanvasContainer> MakeScrollColumn(const std::string& id, float gap = kInnerGap);
// A part of a page under a title of its own.
std::shared_ptr<UltraCanvas::UltraCanvasCard> MakeSection(const std::string& id, const std::string& title, const std::string& note = {});
// One number of a row of them: what it counts, and the number large.
std::shared_ptr<UltraCanvas::UltraCanvasCard> MakeTile(const std::string& id, const std::string& what, const std::string& value);
// Takes what is left of its row.
template <typename T>
std::shared_ptr<T> Grow(std::shared_ptr<T> element) {
    element->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(UltraCanvas::CSSLayout::Dimension::Px(0));
    return element;
}

// A table whose columns are as wide as what is in them, one of them taking
// the rest, and which is as tall as its rows - up to `mostRows`, then it
// scrolls. What has to be cut short is told in full under the pointer.
struct Column {
    std::string title;
    bool number = false;       // right-aligned
};
class Table : public UltraCanvas::UltraCanvasListView {
public:
    Table(const std::string& id, const std::vector<Column>& columns, int fillColumn = 0, int mostRows = 12);
    // `tips`: what there is to say about a row, shown under the pointer.
    void SetRows(const std::vector<std::vector<std::string>>& rows, const std::vector<std::string>& tips = {});
    int SelectedRow() const { return GetSelection() ? GetSelection()->GetCurrentRow() : -1; }
    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    std::shared_ptr<UltraCanvas::UltraCanvasMultiColumnListModel> rows_;
    std::vector<bool> numbers_;    // the columns of numbers
    std::vector<bool> cut_;        // the columns narrower than what is in them
    int fillColumn_ = 0;
    int mostRows_ = 12;
    bool sideways_ = false;        // numbers and nothing to cut: it scrolls sideways, in a line of its own under the rows

    void FitHeight();
};

// Captions and fields under each other; a field can have a line under it
// that says what goes in, and one that says what is wrong with it.
class Form {
public:
    explicit Form(const std::string& id);
    const std::shared_ptr<UltraCanvas::UltraCanvasContainer>& Element() const { return grid_; }

    // `name` is the service's name of the field.
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> AddLine(const std::string& name, const std::string& caption,
                                                               const std::string& hint = {}, const std::string& text = {});
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> AddArea(const std::string& name, const std::string& caption,
                                                              const std::string& hint = {}, const std::string& text = {});
    void AddRow(const std::string& name, const std::string& caption, const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& control,
                const std::string& hint = {});
    // The errors under their fields; empty takes them all away. What names
    // no field of this form comes back, a sentence each.
    std::string ShowErrors(const FieldErrors& errors);
    std::string Value(const std::string& name) const;   // trimmed; empty for a field the form has not
    bool Has(const std::string& name) const;

private:
    struct Row {
        std::string name;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> line;
        std::shared_ptr<UltraCanvas::UltraCanvasTextArea> area;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> hint, error;
    };
    std::string id_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> grid_;
    std::vector<Row> rows_;
};

} // namespace Ui

// ----- the worker -----
// A call to the store runs on a thread of its own and its answer comes back
// on the UI thread. The answer is dropped when the window is gone or
// `guard`, when given, has been switched off.
class Async {
public:
    explicit Async(UltraCanvas::UltraCanvasApplication& app) : app_(app), alive_(std::make_shared<bool>(true)) {}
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

private:
    UltraCanvas::UltraCanvasApplication& app_;
    std::shared_ptr<bool> alive_;
    std::vector<std::future<void>> jobs_;
};

} // namespace UltraAffiliates

#endif // ULTRAAFFILIATES_AFFILIATEUI_H
