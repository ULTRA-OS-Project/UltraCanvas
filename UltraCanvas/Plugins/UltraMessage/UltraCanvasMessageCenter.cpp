// UltraCanvas/Plugins/UltraMessage/UltraCanvasMessageCenter.cpp
// See include/Plugins/UltraMessage/UltraCanvasMessageCenter.h.
// Version: 0.4.2 - the messengers: names are in the order of the interface's language, accents with their letter
// Version: 0.4.1 - the detail as a mail; Open without an action brings the application in front;
//                  the real unread count; icons on the buttons and the row menu
// Version: 0.4.0 - a run of messages from one sender: the first row with the icon and the
//                  name, the rest their text only; the list keeps its scroll place when the
//                  rows are rebuilt; Delete and the right-click menu (Delete, Delete all from
//                  this sender); the application's icon by its id when the message names none
// Version: 0.3.0 - the row's application icon; the tree shows the chosen section only and groups
//                  the chats by messenger; the tree takes the list's scrollbar; rows dismissed
//                  elsewhere may stay (SetKeepRowsDismissedElsewhere); the tree keeps its place
// Version: 0.2.0 - FromTheme / ApplyTheme; the texts through Tr
// Version: 0.1.1 - a NoJournal notice is not a row: the feed lists what the journal holds
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "Plugins/UltraMessage/UltraCanvasMessageCenter.h"
#include "UltraMessage/UltraMessageUltraCanvas.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopEntry.h"   // FindDesktopIconFile: an icon-theme name's file
#include "UltraCanvasDesktopShell.h"   // FindApplicationIcon: the icon of a notification's application
#include "UltraCanvasImage.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <set>

namespace UltraCanvas {

namespace {

// The sections' names in the person's language, in MessageCenterSection order.
std::string SectionName(int section) {
    switch (section) {
        case 1: return Tr("Chats");
        case 2: return Tr("Mail");
        case 3: return Tr("System");
        default: return Tr("All");
    }
}

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool ContainsNoCase(const std::string& haystack, const std::string& needleLower) {
    return needleLower.empty() || Lower(haystack).find(needleLower) != std::string::npos;
}

std::string FirstLine(const std::string& text) {
    const size_t nl = text.find('\n');
    return nl == std::string::npos ? text : text.substr(0, nl);
}

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string Str(const UltraCanvas::JSONValue& body, const char* key) {
    const JSONValue* v = body.IsObject() ? body.Find(key) : nullptr;
    return v && v->IsString() ? v->GetString() : std::string();
}

// A service's name to show when nothing better is known: "telegram" ->
// "Telegram".
std::string TitleCase(std::string text) {
    if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    return text;
}

int HexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// The image file a notification's icon names: a path as it stands, a
// file:// URI decoded, an icon-theme name looked up ("" when none).
std::string IconFileFor(const std::string& icon, int size) {
    if (icon.empty()) return std::string();
    std::string path = icon;
    if (path.rfind("file://", 0) == 0) {
        std::string decoded;
        for (size_t i = 7; i < path.size(); ++i) {
            if (path[i] == '%' && i + 2 < path.size() && HexValue(path[i + 1]) >= 0 && HexValue(path[i + 2]) >= 0) {
                decoded += static_cast<char>(HexValue(path[i + 1]) * 16 + HexValue(path[i + 2]));
                i += 2;
            } else {
                decoded += path[i];
            }
        }
        if (decoded.rfind("localhost/", 0) == 0) decoded = decoded.substr(9);
        // file:///C:/... names a Windows drive.
        if (decoded.size() > 3 && decoded[0] == '/' && decoded[2] == ':') decoded = decoded.substr(1);
        return decoded;
    }
    return FindDesktopIconFile(path, size);
}

// A child that fills its host (the mail view's arrangement).
void FillWith(const std::shared_ptr<UltraCanvasContainer>& host,
              const std::shared_ptr<UltraCanvasUIElement>& child) {
    host->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    host->AddChild(child);
    child->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

// A fixed-size gap in a flex row.
std::shared_ptr<UltraCanvasContainer> Spacer(const std::string& id, float width) {
    auto s = CreateContainer(id, 0, 0, width, 1);
    s->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    return s;
}

void FixedInRow(const std::shared_ptr<UltraCanvasUIElement>& element) {
    element->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

} // namespace

// ---------------------------------------------------------------------------
// The list's model and delegate
// ---------------------------------------------------------------------------

class UltraCanvasMessageCenter::RowModel : public UltraCanvasMultiColumnListModel {
public:
    using UltraCanvasMultiColumnListModel::UltraCanvasMultiColumnListModel;
};

// Paints a feed row: the unread mark, then two lines (who, and what) and the
// time. Content painting inside a ListView delegate is the view's licence;
// every control around the list is a real element.
class UltraCanvasMessageCenter::RowDelegate : public IItemDelegate {
public:
    const std::vector<MessageCenterEntry>* entries = nullptr;
    const std::vector<int>* visible = nullptr;
    const std::vector<char>* continuation = nullptr;
    MessageCenterStyle style;

    // A row that continues the sender of the row above: its text only.
    bool Continues(int row) const {
        return continuation && row >= 0 && row < static_cast<int>(continuation->size()) && (*continuation)[row];
    }
    int ShortRowHeight() const {
        return std::max(24, static_cast<int>(style.fontSize) + 14);
    }
    int64_t nowMs = 0;                              // "now" for the times, set with the rows
    std::map<std::string, std::string> iconFiles;   // MessageCenterEntry::icon -> its file ("" = none)
    std::map<std::string, std::string> appIcons;    // MessageCenterEntry::appId -> its file ("" = none)

    const std::string& IconFile(const std::string& icon, int size) {
        auto known = iconFiles.find(icon);
        if (known == iconFiles.end()) known = iconFiles.emplace(icon, IconFileFor(icon, size)).first;
        return known->second;
    }
    // The application's own icon, when the message names none that can be
    // read: a notification recorded before it carried one, or by a listener
    // that found none (Telegram Desktop gives Windows no logo).
    const std::string& AppIconFile(const std::string& appId, int size) {
        auto known = appIcons.find(appId);
        if (known == appIcons.end())
            known = appIcons.emplace(appId, UltraCanvasDesktopShell::FindApplicationIcon(appId, std::max(size, 32))).first;
        return known->second;
    }

    const MessageCenterEntry* EntryAt(int row) const {
        if (!entries || !visible || row < 0 || row >= static_cast<int>(visible->size())) return nullptr;
        const int index = (*visible)[row];
        if (index < 0 || index >= static_cast<int>(entries->size())) return nullptr;
        return &(*entries)[index];
    }

    // One row across the list's whole width, as a mail list lays it out:
    // the unread dot, the application's icon, the sender with the time at
    // the right on the first line, the message under it. However narrow the
    // list, the time stays in view and nothing scrolls sideways.
    void RenderItem(IRenderContext* ctx, const IListModel* model, int row, int /*column*/,
                    const ListItemStyleOption& option) override {
        if (!ctx || !model) return;
        const MessageCenterEntry* entry = EntryAt(row);
        if (!entry) return;
        const double x = option.rect.x;
        const double w = option.rect.width;
        const double y = option.rect.y;
        const double h = option.rect.height;
        const double dotW = 18, iconW = 38, pad = 6, right = 10;
        ctx->SetTextWrap(TextWrap::WrapNone);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);

        if (entry->unread) {
            ctx->SetFillPaint(entry->urgent ? style.urgentMark : style.unreadMark);
            ctx->FillCircle(Point2Dd(x + dotW / 2.0 + 2, y + (Continues(row) ? h / 2.0 : h / 2.0)), 4.0);
        }
        if (!Continues(row)) DrawIcon(ctx, *entry, Rect2Dd(x + dotW, y, iconW, h));   // once, above the run

        // The time, right-aligned on the first line; the text runs up to it.
        const std::string time = UltraCanvasMessageCenter::FormatTime(entry->timeMs, nowMs);
        ctx->SetFontSize(style.fontSize - 1);
        ctx->SetFontWeight(FontWeight::Normal);
        const double timeW = time.empty() ? 0.0 : std::ceil(ctx->GetTextLineWidth(time)) + 8;
        const double textX = x + dotW + iconW + pad;
        const double textW = std::max(0.0, x + w - right - textX);

        if (Continues(row)) {
            // The sender is named on the row above: the message alone, as
            // the second line of that row reads.
            ctx->SetTextAlignment(TextAlignment::Right);
            ctx->SetTextPaint(style.textSecondary);
            ctx->DrawTextInRect(time, Rect2Dd(x + w - right - timeW, y, timeW, h));
            ctx->SetTextAlignment(TextAlignment::Left);
            ctx->SetFontSize(style.fontSize);
            ctx->SetTextPaint(entry->unread ? style.textPrimary : style.textSecondary);
            ctx->DrawTextInRect(entry->snippet.empty() ? entry->title : entry->snippet,
                                Rect2Dd(textX, y, std::max(0.0, textW - timeW), h));
            return;
        }
        const double half = h / 2.0;
        ctx->SetTextAlignment(TextAlignment::Right);
        ctx->SetTextPaint(style.textSecondary);
        ctx->DrawTextInRect(time, Rect2Dd(x + w - right - timeW, y + 2, timeW, half));
        ctx->SetTextAlignment(TextAlignment::Left);
        ctx->SetFontSize(style.fontSize + 1);
        ctx->SetFontWeight(entry->unread ? FontWeight::Bold : FontWeight::Normal);
        ctx->SetTextPaint(style.textPrimary);
        ctx->DrawTextInRect(entry->title, Rect2Dd(textX, y + 2, std::max(0.0, textW - timeW), half));
        ctx->SetFontSize(style.fontSize);
        ctx->SetFontWeight(FontWeight::Normal);
        ctx->SetTextPaint(entry->unread ? style.textPrimary : style.textSecondary);
        ctx->DrawTextInRect(entry->snippet, Rect2Dd(textX, y + half - 2, textW, half));
    }

    void DrawIcon(IRenderContext* ctx, const MessageCenterEntry& entry, const Rect2Dd& area) {
        const double side = std::min(28.0, std::min(area.width, area.height) - 8.0);
        const Rect2Dd box(area.x + (area.width - side) / 2.0, area.y + (area.height - side) / 2.0, side, side);
        const std::string& file = IconFile(entry.icon, static_cast<int>(side));
        std::shared_ptr<UCImage> image = file.empty() ? nullptr : UCImage::Get(file);
        if (!image && !entry.appId.empty()) {
            const std::string& appFile = AppIconFile(entry.appId, static_cast<int>(side));
            if (!appFile.empty()) image = UCImage::Get(appFile);
        }
        if (image) {
            ctx->DrawImage(*image, box, ImageFitMode::Contain);
            return;
        }
        // No icon to show: the application's initial on a soft disc.
        const std::string& name = !entry.serviceTitle.empty() ? entry.serviceTitle : entry.sourceTitle;
        ctx->SetFillPaint(style.rowSelected);
        ctx->FillCircle(Point2Dd(box.x + side / 2.0, box.y + side / 2.0), side / 2.0);
        std::string initial;
        if (!name.empty()) {
            // one UTF-8 character
            size_t len = 1;
            const unsigned char lead = static_cast<unsigned char>(name[0]);
            if (lead >= 0xF0) len = 4; else if (lead >= 0xE0) len = 3; else if (lead >= 0xC0) len = 2;
            initial = name.substr(0, std::min(len, name.size()));
            if (len == 1) initial[0] = static_cast<char>(std::toupper(lead));
        }
        ctx->SetFontSize(style.fontSize + 2);
        ctx->SetFontWeight(FontWeight::Bold);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextPaint(style.textPrimary);
        ctx->DrawTextInRect(initial, box);
    }

    int GetRowHeight(const IListModel*, int row) const override {
        return Continues(row) ? ShortRowHeight() : style.rowHeight;
    }
};

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

UltraCanvasMessageCenter::UltraCanvasMessageCenter(const std::string& identifier, float x, float y,
                                                   float w, float h)
    : UltraCanvasContainer(identifier, x, y, w, h) {
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    BuildHeader();
    BuildFilters();
    BuildBody();
    BuildFooter();
    ApplyStyle();
    ApplyThemeIfFollowing();
    RebuildSources();
    RebuildVisible();
    ShowDetail(nullptr);
    SetConnectionState(false, Tr("Not connected"), "");
}

UltraCanvasMessageCenter::~UltraCanvasMessageCenter() {
    Disconnect();
}

void UltraCanvasMessageCenter::BuildHeader() {
    const std::string id = GetIdentifier();
    header_ = CreateContainer(id + ".header", 0, 0, 0, 0);
    header_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header_->SetPadding(4, 6);

    // As wide as its captions and their counts need (-1: the measured width)
    sections_ = CreateSegmentedControl(id + ".sections", 0, 0, -1, static_cast<float>(style_.controlHeight));
    for (int section = 0; section <= 3; ++section) sections_->AddSegment(SectionName(section));
    sections_->SetSelectedIndex(0);
    sections_->onSegmentSelected = [this](int index) {
        if (index >= 0 && index <= 3) SetSection(static_cast<MessageCenterSection>(index));
    };
    FixedInRow(sections_);
    header_->AddChild(sections_);

    auto stretch = CreateContainer(id + ".gap2", 0, 0, 0, 1);
    stretch->layoutItem.SetFlexGrow(1);
    header_->AddChild(stretch);

    search_ = CreateTextInput(id + ".search", 0, 0, 220, style_.controlHeight);
    search_->SetPlaceholder(Tr("Search messages"));
    search_->SetLeadingIcon(NormalizePath(GetResourcesDir() + "media/icons/menu/search.svg"), 14);
    search_->onTextChanged = [this](const std::string& text) { SetSearchText(text); };
    FixedInRow(search_);
    header_->AddChild(search_);

    header_->AddChild(Spacer(id + ".gap3", 6));
    refreshButton_ = CreateButton(id + ".refresh", 0, 0, 84, static_cast<float>(style_.controlHeight), Tr("Refresh"));
    refreshButton_->onClick = [this]() { Refresh(); };
    SetButtonIcon(refreshButton_, IconFile(MessageCenterIcon::Refresh));
    FixedInRow(refreshButton_);
    header_->AddChild(refreshButton_);

    AddChild(header_);
    header_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

void UltraCanvasMessageCenter::BuildFilters() {
    const std::string id = GetIdentifier();
    filters_ = CreateContainer(id + ".filters", 0, 0, 0, 0);
    filters_->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    filters_->SetPadding(2, 6);

    unreadChip_ = CreateFilterChip(id + ".chip.unread", 0, 0, Tr("Unread"), false);
    unreadChip_->SetVariant(ChipVariant::Outlined);
    unreadChip_->onSelectedChanged = [this](bool selected) { SetUnreadOnly(selected); };
    FixedInRow(unreadChip_);
    filters_->AddChild(unreadChip_);

    AddChild(filters_);
    filters_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

void UltraCanvasMessageCenter::BuildBody() {
    const std::string id = GetIdentifier();
    split_ = std::make_shared<UltraCanvasSplitPane>(id + ".split", 0, 0, 0, 0, SplitOrientation::Horizontal);
    sourcesPane_ = split_->AddPane(1.0);
    listPane_ = split_->AddPane(2.4);
    detailPane_ = split_->AddPane(1.6);
    split_->SetPaneMinSize(0, style_.sourcesMinWidth);
    split_->SetPaneMinSize(1, style_.listMinWidth);
    split_->SetPaneMinSize(2, style_.detailMinWidth);

    // Sources: All, then the conversations, mail accounts and applications.
    sources_ = std::make_shared<UltraCanvasTreeView>(id + ".sources", 0, 0, 0, 0);
    sources_->SetRootVisible(false);
    sources_->SetShowExpandButtons(true);
    sources_->SetShowRootLines(false);
    sources_->SetRowHeight(22);
    sources_->SetIndentSize(14);
    sources_->SetSelectionMode(TreeSelectionMode::Single);
    sources_->onNodeSelected = [this](TreeNode* node) {
        if (suppressTreeCallback_ || !node) return;
        // The tree is rebuilt by what follows: nothing of `node` is used
        // after this copy.
        const std::string nodeId = node->data.nodeId;
        if (nodeId == "all") {
            sourceKey_.clear();
            sourceService_.clear();
            SetSection(MessageCenterSection::All);
        } else if (nodeId.rfind("sec:", 0) == 0) {
            sourceKey_.clear();
            sourceService_.clear();
            SetSection(static_cast<MessageCenterSection>(std::atoi(nodeId.c_str() + 4)));
        } else if (nodeId.rfind("svc:", 0) == 0) {
            const size_t colon = nodeId.find(':', 4);
            if (colon == std::string::npos) return;
            const int section = std::atoi(nodeId.substr(4, colon - 4).c_str());
            section_ = static_cast<MessageCenterSection>(section);
            if (sections_ && sections_->GetSelectedIndex() != section) sections_->SetSelectedIndex(section);
            sourceKey_.clear();
            SetSourceService(nodeId.substr(colon + 1));
        } else if (nodeId.rfind("src:", 0) == 0) {
            const size_t colon = nodeId.find(':', 4);
            if (colon == std::string::npos) return;
            const int section = std::atoi(nodeId.substr(4, colon - 4).c_str());
            section_ = static_cast<MessageCenterSection>(section);
            if (sections_ && sections_->GetSelectedIndex() != section) sections_->SetSelectedIndex(section);
            sourceService_.clear();
            sourceKey_ = nodeId.substr(colon + 1);
            RebuildSources();
            RebuildVisible();
        }
    };
    FillWith(sourcesPane_, sources_);

    // The feed rows.
    model_ = std::make_shared<RowModel>();
    // One column: the delegate lays the row out across the list's width
    // (several fixed columns ran wider than a narrow list, which then cut
    // the time off and scrolled sideways).
    model_->SetColumns({ListColumnDef("Message", 300, TextAlignment::Left)});
    list_ = std::make_shared<UltraCanvasListView>(id + ".list", 0, 0, 0, 0);
    list_->SetModel(model_);
    list_->SetSelection(std::make_shared<UltraCanvasSingleSelection>());
    delegate_ = std::make_shared<RowDelegate>();
    delegate_->entries = &entries_;
    delegate_->visible = &visible_;
    delegate_->continuation = &continuation_;
    list_->SetDelegate(delegate_);
    list_->onSelectionChanged = [this](const std::vector<int>& rows) {
        if (!rows.empty()) SelectVisibleRow(rows.front());
    };
    list_->onItemClicked = [this](int row) { SelectVisibleRow(row); };
    list_->onItemDoubleClicked = [this](int) { if (!selectedId_.empty()) Open(selectedId_); };
    list_->onItemActivated = [this](int) { if (!selectedId_.empty()) Open(selectedId_); };
    // Delete removes the selected row, as in a mail list.
    list_->onKeyDown = [this](const UCEvent& event) {
        if (event.type != UCEventType::KeyDown || event.virtualKey != UCKeys::Delete) return false;
        if (selectedId_.empty()) return false;
        DismissEntries({selectedId_});
        return true;
    };
    list_->onContextMenu = [this](int row, const UCEvent& event) { ShowRowMenu(row, event); };
    FillWith(listPane_, list_);

    BuildDetail();
    FillWith(detailPane_, detail_);

    AddChild(split_);
    split_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

// A quiet footer, as a Mac window has one: how many messages and how many
// unread on the left; on the right a dot and one word for the bus - green
// when connected, the reason in red when not - with the details in its
// tooltip.
void UltraCanvasMessageCenter::BuildFooter() {
    const std::string id = GetIdentifier();
    footer_ = CreateContainer(id + ".footer", 0, 0, 0, 0);
    footer_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Center).SetFlexGap(6);
    footer_->SetPadding(5, 12, 5, 12);
    AddChild(footer_);
    footer_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    countLabel_ = CreateLabel(id + ".count", "");
    countLabel_->SetFontSize(style_.fontSize - 1);
    footer_->AddChild(countLabel_);
    countLabel_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);

    connectionDot_ = CreateContainer(id + ".connection.dot", 0, 0, 8, 8);
    connectionDot_->SetBorderRadius(4.0f);
    FixedInRow(connectionDot_);
    footer_->AddChild(connectionDot_);

    status_ = CreateLabel(id + ".status", "");
    status_->SetFontSize(style_.fontSize - 1);
    footer_->AddChild(status_);
    status_->layoutItem.SetFlexGrow(0).SetFlexShrink(1);
}

void UltraCanvasMessageCenter::UpdateCount() {
    if (!countLabel_) return;
    const long long shown = static_cast<long long>(visible_.size());
    const int unread = GetUnreadCount();
    std::string text = TrN("{n} message", "{n} messages", shown);
    if (unread > 0) text += " \xC2\xB7 " + TrN("{n} unread", "{n} unread", unread);
    countLabel_->SetText(text);
}

// The bus in one word, the details in the tooltip; trouble in red.
void UltraCanvasMessageCenter::SetConnectionState(bool connected, const std::string& text, const std::string& details) {
    connected_ = connected;
    if (status_) {
        status_->SetText(text);
        status_->SetTooltip(details);
        status_->SetTextColor(connected ? style_.textSecondary : UltraCanvasTheme::Current().roles.danger);
    }
    if (connectionDot_) {
        connectionDot_->SetBackgroundColor(connected ? Color(52, 199, 89, 255) : UltraCanvasTheme::Current().roles.danger);
        connectionDot_->SetTooltip(details);
    }
}

void UltraCanvasMessageCenter::BuildDetail() {
    const std::string id = GetIdentifier();
    detail_ = CreateContainer(id + ".detail", 0, 0, 0, 0);
    detail_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    detail_->SetPadding(12, 14);

    // Read as a mail is: the heading, wrapped whole; who, where and when;
    // then the text on a white page of its own.
    // The heading, and beside it the message's actions as a Mac mail's
    // header has them: icon buttons of one size, named in their tooltips.
    detailHead_ = CreateContainer(id + ".detail.head", 0, 0, 0, 0);
    detailHead_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Start).SetFlexGap(2);
    detail_->AddChild(detailHead_);
    detailHead_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    detailTitle_ = CreateLabel(id + ".detail.title", "");
    detailTitle_->SetFontSize(style_.titleFontSize);
    detailTitle_->SetFontWeight(FontWeight::Bold);
    detailTitle_->SetWrap(TextWrap::WrapWord);
    detailTitle_->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    detailTitle_->SetMargin(4, 10, 0, 0);
    detailHead_->AddChild(detailTitle_);
    detailTitle_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    openButton_ = MakeIconButton(id + ".open", MessageCenterIcon::Open, Tr("Open"));
    openButton_->onClick = [this]() { if (!selectedId_.empty()) Open(selectedId_); };
    readButton_ = MakeIconButton(id + ".read", MessageCenterIcon::MarkUnread, Tr("Mark unread"));
    readButton_->onClick = [this]() {
        const MessageCenterEntry* entry = GetSelectedEntry();
        if (entry) MarkRead(entry->message.envelope.id, entry->unread);
    };
    dismissButton_ = MakeIconButton(id + ".dismiss", MessageCenterIcon::Delete, DismissText());
    dismissButton_->onClick = [this]() { if (!selectedId_.empty()) Dismiss(selectedId_); };
    for (auto& button : {openButton_, readButton_, dismissButton_}) detailHead_->AddChild(button);

    detailMeta_ = CreateLabel(id + ".detail.meta", "");
    detailMeta_->SetFontSize(style_.fontSize - 1);
    detailMeta_->SetWrap(TextWrap::WrapWord);
    detailMeta_->SetAlignment(TextAlignment::Left, VerticalAlignment::Top);
    detailMeta_->SetMargin(4, 0, 10, 0);
    detail_->AddChild(detailMeta_);
    detailMeta_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // Display only: selectable and scrolled with the wheel, no caret, and the
    // list keeps the arrow keys.
    detailBody_ = std::make_shared<UltraCanvasTextArea>(id + ".detail.body", 0, 0, 0, 0);
    detailBody_->SetDisplayOnly(true);
    detailBody_->SetWordWrap(true);
    detailBody_->SetHighlightCurrentLine(false);
    detailBody_->SetShowLineNumbers(false);
    detailBody_->SetPlaceholder(Tr("This message has no further text."));
    detail_->AddChild(detailBody_);
    detailBody_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // The notification's own buttons, when it has any, under its text.
    detailButtons_ = CreateContainer(id + ".detail.buttons", 0, 0, 0, 0);
    detailButtons_->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Center).SetFlexGap(8);
    detailButtons_->SetMargin(10, 0, 0, 0);
    detail_->AddChild(detailButtons_);
    detailButtons_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
}

std::string UltraCanvasMessageCenter::IconFile(MessageCenterIcon icon) {
    const char* file = "";
    switch (icon) {
        case MessageCenterIcon::Open:       file = "menu/open-with.svg"; break;
        case MessageCenterIcon::MarkRead:   file = "ultramail/check.svg"; break;
        case MessageCenterIcon::MarkUnread: file = "ultramail/envelope.svg"; break;
        case MessageCenterIcon::Delete:     file = "ultramail/trash.svg"; break;
        case MessageCenterIcon::DeleteAll:  file = "menu/delete-permanently.svg"; break;
        case MessageCenterIcon::Refresh:    file = "menu/refresh.svg"; break;
    }
    return NormalizePath(GetResourcesDir() + "media/icons/" + file);
}

// A borderless square button with a line icon, its name in the tooltip.
std::shared_ptr<UltraCanvasButton> UltraCanvasMessageCenter::MakeIconButton(const std::string& id, MessageCenterIcon icon,
                                                                            const std::string& name) {
    auto button = CreateButton(id, 0, 0, 30, 28, "");
    button->SetGrowToFitText(false);
    button->SetThemeVariant(ButtonVariant::Ghost);
    button->SetIcon(IconFile(icon));
    button->SetIconPosition(ButtonIconPosition::Center);
    button->SetIconSize(17, 17);
    button->SetUseIconAsMask(true);
    button->SetCornerRadius(6.0f);
    button->SetTooltip(name);
    FixedInRow(button);
    return button;
}

// A line icon in the button's text colour, before its text.
void UltraCanvasMessageCenter::SetButtonIcon(const std::shared_ptr<UltraCanvasButton>& button, const std::string& icon) {
    if (!button) return;
    button->SetIcon(icon);
    button->SetIconPosition(ButtonIconPosition::Left);
    button->SetIconSize(14, 14);
    button->SetIconSpacing(6);
    button->SetUseIconAsMask(true);
}

std::string UltraCanvasMessageCenter::DismissText() const {
    return keepDismissedElsewhere_ ? Tr("Delete") : Tr("Dismiss");
}

void UltraCanvasMessageCenter::SetKeepRowsDismissedElsewhere(bool keep) {
    keepDismissedElsewhere_ = keep;
    if (dismissButton_) dismissButton_->SetTooltip(DismissText());
}

void UltraCanvasMessageCenter::ClearNote() {
    if (!noteShown_) return;
    noteShown_ = false;
    if (countLabel_) countLabel_->SetTextColor(style_.textSecondary);
}

void UltraCanvasMessageCenter::SetStyle(const MessageCenterStyle& style) {
    StyleSetByHand();
    style_ = style;
    ApplyStyle();
    RebuildVisible();
}

MessageCenterStyle MessageCenterStyle::FromTheme(const UltraCanvasTheme& theme, const MessageCenterStyle& base) {
    MessageCenterStyle s = base;
    const ThemeRoles& r = theme.roles;
    s.background = r.panel;
    s.sidebar = r.well;
    s.rowSelected = r.accentSoft;
    s.rowHover = r.hover;
    s.textPrimary = r.ink;
    s.textSecondary = r.inkMuted;
    s.unreadMark = r.accent;
    s.urgentMark = r.danger;
    return s;
}

void UltraCanvasMessageCenter::ApplyTheme(const UltraCanvasTheme& theme) {
    UltraCanvasContainer::ApplyTheme(theme);
    style_ = MessageCenterStyle::FromTheme(theme, style_);
    ApplyStyle();
}

// The parts coloured from the style are the element's: they stop following
// the theme on their own (which would undo the style's colours in whatever
// order the theme change reaches them), and take the theme's other parts -
// scrollbars, borders, the +/- boxes - from here.
void UltraCanvasMessageCenter::ApplyStyle() {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    if (list_) {
        ListViewStyle st = ListViewStyle::FromTheme(theme, list_->GetStyle());
        st.backgroundColor = style_.background;
        st.showHeader = false;
        st.rowHeight = style_.rowHeight;
        st.showGridLines = false;
        st.selectionBackgroundColor = style_.rowSelected;
        st.hoverBackgroundColor = style_.rowHover;
        list_->SetStyle(st);   // stops its own following
        list_->SetBordersColor(theme.roles.lineStrong);
    }
    // The sources' scrollbar is the list's: thin, with rounded ends.
    if (delegate_) delegate_->style = style_;
    // Slim scrollbars with round ends, as a Mac draws them: the list's, the
    // sources' and the text's.
    ScrollbarStyle slim = ScrollbarStyle::FromTheme(theme, ScrollbarStyle::Minimal());
    slim.trackColor = Color(0, 0, 0, 0);
    slim.trackHoverColor = Color(0, 0, 0, 0);
    slim.showTrackBorder = false;
    if (list_) {
        ListViewStyle st = list_->GetStyle();
        st.scrollbarStyle = slim;
        list_->SetStyle(st);
    }
    if (sources_) {
        sources_->SetFollowTheme(false);
        sources_->ApplyTheme(theme);   // scrollbar, lines, the +/- boxes
        if (list_) sources_->SetVerticalScrollbarStyle(list_->GetStyle().scrollbarStyle);
        sources_->SetBackgroundColor(style_.sidebar);
        sources_->SetSelectionColor(style_.rowSelected);
        // the chosen source sits on the soft selection: its text in ink,
        // not the text for the full accent
        sources_->SetSelectionTextColor(style_.textPrimary);
        sources_->SetHoverColor(style_.rowHover);
        sources_->SetTextColor(style_.textPrimary);
        sources_->SetFontSize(style_.fontSize);
    }
    for (const auto& label : {detailTitle_, detailMeta_, status_})
        if (label) label->SetFollowTheme(false);
    if (detailTitle_) { detailTitle_->SetFontSize(style_.titleFontSize); detailTitle_->SetTextColor(style_.textPrimary); }
    if (detailMeta_)  { detailMeta_->SetFontSize(style_.fontSize - 1); detailMeta_->SetTextColor(style_.textSecondary); }
    if (detailBody_) {
        // The text on a page of its own, as a mail is read: the list's
        // surface, its border, room around the lines.
        detailBody_->SetFollowTheme(false);
        detailBody_->ApplyTheme(theme);   // selection, scrollbar
        TextAreaStyle st = detailBody_->GetStyle();
        st.backgroundColor = style_.background;
        st.borderColor = theme.roles.lineStrong;
        st.fontColor = style_.textPrimary;
        st.textPadding = 12.0f;
        st.fontStyle.fontSize = style_.fontSize + 1;
        st.lineHeight = 1.35f;
        st.showLineNumbers = false;
        st.placeholderColor = style_.textSecondary;
        if (list_) {
            const ScrollbarStyle& bar = list_->GetStyle().scrollbarStyle;
            st.scrollbarWidth = static_cast<int>(bar.trackSize);
            st.scrollbarCornerRadius = bar.trackSize / 2.0f;
        }
        detailBody_->SetStyle(st);
        detailBody_->SetBackgroundColor(style_.background);
        detailBody_->SetBorders(1.0f, theme.roles.lineStrong, 6.0f);
    }
    if (status_) {
        status_->SetFontSize(style_.fontSize - 1);
        status_->SetTextColor(connected_ ? style_.textSecondary : theme.roles.danger);
    }
    if (countLabel_) {
        countLabel_->SetFollowTheme(false);
        countLabel_->SetFontSize(style_.fontSize - 1);
        if (!noteShown_) countLabel_->SetTextColor(style_.textSecondary);
    }
    if (footer_) {
        footer_->SetBackgroundColor(theme.roles.panel);
        footer_->SetBorderTop(1.0f, theme.roles.line);
    }
    if (connectionDot_) connectionDot_->SetBackgroundColor(connected_ ? Color(52, 199, 89, 255) : theme.roles.danger);
    if (sourcesPane_) sourcesPane_->SetVisible(style_.showSources);
    if (detailPane_)  detailPane_->SetVisible(style_.showDetail);
    if (search_)      search_->SetVisible(style_.showSearch);
    if (filters_)     filters_->SetVisible(style_.showFilters);
    if (split_) {
        split_->SetPaneMinSize(0, style_.showSources ? style_.sourcesMinWidth : 0);
        split_->SetPaneMinSize(1, style_.listMinWidth);
        split_->SetPaneMinSize(2, style_.showDetail ? style_.detailMinWidth : 0);
    }
    RequestRedraw();
}

// ---------------------------------------------------------------------------
// The bus
// ---------------------------------------------------------------------------

UltraMsgConnectOptions UltraCanvasMessageCenter::DefaultConnectOptions() {
    UltraMsgConnectOptions options;
    options.appId = "org.ultraos.messagecenter";
    options.displayName = "Message Centre";
    options.deliverOnUIThread = true;
    options.startBrokerIfAbsent = true;
    return options;
}

bool UltraCanvasMessageCenter::Connect(const UltraMsgConnectOptions& options) {
    if (endpoint_ != UltraMsgInvalidHandle) return true;
    if (!UltraMsg_HasUIDispatcher() && UltraCanvasApplicationBase::GetCurrent())
        UltraMsg_UseUltraCanvasApplication();
    UltraMsgResult error;
    endpoint_ = UltraMsg_Connect(options, &error);
    if (endpoint_ == UltraMsgInvalidHandle) {
        Fail(error, "connect");
        SetConnectionState(false, Tr("Not connected"), error.message);
        return false;
    }
    ownsEndpoint_ = true;
    Subscribe();
    Refresh();
    UltraMsgBrokerInfo info;
    if (UltraMsg_GetBrokerInfo(endpoint_, info))
        SetConnectionState(true, Tr("Connected"),
                           info.inProcess ? TrF("Connected to {0} (hosting the broker)", info.busPath)
                                          : TrF("Connected to {0}", info.busPath));
    else
        SetConnectionState(true, Tr("Connected"), "");
    return true;
}

void UltraCanvasMessageCenter::Disconnect() {
    Unsubscribe();
    if (endpoint_ != UltraMsgInvalidHandle && ownsEndpoint_) UltraMsg_Disconnect(endpoint_);
    endpoint_ = UltraMsgInvalidHandle;
    ownsEndpoint_ = false;
    SetConnectionState(false, Tr("Not connected"), "");
}

bool UltraCanvasMessageCenter::IsConnected() const {
    return endpoint_ != UltraMsgInvalidHandle && UltraMsg_IsConnected(endpoint_);
}

void UltraCanvasMessageCenter::Subscribe() {
    Unsubscribe();
    auto subscribe = [this](const char* topic, UltraMsgCallback callback) {
        UltraMsgResult error;
        UltraMsgHandle sub = UltraMsg_Subscribe(endpoint_, topic, std::move(callback), {}, &error);
        if (sub == UltraMsgInvalidHandle) Fail(error, std::string("subscribe ") + topic);
        else subscriptions_.push_back(sub);
    };
    for (const char* topic : {UltraMsgTopics::MessagingMessage, UltraMsgTopics::MailMessage,
                              UltraMsgTopics::SystemNotification})
        subscribe(topic, [this](const UltraMsgMessage& message) { Ingest(message); });
    // A message dismissed elsewhere - a toast closed, a notification cleared
    // from the system's list, another client - takes its row along, unless
    // the rows go only by Dismiss here (SetKeepRowsDismissedElsewhere).
    subscribe(UltraMsgTopics::SystemNotificationDismissed, [this](const UltraMsgMessage& message) {
        if (keepDismissedElsewhere_) return;
        RemoveEntry(Str(message.body, "notificationId"));
    });
    subscribe(UltraMsgTopics::FeedRead, [this](const UltraMsgMessage& message) {
        const int index = FindEntry(Str(message.body, "messageId"));
        if (index < 0 || !entries_[index].unread) return;
        entries_[index].unread = false;
        entries_[index].message.read = true;
        RebuildVisible();
        RebuildSources();
        NotifyUnread();
    });
    subscribe(UltraMsgTopics::FeedDismissed, [this](const UltraMsgMessage& message) {
        if (keepDismissedElsewhere_) return;
        RemoveEntry(Str(message.body, "messageId"));
    });
}

void UltraCanvasMessageCenter::Unsubscribe() {
    for (UltraMsgHandle sub : subscriptions_) UltraMsg_Unsubscribe(sub);
    subscriptions_.clear();
}

void UltraCanvasMessageCenter::Refresh() {
    if (!IsConnected()) {
        RebuildVisible();
        return;
    }
    UltraMsgQuery query;
    query.topics = {UltraMsgTopics::MessagingMessage, UltraMsgTopics::MailMessage,
                    UltraMsgTopics::SystemNotification};
    query.limit = historyLimit_;
    query.includeDismissed = false;
    std::vector<UltraMsgMessage> rows;
    UltraMsgResult result = UltraMsg_Query(endpoint_, query, rows);
    if (!result) {
        Fail(result, "query");
        return;
    }
    // Rows kept although the journal no longer lists them (dismissed
    // elsewhere): they stay until Dismiss here.
    std::vector<MessageCenterEntry> kept;
    if (keepDismissedElsewhere_) kept = std::move(entries_);
    entries_.clear();
    std::set<std::string> mirrored;
    std::vector<MessageCenterEntry> built;
    for (const auto& row : rows) {
        MessageCenterEntry entry;
        if (!BuildEntry(row, entry)) continue;
        if (!entry.mirrorOf.empty()) mirrored.insert(entry.mirrorOf);
        built.push_back(std::move(entry));
    }
    for (auto& entry : built)
        if (!mirrored.count(entry.message.envelope.id)) entries_.push_back(std::move(entry));
    for (auto& entry : kept) {
        if (FindEntry(entry.message.envelope.id) >= 0 || mirrored.count(entry.message.envelope.id)) continue;
        bool superseded = false;   // its mirror is a row now
        for (const auto& existing : entries_)
            superseded = superseded || existing.mirrorOf == entry.message.envelope.id;
        if (!superseded) entries_.push_back(std::move(entry));
    }
    RebuildServiceChips();
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

void UltraCanvasMessageCenter::SetStatus(const std::string& text) {
    // A passing note (a failure): in the count's place, in red, until the
    // count changes.
    if (countLabel_) {
        countLabel_->SetText(text);
        countLabel_->SetTextColor(UltraCanvasTheme::Current().roles.danger);
        noteShown_ = true;
    }
}

void UltraCanvasMessageCenter::Fail(const UltraMsgResult& result, const std::string& what) {
    if (onError) onError(result);
    SetStatus(what + ": " + result.message);
}

// ---------------------------------------------------------------------------
// Entries
// ---------------------------------------------------------------------------

MessageCenterSection UltraCanvasMessageCenter::SectionForTopic(const std::string& topic) {
    if (topic == UltraMsgTopics::MessagingMessage) return MessageCenterSection::Chats;
    if (topic == UltraMsgTopics::MailMessage) return MessageCenterSection::Mail;
    return MessageCenterSection::System;
}

bool UltraCanvasMessageCenter::BuildEntry(const UltraMsgMessage& message, MessageCenterEntry& out) {
    const std::string& topic = message.envelope.topic;
    if (topic != UltraMsgTopics::MessagingMessage && topic != UltraMsgTopics::MailMessage &&
        topic != UltraMsgTopics::SystemNotification)
        return false;
    // The feed lists what the journal holds, so that it can find every row
    // again. A NoJournal notice is a passing alert - UltraMail's "new mail"
    // notification, whose messages the feed already lists as mail.message.
    if (message.envelope.flags & UltraMsgFlag_NoJournal) return false;
    out = MessageCenterEntry{};
    out.message = message;
    out.section = SectionForTopic(topic);
    out.unread = !message.read;
    out.urgent = (message.envelope.flags & UltraMsgFlag_Urgent) != 0;
    out.timeMs = message.envelope.timestampMs;
    out.mirrorOf = Str(message.body, "mirrorOf");
    out.icon = Str(message.body, "icon");
    out.appId = Str(message.body, "appId");

    if (out.section == MessageCenterSection::Chats) {
        UltraMessage::MessagingMessage m;
        if (!UltraMessage::ParseMessagingMessage(message.body, m)) return false;
        out.service = m.service.empty() ? "chat" : m.service;
        // A mirror from before it carried its application: the service is
        // that application's id, lower-cased.
        if (out.appId.empty()) out.appId = out.service;
        // A chat mirrored from a notification carries the messenger's name
        // as its account ("WhatsApp", "LINE"); a messenger on the bus its
        // service ("telegram").
        out.serviceTitle = !out.mirrorOf.empty() && !m.account.empty() ? m.account : TitleCase(out.service);
        out.sourceKey = !message.envelope.conversation.empty() ? message.envelope.conversation
                                                                : UltraMessage::ConversationKey(m);
        out.sourceTitle = !m.conversationTitle.empty() ? m.conversationTitle
                          : !m.conversationId.empty() ? m.conversationId : out.service;
        out.sender = !m.sender.name.empty() ? m.sender.name : m.sender.id;
        out.title = out.sender.empty() ? out.sourceTitle : out.sender;
        if (m.isGroup && !m.conversationTitle.empty() && out.sender != m.conversationTitle)
            out.title += " \xC2\xB7 " + m.conversationTitle;
        out.snippet = FirstLine(m.text);
        out.heading = out.sender.empty() ? out.sourceTitle : out.sender;
        if (!out.sourceTitle.empty() && out.sourceTitle != out.heading) out.heading += " \xE2\x80\x94 " + out.sourceTitle;
        out.body = m.text;
        return true;
    }
    if (out.section == MessageCenterSection::Mail) {
        UltraMessage::MailMessage m;
        if (!UltraMessage::ParseMailMessage(message.body, m)) return false;
        out.service = "mail";
        out.serviceTitle = m.account.empty() ? "Mail" : m.account;
        out.sourceKey = "mail:" + (m.account.empty() ? std::string("account") : m.account);
        out.sourceTitle = m.account.empty() ? "Mail" : m.account;
        out.sender = !m.from.name.empty() ? m.from.name : m.from.address;
        out.title = out.sender.empty() ? out.sourceTitle : out.sender;
        out.snippet = m.subject.empty() ? "(no subject)" : m.subject;
        out.heading = out.snippet;
        out.body = m.subject + (m.snippet.empty() ? "" : "\n\n" + m.snippet);
        return true;
    }
    UltraMessage::SystemNotification n;
    if (!UltraMessage::ParseSystemNotification(message.body, n)) return false;
    out.service = !n.appId.empty() ? Lower(n.appId) : !n.appName.empty() ? Lower(n.appName) : "notification";
    out.sourceKey = "app:" + out.service;
    out.sourceTitle = !n.appName.empty() ? n.appName : !n.appId.empty() ? n.appId : "Notifications";
    out.serviceTitle = out.sourceTitle;
    if (out.icon.empty()) out.icon = n.icon;
    if (out.appId.empty()) out.appId = !n.appId.empty() ? n.appId : n.appName;
    out.sender = out.sourceTitle;
    out.title = out.sourceTitle;
    out.snippet = n.summary + (n.body.empty() ? "" : " \xE2\x80\x94 " + FirstLine(n.body));
    out.heading = !n.summary.empty() ? n.summary : out.sourceTitle;
    out.body = n.summary + (n.body.empty() ? "" : "\n\n" + n.body);
    out.actions = n.actions;
    if (n.urgency == "critical") out.urgent = true;
    return true;
}

std::string UltraCanvasMessageCenter::FormatTime(int64_t timestampMs, int64_t nowMs) {
    if (timestampMs <= 0) return "";
    const time_t t = static_cast<time_t>(timestampMs / 1000);
    const time_t now = static_cast<time_t>(nowMs / 1000);
    std::tm local{};
    std::tm today{};
#ifdef _WIN32
    localtime_s(&local, &t);
    localtime_s(&today, &now);
#else
    localtime_r(&t, &local);
    localtime_r(&now, &today);
#endif
    char buffer[32];
    if (local.tm_year == today.tm_year && local.tm_yday == today.tm_yday) {
        std::snprintf(buffer, sizeof buffer, "%02d:%02d", local.tm_hour, local.tm_min);
    } else if (now - t < 6 * 86400) {
        static const char* kDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        std::snprintf(buffer, sizeof buffer, "%s", kDays[local.tm_wday % 7]);
    } else if (local.tm_year == today.tm_year) {
        std::snprintf(buffer, sizeof buffer, "%02d.%02d.", local.tm_mday, local.tm_mon + 1);
    } else {
        std::snprintf(buffer, sizeof buffer, "%02d.%02d.%04d", local.tm_mday, local.tm_mon + 1, local.tm_year + 1900);
    }
    return buffer;
}

int UltraCanvasMessageCenter::FindEntry(const std::string& messageId) const {
    if (messageId.empty()) return -1;
    for (size_t i = 0; i < entries_.size(); ++i)
        if (entries_[i].message.envelope.id == messageId) return static_cast<int>(i);
    return -1;
}

void UltraCanvasMessageCenter::Ingest(const UltraMsgMessage& message) {
    MessageCenterEntry entry;
    if (!BuildEntry(message, entry)) return;
    const std::string& id = message.envelope.id;
    // A mirror supersedes the notification it was made from: one row, the
    // first-class one, and the notification's id kept for dismissing it.
    if (!entry.mirrorOf.empty()) {
        const int raw = FindEntry(entry.mirrorOf);
        if (raw >= 0) entries_.erase(entries_.begin() + raw);
    } else {
        for (const auto& existing : entries_)
            if (existing.mirrorOf == id) return;
    }
    int index = FindEntry(id);
    if (index < 0 && !message.envelope.replaces.empty() &&
        (message.envelope.flags & UltraMsgFlag_Replace))
        index = FindEntry(message.envelope.replaces);
    if (index >= 0) entries_[index] = std::move(entry);
    else entries_.push_back(std::move(entry));
    RebuildServiceChips();
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

void UltraCanvasMessageCenter::RemoveEntry(const std::string& messageId) {
    const int index = FindEntry(messageId);
    if (index < 0) return;
    if (selectedId_ == messageId) selectedId_.clear();
    entries_.erase(entries_.begin() + index);
    RebuildServiceChips();
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

void UltraCanvasMessageCenter::Clear() {
    entries_.clear();
    selectedId_.clear();
    RebuildServiceChips();
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

int UltraCanvasMessageCenter::GetUnreadCount() const {
    int count = 0;
    for (const auto& entry : entries_) count += entry.unread ? 1 : 0;
    return count;
}

const MessageCenterEntry* UltraCanvasMessageCenter::GetSelectedEntry() const {
    const int index = FindEntry(selectedId_);
    return index < 0 ? nullptr : &entries_[index];
}

void UltraCanvasMessageCenter::NotifyUnread() {
    const int count = GetUnreadCount();
    UpdateSectionCounts();
    UpdateCount();
    if (count == lastUnread_) return;
    lastUnread_ = count;
    if (onUnreadCountChanged) onUnreadCountChanged(count);
}

void UltraCanvasMessageCenter::UpdateSectionCounts() {
    if (!sections_) return;
    int counts[4] = {0, 0, 0, 0};
    for (const auto& entry : entries_) {
        ++counts[0];
        const int section = static_cast<int>(entry.section);
        if (section >= 1 && section <= 3) ++counts[section];
    }
    // Each tab its messages, as a chip after its name; none on an empty one.
    for (int section = 0; section <= 3; ++section)
        sections_->SetSegmentBadge(section, counts[section] > 0 ? std::to_string(counts[section]) : std::string());
}

// ---------------------------------------------------------------------------
// Filters and what is shown
// ---------------------------------------------------------------------------

void UltraCanvasMessageCenter::SetSection(MessageCenterSection section) {
    if (section_ != section) {
        sourceKey_.clear();
        sourceService_.clear();
    }
    section_ = section;
    if (sections_ && sections_->GetSelectedIndex() != static_cast<int>(section))
        sections_->SetSelectedIndex(static_cast<int>(section));
    RebuildSources();
    RebuildVisible();
}

void UltraCanvasMessageCenter::SetSource(const std::string& sourceKey) {
    sourceKey_ = sourceKey;
    RebuildSources();
    RebuildVisible();
}

void UltraCanvasMessageCenter::SetSourceService(const std::string& service) {
    sourceService_ = service;
    RebuildSources();
    RebuildVisible();
}

void UltraCanvasMessageCenter::SetServiceFilter(const std::string& service) {
    serviceFilter_ = service;
    for (auto& chip : serviceChips_)
        chip->SetSelected(!service.empty() && chip->GetLabel() == service);
    RebuildVisible();
}

void UltraCanvasMessageCenter::SetUnreadOnly(bool unreadOnly) {
    unreadOnly_ = unreadOnly;
    if (unreadChip_ && unreadChip_->IsSelected() != unreadOnly) unreadChip_->SetSelected(unreadOnly);
    RebuildVisible();
}

void UltraCanvasMessageCenter::SetSearchText(const std::string& text) {
    searchText_ = Lower(text);
    if (search_ && search_->GetText() != text) search_->SetText(text);
    RebuildVisible();
}

bool UltraCanvasMessageCenter::Matches(const MessageCenterEntry& entry) const {
    if (section_ != MessageCenterSection::All && entry.section != section_) return false;
    if (!sourceKey_.empty() && entry.sourceKey != sourceKey_) return false;
    if (!sourceService_.empty() && entry.service != sourceService_) return false;
    if (!serviceFilter_.empty() && entry.service != serviceFilter_) return false;
    if (unreadOnly_ && !entry.unread) return false;
    if (!searchText_.empty() &&
        !ContainsNoCase(entry.title, searchText_) && !ContainsNoCase(entry.snippet, searchText_) &&
        !ContainsNoCase(entry.body, searchText_) && !ContainsNoCase(entry.sender, searchText_) &&
        !ContainsNoCase(entry.sourceTitle, searchText_))
        return false;
    return true;
}

void UltraCanvasMessageCenter::RebuildVisible() {
    visible_.clear();
    for (size_t i = 0; i < entries_.size(); ++i)
        if (Matches(entries_[i])) visible_.push_back(static_cast<int>(i));
    std::stable_sort(visible_.begin(), visible_.end(), [this](int a, int b) {
        return entries_[a].timeMs > entries_[b].timeMs;
    });
    continuation_.assign(visible_.size(), 0);
    for (size_t row = 1; row < visible_.size(); ++row)
        continuation_[row] = SameSender(entries_[visible_[row - 1]], entries_[visible_[row]]) ? 1 : 0;
    if (!model_) return;
    const int64_t now = NowMs();
    // The rows are replaced in one go, and the list stays where it was: a
    // click on an unread row (marked read, so rebuilt) used to empty the
    // list for a moment, which scrolled it back to the top.
    const int scrolled = list_ ? list_->GetVerticalScrollOffset() : 0;
    std::vector<MultiColumnListItem> items;
    items.reserve(visible_.size());
    int selectedRow = -1;
    for (size_t row = 0; row < visible_.size(); ++row) {
        const MessageCenterEntry& entry = entries_[visible_[row]];
        // "•" marks an unread entry; the UI font has no "●".
        MultiColumnListItem item({entry.title, entry.snippet, entry.serviceTitle, FormatTime(entry.timeMs, now)});
        item.tooltip = entry.snippet;
        items.push_back(std::move(item));
        if (entry.message.envelope.id == selectedId_) selectedRow = static_cast<int>(row);
    }
    if (delegate_) delegate_->nowMs = now;
    model_->SetItems(std::move(items));
    if (list_ && list_->GetSelection()) {
        list_->GetSelection()->Clear();
        if (selectedRow >= 0) list_->GetSelection()->Select(selectedRow);
    }
    if (list_) list_->SetVerticalScrollOffset(scrolled);
    if (selectedRow < 0 && !selectedId_.empty()) {
        // Filtered out: keep the detail pane on it, but nothing is highlighted.
    }
    ShowDetail(GetSelectedEntry());
    ClearNote();
    UpdateCount();
    if (list_) list_->RequestRedraw();
}

// The tree: "All messages" and the three sections while All is chosen, only
// the chosen section otherwise. The chats are grouped by messenger
// (WhatsApp, LINE, Telegram, ...), the mail by account and the notifications
// by application. Rebuilt in place (BeginRebuild), so the view stays where
// the user left it while the counts change.
void UltraCanvasMessageCenter::RebuildSources() {
    if (!sources_) return;
    suppressTreeCallback_ = true;
    sources_->BeginRebuild();
    sources_->SetRootNode(TreeNodeData("root", "Sources"));
    if (section_ == MessageCenterSection::All) {
        TreeNodeData all("all", Tr("All messages"));
        all.showCheckbox = false;
        sources_->AddNode("root", all);
    }

    struct Source { std::string title; int unread = 0; int total = 0; };
    struct Service { std::string title; int unread = 0; std::map<std::string, Source> sources; };
    std::map<std::string, Source> perSection[4];
    std::map<std::string, Service> chatServices;   // the Chats section's messengers
    for (const auto& entry : entries_) {
        Source& s = perSection[static_cast<int>(entry.section)][entry.sourceKey];
        if (s.title.empty()) s.title = entry.sourceTitle;
        s.total += 1;
        s.unread += entry.unread ? 1 : 0;
        if (entry.section == MessageCenterSection::Chats) {
            Service& service = chatServices[entry.service];
            if (service.title.empty()) service.title = entry.serviceTitle.empty() ? entry.service : entry.serviceTitle;
            service.unread += entry.unread ? 1 : 0;
            Source& inService = service.sources[entry.sourceKey];
            if (inService.title.empty()) inService.title = entry.sourceTitle;
            inService.total += 1;
            inService.unread += entry.unread ? 1 : 0;
        }
    }
    const auto counted = [](const std::string& title, int unread) {
        return unread > 0 ? title + " (" + std::to_string(unread) + ")" : title;
    };
    const auto addSource = [&](const std::string& parent, int section, const std::string& key, const Source& s) {
        TreeNodeData child("src:" + std::to_string(section) + ":" + key, counted(s.title, s.unread));
        child.showCheckbox = false;
        child.tooltip = std::to_string(s.total) + (s.total == 1 ? " message" : " messages");
        sources_->AddNode(parent, child);
    };
    std::string selectedNode;
    if (!sourceKey_.empty())
        selectedNode = "src:" + std::to_string(static_cast<int>(section_)) + ":" + sourceKey_;
    else if (!sourceService_.empty())
        selectedNode = "svc:" + std::to_string(static_cast<int>(section_)) + ":" + sourceService_;
    else
        selectedNode = section_ == MessageCenterSection::All ? "all" : "sec:" + std::to_string(static_cast<int>(section_));
    for (int section = 1; section <= 3; ++section) {
        if (section_ != MessageCenterSection::All && static_cast<int>(section_) != section) continue;
        const auto& sources = perSection[section];
        int unread = 0;
        for (const auto& [key, s] : sources) unread += s.unread;
        const std::string sectionId = "sec:" + std::to_string(section);
        TreeNodeData node(sectionId, counted(SectionName(section), unread));
        node.showCheckbox = false;
        sources_->AddNode("root", node);
        if (section == static_cast<int>(MessageCenterSection::Chats)) {
            // Messenger by name, then its conversations.
            std::vector<std::pair<std::string, const Service*>> services;
            for (const auto& [key, service] : chatServices) services.push_back({key, &service});
            std::stable_sort(services.begin(), services.end(), [](const auto& a, const auto& b) {
                return UltraLocalisation::CompareText(a.second->title, b.second->title) < 0;
            });
            for (const auto& [key, service] : services) {
                const std::string serviceId = "svc:" + std::to_string(section) + ":" + key;
                TreeNodeData group(serviceId, counted(service->title, service->unread));
                group.showCheckbox = false;
                sources_->AddNode(sectionId, group);
                for (const auto& [sourceKey, s] : service->sources) addSource(serviceId, section, sourceKey, s);
            }
            continue;
        }
        for (const auto& [key, s] : sources) addSource(sectionId, section, key, s);
    }
    sources_->ExpandAll();
    if (TreeNode* node = sources_->FindNode(selectedNode)) sources_->SelectNode(node);
    sources_->EndRebuild();
    suppressTreeCallback_ = false;
}

void UltraCanvasMessageCenter::RebuildServiceChips() {
    if (!filters_) return;
    std::set<std::string> services;
    for (const auto& entry : entries_) services.insert(entry.service);
    std::vector<std::string> wanted(services.begin(), services.end());
    std::vector<std::string> have;
    for (const auto& chip : serviceChips_) have.push_back(chip->GetLabel());
    if (wanted == have) return;
    for (auto& chip : serviceChips_) filters_->RemoveChild(chip);
    serviceChips_.clear();
    for (const auto& service : wanted) {
        auto chip = CreateFilterChip(GetIdentifier() + ".chip." + service, 0, 0, service,
                                     service == serviceFilter_);
        chip->SetVariant(ChipVariant::Outlined);
        chip->onSelectedChanged = [this, service](bool selected) {
            SetServiceFilter(selected ? service : (serviceFilter_ == service ? std::string() : serviceFilter_));
        };
        FixedInRow(chip);
        filters_->AddChild(chip);
        serviceChips_.push_back(chip);
    }
    if (!serviceFilter_.empty() && !services.count(serviceFilter_)) serviceFilter_.clear();
    filters_->RequestRedraw();
}

void UltraCanvasMessageCenter::SelectVisibleRow(int row) {
    if (row < 0 || row >= static_cast<int>(visible_.size())) return;
    MessageCenterEntry& entry = entries_[visible_[row]];
    const bool changed = selectedId_ != entry.message.envelope.id;
    selectedId_ = entry.message.envelope.id;
    ShowDetail(&entry);
    if (changed && onSelectionChanged) onSelectionChanged(&entry);
    if (entry.unread) MarkRead(selectedId_, true);
}

void UltraCanvasMessageCenter::ShowDetail(const MessageCenterEntry* entry) {
    if (!detail_) return;
    for (auto& button : actionButtons_) detailButtons_->RemoveChild(button);
    actionButtons_.clear();
    if (!entry) {
        detailTitle_->SetText(Tr("Nothing selected"));
        detailMeta_->SetText(entries_.empty() ? Tr("The feed is empty.") : Tr("Select a message."));
        detailBody_->SetText("", false);
        openButton_->SetVisible(false);
        readButton_->SetVisible(false);
        dismissButton_->SetVisible(false);
        detail_->RequestRedraw();
        return;
    }
    detailTitle_->SetText(!entry->heading.empty() ? entry->heading : entry->title);
    std::string meta = entry->sourceTitle;
    // The service by its name; an application's id ("microsoft.screensketch_8wekyb3d8bbwe!app")
    // means nothing to a reader.
    if (!entry->service.empty() && entry->service != Lower(entry->sourceTitle) &&
        entry->service.find_first_of(".!_") == std::string::npos)
        meta += " \xC2\xB7 " + entry->service;
    if (entry->section == MessageCenterSection::Mail && !entry->sender.empty()) meta += " \xC2\xB7 " + entry->sender;
    meta += " \xC2\xB7 " + FormatTime(entry->timeMs, NowMs());
    if (!entry->message.envelope.from.displayName.empty())
        meta += " \xC2\xB7 via " + entry->message.envelope.from.displayName;
    if (entry->urgent) meta += " \xC2\xB7 urgent";
    detailMeta_->SetText(meta);
    detailBody_->SetText(DetailText(*entry), false);
    detailBody_->ScrollTo(0);
    openButton_->SetVisible(CanOpen(*entry));
    readButton_->SetVisible(true);
    readButton_->SetTooltip(entry->unread ? Tr("Mark read") : Tr("Mark unread"));
    readButton_->SetIcon(IconFile(entry->unread ? MessageCenterIcon::MarkRead : MessageCenterIcon::MarkUnread));
    dismissButton_->SetVisible(true);
    const float bh = static_cast<float>(style_.controlHeight);
    for (const auto& action : entry->actions) {
        // One width for them all, wider only for a longer label.
        auto button = CreateButton(GetIdentifier() + ".action." + action.id, 0, 0, 120, bh,
                                   action.label.empty() ? action.id : action.label);
        const std::string messageId = entry->message.envelope.id;
        const std::string actionId = action.id;
        button->onClick = [this, messageId, actionId]() { InvokeAction(messageId, actionId); };
        FixedInRow(button);
        detailButtons_->AddChild(button);
        actionButtons_.push_back(button);
    }
    detailButtons_->SetVisible(!actionButtons_.empty());
    detail_->RequestRedraw();
}

// ---------------------------------------------------------------------------
// Acting on rows
// ---------------------------------------------------------------------------

void UltraCanvasMessageCenter::PostFeedState(const char* topic, const MessageCenterEntry& entry) {
    if (!IsConnected()) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("messageId", entry.message.envelope.id);
    UltraMsgResult result = UltraMsg_Post(endpoint_, topic, body);
    if (!result) Fail(result, std::string("post ") + topic);
}

void UltraCanvasMessageCenter::MarkRead(const std::string& messageId, bool read) {
    const int index = FindEntry(messageId);
    if (index < 0) return;
    MessageCenterEntry& entry = entries_[index];
    if (entry.unread == !read) return;
    entry.unread = !read;
    entry.message.read = read;
    if (IsConnected()) {
        UltraMsgResult result = read ? UltraMsg_MarkRead(endpoint_, {messageId})
                                     : UltraMsg_MarkUnread(endpoint_, {messageId});
        if (!result) Fail(result, read ? "mark read" : "mark unread");
        if (read) PostFeedState(UltraMsgTopics::FeedRead, entry);
    }
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

void UltraCanvasMessageCenter::Dismiss(const std::string& messageId) {
    DismissEntries({messageId});
}

bool UltraCanvasMessageCenter::SameSender(const MessageCenterEntry& a, const MessageCenterEntry& b) {
    return a.section == b.section && a.sourceKey == b.sourceKey && a.sender == b.sender;
}

bool UltraCanvasMessageCenter::IsContinuationRow(int row) const {
    return row >= 0 && row < static_cast<int>(continuation_.size()) && continuation_[row] != 0;
}

void UltraCanvasMessageCenter::DismissFromSameSender(const std::string& messageId) {
    const int index = FindEntry(messageId);
    if (index < 0) return;
    const MessageCenterEntry from = entries_[index];
    std::vector<std::string> ids;
    for (const auto& entry : entries_)
        if (SameSender(entry, from)) ids.push_back(entry.message.envelope.id);
    DismissEntries(ids);
}

void UltraCanvasMessageCenter::DismissEntries(const std::vector<std::string>& messageIds) {
    std::set<std::string> going;
    for (const std::string& id : messageIds)
        if (FindEntry(id) >= 0) going.insert(id);
    if (going.empty()) return;
    // The row that takes the selected one's place - the next one down that
    // stays, else the one above - is selected afterwards.
    std::string next;
    if (going.count(selectedId_)) {
        int at = -1;
        for (size_t row = 0; row < visible_.size(); ++row)
            if (entries_[visible_[row]].message.envelope.id == selectedId_) at = static_cast<int>(row);
        for (int row = at + 1; at >= 0 && row < static_cast<int>(visible_.size()) && next.empty(); ++row)
            if (!going.count(entries_[visible_[row]].message.envelope.id)) next = entries_[visible_[row]].message.envelope.id;
        for (int row = at - 1; at >= 0 && row >= 0 && next.empty(); --row)
            if (!going.count(entries_[visible_[row]].message.envelope.id)) next = entries_[visible_[row]].message.envelope.id;
    }
    if (IsConnected()) {
        const std::vector<std::string> ids(going.begin(), going.end());
        UltraMsgResult result = UltraMsg_Dismiss(endpoint_, ids);
        if (!result) Fail(result, "dismiss");
        for (const std::string& messageId : ids) {
            const MessageCenterEntry& entry = entries_[FindEntry(messageId)];
            PostFeedState(UltraMsgTopics::FeedDismissed, entry);
            const std::string notificationId = !entry.mirrorOf.empty() ? entry.mirrorOf
                                               : entry.section == MessageCenterSection::System ? messageId
                                                                                                : std::string();
            if (!notificationId.empty()) {
                JSONValue body = JSONValue::MakeObject();
                body.Set("notificationId", notificationId);
                body.Set("reason", "dismissed");
                UltraMsg_Post(endpoint_, UltraMsgTopics::SystemNotificationDismissed, body);
            }
        }
    }
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&going](const MessageCenterEntry& entry) {
                                      return going.count(entry.message.envelope.id) > 0;
                                  }),
                   entries_.end());
    if (going.count(selectedId_)) {
        selectedId_ = next;
        if (onSelectionChanged) onSelectionChanged(GetSelectedEntry());
    }
    RebuildServiceChips();
    RebuildSources();
    RebuildVisible();
    NotifyUnread();
}

void UltraCanvasMessageCenter::ShowRowMenu(int row, const UCEvent& event) {
    if (row < 0 || row >= static_cast<int>(visible_.size())) return;
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return;
    const MessageCenterEntry& entry = entries_[visible_[row]];
    const std::string id = entry.message.envelope.id;
    int fromSender = 0;
    for (const auto& other : entries_) fromSender += SameSender(other, entry) ? 1 : 0;
    // Named as the host names the detail pane's button: rows that stay until
    // they go here are deleted, the others dismissed.
    const bool deletes = keepDismissedElsewhere_;
    rowMenu_ = std::make_shared<UltraCanvasMenu>(GetIdentifier() + ".rowMenu", 0, 0, 260, 0);
    rowMenu_->SetMenuType(MenuType::PopupMenu);
    if (CanOpen(entry))
        rowMenu_->AddItem(MenuItemData::Action(Tr("Open"), IconFile(MessageCenterIcon::Open),
                                               [this, id]() { Open(id); }));
    const bool unread = entry.unread;
    rowMenu_->AddItem(MenuItemData::Action(unread ? Tr("Mark read") : Tr("Mark unread"),
                                           IconFile(unread ? MessageCenterIcon::MarkRead : MessageCenterIcon::MarkUnread),
                                           [this, id, unread]() { MarkRead(id, unread); }));
    rowMenu_->AddItem(MenuItemData::Separator());
    rowMenu_->AddItem(MenuItemData::ActionWithShortcut(DismissText(), "Del", IconFile(MessageCenterIcon::Delete),
                                                       [this, id]() { DismissEntries({id}); }));
    const std::string who = entry.sender.empty() ? entry.sourceTitle : entry.sender;
    rowMenu_->AddItem(MenuItemData::Action(
        deletes ? TrF("Delete all from {0} ({1})", who, fromSender) : TrF("Dismiss all from {0} ({1})", who, fromSender),
        IconFile(MessageCenterIcon::DeleteAll), [this, id]() { DismissFromSameSender(id); }));
    PopupElementSettings settings;
    rowMenu_->OpenMenu(event.pointerWindow, *window, settings);
}

void UltraCanvasMessageCenter::InvokeAction(const std::string& messageId, const std::string& actionId) {
    const int index = FindEntry(messageId);
    if (index < 0) return;
    const MessageCenterEntry& entry = entries_[index];
    if (IsConnected()) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("notificationId", !entry.mirrorOf.empty() ? entry.mirrorOf : messageId);
        body.Set("actionId", actionId);
        UltraMsgResult result = UltraMsg_Post(endpoint_, UltraMsgTopics::SystemNotificationAction, body);
        if (!result) Fail(result, "action " + actionId);
    }
    MarkRead(messageId, true);
}

void UltraCanvasMessageCenter::Open(const std::string& messageId) {
    const int index = FindEntry(messageId);
    if (index < 0) return;
    const MessageCenterEntry entry = entries_[index];
    MarkRead(messageId, true);
    if (onOpen) {
        onOpen(entry);
        return;
    }
    OpenDefault(entry);
}

void UltraCanvasMessageCenter::OpenDefault(const MessageCenterEntry& entry) {
    // What the notification offers first; else the application it came from
    // - its window in front, or started.
    if (!entry.actions.empty()) {
        InvokeAction(entry.message.envelope.id, entry.actions.front().id);
        return;
    }
    std::string error;
    if (!entry.appId.empty() && UltraCanvasDesktopShell::OpenApplication(entry.appId, &error)) return;
    SetStatus(error.empty() ? TrF("{0} cannot be opened from here.", entry.sourceTitle) : error);
}

bool UltraCanvasMessageCenter::CanOpen(const MessageCenterEntry& entry) const {
    return onOpen || !entry.actions.empty() || !entry.appId.empty();
}

// The text under the heading: the body without the heading it starts with.
std::string UltraCanvasMessageCenter::DetailText(const MessageCenterEntry& entry) {
    const std::string& heading = !entry.heading.empty() ? entry.heading : entry.title;
    std::string text = entry.body;
    if (!heading.empty() && text.compare(0, heading.size(), heading) == 0) {
        size_t start = heading.size();
        while (start < text.size() && (text[start] == '\n' || text[start] == '\r')) ++start;
        if (start == text.size() || start > heading.size()) text = text.substr(start);
    }
    return text;
}

} // namespace UltraCanvas
