// Apps/ChatCube/ui/ChatCubeUserWindow.h
// Who the open chat is with: opened by a click on the person's picture or
// name over the chat (a group's opens the group editor instead).
//
//   +--------------------------------------+
//   |              ( picture )             |
//   |               Bob Smith              |
//   |               (o) offline            |
//   |  +--------------------------------+  |
//   |  | ChatCube ID                    |  |
//   |  | 662c a32d 7688 ec3c ...   [Copy] |
//   |  | Last online                    |  |
//   |  | Today at 14:05                 |  |
//   |  +--------------------------------+  |
//   |                              [Close] |
//   +--------------------------------------+
//
// When they were last online is what their network says, and only while they
// are not: ChatCube's relay for a ChatCube contact (who may keep it to
// themselves, Settings > Messages > Last online), Telegram and Matrix for
// theirs. A network that says nothing of who is online (Signal, Mastodon)
// has neither line. The window follows the person as they come and go
// (Update), and closes when their chat leaves the list (Removed).
//
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMTypes.h"

#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasContainer;
class UltraCanvasImageElement;
class UltraCanvasLabel;
}

namespace ChatCube {

class ChatCubeUserWindow {
public:
    ChatCubeUserWindow() = default;
    ~ChatCubeUserWindow();

    // Opens the window over `host` for the person of `chat`, a 1:1
    // conversation (open already for another, it shows this one instead).
    // `direct` says the chat is ChatCube's own: its address is a ChatCube ID.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, const UltraIMConversation& chat, bool direct);
    // The chat changed - a new picture, online or gone: shown afresh when it is this one.
    void Update(const UltraIMConversation& chat);
    // The chat is gone from the list: the window closes.
    void Removed(const std::string& conversationId);
    void Close();
    bool IsOpenFor(const std::string& conversationId) const;

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void Fill();
    void ApplyColours();        // the avatar's and the presence dot's, which depend on who it is
    void CopyId();

    UltraIMConversation chat_;
    bool direct_ = false;
    bool closed_ = true;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>       window_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        initials_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> photo_;
    std::string                                           photoPath_;   // what photo_ has loaded
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        name_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    presenceRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    presenceDot_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        presence_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        idCaption_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        id_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    lastSeenField_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        lastSeen_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        status_;
};

} // namespace ChatCube
