// Apps/ChatCube/ui/ChatCubeLinks.h
// The web addresses in a message's words: where each lies, and what opens it.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
#pragma once

#include <cstddef>
#include <string>
#include <vector>

// One address in a text: its bytes [begin, end) and the address to open -
// the text itself, or "https://" before it when it starts with "www.".
struct TextLink {
    size_t begin = 0;
    size_t end = 0;
    std::string url;
};

// The addresses in `text`, in order: "http://..." and "https://..." (in any
// case), and "www.<host>.<...>". One starts at the beginning or after a
// character that is no ASCII letter or digit and none of "@._-" (so
// "xhttp://" and "me@www.x.org" are none, "请看https://x.org" is one), and
// runs to a space, a line break, '<', '>', '"' or '`'. Sentence punctuation
// right after it is not part of it (".,;:!?'", and the full-width marks,
// closing quotes and the ellipsis past ASCII), nor a closing bracket that
// opens nowhere in it: "(see https://x.org/a)"
// gives https://x.org/a, while https://en.wikipedia.org/wiki/C_(language)
// keeps its ')'. An address is at least a host after its scheme; a "www."
// one needs a dot after the "www." as well. Nothing but http and https is
// ever made: no file:, javascript: or other scheme.
std::vector<TextLink> FindLinks(const std::string& text);
