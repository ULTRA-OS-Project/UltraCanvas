// Apps/UltraDesktop/ui/UltraDesktopCardContent.h
// What a paste brings to the Sticker board, without any of its windows: the
// clipboard read into files, a text or a picture, a text split into a note's
// title and body, and the files the board keeps for itself - a pasted
// picture has no file of its own, so the board writes one.
//
// The category picker, the card dialog and the board (UltraDesktopCardDialogs,
// UltraDesktopCategoryBoard) use it; Tests/UltraDesktopCardContentTest.cpp
// runs it over a clipboard of its own.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasClipboard;
    struct UCEvent;
}

namespace UltraDesktop {

// One of the three, the others empty.
struct CardContent {
    std::vector<std::string> files;     // files and folders that exist, as paths in UTF-8
    std::string text;                   // UTF-8, "\n" line ends
    std::vector<std::uint8_t> picture;  // as the clipboard holds it
    std::string pictureType;            // "image/png", ...

    bool Empty() const { return files.empty() && text.empty() && picture.empty(); }
};

// The clipboard as something for a card. Copied files first - their paths
// are on the clipboard as text as well -, then text, then a picture; but a
// picture whose only text is its address (a browser's "Copy image") is the
// picture. Empty when there is nothing of the three, or no clipboard.
CardContent ReadCardContent(UltraCanvas::UltraCanvasClipboard* clipboard);

// Ctrl+V, Cmd+V on a Mac, Shift+Insert - pressed.
bool IsPasteKey(const UltraCanvas::UCEvent& event);

// A text as a note: its first line the title, the rest the body. A first
// line too long for a title is cut at a word there, and the body then holds
// the whole text.
struct NoteText {
    std::string title;
    std::string body;
};
NoteText SplitNoteText(const std::string& text);

// A note is kept in the desktop's settings, which are read and written
// whole: a text longer than this becomes a text file on the board instead.
constexpr std::size_t kLongestNote = 16 * 1024;

// The folder the board keeps its own files in - UltraDesktop's data folder,
// "stickerboard" in it; "" when the system names no such folder.
std::string BoardFolder();
// Whether `path` is one of them: a file no other program knows of, which
// goes when its card goes.
bool IsBoardFile(const std::string& path, const std::string& folder = BoardFolder());

// The pasted picture (or text) as a new file in `folder`, "Pasted picture
// 2026-12-24 14-05-12.png". A PNG, JPEG, GIF or WebP as it came, any other
// format as PNG. "" when it is no picture or could not be written.
std::string KeepPastedPicture(const std::vector<std::uint8_t>& bytes, const std::string& type,
                              const std::string& folder = BoardFolder());
std::string KeepPastedText(const std::string& text, const std::string& folder = BoardFolder());
// Removes a file of the board's own again; any other path is left alone.
void DropBoardFile(const std::string& path, const std::string& folder = BoardFolder());

} // namespace UltraDesktop
