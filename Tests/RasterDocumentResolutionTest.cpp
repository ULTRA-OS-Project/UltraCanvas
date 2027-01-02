// Tests/RasterDocumentResolutionTest.cpp
// What a picture file says beside its pixels must survive opening and saving
// it in UCRasterDocument: how many dots an inch has - a page scanned at 300 dpi
// has to print at its own size - and the ICC profile its colours are meant in.
// Through every format that can hold them, with the save settings of the Save
// dialog and without, in the two files that keep layers, and through turning
// and undoing. And
// a profile that is not for the pixels the document has is not written.
// Author: UltraCanvas Framework

#include "PixelFX/PixelFX.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasUCDContainer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

// One of the profiles libvips carries: a wide RGB space, or a printing press.
std::vector<uint8_t> Profile(const char* name) {
    VipsBlob* blob = nullptr;
    if (vips_profile_load(name, &blob, nullptr) != 0 || !blob) return {};
    size_t size = 0;
    const auto* data = static_cast<const uint8_t*>(vips_blob_get(blob, &size));
    std::vector<uint8_t> bytes(data, data + size);
    vips_area_unref(reinterpret_cast<VipsArea*>(blob));
    return bytes;
}

vips::VImage Picture(int bands, VipsInterpretation interpretation, double dpiX, double dpiY,
                     const std::vector<uint8_t>& profile) {
    vips::VImage image = (vips::VImage::xyz(64, 48).extract_band(0) * 3.0).cast(VIPS_FORMAT_UCHAR);
    std::vector<vips::VImage> all(static_cast<size_t>(bands), image);
    if (bands > 1) image = vips::VImage::bandjoin(all);
    image = image.copy(vips::VImage::option()
                           ->set("interpretation", interpretation)
                           ->set("xres", dpiX > 0 ? dpiX / 25.4 : 1.0)
                           ->set("yres", dpiY > 0 ? dpiY / 25.4 : 1.0));
    if (!profile.empty()) {
        vips_image_set_blob_copy(image.get_image(), VIPS_META_ICC_NAME, profile.data(), profile.size());
    }
    return image;
}

std::string Dpi(double x, double y) { return std::to_string(x) + " x " + std::to_string(y); }

bool Near(double a, double b) { return std::abs(a - b) < 0.6; }

// The dots per inch and the profile in a file, by libvips and not by what is
// being tested.
struct Stated {
    double x = 0, y = 0;
    std::vector<uint8_t> profile;
};

Stated ReadStated(const std::string& file) {
    const vips::VImage image = PixelFX::FileIO::Load(file);
    Stated stated{image.xres() * 25.4, image.yres() * 25.4, {}};
    if (image.get_typeof(VIPS_META_ICC_NAME) != 0) {
        size_t size = 0;
        const auto* data = static_cast<const uint8_t*>(image.get_blob(VIPS_META_ICC_NAME, &size));
        stated.profile.assign(data, data + size);
    }
    PixelFX::ReleaseCachedFiles();
    return stated;
}

}  // namespace

int main() {
    std::cout << "Raster document resolution and profile tests\n"
                 "============================================\n";
    if (!UCImageRaster::InitializeImageSubsysterm("RasterDocumentResolutionTest")) return 1;

    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / PathFromUtf8("uc-raster-resolution-test");
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    const auto in = [&](const std::string& name) { return PathToUtf8(folder / PathFromUtf8(name)); };

    try {
        const std::vector<uint8_t> wide = Profile("p3"), cmyk = Profile("cmyk");
        Check(wide.size() > 132 && std::memcmp(wide.data() + 16, "RGB ", 4) == 0, "there is an RGB profile to test with");
        std::string error;

        // A page as a scanner makes it, twice as fine across as down.
        const std::string scan = in("scan.tif");
        PixelFX::FileIO::Save(PixelFX::PFXImage(Picture(3, VIPS_INTERPRETATION_sRGB, 600, 300, wide)), scan);

        std::cout << "\nOpening\n";
        UCRasterDocument document;
        Check(document.LoadFromFile(scan, error), "a scanned TIFF opens " + error);
        Check(Near(document.GetDpiX(), 600) && Near(document.GetDpiY(), 300),
              "with its resolution (" + Dpi(document.GetDpiX(), document.GetDpiY()) + ")");
        Check(document.GetColourProfile() == wide, "and its colour profile");
        Check(!document.IsModified(), "and is not modified by that");

        std::cout << "\nSaving\n";
        struct Format { const char* extension; UCImageSaveFormat format; bool resolution, profile; };
        const std::vector<Format> formats = {
            {"png", UCImageSaveFormat::PNG, true, true},
            {"jpg", UCImageSaveFormat::JPEG, true, true},
            {"tif", UCImageSaveFormat::TIFF, true, true},
            {"webp", UCImageSaveFormat::WEBP, false, true},
        };
        for (const Format& format : formats) {
            const std::string extension = format.extension;
            for (const bool withSettings : {false, true}) {
                const std::string file = in((withSettings ? "set." : "plain.") + extension);
                UCImageSave::ImageExportOptions options;
                options.format = format.format;
                const bool saved = document.ExportToFile(file, error, withSettings ? &options : nullptr);
                const std::string as = extension + (withSettings ? " with settings" : "");
                Check(saved, as + " is written " + (saved ? "" : error));
                if (!saved) continue;
                const Stated stated = ReadStated(file);
                if (format.resolution) {
                    Check(Near(stated.x, 600) && Near(stated.y, 300), as + ": " + Dpi(stated.x, stated.y) + " dpi");
                }
                if (format.profile) Check(stated.profile == wide, as + ": the colour profile");
            }
        }

        std::cout << "\nThe same again after again\n";
        // A PNG counts pixels per metre; what it rounds must not add up.
        UCRasterDocument round;
        bool steady = round.LoadFromFile(in("plain.png"), error);
        for (int i = 0; steady && i < 3; ++i) {
            steady = round.SaveToFile(in("round.png"), error) && round.LoadFromFile(in("round.png"), error) &&
                     round.GetDpiX() == 600.0 && round.GetDpiY() == 300.0;
        }
        Check(steady, "stays exactly " + Dpi(round.GetDpiX(), round.GetDpiY()));

        std::cout << "\nA project file\n";
        Check(document.SaveProject(in("project.ucraster"), error), "is written " + error);
        UCRasterDocument project;
        Check(project.LoadProject(in("project.ucraster"), error) && project.GetDpiX() == document.GetDpiX() &&
                  project.GetDpiY() == document.GetDpiY() && project.GetColourProfile() == wide,
              "keeps both " + error);

        std::cout << "\nAn UltraCanvas document\n";
        document.AddLayer();
        const std::string ucd = in("page.ucd");
        Check(document.SaveUCD(ucd, error), "is written " + error);
        UCRasterDocument opened;
        opened.SetDpi(72);
        Check(opened.LoadUCD(ucd, error) && opened.GetDpiX() == document.GetDpiX() &&
                  opened.GetDpiY() == document.GetDpiY() && opened.GetColourProfile() == wide,
              "keeps both " + error);
        Check(opened.GetLayerCount() == 2 && !opened.IsModified(), "and its layers");
        if (UCD::EncryptionAvailable()) {
            document.SetUCDPassword("tulip");
            Check(document.SaveUCD(in("locked.ucd"), error) && opened.LoadUCD(in("locked.ucd"), error, "tulip") &&
                      opened.GetDpiX() == document.GetDpiX() && opened.GetColourProfile() == wide,
                  "with a password too " + error);
            document.SetUCDPassword("");
        }

        // The same file with what follows the layers changed.
        UCD::Reader reader;
        std::vector<uint8_t> stack;
        Check(reader.Open(ucd, error) && reader.FindSections("LAYR").size() == 1 &&
                  reader.Decode(*reader.FindSections("LAYR").front(), stack, error),
              "its stack is read " + error);
        const size_t tail = 4 + 8 + 8 + 4 + wide.size();
        Check(stack.size() > tail, "and ends with them");
        const auto with = [&](const char* name, std::vector<uint8_t> changed) {
            UCD::Writer writer("UCBitmap");
            writer.AddSection("LAYR", std::move(changed));
            for (const UCD::Section* section : reader.FindSections("BMAP")) {
                std::vector<uint8_t> pixels;
                reader.Decode(*section, pixels, error);
                writer.AddSection("BMAP", std::move(pixels));
            }
            return writer.WriteToFile(in(name), error) && opened.LoadUCD(in(name), error) &&
                   opened.GetLayerCount() == 2;
        };
        std::vector<uint8_t> changed(stack.begin(), stack.end() - static_cast<std::ptrdiff_t>(tail));
        Check(with("older.ucd", changed) && opened.GetDpiX() == 0.0 && opened.GetColourProfile().empty(),
              "a file of 2.2, which ends with the layers, says neither " + error);
        changed.assign(stack.begin(), stack.end() - 100);
        Check(with("short.ucd", changed) && opened.GetDpiX() == 0.0 && opened.GetColourProfile().empty(),
              "a record cut short: the image opens without them " + error);
        changed = stack;
        std::fill_n(changed.end() - static_cast<std::ptrdiff_t>(tail) + 4, 8, uint8_t{0xFF});   // not a number
        Check(with("nan.ucd", changed) && opened.GetDpiX() == 0.0 && opened.GetDpiY() == 0.0 &&
                  opened.GetColourProfile() == wide,
              "a resolution that is none is left out, and the profile kept " + error);
        changed = stack;
        std::memcpy(changed.data() + changed.size() - wide.size() + 16, "CMYK", 4);
        Check(with("press.ucd", changed) && opened.GetDpiX() == document.GetDpiX() && opened.GetColourProfile().empty(),
              "a profile for other colours is left out, and the resolution kept " + error);
        changed = stack;
        changed[changed.size() - wide.size() - 1] = 0xFF;   // the profile's size
        Check(with("long.ucd", changed) && opened.GetDpiX() == document.GetDpiX() && opened.GetColourProfile().empty(),
              "a profile said to be larger than the file " + error);

        std::cout << "\nTurning\n";
        project.Rotate90(true);
        Check(Near(project.GetDpiX(), 300) && Near(project.GetDpiY(), 600), "across becomes down");
        project.Undo();
        Check(Near(project.GetDpiX(), 600) && Near(project.GetDpiY(), 300), "undone, as before");
        project.Redo();
        Check(Near(project.GetDpiX(), 300) && Near(project.GetDpiY(), 600), "and again");
        project.Undo();
        project.SetDpi(150);
        project.ScaleImage(128, 96);
        Check(project.GetDpiX() == 150.0 && project.GetDpiY() == 150.0, "scaling keeps it");
        project.Undo();
        Check(project.GetDpiX() == 150.0, "and undoing that does too");

        std::cout << "\nA photo stored lying down\n";
        vips::VImage photo = Picture(3, VIPS_INTERPRETATION_sRGB, 600, 300, {});
        photo.set(VIPS_META_ORIENTATION, 6);
        PixelFX::FileIO::Save(PixelFX::PFXImage(photo), in("photo.jpg"));
        UCRasterDocument upright;
        Check(upright.LoadFromFile(in("photo.jpg"), error) && upright.GetWidth() == 48, "is opened upright " + error);
        Check(Near(upright.GetDpiX(), 300) && Near(upright.GetDpiY(), 600),
              "and its resolution with it (" + Dpi(upright.GetDpiX(), upright.GetDpiY()) + ")");

        std::cout << "\nNothing to say\n";
        UCRasterDocument plain(8, 8);
        std::vector<uint8_t> plainStack;
        UCD::Reader plainReader;
        Check(plain.SaveUCD(in("plain.ucd"), error) && plainReader.Open(in("plain.ucd"), error) &&
                  plainReader.Decode(*plainReader.FindSections("LAYR").front(), plainStack, error) &&
                  plainStack.size() == 20 + 4 + 26 + plain.GetLayer(0)->name.size(),
              "an image with neither writes nothing after its layers " + error);

        std::cout << "\nWhat is not kept\n";
        PixelFX::FileIO::Save(PixelFX::PFXImage(Picture(3, VIPS_INTERPRETATION_sRGB, 0, 0, {})), in("bare.png"));
        Check(document.LoadFromFile(in("bare.png"), error) && document.GetDpiX() == 0.0 &&
                  document.GetColourProfile().empty(),
              "a file that says nothing has neither, whatever was open before");
        Check(!cmyk.empty() && std::memcmp(cmyk.data() + 16, "CMYK", 4) == 0, "there is a CMYK profile to test with");
        PixelFX::FileIO::Save(PixelFX::PFXImage(Picture(4, VIPS_INTERPRETATION_CMYK, 300, 300, cmyk)), in("print.tif"));
        Check(document.LoadFromFile(in("print.tif"), error) && Near(document.GetDpiX(), 300) &&
                  document.GetColourProfile().empty(),
              "a CMYK file's profile: its pixels are RGB now " + error);
        document.SetDpi(-5);
        Check(document.GetDpiX() == 0.0 && document.IsModified(), "a resolution that is none");
    } catch (const std::exception& e) {
        std::cout << "  [FAIL] " << e.what() << std::endl;
        ++g_failures;
    }
    fs::remove_all(folder, ec);

    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All resolution and profile tests passed.\n"));
    return g_failures ? 1 : 0;
}
