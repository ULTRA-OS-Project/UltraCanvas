// Apps/ChatCube/ui/ChatCubeLegalWindow.cpp
// The terms and the privacy declaration, to read - see the header.
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeLegalWindow.h"
#include "ChatCubeControls.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 760;
constexpr int kWindowHeight = 660;
constexpr float kWordsFont = 11.0f;

} // namespace

ChatCubeLegalWindow::~ChatCubeLegalWindow() { Close(); }

void ChatCubeLegalWindow::Close() {
    if (window_) {
        // Closed from its own button, the window is still handling that
        // click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    words_.reset();
    other_.reset();
    language_.reset();
    closed_ = true;
}

void ChatCubeLegalWindow::Show(UltraCanvasWindowBase* host, LegalText text) {
    text_ = text;
    const bool open = window_ && !closed_;
    if (!open) {
        german_ = ReadsGermanFirst();
        Close();
        Build(host);
        if (!window_) return;
    }
    Fill();
    if (open) window_->RaiseAndFocus();
    else window_->Show();
}

void ChatCubeLegalWindow::Build(UltraCanvasWindowBase* host) {
    WindowConfig wc;
    wc.title = "ChatCube";          // the text's name, once filled
    wc.width = kWindowWidth;
    wc.height = kWindowHeight;
    wc.resizable = true;
    wc.type = WindowType::Dialog;
    wc.backgroundColor = L().ground;
    wc.parentWindow = host;         // over it, centred on it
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
        if (event.type != UCEventType::KeyUp || event.virtualKey != UCKeys::Escape) return false;
        Close();
        return true;
    };

    auto page = std::make_shared<UltraCanvasContainer>("cc-legal-page");
    page->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(14, 16, 14, 16);
    window_->AddChild(page);

    words_ = std::make_shared<UltraCanvasTextArea>("cc-legal-words");
    words_->SetReadOnly(true);
    words_->SetWordWrap(true);
    words_->SetShowLineNumbers(false);
    words_->SetHighlightCurrentLine(false);
    words_->SetFontSize(kWordsFont);
    words_->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    words_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    words_->onMarkdownLinkClick = [this](const std::string& url) {
        if (onOpenLink) onOpenLink(url);
    };
    OnLook(words_, [](UltraCanvasTextArea& area) {
        area.SetBackgroundColor(L().panel);
        area.SetTextColor(L().ink);
        area.SetBorders(1.0f, L().line, 10.0f);
    });
    page->AddChild(words_);

    auto bottom = MakeRow("cc-legal-bottom", 8);
    bottom->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);
    other_ = MakeButton("cc-legal-other", "", 170);
    other_->SetOnClick([this]() {
        text_ = text_ == LegalText::Terms ? LegalText::Privacy : LegalText::Terms;
        Fill();
    });
    bottom->AddChild(other_);
    language_ = MakeButton("cc-legal-language", "", 100);
    language_->SetOnClick([this]() {
        german_ = !german_;
        Fill();
    });
    bottom->AddChild(language_);
    bottom->AddStretchSpacer();
    auto close = MakeButton("cc-legal-close", Tr("Close"), 100, true);
    close->SetOnClick([this]() { Close(); });
    bottom->AddChild(close);
    page->AddChild(bottom);

    OnLook(window_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
}

void ChatCubeLegalWindow::Fill() {
    if (!window_ || !words_) return;
    const std::string terms = Tr("Terms of service"), privacy = Tr("Privacy declaration");
    const bool isTerms = text_ == LegalText::Terms;
    window_->SetWindowTitle((isTerms ? terms : privacy) + " - ChatCube");
    words_->SetText(LegalMarkdown(text_, german_), false);
    words_->SetCursorPosition(LineColumnIndex{0, 0});
    words_->SetFirstVisibleLine(0);
    other_->SetText(isTerms ? privacy : terms);
    // Each language by its own name, whichever ChatCube speaks.
    language_->SetText(german_ ? "English" : "Deutsch");
    window_->RequestRedraw();
}

} // namespace ChatCube
