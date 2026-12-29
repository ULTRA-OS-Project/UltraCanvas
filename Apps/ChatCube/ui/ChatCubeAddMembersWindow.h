// Apps/ChatCube/ui/ChatCubeAddMembersWindow.h
// Add members: the people of the chat list on the group's network who are not
// in it yet, to tick, and a field for anyone else's address.
//
//   Add members to Weekend plans
//   People from your chats
//   ┌──────────────────────────────┐
//   │ [x] Bob Smith                │
//   │ [ ] Carol Jones              │
//   └──────────────────────────────┘
//   Anyone else: their IDs, separated by commas
//   [                              ]
//   (why it failed)
//                       [Cancel] [Add]
//
// The main window does the adding (onAdd) and answers with Done or Failed:
// the window closes when it worked and says why when it did not.
//
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "ChatCubePeoplePicker.h"
#include "UltraCanvasWindow.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasLabel;
class UltraCanvasTextInput;
}

namespace ChatCube {

class ChatCubeAddMembersWindow {
public:
    ChatCubeAddMembersWindow() = default;
    ~ChatCubeAddMembersWindow();

    // `people`: those to tick; `prompt`: over the field, what to type there
    // (the network's kind of address). Another group's, open already, gives way.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, const std::string& conversationId, const std::string& title,
              std::vector<PickablePerson> people, const std::string& prompt);
    void Close();
    bool IsOpenFor(const std::string& conversationId) const;

    // The addresses to add, the ticked first; the window waits for Done or Failed.
    std::function<void(const std::string& conversationId, const std::vector<std::string>& ids)> onAdd;
    void Done();
    void Failed(const std::string& why);

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host, int height);
    void Add();
    void UpdateAdd();

    std::string conversationId_;
    bool closed_ = true;
    bool busy_ = false;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    window_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     heading_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     peopleCaption_;
    std::unique_ptr<PeoplePicker>                      picker_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     idsCaption_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> ids_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     status_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    add_;
};

} // namespace ChatCube
