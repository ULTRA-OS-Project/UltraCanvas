// Tests/UltraSocial/test_pictures.cpp
// The picture of a post (UltraSocialPictures.h): what the networks take is
// attached as it is, anything else as a file made of it in the data folder,
// which stays as long as a scheduled post names it.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraSocialPictures.h"
#include "UltraSocialWebUtil.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace UltraSocial;
namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

namespace {

// A folder of its own per test, removed afterwards.
struct Folder {
    fs::path dir;
    explicit Folder(const std::string& name) : dir(fs::temp_directory_path() / ("ultrasocial-pictures-" + name)) {
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
        UltraCanvas::UCImage::InitializeImageSubsysterm("UltraSocialEngineTests");
    }
    ~Folder() { std::error_code ec; fs::remove_all(dir, ec); }
    std::string At(const std::string& name) const { return PathToUtf8(dir / PathFromUtf8(name)); }
    std::string Write(const std::string& name, const std::string& text) const {
        std::ofstream(dir / PathFromUtf8(name), std::ios::binary) << text;
        return At(name);
    }
};

const char* const kDrawing = "<svg xmlns='http://www.w3.org/2000/svg' width='40' height='20'>"
                             "<rect width='40' height='20' fill='#c00000'/></svg>";

} // namespace

TEST(pictures_a_gif_is_attached_as_it_is) {
    Folder folder("gif");
    const std::string gif = folder.Write("dance.gif", std::string("GIF89a") + std::string(64, '\x01'));
    std::string media, error;
    REQUIRE(PreparePicture(gif, folder.At("data"), media, error));
    REQUIRE_EQ(media, gif);
    REQUIRE(!fs::exists(PathFromUtf8(PicturesDir(folder.At("data")))));
}

TEST(pictures_a_drawing_is_attached_as_a_png) {
    Folder folder("svg");
    const std::string drawing = folder.Write("Größe.svg", kDrawing), data = folder.At("data");
    std::string first, second, error;
    REQUIRE(PreparePicture(drawing, data, first, error));
    REQUIRE_EQ(PathToUtf8(PathFromUtf8(first).filename()), std::string("Größe.png"));
    REQUIRE_EQ(GuessMimeType(first), std::string("image/png"));
    std::vector<uint8_t> bytes;
    REQUIRE(LoadFileBytes(first, bytes));
    REQUIRE(bytes.size() > 8 && bytes.size() < 1000000 && bytes[1] == 'P');
    // A second one does not replace the first
    REQUIRE(PreparePicture(drawing, data, second, error));
    REQUIRE(second != first && fs::exists(PathFromUtf8(first)) && fs::exists(PathFromUtf8(second)));
}

TEST(pictures_what_is_no_picture_is_refused) {
    Folder folder("words");
    std::string media, error;
    REQUIRE(!PreparePicture(folder.Write("words.txt", "words"), folder.At("data"), media, error));
    REQUIRE(media.empty() && !error.empty());
    REQUIRE(!PreparePicture(folder.At("missing.png"), folder.At("data"), media, error));
}

TEST(pictures_are_kept_for_the_scheduled_posts_only) {
    Folder folder("prune");
    const std::string drawing = folder.Write("plan.svg", kDrawing), data = folder.At("data");
    std::string kept, unused, error;
    REQUIRE(PreparePicture(drawing, data, kept, error));
    REQUIRE(PreparePicture(drawing, data, unused, error));
    OutboxEntry queued;
    queued.draft.media.push_back({kept, "", ""});
    REQUIRE_EQ(PrunePictures(data, {queued}), std::size_t{1});
    REQUIRE(fs::exists(PathFromUtf8(kept)) && !fs::exists(PathFromUtf8(unused)));
    REQUIRE(fs::exists(PathFromUtf8(drawing)));
    REQUIRE_EQ(PrunePictures(data, {}), std::size_t{1});
    REQUIRE_EQ(PrunePictures(folder.At("none"), {}), std::size_t{0});
}
