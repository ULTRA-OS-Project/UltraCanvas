// Apps/ChatCube/ui/ChatCubeUserWindow.cpp
// Who the open chat is with - see the header.
// Version: 0.2.0 - the security code
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeUserWindow.h"
#include "ChatCubeControls.h"
#include "ChatCubeViews.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 380;
constexpr int kWindowHeight = 400;
constexpr int kWindowHeightWithCode = 680;     // ChatCube's own contacts: the security code too
constexpr int kCodeGroupsPerLine = 4;
constexpr int kContentWidth = 328;              // fits a phone's window too
constexpr int kCardPadding = 16;
constexpr int kFieldWidth = kContentWidth - 2 * kCardPadding;
constexpr int kAvatarSide = 96;
constexpr int kPresenceDot = 9;

// A caption over what it names, with an element beside that when given.
std::shared_ptr<UltraCanvasContainer> Field(const std::string& id, const std::shared_ptr<UltraCanvasLabel>& caption,
                                            const std::shared_ptr<UltraCanvasLabel>& value,
                                            const std::shared_ptr<UltraCanvasUIElement>& beside = nullptr) {
    auto column = std::make_shared<UltraCanvasContainer>(id);
    column->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    column->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    column->AddChild(caption);
    value->SetWrap(TextWrap::WrapWord);
    if (!beside) {
        value->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth));
        column->AddChild(value);
        return column;
    }
    auto row = MakeRow(id + "-row", 8);
    row->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth));
    value->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    row->AddChild(value);
    row->AddChild(beside);
    column->AddChild(row);
    return column;
}

} // namespace

ChatCubeUserWindow::~ChatCubeUserWindow() {
    *alive_ = false;
    Close();
}

std::string ChatCubeUserWindow::Address() const {
    return chat_.directContactId.empty() ? chat_.conversationId : chat_.directContactId;
}

void ChatCubeUserWindow::Close() {
    if (window_) {
        // Closed from its own button, the window is still handling that
        // click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    closed_ = true;
}

bool ChatCubeUserWindow::IsOpenFor(const std::string& conversationId) const {
    return window_ && !closed_ && chat_.conversationId == conversationId;
}

void ChatCubeUserWindow::Show(UltraCanvasWindowBase* host, const UltraIMConversation& chat, bool direct) {
    chat_ = chat;
    direct_ = direct;
    code_ = UltraIMSecurityCode();
    if (!window_ || closed_) {
        Close();
        Build(host);
        if (!window_) return;
        Fill();
        FetchCode();
        window_->Show();
        return;
    }
    status_->SetText("");
    Fill();
    FetchCode();
    window_->RaiseAndFocus();
}

void ChatCubeUserWindow::Update(const UltraIMConversation& chat) {
    if (!IsOpenFor(chat.conversationId)) return;
    // No code yet: their key may just have come.
    const bool ask = code_.groups.empty() || code_.isVerified != chat.isVerified;
    const std::string provider = chat_.providerId;
    chat_ = chat;
    if (chat_.providerId.empty()) chat_.providerId = provider;
    Fill();
    if (ask) FetchCode();
}

void ChatCubeUserWindow::Removed(const std::string& conversationId) {
    if (IsOpenFor(conversationId)) Close();
}

void ChatCubeUserWindow::Build(UltraCanvasWindowBase* host) {
    WindowConfig wc;
    wc.title = "ChatCube";          // the person's name, once filled
    wc.width = kWindowWidth;
    wc.height = direct_ ? kWindowHeightWithCode : kWindowHeight;
    wc.resizable = true;
    wc.type = WindowType::Dialog;
    wc.backgroundColor = L().ground;
    // Over the main window, centred on it (Create does that for a window
    // with a parent and no place of its own).
    wc.parentWindow = host;
    window_ = CreateWindow(wc);
    if (!window_ || !window_->IsCreated()) {
        window_.reset();
        return;
    }
    closed_ = false;
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window_->onWindowClosed = [this]() { closed_ = true; };
    // Escape closes, as in ChatCube's other secondary windows.
    window_->eventCallback = [this](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
            Close();
            return true;
        }
        return false;
    };

    auto page = std::make_shared<UltraCanvasContainer>("cc-user-page");
    OnLook(page, [](UltraCanvasContainer& c) {
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
    });
    page->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(20, 16, 16, 16);
    window_->AddChild(page);

    // ---- the person: the picture (or the initials in its place), the name, the presence ----
    initials_ = MakeLabel("cc-user-initials", "", 30.0f);
    initials_->SetFontWeight(FontWeight::Bold);
    initials_->SetAlignment(TextAlignment::Center);
    initials_->size.width = CSSLayout::Dimension::Px(kAvatarSide);
    initials_->size.height = CSSLayout::Dimension::Px(kAvatarSide);
    initials_->SetBorderRadius(kAvatarSide / 2.0f);
    page->AddChild(initials_);
    photo_ = std::make_shared<UltraCanvasImageElement>("cc-user-photo", 0, 0, kAvatarSide, kAvatarSide);
    photo_->SetFitMode(ImageFitMode::Cover);
    photo_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    photo_->size.width = CSSLayout::Dimension::Px(kAvatarSide);
    photo_->size.height = CSSLayout::Dimension::Px(kAvatarSide);
    photo_->SetBorderRadius(kAvatarSide / 2.0f);
    photoPath_.clear();
    page->AddChild(photo_);
    name_ = MakeLabel("cc-user-name", "", 15.0f);
    name_->SetFontWeight(FontWeight::Bold);
    name_->SetAlignment(TextAlignment::Center);
    name_->SetWrap(TextWrap::WrapWord);
    name_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    name_->SetMargin(8, 0, 0, 0);
    page->AddChild(name_);
    presenceRow_ = MakeRow("cc-user-presence", 6);
    presenceRow_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    presenceDot_ = std::make_shared<UltraCanvasContainer>("cc-user-presence-dot");
    presenceDot_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    presenceDot_->size.width = CSSLayout::Dimension::Px(kPresenceDot);
    presenceDot_->size.height = CSSLayout::Dimension::Px(kPresenceDot);
    presenceDot_->SetBorderRadius(kPresenceDot / 2.0f);
    presenceRow_->AddChild(presenceDot_);
    presence_ = MakeLabel("cc-user-presence-text", "", kTextFont, &Look::inkMuted);
    presenceRow_->AddChild(presence_);
    page->AddChild(presenceRow_);

    // ---- the address and the time ------------------------------------------------
    auto card = std::make_shared<UltraCanvasContainer>("cc-user-card");
    card->layout.SetFlexColumn().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    card->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    card->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    card->SetPadding(14, kCardPadding, 14, kCardPadding);
    card->SetMargin(12, 0, 0, 0);
    OnLook(card, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 14.0f);
    });
    idCaption_ = MakeLabel("cc-user-id-caption", "", 9.0f, &Look::inkMuted);
    id_ = MakeLabel("cc-user-id", "", kTextFont);
    auto copy = MakeIconButton("cc-user-copy", "copy");
    copy->SetTooltip(Tr("Copy"));
    copy->SetOnClick([this]() { CopyId(); });
    card->AddChild(Field("cc-user-id-field", idCaption_, id_, copy));
    lastSeen_ = MakeLabel("cc-user-last-online", "", kTextFont);
    lastSeenField_ = Field("cc-user-last-online-field",
                           MakeLabel("cc-user-last-online-caption", Tr("Last online"), 9.0f, &Look::inkMuted),
                           lastSeen_);
    card->AddChild(lastSeenField_);
    page->AddChild(card);
    page->AddChild(BuildCode());

    // ---- what Copy did, and Close, at the foot -----------------------------------
    auto spacer = std::make_shared<UltraCanvasContainer>("cc-user-spacer");
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    page->AddChild(spacer);
    auto bottom = MakeRow("cc-user-bottom", 10);
    bottom->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Center);
    bottom->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    status_ = MakeLabel("cc-user-status", "", 9.0f, &Look::inkMuted);
    status_->SetWrap(TextWrap::WrapWord);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bottom->AddChild(status_);
    auto close = MakeButton("cc-user-close", Tr("Close"), 90);
    close->SetOnClick([this]() { Close(); });
    bottom->AddChild(close);
    page->AddChild(bottom);

    // The look changed: the page's colours, and those that depend on the person.
    OnLook(window_, [this](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        ApplyColours();
        w.RequestRedraw();
    });
}

std::shared_ptr<UltraCanvasContainer> ChatCubeUserWindow::BuildCode() {
    codeCard_ = std::make_shared<UltraCanvasContainer>("cc-user-code-card");
    codeCard_->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    codeCard_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    codeCard_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    codeCard_->SetPadding(14, kCardPadding, 14, kCardPadding);
    codeCard_->SetMargin(6, 0, 8, 0);
    OnLook(codeCard_, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, 14.0f);
    });
    codeCard_->AddChild(MakeLabel("cc-user-code-caption", Tr("Security code"), 9.0f, &Look::inkMuted));
    codeDigits_ = MakeLabel("cc-user-code", "", 14.0f);
    codeDigits_->SetFontWeight(FontWeight::Bold);
    codeDigits_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth));
    codeCard_->AddChild(codeDigits_);

    codeMark_ = MakeRow("cc-user-code-mark", 6);
    auto tick = std::make_shared<UltraCanvasImageElement>("cc-user-code-tick", 0, 0, 16, 16);
    tick->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    tick->size.width = CSSLayout::Dimension::Px(16);
    tick->size.height = CSSLayout::Dimension::Px(16);
    tick->LoadFromFile(IconPath("check"));
    OnLook(tick, [](UltraCanvasImageElement& e) { e.SetMaskColor(L().accent); });
    codeMark_->AddChild(tick);
    codeMarkText_ = MakeLabel("cc-user-code-mark-text", "", kTextFont);
    codeMark_->AddChild(codeMarkText_);
    codeCard_->AddChild(codeMark_);

    const auto paragraph = [this](const std::string& id) {
        auto label = MakeLabel(id, "", 9.0f, &Look::inkMuted);
        label->SetWrap(TextWrap::WrapWord);
        label->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth));
        codeCard_->AddChild(label);
        return label;
    };
    codeText_ = paragraph("cc-user-code-text");
    codeSecrecy_ = paragraph("cc-user-code-secrecy");
    codeMatch_ = MakeButton("cc-user-code-match", Tr("We both see this code"), kFieldWidth, true);
    codeMatch_->SetOnClick([this]() { SetVerified(true); });
    codeCard_->AddChild(codeMatch_);
    codeUndo_ = MakeButton("cc-user-code-undo", Tr("Undo"), 110);
    codeUndo_->SetOnClick([this]() { SetVerified(false); });
    codeCard_->AddChild(codeUndo_);
    codeCard_->SetVisible(false);
    return codeCard_;
}

void ChatCubeUserWindow::FetchCode() {
    if (!direct_) return;
    const std::string id = chat_.conversationId;
    UltraIM_FetchSecurityCode(chat_.providerId, Address(),
                              [this, alive = alive_, id](const UltraIMResult& r, const UltraIMSecurityCode& code) {
        if (!*alive || !IsOpenFor(id)) return;
        code_ = r ? code : UltraIMSecurityCode();
        FillCode();
    });
}

void ChatCubeUserWindow::FillCode() {
    if (!window_) return;
    codeCard_->SetVisible(!code_.groups.empty());
    std::string digits;
    for (size_t i = 0; i < code_.groups.size(); ++i) {
        if (i > 0) digits += i % kCodeGroupsPerLine == 0 ? "\n" : "   ";
        digits += code_.groups[i];
    }
    codeDigits_->SetText(digits);
    codeMark_->SetVisible(code_.isVerified);
    codeMarkText_->SetText(TrF("Compared on {0}", FormatDate(code_.verifiedMs)));
    codeText_->SetText(code_.isVerified
        ? TrF("What you write here reaches {0} and nobody in between.", chat_.title)
        : TrF("Read it to each other, face to face or in a video call - not in this chat. If {0} sees the same code "
              "here, what you write reaches them and nobody in between.", chat_.title));
    codeSecrecy_->SetText(Tr("Every message has a key of its own: a key stolen later does not open old messages."));
    codeSecrecy_->SetVisible(code_.hasForwardSecrecy);
    codeMatch_->SetVisible(!code_.isVerified);
    codeUndo_->SetVisible(code_.isVerified);
    window_->RequestRedraw();
}

void ChatCubeUserWindow::SetVerified(bool verified) {
    const std::string id = chat_.conversationId;
    UltraIM_SetContactVerified(chat_.providerId, Address(), verified,
                               [this, alive = alive_, id](const UltraIMResult& r) {
        if (!*alive || !IsOpenFor(id)) return;
        status_->SetText(r ? std::string() : r.message);
        FetchCode();
    });
}

void ChatCubeUserWindow::Fill() {
    if (!window_) return;
    const std::string address = Address();
    window_->SetWindowTitle(TrF("{0} - ChatCube", chat_.title));
    bool photo = false;
    if (!chat_.avatarPath.empty()) {
        if (chat_.avatarPath != photoPath_) {
            photoPath_ = chat_.avatarPath;
            photo_->LoadFromFile(chat_.avatarPath);
        }
        UCImagePtr image = UCImage::Get(chat_.avatarPath);
        photo = image && image->IsValid();
    }
    initials_->SetText(Initials(chat_.title));
    initials_->SetVisible(!photo);
    photo_->SetVisible(photo);
    name_->SetText(chat_.title);

    const std::string presence = PresenceWord(chat_.presence);
    presence_->SetText(presence);
    presenceRow_->SetVisible(!presence.empty());
    idCaption_->SetText(direct_ ? Tr("ChatCube ID") : Tr("Address"));
    id_->SetText(direct_ ? GroupUserId(address) : address);
    lastSeen_->SetText(LastOnlineText(chat_.presence, chat_.lastSeenMs));
    // A network that says nothing of who is online says nothing of when either.
    lastSeenField_->SetVisible(!presence.empty() || chat_.lastSeenMs > 0);
    FillCode();
    ApplyColours();
    window_->RequestRedraw();
}

void ChatCubeUserWindow::ApplyColours() {
    if (!initials_ || !presenceDot_) return;
    const Color avatar = AvatarColor(chat_.conversationId, L());
    initials_->SetBackgroundColor(avatar);
    initials_->SetTextColor(InkOn(avatar));
    presenceDot_->SetBackgroundColor(PresenceColor(chat_.presence, L()));
}

void ChatCubeUserWindow::CopyId() {
    if (SetClipboardText(Address())) status_->SetText(Tr("Copied"));
    if (window_) window_->RequestRedraw();
}

} // namespace ChatCube
