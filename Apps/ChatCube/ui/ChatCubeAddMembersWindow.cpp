// Apps/ChatCube/ui/ChatCubeAddMembersWindow.cpp
// Add members to a group - see the header.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeAddMembersWindow.h"
#include "ChatCubeControls.h"
#include "ChatCubeTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <sstream>

using namespace UltraCanvas;

namespace ChatCube {

namespace {
constexpr int kWindowWidth = 400;
constexpr int kContentWidth = 352;
constexpr int kPadding = 16;
constexpr int kGap = 6;
}

ChatCubeAddMembersWindow::~ChatCubeAddMembersWindow() {
    Close();
}

void ChatCubeAddMembersWindow::Close() {
    if (window_) {
        // Closed from its own button, the window is still handling that
        // click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    picker_.reset();
    closed_ = true;
    busy_ = false;
}

bool ChatCubeAddMembersWindow::IsOpenFor(const std::string& conversationId) const {
    return window_ && !closed_ && conversationId_ == conversationId;
}

void ChatCubeAddMembersWindow::Show(UltraCanvasWindowBase* host, const std::string& conversationId,
                                    const std::string& title, std::vector<PickablePerson> people,
                                    const std::string& prompt) {
    if (IsOpenFor(conversationId)) {
        window_->RaiseAndFocus();
        return;
    }
    Close();
    conversationId_ = conversationId;
    // As tall as what it holds: the heading (two lines for a long name), the
    // field and its caption, room for a failure under it, the buttons; and
    // the people's caption and box when there are any.
    int height = 2 * kPadding + 22 + 14 + kControlHeight + 28 + kControlHeight + 4 * kGap + 8;
    if (title.size() > 28) height += 20;
    if (!people.empty()) height += 14 + PeoplePicker::HeightFor(people.size()) + 2 * kGap;
    Build(host, height);
    if (!window_) return;
    heading_->SetText(TrF("Add members to {0}", title));
    window_->SetWindowTitle(TrF("Add members to {0}", title));
    const bool anyone = !people.empty();
    picker_->SetPeople(std::move(people));
    peopleCaption_->SetVisible(anyone);
    idsCaption_->SetText(prompt);
    UpdateAdd();
    window_->Show();
    // No one to tick: straight to typing.
    if (!anyone) ids_->SetFocus(true);
}

void ChatCubeAddMembersWindow::Build(UltraCanvasWindowBase* host, int height) {
    WindowConfig wc;
    wc.title = Tr("Add members");
    wc.width = kWindowWidth;
    wc.height = height;
    wc.resizable = false;
    wc.type = WindowType::Dialog;
    wc.backgroundColor = L().ground;
    // Over the main window, centred on it and on its monitor.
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
    window_->onWindowClosed = [this]() { closed_ = true; };

    auto page = std::make_shared<UltraCanvasContainer>("cc-add-page");
    page->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(kPadding, 24, kPadding, 24);
    window_->AddChild(page);

    heading_ = MakeLabel("cc-add-heading", "", 14.0f);
    heading_->SetFontWeight(FontWeight::Bold);
    heading_->SetWrap(TextWrap::WrapWord);
    heading_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    page->AddChild(heading_);

    peopleCaption_ = MakeLabel("cc-add-people-caption", Tr("People from your chats"), 9.0f, &Look::inkMuted);
    page->AddChild(peopleCaption_);
    picker_ = std::make_unique<PeoplePicker>("cc-add-people", kContentWidth);
    picker_->onChanged = [this]() { UpdateAdd(); };
    page->AddChild(picker_->Element());

    idsCaption_ = MakeLabel("cc-add-ids-caption", "", 9.0f, &Look::inkMuted);
    idsCaption_->SetWrap(TextWrap::WrapWord);
    idsCaption_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    page->AddChild(idsCaption_);
    ids_ = MakeInput("cc-add-ids", "", kContentWidth);
    ids_->onTextChanged = [this](const std::string&) { UpdateAdd(); };
    ids_->onEnterPressed = [this](const std::string&) {
        Add();
        return true;
    };
    ids_->onEscapePressed = [this]() {
        Close();
        return true;
    };
    page->AddChild(ids_);

    status_ = MakeLabel("cc-add-status", "", 9.0f, &Look::inkMuted);
    status_->SetWrap(TextWrap::WrapWord);
    status_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    status_->SetVisible(false);
    page->AddChild(status_);

    auto spacer = MakeLabel("cc-add-spacer", "", kTextFont);
    spacer->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    page->AddChild(spacer);

    auto buttons = MakeRow("cc-add-buttons", 10);
    buttons->size.width = CSSLayout::Dimension::Px(static_cast<float>(kContentWidth));
    buttons->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::End);
    auto cancel = MakeButton("cc-add-cancel", Tr("Cancel"), 90);
    cancel->SetOnClick([this]() { Close(); });
    buttons->AddChild(cancel);
    add_ = MakeButton("cc-add-add", Tr("Add"), 90, true);
    add_->SetOnClick([this]() { Add(); });
    buttons->AddChild(add_);
    page->AddChild(buttons);
}

void ChatCubeAddMembersWindow::UpdateAdd() {
    if (!add_) return;
    add_->SetDisabled(busy_ || (picker_->Ticked().empty() && Trim(ids_->GetText()).empty()));
    add_->RequestRedraw();
}

void ChatCubeAddMembersWindow::Add() {
    if (!window_ || busy_) return;
    std::vector<std::string> ids;
    for (const PickablePerson& p : picker_->Ticked()) ids.push_back(p.contactId);
    std::stringstream stream(ids_->GetText());
    std::string item;
    while (std::getline(stream, item, ',')) {
        std::string id;
        for (char ch : item) {
            if (ch != ' ' && ch != '\t') id += ch;
        }
        if (!id.empty() && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    if (ids.empty() || !onAdd) return;
    busy_ = true;
    status_->SetText(Tr("Adding to the group\xE2\x80\xA6"));
    status_->SetVisible(true);
    UpdateAdd();
    window_->RequestRedraw();
    onAdd(conversationId_, ids);
}

void ChatCubeAddMembersWindow::Done() {
    Close();
}

void ChatCubeAddMembersWindow::Failed(const std::string& why) {
    busy_ = false;
    if (!window_) return;
    status_->SetText(why);
    status_->SetVisible(true);
    UpdateAdd();
    window_->RequestRedraw();
}

} // namespace ChatCube
