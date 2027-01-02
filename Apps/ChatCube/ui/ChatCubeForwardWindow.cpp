// Apps/ChatCube/ui/ChatCubeForwardWindow.cpp
// Where forwarded messages go - see the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeForwardWindow.h"
#include "ChatCubeControls.h"
#include "ChatCubeTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 440;
constexpr int kWindowHeight = 600;
constexpr int kContentWidth = 392;
constexpr int kChatRow = 34;
constexpr float kAvatarRadius = 13.0f;
constexpr float kAvatarGap = 8.0f;      // the box, the picture, the name: between each two
constexpr int kPreviewPicture = 32;     // as in the bar over the field that says what is replied to

std::shared_ptr<UltraCanvasContainer> Column(const std::string& id, int gap) {
    auto c = std::make_shared<UltraCanvasContainer>(id);
    c->layout.SetFlexColumn().SetFlexGap(static_cast<float>(gap)).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    c->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    c->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    return c;
}

// A box that scrolls what it holds, on the panel's colour with a hairline.
void StyleScrollingBox(const std::shared_ptr<UltraCanvasContainer>& box) {
    OnLook(box, [](UltraCanvasContainer& c) {
        ContainerStyle st = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        st.autoShowScrollbars = true;
        st.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(st);
        c.SetBackgroundColor(L().panel);
        c.SetBorders(1.0f, L().line, kControlRadius);
    });
}

// A chat to tick: its picture - or the initials, or the group's mark, as the
// chat list has them - between the box and the name.
class ChatChoice : public UltraCanvasCheckbox {
public:
    ChatChoice(const std::string& label, const ChatCubeForwardWindow::Chat& chat)
        : UltraCanvasCheckbox("cc-forward-chat", 0, 0, static_cast<float>(kContentWidth - 30), kChatRow, label),
          chat_(chat) {}

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        UltraCanvasCheckbox::Render(ctx, dirtyRect);
        ctx->PushState();
        const Point2Dd centre(indicatorRect.x + indicatorRect.width + kAvatarGap + kAvatarRadius, GetHeight() / 2.0);
        PaintAvatar(ctx, centre, kAvatarRadius, chat_.title, chat_.colourKey, chat_.isGroup, chat_.avatarPath,
                    CurrentLook());
        ctx->PopState();
    }

private:
    const ChatCubeForwardWindow::Chat chat_;
};

} // namespace

ChatCubeForwardWindow::~ChatCubeForwardWindow() {
    Close();
}

void ChatCubeForwardWindow::Close() {
    boxes_.clear();
    if (window_) {
        // Closed from one of its own buttons, the window is still handling
        // that click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    closed_ = true;
}

std::string ChatCubeForwardWindow::NetworkName(const std::string& providerId) const {
    for (const Network& n : networks_)
        if (n.providerId == providerId) return n.name;
    return providerId;
}

void ChatCubeForwardWindow::Show(UltraCanvasWindowBase* host, std::vector<Network> networks,
                                 const std::string& preview, const std::string& picture) {
    networks_ = std::move(networks);
    if (networks_.empty()) return;
    if (!IsOpen()) {
        Close();
        Build(host);
        if (!window_) return;
    } else {
        window_->RaiseAndFocus();
    }
    preview_->SetText(preview);
    previewPicture_->SetVisible(!picture.empty() && previewPicture_->LoadFromFile(picture));
    note_->SetText("");
    // One network: no question which.
    if (networks_.size() == 1) ShowChats(networks_.front().providerId);
    else ShowNetworks();
}

void ChatCubeForwardWindow::Build(UltraCanvasWindowBase* host) {
    WindowConfig wc;
    wc.title = Tr("Forward - ChatCube");
    wc.width = kWindowWidth;
    wc.height = kWindowHeight;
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
    OnLook(window_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window_->onWindowClosed = [this]() {
        closed_ = true;
        boxes_.clear();
    };

    auto page = std::make_shared<UltraCanvasContainer>("cc-forward-page");
    page->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(14, 20, 16, 20);
    window_->AddChild(page);

    // ---- the heading: x and where to --------------------------------------------
    auto top = MakeRow("cc-forward-top", 8);
    top->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    auto close = MakeIconButton("cc-forward-close", "close", "", kIconButton, false, true);
    close->SetTooltip(Tr("Close without forwarding"));
    close->SetOnClick([this]() { Close(); });
    top->AddChild(close);
    heading_ = MakeLabel("cc-forward-heading", Tr("Forward to"), 14.0f);
    heading_->SetFontWeight(FontWeight::Bold);
    heading_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    top->AddChild(heading_);
    page->AddChild(top);

    // ---- step 1: the network ----------------------------------------------------
    networkPage_ = Column("cc-forward-networks-page", 8);
    networkPage_->AddChild(MakeLabel("cc-forward-networks-caption", Tr("Choose the network"), kTextFont,
                                     &Look::inkMuted));
    networkList_ = Column("cc-forward-networks", 6);
    networkPage_->AddChild(networkList_);
    page->AddChild(networkPage_);

    // ---- step 2: the chats, what goes, and the words with it ---------------------
    chatPage_ = Column("cc-forward-chats-page", 8);
    chatPage_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    search_ = MakeInput("cc-forward-search", Tr("Search the chats"), kContentWidth, true);
    search_->onTextChanged = [this](const std::string&) { FillChats(); };
    chatPage_->AddChild(search_);
    chatList_ = std::make_shared<UltraCanvasContainer>("cc-forward-chat-list");
    StyleScrollingBox(chatList_);
    chatList_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    chatList_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    chatList_->size.height = CSSLayout::Dimension::Px(120);     // grows into the window
    chatList_->SetPadding(4, 8, 4, 8);
    chatPage_->AddChild(chatList_);
    noChats_ = MakeLabel("cc-forward-no-chats", "", kTextFont, &Look::inkMuted);
    noChats_->SetWrap(TextWrap::WrapWord);
    chatPage_->AddChild(noChats_);
    // What goes: on a tint, its picture beside its words, as a quote is.
    auto what = MakeRow("cc-forward-what", 8);
    OnLook(what, [](UltraCanvasContainer& c) {
        c.SetBackgroundColor(L().well);
        c.SetBorders(1.0f, L().line, kControlRadius);
    });
    what->SetPadding(6, 10, 6, 10);
    previewPicture_ = std::make_shared<UltraCanvasImageElement>("cc-forward-preview-picture", 0, 0, kPreviewPicture,
                                                                kPreviewPicture);
    previewPicture_->SetFitMode(ImageFitMode::Cover);
    previewPicture_->SetBorderRadius(5.0f);
    previewPicture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    previewPicture_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kPreviewPicture));
    previewPicture_->size.height = CSSLayout::Dimension::Px(static_cast<float>(kPreviewPicture));
    previewPicture_->SetVisible(false);
    what->AddChild(previewPicture_);
    auto words = std::make_shared<UltraCanvasContainer>("cc-forward-what-words");
    words->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    words->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    words->AddChild(MakeLabel("cc-forward-what-caption", Tr("Forwarding"), 9.0f, &Look::inkMuted));
    preview_ = MakeLabel("cc-forward-preview", "", kTextFont);
    preview_->SetWrap(TextWrap::WrapWord);
    words->AddChild(preview_);
    what->AddChild(words);
    chatPage_->AddChild(what);
    note_ = MakeInput("cc-forward-note", Tr("Add a message (optional)"), kContentWidth);
    note_->onEnterPressed = [this](const std::string&) {
        Send();
        return true;
    };
    chatPage_->AddChild(note_);
    auto buttons = MakeRow("cc-forward-buttons", 10);
    back_ = MakeButton("cc-forward-back", Tr("Back"), 90);
    back_->SetOnClick([this]() { ShowNetworks(); });
    buttons->AddChild(back_);
    auto spacer = MakeLabel("cc-forward-spacer", "", kTextFont);
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    buttons->AddChild(spacer);
    send_ = MakeIconButton("cc-forward-send", "send", Tr("Send"), 150, true, false);
    send_->SetOnClick([this]() { Send(); });
    buttons->AddChild(send_);
    chatPage_->AddChild(buttons);
    page->AddChild(chatPage_);

    window_->Show();
}

void ChatCubeForwardWindow::ShowNetworks() {
    if (!window_) return;
    provider_.clear();
    ticked_.clear();
    heading_->SetText(Tr("Forward to"));
    networkList_->ClearChildren();
    for (const Network& n : networks_) {
        auto button = MakeButton("cc-forward-network", n.name, kContentWidth);
        const std::string id = n.providerId;
        button->SetOnClick([this, id]() { ShowChats(id); });
        networkList_->AddChild(button);
    }
    networkPage_->SetVisible(true);
    chatPage_->SetVisible(false);
    window_->RequestRedraw();
}

void ChatCubeForwardWindow::ShowChats(const std::string& providerId) {
    if (!window_) return;
    provider_ = providerId;
    ticked_.clear();
    chats_ = chatsOf ? chatsOf(providerId) : std::vector<Chat>();
    heading_->SetText(networks_.size() > 1 ? TrF("Forward to - {0}", NetworkName(providerId)) : Tr("Forward to"));
    search_->SetText("");
    back_->SetVisible(networks_.size() > 1);
    networkPage_->SetVisible(false);
    chatPage_->SetVisible(true);
    FillChats();
}

void ChatCubeForwardWindow::FillChats() {
    if (!window_ || provider_.empty()) return;
    chatList_->ClearChildren();
    boxes_.clear();
    const std::string words = Trim(search_->GetText());
    for (const Chat& chat : chats_) {
        const std::string title = chat.title.empty() ? chat.conversationId : chat.title;
        if (!UltraLocalisation::ContainsText(title, words)) continue;
        const std::string label = chat.isGroup ? TrF("{0} (group)", title) : title;
        auto box = std::make_shared<ChatChoice>(label, chat);
        box->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        OnLook(box, [](UltraCanvasCheckbox& b) {
            CheckboxVisualStyle st = CheckboxVisualStyle::FromTheme(UltraCanvasTheme::Current(), b.GetVisualStyle());
            st.base.fontSize = kTextFont;
            st.base.textSpacing = static_cast<int>(2 * kAvatarGap + 2 * kAvatarRadius);   // the picture's room
            st.base.textColor = L().ink;
            st.boxColor = L().panel;
            st.boxBorderColor = L().lineStrong;
            st.boxHoverColor = L().hover;
            st.checkmarkColor = L().accent;
            st.checkmarkHoverColor = L().accent;
            b.SetVisualStyle(st);
        });
        const std::string id = chat.conversationId;
        box->SetChecked(std::find(ticked_.begin(), ticked_.end(), id) != ticked_.end());
        box->onStateChanged = [this, id](CheckedState, CheckedState now) {
            auto it = std::find(ticked_.begin(), ticked_.end(), id);
            if (now == CheckedState::Checked && it == ticked_.end()) ticked_.push_back(id);
            else if (now != CheckedState::Checked && it != ticked_.end()) ticked_.erase(it);
            UpdateSend();
        };
        chatList_->AddChild(box);
        boxes_.push_back({id, box});
    }
    noChats_->SetText(chats_.empty() ? Tr("There is no chat on this network yet.")
                                     : boxes_.empty() ? Tr("No chat has that name.") : std::string());
    noChats_->SetVisible(boxes_.empty());
    UpdateSend();
}

void ChatCubeForwardWindow::UpdateSend() {
    send_->SetDisabled(ticked_.empty());
    send_->SetText(ticked_.empty() ? Tr("Send") : TrN("Send to {n} chat", "Send to {n} chats",
                                                      static_cast<long long>(ticked_.size())));
    if (window_) window_->RequestRedraw();
}

void ChatCubeForwardWindow::Send() {
    if (provider_.empty() || ticked_.empty()) return;
    // In the list's order, not the order they were ticked in.
    std::vector<std::string> targets;
    for (const Chat& chat : chats_)
        if (std::find(ticked_.begin(), ticked_.end(), chat.conversationId) != ticked_.end())
            targets.push_back(chat.conversationId);
    const std::string provider = provider_;
    const std::string note = Trim(note_->GetText());
    auto send = onSend;
    Close();
    if (send) send(provider, targets, note);
}

} // namespace ChatCube
