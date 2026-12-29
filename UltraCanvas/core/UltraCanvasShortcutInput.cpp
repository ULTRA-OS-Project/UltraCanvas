// core/UltraCanvasShortcutInput.cpp
// A field that takes a key combination by its being pressed. See the header.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasShortcutInput.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"

#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {

    UltraCanvasShortcutInput::UltraCanvasShortcutInput(const std::string& identifier, float x, float y, float w, float h)
        : UltraCanvasButton(identifier, x, y, w, h) {
        SetGrowToFitText(false);   // one of a column of fields: as wide as the others whatever it shows
        onClick = [this]() { StartListening(); };
        ShowText();
    }

    UltraCanvasShortcutInput::~UltraCanvasShortcutInput() = default;

    void UltraCanvasShortcutInput::SetShortcut(const KeyShortcut& shortcut) {
        shortcut_ = shortcut;
        if (!listening_) ShowText();
    }

    void UltraCanvasShortcutInput::StartListening() {
        if (listening_ || IsDisabled()) return;
        SetFocus(true);
        listening_ = true;
        metaTap_ = false;
        releasing_ = UCKeys::Unknown;
        SetThemeVariant(ButtonVariant::Selected);
        ShowText();
        WatchMetaTap();
        if (onListening) onListening(true);
    }

    void UltraCanvasShortcutInput::StopListening() {
        if (!listening_) return;
        listening_ = false;
        metaTap_ = false;
        watching_.reset();
        metaTapWatch_.reset();
        SetThemeVariant(ButtonVariant::Standard);
        ShowText();
        if (onListening) onListening(false);
    }

    void UltraCanvasShortcutInput::WatchMetaTap() {
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        // Where the session gives the shortcuts out, asking for one is a
        // question to the person: the field's own keys have to do.
        if (!takesMetaAlone_ || !app || UltraCanvasGlobalShortcut::IsSessionManaged()) return;
        watching_ = std::make_shared<int>(0);
        auto watch = std::make_unique<UltraCanvasGlobalShortcut>();
        const std::weak_ptr<int> watching = watching_;
        const bool started = watch->Start("Super", [this, app, watching]() {
            // The watch's own thread. The field is asked about on the UI
            // thread alone, where it ends.
            app->PostToUIThread([this, watching]() {
                if (!watching.expired()) TakeMetaAlone();
            });
        });
        if (started) metaTapWatch_ = std::move(watch);
    }

    void UltraCanvasShortcutInput::TakeMetaAlone() {
        KeyShortcut metaAlone;
        metaAlone.meta = true;
        Take(metaAlone, UCKeys::Unknown);
    }

    // The shortcut there is; while it listens the modifiers held, or what to do.
    void UltraCanvasShortcutInput::ShowText(const UCEvent* held) {
        std::string text;
        if (!listening_) {
            text = shortcut_.IsEmpty() ? Tr("None") : shortcut_.ToString();
        } else {
            KeyShortcut modifiers;
            if (held) {
                const bool down = held->type == UCEventType::KeyDown;
                const UCKeys key = held->virtualKey;
                // A modifier's own event does not count it yet when it goes
                // down (X11), and still does when it goes up.
                modifiers.meta = IsShortcutMeta(key) ? down : held->meta;
                modifiers.ctrl = key == UCKeys::LeftCtrl || key == UCKeys::RightCtrl ? down : held->ctrl;
                modifiers.alt = key == UCKeys::LeftAlt || key == UCKeys::RightAlt ? down : held->alt;
                modifiers.shift = key == UCKeys::LeftShift || key == UCKeys::RightShift ? down : held->shift;
            }
            text = modifiers.IsEmpty() ? Tr("Press the keys\xE2\x80\xA6") : modifiers.ToString() + "+\xE2\x80\xA6";
        }
        if (text != GetText()) SetText(text);
    }

    void UltraCanvasShortcutInput::Take(const KeyShortcut& shortcut, UCKeys pressed) {
        // The key is still down: its repeats and its release are this
        // press's, not the start of another (Return would click the button).
        releasing_ = pressed;
        const bool same = shortcut == shortcut_;
        const bool taken = same || shortcut.IsEmpty() || !onAccept || onAccept(shortcut);
        if (taken) shortcut_ = shortcut;
        StopListening();
        if (taken && !same && onChanged) onChanged(shortcut_);
    }

    bool UltraCanvasShortcutInput::ListenTo(const UCEvent& event) {
        const UCKeys key = event.virtualKey;
        if (event.type == UCEventType::KeyUp) {
            if (IsShortcutMeta(key) && metaTap_ && takesMetaAlone_ && !metaTapWatch_) {
                TakeMetaAlone();
                return true;
            }
            if (IsShortcutMeta(key)) metaTap_ = false;
            // Windows tells of Print Screen only when it is let go.
            if (key == UCKeys::PrintScreen) {
                const KeyShortcut shortcut = KeyShortcut::FromEvent(event);
                if (shortcut.IsUsableGlobally()) {
                    Take(shortcut, UCKeys::Unknown);
                    return true;
                }
            }
            ShowText(&event);
            return true;
        }

        if (IsShortcutModifier(key)) {
            metaTap_ = IsShortcutMeta(key) && !event.ctrl && !event.alt && !event.shift;
            ShowText(&event);
            return true;
        }
        metaTap_ = false;
        if (!event.meta && !event.ctrl && !event.alt && !event.shift) {
            if (key == UCKeys::Escape) {
                releasing_ = key;
                StopListening();
                return true;
            }
            if (key == UCKeys::Backspace || key == UCKeys::Delete) {
                Take(KeyShortcut(), key);
                return true;
            }
        }
        // Tab goes on to the next element, which ends the listening.
        if (key == UCKeys::Tab && !event.meta && !event.ctrl && !event.alt) return false;
        const KeyShortcut shortcut = KeyShortcut::FromEvent(event);
        if (shortcut.IsUsableGlobally() && !shortcut.key.empty()) Take(shortcut, key);
        return true;
    }

    bool UltraCanvasShortcutInput::OnEvent(const UCEvent& event) {
        // Always: a field hidden or switched off while it listens lets go too.
        if (event.type == UCEventType::FocusLost) {
            releasing_ = UCKeys::Unknown;
            StopListening();
            return UltraCanvasButton::OnEvent(event);
        }
        if (IsDisabled() || !IsVisible()) return false;
        if (event.type == UCEventType::KeyDown || event.type == UCEventType::KeyUp) {
            if (releasing_ != UCKeys::Unknown) {
                const bool mine = event.virtualKey == releasing_;
                if (!mine || event.type == UCEventType::KeyUp) releasing_ = UCKeys::Unknown;
                if (mine) return true;
            }
            if (listening_) return ListenTo(event);
        }
        return UltraCanvasButton::OnEvent(event);
    }

} // namespace UltraCanvas
