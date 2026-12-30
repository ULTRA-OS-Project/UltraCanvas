// Apps/ChatCube/ui/ChatCubeExtension.h
// Where another edition of ChatCube joins in with features of its own
// (UltraCanvasAppExtension.h). ChatCube itself registers none. The messages,
// conversations and people are UltraIM's (UltraIM/UltraIM.h), which such a feature
// calls directly.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAppExtension.h"
#include "UltraCanvasMenu.h"
#include "UltraIM/UltraIMTypes.h"

#include <string>
#include <vector>

namespace ChatCube {

class ChatCubeWindow;

class ChatCubeExtension {
public:
    virtual ~ChatCubeExtension() = default;

    // The menu of the + beside the message field is being built, for the
    // open conversation: `items` go under the program's own.
    virtual void ExtendFeatureMenu(ChatCubeWindow& window, const std::string& providerId,
                                   const std::string& conversationId,
                                   std::vector<UltraCanvas::MenuItemData>& items) {
        (void)window;
        (void)providerId;
        (void)conversationId;
        (void)items;
    }

    // A message's context menu is being built: `items` go above "Report"
    // and the deletes.
    virtual void ExtendMessageMenu(ChatCubeWindow& window, const std::string& providerId,
                                   const UltraIMMessage& message,
                                   std::vector<UltraCanvas::MenuItemData>& items) {
        (void)window;
        (void)providerId;
        (void)message;
        (void)items;
    }
};

} // namespace ChatCube
