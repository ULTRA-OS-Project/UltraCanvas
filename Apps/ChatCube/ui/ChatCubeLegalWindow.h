// Apps/ChatCube/ui/ChatCubeLegalWindow.h
// The terms of service and the privacy declaration, to read: the text ChatCube
// brings (ChatCubeRules.h), formatted, in a window over the one it was asked
// for in.
//
//   +----------------------------------------------+
//   | Terms of service - ChatCube                  |
//   |  +----------------------------------------+  |
//   |  | Terms of service - ChatCube            |  |
//   |  | Version ...                            |  |
//   |  +----------------------------------------+  |
//   | [Privacy declaration] [Deutsch]      [Close] |
//   +----------------------------------------------+
//
// They are written in German and in English: shown in German when ChatCube
// speaks German, in English otherwise, and a button changes that.
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubeRules.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasTextArea;
}

namespace ChatCube {

class ChatCubeLegalWindow {
public:
    ChatCubeLegalWindow() = default;
    ~ChatCubeLegalWindow();
    ChatCubeLegalWindow(const ChatCubeLegalWindow&) = delete;
    ChatCubeLegalWindow& operator=(const ChatCubeLegalWindow&) = delete;

    // Opens over `host` with that text; open already, it shows it instead.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, LegalText text);
    void Close();

    std::function<void(const std::string& url)> onOpenLink;     // a web address in the text

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void Fill();

    LegalText text_ = LegalText::Terms;
    bool german_ = false;
    bool closed_ = true;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>   window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> words_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>   other_, language_;
};

} // namespace ChatCube
