// include/UltraCanvasShortcutInput.h
// A field that takes a key combination by its being pressed: it shows the
// shortcut there is ("Super+V", "None"), a click - or Space - makes it listen,
// and the next combination pressed is the new one. While it listens Escape
// keeps the old shortcut, Backspace takes it away, and a click elsewhere, Tab
// or another window coming to the front ends the listening. A combination
// nobody could give to one program (a bare letter, Return) is passed over.
//
// What a keyboard sends to another program does not reach it: a combination
// the window manager or Windows holds does nothing here. A program whose own
// global shortcuts would answer meanwhile lets them go in onListening.
//
//   auto field = CreateShortcutInput("snip", 0, 0, 180, 28);
//   field->SetShortcut(KeyShortcut::Parse("Super+Shift+S"));
//   field->onChanged = [](const KeyShortcut& s) { Save(s.ToString()); };
//
// It is a button - its look, its theme, its focus - that keeps the keys to
// itself while it listens.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasButton.h"
#include "UltraCanvasKeyShortcut.h"

#include <functional>
#include <memory>
#include <string>

namespace UltraCanvas {

    class UltraCanvasGlobalShortcut;

    class UltraCanvasShortcutInput : public UltraCanvasButton {
    public:
        explicit UltraCanvasShortcutInput(const std::string& identifier, float x = -1, float y = -1,
                                          float w = -1, float h = -1);
        ~UltraCanvasShortcutInput() override;

        // Shows `shortcut` and calls nothing.
        void SetShortcut(const KeyShortcut& shortcut);
        const KeyShortcut& GetShortcut() const { return shortcut_; }

        // Whether the Super key pressed and let go by itself counts (on by
        // default).
        void SetTakesMetaAlone(bool takes) { takesMetaAlone_ = takes; }
        bool TakesMetaAlone() const { return takesMetaAlone_; }

        // What a click does. Listening ends by itself; StopListening ends it
        // early, with the shortcut as it was.
        void StartListening();
        void StopListening();
        bool IsListening() const { return listening_; }

        // The person pressed a new combination, or took the old one away
        // (KeyShortcut::IsEmpty).
        std::function<void(const KeyShortcut& shortcut)> onChanged;
        // Asked before a new combination is taken: false keeps the old one
        // (another action has it already). Not asked when it is taken away.
        std::function<bool(const KeyShortcut& shortcut)> onAccept;
        std::function<void(bool listening)> onListening;

        bool OnEvent(const UCEvent& event) override;
        std::string GetAccessibleValueText() const override { return GetText(); }

    private:
        bool ListenTo(const UCEvent& event);
        void Take(const KeyShortcut& shortcut, UCKeys pressed);
        void ShowText(const UCEvent* held = nullptr);
        void TakeMetaAlone();
        void WatchMetaTap();

        KeyShortcut shortcut_;
        bool takesMetaAlone_ = true;
        bool listening_ = false;
        bool metaTap_ = false;               // Super went down and no other key since
        // Sees the keys that do not come here, where the platform has it: of
        // Super+Space, whose Space the window manager takes for the next
        // keyboard layout, only the Super key comes - which is no tap.
        std::unique_ptr<UltraCanvasGlobalShortcut> metaTapWatch_;
        std::shared_ptr<int> watching_;      // gone: a tap still on its way comes too late
        UCKeys releasing_ = UCKeys::Unknown;   // the key that ended it, until it is let go
    };

    inline std::shared_ptr<UltraCanvasShortcutInput> CreateShortcutInput(const std::string& identifier, float x,
                                                                         float y, float w, float h) {
        return std::make_shared<UltraCanvasShortcutInput>(identifier, x, y, w, h);
    }

} // namespace UltraCanvas
