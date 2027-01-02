// Apps/ChatCube/ui/ChatCubeForwardWindow.h
// Where the messages chosen in a chat go: a window over the main one, in
// two steps. The first - only when more than one network has chats to send
// to - asks which network; the second lists that network's chats, each
// with a box and its picture, and sends to those ticked.
//
//   Step 1 (several networks):          Step 2:
//   x  Forward to                       x  Forward to - Telegram
//      Choose the network                  [ Search the chats              ]
//      [ ChatCube              ]           [ ] (o) Anna
//      [ Telegram              ]           [x] (o) Bob
//      [ Matrix                ]           [ ] (#) ULTRA OS lounge (group)
//                                          ┌──────────────────────────────┐
//                                          │ [#] Picture - "read it"      │  what goes
//                                          └──────────────────────────────┘
//                                          [ Add a message (optional)     ]
//                                          [Back]            [Send to 1]
//
// The words typed under the preview go after what is forwarded, as a
// message of their own, to every chat ticked. The sending itself is the main
// window's (onSend); the window closes when Send is pressed.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasCheckbox;
class UltraCanvasContainer;
class UltraCanvasImageElement;
class UltraCanvasLabel;
class UltraCanvasTextInput;
}

namespace ChatCube {

class ChatCubeForwardWindow {
public:
    // A network that can be forwarded to.
    struct Network {
        std::string providerId;
        std::string name;
    };
    // A chat of a network, as the list shows it.
    struct Chat {
        std::string conversationId;
        std::string title;
        bool isGroup = false;
        std::string avatarPath;     // the person's or the group's picture ("" none: the initials)
        std::string colourKey;      // what the initials' colour goes by, as in the chat list
    };

    ChatCubeForwardWindow() = default;
    ~ChatCubeForwardWindow();

    // Opens the window over `host` (open already: it starts again with
    // these). `networks` in the order to offer them; with one, the window
    // opens on its chats. `preview`: what is being forwarded, in words;
    // `picture`: its picture, a file ("" none).
    void Show(UltraCanvas::UltraCanvasWindowBase* host, std::vector<Network> networks, const std::string& preview,
              const std::string& picture);
    void Close();
    bool IsOpen() const { return window_ && !closed_; }

    // A network's chats, to choose from (asked when the network is chosen).
    std::function<std::vector<Chat>(const std::string& providerId)> chatsOf;
    // Send was pressed: the network, the chats ticked (in the list's order)
    // and the words typed to go with it ("" none).
    std::function<void(const std::string& providerId, const std::vector<std::string>& conversationIds,
                       const std::string& note)> onSend;

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void ShowNetworks();
    void ShowChats(const std::string& providerId);
    void FillChats();
    void UpdateSend();
    void Send();
    std::string NetworkName(const std::string& providerId) const;

    std::vector<Network> networks_;
    std::string provider_;              // the network chosen ("" step 1)
    std::vector<Chat> chats_;           // its chats
    bool closed_ = true;

    struct ChatBox {
        std::string conversationId;
        std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> box;
    };
    std::vector<ChatBox> boxes_;        // the chats shown (the search lets them through)
    std::vector<std::string> ticked_;   // the chats ticked, kept while the search changes what is shown

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    window_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     heading_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> networkPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> networkList_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> chatPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> chatList_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     noChats_;
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> previewPicture_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     preview_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> note_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    back_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    send_;
};

} // namespace ChatCube
