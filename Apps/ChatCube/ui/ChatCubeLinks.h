// Apps/ChatCube/ui/ChatCubeLinks.h
// The web addresses in a message's words: where each lies, and what opens it;
// the word a double-click selects; and what of a message no dictionary knows.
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

// A part of a text: its bytes [begin, end). Not "TextRange": macOS's
// AERegistry.h (reached through Cocoa) has a struct of that name.
struct WordSpan {
    size_t begin = 0;
    size_t end = 0;
};

// The word a double-click on the character at byte `at` of `text` selects.
// A word is a run of letters and digits of any script (every character past
// ASCII but spaces, punctuation and symbols: a run of Chinese up to its
// punctuation is one), '_', and an apostrophe between two of them ("don't",
// "l’été"). On a punctuation mark or a symbol: that one character; on a
// space, or past the end: nothing (begin == end). `at` inside a character's
// UTF-8 bytes counts as that character.
WordSpan WordAt(const std::string& text, size_t at);

// The parts of a message whose words are in no dictionary and right as they
// are: `code` in a line and a fenced block (```, to the end while it is not
// closed yet), web addresses, the name in "@name" and "@name:server", the tag
// in "#tag", ":smiley:", and the command a message starts with ("/join").
// In the order they begin; they may overlap.
std::vector<WordSpan> PartsNotSpelled(const std::string& text);
