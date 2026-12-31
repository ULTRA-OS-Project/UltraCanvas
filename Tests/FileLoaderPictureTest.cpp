// Tests/FileLoaderPictureTest.cpp
// UltraCanvasFileLoader::LoadPicture - any file as a picture for one place,
// the way a desktop makes its background of whatever the person picked:
//
//   - GetPictureCategory / CanLoadPicture: what a file is as a picture; a
//     text, a film or a font is none;
//   - AddPictureLoadTypes: every bitmap, layered, drawing and 3D type this
//     build reads in one filter, then the three kinds by themselves;
//   - LoadPicture: a photo, an SVG, a DXF, a PDF page, a layered image and a
//     3D model each fill a wide and an upright place at exactly its size, a
//     HiDPI one too; Contain keeps the shape; the background is under what is
//     left open; the middle of the picture is what a crop shows, and a
//     drawing is drawn at the size, not enlarged to it;
//   - a file that is no picture, or is not there, is refused with a reason.
//
// Headless. The drawing and 3D readers come from the format plugins
// (UltraCanvasAllFormats); without them only SVG and STL are checked.
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasModelRaster.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasThumbnailDiskCache.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

FilePictureRequest Place(int width, int height, ImageFitMode fit = ImageFitMode::Cover, float scale = 1.0f) {
    FilePictureRequest place;
    place.width = width;
    place.height = height;
    place.fit = fit;
    place.scale = scale;
    return place;
}

// Of straight-looking values: where a pixel is opaque they are the colour's.
struct Seen {
    int r = 0, g = 0, b = 0, a = 0;
};
Seen PixelAt(UCPixmap& pixmap, int x, int y) {
    const uint32_t p = pixmap.GetPixelData()[static_cast<size_t>(y) * pixmap.GetRawWidth() + x];
    return {static_cast<int>((p >> 16) & 0xFF), static_cast<int>((p >> 8) & 0xFF), static_cast<int>(p & 0xFF),
            static_cast<int>(p >> 24)};
}
bool Near(const Seen& s, int r, int g, int b, int tolerance = 6) {
    return std::abs(s.r - r) <= tolerance && std::abs(s.g - g) <= tolerance && std::abs(s.b - b) <= tolerance;
}

// How much of the picture shows something, 0 to 1.
double Shown(UCPixmap& pixmap) {
    const size_t count = static_cast<size_t>(pixmap.GetRawWidth()) * pixmap.GetRawHeight();
    const uint32_t* p = pixmap.GetPixelData();
    return count ? static_cast<double>(std::count_if(p, p + count, [](uint32_t v) { return (v >> 24) != 0; })) / count : 0;
}

std::string SizeOf(const std::shared_ptr<UCPixmap>& pixmap) {
    return pixmap ? std::to_string(pixmap->GetRawWidth()) + " x " + std::to_string(pixmap->GetRawHeight()) : "none";
}
bool Is(const std::shared_ptr<UCPixmap>& pixmap, int width, int height) {
    return pixmap && pixmap->GetRawWidth() == width && pixmap->GetRawHeight() == height;
}

// A desktop's sizes: a wide screen, an upright one, a HiDPI one.
void FillsEveryScreen(const std::string& path, const std::string& what) {
    std::string error;
    auto wide = UltraCanvasFileLoader::LoadPicture(path, Place(1920, 1080), error);
    Check(Is(wide, 1920, 1080) && Shown(*wide) > 0.001, what + ": fills 1920 x 1080 (" + SizeOf(wide) + ") " + error);
    auto upright = UltraCanvasFileLoader::LoadPicture(path, Place(600, 1024), error);
    Check(Is(upright, 600, 1024) && Shown(*upright) > 0.001, what + ": fills 600 x 1024 (" + SizeOf(upright) + ") " + error);
    auto fine = UltraCanvasFileLoader::LoadPicture(path, Place(1281, 721, ImageFitMode::Cover, 1.5f), error);
    Check(Is(fine, 1922, 1082) && fine->GetDeviceScale() == 1.5, what + ": 1281 x 721 at 1.5 is 1922 x 1082 pixels (" +
          SizeOf(fine) + ") " + error);
    auto stretched = UltraCanvasFileLoader::LoadPicture(path, Place(400, 90, ImageFitMode::Fill), error);
    Check(Is(stretched, 400, 90), what + ": stretched to 400 x 90 (" + SizeOf(stretched) + ") " + error);
    // On a second asking the same picture, from the cache or not
    auto again = UltraCanvasFileLoader::LoadPicture(path, Place(1920, 1080), error);
    Check(Is(again, 1920, 1080) && wide &&
          std::equal(wide->GetPixelData(), wide->GetPixelData() + 1920 * 1080, again->GetPixelData()),
          what + ": the same picture the next time");
}

void WholeKeepsShape(const std::string& path, const std::string& what, double shape) {
    std::string error;
    auto whole = UltraCanvasFileLoader::LoadPicture(path, Place(800, 600, ImageFitMode::Contain), error);
    const bool fits = whole && whole->GetRawWidth() <= 800 && whole->GetRawHeight() <= 600 &&
                      (whole->GetRawWidth() == 800 || whole->GetRawHeight() == 600);
    const double got = whole ? static_cast<double>(whole->GetRawWidth()) / whole->GetRawHeight() : 0;
    Check(fits && std::abs(got / shape - 1) < 0.02, what + ": whole in 800 x 600 as " + SizeOf(whole) + " " + error);
}

// The part of a picture something is drawn in.
struct Drawn {
    int left, top, right, bottom;   // the last two not in it
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
};

Drawn DrawnPart(UCPixmap& pixmap) {
    Drawn part{pixmap.GetRawWidth(), pixmap.GetRawHeight(), 0, 0};
    const uint32_t* pixels = pixmap.GetPixelData();
    for (int y = 0; y < pixmap.GetRawHeight(); ++y) {
        for (int x = 0; x < pixmap.GetRawWidth(); ++x) {
            if ((*pixels++ >> 24) < 128) continue;
            part = {std::min(part.left, x), std::min(part.top, y), std::max(part.right, x + 1), y + 1};
        }
    }
    return part;
}

// A 3D model fills four fifths of the picture on the side it reaches first,
// and as much is left of it as right.
void StandsInTheMiddle(const std::string& path, int width, int height, const std::string& what) {
    std::string error;
    auto picture = UltraCanvasFileLoader::LoadPicture(path, Place(width, height), error);
    if (!Is(picture, width, height)) {
        Check(false, what + ": " + SizeOf(picture) + " " + error);
        return;
    }
    const Drawn part = DrawnPart(*picture);
    const double share = std::max(static_cast<double>(part.Width()) / width, static_cast<double>(part.Height()) / height);
    Check(std::abs(share - 0.8) < 0.025 && std::abs(part.left + part.right - width) <= 4 &&
          std::abs(part.top + part.bottom - height) <= 4,
          what + ": fills four fifths of " + SizeOf(picture) + ", in its middle (" + std::to_string(part.Width()) + " x " +
          std::to_string(part.Height()) + " at " + std::to_string(part.left) + ", " + std::to_string(part.top) + ")");
}

void Write(const fs::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
}

bool Holds(const FileFilter& filter, const std::string& ext) {
    return std::find(filter.extensions.begin(), filter.extensions.end(), ext) != filter.extensions.end();
}

} // namespace

int main(int argc, char** argv) {
    UCImage::InitializeImageSubsysterm("FileLoaderPictureTest");
    std::string error;

    // By hand: FileLoaderPictureTest <file> <width> <height> <out.png>
    if (argc == 5) {
        FilePictureRequest place = Place(std::atoi(argv[2]), std::atoi(argv[3]));
        auto picture = UltraCanvasFileLoader::LoadPicture(argv[1], place, error);
        std::cout << SizeOf(picture) << " " << error << std::endl;
        if (picture) cairo_surface_write_to_png(picture->GetSurface(), argv[4]);
        return picture ? 0 : 1;
    }

    std::cout << "FileLoaderPictureTest" << std::endl;
    const fs::path dir = fs::temp_directory_path() / "uc-fileloader-picture-test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "cache");
    ThumbnailDiskCache::SetDirectoryOverride(PathToUtf8(dir / "cache"));
    const std::string media = UC_MEDIA_DIR;
    const auto written = [&dir](const char* name) { return PathToUtf8(dir / name); };

    // ===== WHAT IS A PICTURE =====
    const auto kindIs = [](const std::string& path, MediaFormatCategory kind) {
        const auto got = UltraCanvasFileLoader::GetPictureCategory(path);
        return got && *got == kind;
    };
    Check(kindIs("photo.JPG", MediaFormatCategory::Bitmap) && kindIs(".png", MediaFormatCategory::Bitmap) &&
          kindIs("svg", MediaFormatCategory::Vector) && kindIs("layers.ucd", MediaFormatCategory::LayeredImage) &&
          kindIs("part.stl", MediaFormatCategory::Model3D),
          "a photo is a bitmap, an SVG a drawing, a .ucd layered, an STL a 3D model");
    Check(!UltraCanvasFileLoader::CanLoadPicture("letter.docx") && !UltraCanvasFileLoader::CanLoadPicture("film.mp4") &&
          !UltraCanvasFileLoader::CanLoadPicture("notes.txt") && !UltraCanvasFileLoader::CanLoadPicture("font.ttf") &&
          !UltraCanvasFileLoader::CanLoadPicture(""),
          "a letter, a film, a text and a font are none");

    // ===== WHAT A DIALOG OFFERS =====
    FileDialogOptions open;
    UltraCanvasFileLoader::AddPictureLoadTypes(open);
    Check(open.filters.size() == 4, "four filters: all of them, pictures, drawings, 3D models (" +
          std::to_string(open.filters.size()) + ")");
    if (open.filters.size() == 4) {
        const FileFilter& all = open.filters[0];
        size_t missing = 0;
        for (const MediaFormatCategory kind : {MediaFormatCategory::Bitmap, MediaFormatCategory::LayeredImage,
                                               MediaFormatCategory::Vector, MediaFormatCategory::Model3D}) {
            for (const std::string& ext : UltraCanvasFileLoader::GetSupportedLoadExtensions(kind)) {
                if (Holds(all, ext)) continue;
                std::cout << "         ." << ext << " is read but not offered\n";
                ++missing;
            }
        }
        Check(missing == 0, "the first holds every picture, drawing and 3D type the inventory reads");
        Check(all.extensions == UltraCanvasFileLoader::GetPictureLoadExtensions() ||
              all.extensions.size() == UltraCanvasFileLoader::GetPictureLoadExtensions().size(),
              "... which is GetPictureLoadExtensions");
        Check(Holds(open.filters[1], "jpg") && Holds(open.filters[1], "ucd") && !Holds(open.filters[1], "svg") &&
              Holds(open.filters[2], "svg") && !Holds(open.filters[2], "stl") && Holds(open.filters[3], "stl"),
              "each of the others holds its own kind");
#ifdef UC_ALL_FORMATS
        Check(Holds(open.filters[2], "dxf") && Holds(open.filters[2], "emf") && Holds(open.filters[3], "obj") &&
              Holds(open.filters[3], "step"),
              "with the format plugins, DXF, EMF, OBJ and STEP are among them");
#endif
    }

    // ===== A BITMAP =====
    FillsEveryScreen(media + "/images/ship.jpg", "a photo");

    // ===== A DRAWING =====
    // 200 x 100, red left, blue right, a green square of 20 in the middle;
    // no background.
    Write(dir / "flag.svg",
          "<svg xmlns='http://www.w3.org/2000/svg' width='200' height='100' viewBox='0 0 200 100'>"
          "<rect x='20' y='0' width='80' height='100' fill='#ff0000'/>"
          "<rect x='100' y='0' width='80' height='100' fill='#0000ff'/>"
          "<rect x='90' y='40' width='20' height='20' fill='#00ff00'/></svg>");
    FillsEveryScreen(written("flag.svg"), "an SVG");
    WholeKeepsShape(written("flag.svg"), "an SVG", 2.0);
    {
        auto square = UltraCanvasFileLoader::LoadPicture(written("flag.svg"), Place(1000, 1000), error);
        Check(Is(square, 1000, 1000), "an SVG in a square place");
        if (Is(square, 1000, 1000)) {
            Check(Near(PixelAt(*square, 500, 500), 0, 255, 0) && Near(PixelAt(*square, 200, 500), 255, 0, 0) &&
                  Near(PixelAt(*square, 800, 500), 0, 0, 255), "... shows its middle");
            int soft = 0;
            for (int x = 380; x < 420; ++x) {
                const Seen s = PixelAt(*square, x, 500);
                if (s.g > 8 && s.g < 247) ++soft;
            }
            Check(soft <= 2, "... drawn at the size, not enlarged to it: the edge is one hard step (" +
                  std::to_string(soft) + ")");
        }
        FilePictureRequest paper = Place(800, 600, ImageFitMode::Contain);
        paper.background = Colors::White;
        auto onPaper = UltraCanvasFileLoader::LoadPicture(written("flag.svg"), paper, error);
        Check(Is(onPaper, 800, 400) && Near(PixelAt(*onPaper, 20, 200), 255, 255, 255) && onPaper->IsOpaque(),
              "white paper is under what the drawing leaves open");
        auto open_ = UltraCanvasFileLoader::LoadPicture(written("flag.svg"), Place(800, 600, ImageFitMode::Contain), error);
        Check(Is(open_, 800, 400) && PixelAt(*open_, 20, 200).a == 0, "without one it stays open");
    }
#ifdef UC_ALL_FORMATS
    FillsEveryScreen(media + "/vector/DXF/cable-stayed-bridge.dxf", "a DXF");
    {
        // Its extents reach a speck a quarter of a million units from the
        // plans: the picture is of the plans, not of an empty sheet.
        auto plans = UltraCanvasFileLoader::LoadPicture(media + "/vector/DWG/womans hostel.dwg",
                                                        Place(960, 540, ImageFitMode::Contain), error);
        const Drawn part = plans ? DrawnPart(*plans) : Drawn{0, 0, 0, 0};
        Check(plans && plans->GetRawWidth() == 960 && part.Width() > 860,
              "a DWG with a speck far outside: " + SizeOf(plans) + ", drawn " + std::to_string(part.Width()) + " wide " + error);
    }
    FillsEveryScreen(media + "/vector/ODG/shapes.odg", "an ODG");
    FillsEveryScreen(media + "/vector/EPS/gears.eps", "an EPS");
    FillsEveryScreen(media + "/vector/AI/lighthouse.ai", "an Illustrator file");
    FillsEveryScreen(media + "/vector/XAR/Apple5.xar", "a Xara file");
    FillsEveryScreen(media + "/vector/CDR/dubai-atlantis.cdr", "a CorelDRAW file");
#endif
    if (UltraCanvasFileLoader::CanLoadPicture("page.pdf")) {
        FillsEveryScreen(std::string(UC_FIXTURE_DIR) + "/pdf-blue-square.pdf", "a PDF's page");
    } else {
        std::cout << "  [skip] PDF: no reader in this build\n";
    }

    // ===== A LAYERED IMAGE =====
    {
        UCRasterDocument layered(300, 200);
        auto left = std::make_shared<UCRasterLayer>(300, 200, RasterPixel(10, 200, 30, 255), "all");
        layered.AddLayer(left);
        Check(layered.SaveToFile(written("layers.ucd"), error), "a layered image written: " + error);
        FillsEveryScreen(written("layers.ucd"), "a layered image");
        auto picture = UltraCanvasFileLoader::LoadPicture(written("layers.ucd"), Place(90, 60), error);
        Check(Is(picture, 90, 60) && Near(PixelAt(*picture, 45, 30), 10, 200, 30), "... flattened, in its colours");
    }

    // ===== A 3D MODEL =====
    // A tetrahedron, as text.
    Write(dir / "tetra.stl",
          "solid t\n"
          "facet normal 0 0 0\nouter loop\nvertex 0 0 0\nvertex 0 10 0\nvertex 10 0 0\nendloop\nendfacet\n"
          "facet normal 0 0 0\nouter loop\nvertex 0 0 0\nvertex 10 0 0\nvertex 0 0 10\nendloop\nendfacet\n"
          "facet normal 0 0 0\nouter loop\nvertex 0 0 0\nvertex 0 0 10\nvertex 0 10 0\nendloop\nendfacet\n"
          "facet normal 0 0 0\nouter loop\nvertex 10 0 0\nvertex 0 10 0\nvertex 0 0 10\nendloop\nendfacet\n"
          "endsolid t\n");
    FillsEveryScreen(written("tetra.stl"), "an STL model");
    {
        // Whole in a narrow place, with room on each side: no edge is reached.
        auto narrow = UltraCanvasFileLoader::LoadPicture(written("tetra.stl"), Place(200, 1000), error);
        bool touched = !Is(narrow, 200, 1000);
        for (int y = 0; !touched && y < 1000; ++y) touched = PixelAt(*narrow, 0, y).a || PixelAt(*narrow, 199, y).a;
        Check(!touched, "a model is seen whole in an upright place");
        StandsInTheMiddle(written("tetra.stl"), 200, 1000, "an STL model");
        StandsInTheMiddle(written("tetra.stl"), 1000, 200, "an STL model");
        FilePictureRequest room = Place(320, 180);
        room.background = Color(10, 20, 30);
        auto inRoom = UltraCanvasFileLoader::LoadPicture(written("tetra.stl"), room, error);
        Check(Is(inRoom, 320, 180) && Near(PixelAt(*inRoom, 1, 1), 10, 20, 30, 0) && !Near(PixelAt(*inRoom, 160, 90), 10, 20, 30),
              "... over the background asked for");
    }
#ifdef UC_ALL_FORMATS
    FillsEveryScreen(media + "/3D/torusknot.obj", "an OBJ model");
    FillsEveryScreen(media + "/3D/STEP/Pin.step", "a STEP model");
    FillsEveryScreen(media + "/3D/3DS/E-45-Aircraft.3ds", "a 3DS model");
    StandsInTheMiddle(media + "/3D/torusknot.obj", 640, 360, "an OBJ model");
    StandsInTheMiddle(media + "/3D/STEP/Pin.step", 640, 360, "a STEP model");
#endif

    // ===== KEPT, AND MADE AGAIN WHEN THE FILE CHANGES =====
    Write(dir / "one.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'>"
                           "<rect width='10' height='10' fill='#ff0000'/></svg>");
    auto red = UltraCanvasFileLoader::LoadPicture(written("one.svg"), Place(64, 64), error);
    Write(dir / "one.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'>"
                           "<rect width='10' height='10' fill='#0000ff'/><!-- longer --></svg>");
    auto blue = UltraCanvasFileLoader::LoadPicture(written("one.svg"), Place(64, 64), error);
    Check(red && blue && Near(PixelAt(*red, 32, 32), 255, 0, 0) && Near(PixelAt(*blue, 32, 32), 0, 0, 255),
          "a drawing saved over is drawn anew");

    // ===== WHAT CANNOT BE READ =====
    Write(dir / "broken.svg", "this is no drawing");
    Write(dir / "broken.stl", "nor is this a model");
    Write(dir / "text.txt", "words");
    for (const char* name : {"broken.svg", "broken.stl", "text.txt", "missing.png"}) {
        auto none = UltraCanvasFileLoader::LoadPicture(written(name), Place(100, 100), error);
        Check(!none && !error.empty(), std::string(name) + " is refused: " + error);
    }

    ThumbnailDiskCache::SetDirectoryOverride("");
    fs::remove_all(dir, ec);
    std::cout << (g_failures ? "FAILED: " + std::to_string(g_failures) : std::string("All passed")) << std::endl;
    return g_failures ? 1 : 0;
}
