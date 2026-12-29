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
//   |  +--------------------------------+  |
//   |  | Security code                  |  |
//   |  | 48213  09177  55021  83340     |  |
//   |  | 11906  72458  30064  91827     |  |
//   |  | 60512  27749  08133  45690     |  |
//   |  | Read it to each other ...      |  |
//   |  | [We both see this code]        |  |
//   |  +--------------------------------+  |
//   |                              [Close] |
//   +--------------------------------------+
//
// The security code is for ChatCube's own contacts (UltraIM_FetchSecurityCode):
// the same digits on both screens when the two have each other's key and
// nobody is in between. Said to match, the window keeps that on this device
// and says when it was; Undo takes it back.
//
// When they were last online is what their network says, and only while they
// are not: ChatCube's relay for a ChatCube contact (who may keep it to
// themselves, Settings > Messages > Last online), Telegram and Matrix for
// theirs. A network that says nothing of who is online (Signal, Mastodon)
// has neither line. The window follows the person as they come and go
// (Update), and closes when their chat leaves the list (Removed).
//
// Version: 0.2.0 - the security code: compared, or not yet
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMTypes.h"

#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasButton;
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
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildCode();
    void FetchCode();           // asks for the code of the person shown
    void FillCode();
    void SetVerified(bool verified);
    std::string Address() const;

    UltraIMConversation chat_;
    bool direct_ = false;
    bool closed_ = true;
    UltraIMSecurityCode code_;          // no groups: not known (yet), and not shown
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);    // answers come later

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
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    codeCard_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        codeDigits_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer>    codeMark_;        // compared: the tick and the day
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        codeMarkText_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        codeText_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        codeSecrecy_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       codeMatch_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>       codeUndo_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>        status_;
};

} // namespace ChatCube
