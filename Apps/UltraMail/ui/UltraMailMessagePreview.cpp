// Apps/UltraMail/ui/UltraMailMessagePreview.cpp
// Version: 0.32.0 - every text goes through Tr
// Version: 0.31.0 - messages are shown from what Prefetch made ready off the UI thread (read,
//                   decrypted, parsed: UltraMailPrefetch.h) when it has; the one just read is
//                   kept as well, so going back to it reads nothing again; its threads
//                   are counted (StartWorker)
// Version: 0.30.0 - a draft kept on this computer (SetDraftStore) is shown from its database,
//                   with Edit and Delete in place of Reply, Forward and More
// Version: 0.29.1 - the tooltip of a code's own copy button goes through TrF (it was English only)
// Version: 0.29.0 - a code's copy button says it has copied as UltraFiler's icon menu does: it
//                   turns green with a white check mark (and "Copied") for a moment
// Version: 0.28.1 - FormatShortDate in local time (it was UTC)
// Version: 0.28.0 - the scan's reasons of a message that warns are written again in the
//                   reader's language when it is shown (SecurityFor); a web link of a message the warning strip warns of asks before it
//                   opens: "Do you really want to open the link?", why it is
//                   suspicious (the strip's verdict, the link's own domain when it is
//                   not the sender's, the strip's reasons); "Do not open" is the default
// Version: 0.27.0 - the links of a plain-text mail look like links: in the accent colour,
//                   underlined (they opened on a click, but read as plain text)
// Version: 0.26.0 - a "Re:" / "Fw:" from a stranger (unsolicited-reply) is named in the
//                   warning strip ("fraud"), with "Add to contacts" for a sender the
//                   reader knows; SetContacts shows the message again when its sender
//                   joined the address book
// Version: 0.25.0 - fake designer goods (counterfeit-goods) and SEO offers from strangers
//                   (seo-solicitation, called spam) are named in the warning strip, with
//                   their own advice
// Version: 0.24.0 - an HTML message sits on its own white page, framed and set in on a dark look; the header, the bars and the warning strip follow a change of the look
// Version: 0.23.1 - the warning strip's advice, footnotes and crypto caution title go
//                   through Tr (they were English only)
// Version: 0.23.0 - the warning strip in markup: the domain mismatch and the scan's
//                   reasons as a numbered list, the domains bold in the strip's colour;
//                   each kind of strip can be hidden (Settings > Display > Email warnings)
// Version: 0.22.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.21.1 - the body's file through CachedBodyPath (its own copy of the
//                  folder-directory rule went stale)
// Version: 0.21.0 - signed and encrypted mail: opened off the UI thread, its
//                  signatures and encryption as pills that say what was found
// Version: 0.20.4 - the body opened with the mailbox's body key (sealed at rest)
// Version: 0.20.3 - the warning strip's footnote is marked "*" (it was a superscript 2)
// Version: 0.20.2 - an attached web page (attachment-web-page / -active-page) is named
//                   in the warning strip as phishing, with advice not to open it
// Version: 0.20.1 - Copy link over a linked picture too (a newsletter's button)
// Version: 0.20.0 - "Copy link" in the right-click menu over a link of the body
//                  (HTML and plain text), above Copy and Select All
// Version: 0.19.0 - the attachments in a column at the right of the body
//                  (SetAttachmentsRight), or a row under it as before
// Version: 0.18.3 - loan scams (loan-offer-fraud) are named in the warning strip
// Version: 0.18.2 - the More menu is anchored to its button: above it when there is
//                   no room below
// Version: 0.18.1 - a blocked sender's mail: the strip says "You blocked this sender"
//                   and how to undo it
// Version: 0.18.0 - the sender's menu: a right-click on the sender's name or badge
//                   offers copying the address, the sender's mail, the address
//                   book and spam, above Copy and Select All (senderMenuItems)
// Version: 0.17.1 - a look-alike sender domain or a letter in an agency's name is
//                   told as phishing; the domain mismatch only while phishing
//                   warnings are on (Settings > Spam/scam warnings)
// Version: 0.17.0 - the warning strip names a romance scam and a cryptocurrency
//                   scam, each with a footnote saying what it is; any mail about
//                   crypto gets a caution strip, whoever sent it
// Version: 0.16.1 - HTML mail as plain text (Settings > Reading) and the quote of
//                   a formatted mail in a reply or forward come from the
//                   HTMLReader module (HTML::ExtractPlainText, Lines layout):
//                   paragraphs and line breaks kept, every entity decoded,
//                   the hidden preheader left out
// Version: 0.16.0 - the message's text can be selected and copied: a drag across
//                   the HTML body (paragraph to paragraph), a double-click for
//                   a word, Ctrl+C / Ctrl+A; the subject, sender, recipients
//                   and date as well; a right-click offers Copy and Select All
//                   over the HTML and the plain-text body alike. A one-time
//                   code gets a copy button in its own box, or in the code bar
// Version: 0.15.2 - the HTML body sits in a page box as wide as the visible pane,
//                   so its percentage widths (Reddit's body { min-width: 100% })
//                   no longer reach under the vertical scrollbar
// Version: 0.15.1 - each step of showing a message in the timing trace
//                  (UltraMailTrace.h)
// Version: 0.15.0 - [DMARC] [DKIM] [SPF] in the header: the sender checks the
//                   receiving server made, a bordered label each, details as
//                   tooltips; a verified sender in the sender's tooltip
// Version: 0.14.0 - the sender badge's icon is asked for, and shown when it
//                   arrives (IconCached)
// Version: 0.13.0 - the HTML body is laid out beside the vertical scrollbar (no
//                 text under the bar, no stray horizontal bar); thin, round
//                 scrollbars as in the message list
// Version: 0.12.0 - mail addresses: a clicked mailto: (HTML) or address (plain text)
//                 opens a new message to it in UltraMail
// Version: 0.11.0 - a web address in plain-text mail opens when clicked
// Version: 0.10.0 - the plain-text view reports the web address under the pointer
//                 too (status line or tooltip, as Settings > Display > Links says)
// Version: 0.9.0 - a link's address as a tooltip when Settings > Display > Links says so
// Version: 0.8.0 - reports the body's links and the hovered link (status line);
//                re-scans verdicts older than the current threat rules
// Version: 0.7.0 - Settings: plain-text view, text size, trusted-website pictures
// Version: 0.6.1 - the HTML body is built for the pane width (@media queries)
// Version: 0.6.0 - Reply / Forward hand over the HTML body and its pictures
// Version: 0.5.0 - sender badge instead of the initial avatar; the cached body
//                  is scanned on first read and the verdict stored, with a
//                  warning strip above suspicious and scam messages.
// Version: 0.4.3 - From/To are auto-height labels (never cropped); the HTML body
//                  fills the pane width (reflows) and gets a horizontal scrollbar
//                  when content cannot reflow, instead of being clipped.
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailMessagePreview.h"
#include "UltraMailStorage.h"
#include "UltraMailSyncEngine.h"   // CachedBodyPath
#include "UltraMailHeaderText.h"
#include "UltraMailTrace.h"
#include "UltraMailWorkers.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include "UltraCanvasConfig.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTooltipManager.h"
#include "HTMLReader/HTMLElementBuilder.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"      // OpenURL

#include "UltraMailMimeCodec.h"
#include "UltraMailSenderBrands.h"   // RegistrableDomain
#include "UltraMailTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <UltraNet/UltraNetHttp.h>
#include <UltraNet/UltraNetMime.h>

#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <algorithm>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace UltraMail {

namespace {

constexpr float kSubjectFont  = 13.0f;
constexpr float kHeaderLine   = 16.0f;   // line box for the 9pt / 8.5pt header text
constexpr float kAvatarSide   = 26.0f;
constexpr float kDateWidth    = 110.0f;
// The header row holds two stacked auto-height text lines (from / to) plus the
// 1px gap, and must be tall enough for both so neither is cropped.
constexpr float kHeaderHeight = 44.0f;

// One sender check as a small bordered label: the method's name, in the
// colour of its result, the details as its tooltip.
std::shared_ptr<UltraCanvasLabel> MakeAuthTag(const std::string& id, const AuthCheck& check) {
    const Theme::Role color = check.state == AuthCheckState::Passed ? Theme::TrustFriend
                            : check.state == AuthCheckState::Failed ? Theme::TrustScam
                                                                    : Theme::TextMuted;
    auto tag = Theme::MakeText(id, check.label, Theme::SizeSmall(), color, FontWeight::Bold);
    Theme::SetFrame(tag, 1.0f, color, 3.0f);
    tag->SetPadding(1.0f, 4.0f);
    tag->SetTooltip(check.tooltip);
    tag->layoutItem.SetFlexShrink(0);
    return tag;
}

// Opens a link of the message in the browser - web and mail addresses only,
// never a file: or javascript: target a message could carry. A bare
// "www.example.com" from plain text opens as https.
void OpenMessageLink(const std::string& href) {
    std::string lower = href;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0 ||
        lower.rfind("mailto:", 0) == 0)
        UltraCanvas::OpenURL(href);
    else if (lower.rfind("www.", 0) == 0)
        UltraCanvas::OpenURL("https://" + href);
}

// The HTML body's scroll view. The body is laid out at the width the reader
// can actually see: the pane's content width, less the vertical scrollbar's
// track while that bar is shown. Laid out at the full width (width: 100%), a
// tall message ran under the vertical bar - its right edge cut off - and the
// few hidden pixels raised a horizontal scrollbar as well. The body is laid
// out again only when the bar comes or goes, so that settles in one extra
// pass. Content that cannot reflow (a fixed-width table, a large picture) is
// still wider than that and still gets the horizontal bar.
//
// What is narrowed is `page`, a box around the HTML body that stands for the
// browser's viewport: every percentage the body's CSS carries resolves
// against it. Narrowing the body's own width was not enough - a newsletter
// with body { min-width: 100% } (Reddit's digest) measured that 100% against
// the whole pane, under the bar, and scrolled sideways by the bar's 12 px.
class BodyScrollView : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;

    std::shared_ptr<UltraCanvasUIElement> page;   // holds the HTML body

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasContainer::Arrange(finalRect, ctx);
        if (!page) return;
        // calc(100% - track) while the vertical bar is shown, 100% otherwise.
        const float gutter = verticalScrollbar->IsVisible()
                                 ? static_cast<float>(style.scrollbarStyle.trackSize) : 0.0f;
        const CSSLayout::Dimension& cur = page->size.width;
        if (cur.unit == CSSLayout::DimensionUnit::Percent && cur.value == 100.0f &&
            cur.offsetPx == -gutter)
            return;
        page->size.width = CSSLayout::Dimension::PctPlus(100.0f, -gutter);
        page->InvalidateSubtree();
        UltraCanvasContainer::Arrange(finalRect, ctx);
    }
};

// The plain-text body: a read-only text area whose links (web and mail
// addresses written in the text) work like the HTML view's links - drawn as
// links (the accent colour, underlined), the one under the pointer is
// reported (to the status line, or as a tooltip that follows the pointer
// along it) and a click on it opens it. A drag still selects text.
class PlainBodyArea : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;

    std::function<void(const std::string& href)> onLinkHovered;
    std::function<void(const std::string& href)> onLinkActivated;
    bool linkTooltips = false;

    bool OnEvent(const UCEvent& event) override {
        switch (event.type) {
            case UCEventType::MouseMove:
                Hover(Contains(event.pointer) ? LinkUnder(event.pointer) : std::string(),
                      event.pointerWindow);
                break;
            case UCEventType::MouseLeave:
                Hover(std::string(), event.pointerWindow);
                break;
            case UCEventType::MouseDown:
                pressedLink_ = event.button == UCMouseButton::Left && Contains(event.pointer)
                                   ? LinkUnder(event.pointer) : std::string();
                break;
            case UCEventType::MouseUp: {
                const std::string pressed = std::move(pressedLink_);
                pressedLink_.clear();
                const bool handled = UltraCanvasTextArea::OnEvent(event);
                // A click - pressed and released on the same link, nothing
                // selected by a drag - opens it.
                if (!pressed.empty() && event.button == UCMouseButton::Left &&
                    !HasSelection() && LinkUnder(event.pointer) == pressed && onLinkActivated) {
                    onLinkActivated(pressed);
                    return true;
                }
                return handled;
            }
            default:
                break;
        }
        return UltraCanvasTextArea::OnEvent(event);
    }

    // The links written in a line, drawn as links: what PlainLinkAt finds
    // is what LinkUnder reports and a click opens. The colour is the look's
    // accent, read whenever the line is laid out (InvalidateLineSpans on a
    // change of the look).
    std::vector<TextAreaLineSpan> GetLineSpans(int /*lineIndex*/,
                                               const std::string& lineText) override {
        std::vector<TextAreaLineSpan> spans;
        for (const auto& [start, end] : PlainLinkSpans(lineText)) {
            TextAreaLineSpan span;
            span.startByte = static_cast<int>(start);
            span.endByte = static_cast<int>(end);
            span.style = TokenStyle(Theme::Accent(), false, false, /*underline=*/true);
            spans.push_back(span);
        }
        return spans;
    }

    // Public for the look's follower in RenderBody.
    using UltraCanvasTextArea::InvalidateLineSpans;

    // The pointing hand over a link, as over a link in formatted mail.
    UCMouseCursor GetMouseCursor() const override {
        return hovered_.empty() ? UltraCanvasTextArea::GetMouseCursor() : UCMouseCursor::Hand;
    }

    // The link at a point of the area (as event.pointer gives it), or "".
    std::string LinkUnder(const Point2Di& pointer) {
        const LineColumnIndex hit = PosToLineColumn(pointer);
        if (!hit.IsValid()) return std::string();
        const std::string line = GetLine(hit.lineIndex);
        // Codepoint column → byte offset; past the end of the line is no link.
        std::size_t byte = 0;
        for (int cp = 0; cp < hit.columnIndex && byte < line.size(); ++cp) {
            ++byte;
            while (byte < line.size() && (static_cast<unsigned char>(line[byte]) & 0xC0) == 0x80)
                ++byte;
        }
        if (byte >= line.size()) return std::string();
        return PlainLinkAt(line, byte);
    }

private:
    std::string hovered_;
    std::string pressedLink_;

    void Hover(const std::string& href, const Point2Di& pointerWindow) {
        if (href == hovered_) {
            if (linkTooltips && !href.empty() &&
                (UltraCanvasTooltipManager::IsVisible() || UltraCanvasTooltipManager::IsPending()))
                UltraCanvasTooltipManager::UpdateTooltipPosition(pointerWindow);
            return;
        }
        hovered_ = href;
        if (onLinkHovered) onLinkHovered(href);
        if (!linkTooltips) return;
        if (!href.empty() && GetWindow())
            UltraCanvasTooltipManager::UpdateAndShowTooltip(GetWindow(), href, pointerWindow);
        else
            UltraCanvasTooltipManager::HideTooltip();
    }
};

std::string IconPath(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/" + name);
}

// Every label of a built HTML body, in reading order.
void CollectLabels(UltraCanvasContainer& box, std::vector<UltraCanvasLabel*>& labels) {
    for (const auto& child : box.GetChildren()) {
        if (auto* label = dynamic_cast<UltraCanvasLabel*>(child.get())) labels.push_back(label);
        else if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get())) CollectLabels(*inner, labels);
    }
}

// The link of a built HTML body at a window point, or "": the label under the
// point is asked for the link at that place of its text.
std::string LinkAtWindowPoint(UltraCanvasContainer& box, const Point2Di& windowPoint) {
    std::vector<UltraCanvasLabel*> labels;
    CollectLabels(box, labels);
    const Point2Df at(static_cast<float>(windowPoint.x), static_cast<float>(windowPoint.y));
    for (UltraCanvasLabel* label : labels) {
        if (!label->IsVisible() || label->GetTextLinks().empty()) continue;
        const Rect2Df b = label->GetBoundsInWindow();
        if (!b.Contains(at)) continue;
        const int link = label->LinkIndexAtPoint(Point2Di(windowPoint.x - static_cast<int>(b.x),
                                                          windowPoint.y - static_cast<int>(b.y)));
        if (link >= 0) return label->GetTextLinks()[static_cast<std::size_t>(link)].href;
    }
    return std::string();
}

std::string JoinAddresses(const std::vector<std::string>& v) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) { if (i) s += ", "; s += v[i]; }
    return s;
}

} // namespace

std::string FormatShortDate(int64_t epoch) {
    if (epoch <= 0) return "";
    std::time_t t = static_cast<std::time_t>(epoch);
    // In the reader's own time: a message sent at 23:30 yesterday evening
    // was not sent "today" because it is already tomorrow in Greenwich.
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%b %d, %Y %H:%M", &tm);
    return buf;
}

std::shared_ptr<UltraCanvasContainer> MessagePreview::Build() {
    root_ = CreateContainer("messagePreview", 0, 0, 0, 0);
    root_->layout.SetFlexColumn()
                 .SetFlexGap(Theme::kInnerGap)
                 .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // Actions row above the subject: Reply · Forward · Junk · Delete · More.
    actions_ = CreateContainer("prevActions", 0, 0, 0, 0);
    actions_->layout.SetFlexRow()
                    .SetFlexGap(Theme::kInnerGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    if (auto s = actions_->GetContainerStyle(); true) {
        s.autoShowScrollbars = false;   // chrome row: never fabricate a scrollbar
        actions_->SetContainerStyle(s);
    }
    root_->AddChild(actions_);
    actions_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // One styled action button (icon optional, tinted with the text colour).
    auto makeActionButton = [&](const std::string& id, const std::string& text,
                                const std::string& icon) {
        auto b = CreateButton(id, 0, 0, 84, 30, text);
        Theme::FitToLabel(b, 84);
        Theme::StyleSecondary(b);
        if (!icon.empty()) {
            b->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/" + icon));
            b->SetIconPosition(ButtonIconPosition::Left);
            b->SetIconSize(14, 14);
            b->SetIconSpacing(6);
            b->SetUseIconAsMask(true);
        }
        actions_->AddChild(b);
        b->layoutItem.SetFlexShrink(0);
        return b;
    };

    // Reply / Forward resolve the account's own identity for the quoted header.
    auto selfIdentity = [this](std::string& selfName, std::string& selfAddr) {
        for (const auto& a : accounts_)
            if (a.accountId == curAccount_) { selfName = a.displayName; selfAddr = a.email; }
    };

    // The message as a reply or forward sees it, with its pictures: the
    // message's own, and remote ones only when already loaded - composing
    // never fetches anything. Used while the reply is built, which happens
    // before the handler returns.
    auto source = [this]() {
        SourceMessage src = current_;
        src.image = [this](const std::string& url) -> std::vector<uint8_t> {
            switch (ClassifyImageSource(url, inlineImages_)) {
                case ImageSource::Embedded:
                    return ResolveEmbeddedImage(url, inlineImages_);
                case ImageSource::Remote:
                    if (auto it = remoteCache_.find(url); it != remoteCache_.end()) return it->second;
                    return {};
                case ImageSource::Other:
                    break;
            }
            return {};
        };
        return src;
    };

    // A draft kept on this computer: written on instead of answered.
    editBtn_ = makeActionButton("prevEditDraft", Tr("Edit"), "ultramail/edit.svg");
    editBtn_->onClick = [this]() { if (onEditDraft && hasMessage_) onEditDraft(curEnv_); };
    editBtn_->SetVisible(false);

    replyBtn_ = makeActionButton("prevReply", Tr("Reply"), "undo.svg");
    replyBtn_->onClick = [this, selfIdentity, source]() {
        if (!onReply || !hasMessage_) return;
        std::string selfName, selfAddr; selfIdentity(selfName, selfAddr);
        onReply(source(), selfName, selfAddr);
    };

    forwardBtn_ = makeActionButton("prevForward", TrC("mail", "Forward"), "redo.svg");
    forwardBtn_->onClick = [this, selfIdentity, source]() {
        if (!onForward || !hasMessage_) return;
        std::string selfName, selfAddr; selfIdentity(selfName, selfAddr);
        onForward(source(), selfName, selfAddr);
    };

    junkBtn_ = makeActionButton("prevJunk", TrC("mail", "Junk"), "circle-stop.svg");
    junkBtn_->onClick = [this]() { if (onJunk && hasMessage_) onJunk(curEnv_); };

    auto deleteBtn = makeActionButton("prevDelete", Tr("Delete"), "delete.svg");
    deleteBtn->onClick = [this]() { if (onDelete && hasMessage_) onDelete(curEnv_); };

    // "More" opens a popup menu with the less-frequent actions.
    moreBtn_ = makeActionButton("prevMore", Tr("More"), "");
    moreMenu_ = std::make_shared<UltraCanvasMenu>("prevMoreMenu", 0, 0, 200, 0);
    moreMenu_->SetMenuType(MenuType::PopupMenu);
    moreMenu_->AddItem(MenuItemData::Action(Tr("Mark as Unread"), [this]() {
        if (onMarkUnread && hasMessage_) onMarkUnread(curEnv_);
    }));
    moreMenu_->AddItem(MenuItemData::Action(Tr("View source"), [this]() {
        if (onViewSource && hasMessage_) onViewSource(current_.subject, curRaw_);
    }));
    UltraCanvasButton* moreRaw = moreBtn_.get();
    moreBtn_->onClick = [this, moreRaw]() {
        auto* win = moreRaw->GetWindow();
        if (!win || !moreMenu_) return;
        // Anchored to the button (window coordinates): under it, or above
        // it when there is no room below.
        Rect2Df b = moreRaw->GetBoundsInWindow();
        win->AddChild(moreMenu_);
        moreMenu_->OpenMenuAnchored(Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y),
                                            static_cast<int>(b.width), static_cast<int>(b.height)),
                                    *win, PopupElementSettings(), 0);
    };

    // Auto-height, word-wrapping subject: a long subject wraps to the pane
    // width and grows downward instead of overflowing horizontally (which drew
    // a scrollbar and painted over the header row). Never shrink it.
    subject_ = Theme::MakeText("prevSubject", Tr("Select a message"), kSubjectFont,
                               Theme::TextPrimary, FontWeight::Bold);
    subject_->SetWrap(TextWrap::WrapWord);
    root_->AddChild(subject_);
    subject_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // Header row: [avatar] from / to ........ date  [Reply]
    header_ = CreateContainer("prevHeader", 0, 0, 0, kHeaderHeight);
    auto& header = header_;
    header->layout.SetFlexRow()
                  .SetFlexGap(10)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    // Chrome row — never scroll (a long from/to must not fabricate a scrollbar).
    if (auto s = header->GetContainerStyle(); true) {
        s.autoShowScrollbars = false;
        header->SetContainerStyle(s);
    }

    avatarHost_ = CreateContainer("prevAvatarHost", 0, 0, kAvatarSide, kAvatarSide);
    avatarHost_->layout.SetFlexRow().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // A right-click on the badge opens the sender's menu (the badge itself is
    // rebuilt per message; its press reaches the host it sits in).
    avatarHost_->SetEventCallback([this](const UCEvent& event) {
        if (event.type != UCEventType::MouseDown || event.button != UCMouseButton::Right ||
            !hasMessage_)
            return false;
        ShowSenderMenu(event, /*withText=*/false, false, nullptr, nullptr);
        return true;
    });
    header->AddChild(avatarHost_);

    auto who = CreateContainer("prevWho", 0, 0, 0, 0);
    who->layout.SetFlexColumn()
               .SetFlexGap(1)
               .SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
               .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // Auto-height labels so each sizes to its own glyph line — a fixed-height
    // box cropped the second line regardless of the row height.
    from_ = Theme::MakeText("prevFrom", "", Theme::SizeBody(),
                            Theme::TextPrimary, FontWeight::Bold);
    to_   = Theme::MakeText("prevTo", "", Theme::SizeSecondary(),
                            Theme::TextSecondary);
    who->AddChild(from_);
    who->AddChild(to_);
    header->AddChild(who);
    who->layoutItem.SetFlexGrow(1);

    authRow_ = CreateContainer("prevAuth", 0, 0, 0, 0);
    authRow_->layout.SetFlexRow()
                    .SetFlexGap(4)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    header->AddChild(authRow_);
    authRow_->layoutItem.SetFlexShrink(0);

    date_ = Theme::MakeLine("prevDate", "", kHeaderLine, Theme::SizeSecondary(),
                            Theme::TextSecondary);
    date_->SetElementSize(Size2Df(kDateWidth, kHeaderLine));
    date_->SetAlignment(TextAlignment::Right);
    header->AddChild(date_);
    date_->layoutItem.SetFlexShrink(0);

    // The header's text can be selected and copied - a sender's address, the
    // subject - one selection running subject, from, to, date.
    headerSelection_ = std::make_shared<UltraCanvasTextSelection>();
    for (const auto& label : { subject_, from_, to_, date_ }) headerSelection_->AddLabel(*label);
    WireTextSelection(headerSelection_);

    root_->AddChild(header);
    header->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    rule_ = Theme::MakeDivider("prevRule");
    root_->AddChild(rule_);

    // The warning strip: hidden for ordinary mail, shown above the body when
    // the content scan found something worth stopping the reader for. It says
    // what and why — never "blocked", because the message is still readable.
    warning_ = CreateContainer("prevWarning", 0, 0, 0, 0);
    warning_->layout.SetFlexColumn()
                    .SetFlexGap(2)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    warning_->SetPadding(8.0f, 10.0f);
    warningTitle_ = Theme::MakeText("prevWarningTitle", "", Theme::SizeBody(),
                                    Theme::TrustScam, FontWeight::Bold);
    warningTitle_->SetWrap(TextWrap::WrapWord);
    warningText_ = Theme::MakeText("prevWarningText", "", Theme::SizeSecondary(),
                                   Theme::TextPrimary);
    warningText_->SetWrap(TextWrap::WrapWord);
    warning_->AddChild(warningTitle_);
    warning_->AddChild(warningText_);
    warningTitle_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    warningText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // "Add to contacts": shown for a "Re:" / "Fw:" from a stranger, which the
    // reader may know after all - once added, the warning goes.
    warningAddContact_ = CreateButton("prevWarningAddContact", 0, 0, 120, Theme::kControlHeight,
                                      Tr("Add to contacts"));
    Theme::FitToLabel(warningAddContact_, 120);
    Theme::StyleSecondary(warningAddContact_);
    warningAddContact_->SetTooltip(Tr("You know this sender: add them to your address book, "
                                      "and their replies are no longer flagged"));
    warningAddContact_->onClick = [this]() {
        if (onAddContact && hasMessage_ && !curEnv_.fromAddr.empty()) onAddContact(curEnv_);
    };
    warning_->AddChild(warningAddContact_);
    warningAddContact_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start).SetFlexShrink(0);
    warningAddContact_->SetVisible(false);
    root_->AddChild(warning_);
    warning_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    warning_->SetVisible(false);

    // The remote-images bar: hidden unless the HTML body references images on
    // the web that have not been loaded (see RenderBody / UpdateRemoteBar).
    // Text above, buttons below: the pane can be narrow and the sender's
    // address long, and a row would push the buttons out of sight.
    remoteBar_ = CreateContainer("prevRemoteBar", 0, 0, 0, 0);
    remoteBar_->layout.SetFlexColumn()
                      .SetFlexGap(6)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    remoteBar_->SetPadding(6.0f, 10.0f);
    Theme::SetFill(remoteBar_, Theme::Sidebar);
    Theme::SetFrame(remoteBar_, 1.0f, Theme::CardBorder, Theme::kControlRadius);
    remoteText_ = Theme::MakeText("prevRemoteText", "", Theme::SizeSecondary(),
                                  Theme::TextSecondary);
    remoteText_->SetWrap(TextWrap::WrapWord);
    remoteBar_->AddChild(remoteText_);
    remoteText_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    auto remoteButtons = CreateContainer("prevRemoteButtons", 0, 0, 0, Theme::kControlHeight);
    remoteButtons->layout.SetFlexRow()
                         .SetFlexGap(Theme::kInnerGap)
                         .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    remoteBar_->AddChild(remoteButtons);
    remoteShow_ = CreateButton("prevRemoteShow", 0, 0, 100, Theme::kControlHeight, Tr("Show images"));
    Theme::FitToLabel(remoteShow_, 100);
    Theme::StyleSecondary(remoteShow_);
    remoteShow_->onClick = [this]() { FetchRemoteImages(); };
    remoteButtons->AddChild(remoteShow_);
    remoteAlways_ = CreateButton("prevRemoteAlways", 0, 0, 120, Theme::kControlHeight,
                                 Tr("Always from this sender"));
    Theme::FitToLabel(remoteAlways_, 120);
    Theme::StyleSecondary(remoteAlways_);
    remoteAlways_->onClick = [this]() {
        if (onAlwaysAllowRemoteImages && !curEnv_.fromAddr.empty())
            onAlwaysAllowRemoteImages(curEnv_.fromAddr);
        FetchRemoteImages();
    };
    remoteButtons->AddChild(remoteAlways_);
    root_->AddChild(remoteBar_);
    remoteBar_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    remoteBar_->SetVisible(false);

    // The code bar: a one-time code the message carries (a sign-in code) and
    // a button that copies it. Hidden unless the body has a code that could
    // not be given a button where it stands - a plain-text mail, a code in
    // the middle of a sentence.
    codeBar_ = CreateContainer("prevCodeBar", 0, 0, 0, 0);
    codeBar_->layout.SetFlexRow()
                    .SetFlexGap(Theme::kInnerGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    codeBar_->SetPadding(6.0f, 10.0f);
    Theme::SetFill(codeBar_, Theme::Sidebar);
    Theme::SetFrame(codeBar_, 1.0f, Theme::CardBorder, Theme::kControlRadius);
    if (auto st = codeBar_->GetContainerStyle(); true) {
        st.autoShowScrollbars = false;
        codeBar_->SetContainerStyle(st);
    }
    auto codeCaption = Theme::MakeText("prevCodeCaption", Tr("Code"), Theme::SizeSecondary(),
                                       Theme::TextSecondary);
    codeBar_->AddChild(codeCaption);
    codeCaption->layoutItem.SetFlexShrink(0);
    codeText_ = Theme::MakeText("prevCodeText", "", Theme::SizeHeading(), Theme::TextPrimary,
                                FontWeight::Bold);
    codeText_->SetSelectable(true);
    codeBar_->AddChild(codeText_);
    codeText_->layoutItem.SetFlexShrink(0);
    codeCopy_ = CreateButton("prevCodeCopy", 0, 0, 80, Theme::kControlHeight, Tr("Copy"));
    Theme::FitToLabel(codeCopy_, 80);
    Theme::StyleSecondary(codeCopy_);
    codeCopy_->SetIcon(IconPath("copy.svg"));
    codeCopy_->SetIconPosition(ButtonIconPosition::Left);
    codeCopy_->SetIconSize(14, 14);
    codeCopy_->SetIconSpacing(6);
    codeCopy_->SetUseIconAsMask(true);
    codeCopy_->SetTooltip(Tr("Copy the code"));
    codeCopy_->onClick = [this]() {
        if (!codes_.empty()) CopyCode(codes_.front().code, codeCopy_.get());
    };
    codeBar_->AddChild(codeCopy_);
    root_->AddChild(codeBar_);
    codeBar_->layoutItem.SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    codeBar_->SetVisible(false);

    // Body host: takes the remaining height; RenderBody() fills it with either
    // a read-only text area (plain text) or the HTMLReader-built element tree.
    bodyHost_ = CreateContainer("prevBodyHost", 0, 0, 0, 0);
    bodyHost_->layout.SetFlexColumn()
                     .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // The body host IS the scroll view for a tall message, so it opts into
    // scrolling (containers do not scroll unless asked): the vertical bar is
    // auto, but never a horizontal one — HTML reflows to the width, and when
    // the vertical bar appears it must not fabricate horizontal overflow.
    if (auto s = bodyHost_->GetContainerStyle(); true) {
        s.autoShowScrollbars = true;
        s.autoShowHorizontalScrollbar = false;
        s.scrollbarStyle = ScrollbarStyle::Modern();   // thin and round, as the list's
        bodyHost_->SetContainerStyle(s);
    }
    // The body, and the attachments' column beside it when they are shown
    // at the right.
    bodyRow_ = CreateContainer("prevBodyRow", 0, 0, 0, 0);
    bodyRow_->layout.SetFlexRow()
                    .SetFlexGap(Theme::kInnerGap)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    if (auto s = bodyRow_->GetContainerStyle(); true) {
        s.autoShowScrollbars = false;   // the body host scrolls, not the row
        bodyRow_->SetContainerStyle(s);
    }
    root_->AddChild(bodyRow_);
    bodyRow_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    bodyRow_->AddChild(bodyHost_);
    bodyHost_->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // Attachment chips below the body (fixed height, hidden while empty), or
    // in a column at its right that scrolls when they do not fit.
    attachColumn_ = CreateContainer("prevAttachColumn", 0, 0, AttachmentStrip::ColumnWidth(), 0);
    if (auto s = attachColumn_->GetContainerStyle(); true) {
        s.autoShowScrollbars = true;
        s.autoShowHorizontalScrollbar = false;
        s.scrollbarStyle = ScrollbarStyle::Modern();
        attachColumn_->SetContainerStyle(s);
    }
    attachColumn_->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    attachmentStrip_.Build();
    PlaceAttachments();
    attachmentStrip_.onSaveAs = [this](const Attachment& a) {
        if (onSaveAttachment) onSaveAttachment(a);
    };
    attachmentStrip_.onOpen = [this](const Attachment& a) {
        if (onOpenAttachment) onOpenAttachment(a);
    };

    Clear();
    return root_;
}

void MessagePreview::SetAttachmentsRight(bool right) {
    if (right == attachmentsRight_) return;
    attachmentsRight_ = right;
    PlaceAttachments();
}

void MessagePreview::PlaceAttachments() {
    auto strip = attachmentStrip_.Container();
    if (!strip || !root_ || !bodyRow_ || !attachColumn_) return;
    if (UltraCanvasContainer* holder = strip->GetParentContainer()) holder->RemoveChild(strip);
    if (UltraCanvasContainer* holder = attachColumn_->GetParentContainer())
        holder->RemoveChild(attachColumn_);
    attachmentStrip_.SetVertical(attachmentsRight_);
    if (attachmentsRight_) {
        attachColumn_->AddChild(strip);
        bodyRow_->AddChild(attachColumn_);
    } else {
        root_->AddChild(strip);   // under the body row, the last row
    }
    SyncAttachmentColumn();
    root_->InvalidateLayout();
    root_->RequestRedraw();
}

void MessagePreview::SyncAttachmentColumn() {
    // The column goes with the chips: hidden while there are none.
    auto strip = attachmentStrip_.Container();
    if (attachColumn_ && strip) attachColumn_->SetVisible(attachmentsRight_ && strip->IsVisible());
}

void MessagePreview::ReRender() {
    if (!bodyHost_ || !hasMessage_) return;
    blockedRemote_.clear();
    RenderBody(lastBody_, lastIsHtml_);
    FetchTrustedHostImages();
    UpdateRemoteBar();
}

void MessagePreview::RenderBody(const std::string& body, bool isHtml) {
    if (!bodyHost_) return;
    if (&body != &lastBody_) lastBody_ = body;
    lastIsHtml_ = isHtml;
    std::optional<Trace::Stage> step;
    step.emplace("Remove the last message's body", 0);
    bodyHost_->ClearChildren();
    bodySelection_.reset();
    // The links the reader can check before clicking one.
    step.emplace("Links in the message, for the status line", 0);
    if (onLinksShown) onLinksShown(ExtractLinks(body, isHtml));
    step.reset();

    // Settings > Reading > "as plain text": no layout and nothing fetched.
    if (isHtml && showHtml) {
        // Full render through the HTMLReader element builder: the CSSLayout
        // engine measures and lays out a native UltraCanvas tree (containers +
        // Pango-markup labels + images).
        HTML::BuildOptions opts;
        opts.style.baseFontSizePx = bodyFontSizePx;   // 12px ≈ the 9pt UI font
        opts.enableImages = true;
        // @media queries (a newsletter's side-by-side columns from 480px up)
        // are answered for the pane the message is shown in.
        if (bodyHost_->GetWidth() > 0.f) opts.viewportWidth = bodyHost_->GetWidth();
        // Embedded images from the message; remote ones only once loaded.
        opts.resourceLoader = [this](const std::string& src) { return LoadBodyImage(src); };
        // Links open in the browser (web and mail addresses only - never a
        // file: or javascript: target a message could carry).
        opts.onLinkActivated = [this](const std::string& href) { ActivateLink(href); };
        opts.onLinkHovered = [this](const std::string& href) {
            if (onLinkHovered) onLinkHovered(href);
        };
        opts.linkTooltips = linkTooltips;
        // A right-click on a linked picture (a newsletter's button): the text
        // menu with Copy link, Copy and Select All acting on the body's text.
        opts.onLinkedImageContextMenu = [this](const std::string& href, const UCEvent& event) {
            std::weak_ptr<UltraCanvasTextSelection> weak = bodySelection_;
            ShowTextMenu(event, bodySelection_ && bodySelection_->HasSelection(),
                         [weak]() { if (auto s = weak.lock()) s->CopyToClipboard(); },
                         [weak]() { if (auto s = weak.lock()) s->SelectAll(); }, href);
        };
        // The text can be selected across the whole body and copied.
        opts.selectableText = true;
        HTML::ElementBuilder builder;
        step.emplace("HTML body (" + std::to_string(body.size() / 1024) +
                     " KB): elements, styles, pictures", 0);
        HTML::BuildResult r = builder.Build(body, opts);
        step.reset();
        if (r.root) {
            bodySelection_ = r.textSelection;
            if (bodySelection_) WireTextSelection(bodySelection_);
            // Host the tree in a dedicated scroll container (the proven pattern
            // from UltraCanvasEBookViewer): a plain container sized by the flex
            // column, holding r.root with no stretch/size/grow. It clips and
            // scrolls; the tree measures at the container width and takes its
            // natural height — so the body sits below the header (no overlap)
            // and scrolls vertically when tall. The builder disables the tree's
            // own scrollbars precisely so the host scrolls instead.
            auto scroll = std::make_shared<BodyScrollView>("prevBodyScroll", 0, 0, 0, 0);
            scroll->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            // A deliberate scroll view, so it opts in (containers do not
            // scroll unless asked): the vertical bar for a tall message, and a
            // horizontal one too, so content that genuinely cannot reflow
            // (fixed-width tables, large images) can be scrolled to instead of
            // being clipped.
            {
                ContainerStyle scrollStyle = scroll->GetContainerStyle();
                scrollStyle.autoShowScrollbars = true;
                scrollStyle.scrollbarStyle = ScrollbarStyle::Modern();
                scroll->SetContainerStyle(scrollStyle);
            }
            // Give the body a definite width so it reflows to the pane rather
            // than laying out over-wide (responsive emails fill the pane). It
            // sits in a page box the scroll view narrows by the vertical bar
            // once that is shown, so its own percentages (width, min-width)
            // stay beside the bar too.
            auto page = std::make_shared<UltraCanvasContainer>("prevBodyPage", 0, 0, 0, 0);
            page->size.width = CSSLayout::Dimension::Pct(100.0f);
            // The message's own page: its colours are the sender's, made for
            // the white page a mail program shows them on - so the page stays
            // white, and on a dark look it is a framed sheet with a margin of
            // its own inside the dark pane rather than text in the sender's
            // dark grey on the dark ground. A mail with a background of its
            // own paints it over the page.
            Theme::Follow(page, "paper", [](UltraCanvasContainer& p) {
                const bool dark = Theme::Dark();
                p.SetBackgroundColor(Colors::White);
                p.SetBorders(dark ? 1.0f : 0.0f, dark ? Theme::CardBorder() : Colors::Transparent,
                             dark ? Theme::kControlRadius : 0.0f);
                const float margin = dark ? 12.0f : 0.0f;
                p.SetPadding(margin, margin, margin, margin);
                p.InvalidateLayout();
                p.RequestRedraw();
            });
            r.root->size.width = CSSLayout::Dimension::Pct(100.0f);
            page->AddChild(r.root);
            scroll->page = page;
            bodyHost_->AddChild(scroll);
            scroll->AddChild(page);
            scroll->ScrollToVertical(0);
            // One-time codes: a paragraph (label) at a time.
            std::vector<UltraCanvasLabel*> labels;
            CollectLabels(*r.root, labels);
            std::vector<std::string> blocks;
            blocks.reserve(labels.size());
            for (UltraCanvasLabel* label : labels) {
                // The rendered text needs the window's render context; a body
                // shown before the pane is in a window reads the markup.
                std::string text = label->GetRenderedText();
                if (text.empty() && !label->GetText().empty())
                    text = HTML::ExtractPlainText(label->GetText());
                blocks.push_back(std::move(text));
            }
            ShowOneTimeCodes(blocks, labels);
            return;
        }
        // Fall through to a text area if the build produced nothing.
    }

    // The text area is sized by the host's flex column, so it follows the pane.
    step.emplace("Plain-text body (" + std::to_string(body.size() / 1024) + " KB)", 0);
    auto text = std::make_shared<PlainBodyArea>("prevBodyText", 0, 0, 0, 0);
    text->onLinkHovered = [this](const std::string& href) {
        if (onLinkHovered) onLinkHovered(href);
    };
    text->onLinkActivated = [this](const std::string& href) { ActivateLink(href); };
    text->linkTooltips = linkTooltips;
    // Copy and Select All on a right-click, as over the HTML body. The text
    // area is reached weakly from the menu, which may outlive it.
    text->onContextMenu = [this, area = text.get()](const UCEvent& event) {
        std::weak_ptr<UltraCanvasUIElement> weak = area->weak_from_this();
        auto withArea = [weak](std::function<void(UltraCanvasTextArea&)> action) {
            return [weak, action]() {
                if (auto a = std::dynamic_pointer_cast<UltraCanvasTextArea>(weak.lock())) action(*a);
            };
        };
        ShowTextMenu(event, area->HasSelection(),
                     withArea([](UltraCanvasTextArea& a) { a.CopySelection(); }),
                     withArea([](UltraCanvasTextArea& a) { a.SelectAll(); }),
                     area->LinkUnder(event.pointer));
        return true;
    };
    text->SetReadOnly(true);
    text->SetEditingMode(TextAreaEditingMode::PlainText);
    text->SetWordWrap(true);
    Theme::StyleTextArea(text, /*bordered=*/false);
    // The links in the new look's accent.
    Theme::Follow(text, "links", [](PlainBodyArea& a) { a.InvalidateLineSpans(); });
    {
        // The message list's scrollbar (ScrollbarStyle::Modern), not the text
        // area's classic 15px square one.
        const ScrollbarStyle modern = ScrollbarStyle::FromTheme(UltraCanvasTheme::Current(),
                                                                ScrollbarStyle::Modern());
        auto& ts = text->GetStyle();
        ts.scrollbarWidth        = modern.trackSize;
        ts.scrollbarCornerRadius = static_cast<float>(modern.thumbCornerRadius);
        ts.scrollbarThumbInset   = 0;
        ts.scrollbarTrackColor   = modern.trackColor;
        ts.scrollbarColor        = modern.thumbColor;
    }
    text->SetText(isHtml ? HTML::ExtractPlainText(body, HTML::PlainTextLayout::Lines) : body);
    bodyHost_->AddChild(text);
    text->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    // One-time codes: a line at a time.
    std::vector<std::string> lines;
    const std::string& shown = text->GetText();
    for (std::size_t from = 0; from <= shown.size();) {
        std::size_t to = shown.find('\n', from);
        if (to == std::string::npos) to = shown.size();
        lines.push_back(shown.substr(from, to - from));
        from = to + 1;
    }
    ShowOneTimeCodes(lines, {});
}

void MessagePreview::ShowTextMenu(const UCEvent& event, bool canCopy,
                                  std::function<void()> copy, std::function<void()> selectAll,
                                  const std::string& link) {
    UltraCanvasWindowBase* window = root_ ? root_->GetWindow() : nullptr;
    if (!window) return;
    textMenu_ = std::make_shared<UltraCanvasMenu>("prevTextMenu", 0, 0, 180, 0);
    textMenu_->SetMenuType(MenuType::PopupMenu);
    // Over a link: its address, as the message wrote it, for pasting elsewhere.
    if (!link.empty()) {
        textMenu_->AddItem(MenuItemData::Action(Tr("Copy link"), [link]() { SetClipboardText(link); }));
        textMenu_->AddItem(MenuItemData::Separator());
    }
    MenuItemData copyItem = MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C", std::move(copy));
    copyItem.enabled = canCopy;
    textMenu_->AddItem(copyItem);
    textMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Select All"), "Ctrl+A", std::move(selectAll)));
    textMenu_->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
}

bool MessagePreview::PointerOnSender(const Point2Di& p) const {
    for (const UltraCanvasUIElement* e : { static_cast<const UltraCanvasUIElement*>(from_.get()),
                                           static_cast<const UltraCanvasUIElement*>(avatarHost_.get()) }) {
        if (!e) continue;
        const Rect2Df b = e->GetBoundsInWindow();
        if (p.x >= b.x && p.x < b.x + b.width && p.y >= b.y && p.y < b.y + b.height) return true;
    }
    return false;
}

void MessagePreview::ShowSenderMenu(const UCEvent& event, bool withText, bool canCopy,
                                    std::function<void()> copy, std::function<void()> selectAll) {
    UltraCanvasWindowBase* window = root_ ? root_->GetWindow() : nullptr;
    if (!window) return;
    textMenu_ = std::make_shared<UltraCanvasMenu>("prevSenderMenu", 0, 0, 220, 0);
    textMenu_->SetMenuType(MenuType::PopupMenu);
    // Whose message this is, as the menu's title, as in the message list.
    if (!curEnv_.fromAddr.empty()) {
        textMenu_->AddItem(MenuItemData::Header(curEnv_.fromAddr));
        textMenu_->AddItem(MenuItemData::Separator());
    }
    if (senderMenuItems)
        for (auto& item : senderMenuItems(curEnv_)) textMenu_->AddItem(item);
    if (withText) {
        textMenu_->AddItem(MenuItemData::Separator());
        MenuItemData copyItem = MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C", std::move(copy));
        copyItem.enabled = canCopy;
        textMenu_->AddItem(copyItem);
        textMenu_->AddItem(MenuItemData::ActionWithShortcut(Tr("Select All"), "Ctrl+A",
                                                            std::move(selectAll)));
    }
    textMenu_->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
}

void MessagePreview::WireTextSelection(const std::shared_ptr<UltraCanvasTextSelection>& selection) {
    // Raw here - the selection holds these callbacks - and weak in the menu,
    // which can outlive the body the selection belongs to.
    UltraCanvasTextSelection* raw = selection.get();
    selection->onContextMenu = [this, raw](const UCEvent& event) {
        std::weak_ptr<UltraCanvasTextSelection> weak = raw->weak_from_this();
        auto copy = [weak]() { if (auto s = weak.lock()) s->CopyToClipboard(); };
        auto selectAll = [weak]() { if (auto s = weak.lock()) s->SelectAll(); };
        // On the sender's name: the sender's menu, Copy and Select All in it.
        if (raw == headerSelection_.get() && hasMessage_ && PointerOnSender(event.pointerWindow))
            ShowSenderMenu(event, /*withText=*/true, raw->HasSelection(), copy, selectAll);
        else if (raw == bodySelection_.get() && bodyHost_)
            ShowTextMenu(event, raw->HasSelection(), copy, selectAll,
                         LinkAtWindowPoint(*bodyHost_, event.pointerWindow));
        else
            ShowTextMenu(event, raw->HasSelection(), copy, selectAll);
    };
    // One highlight at a time, as on a web page: selecting in the header lets
    // go of the body's selection, and the other way round.
    selection->onSelectionChanged = [this, raw]() {
        if (!raw->HasSelection()) return;
        for (UltraCanvasTextSelection* other : { headerSelection_.get(), bodySelection_.get() })
            if (other && other != raw) other->ClearSelection();
    };
}

namespace {
// A copy button as it was before it copied: the quiet button, its copy icon
// and, the bar's, the word "Copy".
void RestoreCopyButton(const std::shared_ptr<UltraCanvasButton>& button) {
    if (!button) return;
    button->SetIcon(IconPath("copy.svg"));
    if (!button->GetText().empty()) button->SetText(Tr("Copy"));
    Theme::RestyleButton(button, &Theme::SecondaryButton);
}
} // namespace

void MessagePreview::ShowOneTimeCodes(const std::vector<std::string>& blocks,
                                      const std::vector<UltraCanvasLabel*>& labels) {
    // The envelope's subject: Show renders the body before it fills current_.
    codes_ = hasMessage_ ? FindOneTimeCodes(DisplayHeader(curEnv_.subject), blocks)
                         : std::vector<OneTimeCode>{};
    bool placed = false;
    for (std::size_t n = 0; n < codes_.size(); ++n) {
        const OneTimeCode& code = codes_[n];
        if (!code.standalone || code.block < 0 || static_cast<std::size_t>(code.block) >= labels.size())
            continue;
        UltraCanvasLabel* label = labels[static_cast<std::size_t>(code.block)];
        UltraCanvasContainer* box = label ? label->GetParentContainer() : nullptr;
        if (!box) continue;
        // Only a box the code has to itself (a background picture aside): the
        // button sits inside it, at its right edge.
        bool alone = true;
        for (const auto& child : box->GetChildren())
            if (child.get() != label && child->layoutItem.positionType != CSSLayout::PositionType::Absolute)
                alone = false;
        if (!alone) continue;

        constexpr float kSide = 26.0f;
        auto button = CreateButton("prevCodeCopy" + std::to_string(n), 0, 0, kSide, kSide, "");
        Theme::StyleSecondary(button);
        button->SetIcon(IconPath("copy.svg"));
        button->SetIconPosition(ButtonIconPosition::Center);
        button->SetIconSize(14, 14);
        button->SetUseIconAsMask(true);
        button->SetTooltip(TrF("Copy the code {0}", code.shown));
        // Out of the flow, centred on the box's right edge; the box keeps
        // room for it so a code that fills the box is not covered.
        CSSLayout::Position at;
        at.right = CSSLayout::Dimension::Px(6.0f);
        at.top = CSSLayout::Dimension::PctPlus(50.0f, -kSide / 2.0f);
        button->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(at);
        box->SetPadding(box->GetPaddingTop(), box->GetPaddingRight() + kSide + 8.0f,
                        box->GetPaddingBottom(), box->GetPaddingLeft());
        button->onClick = [this, b = button.get(), value = code.code]() { CopyCode(value, b); };
        box->AddChild(button);
        placed = true;
    }
    if (!codeBar_) return;
    const bool bar = !codes_.empty() && !placed;
    if (bar) codeText_->SetText(codes_.front().shown);
    if (codeCopy_) {
        // Another message: the bar's button is not green from a copy of the last one's code.
        codeCopy_->SetText(Tr("Copy"));
        RestoreCopyButton(codeCopy_);
    }
    codeBar_->SetVisible(bar);
}

void MessagePreview::CopyCode(const std::string& code, UltraCanvasButton* button) {
    SetClipboardText(code);
    if (!button) return;
    auto shared = std::dynamic_pointer_cast<UltraCanvasButton>(button->shared_from_this());
    if (!shared) return;
    // A button still green from an earlier copy turns back first.
    if (auto earlier = copiedButton_.lock(); earlier && earlier != shared) RestoreCopyButton(earlier);
    copiedButton_ = shared;
    const uint64_t serial = ++*copySerial_;
    // Done, as UltraFiler's icon menu says it: the button turns green with a
    // white check mark (and "Copied") for a moment, then is the copy button again.
    shared->SetIcon(IconPath("clipboard/check.svg"));
    if (!shared->GetText().empty()) shared->SetText(Tr("Copied"));
    Theme::RestyleButton(shared, &Theme::DoneButton);
    std::weak_ptr<UltraCanvasButton> weak = shared;
    std::weak_ptr<uint64_t> serials = copySerial_;
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        app->StartTimer(1500, false, [weak, serials, serial](TimerId) {
            // A later copy has taken over: it turned this button back already.
            if (auto now = serials.lock(); now && *now != serial) return;
            RestoreCopyButton(weak.lock());
        });
    }
}

void MessagePreview::ActivateLink(const std::string& href) {
    std::string lower = href.substr(0, 7);
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "mailto:" && onComposeTo) {
        std::string selfName, selfAddr;
        for (const auto& a : accounts_)
            if (a.accountId == curAccount_) { selfName = a.displayName; selfAddr = a.email; }
        onComposeTo(selfName, selfAddr, href);
        return;
    }
    // A web link of a message the warning strip warns of asks first.
    std::string scheme = href.substr(0, 8);
    for (char& c : scheme) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool web = scheme.rfind("http://", 0) == 0 || scheme.rfind("https://", 0) == 0 ||
                     scheme.rfind("www.", 0) == 0;
    if (web && linkCaution_) {
        ConfirmSuspiciousLink(href);
        return;
    }
    OpenMessageLink(href);
}

std::vector<uint8_t> MessagePreview::LoadBodyImage(const std::string& src) {
    switch (ClassifyImageSource(src, inlineImages_)) {
        case ImageSource::Embedded:
            return ResolveEmbeddedImage(src, inlineImages_);
        case ImageSource::Remote:
            if (auto it = remoteCache_.find(src); it != remoteCache_.end()) return it->second;
            blockedRemote_.insert(src);
            return {};
        case ImageSource::Other:
            break;
    }
    return {};
}

void MessagePreview::UpdateRemoteBar() {
    if (!remoteBar_) return;
    const bool show = hasMessage_ && !blockedRemote_.empty() && !remoteAllowed_;
    remoteBar_->SetVisible(show || fetchingRemote_);
    if (!show && !fetchingRemote_) return;
    if (fetchingRemote_) {
        remoteText_->SetText(Tr("Loading images\xE2\x80\xA6"));
        remoteShow_->SetVisible(false);
        remoteAlways_->SetVisible(false);
        return;
    }
    std::string text = TrN("{n} image is on the web and not loaded, so the sender cannot see that you "
                           "opened this message.",
                           "{n} images are on the web and not loaded, so the sender cannot see that you "
                           "opened this message.", static_cast<int64_t>(blockedRemote_.size()));
    if (remoteDangerous_) text += " " + Tr("This message looks suspicious.");
    remoteText_->SetText(text);
    remoteShow_->SetVisible(true);
    // Never offer to trust a sender whose message looks like spam or a scam.
    remoteAlways_->SetVisible(!remoteDangerous_ && !curEnv_.fromAddr.empty());
    if (!remoteDangerous_ && !curEnv_.fromAddr.empty())
        remoteAlways_->SetText(TrF("Always from {0}", SenderLists::Normalize(curEnv_.fromAddr)));
}

void MessagePreview::FetchTrustedHostImages() {
    if (remoteAllowed_ || remoteDangerous_ || !remoteImageHostTrusted ||
        blockedRemote_.empty())
        return;
    std::vector<std::string> urls;
    for (const auto& u : blockedRemote_)
        if (remoteImageHostTrusted(u)) urls.push_back(u);
    if (!urls.empty()) FetchSomeRemoteImages(urls);
}

void MessagePreview::FetchSomeRemoteImages(const std::vector<std::string>& urls) {
    if (fetchingRemote_ || urls.empty()) return;
    fetchingRemote_ = true;
    UpdateRemoteBar();
    const uint64_t token = showToken_;
    StartWorker([this, urls, token]() {
        auto results = std::make_shared<std::map<std::string, std::vector<uint8_t>>>();
        for (const auto& src : urls) {
            const std::string url = src.rfind("//", 0) == 0 ? "https:" + src : src;
            UltraNetHttpOptions options;
            options.timeoutMs = 15000;
            options.connectTimeoutMs = 8000;
            options.maxReceiveSize = 5 * 1024 * 1024;
            UltraNetResponse response;
            if (UltraNet_HttpGet(url, response, options) && response.statusCode >= 200 &&
                response.statusCode < 300 && !response.body.empty())
                (*results)[src] = std::move(response.body);
            else
                (*results)[src] = {};
        }
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, results, token]() {
            fetchingRemote_ = false;
            if (remoteCache_.size() + results->size() > 400) remoteCache_.clear();
            for (auto& [src, bytes] : *results) remoteCache_[src] = std::move(bytes);
            if (token != showToken_) return;
            // The others stay blocked: the new render lists them again.
            blockedRemote_.clear();
            RenderBody(curHtml_, true);
            UpdateRemoteBar();
        });
    });
}

void MessagePreview::FetchRemoteImages() {
    if (fetchingRemote_ || blockedRemote_.empty()) return;
    // At most this many per message: a newsletter rarely has more, and a
    // message with hundreds is not one to fetch blindly.
    constexpr std::size_t kMaxImages = 60;
    std::vector<std::string> urls;
    for (const auto& u : blockedRemote_) {
        if (urls.size() >= kMaxImages) break;
        urls.push_back(u);
    }
    fetchingRemote_ = true;
    UpdateRemoteBar();
    const uint64_t token = showToken_;
    StartWorker([this, urls, token]() {
        auto results = std::make_shared<std::map<std::string, std::vector<uint8_t>>>();
        for (const auto& src : urls) {
            const std::string url = src.rfind("//", 0) == 0 ? "https:" + src : src;
            UltraNetHttpOptions options;
            options.timeoutMs = 15000;
            options.connectTimeoutMs = 8000;
            options.maxReceiveSize = 5 * 1024 * 1024;   // an image, not a download
            UltraNetResponse response;
            if (UltraNet_HttpGet(url, response, options) && response.statusCode >= 200 &&
                response.statusCode < 300 && !response.body.empty())
                (*results)[src] = std::move(response.body);
            else
                (*results)[src] = {};   // tried: do not ask again for this message
        }
        auto* app = UltraCanvas::UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, results, token]() {
            fetchingRemote_ = false;
            if (remoteCache_.size() + results->size() > 400) remoteCache_.clear();
            for (auto& [src, bytes] : *results) remoteCache_[src] = std::move(bytes);
            if (token != showToken_) return;          // another message is on screen
            blockedRemote_.clear();
            remoteAllowed_ = true;                   // for this message, from now on
            RenderBody(curHtml_, true);
            UpdateRemoteBar();
        });
    });
}

MessageSecurity MessagePreview::SecurityFor(const MessageEnvelope& env,
                                            const std::string& raw) {
    MessageSecurity sec;
    if (store_) store_->GetSecurity(env.accountId, env.folder, env.uid, sec);
    if (raw.empty()) return sec;
    bool changed = false;

    // First read of this message: scan the cached body once and keep the
    // verdict, so the list can colour the row without parsing every .eml.
    // Also when the stored verdict came from older rules (kThreatRulesRevision):
    // what an earlier version let through is judged again.
    const bool scanNow = !sec.Scanned() || sec.scannedAt < kThreatRulesRevision;
    if (scanNow) {
        const ThreatReport report = ScanRawMessage(raw);
        sec.level  = report.level;
        sec.score  = report.score;
        sec.bulk   = report.bulk;
        sec.reason = report.Summary();
        sec.verifiedDomain = report.verifiedDomain;
        sec.verifiedBy     = report.verifiedBy;
        sec.findings       = report.Codes();
        sec.scannedAt = static_cast<int64_t>(std::time(nullptr));
        changed = true;
    }
    // And its attachment count, for the list's paperclip, when the body was
    // downloaded before counts were kept.
    if (sec.attachments < 0) {
        sec.attachments = MimeCodec::CountAttachments(raw);
        changed = true;
    }
    // The reasons were written in the language of the day the message was
    // scanned. Where the reader is told them - the warning strip, the link
    // question - they are written again in today's, from a fresh scan that
    // came to the same findings (so the text never tells another verdict
    // than the badge). Only for a message that warns: the cost is a scan.
    if (!scanNow && sec.level >= ThreatLevel::Suspicious && !sec.reason.empty()) {
        const ThreatReport fresh = ScanRawMessage(raw);
        if (fresh.Codes() == sec.findings && fresh.Summary() != sec.reason) {
            sec.reason = fresh.Summary();
            changed = true;
        }
    }
    if (!changed) return sec;
    if (store_) store_->SetSecurity(env.accountId, env.folder, env.uid, sec);
    if (onSecurityScanned) onSecurityScanned(env, sec);
    return sec;
}

namespace {

// Text for the warning strip's label, which reads Pango markup: <, > and &
// written as entities.
std::string WarningMarkup(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;";  break;
            case '>': out += "&gt;";  break;
            default:  out += ch;      break;
        }
    }
    return out;
}

bool IsHostChar(char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '.' ||
           (static_cast<unsigned char>(ch) & 0x80);
}

// Whether text[at, at + len) is a whole host name, not part of a longer one:
// "woo.com" is not inside "mywoo.com" or "trk.woo.com", but is in "woo.com." at
// the end of a sentence.
bool WholeHost(const std::string& text, std::size_t at, std::size_t len) {
    if (at > 0 && IsHostChar(text[at - 1])) return false;
    const std::size_t end = at + len;
    if (end >= text.size() || !IsHostChar(text[end])) return true;
    return text[end] == '.' && (end + 1 >= text.size() || !IsHostChar(text[end + 1]));
}

// `text` as markup, with every occurrence of the domains in `domains` bold and
// in `colour` - the names the reader should compare stand out of the sentence.
std::string HighlightDomains(const std::string& text, std::vector<std::string> domains,
                             const Color& colour) {
    domains.erase(std::remove_if(domains.begin(), domains.end(),
                                 [](const std::string& d) { return d.empty(); }),
                  domains.end());
    // The longest first, so "trk.woo.com" is not cut at a shorter "woo.com".
    std::sort(domains.begin(), domains.end(),
              [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    const std::string open = "<span foreground=\"" + colour.ToHexString() + "\"><b>";
    std::string out;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t best = std::string::npos;
        std::size_t bestLen = 0;
        for (const std::string& d : domains) {
            std::size_t at = text.find(d, pos);
            while (at != std::string::npos && !WholeHost(text, at, d.size()))
                at = text.find(d, at + 1);
            if (at != std::string::npos && (at < best || (at == best && d.size() > bestLen))) {
                best = at;
                bestLen = d.size();
            }
        }
        if (best == std::string::npos) break;
        out += WarningMarkup(text.substr(pos, best - pos));
        out += open + WarningMarkup(text.substr(best, bestLen)) + "</b></span>";
        pos = best + bestLen;
    }
    if (pos < text.size()) out += WarningMarkup(text.substr(pos));
    return out;
}

} // namespace

void MessagePreview::ShowSecurityWarning(const SenderStatus& status,
                                         const MessageSecurity& security,
                                         const std::string& raw) {
    linkCaution_.reset();
    if (!warning_ || !warningTitle_ || !warningText_) return;
    // A "Re:" / "Fw:" from someone the reader never wrote to: they may know
    // the sender after all, and say so by adding them.
    const bool strangerReply = security.HasFinding("unsolicited-reply");
    if (warningAddContact_)
        warningAddContact_->SetVisible(strangerReply && !status.inAddressBook && onAddContact &&
                                       !curEnv_.fromAddr.empty());

    const bool romance = security.HasFinding("romance-scam");
    const bool loan = security.HasFinding("loan-offer-fraud");
    const bool counterfeit = security.HasFinding("counterfeit-goods");
    const bool seoOffer = security.HasFinding("seo-solicitation");
    const bool lookalike = security.HasFinding("sender-domain-lookalike") ||
                           security.HasFinding("government-impersonation");
    // An .html "invoice": the page opens in the browser, outside the reader.
    const bool webPage = security.HasFinding("attachment-web-page") ||
                         security.HasFinding("attachment-active-page");
    const bool cryptoScam = security.HasFinding("crypto-wallet-secret") ||
                            security.HasFinding("crypto-payment-demand") ||
                            security.HasFinding("crypto-investment-lure");
    const bool crypto = cryptoScam || security.HasFinding("crypto-content");
    // Blocked by the reader (the sender menu): marked as spam for that alone,
    // or with the scan's own reasons beside it.
    const bool blocked = security.HasFinding("blocked-sender");
    const bool onlyBlocked = blocked && security.findings == "blocked-sender";
    const std::string cryptoAdvice =
        Tr("A crypto payment cannot be called back: whoever receives it keeps it. No genuine "
           "wallet, exchange or help desk asks for your recovery phrase (seed phrase) or "
           "private key, and no genuine investment guarantees a profit. Never send crypto to "
           "someone you only know from email or the internet.");

    // Only the two verdicts worth interrupting a reader for. Advertisements and
    // unknown senders are the badge's business, not a banner's - except that
    // any mail about crypto gets a word of caution, whoever sent it.
    if (!status.Dangerous()) {
        if (!crypto || !warningStrip_.cryptoCaution) {
            warning_->SetVisible(false);
            return;
        }
        warningText_->SetTextIsMarkup(false);
        Theme::SetFill(warning_, Theme::TrustSpamSoft);
        Theme::SetFrame(warning_, 1.0f, Theme::TrustSpam, Theme::kControlRadius);
        Theme::SetInk(warningTitle_, Theme::TrustSpam);
        warningTitle_->SetText("\xE2\x9A\xA0 " + Tr("Caution: this message is about cryptocurrency"));
        warningText_->SetText(cryptoAdvice);
        warning_->SetVisible(true);
        return;
    }

    // A dangerous message whose button leads off the sender's own domain is
    // what phishing looks like: say so plainly, and show both domains so the
    // reader can see the mismatch for themselves rather than take our word.
    // Only on the scan's own verdict: a newsletter that is merely sitting in
    // Junk links to its tracking domain too, and is not phishing for that.
    DomainMismatch mismatch;
    if (security.level >= ThreatLevel::Suspicious && GetThreatScanOptions().phishing)
        mismatch = FindDomainMismatchInRaw(raw);
    const bool phishing = mismatch.found;

    // Settings > Display > Email warnings: the strip for the kind told (the
    // same order as the title below) may be switched off. The badge still says.
    const bool kindShown = romance                         ? warningStrip_.romance
                         : counterfeit                     ? warningStrip_.scam
                         : phishing || lookalike || webPage ? warningStrip_.phishing
                         : cryptoScam                      ? warningStrip_.cryptoScam
                         : loan                            ? warningStrip_.loan
                         : status.cls == SenderClass::Scam ? warningStrip_.scam
                                                           : warningStrip_.suspicious;
    if (!kindShown) {
        warning_->SetVisible(false);
        return;
    }

    // The scam the scan named comes first: a love letter that links to a
    // "verification" site is a romance scam, and is told as one.
    const bool scam = status.cls == SenderClass::Scam || phishing;
    const Color accent = scam ? Theme::TrustScam() : Theme::TrustSpam();   // the markup's
    Theme::SetFill(warning_, scam ? Theme::TrustScamSoft : Theme::TrustSpamSoft);
    Theme::SetFrame(warning_, 1.0f, scam ? Theme::TrustScam : Theme::TrustSpam, Theme::kControlRadius);
    Theme::SetInk(warningTitle_, scam ? Theme::TrustScam : Theme::TrustSpam);
    const std::string what = romance                ? Tr("romance scam")
                           : counterfeit            ? Tr("counterfeit goods")
                           : seoOffer && !phishing  ? Tr("spam")
                           : strangerReply && !phishing && !webPage && !lookalike
                                                    ? Tr("fraud")
                           : phishing || lookalike || webPage ? Tr("phishing")
                           : cryptoScam ? Tr("cryptocurrency scam")
                           : loan       ? Tr("loan scam")
                           : std::string();
    const std::string verdict =
        !what.empty() ? (scam ? TrF("Warning: This is likely a {0}* email!", what)
                              : TrF("Warning: This may be a {0}* email!", what))
        : status.cls == SenderClass::Scam
              ? Tr("This message looks like a scam or phishing attempt")
        : blocked ? Tr("You blocked this sender")
              : Tr("Parts of this message do not add up");
    warningTitle_->SetText(std::string("\xE2\x9A\xA0 ") + verdict);

    // The strip's text is markup: the domains the reader should compare are
    // bold and in the strip's colour wherever they appear, and the evidence is
    // a numbered list - the sender's domain, where the button goes, then each
    // reason the scan gave.
    const std::vector<std::string> domains = {mismatch.senderDomain, mismatch.linkDomain};
    const auto mark = [&](const std::string& plain) {
        return HighlightDomains(plain, domains, accent);
    };
    std::string text;
    // The same evidence as plain lines, for the question a click on one of
    // the message's links asks (LinkCautionText).
    std::vector<std::string> evidence;
    int item = 0;
    const auto numbered = [&item, &mark, &evidence](const std::string& plain) {
        evidence.push_back(plain);
        return "  " + std::to_string(++item) + ".  " + mark(plain) + "\n";
    };
    if (phishing) {
        text = "<b>" + WarningMarkup(Tr("Mismatch of domains")) + ":</b>\n";
        text += numbered(TrF("Sender domain: {0}", mismatch.senderDomain));
        std::string link = mismatch.isButton ? TrF("Button domain: {0}", mismatch.linkDomain)
                                             : TrF("Link domain: {0}", mismatch.linkDomain);
        if (!mismatch.linkText.empty())
            link += "  (\xE2\x80\x9C" + mismatch.linkText + "\xE2\x80\x9D)";
        text += numbered(link);
    } else if (!onlyBlocked && !status.reason.empty()) {
        text = mark(status.reason) + "\n";
        evidence.push_back(status.reason);
    }
    // The scan's reasons, "• one\n• two": numbered on from the domains when
    // there is a mismatch, as bullets otherwise.
    if (!security.reason.empty()) {
        std::size_t pos = 0;
        while (pos <= security.reason.size()) {
            std::size_t nl = security.reason.find('\n', pos);
            if (nl == std::string::npos) nl = security.reason.size();
            std::string line = security.reason.substr(pos, nl - pos);
            pos = nl + 1;
            if (line.empty()) continue;
            static const std::string bullet = "\xE2\x80\xA2 ";   // "• "
            const bool isBullet = line.compare(0, bullet.size(), bullet) == 0;
            if (phishing && isBullet) {
                text += numbered(line.substr(bullet.size()));
            } else {
                text += mark(line) + "\n";
                evidence.push_back(isBullet ? line.substr(bullet.size()) : line);
            }
        }
    }
    std::string advice;
    if (onlyBlocked)
        advice = Tr("Right-click the sender to unblock them. \"Mark as spam\" moves the "
                 "message to the junk folder.");
    else if (counterfeit && !romance)
        advice = Tr("Do not order or pay: a luxury watch or bag at a fraction of its price is a "
                 "fake, or never arrives, and the card details you enter go to the seller. "
                 "Buy from the brand's own shops or its authorised dealers.");
    else if (seoOffer && !romance && !phishing)
        advice = Tr("Do not answer or ask for the \"report\": the same offer goes to every "
                 "address on a list, and an answer only confirms yours for more. \"Mark as "
                 "spam\" moves the message to the junk folder.");
    else if (loan)
        advice = Tr("Do not pay any fee, insurance or charge to receive a loan, and do not "
                 "send copies of your passport or bank details. Ask your own bank if you need "
                 "credit.");
    else if (strangerReply && !romance && !phishing && !webPage)
        advice = Tr("Do not pay, open attachments or follow links in it until you have checked "
                 "with the sender at an address or phone number you already know. A forwarded "
                 "invoice or a \"reply\" from a stranger is how fake bills and changed bank "
                 "details arrive. If you do know the sender, add them to your contacts.");
    else if (webPage && !romance)
        advice = Tr("Do not open the attached web page, and do not sign in or pay on a page it "
                 "opens. If you are unsure whether you owe something, contact the company at an "
                 "address you already know.");
    else if (romance)
        advice = Tr("Do not send money, gift cards or crypto to someone you only know from "
                 "email or the internet, and do not sign up or give card details on a site "
                 "they send you to.");
    else
        advice = Tr("Do not sign in, pay or reply through the links in this message unless "
                 "you are sure who sent it.");
    if (!text.empty()) text += "\n";   // a blank line between the evidence and the advice
    text += mark(advice);
    if (crypto && !romance) text += "\n" + WarningMarkup(cryptoAdvice);
    std::string footnote;
    if (romance)
        footnote = "* " + Tr("Romance scams are love letters from strangers - a made-up "
                   "profile, someone else's photos, \"destiny\" - written to win your trust "
                   "and then your money: for a ticket, a visa, the rent, a hospital bill, a "
                   "laptop for the webcam, or an \"investment\" in crypto. A reverse image "
                   "search of the photo often finds it under another name.");
    else if (phishing || lookalike || webPage)
        footnote = "* " + Tr("Phishing emails are emails that try to get your credentials "
                   "to hack your accounts on other websites.");
    else if (strangerReply && !cryptoScam)
        footnote = "* " + Tr("Fraudsters start with \"Re:\", \"Fw:\" or \"WG:\" so that a "
                   "first message looks like part of a conversation you already had - an "
                   "invoice passed on by a colleague, an answer to your enquiry. A genuine "
                   "reply comes from someone you wrote to, and UltraMail keeps everyone you "
                   "write to in your address book.");
    else if (loan && !cryptoScam)
        footnote = "* " + Tr("Loan scams offer credit or \"project funding\" - often "
                   "millions at a few percent - to strangers by email. Only a bank may lend, and "
                   "banks do not write to people out of the blue: the \"lender\" collects a "
                   "processing fee, an insurance or a transfer charge, and the loan never comes.");
    else if (cryptoScam)
        footnote = "* " + Tr("Cryptocurrency scams ask for a wallet's recovery phrase, "
                   "demand payment to a wallet address (blackmail, fake invoices) or promise "
                   "profits on an \"investment platform\" that shows made-up gains and keeps "
                   "what is paid in.");
    if (!footnote.empty()) text += "\n\n" + WarningMarkup(footnote);
    warningText_->SetTextIsMarkup(true);
    warningText_->SetText(text);
    warning_->SetVisible(true);

    // A link of this message asks before it opens - unless the reader only
    // blocked the sender, which says nothing about where its links go.
    if (!onlyBlocked) {
        LinkCaution caution;
        caution.verdict = verdict;
        caution.verdict.erase(std::remove(caution.verdict.begin(), caution.verdict.end(), '*'),
                              caution.verdict.end());   // the footnote's mark
        if (phishing) {
            caution.senderDomain = mismatch.senderDomain;
        } else if (const std::size_t at = curEnv_.fromAddr.rfind('@'); at != std::string::npos) {
            caution.senderDomain = curEnv_.fromAddr.substr(at + 1);
            for (char& c : caution.senderDomain)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        for (const std::string& line : evidence) {
            // status.reason may hold several lines of its own.
            std::size_t pos = 0;
            while (pos <= line.size()) {
                std::size_t nl = line.find('\n', pos);
                if (nl == std::string::npos) nl = line.size();
                if (nl > pos) caution.reasons.push_back(line.substr(pos, nl - pos));
                pos = nl + 1;
            }
        }
        linkCaution_ = std::move(caution);
    }
}

std::string MessagePreview::LinkCautionText(const std::string& href) const {
    if (!linkCaution_) return std::string();
    // A long link (a tracking address, a sign-in token) is cut: the host and
    // the start of the path are what the reader can judge.
    std::string shown = href;
    if (shown.size() > 160) {
        std::size_t cut = 157;
        while (cut > 0 && (static_cast<unsigned char>(shown[cut]) & 0xC0) == 0x80) --cut;
        shown = shown.substr(0, cut) + "\xE2\x80\xA6";   // "…"
    }
    std::string text = shown + "\n\n" + Tr("Suspicious because of:") + "\n";
    std::vector<std::string> said;
    const auto add = [&](const std::string& line) {
        if (line.empty() || std::find(said.begin(), said.end(), line) != said.end()) return;
        said.push_back(line);
        text += "\xE2\x80\xA2 " + line + "\n";   // "• "
    };
    add(linkCaution_->verdict);
    // Where this link goes, when that is not the sender's own domain - and
    // the strip's reasons do not already name it.
    const std::string host = LinkHost(href);
    const bool named = std::any_of(linkCaution_->reasons.begin(), linkCaution_->reasons.end(),
                                   [&host](const std::string& r) { return r.find(host) != std::string::npos; });
    if (!host.empty() && !named && !linkCaution_->senderDomain.empty() &&
        RegistrableDomain(host) != RegistrableDomain(linkCaution_->senderDomain))
        add(TrF("This link goes to {0}, not to the sender's domain {1}.", host,
                linkCaution_->senderDomain));
    for (const std::string& reason : linkCaution_->reasons) add(reason);
    if (!text.empty() && text.back() == '\n') text.pop_back();
    return text;
}

void MessagePreview::ConfirmSuspiciousLink(const std::string& href) {
    DialogConfig cfg;
    cfg.title = Tr("Suspicious link");
    cfg.dialogType = DialogType::Warning;
    cfg.heading = Tr("Do you really want to open the link?");
    cfg.message = LinkCautionText(href);
    cfg.buttons = DialogButtons::NoButtons;   // the answers are added below
    cfg.width = 560;
    cfg.height = 220;                         // the floor; it grows with the reasons
    auto dialog = UltraCanvasDialogManager::CreateDialog(cfg);
    if (!dialog) return;   // no dialogs: the link stays closed
    // The safe answer is the one Return and Escape give: the link stays closed.
    dialog->AddCustomButton(Tr("Do not open"), DialogResult::Cancel, DialogButtonRole::Default);
    dialog->AddCustomButton(Tr("Open link"), DialogResult::Yes, DialogButtonRole::Destructive);
    dialog->onResult = [href](DialogResult result) {
        if (result == DialogResult::Yes) OpenMessageLink(href);
    };
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, root_ ? root_->GetWindow() : nullptr);
}

void MessagePreview::SetContacts(ContactIndex contacts) {
    const bool shown = hasMessage_ && !curEnv_.fromAddr.empty();
    const bool before = shown && badges_.Contacts().Contains(curEnv_.fromAddr);
    badges_.SetContacts(std::move(contacts));
    // The sender joined (or left) the address book: their badge and the
    // warning strip change with it ("Add to contacts" was pressed).
    if (shown && before != badges_.Contacts().Contains(curEnv_.fromAddr)) {
        const MessageEnvelope again = curEnv_;   // Show replaces curEnv_
        Show(again);
    }
}

void MessagePreview::ShowBodyNote(const std::string& note) {
    if (!BodyMissing()) return;
    RenderBody(note, false);
}

void MessagePreview::BodyArrived(const MessageEnvelope& env) {
    if (!BodyMissing() || !Shows(env.accountId, env.folder, env.uid)) return;
    std::error_code ec;
    const fs::path path =
        PathFromUtf8(CachedBodyPath(mailDir_, env.accountId, env.folder, env.uid));
    if (!fs::exists(path, ec)) return;       // still not there: nothing new to show
    const MessageEnvelope shown = curEnv_;   // Show replaces curEnv_
    Show(shown);
}

void MessagePreview::Clear() {
    hasMessage_ = false;
    bodyMissing_ = false;
    linkCaution_.reset();
    ++showToken_;
    curHtml_.clear();
    inlineImages_ = InlineImages{};
    blockedRemote_.clear();
    remoteAllowed_ = false;
    fetchingRemote_ = false;
    if (remoteBar_) remoteBar_->SetVisible(false);
    current_ = SourceMessage{};
    curEnv_ = MessageEnvelope{};
    curRaw_.clear();
    // Empty state: a quiet hint, no header chrome.
    if (subject_) {
        subject_->SetText(Tr("Select a message to read it here"));
        subject_->SetFontSize(Theme::SizeHeading());
        subject_->SetFontWeight(FontWeight::Normal);
        Theme::SetInk(subject_, Theme::TextMuted);
    }
    if (actions_) actions_->SetVisible(false);
    if (header_)  header_->SetVisible(false);
    if (rule_)    rule_->SetVisible(false);
    if (warning_) warning_->SetVisible(false);
    if (warningAddContact_) warningAddContact_->SetVisible(false);
    if (from_)    from_->SetText("");
    if (to_)      to_->SetText("");
    if (date_)    date_->SetText("");
    if (avatarHost_) avatarHost_->ClearChildren();
    if (authRow_) authRow_->ClearChildren();
    shownBadge_ = SenderBadge{};
    if (bodyHost_) bodyHost_->ClearChildren();
    bodySelection_.reset();
    codes_.clear();
    if (codeBar_) codeBar_->SetVisible(false);
    attachmentStrip_.SetAttachments({});
    SyncAttachmentColumn();
}

namespace {

std::string SecureCacheKey(const MessageEnvelope& env) {
    return env.accountId + "\n" + env.folder + "\n" + std::to_string(env.uid);
}

std::shared_ptr<const SecureMessage> CachedSecure(
        const std::map<std::string, std::shared_ptr<const SecureMessage>>& cache, const MessageEnvelope& env) {
    auto it = cache.find(SecureCacheKey(env));
    return it == cache.end() ? nullptr : it->second;
}

// The pills for a signed or encrypted message: what was found (`secure`), or
// that it is being checked (null).
std::vector<AuthCheck> SecureChecks(const std::string& received, const SecureMessage* secure,
                                    const std::string& fromAddr) {
    std::vector<AuthCheck> out;
    bool encrypted = false;
    const SecureMethod form = SecureFormOf(received, &encrypted);
    const std::string method = SecureMethodName(form);
    if (!secure) {
        AuthCheck c;
        c.label = method;
        c.tooltip = encrypted ? TrF("Encrypted with {0}: being decrypted.", method)
                              : TrF("Signed with {0}: the signature is being checked.", method);
        out.push_back(c);
        return out;
    }
    if (secure->encrypted) {
        AuthCheck c;
        c.label = Tr("Encrypted");
        const std::string by = SecureMethodName(secure->encryption);
        c.state = secure->decrypted ? AuthCheckState::Passed : AuthCheckState::Failed;
        c.tooltip = secure->decrypted
            ? TrF("Encrypted with {0}: it travelled and is stored as ciphertext that only "
                  "its recipients' keys open. Opened here with yours.", by)
            : secure->problem;
        out.push_back(c);
    }
    for (const SignatureCheck& sig : secure->signatures) {
        AuthCheck c;
        c.label = SecureMethodName(sig.method);
        switch (sig.verdict) {
            case SignatureVerdict::Valid:   c.state = sig.matchesFrom ? AuthCheckState::Passed : AuthCheckState::Neutral; break;
            case SignatureVerdict::Invalid:
            case SignatureVerdict::Revoked: c.state = AuthCheckState::Failed; break;
            default:                        c.state = AuthCheckState::Neutral; break;
        }
        std::string who = sig.signerName;
        if (!sig.signerEmail.empty()) who += (who.empty() ? "" : " ") + std::string("<") + sig.signerEmail + ">";
        c.tooltip = (who.empty() ? Tr("Signed") : TrF("Signed by {0}", who)) + "\n" + sig.detail;
        if (sig.verdict != SignatureVerdict::Invalid && !sig.matchesFrom && !sig.signerEmail.empty())
            c.tooltip += "\n" + TrF("Not the sender's address: the message says it is from {0}.", fromAddr);
        if (!sig.issuer.empty()) c.tooltip += "\n" + TrF("Certificate issued by {0}.", sig.issuer);
        if (!sig.fingerprint.empty()) c.tooltip += "\n" + TrF("Fingerprint {0}", sig.fingerprint);
        out.push_back(c);
    }
    if (!secure->encrypted && secure->signatures.empty() && !secure->problem.empty()) {
        AuthCheck c;
        c.label = method;
        c.tooltip = secure->problem;
        out.push_back(c);
    }
    return out;
}

} // namespace

void MessagePreview::SetSecureKeys(SecureKeys keys) {
    secureKeys_ = std::move(keys);
    bool shownForgotten = false;
    const std::string shown = hasMessage_ ? SecureCacheKey(curEnv_) : std::string();
    for (auto it = secureOrder_.begin(); it != secureOrder_.end();) {
        auto entry = secureCache_.find(*it);
        if (entry != secureCache_.end() && entry->second->encrypted && !entry->second->decrypted) {
            shownForgotten = shownForgotten || *it == shown;
            secureCache_.erase(entry);
            it = secureOrder_.erase(it);
        } else {
            ++it;
        }
    }
    if (shownForgotten) Show(curEnv_);
}

void MessagePreview::OpenSecure(const MessageEnvelope& env, const std::string& raw) {
    const std::string key = SecureCacheKey(env);
    if (!securePending_.insert(key).second) return;   // already being opened
    StartWorker([this, alive = alive_, key, raw, keys = secureKeys_, env]() {
        Trace::Stage open("Open a signed or encrypted message", 0);
        auto opened = std::make_shared<const SecureMessage>(OpenSecureMessage(raw, keys));
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, key, opened, env]() {
            if (!alive->load()) return;
            securePending_.erase(key);
            if (!secureCache_.count(key)) secureOrder_.push_back(key);
            secureCache_[key] = opened;
            while (secureOrder_.size() > 32) {
                secureCache_.erase(secureOrder_.front());
                secureOrder_.pop_front();
            }
            if (onCertificateLearnt)
                for (const SignatureCheck& sig : opened->signatures)
                    if (sig.method == SecureMethod::Smime && sig.verdict == SignatureVerdict::Valid &&
                        sig.matchesFrom && !sig.certificatePem.empty())
                        onCertificateLearnt(sig.signerEmail, sig.certificatePem);
            if (Shows(env.accountId, env.folder, env.uid)) Show(curEnv_);
        });
    });
}

void MessagePreview::IconCached(const std::string& key) {
    if (!hasMessage_ || !avatarHost_ || !icons_ || key.empty() || shownBadge_.iconKey != key)
        return;
    shownBadge_.iconPath = icons_->IconForKey(key);
    shownBadge_.iconKey.clear();
    avatarHost_->ClearChildren();
    avatarHost_->AddChild(MakeSenderBadgeElement("prevBadge", shownBadge_, kAvatarSide));
}

PreparedMessagePtr MessagePreview::PreparedBody(const MessageEnvelope& env, const std::string& path) {
    BodyStamp stamp;
    if (!StampOf(path, stamp)) return nullptr;
    const std::string key = MessageKey(env);
    if (PreparedMessagePtr ready = prepared_.Find(key, stamp)) return ready;
    PreparedMessagePtr made = PrepareMessageFile(path);
    prepared_.Keep(key, made);
    return made;
}

PreparedMessagePtr MessagePreview::PrepareDraft(const MessageEnvelope& env) const {
    // A kept draft has no message file: its text is made from the drafts
    // database.
    SavedDraft saved;
    bool found = false;
    if (drafts_ && drafts_->Load(LocalDraftId(env.uid), saved, found) && found)
        return std::make_shared<const PreparedMessage>(PrepareText(DraftMessageText(saved)));
    auto missing = std::make_shared<PreparedMessage>();
    missing->problem = PreparedMessage::Problem::Unreadable;
    return missing;
}

std::vector<MessageEnvelope> MessagePreview::Prefetch(const std::vector<MessageEnvelope>& messages) {
    std::vector<MessageEnvelope>      missing;
    std::vector<MessagePreparer::Job> jobs;
    for (const MessageEnvelope& m : messages) {
        if (IsLocalDraftUid(m.uid)) continue;   // made from the drafts database, not a file
        const std::string path = CachedBodyPath(mailDir_, m.accountId, m.folder, m.uid);
        BodyStamp stamp;
        if (!StampOf(path, stamp))
            missing.push_back(m);
        else if (std::string key = MessageKey(m);
                 stamp.size <= PreparedMessages::kMaxFileBytes && !prepared_.Find(key, stamp))
            jobs.push_back({std::move(key), path});
    }
    preparer_.Want(std::move(jobs), [this, alive = alive_](const std::string& key, PreparedMessagePtr message) {
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app) return;
        app->PostToUIThread([this, alive, key, message]() {
            if (alive->load()) prepared_.Keep(key, message);
        });
    });
    return missing;
}

void MessagePreview::Show(const MessageEnvelope& env) {
    std::optional<Trace::Stage> step;
    step.emplace("Header fields", 0);
    hasMessage_ = true;
    ++showToken_;
    curHtml_.clear();
    inlineImages_ = InlineImages{};
    blockedRemote_.clear();
    remoteAllowed_ = false;
    fetchingRemote_ = false;
    curAccount_ = env.accountId;
    curEnv_     = env;   // identity for Delete / Junk / Mark-Unread

    // Decode RFC 2047 encoded-words for display (idempotent: messages synced
    // before header decoding are still stored raw).
    const std::string subject  = DisplayHeader(env.subject);
    const std::string fromName = DisplayHeader(env.fromName);
    std::vector<std::string> toList = env.to;
    for (auto& addr : toList) addr = DisplayHeader(addr);

    // Name on the first line; address and recipients on the second, with the
    // full sender in the tooltip.
    const std::string sender = fromName.empty()
        ? env.fromAddr : (fromName + " <" + env.fromAddr + ">");
    std::string meta = fromName.empty() ? "" : env.fromAddr;
    if (!toList.empty()) meta += (meta.empty() ? "" : "  ·  ") + TrF("to {0}", JoinAddresses(toList));
    if (subject_) {
        subject_->SetText(subject.empty() ? Tr("(no subject)") : subject);
        subject_->SetFontSize(kSubjectFont);
        subject_->SetFontWeight(FontWeight::Bold);
        Theme::SetInk(subject_, Theme::TextPrimary);
        subject_->SetTooltip(subject);
    }
    if (actions_) actions_->SetVisible(true);
    // "Junk" moves a message into the Junk mailbox — pointless when already there.
    // A draft kept on this computer was never received: it is written on, not
    // answered or reported.
    const bool draft = IsLocalDraftUid(env.uid);
    if (junkBtn_) junkBtn_->SetVisible(!draft && !junkFolder_);
    for (const auto& button : { replyBtn_, forwardBtn_, moreBtn_ })
        if (button) button->SetVisible(!draft);
    if (editBtn_) editBtn_->SetVisible(draft);
    if (header_) header_->SetVisible(true);
    if (rule_)   rule_->SetVisible(true);
    if (from_) {
        from_->SetText(fromName.empty() ? env.fromAddr : fromName);
        from_->SetTooltip(sender);
    }
    if (to_) {
        to_->SetText(meta);
        to_->SetTooltip(meta);
    }
    if (date_)    date_->SetText(FormatShortDate(env.date));

    // The badge (and the warning strip) need the scan verdict, which needs the
    // body — so both are filled in after it has been loaded, below.
    // Signed or encrypted: `received` is the message as it came, `content`
    // what it reads as once opened; `secure` what was found, null until then.
    PreparedMessagePtr content;
    bool showContent = false;
    std::string received;
    std::shared_ptr<const SecureMessage> secure;
    bool securePending = false;

    // Load the cached body (.eml) and decode it - done already for a message
    // near the one read before (Prefetch).
    step.emplace("Load and decode the body (.eml)", 0);
    // The SyncEngine's own path: the folder's directory is not just its name.
    const std::string path = CachedBodyPath(mailDir_, env.accountId, env.folder, env.uid);
    PreparedMessagePtr stored = draft ? PrepareDraft(env) : PreparedBody(env, path);
    // Nothing of a message without a body to show: the note says why.
    auto showNote = [this](const std::string& note) {
        RenderBody(note, false);
        attachmentStrip_.SetAttachments({});
        SyncAttachmentColumn();
        current_.body.clear();
        current_.attachments.clear();
        curRaw_.clear();
    };
    bodyMissing_ = !draft && !stored;
    if (bodyMissing_) {
        showNote(Tr("(message body not downloaded yet)"));
    } else if (stored->problem == PreparedMessage::Problem::Unreadable) {
        showNote(Tr("(this message's body could not be read)") + "\n\n"
                 + (!stored->error.empty() ? stored->error : draft ? std::string() : path));
    } else if (stored->problem == PreparedMessage::Problem::Undecryptable) {
        // Sealed with a key this mailbox does not have (UltraMailStorage.h):
        // a file from another installation, or a damaged one.
        showNote(Tr("(this message's body could not be decrypted)") + "\n\n" + path);
    } else if (bool encryptedForm = false; stored->secureForm
               && SecureFormOf(stored->raw, &encryptedForm) != SecureMethod::Plain
               && !(secure = CachedSecure(secureCache_, env))
               && (OpenSecure(env, stored->raw), securePending = true) && encryptedForm) {
        // Encrypted and not opened yet: nothing to show until it is.
        content  = stored;
        received = stored->raw;
        showNote(Tr("Decrypting this message\xE2\x80\xA6"));
        curRaw_ = stored->raw;
    } else if (secure && secure->encrypted && !secure->decrypted) {
        // Encrypted to a key that is not here: said instead of a blank body
        // and a .p7m or .asc attachment nobody can open.
        content  = stored;
        received = stored->raw;
        showNote(TrF("This message is encrypted ({0}), and it cannot be opened here.",
                     std::string(SecureMethodName(secure->encryption))) + "\n\n" + secure->problem + "\n\n" +
                 (secure->encryption == SecureMethod::Smime
                      ? Tr("If it was sent to your certificate, import it in Account Settings (S/MIME).")
                      : Tr("It needs the secret key it was encrypted to in your GnuPG keyring.")));
        curRaw_ = stored->raw;
    } else {
        curRaw_ = stored->raw;   // kept for "View source"
        if (secure) {
            received = stored->raw;
            content = std::make_shared<const PreparedMessage>(PrepareText(secure->raw));
        } else if (securePending) {
            received = stored->raw;   // signed: readable now, checked meanwhile
            content = std::make_shared<const PreparedMessage>(PrepareText(stored->raw));
        } else {
            content = stored;
        }
        // Rendered below, once the verdict says whether remote images may load.
        showContent = true;
        attachmentStrip_.SetAttachments(content->parsed.attachments);
        SyncAttachmentColumn();
        // The text for a plain reply, and the HTML a formatted one is built
        // from (UltraMailRichComposer).
        current_.body = content->plainText;
        current_.bodyHtml = content->parsed.bodyIsHtml ? content->parsed.body : std::string();
        current_.attachments = content->parsed.attachments;
        current_.encryptedWith = secure && secure->encrypted ? SecureMethodName(secure->encryption) : "";
    }
    // The text everything below reads: empty while there is no body.
    static const std::string kNoText;
    const std::string& raw = content ? content->raw : kNoText;

    // Who the message is from, in the same badge the list row wears, and the
    // warning strip when the scan found something.
    step.emplace("Scam and spam scan, sender badge, sender checks", 0);
    // The reader's own draft is not scanned: nobody sent it.
    const MessageSecurity security = draft ? MessageSecurity{} : SecurityFor(env, raw);
    const SenderStatus    status   = badges_.Classify(env, security, junkFolder_);
    if (avatarHost_) {
        shownBadge_ = badges_.Resolve(env, security, junkFolder_);
        avatarHost_->ClearChildren();
        avatarHost_->AddChild(MakeSenderBadgeElement("prevBadge", shownBadge_, kAvatarSide));
        if (shownBadge_.iconPath.empty() && !shownBadge_.iconKey.empty() && requestIcon_)
            requestIcon_(shownBadge_.iconKey);
    }
    if (from_) {
        // The sender line carries the verdict in words, so the badge's colour
        // is never the only place it is said.
        std::string tip = sender + "\n" + DisplayName(status.cls);
        if (!status.reason.empty()) tip += " \xE2\x80\x94 " + status.reason;
        if (!security.verifiedDomain.empty())
            tip += "\n" + TrF("\xE2\x9C\x93 Verified sender: {0} ({1})", security.verifiedDomain,
                         VerifiedByName(security.verifiedBy));
        if (!security.reason.empty()) tip += "\n" + security.reason;
        from_->SetTooltip(tip);
    }
    // [DMARC] [DKIM] [SPF]: read from the message itself (the receiving
    // server's topmost Authentication-Results); none until its body is here.
    if (authRow_) {
        authRow_->ClearChildren();
        if (!raw.empty() && !draft) {
            int n = 0;
            std::vector<AuthCheck> checks = DescribeMessageAuthentication(received.empty() ? raw : received);
            if (!received.empty()) {
                // The signature in words of what was checked, not the neutral
                // "signed" pill the headers alone give.
                checks.erase(std::remove_if(checks.begin(), checks.end(), [](const AuthCheck& c) {
                                 return c.label == "S/MIME" || c.label == "OpenPGP";
                             }), checks.end());
                for (AuthCheck& c : SecureChecks(received, secure.get(), env.fromAddr)) checks.push_back(std::move(c));
            }
            for (const AuthCheck& check : checks)
                authRow_->AddChild(MakeAuthTag("prevAuth" + std::to_string(n++), check));
        }
    }
    if (draft) {
        linkCaution_.reset();
        if (warning_) warning_->SetVisible(false);
        if (warningAddContact_) warningAddContact_->SetVisible(false);
    } else {
        ShowSecurityWarning(status, security, raw);
    }

    // The body, with its images: the message's own always, remote ones when
    // the reader has allowed this sender - never for a suspicious message.
    step.emplace("Body", 0);
    if (showContent) {
        remoteDangerous_ = status.Dangerous() || junkFolder_;
        remoteAllowed_ = !remoteDangerous_ && remoteImagesAllowed &&
                         !env.fromAddr.empty() && remoteImagesAllowed(env.fromAddr);
        if (content->parsed.bodyIsHtml) {
            curHtml_ = content->parsed.body;
            inlineImages_ = content->images;
        }
        RenderBody(content->parsed.body, content->parsed.bodyIsHtml);
        step.emplace("Start loading pictures from the web", 0);
        if (remoteAllowed_ && !blockedRemote_.empty()) {
            remoteAllowed_ = false;      // FetchRemoteImages sets it once loaded
            FetchRemoteImages();
        } else {
            FetchTrustedHostImages();    // pictures on trusted websites only
        }
    }
    UpdateRemoteBar();
    step.reset();

    // Capture the selection for a possible Reply (decoded, so the quoted reply
    // header and Re: subject read correctly).
    current_.messageId = env.messageId;
    current_.fromName  = fromName;
    current_.fromAddr  = env.fromAddr;
    current_.to        = toList;
    current_.subject   = subject;
    current_.date      = FormatShortDate(env.date);

    // Not downloaded (the sync has not got to it, or its download failed):
    // the app fetches it now; BodyArrived shows it.
    if (bodyMissing_ && onBodyMissing) onBodyMissing(env);
}

} // namespace UltraMail
