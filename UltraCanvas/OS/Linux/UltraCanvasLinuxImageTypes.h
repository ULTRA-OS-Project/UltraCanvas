// OS/Linux/UltraCanvasLinuxImageTypes.h
// The picture formats taken from the clipboard, the best first, where a
// program offers a picture in several. Shared by the X11 and Wayland
// clipboard backends.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include <array>
#include <cstddef>
#include <string>

namespace UltraCanvas {
namespace LinuxImageTypes {

    // GIF last: it has 256 colours, and a program that offers a picture in
    // another format as well has all of them there.
    inline constexpr std::array<const char*, 6> kReadable = {
        "image/png", "image/jpeg", "image/bmp", "image/webp", "image/tiff", "image/gif"};

    // The place of a format in that list; past its end for any other.
    inline size_t RankOf(const std::string& mimeType) {
        size_t rank = 0;
        while (rank < kReadable.size() && mimeType != kReadable[rank]) ++rank;
        return rank;
    }

} // namespace LinuxImageTypes
} // namespace UltraCanvas
