// Apps/ChatCube/ui/ChatCubeMessageWindow.cpp
// A message whole, in a window of its own (ChatCubeMessageWindow.h).
// Author: UltraCanvas Framework

#include "ChatCubeMessageWindow.h"
#include "ChatCubeControls.h"
#include "ChatCubeTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 720;
constexpr int kWindowHeight = 640;
constexpr float kWordsFont = 11.0f;
constexpr size_t kNameLength = 48;     // bytes of a suggested file name, before ".md"

} // namespace

std::string MarkdownFileName(const std::string& text) {
    // The first line with words: a heading's, without its #s.
    std::string line;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        line = Trim(text.substr(start, end - start));
        start = end + 1;
        if (!line.empty() && line.find_first_not_of("`~-=*_#>| \t") != std::string::npos) break;
        line.clear();
    }
    std::string name;
    bool space = false;
    for (char c : line) {
        const unsigned char u = static_cast<unsigned char>(c);
        // Letters and digits of any script, and a few marks; the rest, a
        // file name's forbidden characters among them, is a space.
        if (std::isalnum(u) || u >= 0x80 || c == '-' || c == '.' || c == '(' || c == ')' || c == ',') {
            if (space && !name.empty()) name += ' ';
            space = false;
            name += c;
        } else {
            space = true;
        }
        if (name.size() >= kNameLength) break;
    }
    // Not cut inside a character.
    while (!name.empty() && (static_cast<unsigned char>(name.back()) & 0xC0) == 0x80) name.pop_back();
    if (!name.empty() && static_cast<unsigned char>(name.back()) >= 0xC0) name.pop_back();
    while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
    while (!name.empty() && name.front() == '.') name.erase(0, 1);
    return (name.empty() ? std::string("message") : name) + ".md";
}

void SaveMessageAsMarkdown(UltraCanvasWindowBase* parent, const std::string& text,
                           std::function<void(const std::string& status)> done) {
    FileDialogOptions opts;
    opts.SetTitle(Tr("Save the message as Markdown"))
        .SetDefaultFileName(MarkdownFileName(text))
        .AddFilter(Tr("Markdown"), std::vector<std::string>{"md", "markdown"})
        .AddFilter(Tr("All files"), std::vector<std::string>{"*"})
        .SetParentWindow(parent);
    UltraCanvasFileLoader::SaveFileDialog(opts, [text, done](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        // The words as they were written, a line break at the end as a text
        // file has one.
        std::string body = text;
        if (body.empty() || body.back() != '\n') body += '\n';
        std::string error;
        const bool saved = UltraCanvasFileLoader::SaveFile(path, std::vector<uint8_t>(body.begin(), body.end()), error);
        if (done) done(saved ? TrF("Saved to {0}", path) : TrF("Could not save to {0}", path));
    });
}

ChatCubeMessageWindow::~ChatCubeMessageWindow() {
    Close();
}

void ChatCubeMessageWindow::Close() {
    if (window_) {
        // Closed from its own button, the window is still handling that
        // click: it is let go once the click is over.
        std::shared_ptr<UltraCanvasWindow> old = std::move(window_);
        if (!closed_) old->Close();
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread([old]() {});
    }
    words_.reset();
    status_.reset();
    save_.reset();
    closed_ = true;
}

void ChatCubeMessageWindow::Show(UltraCanvasWindowBase* host, const UltraIMMessage& message, const std::string& sender,
                                 bool markdown) {
    message_ = message;
    sender_ = sender;
    markdown_ = markdown;
    if (!window_ || closed_) {
        Close();
        Build(host);
        if (!window_) return;
        Fill();
        window_->Show();
        return;
    }
    status_->SetText("");
    Fill();
    window_->RaiseAndFocus();
}

void ChatCubeMessageWindow::Update(const UltraIMMessage& message) {
    if (!IsOpen() || message.clientMessageId != message_.clientMessageId || message.text == message_.text) return;
    message_ = message;
    Fill();
}

void ChatCubeMessageWindow::Removed(const std::string& messageId) {
    if (IsOpen() && !messageId.empty() && messageId == message_.messageId) Close();
}

void ChatCubeMessageWindow::Build(UltraCanvasWindowBase* host) {
    WindowConfig wc;
    wc.title = "ChatCube";          // who wrote it, once filled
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

    auto page = std::make_shared<UltraCanvasContainer>("cc-message-page");
    page->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(14, 16, 14, 16);
    window_->AddChild(page);

    // The words: read only, wrapped, scrolled here - the bubble's height is
    // the chat's, this window's is the message's.
    words_ = std::make_shared<UltraCanvasTextArea>("cc-message-words");
    words_->SetReadOnly(true);
    words_->SetWordWrap(true);
    words_->SetShowLineNumbers(false);
    words_->SetHighlightCurrentLine(false);
    words_->SetFontSize(kWordsFont);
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

    // ---- what Copy and Save did, and the buttons, at the foot ------------------
    auto bottom = MakeRow("cc-message-bottom", 10);
    status_ = MakeLabel("cc-message-status", "", 9.0f, &Look::inkMuted);
    status_->SetWrap(TextWrap::WrapWord);
    status_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    bottom->AddChild(status_);
    auto copy = MakeIconButton("cc-message-copy", "copy", Tr("Copy"), 100);
    copy->SetOnClick([this]() {
        // As it was written: Markdown pastes as Markdown.
        if (status_) status_->SetText(SetClipboardText(message_.text) ? Tr("Copied") : std::string());
        if (window_) window_->RequestRedraw();
    });
    bottom->AddChild(copy);
    save_ = MakeButton("cc-message-save", Tr("Save as Markdown\xE2\x80\xA6"), 170);
    save_->SetOnClick([this]() {
        SaveMessageAsMarkdown(window_.get(), message_.text, [this, alive = std::weak_ptr<bool>(alive_)](const std::string& status) {
            if (alive.expired() || !status_) return;
            status_->SetText(status);
            if (window_) window_->RequestRedraw();
        });
    });
    bottom->AddChild(save_);
    auto close = MakeButton("cc-message-close", Tr("Close"), 90, true);
    close->SetOnClick([this]() { Close(); });
    bottom->AddChild(close);
    page->AddChild(bottom);

    OnLook(window_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
}

void ChatCubeMessageWindow::Fill() {
    if (!window_ || !words_) return;
    window_->SetWindowTitle(sender_.empty() ? Tr("Message - ChatCube") : TrF("Message from {0} - ChatCube", sender_));
    words_->SetEditingMode(markdown_ ? TextAreaEditingMode::MarkdownHybrid : TextAreaEditingMode::PlainText);
    words_->SetText(message_.text, false);
    save_->SetVisible(markdown_);
    window_->RequestRedraw();
}

} // namespace ChatCube
