// Apps/UltraAlbum/core/AlbumDates.h
// How the album says when: the day, month and year headers over the photos,
// the label beside the scroll handle, a video's length. In the interface
// language, in the order the reader's formats give a date.
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace UltraAlbum {

// What the photos stand together by. The values are the switch's segments.
enum class Grouping { Years = 0, Months = 1, Days = 2 };

// The header of the group a photo taken at `takenAt` belongs to, `now` being
// the present moment (seconds since the epoch, both): "Today", "Yesterday",
// "Sunday, December 14", with the year for an earlier one; "December 2026";
// "2026".
std::string GroupTitle(int64_t takenAt, Grouping grouping, int64_t now);

// "December 2026".
std::string MonthTitle(int64_t takenAt);

// "0:24", "1:02", "1:12:05".
std::string LengthText(int64_t durationMs);

// A CLDR date pattern without one of its fields and what joined it to the
// others: "EEEE, MMMM d, yyyy" without 'y' is "EEEE, MMMM d", "yyyy年M月d日"
// without 'd' is "yyyy年M月". Exposed for the tests.
std::string PatternWithout(std::string_view pattern, char field);

} // namespace UltraAlbum
