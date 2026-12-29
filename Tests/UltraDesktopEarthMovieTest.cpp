// Tests/UltraDesktopEarthMovieTest.cpp
// The kept pictures of the Earth as a video file (UltraDesktopEarthMovie):
// pictures this test makes go through the collection into a movie, and VideoFX
// reads it back - its size, its length, the pictures in their order, the line
// under them; one picture that is damaged is left out, and a movie that is
// stopped or cannot be written leaves no file and keeps the one it was to
// replace. Skips itself where VideoFX has no encoder.
//
// `--movie <collection folder> <view> <file>` makes a movie of the last week
// of a real collection (its folder holds one folder per view).
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEarthArchive.h"
#include "UltraDesktopEarthMovie.h"
#include "UltraDesktopWidgetViews.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"

#include <VideoFX/VideoFX.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraDesktop;
namespace fs = std::filesystem;

namespace {

int failures = 0;

void Check(bool passed, const std::string& what) {
    std::cout << (passed ? "  ok   " : "  FAIL ") << what << "\n";
    if (!passed) ++failures;
}

std::string BytesOf(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

size_t FilesIn(const fs::path& folder) {
    size_t files = 0;
    for (const auto& entry : fs::directory_iterator(folder)) files += entry.is_regular_file() ? 1 : 0;
    return files;
}

// A JPEG of one colour, as a service would send it.
std::string Jpeg(const fs::path& folder, int width, int height, uint8_t red, uint8_t green, uint8_t blue) {
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (size_t i = 0; i < pixels.size(); i += 4) {
        pixels[i] = red;
        pixels[i + 1] = green;
        pixels[i + 2] = blue;
        pixels[i + 3] = 255;
    }
    const auto image = UCImageRaster::FromRgba(pixels.data(), width, height);
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::JPEG;
    const fs::path path = folder / "one.jpg";
    if (!image || !image->Save(PathToUtf8(path), options).empty()) return {};
    const std::string bytes = BytesOf(path);
    fs::remove(path);
    return bytes;
}

// The colour in the middle of the picture shown at `seconds`, and the brightest in the band under it.
struct Seen {
    int red = -1, green = -1, blue = -1;
    int band = -1;
};
Seen SeenAt(const std::string& path, double seconds, int pictureHeight) {
    Seen seen;
    VideoFX::VideoFXFrame frame;
    if (VideoFX::VideoFX_ExtractFrame(path, seconds, frame) != VideoFX::VideoFXResult::Ok || !frame.IsValid()) return seen;
    const uint8_t* middle = frame.pixels.data() + (static_cast<size_t>(pictureHeight / 2) * frame.width + frame.width / 2) * 4;
    seen.red = middle[0];
    seen.green = middle[1];
    seen.blue = middle[2];
    for (int y = pictureHeight + 2; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            seen.band = std::max<int>(seen.band, frame.pixels[(static_cast<size_t>(y) * frame.width + x) * 4 + 1]);
        }
    }
    return seen;
}

int MovieOf(const std::string& folder, const std::string& viewId, const std::string& path) {
    const EarthView* view = FindEarthView(viewId);
    if (!view) {
        std::cerr << "no view " << viewId << "\n";
        return 2;
    }
    EarthMovieRequest request;
    request.archive = EarthArchive(PathFromUtf8(folder));
    request.view = viewId;
    request.times = EarthTimesOf(request.archive.Times(viewId), "week");
    request.path = path;
    for (const std::string& time : request.times) {
        request.captions.push_back(FormatMoment(time) + " · " + EarthServiceCredit(*view, time));
    }
    std::string error;
    const auto from = std::chrono::steady_clock::now();
    const bool written = WriteEarthMovie(request, nullptr, error);
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - from;
    std::cout << (written ? "written: " : "not written: ") << request.times.size() << " pictures in " << took.count()
              << " s " << error << "\n";
    return written ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    UCImage::InitializeImageSubsysterm("UltraDesktopEarthMovieTest");
    if (argc == 5 && std::string(argv[1]) == "--movie") return MovieOf(argv[2], argv[3], argv[4]);
    std::cout << "UltraDesktopEarthMovieTest\n";
    if (!EarthMovie::Available()) {
        std::cout << "  skipped: this VideoFX writes no video\n";
        return 0;
    }
    const std::string type = EarthMovie::UsualType();
    std::cout << "  as " << type << "\n";

    const fs::path folder = fs::temp_directory_path() / PathFromUtf8("ultradesktop-earthmovie-ä-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path out = folder / "out";
    fs::create_directories(out);
    const EarthArchive archive(folder / "Earth");

    // Six days of the sea's temperature, a picture a day: three red, three
    // blue, one of an odd size and one that is no picture between them.
    constexpr int kWidth = 321, kHeight = 160;
    EarthPicture picture;
    picture.ok = true;
    picture.view = "sea";
    EarthMovieRequest request;
    request.archive = archive;
    request.view = "sea";
    request.path = PathToUtf8(out / PathFromUtf8("Die Erde – Wärme." + type));
    bool stored = true;
    for (int day = 1; day <= 7; ++day) {
        picture.time = "2026-12-0" + std::to_string(day);
        const bool red = day <= 3;
        const int size = day == 2 ? 2 : 1;
        picture.bytes = day == 4 ? std::string("not a picture")
                                 : Jpeg(folder, kWidth * size, kHeight * size, red ? 220 : 20, 20, red ? 20 : 220);
        stored = !picture.bytes.empty() && archive.Keep(picture) && stored;
        request.captions.push_back(picture.time + " · Test");
    }
    request.times = EarthTimesOf(archive.Times("sea"), "week");
    Check(stored && request.times.size() == 7, "seven pictures kept");

    std::string error = "x";
    double last = -1;
    bool forwards = true;
    const bool written = WriteEarthMovie(request, [&](double done) {
        forwards = forwards && done >= last;
        last = done;
        return true;
    }, error);
    Check(written && error.empty(), "a movie of them " + error);
    Check(forwards && last == 1.0, "its progress from nothing to all");
    Check(FilesIn(out) == 1, "one file, with nothing beside it");
    VideoFX::VideoFXMediaInfo info;
    Check(VideoFX::VideoFX_Probe(request.path, info) == VideoFX::VideoFXResult::Ok && info.HasVideo() && !info.HasAudio(),
          "it is a video");
    if (type == "webm") {
        Check(info.formatName.find("webm") != std::string::npos && info.HasVideo() &&
                      (info.streams[info.videoStreamIndex].codecName == "vp9" ||
                       info.streams[info.videoStreamIndex].codecName == "vp8"),
              "WebM with " + (info.HasVideo() ? info.streams[info.videoStreamIndex].codecName : std::string("nothing")));
    }
    Check(info.width == 322 && info.height == 180, "as large as the pictures, with a line's height under them (" +
                                                          std::to_string(info.width) + " x " + std::to_string(info.height) + ")");
    Check(std::abs(info.duration - 2.0) < 0.35, "six pictures, a third of a second each: " + std::to_string(info.duration) + " s");
    const Seen first = SeenAt(request.path, 0.05, kHeight), late = SeenAt(request.path, 1.75, kHeight);
    Check(first.red > 180 && first.blue < 80, "the oldest first");
    Check(late.blue > 180 && late.red < 80, "the newest last");
    Check(first.band > 120 && late.band > 120, "the line under them is written");
    const Seen second = SeenAt(request.path, 0.4, kHeight);
    Check(second.red > 180 && second.blue < 80, "one twice the size is fitted");

    // Stopped: no file, and the one there was stays.
    const std::string before = BytesOf(PathFromUtf8(request.path));
    int asked = 0;
    Check(!WriteEarthMovie(request, [&](double) { return ++asked < 4; }, error) && error.empty(), "stopped: no error");
    Check(FilesIn(out) == 1 && BytesOf(PathFromUtf8(request.path)) == before, "what was there stays, nothing beside it");

    EarthMovieRequest bad = request;
    bad.path = PathToUtf8(folder / "nowhere" / PathFromUtf8("x." + type));
    Check(!WriteEarthMovie(bad, nullptr, error) && !error.empty(), "a folder that is not there: " + error);
    bad = request;
    bad.times = {"2026-12-04"};
    bad.path = PathToUtf8(out / PathFromUtf8("none." + type));
    Check(!WriteEarthMovie(bad, nullptr, error) && !error.empty() && FilesIn(out) == 1, "only a damaged picture: " + error);

    // On a thread of its own, as the card writes it; one is dropped half way.
    {
        EarthMovieRequest again = request;
        again.path = PathToUtf8(out / PathFromUtf8("again." + type));
        EarthMovie movie(again, nullptr);
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (movie.GetState() == EarthMovie::State::Writing && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        Check(movie.GetState() == EarthMovie::State::Written && movie.Progress() == 1.0 && FilesIn(out) == 2,
              "written in the background " + movie.Error());
        again.path = PathToUtf8(out / PathFromUtf8("dropped." + type));
        EarthMovie dropped(again, nullptr);
    }
    Check(FilesIn(out) <= 3 && !fs::exists(out / PathFromUtf8("dropped.part." + type)), "one given up leaves nothing half done");

    std::error_code ignored;
    fs::remove_all(folder, ignored);
    std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("all passed")) << "\n";
    return failures ? 1 : 0;
}
