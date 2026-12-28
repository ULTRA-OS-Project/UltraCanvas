// Apps/UltraMail/ui/UltraMailMailView.cpp
// Version: 0.29.0 - the five messages below the selected one and the two above are made ready
//                   (PrefetchAround), so opening one of them shows it at once
// Version: 0.28.2 - the filter panel's date fields show a whole date in a narrow list too:
//                   its Clear button goes under them there
// Version: 0.28.1 - the search field is emptied on a switch to another account, and filled
//                   again on the way back (it narrowed the next account's list)
// Version: 0.28.0 - the drafts kept on this computer in the account's Drafts folder: their
//                   rows name the recipients, a double click opens them for writing, and
//                   Edit and Delete are what their menu offers; Add folder under the tree
// Version: 0.27.0 - messages being deleted show it at once: their rows red, "deleting {n}…"
//                   in the title, each row gone as the server confirms it (MarkDeleting,
//                   MessageDeleted); a second Delete leaves them alone
// Version: 0.26.0 - a filter belongs to its account: leaving a filtered account parks it,
//                   the next account's list starts unfiltered, and coming back puts it on
//                   again and asks: "The account ... has the filter activated "...".",
//                   Keep filter / Reset filter (a moment after the switch); a message
//                   OpenMessage cannot show for a filter or the search takes them off
// Version: 0.25.1 - the title's "{n} messages" and "{n} unread" are mail's own texts (TrNC "mail"),
//                   not the ones shared with chat-style applications
// Version: 0.25.0 - the search field also finds a word in the text of the downloaded
//                   messages (IndexBodyText, read off the UI thread); the Date column in
//                   local time (it was UTC); the texts that bypassed Tr go through it
// Version: 0.24.0 - several messages selected at once and acted on together (the row
//                   menu, the Delete key); "Delete" in the row menu; the filter panel
//                   beside the search field (an address, the subject, a span of days);
//                   a refresh of the list keeps it scrolled where it was instead of
//                   bringing the selected message back into view; a message deleted
//                   or moved from here hands the pane to the next one
// Version: 0.23.0 - the reading pane's "Add to contacts" (a "Re:" from a stranger) goes
//                   to onAddContact
// Version: 0.22.0 - the panes, the folder tree and the message list follow a change of the look (Theme::Follow); the cards are the look's
// Version: 0.21.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.20.0 - SetSecureKeys / onCertificateLearnt for signed and encrypted mail
// Version: 0.19.1 - RescanSender reads the message files through UltraMailStorage
// Version: 0.19.0 - ShowInbox: an account's inbox under a filter (the account bar's
//                  counters); onFilterChanged; the "today" fact for New today
// Version: 0.18.1 - a row's tooltip only where its cell cut the text off: the
//                   sender's name and address, the whole subject or the date,
//                   on one line (it was "sender <address> - unread" and the
//                   date on a second line, over every cell)
// Version: 0.18.0 - the Date column is as wide as its widest date plus 6 px, and
//                   never narrower than its header's caption and sort triangle;
//                   re-measured from UltraCanvasListView::OnModelChanged
// Version: 0.17.0 - Always trust / Block this sender / Block everything from the
//                   domain in both menus; RescanSender (off the UI thread)
// Version: 0.16.0 - the reading pane's sender menu: copy the address, the
//                   sender's mail, the address book, spam (SenderMenuItems)
// Version: 0.15.0 - RecheckShownMessage: the message on screen scanned again when
//                   the scam warnings change
// Version: 0.14.2 - ShowPendingPreviewNow: the selected message in the window's
//                  first frame at start
// Version: 0.14.1 - the folder tree, the list's rebuild and the reading pane in
//                  the timing trace, step by step (UltraMailTrace.h)
// Version: 0.14.0 - OpenMessage
// Version: 0.13.0 - a row whose badge has no icon asks for it when painted
//                   (lazy sender icons); IconCached shows it when it arrives
// Version: 0.12.0 - folders by the server's own separator ("INBOX.Drafts" is
//                   Drafts under Inbox); a folder gone from the server falls
//                   back to the inbox
// Version: 0.11.0 - a click on a column header sorts the list by it (again: the
//                   other way round); rows go into the model in one go; the
//                   reading pane renders once per selection, after the list is
//                   painted, and not again when a sync adds mail above it
// Version: 0.10.0 - forwards onComposeTo
// Version: 0.9.0 - SetLinkTooltips
// Version: 0.8.0 - forwards the reading pane's links and hovered link
// Version: 0.7.0 - SetFolderTreeWidth: the folder tree fitted to its rows
//                  (+10 px) or a fixed width
// Version: 0.6.0 - SetBodyOptions; trusted picture hosts reach the preview
// Version: 0.5.0 - a sender-badge column left of Subject, painted by the list
//                  delegate; the folder's stored scan verdicts are read once
//                  per list, and a row re-badges when the pane scans its body.
// Version: 0.4.0 - folder sidebar (per-account roots), UltraCanvasListView
//                  message list with a read/unread colour delegate, and a
//                  reading-pane toggle (side-by-side, or Gmail open-in-place).
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailMailView.h"
#include "UltraMailStorage.h"
#include "UltraMailHeaderText.h"
#include "UltraMailBodyText.h"

#include "UltraMailTheme.h"
#include "UltraMailSenderBrands.h"
#include "UltraMailFolderNames.h"
#include "UltraMailSyncEngine.h"   // CachedBodyPath
#include "UltraMailTrace.h"
#include "UltraMailWorkers.h"
#include "UltraCanvasApplication.h"   // PostToUIThread
#include "UltraCanvasClipboard.h"     // SetClipboardText
#include "UltraCanvasModalDialog.h"   // AskKeepFilter
#include "UltraCanvasConfig.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8
#include "UltraCanvasImage.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <UltraNet/UltraNetMime.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <optional>
#include <set>
#include <iterator>
#include <fstream>
#include <string>
#include <unordered_map>
#include <unordered_set>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

constexpr int kFromWidth    = 160;
constexpr int kBadgeWidth   = 26;   // the sender badge column, left of Subject
constexpr int kSubjectMin   = 140;
constexpr int kDateWidth    = 88;   // until the dates are measured (FitDateColumn)
constexpr int kDateColumn   = 3;
constexpr int kRowHeight    = 22;
constexpr int kHeaderHeight = 22;
constexpr int kSplitterGap  = 8;   // the page shows through between the cards

// The folder pane's range, whether fitted to its rows or set in pixels.
constexpr int kFolderMinWidth  = 100;
constexpr int kFolderMaxWidth  = 600;
constexpr int kFolderFitSlack  = 10;   // fitted: this much room after the longest row
constexpr int kListMinWidth    = 300;
// A date field of the filter panel: a whole date (or the hint), its margin and
// its calendar button. Two of them fit beside each other in the narrowest list.
constexpr float kDateFieldWidth = 130.0f;
constexpr int kPreviewMinWidth = 466;
// How long a message stays selected before the ones around it are made ready
// (PrefetchSoon).
constexpr unsigned int kPrefetchDelayMs = 120;

const char* kFolderNodePrefix  = "f::";
const char* kAccountNodePrefix  = "acct::";
const char* kTreeRootId         = "mailboxesRoot";

// The list's date column, the way mail clients shorten it: the time for
// today, "Sep 09" for this year, "Jan 14, 2025" for anything older. In local
// time, as "today" is everywhere else (LocalStore::StartOfToday, the account
// bar's New today): in UTC a message from late last evening showed a time of
// day as if it were today's, east of Greenwich, and today's early mail a
// date, west of it.
std::string FormatListDate(int64_t epoch) {
    if (epoch <= 0) return "";
    std::time_t t = static_cast<std::time_t>(epoch);
    std::time_t now = std::time(nullptr);
    std::tm tm{}, tmNow{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
    localtime_s(&tmNow, &now);
#else
    localtime_r(&t, &tm);
    localtime_r(&now, &tmNow);
#endif
    char buf[32];
    if (tm.tm_year == tmNow.tm_year && tm.tm_yday == tmNow.tm_yday)
        std::strftime(buf, sizeof buf, "%H:%M", &tm);
    else if (tm.tm_year == tmNow.tm_year)
        std::strftime(buf, sizeof buf, "%b %d", &tm);
    else
        std::strftime(buf, sizeof buf, "%b %d, %Y", &tm);
    return buf;
}

// A stable ordering for a folder list: the inbox first, then the special-use
// roles in a familiar order, then everything else by name.
int RoleRank(FolderRole role) {
    switch (role) {
        case FolderRole::Inbox:   return 0;
        case FolderRole::Sent:    return 1;
        case FolderRole::Drafts:  return 2;
        case FolderRole::Archive: return 3;
        case FolderRole::Junk:    return 4;
        case FolderRole::Trash:   return 5;
        case FolderRole::All:
        case FolderRole::Normal:  return 6;
    }
    return 6;
}

// Fill a container (group box or split pane) with one child that takes the
// whole content area.
void FillWith(const std::shared_ptr<UltraCanvasContainer>& host,
              const std::shared_ptr<UltraCanvasUIElement>& child) {
    host->layout.SetFlexColumn()
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    host->AddChild(child);
    child->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

// What a row's From column says, decoded: the sender. A draft kept here is
// from the reader, all of them - who it is for says which one it is.
std::string RowSender(const MessageEnvelope& m) {
    if (IsLocalDraftUid(m.uid) && !m.to.empty()) {
        std::string recipients;
        for (const std::string& to : m.to) recipients += (recipients.empty() ? "" : ", ") + to;
        return recipients;
    }
    return DisplayHeader(m.fromName.empty() ? m.fromAddr : m.fromName);
}

// The invisible-gap splitter used between the cards: they read as separate
// surfaces on the page rather than as halves of one box.
SplitPaneStyle GapSplitterStyle() {
    SplitPaneStyle s;
    s.splitterThickness      = kSplitterGap;
    s.showSplitterBackground = false;
    s.splitterColor          = Theme::PageBackground();
    s.splitterHoverColor     = Theme::CardBorder();
    s.splitterActiveColor    = Theme::Accent();
    return s;
}
void StyleGapSplitter(const std::shared_ptr<UltraCanvasSplitPane>& split) {
    Theme::Follow(split, "style", [](UltraCanvasSplitPane& p) { p.SetSplitPaneStyle(GapSplitterStyle()); });
}

// ---------------------------------------------------------------------------
// The message list, an UltraCanvasListView subclass that keeps its middle
// (Subject) column filling the free width — the base view lays columns out at
// their fixed widths, so without this the subject would truncate early and
// leave the date floating in empty space.
// ---------------------------------------------------------------------------
class MessageListView : public UltraCanvasListView {
public:
    explicit MessageListView(const std::string& id) : UltraCanvasListView(id) {}

    std::shared_ptr<UltraCanvasMultiColumnListModel> model;
    // The dates' font and the gap the delegate leaves before them: the Date
    // column is the widest date plus that gap (FitDateColumn).
    float dateFontSize = 9.0f;
    int   dateTextGap  = 6;

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        // Measured where a render context is certain, before the rows are
        // painted at the new widths.
        if (dateWidthStale && ctx) FitDateColumn(ctx);
        UltraCanvasListView::Render(ctx, dirtyRect);
    }

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasListView::Arrange(finalRect, ctx);
        FitColumns();
    }

    void SetBounds(const Rect2Df& bounds) override {
        UltraCanvasListView::SetBounds(bounds);
        FitColumns();
    }

protected:
    // Any change of the rows has the Date column measured again at the next
    // paint.
    void OnModelChanged() override { dateWidthStale = true; }

private:
    bool dateWidthStale = true;
    int  dateWidth = kDateWidth;

    // The Date column: its widest date plus the gap before it - in bold, as
    // unread mail shows it, so marking a message read or unread never moves
    // the column - and at least what its header needs for the caption and the
    // sort triangle, measured as the caption reads in any language. The
    // month names come from strftime, so they are measured too, not assumed.
    void FitDateColumn(IRenderContext* ctx) {
        dateWidthStale = false;
        if (!model || model->GetColumnCount() <= kDateColumn) return;
        FontStyle bold;
        bold.fontSize = dateFontSize;
        bold.fontWeight = FontWeight::Bold;
        const int dates = MeasureColumnTextWidth(ctx, kDateColumn, bold);
        dateWidth = std::max(dates > 0 ? dates + dateTextGap : 0, MeasureHeaderWidth(ctx, kDateColumn));
        FitColumns();
    }

    void FitColumns() {
        if (!model || model->GetColumnCount() < 4) return;
        if (ColumnsUserAdjusted()) return;   // once dragged, keep the user's widths
        const int w = static_cast<int>(GetWidth());
        if (w <= 0) return;
        if (GetColumnWidth(kDateColumn) != dateWidth) SetColumnWidth(kDateColumn, dateWidth);
        // Subject fills the width left by From/badge/Date (their effective
        // widths), leaving room for the vertical scrollbar. Uses the per-view
        // override so it composes with interactive resize instead of rewriting
        // the model.
        int subj = w - GetColumnWidth(0) - GetColumnWidth(1) - GetColumnWidth(kDateColumn) - 20;
        if (subj < kSubjectMin) subj = kSubjectMin;
        if (GetColumnWidth(2) == subj) return;   // no change: no churn
        SetColumnWidth(2, subj);
    }
};

// ---------------------------------------------------------------------------
// The row delegate: draws each cell's text in the read/unread colour (the
// glyphs — ● unread, ↩ waiting for a reply — are already in the From cell's
// text), and the sender badge in the badge column. Selection/hover backgrounds
// are painted by the view from its style. It reads MailView::rowStates_ and
// rowBadges_ through pointers to those (stable) vectors.
// ---------------------------------------------------------------------------
class MessageColorDelegate : public IItemDelegate {
public:
    const std::vector<MailRowState>* states = nullptr;
    const std::vector<SenderBadge>*  badges = nullptr;
    int   badgeColumn = -1;
    // Columns from this one on (subject, date) are drawn bold for unread mail.
    int   boldFromColumn = 2;
    // The subject column, which ends in a paperclip for mail with attachments.
    int   subjectColumn = 2;
    // The date column, fitted to its text plus the gap before it
    // (MessageListView::FitDateColumn): no padding after the text.
    int   dateColumn = kDateColumn;
    std::string clipIcon;
    // Asked for the icon a painted badge lacks: only rows on screen are
    // painted, so only their senders' icons are fetched.
    std::function<void(const std::string& key)> wantIcon;
    float badgeSide   = 18.0f;
    Color unreadColor;
    Color readColor;
    Color deletingColor;   // the row of a message being deleted
    float fontSize   = 9.0f;
    int   rowHeight  = 22;
    int   textPadding = 6;
    // The cells (row, column) whose text did not fit when last drawn: only
    // they get a tooltip, the whole text (MailView::CellTooltip).
    std::set<std::pair<int, int>> cutOff;

    void RenderItem(IRenderContext* ctx, const IListModel* model,
                    int row, int column,
                    const ListItemStyleOption& option) override {
        if (!ctx || !model) return;

        // A message being deleted: its row red under the text, over the
        // selection's colour (the rows deleted are the ones selected).
        if (states && row >= 0 && row < static_cast<int>(states->size()) && (*states)[row].deleting) {
            ctx->SetFillPaint(deletingColor);
            ctx->FillRectangle(Rect2Dd(option.columnX, option.rect.y,
                                       option.columnWidth, option.rect.height));
        }

        // The badge column carries no text: it is the sender badge, centred in
        // its cell (see UltraMailSenderBadge.h for what the colours mean).
        if (column == badgeColumn) {
            if (!badges || row < 0 || row >= static_cast<int>(badges->size())) return;
            const double side = badgeSide < option.rect.height ? badgeSide
                                                               : option.rect.height - 2;
            if (side <= 0) return;
            const SenderBadge& badge = (*badges)[row];
            if (badge.iconPath.empty() && !badge.iconKey.empty() && wantIcon)
                wantIcon(badge.iconKey);
            DrawSenderBadge(ctx, Rect2Dd(option.columnX + (option.columnWidth - side) / 2.0,
                                         option.rect.y + (option.rect.height - side) / 2.0,
                                         side, side),
                            badge);
            return;
        }

        ListIndex idx{row, column};
        std::string text = GetStringValue(model->GetData(idx, ListDataRole::DisplayRole));
        if (text.empty()) return;

        const int textX  = option.columnX + textPadding;
        int availW = option.columnWidth - textPadding * (column == dateColumn ? 1 : 2);
        if (availW <= 0) return;

        const bool haveState = states && row >= 0 && row < static_cast<int>(states->size());
        const bool unread = haveState && (*states)[row].unread;

        // Attachments: a paperclip at the right end of the subject cell; the
        // subject text stops short of it.
        if (column == subjectColumn && haveState && (*states)[row].attachments > 0) {
            const double side = std::min(14.0, option.rect.height - 6.0);
            if (side > 4.0 && availW > side + 8) {
                if (auto clip = UCImage::Get(clipIcon)) {
                    ctx->DrawMask(unread ? unreadColor : readColor, *clip,
                                  Rect2Dd(option.columnX + option.columnWidth - textPadding - side,
                                          option.rect.y + (option.rect.height - side) / 2.0,
                                          side, side),
                                  ImageFitMode::Contain);
                }
                availW -= static_cast<int>(side) + 6;
            }
        }

        ctx->SetFontSize(fontSize);
        // Unread mail stands out: its subject and date are bold (the sender
        // already carries the ● glyph and the darker colour).
        ctx->SetFontWeight(unread && column >= boldFromColumn ? FontWeight::Bold
                                                              : FontWeight::Normal);
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetTextAlignment(option.columnAlignment);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->SetTextPaint(unread ? unreadColor : readColor);
        if (ctx->GetTextLineWidth(text) > availW) cutOff.insert({row, column});
        else                                      cutOff.erase({row, column});
        ctx->DrawTextInRect(text, Rect2Dd(textX, option.rect.y, availW, option.rect.height));
        ctx->SetFontWeight(FontWeight::Normal);   // leave the context as found
    }

    int GetRowHeight(const IListModel*, int) const override { return rowHeight; }
};

// `text` on one line: every run of line breaks, tabs and other whitespace
// becomes a single space, and the ends are trimmed.
std::string SingleLine(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool pendingSpace = false;
    for (unsigned char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f') {
            pendingSpace = !out.empty();
            continue;
        }
        if (pendingSpace) { out += ' '; pendingSpace = false; }
        out += static_cast<char>(c);
    }
    return out;
}

// The start of a calendar day in local time, `addDays` days on; 0 for no date.
int64_t StartOfLocalDay(const UCDate& date, int addDays = 0) {
    if (date.IsEmpty() || !date.IsValid()) return 0;
    std::tm tm{};
    tm.tm_year  = date.year - 1900;
    tm.tm_mon   = date.month - 1;
    tm.tm_mday  = date.day + addDays;
    tm.tm_isdst = -1;
    const std::time_t t = std::mktime(&tm);
    return t > 0 ? static_cast<int64_t>(t) : 0;
}

// The local calendar day `epoch` falls on; empty for 0.
UCDate LocalDayOf(int64_t epoch) {
    if (epoch <= 0) return UCDate();
    const std::time_t t = static_cast<std::time_t>(epoch);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return UCDate(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

} // namespace

std::shared_ptr<UltraCanvasContainer> MailView::Build() {
    root_ = CreateContainer("mailView", 0, 0, 0, 0);
    root_->layout.SetFlexColumn()
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    outerSplit_ = std::make_shared<UltraCanvasSplitPane>("mailOuterSplit", 0, 0, 0, 0,
                                                         SplitOrientation::Horizontal);
    auto folderPane  = outerSplit_->AddPane(0.6);
    auto contentPane = outerSplit_->AddPane(3.0);
    outerSplit_->SetPaneMinSize(0, kFolderMinWidth);
    outerSplit_->SetPaneMinSize(1, kListMinWidth + kPreviewMinWidth);
    StyleGapSplitter(outerSplit_);

    // Left: the folder tree (one email root per account, mailboxes beneath).
    folderBox_ = CreateGroupBox("folderBox", 0, 0, 0, 0, Tr("Folders"));
    folderBox_->SetFrameStyle(GroupBoxFrameStyle::Header);
    Theme::StyleCardGroupBox(folderBox_, 6.0f);
    folderTree_ = std::make_shared<UltraCanvasTreeView>("folderTree", 0, 0, 0, 0);
    folderTree_->SetRootVisible(false);
    folderTree_->SetShowExpandButtons(true);
    folderTree_->SetShowRootLines(false);
    folderTree_->SetRowHeight(22);
    folderTree_->SetIndentSize(14);
    folderTree_->SetFontSize(Theme::SizeBody());
    folderTree_->SetSelectionMode(TreeSelectionMode::Single);
    Theme::SetFill(folderTree_, Theme::CardBackground);
    Theme::StyleTreeRows(folderTree_);
    folderTree_->onNodeSelected = [this](TreeNode* node) {
        if (suppressTreeCallback_ || !node) return;
        auto it = folderNodeId_.find(node->data.nodeId);
        if (it == folderNodeId_.end()) return;
        const std::string acct   = it->second.first;
        const std::string folder = it->second.second;
        if (acct != curAccount_ && onSelectAccount) onSelectAccount(acct);
        ShowFolder(acct, folder);
    };
    folderTree_->onNodeRightClicked = [this](TreeNode* node, const UCEvent& event) {
        ShowFolderMenu(node, event);
    };
    // A fitted tree follows the rows on show, and what the user opened or
    // closed is remembered for the next rebuild of the tree.
    folderTree_->onNodeExpanded  = [this](TreeNode* node) {
        if (suppressTreeCallback_) return;
        if (node) collapsedFolders_.erase(node->data.nodeId);
        if (folderTreeFitToText_) ApplyFolderTreeWidth();
    };
    folderTree_->onNodeCollapsed = [this](TreeNode* node) {
        if (suppressTreeCallback_) return;
        if (node) collapsedFolders_.insert(node->data.nodeId);
        if (folderTreeFitToText_) ApplyFolderTreeWidth();
    };
    FillWith(folderBox_, folderTree_);
    // A new folder at the top of the account on screen. The tree's right-click
    // menu adds one inside a folder, but nothing says that there is a menu.
    addFolderButton_ = CreateButton("folderAdd", 0, 0, 0, Theme::kControlHeight, Tr("Add folder"));
    Theme::StyleSecondary(addFolderButton_);
    addFolderButton_->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/add-folder.svg"));
    addFolderButton_->SetIconPosition(ButtonIconPosition::Left);
    addFolderButton_->SetIconSize(Theme::kButtonIcon, Theme::kButtonIcon);
    addFolderButton_->SetIconSpacing(6);
    addFolderButton_->SetTooltip(Tr("Add a folder to this account"));
    addFolderButton_->onClick = [this]() {
        if (onAddFolder && !curAccount_.empty()) onAddFolder(curAccount_, "");
    };
    folderBox_->layout.SetFlexGap(Theme::kInnerGap);
    folderBox_->AddChild(addFolderButton_);
    addFolderButton_->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                                .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    FillWith(folderPane, folderBox_);

    // Right: the content host (list | preview, or list with open-in-place).
    contentHost_ = CreateContainer("mailContent", 0, 0, 0, 0);
    contentHost_->layout.SetFlexColumn()
                        .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    FillWith(contentPane, contentHost_);
    ApplyContentLayout();

    root_->AddChild(outerSplit_);
    outerSplit_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return root_;
}

void MailView::BuildListBox() {
    listBox_ = CreateGroupBox("listBox", 0, 0, 0, 0, Tr("Inbox"));
    listBox_->SetFrameStyle(GroupBoxFrameStyle::Header);
    Theme::StyleCardGroupBox(listBox_, 6.0f);

    model_ = std::make_shared<UltraCanvasMultiColumnListModel>();
    model_->SetColumns({
        ListColumnDef(Tr("From"),    kFromWidth,  TextAlignment::Left),
        // The sender badge, immediately left of the subject: who the message is
        // from, before a word of it is read. Titled with a bullet rather than a
        // word so the 26px column keeps its header readable.
        ListColumnDef("\xE2\x97\x8F", kBadgeWidth, TextAlignment::Center,
                      Tr("Sender: green = contact, blue = business contact, black = new, "
                         "dark blue = advertisement, orange = spam, red = likely scam")),
        ListColumnDef(Tr("Subject"), kSubjectMin, TextAlignment::Left),
        ListColumnDef(Tr("Date"),    kDateWidth,  TextAlignment::Left),
    });

    auto lv = std::make_shared<MessageListView>("messageList");
    lv->model = model_;
    list_ = lv;
    list_->SetModel(model_);
    // Several rows at once: Ctrl+click adds or takes one, Shift+click and
    // Shift with the arrow keys take a range, Ctrl+A all of them.
    list_->SetSelection(std::make_shared<UltraCanvasMultiSelection>());

    ListViewStyle st;
    st.showHeader               = true;
    st.headerHeight             = kHeaderHeight;
    st.rowHeight                = kRowHeight;
    st.showGridLines            = false;
    list_->SetStyle(st);

    auto d = std::make_shared<MessageColorDelegate>();
    d->states      = &rowStates_;
    d->badges      = &rowBadges_;
    d->badgeColumn = 1;
    d->badgeSide   = Theme::kBadgeSize;
    // The list's and the rows' colours, again when the look changes.
    Theme::Follow(list_, "style", [d](UltraCanvasListView& l) {
        ListViewStyle look = ListViewStyle::FromTheme(UltraCanvasTheme::Current(), l.GetStyle());
        look.backgroundColor          = Theme::CardBackground();
        look.alternateRowColor        = Theme::CardBackground();
        look.headerBackgroundColor    = Theme::Sidebar();
        look.headerTextColor          = Theme::TextSecondary();
        look.headerFontSize           = Theme::SizeSecondary();
        look.gridLineColor            = Theme::Divider();
        look.selectionBackgroundColor = Theme::RowSelected();
        look.hoverBackgroundColor     = Theme::RowHover();
        l.SetStyle(look);
        d->unreadColor = Theme::TextPrimary();
        d->readColor   = Theme::TextSecondary();
        // Red-200 on a light look; the danger red, faint, on a dark one.
        d->deletingColor = Theme::Tint(Theme::Danger(), Color(254, 202, 202));
        l.RequestRedraw();
    });
    d->fontSize    = Theme::SizeBody();
    d->rowHeight   = kRowHeight;
    d->clipIcon    = NormalizePath(GetResourcesDir() + "media/icons/paperclip.svg");
    d->wantIcon    = [this](const std::string& key) { if (iconRequester_) iconRequester_(key); };
    delegate_ = d;
    list_->SetDelegate(delegate_);
    // A tooltip only over a cell that cut its text off, holding the whole of
    // it; the badge cell keeps its own (the model's cell tooltip).
    list_->tooltipProvider = [this, d](int row, int column) -> std::string {
        if (row < 0 || !d->cutOff.count({row, column})) return {};
        return CellTooltip(row, column);
    };
    lv->dateFontSize = d->fontSize;
    lv->dateTextGap  = d->textPadding;

    list_->onSelectionChanged = [this](const std::vector<int>& rows) {
        // A selection set by code is shown (or not) by the code that set it.
        if (programmaticSelection_) return;
        UpdateListTitle();   // "... · 3 selected"
        // One row is the message to read. Several are a set to act on: the
        // pane keeps what it shows, and nothing is marked read.
        if (rows.size() == 1) SelectRow(rows.front());
    };
    // A click on the one selected row again: a message opened in place of the
    // list (reading pane off) opens again, a missing body is asked for again.
    list_->onItemClicked = [this](int row) {
        if (SelectedRows() == std::vector<int>{row}) SelectRow(row);
    };
    // A draft kept here is opened to write on.
    list_->onItemDoubleClicked = [this](int row) {
        if (row < 0 || row >= static_cast<int>(messages_.size())) return;
        const MessageEnvelope m = messages_[static_cast<std::size_t>(row)];
        if (IsLocalDraftUid(m.uid) && onEditDraft) onEditDraft(m);
    };
    // Delete: what is selected goes to the trash.
    list_->onKeyDown = [this](const UCEvent& event) {
        if (event.ctrl || event.alt || event.meta) return false;
        if (event.virtualKey != UCKeys::Delete && event.virtualKey != UCKeys::NumPadDelete)
            return false;
        DeleteSelected();
        return true;
    };
    list_->onContextMenu = [this](int row, const UCEvent& event) { ShowRowMenu(row, event); };
    // A column header orders the list by that column; the same header again
    // turns the order round. Dates start newest first, the rest from A.
    list_->onHeaderClicked = [this](int column) {
        static const MessageSortKey kByColumn[] = {
            MessageSortKey::Sender, MessageSortKey::Kind, MessageSortKey::Subject,
            MessageSortKey::Date };
        if (column < 0 || column >= 4) return;
        sort_ = sort_.Clicked(kByColumn[column]);
        ShowSortIndicator();
        ApplySort();
        if (onSortChanged) onSortChanged(sort_);
    };
    ShowSortIndicator();

    // Search above the list, inside the same card.
    auto column = CreateContainer("messageListColumn", 0, 0, 0, 0);
    column->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kInnerGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    search_ = CreateTextInput("messageSearch", 0, 0, 0, Theme::kControlHeight);
    search_->SetPlaceholder(Tr("Search sender, subject or text"));
    search_->SetShowClearButton(true);
    Theme::StyleInput(search_);
    search_->SetText(searchText_);   // a rebuilt pane keeps the search
    search_->onTextChanged = [this](const std::string& text) {
        if (text == searchText_) return;
        SetSearchText(text);
        FullRebuild(/*markTopRead=*/false);
    };
    // The search field and, at its right, the funnel that opens the filter
    // panel under it.
    auto searchRow = CreateContainer("messageSearchRow", 0, 0, 0, Theme::kControlHeight);
    searchRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kInnerGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    searchRow->AddChild(search_);
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    filterButton_ = Theme::MakeToolButton("messageFilterButton", "filter", Tr("Filter the list"),
                                          Theme::kControlHeight);
    filterButton_->onClick = [this]() {
        filterPanelOpen_ = !filterPanelOpen_;
        ShowFilterState();
    };
    searchRow->AddChild(filterButton_);
    column->AddChild(searchRow);
    searchRow->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    filterPanel_ = BuildFilterPanel();
    column->AddChild(filterPanel_);
    filterPanel_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    ShowFilterState();
    column->AddChild(list_);
    list_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    FillWith(listBox_, column);
}

void MailView::SetSearchText(const std::string& text) {
    searchText_ = text;
    // Its words, as typed and lower-cased (for the messages' text).
    searchWords_.clear();
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') ++pos;
        std::size_t end = text.find(' ', pos);
        if (end == std::string::npos) end = text.size();
        if (end > pos) {
            const std::string word = text.substr(pos, end - pos);
            searchWords_.emplace_back(word, utf8_lower(word));
        }
        pos = end;
    }
}

void MailView::PutSearch(const std::string& text) {
    if (text == searchText_) return;
    SetSearchText(text);   // first: the field reporting it finds nothing new
    if (search_) search_->SetText(text);
}

std::shared_ptr<UltraCanvasContainer> MailView::BuildFilterPanel() {
    const float rowHeight = Theme::kControlHeight;
    auto panel = CreateContainer("messageFilterPanel", 0, 0, 0, 0);
    panel->layout.SetFlexColumn()
                 .SetFlexGap(Theme::kInnerGap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    auto field = [&](const std::string& id, const std::string& placeholder,
                     const std::string& text) {
        auto input = CreateTextInput(id, 0, 0, 0, rowHeight);
        input->SetPlaceholder(placeholder);
        input->SetShowClearButton(true);
        Theme::StyleInput(input);
        input->SetText(text);   // a rebuilt pane keeps the conditions
        input->onTextChanged = [this](const std::string&) { CriteriaFromPanel(); };
        panel->AddChild(input);
        input->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        return input;
    };
    filterAddress_ = field("messageFilterAddress", Tr("Sender or recipient address"),
                           criteria_.address);
    filterSubject_ = field("messageFilterSubject", Tr("Subject contains"), criteria_.subject);

    // The span of days, and the button that takes every condition off - under
    // the dates, at the right, where the list is too narrow for one row.
    auto dates = CreateContainer("messageFilterDates", 0, 0, 0, 0);
    dates->size.height = CSSLayout::Dimension::Auto();
    dates->layout.SetFlexRow()
                 .SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                 .SetFlexGap(Theme::kInnerGap)
                 .SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto day = [&](const std::string& id, const std::string& placeholder, const UCDate& date) {
        auto picker = CreateDatePicker(id, 0, 0, kDateFieldWidth, rowHeight);
        picker->SetPlaceholder(placeholder);
        if (!date.IsEmpty()) picker->SetSelectedDate(date);
        picker->onDateChanged = [this](const UCDate&) { CriteriaFromPanel(); };
        dates->AddChild(picker);
        picker->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        return picker;
    };
    filterFrom_ = day("messageFilterFrom", Tr("From date"), LocalDayOf(criteria_.dateFrom));
    // dateUntil is the start of the day after the last one.
    filterTo_   = day("messageFilterTo", Tr("To date"),
                      LocalDayOf(criteria_.dateUntil > 0 ? criteria_.dateUntil - 1 : 0));
    auto clear = CreateButton("messageFilterClear", 0, 0, 70, rowHeight, Tr("Clear"));
    Theme::FitToLabel(clear, 60);
    Theme::StyleSecondary(clear);
    clear->SetTooltip(Tr("Take every condition off"));
    clear->onClick = [this]() { SetCriteria({}); };
    dates->AddChild(clear);
    clear->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    panel->AddChild(dates);
    dates->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return panel;
}

void MailView::CriteriaFromPanel() {
    if (fillingFilterPanel_) return;
    if (!filterAddress_ || !filterSubject_ || !filterFrom_ || !filterTo_) return;
    MessageCriteria criteria;
    criteria.address   = Trimmed(filterAddress_->GetText());
    criteria.subject   = Trimmed(filterSubject_->GetText());
    criteria.dateFrom  = StartOfLocalDay(filterFrom_->GetSelectedDate());
    criteria.dateUntil = StartOfLocalDay(filterTo_->GetSelectedDate(), /*addDays=*/1);
    if (criteria == criteria_) return;
    criteria_ = std::move(criteria);
    ShowFilterState();
    FullRebuild(/*markTopRead=*/false);
}

void MailView::SetCriteria(MessageCriteria criteria) {
    if (criteria == criteria_) return;
    PutCriteria(std::move(criteria));
    FullRebuild(/*markTopRead=*/false);
}

void MailView::PutCriteria(MessageCriteria criteria) {
    criteria_ = std::move(criteria);
    // The panel's fields say what is set.
    fillingFilterPanel_ = true;
    if (filterAddress_ && Trimmed(filterAddress_->GetText()) != criteria_.address)
        filterAddress_->SetText(criteria_.address);
    if (filterSubject_ && Trimmed(filterSubject_->GetText()) != criteria_.subject)
        filterSubject_->SetText(criteria_.subject);
    auto setDay = [](const std::shared_ptr<UltraCanvasDatePicker>& picker, const UCDate& date) {
        if (!picker || picker->GetSelectedDate() == date) return;
        if (date.IsEmpty()) picker->Clear();
        else picker->SetSelectedDate(date);
    };
    setDay(filterFrom_, LocalDayOf(criteria_.dateFrom));
    setDay(filterTo_, LocalDayOf(criteria_.dateUntil > 0 ? criteria_.dateUntil - 1 : 0));
    fillingFilterPanel_ = false;
    ShowFilterState();
}

void MailView::ShowFilterState() {
    if (filterPanel_) filterPanel_->SetVisible(filterPanelOpen_);
    if (!filterButton_) return;
    // Lit while the panel is open and for as long as a condition narrows the
    // list - a closed panel must not hide that mail is being left out.
    const int set = criteria_.Count();
    Theme::RestyleButton(filterButton_, set > 0 || filterPanelOpen_ ? &Theme::ToolButtonOn
                                                                    : &Theme::ToolButton);
    filterButton_->SetTooltip(set > 0
        ? TrN("Filter the list ({n} condition set)", "Filter the list ({n} conditions set)", set)
        : Tr("Filter the list"));
    filterButton_->RequestRedraw();
}

void MailView::BuildMessageBox() {
    messageBox_ = CreateGroupBox("messageBox", 0, 0, 0, 0, Tr("Message"));
    messageBox_->SetFrameStyle(GroupBoxFrameStyle::Header);
    Theme::StyleCardGroupBox(messageBox_, Theme::kPagePadding);
    preview_.onSaveAttachment = [this](const Attachment& a) {
        if (onSaveAttachment) onSaveAttachment(a);
    };
    preview_.onCertificateLearnt = [this](const std::string& address, const std::string& pem) {
        if (onCertificateLearnt) onCertificateLearnt(address, pem);
    };
    preview_.onOpenAttachment = [this](const Attachment& a) {
        if (onOpenAttachment) onOpenAttachment(a);
    };
    preview_.onReply = [this](const SourceMessage& src, const std::string& n,
                              const std::string& a) {
        if (onReply) onReply(src, n, a);
    };
    preview_.onForward = [this](const SourceMessage& src, const std::string& n,
                                const std::string& a) {
        if (onForward) onForward(src, n, a);
    };
    preview_.onDelete = [this](const MessageEnvelope& e) { RaiseDelete({e}); };
    preview_.onEditDraft = [this](const MessageEnvelope& e) { if (onEditDraft) onEditDraft(e); };
    // "Add to contacts" in the warning strip of a "Re:" from a stranger.
    preview_.onAddContact = [this](const MessageEnvelope& e) {
        if (onAddContact) onAddContact(e);
    };
    preview_.onJunk = [this](const MessageEnvelope& e) { RaiseJunk({e}, /*junk=*/true); };
    preview_.onMarkUnread = [this](const MessageEnvelope& e) {
        if (onMarkUnread) onMarkUnread(e);
    };
    preview_.onViewSource = [this](const std::string& subject, const std::string& raw) {
        if (onViewSource) onViewSource(subject, raw);
    };
    preview_.onLinksShown = [this](const std::vector<MessageLink>& links) {
        if (onLinksShown) onLinksShown(links);
    };
    preview_.onLinkHovered = [this](const std::string& href) {
        if (onLinkHovered) onLinkHovered(href);
    };
    preview_.onComposeTo = [this](const std::string& n, const std::string& a,
                                  const std::string& href) {
        if (onComposeTo) onComposeTo(n, a, href);
    };
    // A body read for the first time is also scanned for the first time: the
    // row's badge stops being "unscanned" the moment the pane knows better.
    preview_.remoteImagesAllowed = [this](const std::string& addr) {
        return remoteImagesAllowed && remoteImagesAllowed(addr);
    };
    preview_.remoteImageHostTrusted = [this](const std::string& url) {
        return remoteImageHostTrusted && remoteImageHostTrusted(url);
    };
    preview_.onAlwaysAllowRemoteImages = [this](const std::string& addr) {
        if (onAlwaysAllowRemoteImages) onAlwaysAllowRemoteImages(addr);
    };
    // Right-click on the sender in the reading pane: the sender's own menu.
    preview_.senderMenuItems = [this](const MessageEnvelope& m) { return SenderMenuItems(m); };
    preview_.onSecurityScanned = [this](const MessageEnvelope& m, const MessageSecurity& s) {
        RefreshRowBadge(m, s);
    };
    preview_.onBodyMissing = [this](const MessageEnvelope& m) {
        if (onBodyMissing) onBodyMissing(m);
    };
    FillWith(messageBox_, preview_.Build());
}

std::shared_ptr<UltraCanvasContainer> MailView::BuildBackBar() {
    auto bar = CreateContainer("mailBackBar", 0, 0, 0, static_cast<int>(Theme::kControlHeight));
    bar->layout.SetFlexRow()
              .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto back = CreateButton("mailBack", 0, 0, 150, Theme::kControlHeight,
                             "\xE2\x86\x90 " + Tr("Back to list"));
    Theme::FitToLabel(back, 150);
    Theme::StyleSecondary(back);
    back->onClick = [this]() { ShowListInPlace(); };
    bar->AddChild(back);
    return bar;
}

void MailView::ApplyContentLayout() {
    if (!contentHost_) return;
    contentHost_->ClearChildren();
    innerSplit_.reset();
    backBar_.reset();

    BuildListBox();
    BuildMessageBox();

    if (readingPane_) {
        innerSplit_ = std::make_shared<UltraCanvasSplitPane>("mailInnerSplit", 0, 0, 0, 0,
                                                            SplitOrientation::Horizontal);
        auto lp = innerSplit_->AddPane(1.15);
        auto pp = innerSplit_->AddPane(1.0);
        innerSplit_->SetPaneMinSize(0, kListMinWidth);
        innerSplit_->SetPaneMinSize(1, kPreviewMinWidth);
        StyleGapSplitter(innerSplit_);
        FillWith(lp, listBox_);
        FillWith(pp, messageBox_);
        contentHost_->AddChild(innerSplit_);
        innerSplit_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    } else {
        // Gmail: a back bar, then the list and the message stacked, one shown at
        // a time. The list is up by default; opening a message swaps them.
        backBar_ = BuildBackBar();
        contentHost_->AddChild(backBar_);
        backBar_->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        backBar_->SetVisible(false);

        contentHost_->AddChild(listBox_);
        listBox_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        contentHost_->AddChild(messageBox_);
        messageBox_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        messageBox_->SetVisible(false);
    }
}

void MailView::OpenMessageInPlace() {
    if (readingPane_) return;
    if (listBox_)    listBox_->SetVisible(false);
    if (backBar_)    backBar_->SetVisible(true);
    if (messageBox_) messageBox_->SetVisible(true);
}

void MailView::ShowListInPlace() {
    if (readingPane_) return;
    if (backBar_)    backBar_->SetVisible(false);
    if (messageBox_) messageBox_->SetVisible(false);
    if (listBox_)    listBox_->SetVisible(true);
}

void MailView::SetReadingPane(bool on) {
    if (on == readingPane_) return;
    readingPane_ = on;
    ApplyContentLayout();
    RebuildList();
}

void MailView::SetBodyOptions(bool showHtml, float textSizePx) {
    if (preview_.showHtml == showHtml && preview_.bodyFontSizePx == textSizePx) return;
    preview_.showHtml = showHtml;
    preview_.bodyFontSizePx = textSizePx;
    preview_.ReRender();
}

void MailView::SetLinkTooltips(bool tooltips) {
    if (preview_.linkTooltips == tooltips) return;
    preview_.linkTooltips = tooltips;
    preview_.ReRender();
}

void MailView::SetFolderTreeWidth(bool fitToText, int fixedPx) {
    folderTreeFitToText_  = fitToText;
    folderTreeFixedWidth_ = fixedPx;
    ApplyFolderTreeWidth();
}

void MailView::ApplyFolderTreeWidth(bool allowRetry) {
    if (!outerSplit_ || !folderBox_ || !folderTree_) return;
    int width = folderTreeFixedWidth_;
    if (folderTreeFitToText_) {
        const int rows = folderTree_->GetRequiredWidth();
        if (rows <= 0) {
            // Not in a window yet, so nothing to measure the text with.
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (allowRetry && app && !folderTreeRetryPosted_) {
                folderTreeRetryPosted_ = true;
                app->PostToUIThread([this]() {
                    folderTreeRetryPosted_ = false;
                    ApplyFolderTreeWidth(/*allowRetry=*/false);
                });
            }
            return;
        }
        // The card around the tree: its border and padding on both sides.
        const int card = static_cast<int>(std::ceil(folderBox_->GetTotalBorderHorizontal() +
                                                    folderBox_->GetTotalPaddingHorizontal()));
        width = rows + kFolderFitSlack + card;
    }
    width = std::clamp(width, kFolderMinWidth, kFolderMaxWidth);
    if (outerSplit_->GetPaneFixedSize(0) != width) outerSplit_->SetPaneFixedSize(0, width);
}

void MailView::SetAccounts(std::vector<Account> accounts) {
    accounts_ = accounts;
    preview_.SetAccounts(std::move(accounts));
}

void MailView::SetContacts(ContactIndex contacts) {
    contacts_ = contacts;
    badges_.SetContacts(contacts);
    preview_.SetContacts(std::move(contacts));
}

std::vector<MenuItemData> MailView::ShowEmailsItems(const std::string& senderAddr) {
    std::vector<MenuItemData> show;
    auto option = [&](const std::string& label, MessageFilter f) {
        const bool active = f.kind == filter_.kind &&
            (f.kind != MessageFilterKind::SameSender || f.sender == filter_.sender);
        show.push_back(MenuItemData::Radio(label, /*group=*/1, active,
            [this, f]() { SetFilter(f); }));
    };
    option(Tr("All messages"), {});
    if (!senderAddr.empty())
        option(TrF("Same sender ({0})", senderAddr), {MessageFilterKind::SameSender, senderAddr});
    else if (filter_.kind == MessageFilterKind::SameSender)
        option(TrF("Same sender ({0})", filter_.sender), filter_);
    option(Tr("Unread"), {MessageFilterKind::Unread, ""});
    option(Tr("Needs an answer"), {MessageFilterKind::NeedsAnswer, ""});
    option(Tr("Spam"), {MessageFilterKind::Spam, ""});
    option(Tr("Social media"), {MessageFilterKind::SocialMedia, ""});
    option(Tr("Payments & invoices"), {MessageFilterKind::Payments, ""});
    return show;
}

void MailView::ShowRowMenu(int row, const UCEvent& event) {
    if (!list_) return;
    UltraCanvasWindowBase* window = list_->GetWindow();
    if (!window) return;
    // The empty area below the rows (or an empty, filtered list): only the
    // view choices, so a filter that left nothing to click can be cleared.
    if (row < 0 || row >= static_cast<int>(messages_.size())) {
        rowMenu_ = std::make_shared<UltraCanvasMenu>("mailRow.ctx", 0, 0, 200, 0);
        rowMenu_->SetMenuType(MenuType::PopupMenu);
        rowMenu_->AddItem(MenuItemData::Submenu(Tr("Show emails"), ShowEmailsItems("")));
        PopupElementSettings settings;
        rowMenu_->OpenMenu(event.pointerWindow, *window, settings);
        return;
    }
    const MessageEnvelope m = messages_[static_cast<std::size_t>(row)];
    const bool unread  = (m.flags & Flag_Seen) == 0;
    const bool waiting = row < static_cast<int>(rowStates_.size()) &&
                         rowStates_[static_cast<std::size_t>(row)].waiting;

    rowMenu_ = std::make_shared<UltraCanvasMenu>("mailRow.ctx", 0, 0, 200, 0);
    rowMenu_->SetMenuType(MenuType::PopupMenu);
    // Several rows selected and one of them clicked: the menu is about all of
    // them. (A right click on a row outside the selection selects that row
    // alone, and gets the menu of one message below.)
    if (const std::vector<MessageEnvelope> selected = SelectedMessages(); selected.size() > 1) {
        AddSelectionMenuItems(selected);
        PopupElementSettings settings;
        rowMenu_->OpenMenu(event.pointerWindow, *window, settings);
        return;
    }
    // A draft kept here was never received: it is written on or deleted.
    if (IsLocalDraftUid(m.uid)) {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Edit"), [this, m]() {
            if (onEditDraft) onEditDraft(m);
        }));
        rowMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), Tr("Del"), [this, m]() {
            RaiseDelete({m});
        }));
        PopupElementSettings settings;
        rowMenu_->OpenMenu(event.pointerWindow, *window, settings);
        return;
    }
    // Whose message this is, as the menu's title: the sender's address.
    if (!m.fromAddr.empty()) {
        rowMenu_->AddItem(MenuItemData::Header(m.fromAddr));
        rowMenu_->AddItem(MenuItemData::Separator());
    }

    // Show emails ▸ - narrow the list; the active choice carries the check.
    rowMenu_->AddItem(MenuItemData::Submenu(Tr("Show emails"), ShowEmailsItems(m.fromAddr)));
    rowMenu_->AddItem(MenuItemData::Separator());

    // Read state and the needs-an-answer list.
    if (unread) {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Mark as read"), [this, m]() {
            if (onMarkRead) onMarkRead(m);
        }));
    } else {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Mark as unread"), [this, m]() {
            if (onMarkUnread) onMarkUnread(m);
        }));
    }
    rowMenu_->AddItem(MenuItemData::Action(
        waiting ? Tr("Doesn't need an answer") : Tr("Needs an answer"), [this, m, waiting]() {
            if (onSetNeedsAnswer) onSetNeedsAnswer(m, !waiting);
        }));
    rowMenu_->AddItem(MenuItemData::Separator());

    // Spam: out of the junk mailbox, or back to the inbox from it.
    if (curFolderIsJunk_) {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Not spam"), [this, m]() {
            RaiseJunk({m}, /*junk=*/false);
        }));
    } else {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Mark as spam"), [this, m]() {
            RaiseJunk({m}, /*junk=*/true);
        }));
    }
    rowMenu_->AddItem(MenuItemData::Action(Tr("Unsubscribe…"), [this, m]() {
        if (onUnsubscribe) onUnsubscribe(m);
    }));

    // Move to: every folder of the account that holds mail, except this one.
    const std::vector<MenuItemData> moveItems = MoveToItems({m});
    if (!moveItems.empty())
        rowMenu_->AddItem(MenuItemData::Submenu(Tr("Move to folder"), moveItems));
    rowMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), Tr("Del"), [this, m]() {
        RaiseDelete({m});
    }));

    // The sender and the address book.
    if (!m.fromAddr.empty()) {
        rowMenu_->AddItem(MenuItemData::Separator());
        for (auto& item : AddressBookItems(m)) rowMenu_->AddItem(item);
        const auto listItems = SenderListItems(m);
        if (!listItems.empty()) rowMenu_->AddItem(MenuItemData::Separator());
        for (auto& item : listItems) rowMenu_->AddItem(item);
    }
    PopupElementSettings settings;
    rowMenu_->OpenMenu(event.pointerWindow, *window, settings);
}

std::vector<MenuItemData> MailView::MoveToItems(const std::vector<MessageEnvelope>& mail) {
    std::vector<MenuItemData> items;
    if (!store_ || mail.empty()) return items;
    const std::string accountId = mail.front().accountId;
    const std::string from      = mail.front().folder;
    std::vector<Folder> folders;
    store_->ListFolders(accountId, folders);
    for (const auto& f : folders) {
        if (!f.selectable || f.name == from) continue;
        // "Projects / 2026", not the wire name "INBOX.Projects.2026".
        const std::string label = FolderDisplayPath(f.name, FolderDelimiter(f, folders));
        const std::string target = f.name;
        items.push_back(MenuItemData::Action(label, [this, mail, target]() {
            RaiseMove(mail, target);
        }));
    }
    return items;
}

void MailView::AddSelectionMenuItems(const std::vector<MessageEnvelope>& mail) {
    if (!rowMenu_) return;
    const long long count = static_cast<long long>(mail.size());
    rowMenu_->AddItem(MenuItemData::Header(TrN("{n} message selected", "{n} messages selected", count)));
    rowMenu_->AddItem(MenuItemData::Separator());
    rowMenu_->AddItem(MenuItemData::Submenu(Tr("Show emails"), ShowEmailsItems("")));
    rowMenu_->AddItem(MenuItemData::Separator());

    // Drafts kept here among them: only what can be done to those as well.
    if (std::any_of(mail.begin(), mail.end(),
                    [](const MessageEnvelope& m) { return IsLocalDraftUid(m.uid); })) {
        rowMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), Tr("Del"), [this, mail]() {
            RaiseDelete(mail);
        }));
        return;
    }

    // Read state: each way is offered when it would change something.
    bool anyUnread = false, anyRead = false;
    for (const auto& m : mail) ((m.flags & Flag_Seen) == 0 ? anyUnread : anyRead) = true;
    MenuItemData read = MenuItemData::Action(Tr("Mark as read"), [this, mail]() {
        if (onMarkMany) onMarkMany(mail, /*read=*/true);
    });
    read.enabled = anyUnread;
    rowMenu_->AddItem(read);
    MenuItemData unreadItem = MenuItemData::Action(Tr("Mark as unread"), [this, mail]() {
        if (onMarkMany) onMarkMany(mail, /*read=*/false);
    });
    unreadItem.enabled = anyRead;
    rowMenu_->AddItem(unreadItem);
    rowMenu_->AddItem(MenuItemData::Separator());

    // Spam: out of the junk mailbox, or back to the inbox from it.
    if (curFolderIsJunk_) {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Not spam"), [this, mail]() {
            RaiseJunk(mail, /*junk=*/false);
        }));
    } else {
        rowMenu_->AddItem(MenuItemData::Action(Tr("Mark as spam"), [this, mail]() {
            RaiseJunk(mail, /*junk=*/true);
        }));
    }
    const std::vector<MenuItemData> moveItems = MoveToItems(mail);
    if (!moveItems.empty())
        rowMenu_->AddItem(MenuItemData::Submenu(Tr("Move to folder"), moveItems));
    rowMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Delete"), Tr("Del"), [this, mail]() {
        RaiseDelete(mail);
    }));
}

std::vector<int> MailView::SelectedRows() const {
    std::vector<int> rows;
    if (!list_) return rows;
    if (const IListSelection* selection = list_->GetSelection()) {
        for (int row : selection->GetSelectedRows())
            if (row >= 0 && row < static_cast<int>(messages_.size())) rows.push_back(row);
    }
    return rows;
}

std::vector<MessageEnvelope> MailView::SelectedMessages() const {
    std::vector<MessageEnvelope> mail;
    for (int row : SelectedRows()) mail.push_back(messages_[static_cast<std::size_t>(row)]);
    return mail;
}

void MailView::DeleteSelected() {
    const std::vector<MessageEnvelope> mail = SelectedMessages();
    if (!mail.empty()) RaiseDelete(mail);
}

void MailView::NoteLeaving(const std::vector<MessageEnvelope>& mail) {
    for (const auto& m : mail)
        if (m.accountId == curAccount_ && m.folder == curFolder_) leavingUids_.insert(m.uid);
}

std::string MailView::DeletingKey(const MessageEnvelope& m) {
    return m.accountId + "\n" + m.folder + "\n" + std::to_string(m.uid);
}

bool MailView::IsDeleting(const MessageEnvelope& m) const {
    return !deleting_.empty() && deleting_.count(DeletingKey(m)) > 0;
}

void MailView::MarkDeleting(const std::vector<MessageEnvelope>& mail, bool on) {
    for (const MessageEnvelope& m : mail) {
        if (on) deleting_.insert(DeletingKey(m));
        else    deleting_.erase(DeletingKey(m));
    }
    ShowDeletingRows();
}

void MailView::MessageDeleted(const MessageEnvelope& m) {
    deleting_.erase(DeletingKey(m));
    if (m.accountId != curAccount_ || m.folder != curFolder_) return;
    // The store has let go of it already: a refresh takes the row out (and
    // hands the selection on, as for any message taken out from here). One
    // refresh for the confirmations that arrive together.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { Reload(); return; }
    if (deletedReloadPosted_) return;
    deletedReloadPosted_ = true;
    app->PostToUIThread([this]() {
        deletedReloadPosted_ = false;
        Reload();
    });
}

void MailView::ShowDeletingRows() {
    for (std::size_t row = 0; row < messages_.size() && row < rowStates_.size(); ++row)
        rowStates_[row].deleting = IsDeleting(messages_[row]);
    UpdateListTitle();
    if (list_) list_->RequestRedraw();
}

void MailView::RaiseDelete(const std::vector<MessageEnvelope>& all) {
    // Not again what is being deleted already (the Delete key pressed twice).
    std::vector<MessageEnvelope> mail, drafts;
    for (const MessageEnvelope& m : all)
        if (!IsDeleting(m)) (IsLocalDraftUid(m.uid) ? drafts : mail).push_back(m);
    // Kept on this computer only: the server has nothing to delete.
    if (!drafts.empty() && onDeleteDrafts) {
        NoteLeaving(drafts);
        onDeleteDrafts(drafts);
    }
    if (mail.empty()) return;
    NoteLeaving(mail);
    if (mail.size() == 1) { if (onDelete) onDelete(mail.front()); }
    else if (onDeleteMany) onDeleteMany(mail);
}

void MailView::RaiseJunk(const std::vector<MessageEnvelope>& mail, bool junk) {
    if (mail.empty()) return;
    NoteLeaving(mail);
    if (mail.size() == 1) {
        if (junk) { if (onJunk) onJunk(mail.front()); }
        else if (onNotJunk) onNotJunk(mail.front());
    } else if (junk) {
        if (onJunkMany) onJunkMany(mail);
    } else if (onNotJunkMany) {
        onNotJunkMany(mail);
    }
}

void MailView::RaiseMove(const std::vector<MessageEnvelope>& mail, const std::string& folder) {
    if (mail.empty()) return;
    NoteLeaving(mail);
    if (mail.size() == 1) { if (onMoveTo) onMoveTo(mail.front(), folder); }
    else if (onMoveManyTo) onMoveManyTo(mail, folder);
}

MailView::ListViewState MailView::CaptureListView() const {
    ListViewState state;
    if (!list_) return state;
    for (int row : SelectedRows()) state.selectedUids.insert(messages_[static_cast<std::size_t>(row)].uid);
    for (std::size_t i = 0; i < messages_.size(); ++i) {
        if (messages_[i].uid != selectedUid_ || messages_[i].folder != selectedFolder_) continue;
        for (std::size_t next = i + 1; next < messages_.size(); ++next)
            state.afterShown.push_back(messages_[next].uid);
        break;
    }
    // At the top the list stays at the top: new mail arrives in view. Further
    // down, the rows in view are what the reader is looking at.
    const int offset = list_->GetVerticalScrollOffset();
    const std::size_t first = static_cast<std::size_t>(std::max(0, offset) / kRowHeight);
    if (offset > 0 && first < messages_.size()) {
        state.scrolled = true;
        state.within   = offset % kRowHeight;
        // A screenful of them: any that survives the refresh will do.
        for (std::size_t i = first; i < messages_.size() && state.topUids.size() < 64; ++i)
            state.topUids.push_back(messages_[i].uid);
    }
    return state;
}

int MailView::FirstRowOf(const std::vector<int64_t>& uids) const {
    if (uids.empty() || messages_.empty()) return -1;
    std::unordered_map<int64_t, int> rowOf;
    rowOf.reserve(messages_.size());
    for (std::size_t i = 0; i < messages_.size(); ++i) rowOf[messages_[i].uid] = static_cast<int>(i);
    for (int64_t uid : uids)
        if (const auto it = rowOf.find(uid); it != rowOf.end()) return it->second;
    return -1;
}

void MailView::RestoreListScroll(const ListViewState& state) {
    if (!list_ || !state.scrolled) return;
    std::unordered_map<int64_t, int> rowOf;
    rowOf.reserve(messages_.size());
    for (std::size_t i = 0; i < messages_.size(); ++i) rowOf[messages_[i].uid] = static_cast<int>(i);
    for (std::size_t k = 0; k < state.topUids.size(); ++k) {
        const auto it = rowOf.find(state.topUids[k]);
        if (it == rowOf.end()) continue;
        // The k-th row in view is at row it->second now: the first one in
        // view belongs k rows above it.
        const int top = std::max(0, it->second - static_cast<int>(k));
        list_->SetVerticalScrollOffset(top * kRowHeight + state.within);
        return;
    }
}

void MailView::ShownMessageGone(const ListViewState& state) {
    // Taken out from here - deleted, moved, marked as spam: the message
    // after it takes its place, as it does in every mail program, so the
    // Delete key works its way down the list. Gone from the server behind
    // the reader's back: nothing else is opened (or marked read) for them.
    const bool taken = leavingUids_.erase(selectedUid_) > 0;
    IListSelection* selection = list_ ? list_->GetSelection() : nullptr;
    int next = -1;
    if (taken && selection && !selection->HasSelection() && !messages_.empty()) {
        next = FirstRowOf(state.afterShown);
        if (next < 0) next = static_cast<int>(messages_.size()) - 1;   // it was the last row
    }
    preview_.Clear();
    selectedUid_ = -1;
    if (!readingPane_) ShowListInPlace();   // not an empty page with a Back button
    if (next < 0) return;
    programmaticSelection_ = true;
    selection->Select(next);
    list_->EnsureRowVisible(next);
    programmaticSelection_ = false;
    UpdateListTitle();
    if (readingPane_) {
        PreviewAfterPaint(next, /*markRead=*/true);
    } else {
        // The list is up: the row is selected, and opens at a click.
        selectedUid_    = messages_[static_cast<std::size_t>(next)].uid;
        selectedFolder_ = messages_[static_cast<std::size_t>(next)].folder;
    }
}

std::vector<MenuItemData> MailView::AddressBookItems(const MessageEnvelope& m) {
    std::vector<MenuItemData> items;
    if (m.fromAddr.empty()) return items;
    std::vector<MenuItemData> places;
    for (ContactSection s : { ContactSection::Family, ContactSection::Friends,
                              ContactSection::Work, ContactSection::Leisure,
                              ContactSection::Services, ContactSection::Other }) {
        ContactPlace place; place.section = s;
        places.push_back(MenuItemData::Action(place.Title(), [this, m, place]() {
            if (onAddToContactGroup) onAddToContactGroup(m, place);
        }));
    }
    const std::vector<GroupCount> groups = contactGroups ? contactGroups()
                                                         : std::vector<GroupCount>{};
    if (!groups.empty()) places.push_back(MenuItemData::Separator());
    for (const auto& g : groups) {
        ContactPlace place; place.isGroup = true; place.group = g.name;
        places.push_back(MenuItemData::Action(place.Title(), [this, m, place]() {
            if (onAddToContactGroup) onAddToContactGroup(m, place);
        }));
    }
    items.push_back(MenuItemData::Submenu(Tr("Add to contact group"), places));
    if (contacts_.Contains(m.fromAddr)) {
        items.push_back(MenuItemData::Action(Tr("Edit contact"), [this, m]() {
            if (onEditContact) onEditContact(m);
        }));
    } else {
        items.push_back(MenuItemData::Action(Tr("Add to contacts"), [this, m]() {
            if (onAddContact) onAddContact(m);
        }));
    }
    return items;
}

std::vector<MenuItemData> MailView::SenderListItems(const MessageEnvelope& m) {
    std::vector<MenuItemData> items;
    const std::string address = SenderLists::Normalize(m.fromAddr);
    if (address.find('@') == std::string::npos || !onSenderListChange) return items;
    const SenderLists lists = senderLists ? senderLists() : SenderLists{};
    auto change = [this](std::string entry, bool blockList, bool add) {
        return [this, entry, blockList, add]() {
            if (onSenderListChange) onSenderListChange(entry, blockList, add);
        };
    };
    // Trust: fewer warnings for this address - only what catches a lie.
    items.push_back(lists.Trusts(address)
        ? MenuItemData::Action(Tr("Stop trusting this sender"), change(address, false, false))
        : MenuItemData::Action(Tr("Always trust this sender"), change(address, false, true)));
    // Block: the address, or the whole domain unless it is a mailbox provider
    // (blocking gmail.com would block everyone who writes from it).
    const std::string blockedBy = lists.BlockedBy(address);
    if (blockedBy == address) {
        items.push_back(MenuItemData::Action(Tr("Unblock this sender"), change(address, true, false)));
    } else if (!blockedBy.empty()) {
        items.push_back(MenuItemData::Action(TrF("Unblock everything from {0}", blockedBy.substr(1)),
                                             change(blockedBy, true, false)));
    } else {
        items.push_back(MenuItemData::Action(Tr("Block this sender"), change(address, true, true)));
        const std::string domain = RegistrableDomain(DomainOfAddress(address));
        if (!domain.empty() && !IsPersonalMailboxDomain(domain))
            items.push_back(MenuItemData::Action(TrF("Block everything from {0}", domain),
                                                 change("@" + domain, true, true)));
    }
    return items;
}

void MailView::RescanSender(const std::string& entry) {
    if (!store_ || mailDir_.empty() || entry.empty()) return;
    SenderLists match;
    match.blocked.insert(entry);
    std::vector<MessageEnvelope> mail;
    for (const auto& m : messages_)
        if (!match.BlockedBy(m.fromAddr).empty() && mail.size() < 300) mail.push_back(m);
    if (mail.empty()) return;
    const uint64_t token = ++rescanToken_;
    // Read and scan off the UI thread; the verdicts are stored and shown on it.
    StartWorker([this, mail, token, dir = mailDir_]() {
        auto reports = std::make_shared<std::vector<std::pair<MessageEnvelope, ThreatReport>>>();
        for (const auto& m : mail) {
            std::string raw;
            if (!ReadBodyFile(CachedBodyPath(dir, m.accountId, m.folder, m.uid), raw)) continue;
            if (!raw.empty()) reports->emplace_back(m, ScanRawMessage(raw));
        }
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, reports, token]() {
            if (token != rescanToken_ || !store_) return;   // a newer rescan took over
            for (const auto& [m, report] : *reports) {
                MessageSecurity sec;
                store_->GetSecurity(m.accountId, m.folder, m.uid, sec);
                sec.level  = report.level;
                sec.score  = report.score;
                sec.bulk   = report.bulk;
                sec.reason = report.Summary();
                sec.verifiedDomain = report.verifiedDomain;
                sec.verifiedBy     = report.verifiedBy;
                sec.findings       = report.Codes();
                sec.scannedAt = static_cast<int64_t>(std::time(nullptr));
                store_->SetSecurity(m.accountId, m.folder, m.uid, sec);
                RefreshRowBadge(m, sec);
            }
            RecheckShownMessage();
        });
    });
}

std::vector<MenuItemData> MailView::SenderMenuItems(const MessageEnvelope& m) {
    std::vector<MenuItemData> items;
    if (m.fromAddr.empty()) return items;
    const std::string address = m.fromAddr;
    items.push_back(MenuItemData::Action(Tr("Copy address"), [address]() {
        SetClipboardText(address);
    }));
    const bool showingSender = filter_.kind == MessageFilterKind::SameSender &&
                               filter_.sender == m.fromAddr;
    items.push_back(showingSender
        ? MenuItemData::Action(Tr("Show all messages"), [this]() { SetFilter({}); })
        : MenuItemData::Action(Tr("Show only mail from this sender"), [this, address]() {
              SetFilter({MessageFilterKind::SameSender, address});
          }));
    items.push_back(MenuItemData::Separator());
    for (auto& item : AddressBookItems(m)) items.push_back(item);
    items.push_back(MenuItemData::Separator());
    for (auto& item : SenderListItems(m)) items.push_back(item);
    // Spam: out of the junk mailbox, or back to the inbox from it.
    if (curFolderIsJunk_) {
        items.push_back(MenuItemData::Action(Tr("Not spam"), [this, m]() {
            RaiseJunk({m}, /*junk=*/false);
        }));
    } else {
        items.push_back(MenuItemData::Action(Tr("Mark as spam"), [this, m]() {
            RaiseJunk({m}, /*junk=*/true);
        }));
    }
    return items;
}

void MailView::SetIconCache(const SenderIconCache* cache) {
    icons_ = cache;
    badges_.SetIconCache(cache);
    preview_.SetIconCache(cache);
}

void MailView::SetIconRequester(std::function<void(const std::string& key)> request) {
    iconRequester_ = request;
    preview_.SetIconRequester(std::move(request));
}

void MailView::IconCached(const std::string& key) {
    if (!icons_ || key.empty()) return;
    bool changed = false;
    for (SenderBadge& badge : rowBadges_) {
        if (badge.iconKey != key) continue;
        badge.iconPath = icons_->IconForKey(key);
        badge.iconKey.clear();
        changed = true;
    }
    if (changed && list_) list_->RequestRedraw();
    preview_.IconCached(key);
}

void MailView::RefreshBadges() {
    for (std::size_t row = 0; row < messages_.size() && row < rowBadges_.size(); ++row)
        rowBadges_[row] = BadgeFor(messages_[row]);
    if (list_) list_->RequestRedraw();
}

bool MailView::CurrentFolderIsJunk() const {
    if (!store_ || curAccount_.empty()) return false;
    std::vector<Folder> folders;
    store_->ListFolders(curAccount_, folders);
    for (const auto& f : folders)
        if (f.name == curFolder_) return f.role == FolderRole::Junk;
    return false;
}

void MailView::RefreshRowBadge(const MessageEnvelope& message,
                               const MessageSecurity& security) {
    if (!model_ || message.accountId != curAccount_ || message.folder != curFolder_) return;
    security_[message.uid] = security;
    for (std::size_t row = 0; row < messages_.size(); ++row) {
        if (messages_[row].uid != message.uid) continue;
        ApplyRowSecurity(row, security);
        break;
    }
}

bool MailView::ApplyRowSecurity(std::size_t row, const MessageSecurity& security) {
    if (row >= messages_.size() || row >= rowBadges_.size()) return false;
    security_[messages_[row].uid] = security;
    rowBadges_[row] = BadgeFor(messages_[row]);
    if (row < rowStates_.size())
        rowStates_[row].attachments = security.attachments > 0 ? security.attachments : 0;
    // Writing the cell tooltip also notifies the view, which redraws the row.
    model_->SetData(ListIndex{static_cast<int>(row), 1}, ListDataRole::ToolTipRole,
                    rowBadges_[row].tooltip);
    return true;
}

void MailView::BodiesArrived(const std::string& accountId, const std::string& folder,
                             const std::vector<int64_t>& uids) {
    if (!store_ || !model_ || accountId != curAccount_ || folder != curFolder_) return;
    Trace::Stage trace("Verdicts of " + std::to_string(uids.size()) + " downloaded message(s) into the list", 50);
    const std::unordered_set<int64_t> arrived(uids.begin(), uids.end());
    bool shown = false;
    for (std::size_t row = 0; row < messages_.size(); ++row) {
        if (!arrived.count(messages_[row].uid)) continue;
        MessageSecurity security;
        if (store_->GetSecurity(accountId, folder, messages_[row].uid, security))
            ApplyRowSecurity(row, security);
        if (messages_[row].uid == selectedUid_ && selectedFolder_ == folder) {
            preview_.BodyArrived(messages_[row]);
            shown = true;
        }
    }
    // Its neighbours usually came with it.
    if (shown) preview_.Prefetch(MessagesAround());
}

SenderBadge MailView::BadgeFor(const MessageEnvelope& m) const {
    MessageSecurity sec;
    const auto it = security_.find(m.uid);
    if (it != security_.end()) sec = it->second;
    return badges_.Resolve(m, sec, curFolderIsJunk_);
}

SenderClass MailView::ClassFor(const MessageEnvelope& m) const {
    MessageSecurity sec;
    if (const auto it = security_.find(m.uid); it != security_.end()) sec = it->second;
    return badges_.Classify(m, sec, curFolderIsJunk_).cls;
}

void MailView::RebuildFolderTree() {
    if (!folderTree_) return;
    Trace::Stage trace("Folder tree", 0);
    // Every row is replaced below, and this runs on each folder rescan - after
    // every mail check - not only when the user asks for it. Without the scope
    // the tree is measured empty for a moment and the view jumps back to the
    // first row, so the folder the user is reading scrolls out of sight behind
    // their back; with it the rows come back under the same selection, at the
    // same height (UltraCanvasTreeView::BeginRebuild).
    TreeRebuildScope keepTheView(*folderTree_);
    folderNodeId_.clear();
    folderDelims_.clear();

    TreeNodeData rootData(kTreeRootId, "Mailboxes");
    folderTree_->SetRootNode(rootData);

    for (const auto& account : accounts_) {
        // Settings > Display > Treeview: the account on screen only.
        if (treeCurrentAccountOnly_ && !curAccount_.empty() && account.accountId != curAccount_)
            continue;
        const std::string accId  = account.accountId;
        const std::string accNode = kAccountNodePrefix + accId;
        TreeNodeData accData(accNode, account.email.empty() ? account.displayName
                                                            : account.email);
        folderTree_->AddNode(kTreeRootId, accData);
        // Clicking the account row opens its inbox.
        folderNodeId_[accNode] = {accId, "INBOX"};

        std::vector<Folder> folders;
        {
            Trace::Stage step("Folders of " + accId + " from the store", 0);
            folders = FoldersOf(accId);
        }
        for (const auto& f : folders)
            folderDelims_[accId + "\n" + f.name] = FolderDelimiter(f, folders);
        std::stable_sort(folders.begin(), folders.end(),
                         [](const Folder& a, const Folder& b) {
                             int ra = RoleRank(a.role), rb = RoleRank(b.role);
                             if (ra != rb) return ra < rb;
                             return a.name < b.name;
                         });

        // Inbox is the parent of every other mailbox (Thunderbird-style): create
        // its node under the account and use it as the base parent below. It is
        // created even if the folder list has no INBOX row yet.
        const std::string inboxNode = kFolderNodePrefix + accId + "::INBOX";
        TreeNodeData inboxData(inboxNode, Tr("Inbox"));
        folderTree_->AddNode(accNode, inboxData);
        folderNodeId_[inboxNode] = {accId, "INBOX"};

        // Which stored paths are non-selectable containers (e.g. "[Gmail]"),
        // to elide from the tree.
        std::map<std::string, bool> selectable;
        for (const auto& f : folders) selectable[f.name] = f.selectable;

        // Track which path nodes exist so a hierarchy shares parents instead of
        // adding a row per segment per folder. INBOX is already the base node.
        std::set<std::string> created{ inboxNode };
        for (const auto& folder : folders) {
            if (folder.name == "INBOX") continue;   // the base node above
            // Its levels by the separator the server uses: "INBOX.Drafts" on a
            // Courier-style server is Drafts under the inbox, not a folder
            // called "INBOX.Drafts" (the leading INBOX level is the base node,
            // whose id the path "INBOX" already has).
            const std::string delim = FolderDelimiter(folder, folders);
            std::string parent = inboxNode;         // Inbox is the parent
            std::string path;
            for (const std::string& level : FolderLevels(folder.name, delim)) {
                if (!path.empty()) path += delim;
                path += level;
                // Elide a stored, non-selectable container: create no node and
                // leave `parent` unchanged so its children attach to it.
                auto sel = selectable.find(path);
                const bool isContainer = (sel != selectable.end() && !sel->second);
                if (!isContainer) {
                    const std::string nodeId = kFolderNodePrefix + accId + "::" + path;
                    if (created.insert(nodeId).second) {
                        TreeNodeData data(nodeId, FolderTitle(accId, path, delim));
                        folderTree_->AddNode(parent, data);
                        folderNodeId_[nodeId] = {accId, path};
                    }
                    parent = nodeId;
                }
            }
        }
    }

    Trace::Stage step("Expand the tree, select the folder, fit its width", 0);
    folderTree_->ExpandAll();
    // ExpandAll opens every row of the new tree, so the rows the user had
    // closed are closed again here - otherwise a folder collapsed by hand
    // reopened at the next mail check. No callback fires for either: neither
    // is the user's doing.
    suppressTreeCallback_ = true;
    for (const std::string& nodeId : collapsedFolders_) {
        if (TreeNode* node = folderTree_->FindNode(nodeId)) folderTree_->CollapseNode(node);
    }
    suppressTreeCallback_ = false;
    SelectFolderNode(curAccount_, curFolder_);
    // The rows are all there: measure the tree once, put the view back, and
    // only then fit the pane to it (the fit counts the scrollbar, which is
    // what the measure decides).
    keepTheView.End();
    if (folderTreeFitToText_) ApplyFolderTreeWidth();
}

void MailView::SelectFolderNode(const std::string& accountId, const std::string& folder) {
    if (!folderTree_) return;
    const std::string nodeId = kFolderNodePrefix + accountId + "::" + folder;
    TreeNode* node = folderTree_->FindNode(nodeId);
    if (!node) node = folderTree_->FindNode(kAccountNodePrefix + accountId);
    if (!node) return;
    suppressTreeCallback_ = true;
    folderTree_->SelectNode(node);
    suppressTreeCallback_ = false;
    // The folder was opened from outside the tree (a search result, the
    // account bar, a message moved): its row may be scrolled away, and a
    // selection nobody can see is no selection. A row already on screen stays
    // exactly where it is. Inside a rebuild this is settled again by
    // TreeRebuildScope, which holds the view the user had.
    folderTree_->ScrollTo(node);
}

void MailView::SetTreeCurrentAccountOnly(bool currentOnly) {
    if (treeCurrentAccountOnly_ == currentOnly) return;
    treeCurrentAccountOnly_ = currentOnly;
    RebuildFolderTree();
}

std::vector<MenuItemData> MailView::FolderMenuItems(const std::string& nodeId) {
    std::vector<MenuItemData> items;
    const auto it = folderNodeId_.find(nodeId);
    if (it == folderNodeId_.end()) return items;
    const std::string accountId = it->second.first;
    const bool accountRow = nodeId == kAccountNodePrefix + accountId;
    const std::string folder = it->second.second;
    // The account row and its inbox add at the top of the account.
    const bool top = accountRow || folder == "INBOX";

    std::vector<Folder> folders;
    if (store_) store_->ListFolders(accountId, folders);
    std::string why = Tr("The inbox cannot be deleted.");
    bool deletable = false;
    if (!top) {
        why = IsLocalFolder(accountId, folder)
                  ? Tr("The folder is only on this computer. It goes with its last draft.")
                  : Tr("The folder is not in the list yet.");
        for (const auto& f : folders)
            if (f.name == folder) { deletable = CanDeleteFolder(f, folders, &why); break; }
    }

    // What the menu is about: the account, or the folder as it reads.
    std::string title = IsLocalFolder(accountId, folder)
                            ? FolderTitle(accountId, folder, "")
                            : FolderDisplayPath(folder, DelimiterOf(accountId, folder));
    if (accountRow) {
        for (const auto& a : accounts_)
            if (a.accountId == accountId) title = a.email.empty() ? a.displayName : a.email;
    }
    items.push_back(MenuItemData::Header(title));
    items.push_back(MenuItemData::Separator());
    // Below a folder the server does not have, nothing can be added.
    const std::string parent = top || IsLocalFolder(accountId, folder) ? std::string() : folder;
    items.push_back(MenuItemData::Action(Tr("Add folder…"), [this, accountId, parent]() {
        if (onAddFolder) onAddFolder(accountId, parent);
    }));
    MenuItemData remove = MenuItemData::Action(Tr("Delete folder…"), [this, accountId, folder]() {
        if (onDeleteFolder) onDeleteFolder(accountId, folder);
    });
    remove.enabled = deletable;
    if (!deletable) remove.tooltip = why;
    items.push_back(remove);
    return items;
}

void MailView::ShowFolderMenu(TreeNode* node, const UCEvent& event) {
    if (!folderTree_ || !node) return;
    UltraCanvasWindowBase* window = folderTree_->GetWindow();
    if (!window) return;
    std::vector<MenuItemData> items = FolderMenuItems(node->data.nodeId);
    if (items.empty()) return;
    treeMenu_ = std::make_shared<UltraCanvasMenu>("folderTree.ctx", 0, 0, 200, 0);
    treeMenu_->SetMenuType(MenuType::PopupMenu);
    for (auto& item : items) treeMenu_->AddItem(item);
    PopupElementSettings settings;
    treeMenu_->OpenMenu(event.pointerWindow, *window, settings);
}

void MailView::ShowAccount(const std::string& accountId) {
    const bool sameAccount = (accountId == curAccount_);
    if (!sameAccount) ParkFilter();
    curAccount_ = accountId;
    if (!sameAccount) {
        curFolder_ = "INBOX";
        filter_ = MessageFilter{};
        // Another account's UID: the same number here is another message.
        selectedUid_ = -1;
        selectedFolder_.clear();
        traceNextPreview_ = true;
    }
    RebuildFolderTree();
    // The folder on screen was deleted or renamed on the server (the folder
    // sync dropped it): its account's inbox instead of an empty list.
    if (curFolder_ != "INBOX" && !folderDelims_.count(curAccount_ + "\n" + curFolder_)) {
        curFolder_ = "INBOX";
        filter_ = MessageFilter{};
        SelectFolderNode(curAccount_, curFolder_);
    }
    if (!sameAccount) UnparkFilter();
    RebuildList();
    ReportFilter();
    AskKeepFilter();
}

void MailView::ShowInbox(const std::string& accountId, MessageFilter filter) {
    const bool otherAccount = accountId != curAccount_;
    if (otherAccount) {
        ParkFilter();
        // Another account's UID: the same number here is another message.
        selectedUid_ = -1;
        selectedFolder_.clear();
        traceNextPreview_ = true;
    }
    curAccount_ = accountId;
    curFolder_  = "INBOX";
    filter_     = std::move(filter);
    if (otherAccount) {
        // A counter's filter is the one asked for: the parked one goes. The
        // account's card (no filter) brings the parked one back.
        if (filter_.Active()) parkedFilters_.erase(curAccount_);
        else UnparkFilter();
        RebuildFolderTree();
    } else {
        SelectFolderNode(curAccount_, curFolder_);
    }
    FullRebuild(/*markTopRead=*/false);
    ReportFilter();
    AskKeepFilter();
}

void MailView::ReportFilter() {
    // No filter is the same for every account.
    const std::string account = filter_.Active() ? curAccount_ : std::string();
    if (filter_ == reportedFilter_ && account == reportedAccount_) return;
    reportedFilter_  = filter_;
    reportedAccount_ = account;
    if (onFilterChanged) onFilterChanged(curAccount_, filter_);
}

void MailView::ParkFilter() {
    if (curAccount_.empty()) return;
    // An account left unfiltered keeps what is parked for it: OpenMessage
    // passed through without taking it.
    if (Narrowed()) parkedFilters_[curAccount_] = CurrentFilter();
    ClearFilter();
}

void MailView::ClearFilter() {
    filter_ = MessageFilter{};
    if (criteria_.Active()) PutCriteria(MessageCriteria{});
    PutSearch("");
}

void MailView::UnparkFilter() {
    if (quietAccountSwitch_) return;
    auto it = parkedFilters_.find(curAccount_);
    if (it == parkedFilters_.end()) return;
    ParkedFilter parked = std::move(it->second);
    parkedFilters_.erase(it);
    // The kind was set for one folder (a switch of folder clears it); the
    // panel's conditions and the search hold in every folder.
    if (parked.folder == curFolder_) filter_ = parked.filter;
    if (parked.criteria.Active()) PutCriteria(std::move(parked.criteria));
    PutSearch(parked.search);
    if (Narrowed()) askFilterAccount_ = curAccount_;
}

std::string MailView::DescribeFilter(const MessageFilter& filter, const MessageCriteria& criteria,
                                     const std::string& search) const {
    std::vector<std::string> parts;
    if (filter.Active()) parts.push_back(Describe(filter));
    if (!search.empty()) parts.push_back(TrF("Search: {0}", search));
    if (!criteria.address.empty())
        parts.push_back(TrF("Sender or recipient: {0}", criteria.address));
    if (!criteria.subject.empty())
        parts.push_back(TrF("Subject: {0}", criteria.subject));
    // The days as the panel's pickers write them (their default format).
    const std::string format = "yyyy-MM-dd";
    const UCDate from  = LocalDayOf(criteria.dateFrom);
    const UCDate until = LocalDayOf(criteria.dateUntil > 0 ? criteria.dateUntil - 1 : 0);
    if (!from.IsEmpty() && !until.IsEmpty())
        parts.push_back(TrF("{0} to {1}", from.Format(format), until.Format(format)));
    else if (!from.IsEmpty())
        parts.push_back(TrF("Since {0}", from.Format(format)));
    else if (!until.IsEmpty())
        parts.push_back(TrF("Until {0}", until.Format(format)));
    std::string text;
    for (const std::string& part : parts) {
        if (!text.empty()) text += ", ";
        text += part;
    }
    return text;
}

void MailView::AskKeepFilter() {
    if (askFilterAccount_.empty()) return;
    // A moment later, once whoever switched the account is done: OpenMessage,
    // which follows the app's switch to the account of a notification, takes
    // the question back when the filter hid the message.
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app && !askPosted_) {
        askPosted_ = true;
        app->PostToUIThread([this]() {
            askPosted_ = false;
            OpenKeepFilterQuestion();
        });
        return;
    }
    if (!app) OpenKeepFilterQuestion();
}

void MailView::OpenKeepFilterQuestion() {
    if (askFilterAccount_.empty()) return;
    const std::string account = std::exchange(askFilterAccount_, std::string());
    if (account != curAccount_ || !Narrowed()) return;
    std::string name = account;
    for (const Account& a : accounts_)
        if (a.accountId == account) name = !a.email.empty() ? a.email : a.displayName;

    DialogConfig cfg;
    cfg.title = Tr("Filter");
    cfg.dialogType = DialogType::Information;
    cfg.heading = TrF("The account {0} has the filter activated \"{1}\".", name,
                      DescribeFilter(filter_, criteria_, Trimmed(searchText_)));
    cfg.message = Tr("Its list shows only the messages the filter lets through. "
                     "Keep the filter, or show all of them again?");
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 520;
    cfg.height = 200;
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: the filter stays, as it was left
    // Return and Escape keep it: the list stays as the reader left it.
    dialog->AddCustomButton(Tr("Keep filter"), DialogResult::Yes, DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Reset filter"), DialogResult::No, DialogButtonRole::Normal);
    dialog->onResult = [this, account](DialogResult result) {
        if (result != DialogResult::No || account != curAccount_) return;
        ClearFilter();
        FullRebuild(/*markTopRead=*/false);
        ReportFilter();
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, root_ ? root_->GetWindow() : nullptr);
}

std::string MailView::DelimiterOf(const std::string& accountId, const std::string& folder) const {
    const auto it = folderDelims_.find(accountId + "\n" + folder);
    return it != folderDelims_.end() ? it->second : std::string("/");
}

void MailView::ShowFolder(const std::string& accountId, const std::string& folder) {
    const bool otherAccount = accountId != curAccount_;
    if (otherAccount) ParkFilter();
    if (accountId != curAccount_ || folder != curFolder_) filter_ = MessageFilter{};
    curAccount_ = accountId;
    curFolder_  = folder;
    if (otherAccount) UnparkFilter();
    // A tree of the current account only shows the other one's folders now.
    if (otherAccount && treeCurrentAccountOnly_) RebuildFolderTree();
    else SelectFolderNode(accountId, folder);
    // A user folder switch: in the reading pane the auto-shown top message is
    // being read, so mark it read (Gmail/Thunderbird style).
    RebuildList(/*markTopRead=*/true);
    ReportFilter();
    AskKeepFilter();
    if (onOpenFolder && !IsLocalFolder(accountId, folder)) onOpenFolder(accountId, folder);
}

std::vector<Folder> MailView::FoldersOf(const std::string& accountId) const {
    std::vector<Folder> folders;
    if (store_) store_->ListFolders(accountId, folders);
    if (!drafts_) return folders;
    for (const Folder& f : folders)
        if (f.role == FolderRole::Drafts || f.name == kLocalDraftsFolder) return folders;
    int kept = 0;
    drafts_->Count(accountId, kept);
    // It stays while it is on screen, also once its last draft has gone.
    if (kept > 0 || (accountId == curAccount_ && curFolder_ == kLocalDraftsFolder)) {
        Folder drafts;
        drafts.accountId = accountId;
        drafts.name = kLocalDraftsFolder;
        drafts.role = FolderRole::Drafts;
        drafts.delimiter = "/";
        folders.push_back(drafts);
    }
    return folders;
}

bool MailView::IsLocalFolder(const std::string& accountId, const std::string& folder) const {
    if (!drafts_ || folder != kLocalDraftsFolder) return false;
    std::vector<Folder> folders;
    if (store_) store_->ListFolders(accountId, folders);
    return std::none_of(folders.begin(), folders.end(),
                        [&folder](const Folder& f) { return f.name == folder; });
}

std::string MailView::FolderTitle(const std::string& accountId, const std::string& folder,
                                  const std::string& delimiter) const {
    return IsLocalFolder(accountId, folder) ? Tr("Drafts") : FolderDisplayName(folder, delimiter);
}

std::string MailView::DraftsFolderOf(const std::string& accountId) const {
    std::string named;
    for (const Folder& f : FoldersOf(accountId)) {
        if (f.role == FolderRole::Drafts && f.selectable) return f.name;
        if (f.name == kLocalDraftsFolder) named = f.name;
    }
    return named;
}

void MailView::AddLocalDrafts(std::vector<MessageEnvelope>& mail) {
    if (!drafts_ || curFolder_.empty() || DraftsFolderOf(curAccount_) != curFolder_) return;
    std::vector<SavedDraft> kept;
    drafts_->List(curAccount_, kept);
    for (const SavedDraft& draft : kept) {
        mail.push_back(DraftEnvelope(draft, curFolder_));
        security_[mail.back().uid].attachments = draft.attachments;   // the paperclip
    }
}

void MailView::LocalDraftsChanged(const std::string& accountId) {
    // The Drafts folder made up for them comes and goes with them.
    if (DraftsFolderOf(accountId).empty() ||
        !folderNodeId_.count(kFolderNodePrefix + accountId + "::" + DraftsFolderOf(accountId)))
        RebuildFolderTree();
    // Their text is read again for a search in the messages' text.
    if (bodyTextAccount_ == accountId) {
        for (auto it = bodyText_.begin(); it != bodyText_.end();)
            it = IsLocalDraftUid(it->first) ? bodyText_.erase(it) : std::next(it);
    }
    if (accountId != curAccount_ || DraftsFolderOf(accountId) != curFolder_) return;
    // A draft saved again keeps its UID: the rows and the pane are made anew.
    if (selectedFolder_ == curFolder_ && IsLocalDraftUid(selectedUid_)) preview_.Clear();
    FullRebuild(/*markTopRead=*/false, /*keepView=*/true);
}

void MailView::Reload() {
    RebuildList();
}

void MailView::RecheckShownMessage() {
    for (const auto& m : messages_) {
        if (m.uid != selectedUid_ || m.folder != selectedFolder_) continue;
        if (preview_.Shows(m.accountId, m.folder, m.uid)) preview_.Show(m);
        return;
    }
}

bool MailView::OpenMessage(const std::string& accountId, const std::string& folder, int64_t uid) {
    // The message asked for, not a filter that could hide it: a filter
    // parked with its account stays parked for the next visit.
    quietAccountSwitch_ = true;
    if (accountId != curAccount_) ShowAccount(accountId);
    if (folder != curFolder_) ShowFolder(accountId, folder);
    quietAccountSwitch_ = false;
    if (!list_) return false;
    auto select = [&]() {
        for (std::size_t i = 0; i < messages_.size(); ++i) {
            if (messages_[i].uid != uid || messages_[i].folder != folder) continue;
            const int row = static_cast<int>(i);
            programmaticSelection_ = true;
            if (auto sel = list_->GetSelection()) sel->Select(row);
            programmaticSelection_ = false;
            list_->EnsureRowVisible(row);
            SelectRowImpl(row, /*markRead=*/true);
            return true;
        }
        return false;
    };
    if (select()) return true;
    // Hidden by what narrows the list - a filter set in this account, one the
    // switch to it has just put on again (the app switches account before it
    // opens the message), the panel's conditions or the search: all of it
    // comes off, so the message asked for is on screen. The filter is parked
    // with the account, and the next visit asks about it; the question the
    // switch was about to ask is not asked now.
    if (!Narrowed()) return false;
    parkedFilters_[curAccount_] = CurrentFilter();
    askFilterAccount_.clear();
    ClearFilter();
    FullRebuild(/*markTopRead=*/false);
    ReportFilter();
    return select();
}

void MailView::BuildMessageRow(const MessageEnvelope& m, const std::set<int64_t>& waitingUids,
                               MultiColumnListItem& outItem, MailRowState& outState,
                               SenderBadge& outBadge) const {
    const bool isUnread  = (m.flags & Flag_Seen) == 0;
    const bool isWaiting = waitingUids.count(m.uid) > 0;

    // Decode defensively: messages synced before header decoding are still
    // stored raw. Decoding already-decoded text is a no-op.
    // One line each: a list row has room for one, and word wrapping being off
    // does not stop an explicit line break - a subject such as LinkedIn's
    // "... storage.\n\nWe're partnering ..." (the break is in the encoded
    // header itself) drew over two rows.
    std::string sender  = SingleLine(RowSender(m));
    std::string subject = m.subject.empty()
        ? Tr("(no subject)") : SingleLine(DisplayHeader(m.subject));

    // State glyphs in front of the sender: ● unread, ↩ waiting for a reply.
    std::string state = std::string(isUnread ? "\xE2\x97\x8F " : "")
                      + (isWaiting ? "\xE2\x86\xA9 " : "");
    outBadge = BadgeFor(m);
    outItem = MultiColumnListItem({ state + sender, "", subject, FormatListDate(m.date) });
    int attachments = 0;
    if (auto it = security_.find(m.uid); it != security_.end() && it->second.attachments > 0)
        attachments = it->second.attachments;
    // No row tooltip: the text cells show one only when they cut their text
    // off (CellTooltip). The badge cell explains itself: what the sender is,
    // and - when the content scan found something - why.
    outItem.SetCellTooltip(1, outBadge.tooltip);
    outState = { isUnread, isWaiting, attachments, IsDeleting(m) };
}

std::string MailView::CellTooltip(int row, int column) const {
    if (row < 0 || row >= static_cast<int>(messages_.size())) return {};
    const MessageEnvelope& m = messages_[static_cast<std::size_t>(row)];
    switch (column) {
        case 0: {   // the sender: name and address
            if (IsLocalDraftUid(m.uid)) return SingleLine(RowSender(m));
            const std::string name = SingleLine(DisplayHeader(m.fromName));
            if (name.empty() || name == m.fromAddr) return m.fromAddr;
            return m.fromAddr.empty() ? name : name + " <" + m.fromAddr + ">";
        }
        case 2:     // the subject
            return m.subject.empty() ? std::string() : SingleLine(DisplayHeader(m.subject));
        case kDateColumn:
            return FormatShortDate(m.date);
        default:
            return {};
    }
}

int MailView::SortedInsertPos(const MessageEnvelope& m) const {
    return static_cast<int>(SortedPosition(messages_, m, sort_, SortText()));
}

MessageSortText MailView::SortText() const {
    MessageSortText text;
    // As the row shows them: decoded (mail stored before header decoding is
    // still raw).
    text.sender = [](const MessageEnvelope& m) { return RowSender(m); };
    text.subject = [](const MessageEnvelope& m) { return DisplayHeader(m.subject); };
    // Contacts first, then business contacts, new senders, advertising,
    // spam and scams (SenderClass's order).
    // The classification alone: the whole badge (its icon, its tooltip) is
    // not needed to sort by it.
    text.kindRank = [this](const MessageEnvelope& m) {
        return static_cast<int>(ClassFor(m));
    };
    return text;
}

void MailView::ShowSortIndicator() {
    if (!list_) return;
    int column = 3;
    switch (sort_.key) {
        case MessageSortKey::Sender:  column = 0; break;
        case MessageSortKey::Kind:    column = 1; break;
        case MessageSortKey::Subject: column = 2; break;
        case MessageSortKey::Date:    column = 3; break;
    }
    list_->SetSortIndicator(column, sort_.ascending);
}

void MailView::SetSort(const MessageSort& sort) {
    if (sort == sort_) return;
    sort_ = sort;
    ShowSortIndicator();
    ApplySort();
}

void MailView::ApplySort() {
    if (!list_ || !model_ || messages_.empty()) return;
    if (rowStates_.size() != messages_.size() || rowBadges_.size() != messages_.size() ||
        model_->GetItemCount() != static_cast<int>(messages_.size())) {
        FullRebuild(/*markTopRead=*/false);   // out of step: build it in order
        return;
    }
    // The same rows in the new order: the messages, their states and badges
    // and the model's items move together; nothing is read from the store.
    const std::vector<std::size_t> order = SortOrder(messages_, sort_, SortText());
    std::vector<MessageEnvelope>     messages;
    std::vector<MailRowState>        states;
    std::vector<SenderBadge>         badges;
    std::vector<MultiColumnListItem> items;
    messages.reserve(order.size());
    states.reserve(order.size());
    badges.reserve(order.size());
    items.reserve(order.size());
    for (std::size_t i : order) {
        messages.push_back(std::move(messages_[i]));
        states.push_back(rowStates_[i]);
        badges.push_back(std::move(rowBadges_[i]));
        items.push_back(model_->GetItem(static_cast<int>(i)));
    }
    messages_  = std::move(messages);
    rowStates_ = std::move(states);
    rowBadges_ = std::move(badges);
    programmaticSelection_ = true;
    list_->ResetSelection();
    model_->SetItems(std::move(items));
    // The message being read stays selected, wherever it moved to.
    for (std::size_t i = 0; i < messages_.size(); ++i) {
        if (messages_[i].uid != selectedUid_ || messages_[i].folder != selectedFolder_) continue;
        if (auto sel = list_->GetSelection()) sel->Select(static_cast<int>(i));
        list_->EnsureRowVisible(static_cast<int>(i));
        break;
    }
    programmaticSelection_ = false;
}

void MailView::PreviewAfterPaint(int row, bool markRead) {
    if (row < 0 || row >= static_cast<int>(messages_.size())) return;
    const MessageEnvelope m = messages_[static_cast<std::size_t>(row)];
    // Known at once, so a rebuild before the pane renders keeps this message.
    selectedUid_    = m.uid;
    selectedFolder_ = m.folder;
    const uint64_t token = ++previewToken_;
    auto show = [this, m, token, markRead]() {
        if (token != previewToken_) return;   // another row was chosen meanwhile
        for (std::size_t i = 0; i < messages_.size(); ++i) {
            if (messages_[i].uid != m.uid || messages_[i].folder != m.folder ||
                messages_[i].accountId != m.accountId)
                continue;
            if (readingPane_) SelectRowImpl(static_cast<int>(i), markRead);
            else if (!preview_.Shows(m.accountId, m.folder, m.uid)) preview_.Show(messages_[i]);
            return;
        }
    };
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { show(); return; }
    pendingPreview_ = show;
    // Twice: a task posted from an event handler (a click on an account or a
    // folder) runs before the frame is painted; the one it posts runs after.
    app->PostToUIThread([app, show]() { app->PostToUIThread(show); });
}

void MailView::ShowPendingPreviewNow() {
    if (!pendingPreview_) return;
    // The posted copy finds its token taken when it runs, and does nothing.
    auto show = std::move(pendingPreview_);
    pendingPreview_ = nullptr;
    show();
}

void MailView::InsertMessageRowAt(int row, const MessageEnvelope& m,
                                  const std::set<int64_t>& waitingUids) {
    if (row < 0) row = 0;
    if (row > static_cast<int>(messages_.size())) row = static_cast<int>(messages_.size());
    MultiColumnListItem item; MailRowState st; SenderBadge badge;
    BuildMessageRow(m, waitingUids, item, st, badge);
    if (st.unread) ++shownUnread_;
    messages_.insert(messages_.begin() + row, m);
    rowStates_.insert(rowStates_.begin() + row, st);
    rowBadges_.insert(rowBadges_.begin() + row, badge);
    if (model_) model_->InsertItem(row, item);
}

void MailView::RemoveRowByUid(int64_t uid) {
    for (std::size_t row = 0; row < messages_.size(); ++row) {
        if (messages_[row].uid != uid) continue;
        if (row < rowStates_.size() && rowStates_[row].unread && shownUnread_ > 0) --shownUnread_;
        if (model_) model_->RemoveItem(static_cast<int>(row));
        messages_.erase(messages_.begin() + row);
        if (row < rowStates_.size()) rowStates_.erase(rowStates_.begin() + row);
        if (row < rowBadges_.size()) rowBadges_.erase(rowBadges_.begin() + row);
        security_.erase(uid);
        return;
    }
}

void MailView::RefreshRowText(int row) {
    if (row < 0 || row >= static_cast<int>(messages_.size()) ||
        row >= static_cast<int>(rowStates_.size()))
        return;
    std::string sender = SingleLine(RowSender(messages_[row]));
    std::string state = std::string(rowStates_[row].unread ? "\xE2\x97\x8F " : "")
                      + (rowStates_[row].waiting ? "\xE2\x86\xA9 " : "");
    if (model_)
        model_->SetData(ListIndex{row, 0}, ListDataRole::DisplayRole, state + sender);
}

void MailView::UpdateRowFlags(int row, uint32_t newFlags) {
    if (row < 0 || row >= static_cast<int>(messages_.size()) ||
        row >= static_cast<int>(rowStates_.size()))
        return;
    const bool wasUnread = rowStates_[row].unread;
    const bool nowUnread = (newFlags & Flag_Seen) == 0;
    messages_[row].flags = newFlags;
    if (wasUnread == nowUnread) return;   // only the read glyph/colour depends on flags
    rowStates_[row].unread = nowUnread;
    shownUnread_ += nowUnread ? 1 : -1;
    if (shownUnread_ < 0) shownUnread_ = 0;
    RefreshRowText(row);                  // delegate re-colours from rowStates_ on redraw
}

void MailView::MarkRead(const std::string& accountId, const std::string& folder,
                        int64_t uid) {
    if (accountId != curAccount_ || folder != curFolder_) return;
    for (std::size_t row = 0; row < messages_.size(); ++row) {
        if (messages_[row].uid != uid) continue;
        MarkRowRead(static_cast<int>(row));
        break;
    }
}

void MailView::MarkRowRead(int row) {
    if (row < 0 || row >= static_cast<int>(messages_.size())) return;
    UpdateRowFlags(row, messages_[row].flags | Flag_Seen);   // drop the ●, dim the row
    UpdateListTitle();
}

void MailView::UpdateListTitle() {
    if (!listBox_) return;
    std::string title = FolderTitle(curAccount_, curFolder_, DelimiterOf(curAccount_, curFolder_));
    if (filter_.Active()) title += " \xC2\xB7 " + Describe(filter_);   // "Inbox · Unread"
    if (!searchText_.empty()) title += " \xC2\xB7 \xE2\x80\x9C" + searchText_ + "\xE2\x80\x9D";
    if (criteria_.Active()) title += " \xC2\xB7 " + Tr("filtered");
    if (!messages_.empty()) {
        title += " \xE2\x80\x94 " + TrNC("mail", "{n} message", "{n} messages",
                                          static_cast<long long>(messages_.size()));
        if (shownUnread_ > 0) title += ", " + TrNC("mail", "{n} unread", "{n} unread", shownUnread_);
        // Several selected: how many the menu and the Delete key will take.
        if (const std::size_t selected = SelectedRows().size(); selected > 1)
            title += " \xC2\xB7 " + TrN("{n} selected", "{n} selected", static_cast<long long>(selected));
    }
    else if (filter_.Active() || !searchText_.empty() || criteria_.Active())
        title += " \xE2\x80\x94 " + Tr("no messages");
    // Messages of this folder the server is still deleting.
    if (!deleting_.empty()) {
        long long deleting = 0;
        for (const auto& m : messages_) deleting += IsDeleting(m) ? 1 : 0;
        if (deleting > 0)
            title += " \xC2\xB7 " + TrN("deleting {n}\xE2\x80\xA6", "deleting {n}\xE2\x80\xA6", deleting);
    }
    // The messages' own text is still being read for the search: more may
    // be found yet.
    if (!searchText_.empty() && bodyTextReading_)
        title += " \xC2\xB7 " + Tr("searching the message text\xE2\x80\xA6");
    listBox_->SetTitle(title);
}

MessageFacts MailView::FactsFor(const MessageEnvelope& m,
                                const std::set<int64_t>& waitingUids,
                                int64_t todayStart) const {
    MessageFacts facts;
    facts.unread = (m.flags & Flag_Seen) == 0;
    facts.needsAnswer = waitingUids.count(m.uid) > 0;
    facts.today = m.date >= todayStart;   // as the account bar counts "New today"
    const SenderClass cls = ClassFor(m);
    facts.spam = cls == SenderClass::Spam || cls == SenderClass::Scam;
    if (const SenderBrand* brand = BrandForAddress(m.fromAddr)) facts.brand = brand->category;
    return facts;
}

void MailView::ApplyFilter(std::vector<MessageEnvelope>& messages,
                           const std::set<int64_t>& waitingUids) const {
    const bool searching = !searchText_.empty();
    const bool narrowed  = criteria_.Active();
    if (!filter_.Active() && !searching && !narrowed) return;
    std::vector<MessageEnvelope> kept;
    kept.reserve(messages.size());
    const int64_t todayStart = LocalStore::StartOfToday();
    // Unicode-aware, case-insensitive, like the search field.
    const TextContains contains = [](const std::string& text, const std::string& word) {
        return utf8_find(text, word, 0, false) >= 0;
    };
    for (auto& m : messages) {
        if (filter_.Active() &&
            !FilterMatches(filter_, m, FactsFor(m, waitingUids, todayStart))) continue;
        if (searching && !SearchMatches(m)) continue;
        // The panel's conditions, against the sender and subject as shown.
        if (narrowed && !CriteriaMatch(criteria_, m, DisplayHeader(m.fromName),
                                       DisplayHeader(m.subject), contains)) continue;
        kept.push_back(std::move(m));
    }
    messages = std::move(kept);
}

void MailView::IndexBodyText(const std::vector<MessageEnvelope>& folderMail) {
    // Only for a search, and only what is on this computer: nothing is
    // downloaded for it.
    if (searchText_.empty() || mailDir_.empty()) return;
    if (bodyTextAccount_ != curAccount_ || bodyTextFolder_ != curFolder_) {
        // Another folder: the text kept is the last one's.
        bodyText_.clear();
        bodyTextAsked_.clear();
        bodyTextAccount_ = curAccount_;
        bodyTextFolder_  = curFolder_;
        bodyTextReading_ = false;
        ++bodyTextToken_;   // a reader still at work reports to nobody
    }
    // A draft kept here has no file: its text comes from its database, at once.
    for (const auto& m : folderMail) {
        if (!drafts_ || !IsLocalDraftUid(m.uid) || bodyText_.count(m.uid)) continue;
        SavedDraft draft;
        bool found = false;
        if (drafts_->Load(LocalDraftId(m.uid), draft, found) && found)
            bodyText_[m.uid] = utf8_lower(SearchableText(DraftMessageText(draft)));
    }
    if (bodyTextReading_) return;   // what arrived meanwhile is read after it
    std::vector<MessageEnvelope> todo;
    for (const auto& m : folderMail)
        if (!IsLocalDraftUid(m.uid) && bodyTextAsked_.insert(m.uid).second) todo.push_back(m);
    if (todo.empty()) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) { for (const auto& m : todo) bodyTextAsked_.erase(m.uid); return; }

    bodyTextReading_ = true;
    const uint64_t token = ++bodyTextToken_;
    // Read, decoded and lower-cased off the UI thread - a large folder is
    // thousands of files - and handed over in batches, so the first matches
    // show while the rest is still being read.
    StartWorker([this, app, todo = std::move(todo), token, dir = mailDir_]() {
        using Batch = std::vector<std::pair<int64_t, std::string>>;
        auto batch   = std::make_shared<Batch>();
        auto missing = std::make_shared<std::vector<int64_t>>();
        auto deliver = [this, app, token](std::shared_ptr<Batch> read,
                                          std::shared_ptr<std::vector<int64_t>> absent, bool last) {
            app->PostToUIThread([this, token, read, absent, last]() {
                if (token != bodyTextToken_) return;   // another folder since
                for (auto& [uid, text] : *read) bodyText_[uid] = std::move(text);
                if (last) {
                    bodyTextReading_ = false;
                    // Not downloaded yet: asked for again at the next search.
                    for (int64_t uid : *absent) bodyTextAsked_.erase(uid);
                }
                if (searchText_.empty()) return;
                // More of the folder can be searched: the list again, where
                // it is. Nothing new and nothing left to read: only the
                // title, which said the search was still going.
                if (!read->empty()) FullRebuild(/*markTopRead=*/false, /*keepView=*/true);
                else if (last) UpdateListTitle();
            });
        };
        for (const auto& m : todo) {
            std::string raw;
            if (!ReadBodyFile(CachedBodyPath(dir, m.accountId, m.folder, m.uid), raw) || raw.empty()) {
                missing->push_back(m.uid);
                continue;
            }
            batch->emplace_back(m.uid, utf8_lower(SearchableText(raw)));
            if (batch->size() >= 250) {
                deliver(batch, nullptr, /*last=*/false);
                batch = std::make_shared<Batch>();
            }
        }
        deliver(batch, missing, /*last=*/true);
    });
}

bool MailView::SearchMatches(const MessageEnvelope& m) const {
    // Decoded like the row shows them, so what can be read can be found.
    const std::string name = DisplayHeader(m.fromName);
    const std::string subject = DisplayHeader(m.subject);
    // What the message itself says, when it has been read (IndexBodyText):
    // lower-cased already, as the words' second form is.
    const std::string* body = nullptr;
    if (const auto it = bodyText_.find(m.uid); it != bodyText_.end()) body = &it->second;
    for (const auto& [word, lowered] : searchWords_) {
        // Unicode-aware, case-insensitive (Ü finds ü).
        if (utf8_find(name, word, 0, false) < 0 && utf8_find(m.fromAddr, word, 0, false) < 0 &&
            utf8_find(subject, word, 0, false) < 0 &&
            !(body && body->find(lowered) != std::string::npos))
            return false;
    }
    return true;
}

void MailView::SetFilter(MessageFilter filter) {
    filter_ = std::move(filter);
    FullRebuild(/*markTopRead=*/false);
    ReportFilter();
}

void MailView::RebuildList(bool markTopRead) {
    if (!list_ || !model_) return;
    // Refreshing the folder already on screen (after a sync) reconciles the rows
    // in place — no flicker, selection and scroll kept. A folder/account switch,
    // or a list that was cleared, still does a full clear+build.
    const bool sameView = store_ && !curAccount_.empty()
                       && curAccount_ == loadedAccount_ && curFolder_ == loadedFolder_
                       && !messages_.empty();
    if (sameView) { DiffListFromStore(markTopRead); return; }
    FullRebuild(markTopRead);
}

void MailView::FullRebuild(bool markTopRead, bool keepView) {
    if (!list_ || !model_) return;
    Trace::Stage trace("Message list: rebuild " + curFolder_ + " of " + curAccount_, 0);
    std::optional<Trace::Stage> step;
    // Remember the shown message so a refresh keeps it selected instead of
    // snapping to the newest row (captured before the vectors are cleared).
    const int64_t     keepUid    = selectedUid_;
    const std::string keepFolder = selectedFolder_;
    // The rows on screen are this folder's: the messages selected stay
    // selected, and a refresh nobody asked for leaves the list where it is.
    const bool sameRows = loadedAccount_ == curAccount_ && loadedFolder_ == curFolder_;
    const ListViewState view = sameRows ? CaptureListView() : ListViewState{};
    if (!sameRows) leavingUids_.clear();
    messages_.clear();
    rowStates_.clear();
    rowBadges_.clear();
    security_.clear();
    shownUnread_ = 0;
    programmaticSelection_ = true;
    list_->ResetSelection();
    programmaticSelection_ = false;

    if (!store_ || curAccount_.empty()) {
        model_->Clear();
        preview_.Clear();
        selectedUid_ = -1;
        loadedAccount_.clear();
        loadedFolder_.clear();
        UpdateListTitle();
        if (!readingPane_) ShowListInPlace();
        return;
    }

    // The badge's two inputs that come from the store: whether this folder is
    // the junk mailbox, and the content-scan verdicts of the messages in it.
    step.emplace("Junk folder check and scan verdicts from the store", 0);
    curFolderIsJunk_ = CurrentFolderIsJunk();
    preview_.SetJunkFolder(curFolderIsJunk_);
    store_->ListSecurity(curAccount_, curFolder_, security_);

    step.emplace("Messages from the store", 0);
    store_->ListMessages(curAccount_, curFolder_, 0, messages_);
    AddLocalDrafts(messages_);
    step.emplace("Waiting-for-reply set from the store", 0);
    std::vector<MessageEnvelope> waiting;
    store_->ListNeedsAnswer(curAccount_, waiting);
    std::set<int64_t> waitingUids;
    for (const auto& w : waiting) if (w.folder == curFolder_) waitingUids.insert(w.uid);
    step.emplace("Filter and sort " + std::to_string(messages_.size()) + " message(s)", 0);
    IndexBodyText(messages_);
    ApplyFilter(messages_, waitingUids);
    SortMessages(messages_, sort_, SortText());

    // Every row into the model at once: added one by one, each row made the
    // view work out its geometry and scrollbar again - most of the time a
    // large mailbox took to appear.
    step.emplace("Rows: text, badges, tooltips", 0);
    std::vector<MultiColumnListItem> items;
    items.reserve(messages_.size());
    rowStates_.reserve(messages_.size());
    rowBadges_.reserve(messages_.size());
    for (const auto& m : messages_) {
        MultiColumnListItem item; MailRowState st; SenderBadge badge;
        BuildMessageRow(m, waitingUids, item, st, badge);
        if (st.unread) ++shownUnread_;
        items.push_back(std::move(item));
        rowStates_.push_back(st);
        rowBadges_.push_back(std::move(badge));
    }
    step.emplace("Into the list", 0);
    model_->SetItems(std::move(items));

    UpdateListTitle();
    step.emplace("Selection and scroll position", 0);

    // Default: the list is up; preview the newest message only when the reading
    // pane is on (Gmail mode waits for a click before hiding the list).
    if (!readingPane_) ShowListInPlace();
    if (messages_.empty()) {
        preview_.Clear();
        selectedUid_ = -1;
    } else {
        // Keep the previously-shown message selected across a refresh of the same
        // folder; fall back to the top row on a folder/account switch (where
        // the kept uid belonged to a different folder) or if it was expunged.
        int restore = -1;
        if (keepUid >= 0 && keepFolder == curFolder_)
            for (std::size_t i = 0; i < messages_.size(); ++i)
                if (messages_[i].uid == keepUid) { restore = static_cast<int>(i); break; }
        // The message being read is no longer in the list, and nobody chose
        // another: taken out from here (the next one follows), or a refresh
        // in the background, which opens nothing of its own accord.
        const bool shownGone = restore < 0 && sameRows && keepUid >= 0 &&
                               keepFolder == curFolder_ &&
                               (keepView || leavingUids_.count(keepUid) > 0);
        if (restore < 0 && !shownGone) restore = 0;

        // Selected by code: the selection callback does not show it (nor mark
        // it read); the pane is filled below. The other messages that were
        // selected stay selected; the one being read goes last, so the
        // keyboard goes on from it.
        programmaticSelection_ = true;
        suppressAutoRead_ = true;
        if (auto sel = list_->GetSelection()) {
            bool first = true;
            for (std::size_t i = 0; i < messages_.size() && !view.selectedUids.empty(); ++i) {
                if (static_cast<int>(i) == restore || !view.selectedUids.count(messages_[i].uid))
                    continue;
                sel->Select(static_cast<int>(i), /*addToSelection=*/!first);
                first = false;
            }
            if (restore >= 0) sel->Select(restore, /*addToSelection=*/!first);
        }
        if (keepView) RestoreListScroll(view);
        else if (restore >= 0) list_->EnsureRowVisible(restore);
        suppressAutoRead_ = false;
        programmaticSelection_ = false;
        UpdateListTitle();   // the selection's count
        if (shownGone) {
            ShownMessageGone(view);
        } else {
            // The pane keeps a message it already shows (a search or a filter that
            // left it in the list); anything else is rendered after the list has
            // been painted. A reading-pane folder switch marks the top message
            // read, as reading it (markTopRead); a background rebuild never does.
            const MessageEnvelope& m = messages_[static_cast<std::size_t>(restore)];
            if (!preview_.Shows(m.accountId, m.folder, m.uid)) preview_.Clear();
            PreviewAfterPaint(restore, markTopRead);
        }
    }

    loadedAccount_ = curAccount_;   // what the rows now represent (for the diff path)
    loadedFolder_  = curFolder_;
    step.reset();
    Trace::Line(std::to_string(messages_.size()) + " message(s) in the list, " +
                std::to_string(shownUnread_) + " unread");
}

void MailView::DiffListFromStore(bool /*markTopRead*/) {
    // The store already holds the authoritative post-sync state (SyncMessages
    // upserted new mail, ReconcileFlags removed deleted UIDs and corrected flags).
    // Reconcile the visible rows to it in place, keeping selection and scroll.
    Trace::Stage trace("Message list: update " + curFolder_ + " of " + curAccount_ + " in place", 0);
    std::optional<Trace::Stage> step;
    step.emplace("Messages, scan verdicts and waiting-for-reply set from the store", 0);
    std::vector<MessageEnvelope> fresh;
    store_->ListMessages(curAccount_, curFolder_, 0, fresh);
    // Where the list is scrolled to and what follows the message being read,
    // before any row moves.
    const ListViewState view = CaptureListView();

    // Refresh the badge inputs (scan verdicts + the needs-answer ↩ set) as the
    // full rebuild does. A row listed when only its header had come was given
    // its badge without a verdict: the verdicts before tell which changed.
    const std::map<int64_t, MessageSecurity> before = std::move(security_);
    curFolderIsJunk_ = CurrentFolderIsJunk();
    preview_.SetJunkFolder(curFolderIsJunk_);
    security_.clear();
    store_->ListSecurity(curAccount_, curFolder_, security_);
    AddLocalDrafts(fresh);
    std::vector<MessageEnvelope> waiting;
    store_->ListNeedsAnswer(curAccount_, waiting);
    std::set<int64_t> waitingUids;
    for (const auto& w : waiting) if (w.folder == curFolder_) waitingUids.insert(w.uid);
    step.emplace("Filter and sort " + std::to_string(fresh.size()) + " message(s)", 0);
    IndexBodyText(fresh);
    ApplyFilter(fresh, waitingUids);
    SortMessages(fresh, sort_, SortText());
    step.emplace("Reconcile the rows", 0);

    // Measure the turnover; a near-total change (e.g. a UIDVALIDITY renumber) is
    // cheaper and cleaner as a full rebuild — which is what the user asked for.
    std::unordered_set<int64_t> freshUids, curUids;
    freshUids.reserve(fresh.size());
    curUids.reserve(messages_.size());
    for (const auto& m : fresh)     freshUids.insert(m.uid);
    for (const auto& m : messages_) curUids.insert(m.uid);
    std::size_t removed = 0, added = 0;
    for (const auto& m : messages_) if (!freshUids.count(m.uid)) ++removed;
    for (const auto& m : fresh)     if (!curUids.count(m.uid))   ++added;
    const std::size_t maxN = std::max(messages_.size(), fresh.size());
    if (maxN == 0 || (removed + added) * 2 > maxN) {
        step.reset();
        FullRebuild(false, /*keepView=*/true);
        return;
    }

    // The rows that stay must already be in the fresh order (the walk below
    // inserts around them). A row whose place changed - its badge's kind,
    // when the list is sorted by kind - would be inserted a second time.
    {
        std::vector<int64_t> kept, freshKept;
        for (const auto& m : messages_) if (freshUids.count(m.uid)) kept.push_back(m.uid);
        for (const auto& m : fresh)     if (curUids.count(m.uid))   freshKept.push_back(m.uid);
        if (kept != freshKept) { step.reset(); FullRebuild(false, /*keepView=*/true); return; }
    }

    // The rows that go take their place in the selection with them, and the
    // view reports that: nobody chose the rows that are left, so none of
    // them is opened or marked read for it.
    programmaticSelection_ = true;

    // 1) Drop rows the server no longer lists (snapshot uids first — we mutate).
    std::vector<int64_t> curOrder;
    curOrder.reserve(messages_.size());
    for (const auto& m : messages_) curOrder.push_back(m.uid);
    for (int64_t uid : curOrder) if (!freshUids.count(uid)) RemoveRowByUid(uid);

    // 2) Walk the fresh (sorted) list; the surviving rows are a subsequence of it,
    //    so insert any missing message at the current position and update flags
    //    on the ones that stayed. This reproduces the store's order exactly.
    std::size_t pos = 0;
    for (const auto& f : fresh) {
        if (pos < messages_.size() && messages_[pos].uid == f.uid) {
            if (messages_[pos].flags != f.flags) UpdateRowFlags(static_cast<int>(pos), f.flags);
            // The ↩ needs-an-answer glyph can change without a flag change
            // (the user's own "needs an answer" choice).
            const bool waiting = waitingUids.count(f.uid) > 0;
            if (pos < rowStates_.size() && rowStates_[pos].waiting != waiting) {
                rowStates_[pos].waiting = waiting;
                RefreshRowText(static_cast<int>(pos));
            }
            // The badge, once the sync has scanned a body already listed.
            const auto was = before.find(f.uid);
            const auto is  = security_.find(f.uid);
            const MessageSecurity none;
            const MessageSecurity& now = is == security_.end() ? none : is->second;
            if (!now.SameVerdict(was == before.end() ? none : was->second)) ApplyRowSecurity(pos, now);
            // The paperclip, once the sync has counted a body already listed.
            int attachments = 0;
            if (auto it = security_.find(f.uid); it != security_.end() && it->second.attachments > 0)
                attachments = it->second.attachments;
            if (pos < rowStates_.size() && rowStates_[pos].attachments != attachments) {
                rowStates_[pos].attachments = attachments;
                RefreshRowText(static_cast<int>(pos));   // notifies the view: the row redraws
            }
            ++pos;
        } else {
            InsertMessageRowAt(static_cast<int>(pos), f, waitingUids);
            ++pos;
        }
    }

    programmaticSelection_ = false;
    UpdateListTitle();

    // The list stays where the reader scrolled it: the rows in view before
    // are in view now, whatever arrived or went above them. It is not
    // brought back to the selected message - that pulled the list away from
    // what was being looked at on every mail check. The selection itself
    // needs nothing: the view moves it with its rows as they are inserted
    // and removed (IListSelection::ShiftRows), several rows as well as one.
    RestoreListScroll(view);
    if (selectedUid_ >= 0 && selectedFolder_ == curFolder_) {
        int selRow = -1;
        for (std::size_t i = 0; i < messages_.size(); ++i)
            if (messages_[i].uid == selectedUid_) { selRow = static_cast<int>(i); break; }
        // The same message, at its new row: the pane already shows it, so it
        // is not rendered again. Its body may have come with this sync.
        if (selRow >= 0) preview_.BodyArrived(messages_[static_cast<std::size_t>(selRow)]);
        else ShownMessageGone(view);
    }
    // What was to leave and is still here waits for its own refresh; what
    // left is done with.
    for (auto it = leavingUids_.begin(); it != leavingUids_.end();)
        it = freshUids.count(*it) ? std::next(it) : leavingUids_.erase(it);
}

void MailView::AppendMessages(const std::string& accountId,
                              const std::vector<MessageEnvelope>& batch) {
    if (!list_ || !model_ || batch.empty() || accountId != curAccount_) return;

    // Needs-answer glyphs (↩) are filled in by the final refresh; freshly arrived
    // mail is essentially never already awaiting a reply, so stream with an empty
    // set to keep the per-row cost off the store. Only rows for the folder on
    // screen belong in this list (each envelope carries its folder). Each one
    // goes in at its place in the list's order, so the list stays ordered as
    // mail streams in (rather than appending and re-sorting at the end).
    static const std::set<int64_t> kNoWaiting;
    const ListViewState view = CaptureListView();
    bool added = false;
    for (const auto& m : batch) {
        if (m.folder != curFolder_) continue;
        bool dup = false;
        for (const auto& e : messages_) if (e.uid == m.uid) { dup = true; break; }
        if (dup) continue;
        InsertMessageRowAt(SortedInsertPos(m), m, kNoWaiting);
        added = true;
    }
    if (!added) return;
    UpdateListTitle();   // model InsertItem already requested the redraw
    // Mail streaming in above the rows in view does not push them down.
    RestoreListScroll(view);
}

void MailView::PrefetchSoon() {
    const uint64_t token = ++prefetchToken_;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    app->StartTimer(kPrefetchDelayMs, /*periodic=*/false, [this, token](TimerId) {
        if (token == prefetchToken_) PrefetchAround();
    });
}

std::vector<MessageEnvelope> MailView::MessagesAround() const {
    std::vector<MessageEnvelope> around;
    const int count = static_cast<int>(messages_.size());
    for (int row = 0; row < count; ++row) {
        const MessageEnvelope& m = messages_[static_cast<std::size_t>(row)];
        if (m.uid != selectedUid_ || m.folder != selectedFolder_) continue;
        for (int neighbour : PrefetchRows(row, count))
            around.push_back(messages_[static_cast<std::size_t>(neighbour)]);
        break;
    }
    return around;
}

void MailView::PrefetchAround() {
    std::vector<MessageEnvelope> missing = preview_.Prefetch(MessagesAround());
    if (onPrefetchBodies) onPrefetchBodies(std::move(missing));
}

void MailView::BodyArrived(const MessageEnvelope& env) {
    preview_.BodyArrived(env);
    // One of those asked for by PrefetchAround: ready to be shown, too.
    preview_.Prefetch(MessagesAround());
}

void MailView::SelectRow(int row) {
    // A genuine click / arrow-key selection marks the message read; a
    // programmatic selection during RebuildList sets suppressAutoRead_ so only
    // the reading-pane auto-preview (via SelectRowImpl) decides for itself.
    SelectRowImpl(row, /*markRead=*/!suppressAutoRead_);
}

void MailView::SelectRowImpl(int row, bool markRead) {
    if (row < 0 || row >= static_cast<int>(messages_.size())) return;
    // Reading pane: pin the list pane to its current width before the preview
    // rebuilds its body, so the weight-based divider does not drift on the
    // relayout that follows. A manual splitter drag updates the fixed size — so
    // the divider only moves when the user drags it. (Width is 0 before the
    // first layout; skip until then.)
    if (readingPane_ && innerSplit_ && innerSplit_->PaneCount() >= 1) {
        if (auto pane = innerSplit_->GetPane(0)) {
            int listW = static_cast<int>(pane->GetWidth());
            if (listW > 0) innerSplit_->SetPaneFixedSize(0, listW);
        }
    }
    const MessageEnvelope& m = messages_[static_cast<std::size_t>(row)];
    // After an account switch always in the timing trace, step by step; a
    // click on a message only when it was slow.
    Trace::Stage trace("Reading pane: message " + std::to_string(m.uid) + " of " + m.folder,
                       traceNextPreview_ ? 0 : 50);
    traceNextPreview_ = false;
    // Remember what is shown so a rebuild after a sync can restore this selection
    // (by uid within the same folder) rather than snapping back to the newest row.
    selectedUid_    = m.uid;
    selectedFolder_ = m.folder;
    ++previewToken_;   // a preview still waiting for the paint is out of date
    // A click both changes the selection and reports the click: the message
    // is rendered once. Again only when its body was missing (a retry).
    if (!preview_.Shows(m.accountId, m.folder, m.uid) || preview_.BodyMissing())
        preview_.Show(m);
    if (!readingPane_) OpenMessageInPlace();
    PrefetchSoon();
    // Opening an unread message reads it: hand the app the envelope so it can
    // set \Seen locally and on the server. MarkRowRead (driven back through
    // MarkRead) then updates this very row, so re-selecting it won't re-fire.
    if (markRead && onMarkRead && (m.flags & Flag_Seen) == 0) onMarkRead(m);
}

} // namespace UltraMail
