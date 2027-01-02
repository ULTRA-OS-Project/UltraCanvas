// Apps/ChatCube/ui/ChatCubeMessageWindow.h
// A message too long for its bubble, whole: its words in a window of their
// own, formatted when they are Markdown, scrolled there, with Copy, Save as
// Markdown and Close at the foot.
//
//   +--------------------------------------------------------------+
//   |  # Heading                                                ^  |
//   |  The words, formatted, as long as they are ...            |  |
//   |                                                           v  |
//   |  Copied                [Copy] [Save as Markdown...] [Close]  |
//   +--------------------------------------------------------------+
//
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMTypes.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasLabel;
class UltraCanvasTextArea;
class UltraCanvasButton;
}

namespace ChatCube {

// The name a message is offered to be saved under: its first heading, or its
// first words, without what a file name cannot hold, and ".md".
std::string MarkdownFileName(const std::string& text);

// Asks where (the framework's save dialog, over `parent`) and writes the
// message's words as they were written - its Markdown, marks and all - as a
// UTF-8 file. `done` gets the line to show: saved where, or why not; nothing
// when the dialog was cancelled.
void SaveMessageAsMarkdown(UltraCanvas::UltraCanvasWindowBase* parent, const std::string& text,
                           std::function<void(const std::string& status)> done);

class ChatCubeMessageWindow {
public:
    ChatCubeMessageWindow() = default;
    ~ChatCubeMessageWindow();
    ChatCubeMessageWindow(const ChatCubeMessageWindow&) = delete;
    ChatCubeMessageWindow& operator=(const ChatCubeMessageWindow&) = delete;

    // Opens the window over `host` with `message`, from `sender` (open
    // already, it shows this one instead). `markdown`: the words are
    // Markdown, shown formatted and offered to be saved as such.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, const UltraIMMessage& message, const std::string& sender,
              bool markdown);
    // The message changed (edited) or went (`messageId`, the network's id):
    // shown afresh, or the window closes.
    void Update(const UltraIMMessage& message);
    void Removed(const std::string& messageId);
    void Close();
    bool IsOpen() const { return window_ && !closed_; }

    // A link in the words was clicked: what opens it (ChatCube's own, which
    // opens http and https only).
    std::function<void(const std::string& url)> onOpenLink;

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void Fill();

    UltraIMMessage message_;
    std::string sender_;
    bool markdown_ = false;
    bool closed_ = true;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>   window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> words_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>    status_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   save_;
    // Expires with this: the Save dialog's answer can come after it.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace ChatCube
