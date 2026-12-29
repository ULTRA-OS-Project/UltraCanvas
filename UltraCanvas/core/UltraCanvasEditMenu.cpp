// core/UltraCanvasEditMenu.cpp
// Cut, Copy, Paste and Select All for a text element, as a menu
// Version: 1.1.0 - entries of the element's own above the commands
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasEditMenu.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <string>
#include <utility>

namespace UltraCanvas {

    EditCommands GetEditCommands(UltraCanvasUIElement& element) {
        EditCommands commands;
        if (element.IsDisabled()) return commands;
        if (element.IsAccessiblePassword()) {
            commands.paste = true;
            commands.selectAll = true;
            return commands;
        }
        IAccessibleText* text = element.GetAccessibleTextInterface();
        if (!text) return commands;
        int start = 0, end = 0;
        const bool selected = text->GetSelection(start, end) && start != end;
        const bool editable = !text->IsReadOnly();
        commands.cut = selected && editable;
        commands.copy = selected;
        commands.paste = editable;
        commands.selectAll = text->GetCharacterCount() > 0;
        return commands;
    }

    bool SendEditCommand(UltraCanvasUIElement& element, UCKeys key) {
        UltraCanvasWindowBase* window = element.GetWindow();
        if (!window) return false;
        // What the key does can take the element out of its window.
        const auto keepAlive = element.weak_from_this().lock();
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.virtualKey = key;
        event.ctrl = true;
        event.targetWindow = window->GetWindowWeakPtr();
        event.nativeWindowHandle = window->GetNativeHandle();
        const bool taken = element.OnEvent(event);
        element.RequestRedraw();
        return taken;
    }

    bool ShowEditMenu(UltraCanvasUIElement& element, const UCEvent& event,
                      std::shared_ptr<UltraCanvasMenu>& menu) {
        return ShowEditMenu(element, event, menu, {});
    }

    bool ShowEditMenu(UltraCanvasUIElement& element, const UCEvent& event,
                      std::shared_ptr<UltraCanvasMenu>& menu, std::vector<MenuItemData> entriesAbove) {
        const EditCommands commands = GetEditCommands(element);
        UltraCanvasWindowBase* window = element.GetWindow();
        if (!commands.Any() || !window) return false;

        if (auto* app = entriesAbove.empty() ? UltraCanvasApplicationBase::GetCurrent() : nullptr) {
            if (app->ShowEditMenuNative(element, event.pointerWindow)) return true;
        }

        menu = std::make_shared<UltraCanvasMenu>("EditMenu", 0, 0, entriesAbove.empty() ? 180 : 220, 0);
        menu->SetMenuType(MenuType::PopupMenu);
        for (MenuItemData& item : entriesAbove) menu->AddItem(std::move(item));
        if (!entriesAbove.empty()) menu->AddItem(MenuItemData::Separator());
        // The element owns the menu; a weak capture keeps a click on an item
        // that outlives a destroyed element harmless.
        const std::weak_ptr<UltraCanvasUIElement> weakElement = element.weak_from_this();
        const bool byFinger = event.fromTouch;
        auto add = [&](const std::string& label, const char* shortcut, UCKeys key, bool enabled) {
            auto run = [weakElement, key]() {
                if (auto target = weakElement.lock()) SendEditCommand(*target, key);
            };
            // A finger has no keys: the shortcuts are a mouse's menu's.
            MenuItemData item = byFinger ? MenuItemData::Action(label, run)
                                         : MenuItemData::ActionWithShortcut(label, shortcut, run);
            item.enabled = enabled;
            menu->AddItem(std::move(item));
        };
        add(Tr("Cut"), "Ctrl+X", UCKeys::X, commands.cut);
        add(Tr("Copy"), "Ctrl+C", UCKeys::C, commands.copy);
        add(Tr("Paste"), "Ctrl+V", UCKeys::V, commands.paste);
        add(Tr("Select All"), "Ctrl+A", UCKeys::A, commands.selectAll);
        menu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
        return true;
    }

} // namespace UltraCanvas
