// Apps/UltraMail/ui/UltraMailOutboxView.cpp
// Version: 0.6.0 - every text goes through Tr; the Tries column as wide as its title
// Version: 0.5.0 - the list and its rows follow a change of the look
// Version: 0.4.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.3.0 - Send now, Edit and Delete carry icons
// Version: 0.2.0 - SetNote; Edit and Delete while a send runs
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailOutboxView.h"
#include "UltraMailResultText.h"

#include "UltraCanvasListSelection.h"
#include "UltraMailTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <string>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

constexpr int kTriesColumn = 3, kStatusColumn = 4;
constexpr int kTriesWidth = 44, kStatusWidth = 220;

std::string Join(const std::vector<std::string>& v) {
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) out += (i ? ", " : "") + v[i];
    return out;
}

// Why it is still here, and where it is kept.
std::string StatusOf(const OutboxItem& item, bool sending, bool held) {
    std::string status;
    if (held)                       status = Tr("Open for correcting - not sent until it is sent again");
    else if (sending)               status = Tr("Sending…");
    else if (item.attempts == 0)    status = Tr("Waiting to be sent");
    else if (!item.lastError.empty()) {
        status = UpperFirst(item.lastError);
    }
    else                            status = Tr("Not sent yet");
    if (item.HasDraftCopy()) status += " · " + TrF("copy in {0}", item.draftsFolder);
    return status;
}

} // namespace

std::shared_ptr<UltraCanvasContainer> OutboxView::Build() {
    root_ = CreateContainer("outboxView", 0, 0, 0, 0);
    root_->SetPadding(Theme::kPagePadding);
    Theme::SetFill(root_, Theme::CardBackground);
    root_->layout.SetFlexColumn()
                 .SetFlexGap(Theme::kGap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    summary_ = Theme::MakeLine("outboxSummary", "", Theme::kControlHeight,
                               Theme::SizeBody(), Theme::TextSecondary);
    summary_->SetWrap(TextWrap::WrapWord);
    root_->AddChild(summary_);

    model_ = std::make_shared<UltraCanvasMultiColumnListModel>();
    model_->SetColumns({
        ListColumnDef(Tr("To"), 150),
        ListColumnDef(Tr("Subject"), 170),
        ListColumnDef(Tr("From"), 140),
        ListColumnDef(Tr("Tries"), kTriesWidth, TextAlignment::Right),
        ListColumnDef(Tr("Status"), kStatusWidth),
    });
    list_ = std::make_shared<UltraCanvasListView>("outboxList");
    list_->SetModel(model_);
    list_->SetSelection(std::make_shared<UltraCanvasSingleSelection>());
    ListViewStyle style;
    style.showHeader               = true;
    list_->SetStyle(style);
    // The app's text size and colour, the ink on the soft selection too.
    auto rows = std::make_shared<UltraCanvasDefaultListDelegate>();
    rows->SetFontSize(Theme::SizeBody());
    list_->SetDelegate(rows);
    Theme::Follow(list_, "style", [rows](UltraCanvasListView& l) {
        ListViewStyle look = ListViewStyle::FromTheme(UltraCanvasTheme::Current(), l.GetStyle());
        look.backgroundColor          = Theme::CardBackground();
        look.alternateRowColor        = Theme::CardBackground();
        look.headerBackgroundColor    = Theme::Sidebar();
        look.headerTextColor          = Theme::TextSecondary();
        look.headerFontSize           = Theme::SizeBody();
        look.gridLineColor            = Theme::Divider();
        look.selectionBackgroundColor = Theme::RowSelected();
        look.hoverBackgroundColor     = Theme::RowHover();
        l.SetStyle(look);
        rows->SetTextColor(Theme::TextPrimary());
        rows->SetSelectedTextColor(Theme::TextPrimary());
        l.RequestRedraw();
    });
    list_->SetColumnsResizable(true);
    Theme::SetFrame(list_, 1.0f, Theme::CardBorder, Theme::kControlRadius);
    list_->onSelectionChanged = [this](const std::vector<int>&) { UpdateButtons(); };
    // Double-click: open it to correct it (Edit).
    list_->onItemDoubleClicked = [this](int) {
        if (const int64_t id = SelectedId(); id && onEdit) onEdit(id);
    };
    // The whole error, which the column may cut short.
    list_->tooltipProvider = [this](int row, int) -> std::string {
        if (row < 0 || row >= static_cast<int>(items_.size())) return {};
        const OutboxItem& item = items_[static_cast<size_t>(row)];
        return item.lastError.empty() ? std::string() : TrF("Last attempt: {0}", item.lastError);
    };
    root_->AddChild(list_);
    list_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    auto buttons = CreateContainer("outboxButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttons->layout.SetFlexRow()
                   .SetFlexGap(Theme::kInnerGap)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto make = [&buttons](const std::string& id, const std::string& text, float width,
                           const std::string& tooltip, bool primary,
                           const std::string& icon = "") {
        auto b = CreateButton(id, 0, 0, width, Theme::kControlHeight, text);
        Theme::FitToLabel(b, width);
        if (primary) Theme::StylePrimary(b); else Theme::StyleSecondary(b);
        if (!icon.empty()) Theme::SetButtonIcon(b, icon);
        b->SetTooltip(tooltip);
        buttons->AddChild(b);
        return b;
    };
    sendNow_ = make("outboxSendNow", Tr("Send now"), 90,
                    Tr("Try to send every waiting message now"), true, "send");
    sendNow_->onClick = [this]() { if (onSendNow) onSendNow(); };
    edit_ = make("outboxEdit", Tr("Edit\xE2\x80\xA6"), 70,
                 Tr("Open the message to correct it; it leaves the outbox when you send it again"),
                 false, "edit");
    edit_->onClick = [this]() { if (const int64_t id = SelectedId(); id && onEdit) onEdit(id); };
    delete_ = make("outboxDelete", Tr("Delete"), 70,
                   Tr("Do not send this message; its copy in Drafts is deleted too"), false);
    Theme::StyleDanger(delete_);
    Theme::SetButtonIcon(delete_, "trash");   // after the style, which holds the icon's mask
    delete_->onClick = [this]() { if (const int64_t id = SelectedId(); id && onDelete) onDelete(id); };
    buttons->AddStretchSpacer(1);
    auto close = make("outboxClose", Tr("Close"), 80, "", false);
    close->onClick = [this]() { if (onClose) onClose(); };
    {
        ContainerStyle cs;
        cs.autoShowScrollbars = false;
        buttons->SetContainerStyle(cs);
    }
    root_->AddChild(buttons);
    buttons->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    SetItems(items_, sending_, held_);
    return root_;
}

void OutboxView::Resize(float width, float height) {
    if (root_) root_->SetElementSize(Size2Df(width, height));
}

void OutboxView::Release() {
    list_.reset();
    model_.reset();
    summary_.reset();
    sendNow_.reset();
    edit_.reset();
    delete_.reset();
    root_.reset();
}

void OutboxView::SetItems(const std::vector<OutboxItem>& items, bool sending,
                          const std::set<int64_t>& held) {
    const int64_t selected = SelectedId();
    items_ = items;
    sending_ = sending;
    held_ = held;
    if (!model_ || !list_) return;

    model_->Clear();
    int selectRow = -1;
    for (size_t i = 0; i < items_.size(); ++i) {
        const OutboxItem& item = items_[i];
        const Draft& d = item.draft;
        const std::string to = Join(!d.to.empty() ? d.to : !d.cc.empty() ? d.cc : d.bcc);
        model_->AddItem(MultiColumnListItem({
            to.empty() ? Tr("(no recipient)") : to,
            d.subject.empty() ? Tr("(no subject)") : d.subject,
            d.fromAddr,
            std::to_string(item.attempts),
            StatusOf(item, sending, held_.count(item.id) != 0),
        }));
        if (item.id == selected) selectRow = static_cast<int>(i);
    }
    list_->ResetSelection();
    if (selectRow >= 0) list_->GetSelection()->Select(selectRow);
    else if (!items_.empty()) list_->GetSelection()->Select(0);
    list_->RequestRedraw();

    // "Tries" is a short word in English only.
    if (IRenderContext* ctx = list_->GetRenderContext(); ctx && !list_->ColumnsUserAdjusted()) {
        const int tries = std::max(kTriesWidth, list_->MeasureHeaderWidth(ctx, kTriesColumn));
        list_->SetColumnWidth(kTriesColumn, tries);
        // Out of the last column, so the list needs no scrollbar for it.
        list_->SetColumnWidth(kStatusColumn, std::max(kStatusWidth / 2, kStatusWidth - (tries - kTriesWidth)));
    }

    UpdateSummary();
    UpdateButtons();
}

void OutboxView::SetNote(const std::string& note) {
    note_ = note;
    UpdateSummary();
}

void OutboxView::UpdateSummary() {
    if (!summary_) return;
    const size_t n = items_.size();
    std::string text = n == 0
        ? Tr("Nothing is waiting to be sent.")
        : TrN("{n} message is waiting to be sent. UltraMail tries again by itself - sooner when the "
              "connection is back. A message the server keeps refusing can be corrected (Edit) or "
              "deleted here.",
              "{n} messages are waiting to be sent. UltraMail tries again by itself - sooner when the "
              "connection is back. A message the server keeps refusing can be corrected (Edit) or "
              "deleted here.", static_cast<long long>(n));
    if (!note_.empty()) text += " " + note_;
    summary_->SetText(text);
}

int64_t OutboxView::SelectedId() const {
    if (!list_ || !list_->GetSelection()) return 0;
    const int row = list_->GetSelection()->GetCurrentRow();
    if (row < 0 || row >= static_cast<int>(items_.size())) return 0;
    return items_[static_cast<size_t>(row)].id;
}

void OutboxView::UpdateButtons() {
    const bool any = SelectedId() != 0;
    if (sendNow_) sendNow_->SetDisabled(items_.empty() || sending_);
    // Not while sending: the app runs them once the send has finished.
    if (edit_)    edit_->SetDisabled(!any);
    if (delete_)  delete_->SetDisabled(!any);
}

} // namespace UltraMail
