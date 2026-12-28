// Tests/UltraAlbumTests.cpp
// Unit tests for UltraAlbum's core (Apps/UltraAlbum/core) and the photo
// library beneath it (UltraCanvasPhotoLibrary): the listing Android hands
// over, EXIF dates, the texts of the headers in several languages' orders,
// a video's length, and the thumbnail store - what is asked for first, what
// is found again, and what goes when the folder is full. No window.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "core/AlbumDates.h"
#include "core/ThumbnailStore.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPhotoLibrary.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace UltraAlbum;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::PhotoLibraryAccess;
using UltraCanvas::PhotoLibraryItem;
namespace Detail = UltraCanvas::PhotoLibraryDetail;
namespace fs = std::filesystem;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}
static void Equal(const std::string& got, const std::string& want, const std::string& what) {
    Check(got == want, what + ": \"" + got + "\", not \"" + want + "\"");
}

static int64_t At(int year, int month, int day, int hour = 12, int minute = 0) {
    std::tm t{};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_isdst = -1;
    return static_cast<int64_t>(std::mktime(&t));
}

static void TestListing() {
    std::printf("Android's listing\n");
    const auto items = Detail::ParseListing(
        "12\t0\t1765700000500\t1765700001\t3000\t4000\t0\t1\t2500000\tIMG 1.jpg\tCamera\n"
        "13\t1\t1765700100000\t1765700101\t1920\t1080\t24300\t0\t9000000\tแมว😀.mp4\t\n"
        "14\t0\t1765700200000\n"                                               // fields missing
        "\t0\t1\t1\t1\t1\t0\t0\t1\tno id\tx\n"
        "15\t0\tabc\t-5\t-1\t\t0\t0\t99999999999999999999\tdamaged.jpg\tDownload");
    Check(items.size() == 3, "three whole lines of five: " + std::to_string(items.size()));
    if (items.size() != 3) return;
    Check(items[0].id == "12" && !items[0].isVideo && items[0].favourite, "a favourite photo");
    Check(items[0].takenAt == 1765700000 && items[0].modifiedAt == 1765700001, "milliseconds read as seconds");
    Check(items[0].width == 3000 && items[0].height == 4000 && items[0].fileSize == 2500000, "its size");
    Equal(items[0].album, "Camera", "its album");
    Check(items[1].isVideo && items[1].durationMs == 24300 && !items[1].favourite, "a video and its length");
    Equal(items[1].name, "แมว😀.mp4", "a name in Thai with an emoji");
    Check(items[1].album.empty(), "an album without a name");
    Check(items[2].takenAt == 0 && items[2].width == 0 && items[2].height == 0 && items[2].fileSize == 0,
          "damaged numbers are not known, the item stays");
    Check(Detail::ParseListing("").empty(), "nothing listed");
}

static void TestOrder() {
    std::printf("Newest first, a burst in its order\n");
    std::vector<PhotoLibraryItem> items(4);
    items[0].id = "9";    items[0].takenAt = 100;
    items[1].id = "10";   items[1].takenAt = 100;
    items[2].id = "11";   items[2].takenAt = 300;
    items[3].id = "7";    items[3].takenAt = 200;
    Detail::SortNewestFirst(items);
    Check(items[0].id == "11" && items[1].id == "7" && items[2].id == "10" && items[3].id == "9",
          "11, 7, 10, 9: " + items[0].id + ", " + items[1].id + ", " + items[2].id + ", " + items[3].id);
}

static void TestExifDate() {
    std::printf("EXIF dates\n");
    Check(Detail::ParseExifDate("2026:12:14 09:30:05") == At(2026, 12, 14, 9, 30) + 5, "a date in local time");
    Check(Detail::ParseExifDate("0000:00:00 00:00:00") == 0, "a clock never set");
    Check(Detail::ParseExifDate("2026:13:01 00:00:00") == 0, "no thirteenth month");
    Check(Detail::ParseExifDate("yesterday") == 0 && Detail::ParseExifDate("") == 0, "no date at all");
}

static void TestPatterns() {
    std::printf("A date without its year, a month without its day, in each language's order\n");
    // CLDR's own patterns.
    Equal(PatternWithout("EEEE, MMMM d, yyyy", 'y'), "EEEE, MMMM d", "English");
    Equal(PatternWithout("EEEE d MMMM yyyy", 'y'), "EEEE d MMMM", "French");
    Equal(PatternWithout("EEEE, d. MMMM yyyy", 'y'), "EEEE, d. MMMM", "German");
    Equal(PatternWithout("EEEE, d 'de' MMMM 'de' yyyy", 'y'), "EEEE, d 'de' MMMM", "Spanish");
    Equal(PatternWithout("EEEE, d MMMM yyyy 'г'.", 'y'), "EEEE, d MMMM", "Russian");
    Equal(PatternWithout("yyyy. MMMM d., EEEE", 'y'), "MMMM d., EEEE", "Hungarian");
    Equal(PatternWithout("yyyy年M月d日EEEE", 'y'), "M月d日EEEE", "Japanese");
    Equal(PatternWithout("yyyy년 M월 d일 EEEE", 'y'), "M월 d일 EEEE", "Korean");
    Equal(PatternWithout("EEEE، d MMMM yyyy", 'y'), "EEEE، d MMMM", "Arabic");
    Equal(PatternWithout("MMMM d, yyyy", 'd'), "MMMM yyyy", "English month");
    Equal(PatternWithout("d. MMMM yyyy", 'd'), "MMMM yyyy", "German month");
    Equal(PatternWithout("d 'de' MMMM 'de' yyyy", 'd'), "MMMM 'de' yyyy", "Spanish month");
    Equal(PatternWithout("yyyy年M月d日", 'd'), "yyyy年M月", "Japanese month");
    Equal(PatternWithout("yyyy년 M월 d일", 'd'), "yyyy년 M월", "Korean month");
    Equal(PatternWithout("yyyy. MMMM d.", 'd'), "yyyy. MMMM", "Hungarian month");
    Equal(PatternWithout("d MMM", 'y'), "d MMM", "a pattern without the field");
}

static void TestTitles() {
    std::printf("The headers\n");
    const int64_t now = At(2026, 12, 14, 0, 10);   // ten past midnight
    Equal(GroupTitle(At(2026, 12, 14, 0, 5), Grouping::Days, now), "Today", "five minutes ago");
    Equal(GroupTitle(At(2026, 12, 13, 23, 55), Grouping::Days, now), "Yesterday", "a quarter of an hour ago");
    Equal(GroupTitle(At(2026, 12, 13, 0, 1), Grouping::Days, now), "Yesterday", "yesterday's first minute");
    Equal(GroupTitle(At(2026, 12, 12, 23, 59), Grouping::Days, now), "Saturday, December 12", "the day before");
    Equal(GroupTitle(At(2025, 12, 14), Grouping::Days, now), "Sunday, December 14, 2025", "a year ago, with its year");
    Equal(GroupTitle(At(2026, 1, 1), Grouping::Days, At(2026, 1, 2)), "Yesterday", "New Year's Day");
    Equal(GroupTitle(At(2025, 12, 31), Grouping::Days, At(2026, 1, 1)), "Yesterday", "over the turn of the year");
    Equal(GroupTitle(At(2026, 12, 14), Grouping::Months, now), "December 2026", "a month");
    Equal(GroupTitle(At(2024, 2, 29), Grouping::Years, now), "2024", "a year");
}

static void TestLength() {
    std::printf("A video's length\n");
    Equal(LengthText(24300), "0:24", "seconds");
    Equal(LengthText(62000), "1:02", "a minute");
    Equal(LengthText(4325000), "1:12:05", "an hour");
    Equal(LengthText(200), "0:01", "a blink is not nothing");
    Equal(LengthText(59600), "1:00", "rounded up over the minute");
}

// A library that writes a file for each thumbnail, when told to.
class FakeLibrary : public UltraCanvas::UltraCanvasPhotoLibrary {
public:
    struct Asked {
        std::string id, path;
        std::function<void(bool)> done;
    };
    std::vector<Asked> asked;

    PhotoLibraryAccess GetAccess() override { return PhotoLibraryAccess::Full; }
    void RequestAccess(std::function<void(PhotoLibraryAccess)>) override {}
    bool OpenAccessSettings() override { return false; }
    void ListItems(std::function<void(std::vector<PhotoLibraryItem>)>) override {}
    void RequestThumbnail(const PhotoLibraryItem& item, int, const std::string& path,
                          std::function<void(bool)> done) override {
        asked.push_back({item.id, path, std::move(done)});
    }
    void RequestFile(const PhotoLibraryItem&, const std::string&, std::function<void(std::string)>) override {}

    void AnswerFirst(bool ok) {
        const Asked first = asked.front();
        asked.erase(asked.begin());
        if (ok) std::ofstream(PathFromUtf8(first.path)) << "picture";
        first.done(ok);
    }
    std::string Order() const {
        std::string out;
        for (const Asked& a : asked) out += (out.empty() ? "" : " ") + a.id;
        return out;
    }
};

static std::vector<ThumbnailStore::Wanted> Want(const std::vector<PhotoLibraryItem>& photos, int side = ThumbnailStore::kSide) {
    std::vector<ThumbnailStore::Wanted> out;
    for (const PhotoLibraryItem& photo : photos) out.push_back({photo, side});
    return out;
}

static std::vector<PhotoLibraryItem> Photos(int from, int to) {
    std::vector<PhotoLibraryItem> out;
    for (int i = from; i <= to; ++i) {
        PhotoLibraryItem item;
        item.id = std::to_string(i);
        item.modifiedAt = 1000 + i;
        out.push_back(item);
    }
    return out;
}

static void TestStore(const fs::path& root) {
    std::printf("Thumbnails: the ones in view first, each made once\n");
    const std::string folder = PathToUtf8(root / PathFromUtf8("ภาพ 😀"));
    FakeLibrary library;
    const auto photos = Photos(1, 30);
    {
        ThumbnailStore store(library, folder);
        std::string ready;
        store.onReady = [&ready](const std::string& id, const std::string& path, int) {
            ready += id + (fs::exists(PathFromUtf8(path)) ? "+ " : "- ");
        };
        Check(store.Find(photos[0]).empty(), "nothing is there at first");
        store.Want(Want(photos));
        Equal(library.Order(), "1 2 3 4 5 6", "six at once, in the order they were asked for");
        // A fast scroll: others are in view before the first are made.
        store.Want(Want(Photos(21, 23)));
        library.AnswerFirst(true);
        Equal(library.Order(), "2 3 4 5 6 21", "what is in view now comes before what was");
        Equal(ready, "1+ ", "told with a file that is there");
        Check(!store.Find(photos[0]).empty(), "found from now on");
        store.Want(Want(Photos(2, 3)));
        library.AnswerFirst(false);   // 2 fails
        library.AnswerFirst(true);    // 3
        Equal(library.Order(), "4 5 6 21", "what is being made is not asked for twice");
        store.Want(Want(Photos(2, 2)));
        Equal(library.Order(), "4 5 6 21", "what failed is not tried at every paint");
        Check(store.Failed() == 1, "one failed");
        store.ForgetFailures();
        store.Want(Want(Photos(2, 2)));
        Equal(library.Order(), "4 5 6 21 2", "but again once the gallery changed");
        Check(store.Find(photos[0], 1024).empty(), "the small one does not stand for a sharp one");
        Check(ThumbnailStore::SideFor(105) == 256 && ThumbnailStore::SideFor(320) == 256, "the grid's size up to a quarter more");
        Check(ThumbnailStore::SideFor(321) == 512 && ThumbnailStore::SideFor(1080) == 1024, "then a sharper one");
        Check(ThumbnailStore::SideFor(5000) == 1024, "and never more than the largest");
        PhotoLibraryItem edited = photos[0];
        edited.modifiedAt += 60;
        Check(store.Find(edited).empty(), "an edited photo's old picture is not shown for it");
    }
    // The answers still on their way find no store.
    const auto answerAll = [&library] { while (!library.asked.empty()) library.AnswerFirst(true); };
    answerAll();
    {
        ThumbnailStore store(library, folder);
        store.Fill(Photos(1, 12));   // 1, 3 and some others are there
        Check(library.asked.size() == 1, "the rest is made one at a time");
        const std::string first = library.Order();
        store.Want(Want(Photos(28, 29)));
        Equal(library.Order(), first + " 28 29", "what comes into view does not wait for it");
        store.PauseFill(true);
        answerAll();
        Check(library.asked.empty() && store.Find(Photos(12, 12)[0]).empty(), "and it stops while the app is away");
        store.PauseFill(false);
        Check(library.asked.size() == 1, "and goes on after");
        answerAll();
        bool all = true;
        for (const PhotoLibraryItem& photo : Photos(1, 12)) all = all && !store.Find(photo).empty();
        Check(all, "until all are made");
        store.Fill(Photos(1, 12));
        Check(library.asked.empty(), "and none twice");
        store.Fill(Photos(13, 14));
    }
    while (!library.asked.empty()) library.AnswerFirst(true);
    ThumbnailStore again(library, folder);
    Check(!again.Find(photos[0]).empty(), "found again at the next start");
    Check(again.Find(photos[19]).empty(), "one never made is not");
}

static void TestTrim(const fs::path& root) {
    std::printf("A full folder loses its oldest\n");
    const fs::path folder = root / "full";
    fs::create_directories(folder);
    const auto now = fs::file_time_type::clock::now();
    for (int i = 0; i < 5; ++i) {
        const fs::path file = folder / (std::to_string(i) + ".jpg");
        std::ofstream(file) << std::string(100, 'x');
        fs::last_write_time(file, now - std::chrono::hours(10 - i));   // 0 the oldest
    }
    std::ofstream(folder / "notes.txt") << std::string(1000, 'x');
    Check(ThumbnailStore::Trim(PathToUtf8(folder), 500) == 0, "within the limit nothing goes");
    Check(ThumbnailStore::Trim(PathToUtf8(folder), 250) == 3, "three go for 250 bytes");
    Check(!fs::exists(folder / "2.jpg") && fs::exists(folder / "3.jpg") && fs::exists(folder / "4.jpg"),
          "the oldest three");
    Check(fs::exists(folder / "notes.txt"), "another file is not the store's to delete");
}

int main() {
#ifndef _WIN32
    setenv("LC_ALL", "C", 1);   // the order of a date is the system's, whatever the language
#endif
    UltraCanvas::UltraLocalisation::SetLanguage("en");   // the headers are checked in English
    const fs::path root = fs::temp_directory_path() /
        ("ultraalbum-tests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    TestListing();
    TestOrder();
    TestExifDate();
    TestPatterns();
    TestTitles();
    TestLength();
    TestStore(root);
    TestTrim(root);
    std::error_code ec;
    fs::remove_all(root, ec);
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
