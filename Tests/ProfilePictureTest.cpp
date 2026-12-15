// Tests/ProfilePictureTest.cpp
// The profile picture (UltraCanvasProfilePicture.h), without a display:
//
//  - Initials: the first letters of the first and last word, upper-cased,
//    UTF-8 letters whole, punctuation skipped.
//  - The initials' colour: the same key always the same palette colour; the
//    ink is whichever of white and the dark ink reads on it.
//  - The frame: zoom 1 is the shorter side; the square never leaves the
//    picture; a frame out of range comes back inside it.
//  - CropProfilePicture: the square framed, at the size asked for - a
//    two-colour picture cropped to each half comes out all one colour, as
//    JPEG (over white) and as PNG (transparency kept); a file that is no
//    picture is refused with a reason.
//  - CropProfilePictureWithin: a noisy picture brought under a size as JPEG;
//    one that fits kept as asked; one that never fits refused.
//  - The cropper: a drag moves the picture with the pointer (the frame the
//    other way), the wheel zooms within 1 .. the maximum, a key without the
//    focus does nothing; every change is reported.
//  - Turned a quarter clockwise: the frame's square in the turned picture
//    and back in the picture's own pixels for each turn; a turn keeps the
//    same part in the frame; the crop, the cropper and a preview turned the
//    right way (clockwise puts the left edge on top).
//  - A photo turned by its EXIF tag (orientation 6): reported, read, cropped
//    and placed upright, its stored left edge on top.
//  - At a fractional scale (120%): the cropper shows the picture in its
//    circle and a preview at zoom 1 shows it too, where both drew nothing;
//    DrawPartOfPixmap draws the part of a source rectangle on the pixmap.
//  - The picture and the editor row: SetPicturePath shows "Change picture"
//    and Remove, RemovePicture reports "" and goes back to "Choose a picture".
//  - The element registry: "profile-picture" and "profile-picture-editor".
//
// Version: 1.3.0 - turned a quarter clockwise: the frame, the crop, the cropper and a preview
// Version: 1.2.0 - a photo turned by its EXIF tag: reported, cropped and placed upright
// Version: 1.1.0 - drawn at 120%: the cropper and the previews show the picture
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasProfilePicture.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasElementPlugins.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"

#include <cairo/cairo.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const std::string& what) {
    ++g_checks;
    std::printf("  %s  %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++g_failures;
}

bool Near(double a, double b, double tolerance = 1e-9) {
    return std::abs(a - b) <= tolerance;
}

// A w x h picture, left half `left`, right half `right` (B, G, R, A, straight).
std::string WriteTwoColourPng(const fs::path& dir, const std::string& name, int w, int h, const uint8_t left[4],
                              const uint8_t right[4]) {
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int k = 0; k < 4; ++k) px[(static_cast<size_t>(y) * w + x) * 4 + k] = (x < w / 2 ? left : right)[k];
    auto image = UCImage::FromBgra(px.data(), w, h, w * 4, false);
    const std::string path = PathToUtf8(dir / name);
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::PNG;
    const std::string failure = image ? image->Save(path, options) : std::string("no image");
    if (!failure.empty()) std::printf("  (writing %s: %s)\n", name.c_str(), failure.c_str());
    return path;
}

// The pixel at (x, y) of the picture at `path`, as straight B, G, R, A.
struct Pixel {
    int b = 0, g = 0, r = 0, a = 0;
};
Pixel PixelOf(const std::string& path, int x, int y, int* width = nullptr) {
    UCImage::RemoveFromCache(path);
    UCImagePtr image = UCImage::Get(path);
    Pixel p;
    if (!image) return p;
    if (width) *width = image->GetWidth();
    auto pm = image->GetPixmap(image->GetWidth(), image->GetHeight(), ImageFitMode::Fill, 1.0f);
    if (!pm || !pm->IsValid()) return p;
    pm->Flush();
    if (x < 0 || y < 0 || x >= pm->GetRawWidth() || y >= pm->GetRawHeight()) return p;
    const uint32_t v = pm->GetPixelData()[static_cast<size_t>(y) * pm->GetRawWidth() + x];
    p.a = (v >> 24) & 0xFF;
    auto un = [&](int c) { return p.a ? c * 255 / p.a : 0; };
    p.b = un(v & 0xFF);
    p.g = un((v >> 8) & 0xFF);
    p.r = un((v >> 16) & 0xFF);
    return p;
}

// The pixel of a context's surface under the element point (x, y), at
// `scale` device pixels a point, as straight B, G, R, A.
Pixel SurfacePixel(IRenderContext* ctx, double x, double y, double scale) {
    Pixel p;
    auto* cr = ctx ? static_cast<cairo_t*>(ctx->GetNativeContext()) : nullptr;
    if (!cr) return p;
    cairo_surface_t* s = cairo_get_target(cr);
    cairo_surface_flush(s);
    const int rx = static_cast<int>(x * scale), ry = static_cast<int>(y * scale);
    if (rx < 0 || ry < 0 || rx >= cairo_image_surface_get_width(s) || ry >= cairo_image_surface_get_height(s)) return p;
    const unsigned char* row = cairo_image_surface_get_data(s) + static_cast<size_t>(ry) * cairo_image_surface_get_stride(s);
    const uint32_t v = reinterpret_cast<const uint32_t*>(row)[rx];
    p.a = (v >> 24) & 0xFF;
    auto un = [&](int c) { return p.a ? c * 255 / p.a : 0; };
    p.b = un(v & 0xFF);
    p.g = un((v >> 8) & 0xFF);
    p.r = un((v >> 16) & 0xFF);
    return p;
}

// The JPEG at `from` written to `to` with an EXIF orientation of 6, as a
// phone stores a photo taken upright: its pixels lie a quarter turn
// anticlockwise and a viewer turns them clockwise.
bool WriteTurnedJpeg(const std::string& from, const std::string& to) {
    std::vector<uint8_t> bytes;
    if (FILE* f = OpenFileUtf8(from, "rb")) {
        uint8_t buffer[4096];
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof buffer, f)) > 0) bytes.insert(bytes.end(), buffer, buffer + n);
        std::fclose(f);
    }
    if (bytes.size() < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) return false;
    static const uint8_t app1[] = {
        0xFF, 0xE1, 0x00, 0x22,                          // APP1, 34 bytes
        'E', 'x', 'i', 'f', 0, 0,                        //
        'M', 'M', 0x00, 0x2A, 0x00, 0x00, 0x00, 0x08,    // big-endian TIFF, its IFD at 8
        0x00, 0x01,                                      // one entry:
        0x01, 0x12, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01,  //   Orientation, a SHORT,
        0x00, 0x06, 0x00, 0x00,                          //   6
        0x00, 0x00, 0x00, 0x00};                         // no next IFD
    bytes.insert(bytes.begin() + 2, std::begin(app1), std::end(app1));
    FILE* f = OpenFileUtf8(to, "wb");
    if (!f) return false;
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    std::fclose(f);
    return written;
}

UCEvent Mouse(UCEventType type, int x, int y) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.pointer = Point2Di(x, y);
    return e;
}

} // namespace

int main() {
    UCImage::InitializeImageSubsysterm("ProfilePictureTest");
    const fs::path dir = fs::temp_directory_path() / "uc-profile-picture-test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    std::printf("Initials\n");
    Check(ProfilePictureInitials("Erin Mayer") == "EM", "\"Erin Mayer\" -> EM");
    Check(ProfilePictureInitials("erin") == "E", "\"erin\" -> E");
    Check(ProfilePictureInitials("  Ana Lucía Pérez ") == "AP", "first and last word: \"Ana Lucía Pérez\" -> AP");
    Check(ProfilePictureInitials("Zoë") == "Z", "\"Zoë\" -> Z");
    Check(ProfilePictureInitials("\xC3\x89lodie") == "\xC3\x89", "a UTF-8 first letter is taken whole");
    Check(ProfilePictureInitials("(Bob)") == "B", "punctuation before a word is skipped");
    Check(ProfilePictureInitials("").empty() && ProfilePictureInitials(" - ").empty(), "no letters, no initials");

    std::printf("Colours\n");
    const ProfilePictureStyle light = ProfilePictureStyle::Light();
    const Color c1 = light.ColorForKey("user-42");
    Check(c1 == light.ColorForKey("user-42"), "the same key, the same colour");
    bool inPalette = false;
    for (const Color& c : light.initialsPalette) inPalette = inPalette || c == c1;
    Check(inPalette && light.initialsPalette.size() == 8, "the colour is one of the eight");
    int distinct = 0;
    std::vector<Color> seen;
    for (int i = 0; i < 40; ++i) {
        const Color c = light.ColorForKey("person-" + std::to_string(i));
        bool known = false;
        for (const Color& s : seen) known = known || s == c;
        if (!known) {
            seen.push_back(c);
            ++distinct;
        }
    }
    Check(distinct >= 6, "forty keys spread over the palette (" + std::to_string(distinct) + " colours)");
    Check(light.InkOn(Color(43, 132, 79, 255)) == light.initialsInkLight, "white initials on the deep green");
    const ProfilePictureStyle dark = ProfilePictureStyle::Dark();
    Check(dark.InkOn(Color(214, 180, 48, 255)) == dark.initialsInkDark, "dark ink on the light yellow");

    std::printf("The frame\n");
    {
        ProfilePictureFrame f;
        Rect2Dd s = f.SquareIn(400, 200);
        Check(Near(s.width, 200) && Near(s.x, 100) && Near(s.y, 0), "zoom 1: the middle 200 of 400x200");
        f.zoom = 2;
        s = f.SquareIn(400, 200);
        Check(Near(s.width, 100) && Near(s.x, 150) && Near(s.y, 50), "zoom 2: a square half as wide, centred");
        f.centerX = 0.0;
        f.centerY = 1.0;
        s = f.SquareIn(400, 200);
        Check(Near(s.x, 0) && Near(s.y, 100), "a centre at the corner keeps the square inside");
        const ProfilePictureFrame c = ProfilePictureFrame{-3, 7, 0.2}.Clamped(400, 200);
        Check(Near(c.zoom, 1) && Near(c.centerX, 0.25) && Near(c.centerY, 0.5), "out of range comes back inside");
    }

    std::printf("Cropping\n");
    const uint8_t red[4] = {0, 0, 255, 255}, blue[4] = {255, 0, 0, 255};
    const std::string source = WriteTwoColourPng(dir, "two-colours.png", 400, 200, red, blue);
    {
        const std::string out = PathToUtf8(dir / "left.jpg");
        std::string error;
        const bool ok = CropProfilePicture(source, ProfilePictureFrame{0.25, 0.5, 1.0}, 128, out, &error);
        Check(ok, "the left half written as JPEG" + (error.empty() ? std::string() : " (" + error + ")"));
        int width = 0;
        const Pixel corner = PixelOf(out, 2, 2, &width);
        const Pixel edge = PixelOf(out, 125, 64);
        Check(width == 128, "at the size asked for (128)");
        Check(corner.r > 230 && corner.b < 25 && edge.r > 230 && edge.b < 25, "all red, to its right edge");
    }
    {
        const std::string out = PathToUtf8(dir / "right.png");
        const bool ok = CropProfilePicture(source, ProfilePictureFrame{0.75, 0.5, 2.0}, 64, out);
        const Pixel p = PixelOf(out, 32, 32);
        Check(ok && p.b > 250 && p.r < 5, "zoom 2 in the right half: all blue, as PNG");
    }
    {
        const uint8_t clear[4] = {0, 0, 0, 0};
        const std::string logo = WriteTwoColourPng(dir, "logo.png", 100, 100, clear, blue);
        Check(ProfilePictureHasTransparency(logo), "a picture with clear pixels says so");
        Check(!ProfilePictureHasTransparency(source), "an opaque one does not");
        const std::string png = PathToUtf8(dir / "logo-out.png");
        Check(CropProfilePicture(logo, ProfilePictureFrame{}, 100, png), "a transparent picture written as PNG");
        const Pixel left = PixelOf(png, 5, 50), right = PixelOf(png, 95, 50);
        Check(left.a == 0 && right.a == 255 && right.b > 250, "its transparency kept");
        const std::string jpg = PathToUtf8(dir / "logo-out.jpg");
        Check(CropProfilePicture(logo, ProfilePictureFrame{}, 100, jpg), "... and as JPEG");
        const Pixel flat = PixelOf(jpg, 5, 50);
        Check(flat.r > 240 && flat.g > 240 && flat.b > 240, "a JPEG puts the clear part over white");
    }
    {
        const std::string notPicture = PathToUtf8(dir / "notes.txt");
        if (FILE* f = OpenFileUtf8(notPicture, "wb")) {
            std::fputs("not a picture", f);
            std::fclose(f);
        }
        std::string error;
        Check(!CropProfilePicture(notPicture, ProfilePictureFrame{}, 64, PathToUtf8(dir / "x.jpg"), &error) &&
                  !error.empty(),
              "a file that is no picture is refused, with a reason");
    }

    // A phone photo is stored as the sensor read it, with an EXIF tag that
    // says how to turn it upright. Every pixmap is made upright; the size
    // UCImage reported was the stored one, so the cropper and the crop
    // stretched an upright picture into the stored shape.
    std::printf("A photo turned by its EXIF tag\n");
    {
        std::vector<uint8_t> px(400 * 200 * 4);
        for (int y = 0; y < 200; ++y)
            for (int x = 0; x < 400; ++x)
                for (int k = 0; k < 4; ++k) px[(static_cast<size_t>(y) * 400 + x) * 4 + k] = (x < 200 ? red : blue)[k];
        auto stored = UCImage::FromBgra(px.data(), 400, 200, 400 * 4, true);
        const std::string plain = PathToUtf8(dir / "stored.jpg");
        UCImageSave::ImageExportOptions jpeg;
        jpeg.format = UCImageSaveFormat::JPEG;
        jpeg.jpeg.quality = 95;
        jpeg.preserveMetadata = false;
        Check(stored && stored->Save(plain, jpeg).empty(), "a 400 x 200 JPEG, red left, blue right");
        UCImagePtr untagged = UCImage::Get(plain);
        Check(untagged && untagged->GetWidth() == 400 && untagged->GetHeight() == 200, "untagged: 400 x 200");

        const std::string photo = PathToUtf8(dir / "turned.jpg");
        Check(WriteTurnedJpeg(plain, photo), "the same pixels tagged orientation 6");
        UCImagePtr image = UCImage::Get(photo);
        Check(image && image->GetWidth() == 200 && image->GetHeight() == 400,
              "reported upright: 200 x 400 (" + (image ? std::to_string(image->GetWidth()) + " x " +
                                                             std::to_string(image->GetHeight())
                                                       : std::string("unread")) + ")");
        // Turned clockwise, the stored left edge is the top.
        const Pixel top = PixelOf(photo, 100, 60), bottom = PixelOf(photo, 100, 340);
        Check(top.r > 200 && top.b < 60 && bottom.b > 200 && bottom.r < 60, "red on top, blue below");

        const std::string out = PathToUtf8(dir / "turned-top.png");
        Check(CropProfilePicture(photo, ProfilePictureFrame{0.5, 0.25, 1.0}, 64, out), "the top square cropped");
        const Pixel c0 = PixelOf(out, 4, 4), c1 = PixelOf(out, 60, 60);
        Check(c0.r > 200 && c0.b < 60 && c1.r > 200 && c1.b < 60, "all red, corner to corner");

        auto cropper = std::make_shared<UltraCanvasProfilePictureCropper>("TurnedCropper", 0, 0, 240, 240);
        Check(cropper->SetSourcePath(photo) && cropper->GetSourceWidth() == 200 && cropper->GetSourceHeight() == 400,
              "the cropper takes it as 200 x 400");
    }

    std::printf("Kept under a size\n");
    {
        // Noise: a picture that compresses badly.
        const int side = 300;
        std::vector<uint8_t> px(static_cast<size_t>(side) * side * 4);
        uint32_t seed = 12345;
        for (size_t i = 0; i < px.size(); ++i) {
            seed = seed * 1103515245u + 12345u;
            px[i] = (i % 4 == 3) ? 255 : static_cast<uint8_t>(seed >> 16);
        }
        auto noise = UCImage::FromBgra(px.data(), side, side, side * 4, true);
        const std::string noisy = PathToUtf8(dir / "noise.png");
        UCImageSave::ImageExportOptions png;
        png.format = UCImageSaveFormat::PNG;
        Check(noise && noise->Save(noisy, png).empty(), "a noisy picture to start from");
        const std::string wanted = PathToUtf8(dir / "small.png");
        std::string written, error;
        const bool ok = CropProfilePictureWithin(noisy, ProfilePictureFrame{}, 256, wanted, 12000, &written, &error);
        std::error_code sizeError;
        const auto bytes = fs::file_size(PathFromUtf8(written), sizeError);
        Check(ok && !sizeError && bytes <= 12000, "written within 12000 bytes (" + std::to_string(bytes) + ")");
        Check(written == PathToUtf8(dir / "small.jpg") && !fs::exists(PathFromUtf8(wanted)),
              "as a JPEG, the larger PNG gone");
        std::string first;
        Check(CropProfilePictureWithin(source, ProfilePictureFrame{}, 64, PathToUtf8(dir / "fits.png"), 1 << 20,
                                       &first) &&
                  first == PathToUtf8(dir / "fits.png"),
              "one that fits is kept as asked");
        Check(!CropProfilePictureWithin(noisy, ProfilePictureFrame{}, 256, PathToUtf8(dir / "never.jpg"), 50,
                                        &written, &error) &&
                  !error.empty() && !fs::exists(dir / "never.jpg"),
              "one that never fits is refused, nothing left behind");
    }

    std::printf("The cropper\n");
    {
        auto cropper = std::make_shared<UltraCanvasProfilePictureCropper>("Cropper", 0, 0, 240, 240);
        int reports = 0;
        cropper->onFrameChanged = [&reports](const ProfilePictureFrame&) { ++reports; };
        Check(cropper->SetSourcePath(source), "reads the picture");
        Check(cropper->GetSourceWidth() == 400 && cropper->GetSourceHeight() == 200, "its size");
        const Rect2Df circle = cropper->CircleRect();
        Check(Near(circle.width, 200) && Near(circle.x, 20), "the circle: the element less the inset");
        // 200 picture pixels fill 200 element pixels: a 50-pixel drag left moves the frame 50 pixels right.
        cropper->OnEvent(Mouse(UCEventType::MouseDown, 120, 120));
        cropper->OnEvent(Mouse(UCEventType::MouseMove, 70, 120));
        cropper->OnEvent(Mouse(UCEventType::MouseUp, 70, 120));
        Check(Near(cropper->GetFrame().centerX, 0.625, 1e-6) && reports >= 1,
              "a drag to the left shows more of the right, reported");
        cropper->OnEvent(Mouse(UCEventType::MouseDown, 120, 120));
        cropper->OnEvent(Mouse(UCEventType::MouseMove, 900, 120));
        cropper->OnEvent(Mouse(UCEventType::MouseUp, 900, 120));
        Check(Near(cropper->GetFrame().centerX, 0.25, 1e-6), "dragged past the edge, it stops there");
        UCEvent wheel;
        wheel.type = UCEventType::MouseWheel;
        wheel.wheelDelta = 1;
        for (int i = 0; i < 40; ++i) cropper->OnEvent(wheel);
        Check(Near(cropper->GetZoom(), cropper->GetMaxZoom()), "the wheel zooms in up to the maximum");
        wheel.wheelDelta = -1;
        for (int i = 0; i < 40; ++i) cropper->OnEvent(wheel);
        Check(Near(cropper->GetZoom(), 1.0), "and out down to 1");
        // The arrow keys need the focus, which needs a window: not here.
        UCEvent key;
        key.type = UCEventType::KeyDown;
        key.virtualKey = UCKeys::Left;
        const ProfilePictureFrame before = cropper->GetFrame();
        Check(!cropper->OnEvent(key) && cropper->GetFrame() == before, "a key without the focus does nothing");
        Check(!cropper->SetSourcePath(PathToUtf8(dir / "notes.txt")), "a file that is no picture is refused");
    }

    // The source is 400 x 200, red left, blue right. A quarter turn
    // clockwise makes it 200 x 400 with the red on top; three make it the
    // same shape with the blue on top.
    std::printf("Turned a quarter clockwise\n");
    {
        auto same = [](const Rect2Dd& a, const Rect2Dd& b) {
            return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.width, b.width) && Near(a.height, b.height);
        };
        ProfilePictureFrame f;
        f.quarterTurns = 1;
        const Size2Di t = f.TurnedSize(400, 200);
        Check(t.width == 200 && t.height == 400, "a quarter turn: 200 x 400");
        Check(same(f.SquareIn(400, 200), Rect2Dd(0, 100, 200, 200)), "zoom 1: the middle 200 of the turned picture");
        f.centerY = 0.25;
        Check(same(f.SquareIn(400, 200), Rect2Dd(0, 0, 200, 200)) &&
                  same(f.SourceSquareIn(400, 200), Rect2Dd(0, 0, 200, 200)),
              "its top square is the picture's left half");
        f.centerY = 0.75;
        Check(same(f.SourceSquareIn(400, 200), Rect2Dd(200, 0, 200, 200)), "its bottom square the right half");
        Check(same(ProfilePictureFrame{0.25, 0.5, 1.0, 2}.SourceSquareIn(400, 200), Rect2Dd(200, 0, 200, 200)),
              "upside down, the left square is the right half");
        Check(same(ProfilePictureFrame{0.5, 0.25, 1.0, 3}.SourceSquareIn(400, 200), Rect2Dd(200, 0, 200, 200)),
              "three turns: the top square is the right half");
        Check(ProfilePictureFrame{0.5, 0.5, 1.0, -1}.Clamped(400, 200).quarterTurns == 3 &&
                  ProfilePictureFrame{0.5, 0.5, 1.0, 5}.Clamped(400, 200).quarterTurns == 1,
              "turns counted 0 .. 3");

        const ProfilePictureFrame left{0.25, 0.5, 2.0};
        const ProfilePictureFrame once = left.TurnedClockwise();
        Check(once.quarterTurns == 1 && Near(once.zoom, 2.0) &&
                  same(once.SourceSquareIn(400, 200), left.SourceSquareIn(400, 200)),
              "a turn keeps the same part of the picture in the frame, at the same zoom");
        const ProfilePictureFrame four = once.TurnedClockwise().TurnedClockwise().TurnedClockwise();
        Check(four == left && four.quarterTurns == 0, "four turns are where it started");

        // The middle square turned: red above blue; three turns, blue above red.
        const std::string cw = PathToUtf8(dir / "turned-once.png");
        Check(CropProfilePicture(source, ProfilePictureFrame{0.5, 0.5, 1.0, 1}, 64, cw), "cropped a quarter turned");
        const Pixel cwTop = PixelOf(cw, 32, 8), cwBottom = PixelOf(cw, 32, 56);
        Check(cwTop.r > 230 && cwTop.b < 25 && cwBottom.b > 230 && cwBottom.r < 25, "red above, blue below");
        const std::string ccw = PathToUtf8(dir / "turned-thrice.png");
        Check(CropProfilePicture(source, ProfilePictureFrame{0.5, 0.5, 1.0, 3}, 64, ccw), "and three quarters");
        const Pixel ccwTop = PixelOf(ccw, 32, 8), ccwBottom = PixelOf(ccw, 32, 56);
        Check(ccwTop.b > 230 && ccwTop.r < 25 && ccwBottom.r > 230 && ccwBottom.b < 25, "blue above, red below");

        auto cropper = std::make_shared<UltraCanvasProfilePictureCropper>("TurningCropper", 0, 0, 240, 240);
        ProfilePictureFrame reported;
        int reports = 0;
        cropper->onFrameChanged = [&](const ProfilePictureFrame& fr) { reported = fr; ++reports; };
        cropper->SetSourcePath(source);
        cropper->TurnClockwise(true);
        Check(cropper->GetQuarterTurns() == 1 && reports == 1 && reported.quarterTurns == 1, "TurnClockwise, reported");
        auto ctx = CreateRenderContext(Size2Di(240, 240), nullptr);
        if (ctx) {
            cropper->Render(ctx.get(), Rect2Df(0, 0, 240, 240));
            // The circle (20 .. 220) shows the turned picture's y 100 .. 300:
            // element y 70 is its y 150 (the picture's x 150, red), 170 its y 250 (blue).
            const Pixel top = SurfacePixel(ctx.get(), 120, 70, 1.0), bottom = SurfacePixel(ctx.get(), 120, 170, 1.0);
            Check(top.r > 230 && top.b < 30 && bottom.b > 230 && bottom.r < 30, "the cropper draws it turned");
        }
        // 400 turned pixels high: a 50-pixel drag up moves the frame 50 down.
        cropper->OnEvent(Mouse(UCEventType::MouseDown, 120, 120));
        cropper->OnEvent(Mouse(UCEventType::MouseMove, 120, 70));
        cropper->OnEvent(Mouse(UCEventType::MouseUp, 120, 70));
        Check(Near(cropper->GetFrame().centerY, 0.625, 1e-6) && Near(cropper->GetFrame().centerX, 0.5, 1e-6),
              "a drag moves the turned picture");
        for (int i = 0; i < 3; ++i) cropper->TurnClockwise();
        Check(cropper->GetQuarterTurns() == 0 && reports == 2, "four turns back; a turn without notify is quiet");

        auto preview = std::make_shared<UltraCanvasProfilePicture>("TurnedPreview", 0, 0, 40, 40);
        preview->SetPictureFrame(source, ProfilePictureFrame{0.5, 0.5, 1.0, 1});
        auto previewCtx = CreateRenderContext(Size2Di(40, 40), nullptr);
        if (previewCtx) {
            preview->Render(previewCtx.get(), Rect2Df(0, 0, 40, 40));
            const Pixel top = SurfacePixel(previewCtx.get(), 20, 10, 1.0);
            const Pixel bottom = SurfacePixel(previewCtx.get(), 20, 30, 1.0);
            Check(top.r > 230 && top.b < 30 && bottom.b > 230 && bottom.r < 30, "a preview draws it turned");
        }
    }

    // At 120% the picture is decoded at 480 x 240 raw pixels and its pixmap
    // reports 399 x 199 (480 / 1.2 truncated): the cropper's whole picture
    // and the previews' full-height square were refused as reaching past it,
    // and the cropper stayed black while the previews showed only once the
    // slider had zoomed in.
    std::printf("Drawn at a fractional scale (120%%)\n");
    {
        constexpr double kScale = 1.2;
        cairo_surface_t* screen = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 288, 288);
        cairo_surface_set_device_scale(screen, kScale, kScale);

        auto cropper = std::make_shared<UltraCanvasProfilePictureCropper>("ScaledCropper", 0, 0, 240, 240);
        Check(cropper->SetSourcePath(source), "the cropper reads the picture");
        auto cropperCtx = CreateRenderContext(Size2Di(240, 240), screen);
        Check(cropperCtx && std::abs(cropperCtx->GetDeviceScale() - kScale) < 1e-6, "a context at 1.2");
        if (cropperCtx) {
            cropper->Render(cropperCtx.get(), Rect2Df(0, 0, 240, 240));
            // The circle spans 20 .. 220 and shows picture x 100 .. 300:
            // element x 70 is picture x 150 (red), 170 is 250 (blue).
            const Pixel left = SurfacePixel(cropperCtx.get(), 70, 120, kScale);
            const Pixel right = SurfacePixel(cropperCtx.get(), 170, 120, kScale);
            Check(left.r > 230 && left.g < 30 && left.b < 30 && right.b > 230 && right.r < 30,
                  "the cropper shows the picture in its circle (left " + std::to_string(left.r) + "," +
                      std::to_string(left.g) + "," + std::to_string(left.b) + ")");
        }

        auto preview = std::make_shared<UltraCanvasProfilePicture>("ScaledPreview", 0, 0, 40, 40);
        preview->SetPictureFrame(source, ProfilePictureFrame{});
        auto previewCtx = CreateRenderContext(Size2Di(40, 40), screen);
        if (previewCtx) {
            preview->Render(previewCtx.get(), Rect2Df(0, 0, 40, 40));
            // Zoom 1: the square is the middle 200 x 200, the full height.
            const Pixel left = SurfacePixel(previewCtx.get(), 10, 20, kScale);
            const Pixel right = SurfacePixel(previewCtx.get(), 30, 20, kScale);
            Check(left.r > 230 && left.g < 30 && left.b < 30 && right.b > 230 && right.r < 30,
                  "a preview at zoom 1 shows the picture, not the initials' colour");
        }

        // Asked for more than the pixmap has, DrawPartOfPixmap draws what it has
        // in the matching part of the destination, and nothing for a rectangle
        // wholly off it.
        auto pixmapCtx = CreateRenderContext(Size2Di(100, 50), nullptr);
        UCImagePtr image = UCImage::Get(source);
        auto pixmap = image ? image->GetPixmap(0, 0, ImageFitMode::Contain, 1.0f) : nullptr;
        if (pixmapCtx && pixmap) {
            // The right half (blue) and as much again past the edge, into 100 x 50.
            pixmapCtx->DrawPartOfPixmap(*pixmap, Rect2Dd(200, 0, 400, 200), Rect2Dd(0, 0, 100, 50));
            const Pixel inside = SurfacePixel(pixmapCtx.get(), 25, 25, 1.0);
            const Pixel past = SurfacePixel(pixmapCtx.get(), 75, 25, 1.0);
            Check(inside.b > 230 && inside.a == 255 && past.a == 0,
                  "a source rectangle past the edge draws the part on the pixmap, in proportion");
            pixmapCtx->DrawPartOfPixmap(*pixmap, Rect2Dd(500, 0, 50, 50), Rect2Dd(50, 0, 50, 50));
            Check(SurfacePixel(pixmapCtx.get(), 75, 25, 1.0).a == 0, "and one wholly off it draws nothing");
        }
        cairo_surface_destroy(screen);
    }

    std::printf("The picture and the editor row\n");
    {
        auto editor = CreateProfilePictureEditor("Editor", 400);
        std::vector<std::string> reported;
        editor->onPictureChanged = [&reported](const std::string& path) { reported.push_back(path); };
        auto* choose = dynamic_cast<UltraCanvasButton*>(editor->FindChildById("Editor-choose"));
        auto* remove = dynamic_cast<UltraCanvasButton*>(editor->FindChildById("Editor-remove"));
        Check(choose && remove, "the row's two buttons");
        if (choose && remove) {
            Check(choose->GetText() == "Choose a picture" && !remove->IsVisible(), "no picture: Choose, no Remove");
            editor->SetPicturePath(source);
            Check(choose->GetText() == "Change picture" && remove->IsVisible(), "a picture: Change and Remove");
            editor->GetPicture()->RemovePicture();
            Check(reported.size() == 1 && reported[0].empty(), "Remove reports \"\"");
            Check(choose->GetText() == "Choose a picture" && !remove->IsVisible(), "and the row is back");
        }
        auto picture = CreateProfilePicture("Picture", 48);
        picture->SetName("Erin Mayer");
        Check(!picture->HasPicture() && !picture->AcceptsFocus(), "not editable: no focus");
        picture->SetEditable(true);
        Check(picture->AcceptsFocus(), "editable: takes the focus");
        picture->SetOutputSize(5000);
        Check(picture->GetOutputSize() == 1024, "the output size is kept within 64 .. 1024");
    }

    std::printf("The element registry\n");
    UltraCanvas_RegisterSelectedWidgets();
    Check(UltraCanvasElementRegistry::Create("profile-picture", "p", 0, 0, 64, 64) != nullptr,
          "profile-picture by name");
    Check(UltraCanvasElementRegistry::Create("profile-picture-editor", "e", 0, 0, 400, 96) != nullptr,
          "profile-picture-editor by name");

    fs::remove_all(dir, ec);
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
