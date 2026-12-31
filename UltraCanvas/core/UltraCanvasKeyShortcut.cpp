// core/UltraCanvasKeyShortcut.cpp
// A key combination as a value. See the header.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasKeyShortcut.h"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace UltraCanvas {

namespace {
    // The keys that have a name rather than a character. The names are what
    // the backends of UltraCanvasGlobalShortcut read.
    struct NamedKey { UCKeys key; const char* name; };
    constexpr NamedKey kNamedKeys[] = {
        {UCKeys::Space, "Space"},       {UCKeys::Return, "Return"},     {UCKeys::Tab, "Tab"},
        {UCKeys::Escape, "Escape"},     {UCKeys::Backspace, "Backspace"}, {UCKeys::Delete, "Delete"},
        {UCKeys::Insert, "Insert"},     {UCKeys::Home, "Home"},         {UCKeys::End, "End"},
        {UCKeys::PageUp, "PageUp"},     {UCKeys::PageDown, "PageDown"}, {UCKeys::Left, "Left"},
        {UCKeys::Right, "Right"},       {UCKeys::Up, "Up"},             {UCKeys::Down, "Down"},
        {UCKeys::PrintScreen, "Print"}, {UCKeys::Pause, "Pause"},
    };
    // Other spellings a settings file may have.
    struct KeyAlias { const char* spelling; const char* name; };
    constexpr KeyAlias kAliases[] = {
        {"enter", "Return"}, {"esc", "Escape"},    {"del", "Delete"},      {"ins", "Insert"},
        {"prior", "PageUp"}, {"next", "PageDown"}, {"page_up", "PageUp"},  {"page_down", "PageDown"},
        {"printscreen", "Print"},
    };

    std::string Lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    std::string Trimmed(const std::string& text) {
        const size_t first = text.find_first_not_of(" \t");
        if (first == std::string::npos) return "";
        return text.substr(first, text.find_last_not_of(" \t") - first + 1);
    }

    bool IsFunctionKey(const std::string& lower) {
        if (lower.size() < 2 || lower.size() > 3 || lower[0] != 'f' || lower[1] == '0') return false;
        int number = 0;
        for (size_t i = 1; i < lower.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(lower[i]))) return false;
            number = number * 10 + (lower[i] - '0');
        }
        return number >= 1 && number <= 24;
    }

    // The key's name as ToString writes it; "" for one nobody knows.
    std::string ProperKeyName(const std::string& text) {
        const std::string lower = Lower(text);
        if (lower.size() == 1) {
            const unsigned char c = static_cast<unsigned char>(lower[0]);
            if (c <= 0x20 || c >= 0x7F) return "";
            return std::string(1, static_cast<char>(std::toupper(c)));
        }
        if (IsFunctionKey(lower)) return "F" + lower.substr(1);
        for (const KeyAlias& alias : kAliases) {
            if (lower == alias.spelling) return alias.name;
        }
        for (const NamedKey& named : kNamedKeys) {
            if (lower == Lower(named.name)) return named.name;
        }
        return "";
    }
} // namespace

bool KeyShortcut::IsUsableGlobally() const {
    if (IsMetaAlone()) return true;
    if (key.empty()) return false;
    if (meta || ctrl || alt) return true;
    return IsFunctionKey(Lower(key)) || key == "Print" || key == "Pause";
}

std::string KeyShortcut::ToString() const {
    std::string text;
    const auto add = [&text](const std::string& part) {
        if (!text.empty()) text += '+';
        text += part;
    };
    if (meta) add("Super");
    if (ctrl) add("Ctrl");
    if (alt) add("Alt");
    if (shift) add("Shift");
    if (!key.empty()) add(key);
    return text;
}

KeyShortcut KeyShortcut::Parse(const std::string& text) {
    KeyShortcut shortcut;
    size_t start = 0;
    while (start <= text.size()) {
        size_t plus = text.find('+', start);
        // "Ctrl++": the plus key itself.
        if (plus == start && plus + 1 == text.size()) plus = std::string::npos;
        const std::string part = Trimmed(text.substr(start, plus == std::string::npos ? plus : plus - start));
        const std::string lower = Lower(part);
        if (lower == "super" || lower == "win" || lower == "meta" || lower == "logo") {
            shortcut.meta = true;
        } else if (lower == "ctrl" || lower == "control") {
            shortcut.ctrl = true;
        } else if (lower == "alt") {
            shortcut.alt = true;
        } else if (lower == "shift") {
            shortcut.shift = true;
        } else {
            const std::string name = ProperKeyName(part);
            if (name.empty() || !shortcut.key.empty()) return {};
            shortcut.key = name;
        }
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    if (shortcut.key.empty() && !shortcut.IsMetaAlone()) return {};
    return shortcut;
}

std::string KeyShortcut::KeyName(UCKeys key) {
    for (const NamedKey& named : kNamedKeys) {
        if (named.key == key) return named.name;
    }
    if (key >= UCKeys::F1 && key <= UCKeys::F12) {
        return "F" + std::to_string(static_cast<int>(key) - static_cast<int>(UCKeys::F1) + 1);
    }
    // The enum's values are ASCII there: letters, digits and punctuation.
    const int code = static_cast<int>(key);
    if (code > 0x20 && code < 0x7F) return ProperKeyName(std::string(1, static_cast<char>(code)));
    return "";
}

KeyShortcut KeyShortcut::FromEvent(const UCEvent& event) {
    KeyShortcut shortcut;
    shortcut.meta = event.meta;
    shortcut.ctrl = event.ctrl;
    shortcut.alt = event.alt;
    shortcut.shift = event.shift;
    shortcut.key = KeyName(event.virtualKey);
    return shortcut;
}

} // namespace UltraCanvas
