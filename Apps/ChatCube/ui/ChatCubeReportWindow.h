// Apps/ChatCube/ui/ChatCubeReportWindow.h
// Somebody, a group or messages of ChatCube's own network reported to the
// people who run the relay: why - the house rules, as reasons -, a few words,
// and what exactly goes with it.
//
//   +------------------------------------------+
//   | Report Alice - ChatCube                  |
//   | Report Alice                             |
//   | What is wrong?                           |
//   |  ( ) Sexual abuse of children            |
//   |  (o) Violence or threats                 |
//   |  ...                                     |
//   |  [ What happened? (You may leave ...)  ] |
//   | The message you chose goes with it: ...  |
//   |                  [Cancel] [Send report]  |
//   +------------------------------------------+
//
// The relay reads no messages, so a report brings what it is about: the text
// of the messages chosen in the chat, never a picture or a file. The window
// says so before anything is sent. The other networks have moderators and
// menus of their own (ChatCubeWindow::Report).
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasContainer;
class UltraCanvasLabel;
class UltraCanvasRadio;
class UltraCanvasTextArea;
}

namespace ChatCube {

class ChatCubeReportWindow {
public:
    struct About {
        std::string name;           // the person's, or the group's
        bool        isGroup = false;
        size_t      messages = 0;   // how many of theirs go with the report
    };
    // The answer of a report sent: "" when it arrived, else why not.
    using Answer = std::function<void(const std::string& problem)>;

    ChatCubeReportWindow() = default;
    ~ChatCubeReportWindow();
    ChatCubeReportWindow(const ChatCubeReportWindow&) = delete;
    ChatCubeReportWindow& operator=(const ChatCubeReportWindow&) = delete;

    // Opens over `host`, nothing chosen yet. `send` sends the report with the
    // reason's id and the words written, and answers when it knows; the
    // window closes on an answer without a problem.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, const About& about,
              std::function<void(const std::string& reason, const std::string& note, Answer answer)> send);
    void Close();

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void FitToWidth(int width);
    void Choose(size_t reason);
    void Send();
    void SetStatus(const std::string& text, bool problem);

    About about_;
    std::function<void(const std::string&, const std::string&, Answer)> send_;
    int  chosen_ = -1;
    std::map<UltraCanvas::CSSLayout::Element*, float> builtWidths_;     // FitWidths, on a phone
    bool sending_ = false;
    bool closed_ = true;
    int  round_ = 0;            // which opening an answer is for
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>             window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>          page_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasRadio>> reasons_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>           note_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>              status_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>             go_;
};

} // namespace ChatCube
