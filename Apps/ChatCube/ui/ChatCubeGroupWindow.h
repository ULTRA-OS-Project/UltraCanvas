// Apps/ChatCube/ui/ChatCubeGroupWindow.h
// The group editor: a group's name and description, public or private, and
// its members - each with Message, and for the owner Remove and Block - and
// those blocked, with Unblock.
//
//   ULTRA OS lounge                                  12 members · public group
//   ┌ Group ───────────────────────────────────────────────────────────────┐
//   │ Name         [ ULTRA OS lounge                                     ] │
//   │ Description  [ Questions and news about ULTRA OS ...               ] │
//   │              [                                                     ] │
//   │ [Save]  [Make private]                          status               │
//   └──────────────────────────────────────────────────────────────────────┘
//   ┌ Members (12) ─────────────────────────────── [Add members] ──────────┐
//   │ [ Search members                                                   ] │
//   │ You (owner)                                                        ▲ │
//   │ Bob Smith                              [Message] [Remove] [Block]  ▼ │
//   └──────────────────────────────────────────────────────────────────────┘
//   ┌ Blocked (1) ─────────────────────────────────────────────────────────┐
//   │ Eve                                                       [Unblock]  │
//   └──────────────────────────────────────────────────────────────────────┘
//                                                           [Leave group]
//
// What may be changed follows the network and the role: a ChatCube group's
// description, public / private and blocking are ChatCube's (Matrix and
// Telegram groups show the name and the members); in a public group only its
// owner edits the name and description, in a private one any member; taking
// someone out is the owner's where the network has one. The actions that ask
// first (remove, block, leave, add) are the main window's, through the
// callbacks; the window follows the group as it changes (Update).
//
// The members scroll in a box of their own, as tall as the window leaves
// room for, and the words typed over them leave those whose name has them.
//
// Version: 0.2.2 - Window(): Add members opens its window over the editor
// Version: 0.2.1 - Block and the list of those blocked where the network keeps them (`blocking`: ChatCube's
//                  own and Telegram, whose bans they are), not ChatCube's alone
// Version: 0.2.0 - the members scroll in their card and are found by name; the title keeps its height
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMTypes.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasContainer;
class UltraCanvasLabel;
class UltraCanvasTextArea;
class UltraCanvasTextInput;
}

namespace ChatCube {

class ChatCubeGroupWindow {
public:
    ChatCubeGroupWindow() = default;
    ~ChatCubeGroupWindow();

    // Opens the editor for `group` over `host` (another group's editor, open
    // already, shows this one instead). `me` is the local user's id on the
    // group's network; `direct` says the group is ChatCube's own; `blocking`
    // that its network keeps members out (ChatCube's blocks, Telegram's
    // bans): the owner's Block and the list of those blocked.
    void Show(UltraCanvas::UltraCanvasWindowBase* host, const UltraIMConversation& group, const std::string& me,
              bool direct, bool blocking);
    // The group changed (a ConversationUpdate): shown afresh when it is this one.
    void Update(const UltraIMConversation& group);
    // The group is gone from the list (left, taken out): the editor closes.
    void Removed(const std::string& conversationId);
    void Close();
    bool IsOpenFor(const std::string& conversationId) const;
    // Its window while open (what Add members opens over), else null.
    UltraCanvas::UltraCanvasWindow* Window() const { return closed_ ? nullptr : window_.get(); }

    std::function<void(const std::string& text)> onStatus;
    std::function<std::string(const UltraIMConversation& group, const std::string& memberId)> nameOf;
    std::function<void(const std::string& providerId, const std::string& memberId)> onMessage;
    std::function<void(const std::string& conversationId, const std::string& memberId)> onRemove;
    std::function<void(const std::string& conversationId, const std::string& memberId)> onBlock;
    std::function<void(const std::string& conversationId)> onAddMembers;
    std::function<void(const std::string& conversationId, bool isPublic)> onSetPublic;
    std::function<void(const std::string& conversationId)> onLeave;
    // After a save: the group as the network answers it.
    std::function<void(const UltraIMConversation& group)> onChanged;

    // Whom the owner blocked, asked for again (after a block from the main window).
    void RefreshBlocked();

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    void Fill();
    void FillMembers();
    // The rows whose name has the words typed in the search field; the box
    // as tall as they are, or as the window leaves it.
    void FilterMembers();
    void Save();
    void Unblock(const std::string& memberId, const std::string& name);
    void SetStatus(const std::string& text);
    // The row under the description, gone while it has nothing in it.
    void ShowActions();
    std::string ProviderId() const;
    bool CanEdit() const;
    bool IsOwner() const;

    UltraIMConversation group_;
    std::string me_;
    bool direct_ = false;
    bool blocking_ = false;
    bool closed_ = true;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    window_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     heading_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     subtitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> name_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> descriptionField_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea>  description_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     editNote_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> actions_;        // Save, Make public, the status
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    save_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    publicButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     status_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     membersHeading_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    addMembers_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> membersCard_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> memberSearch_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     memberNote_;     // nobody found, or not all are listed
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> members_;
    struct MemberRow {
        std::string words;      // what the search looks in: the name, its case folded
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> row;
    };
    std::vector<MemberRow> memberRows_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> blockedCard_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     blockedHeading_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> blocked_;
};

} // namespace ChatCube
