// Apps/UltraToDo/core/ToDoBoard.h
// UltraToDo as a board: without a frame, filling the place the ULTRA OS
// desktop has between its bars, as its Sticker board and its widgets do. The
// desktop's own button for UltraToDo asks for it with the command line
// (main.cpp): --board, --move-board and --hide-board, the place written as
// "<x>,<y>,<width>,<height>" - the position in the pixels of the screen, the
// size in the window's own units, what SetWindowPosition and SetWindowSize
// take.
// The desktop knows the board among the windows by its title, kBoardTitle -
// the window's carries the version too - with the count of overdue tasks
// in front ("(2) UltraToDo").
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <charconv>
#include <optional>
#include <string>

namespace UltraToDo {

inline constexpr const char* kBoardTitle = "UltraToDo";

struct BoardArea {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool operator==(const BoardArea&) const = default;
};

// Nothing for a text that is not four numbers, or leaves no room.
inline std::optional<BoardArea> ParseBoardArea(const std::string& text) {
    BoardArea area;
    const char* at = text.data();
    const char* const end = at + text.size();
    int* const parts[] = {&area.x, &area.y, &area.width, &area.height};
    for (int i = 0; i < 4; ++i) {
        if (i > 0) {
            if (at == end || *at != ',') return std::nullopt;
            ++at;
        }
        const auto read = std::from_chars(at, end, *parts[i]);
        if (read.ec != std::errc()) return std::nullopt;
        at = read.ptr;
    }
    if (at != end || area.width <= 0 || area.height <= 0) return std::nullopt;
    return area;
}

} // namespace UltraToDo
