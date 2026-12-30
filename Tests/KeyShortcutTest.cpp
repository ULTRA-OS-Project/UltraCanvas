// Tests/KeyShortcutTest.cpp
// Key combinations as a program keeps them and as a person presses them:
// KeyShortcut read, written and taken from an event; UltraCanvasShortcutInput,
// the field that takes one by its being pressed, driven with key events and
// no window; and UltraDesktop's shortcuts (DesktopSettings::shortcuts) across
// a save, with what they come with, what is chosen and what is taken twice.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraDesktopSettings.h"

#include "UltraCanvasKeyShortcut.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasShortcutInput.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>

using namespace UltraCanvas;
using namespace UltraDesktop;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

UCEvent Key(UCEventType type, UCKeys key, const std::string& held = "") {
    UCEvent event;
    event.type = type;
    event.virtualKey = key;
    event.meta = held.find('m') != std::string::npos;
    event.ctrl = held.find('c') != std::string::npos;
    event.alt = held.find('a') != std::string::npos;
    event.shift = held.find('s') != std::string::npos;
    return event;
}

void TestValue() {
    std::cout << "A combination as text\n";
    const auto same = [](const std::string& text, const std::string& written) {
        const std::string got = KeyShortcut::Parse(text).ToString();
        Check(got == written, "\"" + text + "\" is \"" + written + "\"" + (got == written ? "" : ", not \"" + got + "\""));
    };
    same("Super+Shift+S", "Super+Shift+S");
    same("shift + super + s", "Super+Shift+S");
    same("Win+space", "Super+Space");
    same("Meta", "Super");
    same("control+alt+del", "Ctrl+Alt+Delete");
    same("ctrl++", "Ctrl++");
    same("Alt+;", "Alt+;");
    same("f11", "F11");
    same("Super+Page_Up", "Super+PageUp");
    same("PrintScreen", "Print");
    for (const char* none : {"", "Shift", "Ctrl+Alt", "Super+", "Super+V+B", "Super+Hyper", "F25", "Super+F0", "Super+\xC3\x84"}) {
        same(none, "");
    }
    Check(KeyShortcut::Parse("Super").IsMetaAlone() && !KeyShortcut::Parse("Super+A").IsMetaAlone(), "the Super key alone");
    const auto usable = [](const char* text) { return KeyShortcut::Parse(text).IsUsableGlobally(); };
    Check(usable("Super") && usable("Super+V") && usable("Ctrl+Alt+T") && usable("Alt+Tab") && usable("F12") &&
                  usable("Shift+F12") && usable("Print") && usable("Pause"),
          "what a program may take from every other");
    Check(!usable("") && !usable("A") && !usable("Shift+A") && !usable("Return") && !usable("Shift+Tab") && !usable("Left"),
          "and what nobody could type any more");

    Check(KeyShortcut::FromEvent(Key(UCEventType::KeyDown, UCKeys::Space, "m")).ToString() == "Super+Space" &&
                  KeyShortcut::FromEvent(Key(UCEventType::KeyDown, UCKeys::V, "ms")).ToString() == "Super+Shift+V",
          "taken from the press of a key");
    // Every key with a name is read back as itself.
    std::set<std::string> names;
    bool backAgain = true;
    for (int code = 0; code < 1024; ++code) {
        const std::string name = KeyShortcut::KeyName(static_cast<UCKeys>(code));
        if (name.empty()) continue;
        names.insert(name);
        KeyShortcut shortcut;
        shortcut.meta = true;
        shortcut.key = name;
        backAgain = backAgain && KeyShortcut::Parse(shortcut.ToString()) == shortcut;
    }
    Check(backAgain && names.size() > 60 && names.count("A") && names.count("Space") && names.count("F12") && names.count("+"),
          "every key's name is read back (" + std::to_string(names.size()) + " keys)");
}

void TestField() {
    std::cout << "The field that takes one\n";
    auto field = CreateShortcutInput("field", 0, 0, 180, 28);
    int changed = 0, listening = 0, stopped = 0;
    std::string refused;
    field->onChanged = [&changed](const KeyShortcut&) { ++changed; };
    field->onListening = [&](bool on) { ++(on ? listening : stopped); };
    field->onAccept = [&refused](const KeyShortcut& s) { return refused.empty() || s.ToString() != refused; };
    const auto down = [&](UCKeys key, const char* held = "") { return field->OnEvent(Key(UCEventType::KeyDown, key, held)); };
    const auto up = [&](UCKeys key, const char* held = "") { return field->OnEvent(Key(UCEventType::KeyUp, key, held)); };

    Check(field->GetText() == "None", "none at first");
    field->SetShortcut(KeyShortcut::Parse("Super+V"));
    Check(field->GetText() == "Super+V" && changed == 0, "shows the one it is given, and calls nobody");
    down(UCKeys::S, "m");
    up(UCKeys::S, "m");
    Check(field->GetShortcut().ToString() == "Super+V", "takes nothing while it does not listen");

    field->StartListening();
    Check(field->IsListening() && listening == 1 && field->GetText() != "Super+V", "listens, and says so");
    down(UCKeys::LeftMeta);
    Check(field->GetText().rfind("Super+", 0) == 0, "shows the modifiers held: " + field->GetText());
    down(UCKeys::LeftShift, "m");
    down(UCKeys::S, "ms");
    Check(!field->IsListening() && stopped == 1 && changed == 1 && field->GetText() == "Super+Shift+S",
          "takes the combination and stops: " + field->GetText());
    down(UCKeys::S, "ms");   // the key still held repeats
    up(UCKeys::S, "ms");
    up(UCKeys::LeftShift, "ms");
    up(UCKeys::LeftMeta, "m");
    Check(!field->IsListening() && changed == 1, "its repeats and its release are the same press");

    field->StartListening();
    down(UCKeys::LeftMeta);
    down(UCKeys::LeftMeta, "m");   // a held key repeats
    up(UCKeys::LeftMeta, "m");
    Check(field->GetText() == "Super" && changed == 2, "the Super key alone, let go");

    field->SetTakesMetaAlone(false);
    field->SetShortcut(KeyShortcut::Parse("Super+V"));
    field->StartListening();
    down(UCKeys::LeftMeta);
    up(UCKeys::LeftMeta, "m");
    Check(field->IsListening(), "but not where that is somebody else's");
    down(UCKeys::A);
    down(UCKeys::Return);
    Check(field->IsListening() && changed == 2, "a key everybody types is passed over");
    down(UCKeys::Escape);
    up(UCKeys::Escape);
    Check(!field->IsListening() && changed == 2 && field->GetText() == "Super+V", "Escape keeps the one there is");

    field->StartListening();
    down(UCKeys::Backspace);
    up(UCKeys::Backspace);
    Check(!field->IsListening() && changed == 3 && field->GetShortcut().IsEmpty() && field->GetText() == "None",
          "Backspace takes it away");

    refused = "Super+L";
    field->SetShortcut(KeyShortcut::Parse("Super+V"));
    field->StartListening();
    down(UCKeys::LeftMeta);
    down(UCKeys::L, "m");
    up(UCKeys::L, "m");
    Check(!field->IsListening() && changed == 3 && field->GetText() == "Super+V", "one that is refused changes nothing");

    field->StartListening();
    UCEvent lost;
    lost.type = UCEventType::FocusLost;
    field->OnEvent(lost);
    Check(!field->IsListening() && listening == stopped, "another element's focus ends the listening");
}

void TestDesktop() {
    std::cout << "The desktop's shortcuts\n";
    DesktopSettings settings, loaded;
    Check(settings.Shortcut("apps", true) == "Super" && settings.Shortcut("switch-windows", true) == "Alt+Tab" &&
                  settings.Shortcut("clipboard", true) == "Super+V" && settings.Shortcut("snip", true) == "Super+Shift+S" &&
                  settings.Shortcut("lock", true) == "Super+L",
          "what they come with");
    Check(settings.Shortcut("apps", false).empty() && settings.Shortcut("switch-windows", false).empty() &&
                  settings.Shortcut("lock", false).empty() && settings.Shortcut("snip", false) == "Super+Shift+S",
          "beside another desktop the session's keys are that one's");
    bool written = true;
    for (const ShortcutAction& action : DesktopSettings::ShortcutActions()) {
        const KeyShortcut shortcut = KeyShortcut::Parse(action.shortcut);
        written = written && shortcut.IsUsableGlobally() && shortcut.ToString() == action.shortcut &&
                  !ShortcutActionLabel(action).empty();
    }
    Check(written, "each is a combination as KeyShortcut writes it");

    settings.SetShortcut("apps", "Super+A", true);
    settings.SetShortcut("lock", "", true);
    settings.SetShortcut("snip", "Super+Shift+S", true);
    Check(settings.shortcuts.size() == 2, "what is chosen is kept, what it comes with is not");
    Check(loaded.FromJson(settings.ToJson()) && loaded.shortcuts == settings.shortcuts &&
                  loaded.Shortcut("apps", true) == "Super+A" && loaded.Shortcut("lock", true).empty(),
          "across a save, none too");
    settings.SetShortcut("apps", "Super", true);
    Check(settings.shortcuts.count("apps") == 0, "set back, it is no choice any more");
    Check(loaded.FromJson(R"({"shortcuts":{"apps":"win+space","clipboard":"V","snip":7,"lock":"nonsense"}})") &&
                  loaded.Shortcut("apps", true) == "Super+Space" && loaded.Shortcut("clipboard", true) == "Super+V" &&
                  loaded.Shortcut("snip", true) == "Super+Shift+S" && loaded.Shortcut("lock", true) == "Super+L",
          "written by hand: read as meant, what is none left as it comes");

    DesktopSettings fresh;
    Check(DesktopSettings::BackwardShortcut("Alt+Tab") == "Alt+Shift+Tab" &&
                  DesktopSettings::BackwardShortcut("Alt+Shift+Tab").empty() && DesktopSettings::BackwardShortcut("Super").empty(),
          "the way back is the same with Shift");
    Check(fresh.ShortcutUsedBy("Super+V", "snip", true) == "clipboard" && fresh.ShortcutUsedBy("Super+V", "clipboard", true).empty() &&
                  fresh.ShortcutUsedBy("Super+B", "snip", true).empty() && fresh.ShortcutUsedBy("", "snip", true).empty(),
          "one that another action has");
    Check(fresh.ShortcutUsedBy("Alt+Shift+Tab", "snip", true) == "switch-windows" &&
                  fresh.ShortcutUsedBy("Super+S", "switch-windows", true) == "snip" &&
                  fresh.ShortcutUsedBy("Super", "clipboard", false).empty(),
          "the way back counts, and what is not taken does not");
}

void TestHold() {
    std::cout << "The desktop lets go of them for a while\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() /
            ("ultracanvas-shortcuts-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::string settings = PathToUtf8(folder / "ultraos" / "desktop.json");
    Check(!DesktopSettings::ShortcutsHeld(settings), "nobody asked");
    DesktopSettings::HoldShortcuts(settings, true);
    Check(DesktopSettings::ShortcutsHeld(settings), "asked to");
    DesktopSettings::HoldShortcuts(settings, false);
    Check(!DesktopSettings::ShortcutsHeld(settings), "and taken back");
    DesktopSettings::HoldShortcuts(settings, true);
    for (const auto& entry : std::filesystem::directory_iterator(folder / "ultraos")) {
        std::filesystem::last_write_time(entry.path(), std::filesystem::file_time_type::clock::now() - std::chrono::minutes(2));
    }
    Check(!DesktopSettings::ShortcutsHeld(settings), "one that was never taken back is over in a minute");
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
}

} // namespace

int main() {
    TestValue();
    TestField();
    TestDesktop();
    TestHold();
    std::cout << (g_failures ? "FAILED: " + std::to_string(g_failures) : std::string("All tests passed")) << "\n";
    return g_failures ? 1 : 0;
}
