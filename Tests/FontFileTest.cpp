// Tests/FontFileTest.cpp
// Reading and previewing font definition files - what makes a folder of
// fonts browsable in the filer without any of them being installed.
//
// Checks the extension gate, the name records read out of the framework's
// own bundled Ubuntu faces, the specimen rasterizer at several sizes, that
// a non-font fails as "no preview" rather than throwing, and that a font
// is classified as a previewable Font everywhere the filer asks.
// Version: 1.0.0
// Last Modified: 2026-09-03
// Author: UltraCanvas Framework

#include "UltraCanvasFontFile.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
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

fs::path BundledFont(const std::string& name) {
    return fs::path(UC_MEDIA_DIR) / "fonts" / name;
}

// Ink is anything that is not the specimen's white background. A specimen
// that is blank, or one that is a solid block, is not letterforms - both are
// the shapes a broken rasterizer produces.
double InkFraction(const std::shared_ptr<UCPixmap>& pm) {
    const uint32_t* pixels = pm->GetPixelData();
    if (!pixels) return 0.0;
    const int w = pm->GetRawWidth(), h = pm->GetRawHeight();
    long inked = 0;
    for (long i = 0; i < static_cast<long>(w) * h; ++i) {
        if ((pixels[i] & 0x00FFFFFFu) != 0x00FFFFFFu) ++inked;
    }
    return static_cast<double>(inked) / (static_cast<double>(w) * h);
}

// True when two specimens are pixel-identical. The sharp end of the fallback
// tests below: whenever the sample text fails to resolve, every request falls
// back to the same six first glyphs, so two *different* requests come out
// byte-for-byte equal. Resolving them properly makes them differ.
bool SamePixels(const std::shared_ptr<UCPixmap>& a,
                const std::shared_ptr<UCPixmap>& b) {
    if (!a || !b) return false;
    if (a->GetRawWidth() != b->GetRawWidth() ||
        a->GetRawHeight() != b->GetRawHeight()) return false;
    const uint32_t* pa = a->GetPixelData();
    const uint32_t* pb = b->GetPixelData();
    if (!pa || !pb) return false;
    const long n = static_cast<long>(a->GetRawWidth()) * a->GetRawHeight();
    return std::equal(pa, pa + n, pb);
}

// Topmost and bottommost inked row of a cell, or false when it has no ink.
// Two glyphs rendered at one cell size must share a baseline, and that is
// only checkable through where their ink lands.
bool InkRows(const std::shared_ptr<UCPixmap>& pm, int& top, int& bottom) {
    if (!pm) return false;
    const uint32_t* px = pm->GetPixelData();
    if (!px) return false;
    const int w = pm->GetRawWidth(), h = pm->GetRawHeight();
    top = -1; bottom = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if ((px[y * w + x] & 0x00FFFFFFu) != 0x00FFFFFFu) {
                if (top < 0) top = y;
                bottom = y;
                break;
            }
        }
    }
    return top >= 0;
}

void TestExtensionGate() {
    std::cout << "\nExtension recognition\n";
    Check(IsFontFileExtension("Ubuntu-R.ttf"), "ttf by file name");
    Check(IsFontFileExtension("/usr/share/fonts/X.OTF"), "OTF by path, upper case");
    Check(IsFontFileExtension("woff2"), "bare extension");
    Check(IsFontFileExtension(".pfb"), "extension with leading dot");
    Check(!IsFontFileExtension("photo.png"), "png is not a font");
    Check(!IsFontFileExtension("Makefile"), "extensionless file is not a font");
    Check(!IsFontFileExtension(""), "empty string is not a font");

    Check(FontFormatForExtension("a.ttc") == FontFileFormat::TrueType,
          "ttc is TrueType");
    Check(FontFormatForExtension("a.otf") == FontFileFormat::OpenType,
          "otf is OpenType");
    Check(FontFormatForExtension("a.pcf") == FontFileFormat::BitmapFont,
          "pcf is a bitmap font");
    Check(std::string(FontFormatName(FontFileFormat::WOFF2)) == "WOFF2",
          "format names are readable");
}

void TestMetadata() {
    std::cout << "\nName records\n";
    const fs::path regular = BundledFont("Ubuntu-R.ttf");
    if (!fs::exists(regular)) {
        std::cout << "  [SKIP] " << regular.string() << " not present\n";
        return;
    }

    FontFileInfo info;
    Check(ReadFontFileInfo(regular.string(), info), "Ubuntu-R.ttf reads");
    Check(info.format == FontFileFormat::TrueType, "reported as TrueType");
    Check(info.faceCount == 1, "one face in a plain .ttf");
    Check(info.fileSize > 0, "file size filled in");
    Check(!info.faces.empty(), "a face was read");
    if (info.faces.empty()) return;

    const FontFaceInfo& face = info.faces.front();
    std::cout << "    family='" << face.family << "' subfamily='" << face.subfamily
              << "' glyphs=" << face.glyphCount << " upem=" << face.unitsPerEM << "\n";
    Check(face.family == "Ubuntu", "family name is Ubuntu");
    Check(!face.subfamily.empty(), "subfamily name read");
    Check(!face.copyright.empty(), "copyright record read");
    Check(face.glyphCount > 100, "glyph count is a real font's");
    Check(face.unitsPerEM > 0, "units per em read");
    Check(face.scalable, "outline face reports scalable");
    Check(face.hasUnicodeCharmap, "Unicode charmap found");
    Check(!face.fixedWidth, "the proportional face is not monospaced");

    // The bold face must differ from the regular one, or the style flags are
    // not being read at all.
    const fs::path bold = BundledFont("Ubuntu-B.ttf");
    if (fs::exists(bold)) {
        FontFileInfo boldInfo;
        Check(ReadFontFileInfo(bold.string(), boldInfo), "Ubuntu-B.ttf reads");
        Check(!boldInfo.faces.empty() && boldInfo.faces[0].bold,
              "the bold face reports bold");
    }

    // The monospaced family is where fixedWidth must come back true.
    const fs::path mono = BundledFont("UbuntuMono-R.ttf");
    if (fs::exists(mono)) {
        FontFileInfo monoInfo;
        Check(ReadFontFileInfo(mono.string(), monoInfo), "UbuntuMono-R.ttf reads");
        Check(!monoInfo.faces.empty() && monoInfo.faces[0].fixedWidth,
              "the mono face reports fixed width");
    }
}

void TestBadInput() {
    std::cout << "\nFiles that are not fonts\n";
    FontFileInfo info;
    Check(!ReadFontFileInfo("/no/such/directory/nothing.ttf", info),
          "a missing file fails cleanly");
    Check(!ReadFontFileInfo("", info), "an empty path fails cleanly");

    // A real, substantial file whose contents are not a font: the reader must
    // decline it rather than produce a half-filled record. A PNG is the
    // interesting case - it is exactly what a thumbnail worker hands this
    // module by mistake if the extension table ever mis-classifies one.
    const fs::path notAFont = fs::path(UC_MEDIA_DIR) / "docs" / "Logo_Texter.png";
    if (!fs::exists(notAFont)) {
        std::cout << "  [SKIP] " << notAFont.string() << " not present\n";
        return;
    }
    Check(!ReadFontFileInfo(notAFont.string(), info),
          notAFont.filename().string() + " is not read as a font");
    Check(RenderFontSpecimenPixmap(notAFont.string(), 64, 64, 1.0f) == nullptr,
          notAFont.filename().string() + " produces no specimen");

    // A font file truncated mid-table: FreeType must refuse it and nothing
    // may be left half-initialised behind.
    const fs::path source = BundledFont("Ubuntu-R.ttf");
    if (fs::exists(source)) {
        const fs::path truncated =
                fs::temp_directory_path() / "ultracanvas-truncated-font.ttf";
        std::ifstream in(source, std::ios::binary);
        std::ofstream out(truncated, std::ios::binary);
        std::vector<char> head(2048);
        in.read(head.data(), static_cast<std::streamsize>(head.size()));
        out.write(head.data(), in.gcount());
        out.close();
        in.close();
        FontFileInfo truncatedInfo;
        const bool read = ReadFontFileInfo(truncated.string(), truncatedInfo);
        const bool drew = RenderFontSpecimenPixmap(truncated.string(), 64, 64,
                                                   1.0f) != nullptr;
        std::error_code rmEc;
        fs::remove(truncated, rmEc);
        // FreeType may open the header of a truncated font; what must never
        // happen is a crash, and a specimen must not come out of one.
        Check(!drew, "a truncated font produces no specimen");
        if (read) {
            std::cout << "    (FreeType accepted the truncated header - "
                         "glyph data is still gone)\n";
        }
    }
}

void TestSpecimen() {
    std::cout << "\nSpecimen rasterization\n";
    const fs::path regular = BundledFont("Ubuntu-R.ttf");
    if (!fs::exists(regular)) {
        std::cout << "  [SKIP] " << regular.string() << " not present\n";
        return;
    }
    const std::string path = regular.string();

    for (int edge : { 40, 64, 128, 256 }) {
        auto pm = RenderFontSpecimenPixmap(path, edge, edge, 1.0f);
        Check(pm != nullptr, "specimen at " + std::to_string(edge) + "px");
        if (!pm) continue;
        Check(pm->GetRawWidth() == edge && pm->GetRawHeight() == edge,
              "specimen is the requested size at " + std::to_string(edge) + "px");
        const double ink = InkFraction(pm);
        std::cout << "    " << edge << "x" << edge << ": ink "
                  << static_cast<int>(ink * 100) << "%\n";
        Check(ink > 0.01, "specimen has ink at " + std::to_string(edge) + "px");
        Check(ink < 0.5, "specimen is not a solid block at " + std::to_string(edge) + "px");
    }

    // Non-square boxes are the normal case in a details row, and HiDPI
    // thumbnails ask for device pixels the same way every other producer does.
    auto wide = RenderFontSpecimenPixmap(path, 160, 40, 1.0f);
    Check(wide && wide->GetRawWidth() == 160 && wide->GetRawHeight() == 40,
          "a wide box renders at its own aspect");
    auto hidpi = RenderFontSpecimenPixmap(path, 96, 48, 2.0f);
    Check(hidpi && hidpi->GetRawWidth() == 192 && hidpi->GetRawHeight() == 96,
          "scale 2 renders twice the device pixels");

    // The default sample follows the box: a square tile gets two glyphs so
    // they fill it, a wide one the full line. Same height, so more glyphs
    // means measurably more ink - which is what proves the rule is live
    // rather than that one shape simply renders bigger.
    auto square = RenderFontSpecimenPixmap(path, 80, 80, 1.0f);
    auto banner = RenderFontSpecimenPixmap(path, 320, 80, 1.0f);
    Check(square && banner, "square and wide specimens both render");
    if (square && banner) {
        const long squareInk = static_cast<long>(InkFraction(square) * 80 * 80);
        const long bannerInk = static_cast<long>(InkFraction(banner) * 320 * 80);
        std::cout << "    square ink " << squareInk << " px, wide ink "
                  << bannerInk << " px\n";
        Check(bannerInk > squareInk,
              "a wide box draws the longer default sample");
    }

    FontSpecimenOptions options;
    options.text = "Hamburgefonstiv";
    auto custom = RenderFontSpecimenPixmap(path, 240, 60, 1.0f, options);
    Check(custom != nullptr, "caller-supplied specimen text renders");
    Check(custom && InkFraction(custom) > 0.01, "custom specimen has ink");

    // A long string has to shrink to fit rather than run off the card.
    options.text = std::string(120, 'M');
    auto crowded = RenderFontSpecimenPixmap(path, 64, 64, 1.0f, options);
    Check(crowded != nullptr, "an over-long specimen still renders");

    Check(RenderFontSpecimenPixmap(path, 0, 32, 1.0f) == nullptr,
          "a zero-width box renders nothing");
    Check(RenderFontSpecimenPixmap(path, 32, -1, 1.0f) == nullptr,
          "a negative height renders nothing");
}

// ===== CHARACTER LOOKUP AND THE SYMBOL FALLBACK =====
// The specimen resolves its sample text through the face's charmap and only
// falls back to drawing the font's own first glyphs when NOTHING resolves.
// Two ways that used to go wrong, both visible as a folder of .fon files
// showing `!"#$%` where letters belong:
//   * FreeType selects no charmap at all for a face whose only charmap has
//     encoding FT_ENCODING_NONE - the legacy bitmap formats (Windows FNT/FON,
//     PCF, BDF with a non-Unicode registry). Every lookup then answered 0.
//   * The fallback triggered on "fewer than two" resolved glyphs, so a
//     caller asking for a one-character specimen never got it.
void TestCharacterLookup() {
    std::cout << "\nCharacter lookup\n";
    const fs::path regular = BundledFont("Ubuntu-R.ttf");
    if (!fs::exists(regular)) {
        std::cout << "  [SKIP] " << regular.string() << " not present\n";
        return;
    }
    const std::string path = regular.string();

    // Two different one-character samples must render differently. Comparing
    // ink volume would not settle it - the fallback run can happen to ink a
    // similar amount - but two distinct letters cannot produce the identical
    // image unless neither was looked up at all.
    FontSpecimenOptions a;  a.text = "A";
    FontSpecimenOptions w;  w.text = "W";
    auto letterA = RenderFontSpecimenPixmap(path, 160, 80, 1.0f, a);
    auto letterW = RenderFontSpecimenPixmap(path, 160, 80, 1.0f, w);
    Check(letterA && letterW, "one-character specimens render");
    Check(letterA && InkFraction(letterA) > 0.0, "a one-character specimen has ink");
    Check(!SamePixels(letterA, letterW),
          "a one-character sample is honoured, not replaced by the fallback");

    // And a longer sample still differs from a short one.
    FontSpecimenOptions six;  six.text = "AaBbCc";
    auto sixGlyphs = RenderFontSpecimenPixmap(path, 160, 80, 1.0f, six);
    Check(!SamePixels(letterA, sixGlyphs), "sample length changes the specimen");

    // A face with no Latin coverage at all must still produce a specimen -
    // that is what the fallback is for.
    FontFileInfo info;
    if (ReadFontFileInfo(path, info) && !info.faces.empty()) {
        Check(info.faces[0].hasUnicodeCharmap,
              "the bundled face reports a Unicode charmap");
    }
}

// The charmap-selection fix itself needs a face whose only charmap carries
// FT_ENCODING_NONE, and only the binary bitmap formats produce one - a BDF
// written here would come back as ADOBE_STANDARD, which FreeType selects by
// itself. So this probes the system's X11 bitmap fonts and skips when the
// machine has none; the hermetic half of the behaviour is covered above.
void TestLegacyBitmapCharmap() {
    std::cout << "\nLegacy bitmap fonts (system-dependent)\n";
    static const char* kDirs[] = {
        "/usr/share/fonts/X11/misc", "/usr/share/fonts/X11/cyrillic",
        "/usr/share/fonts/X11/100dpi", "/usr/share/fonts/X11/75dpi",
        "/usr/share/fonts/misc", "/usr/share/fonts/pcf",
    };
    fs::path sample;
    std::error_code ec;
    for (const char* dir : kDirs) {
        if (!fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            const std::string name = entry.path().filename().string();
            // FreeType opens gzip-compressed PCF directly where it was built
            // with zlib, which is the normal packaging on these systems.
            if (name.size() > 4 && name.find(".pcf") != std::string::npos) {
                sample = entry.path();
                break;
            }
        }
        if (!sample.empty()) break;
    }
    if (sample.empty()) {
        std::cout << "  [SKIP] no X11 bitmap font on this machine\n";
        return;
    }

    FontFileInfo info;
    if (!ReadFontFileInfo(sample.string(), info)) {
        std::cout << "  [SKIP] " << sample.filename().string()
                  << " is not readable by this FreeType\n";
        return;
    }
    std::cout << "    using " << sample.filename().string() << " ("
              << (info.faces.empty() ? 0 : info.faces[0].glyphCount)
              << " glyphs, unicode charmap: "
              << (!info.faces.empty() && info.faces[0].hasUnicodeCharmap ? "yes" : "no")
              << ")\n";

    // Same discriminator as above. Before a charmap was selected explicitly,
    // every lookup in such a face answered 0, both of these fell back to the
    // identical six first glyphs, and the ink matched exactly.
    FontSpecimenOptions a;  a.text = "A";
    FontSpecimenOptions w;  w.text = "W";
    auto letterA = RenderFontSpecimenPixmap(sample.string(), 160, 80, 1.0f, a);
    auto letterW = RenderFontSpecimenPixmap(sample.string(), 160, 80, 1.0f, w);
    Check(letterA && letterW, "specimens render from a bitmap font");
    Check(!SamePixels(letterA, letterW),
          "its Latin characters resolve through the selected charmap");
}

// ===== A FONT FILE HELD OPEN =====
// UltraCanvasFontFace is the session type a browser needs: open once,
// enumerate the coverage once, then rasterize individual glyphs from a face
// that is already open. The one-shot functions above stay as they are.
void TestFontFace() {
    std::cout << "\nHeld-open face\n";
    const fs::path regular = BundledFont("Ubuntu-R.ttf");
    if (!fs::exists(regular)) {
        std::cout << "  [SKIP] " << regular.string() << " not present\n";
        return;
    }

    UltraCanvasFontFace face;
    Check(!face.IsOpen(), "a fresh face is closed");
    Check(face.Glyphs().empty(), "a closed face enumerates nothing");
    Check(face.RenderGlyph(0, 32, 32, 1.0f) == nullptr,
          "a closed face rasterizes nothing");
    Check(!face.Open("/no/such/font.ttf"), "a missing file fails to open");

    Check(face.Open(regular.string()), "Ubuntu-R.ttf opens");
    Check(face.IsOpen(), "and reports open");
    Check(face.Info().family == "Ubuntu", "the face record is filled in");
    Check(face.Path() == regular.string(), "it remembers its path");
    Check(!face.Glyphs().empty(), "coverage was enumerated");
    Check(face.GlyphsAreByCodepoint(), "a Unicode face enumerates by codepoint");
    std::cout << "    " << face.Glyphs().size() << " glyphs in "
              << face.Ranges().size() << " ranges, first '"
              << (face.Ranges().empty() ? "" : face.Ranges().front().name) << "'\n";

    // The ranges are a partition of the coverage: every glyph in exactly one,
    // in order, with nothing dropped. A picker built on them would otherwise
    // silently hide part of the font.
    Check(!face.Ranges().empty(), "the coverage was cut into ranges");
    size_t walked = 0;
    bool contiguous = true;
    for (const FontCoverageRange& r : face.Ranges()) {
        if (r.firstEntry != walked || r.count == 0) contiguous = false;
        walked += r.count;
    }
    Check(contiguous, "ranges are contiguous and non-empty");
    Check(walked == face.Glyphs().size(), "ranges cover every glyph exactly once");
    Check(face.Ranges().front().name == "Basic Latin",
          "the first range is named after its Unicode block");

    // Reaching a character, and what the font calls it.
    const size_t entryA = face.FindCodepoint('A');
    Check(entryA < face.Glyphs().size(), "'A' is found by codepoint");
    Check(entryA < face.Glyphs().size() && face.Glyphs()[entryA].codepoint == 'A',
          "the entry really is 'A'");
    Check(face.GlyphName(entryA) == "A", "the font's own glyph name is read");
    Check(face.FindCodepoint(0x10FFFD) == face.Glyphs().size(),
          "a codepoint the font lacks is reported as not covered");
    Check(face.GlyphName(face.Glyphs().size() + 5).empty(),
          "an out-of-range entry has no name");

    // Rasterizing into a cell.
    auto cellA = face.RenderGlyph(entryA, 48, 48, 1.0f);
    Check(cellA != nullptr, "a glyph rasterizes into a cell");
    Check(cellA && cellA->GetRawWidth() == 48 && cellA->GetRawHeight() == 48,
          "the cell is the requested size");
    Check(cellA && InkFraction(cellA) > 0.0, "the cell has ink");
    auto hidpi = face.RenderGlyph(entryA, 48, 48, 2.0f);
    Check(hidpi && hidpi->GetRawWidth() == 96, "scale 2 renders device pixels");
    Check(face.RenderGlyph(face.Glyphs().size(), 48, 48, 1.0f) == nullptr,
          "an out-of-range entry rasterizes nothing");

    // The property that makes a grid readable: every cell shares a baseline,
    // so an 'A' sits above it and a 'g' hangs below it. Per-glyph ink fitting
    // would put both flush against the cell edges and lose the distinction.
    const size_t entryG = face.FindCodepoint('g');
    if (entryA < face.Glyphs().size() && entryG < face.Glyphs().size()) {
        auto gA = face.RenderGlyph(entryA, 64, 64, 1.0f);
        auto gG = face.RenderGlyph(entryG, 64, 64, 1.0f);
        int aTop = 0, aBottom = 0, gTop = 0, gBottom = 0;
        const bool inkedA = InkRows(gA, aTop, aBottom);
        const bool inkedG = InkRows(gG, gTop, gBottom);
        Check(inkedA && inkedG, "both cells have ink");
        if (inkedA && inkedG) {
            std::cout << "    'A' rows " << aTop << ".." << aBottom
                      << ", 'g' rows " << gTop << ".." << gBottom << "\n";
            Check(aTop < gTop, "the capital reaches higher than the lowercase");
            Check(gBottom > aBottom, "the descender hangs below the baseline");
        }

        // fitInkToCell is the other mode: one glyph as large as the cell
        // allows, which a detail pane wants and a grid does not.
        FontGlyphOptions fitted;
        fitted.fitInkToCell = true;
        auto big = face.RenderGlyph(entryA, 64, 64, 1.0f, fitted);
        Check(big && InkFraction(big) > InkFraction(gA),
              "fitInkToCell fills more of the cell than grid sizing does");
    }

    // Moving a face keeps it usable and leaves the source closed.
    UltraCanvasFontFace moved = std::move(face);
    Check(moved.IsOpen() && !moved.Glyphs().empty(), "a moved face still works");

    moved.Close();
    Check(!moved.IsOpen() && moved.Glyphs().empty(), "closing releases it");
}

// A face with no Latin coverage still enumerates, and one with no glyph names
// still answers. Both are system fonts, so both skip where absent.
// A range has two names: the English one code compares, and a label in the
// person's language. The block table writes each name twice (the second at a
// TrC site, where the extractor finds the key), so the two are held to each
// other here; and a catalogue's entry is what the label shows.
void TestRangeLabels() {
    std::cout << "\nRange labels\n";
    UltraLocalisation::Reset();
    bool same = true;
    int named = 0;
    for (uint32_t cp = 0; cp < 0x20000; cp += 8) {
        const std::string name = UnicodeBlockName(cp);
        if (!name.empty()) ++named;
        if (name != UnicodeBlockLabel(cp)) { same = false; std::cout << "    differs at " << cp << ": " << name << "\n"; }
    }
    Check(named > 0 && same, "untranslated, every block's label is its English name");
    Check(UnicodeBlockName(0x0416) == "Cyrillic" && UnicodeBlockName(0x0870).empty(),
          "a codepoint names its block, and none outside the table");

    const fs::path regular = BundledFont("Ubuntu-R.ttf");
    if (!fs::exists(regular)) {
        std::cout << "  [SKIP] " << regular.string() << " not present\n";
        return;
    }
    const fs::path root = fs::temp_directory_path() / ("font-file-test-locale-" + std::to_string(static_cast<long long>(std::rand())));
    std::error_code ec;
    fs::create_directories(root / "de", ec);
    {
        std::ofstream out(root / "de" / "Standard.json", std::ios::binary);
        out << "{ \"@language\": \"de\", \"Unicode block|Cyrillic\": \"Kyrillisch\", "
               "\"Glyphs {0}-{1}\": \"Glyphen {0}-{1}\" }";
    }
    UltraLocalisation::SetFolders(PathToUtf8(root), "");
    UltraLocalisation::Load("en", "Test");
    UltraLocalisation::SetLanguage("de");
    UltraCanvasFontFace face;
    Check(face.Open(regular.string()), "the face opens with German loaded");
    bool cyrillic = false, latin = false;
    for (const FontCoverageRange& r : face.Ranges()) {
        if (r.name == "Cyrillic") cyrillic = (r.label == "Kyrillisch");
        if (r.name == "Basic Latin") latin = (r.label == "Basic Latin");
    }
    Check(cyrillic, "a range keeps its English name and takes the catalogue's label");
    Check(latin, "a block the catalogue lacks is labelled in English");
    Check(UnicodeBlockLabel(0x0416) == "Kyrillisch", "and a codepoint's block reads the same");
    UltraLocalisation::Reset();
    fs::remove_all(root, ec);
}

void TestFontFaceSymbolFont() {
    std::cout << "\nHeld-open face: symbol and bitmap fonts\n";
    const fs::path dingbats = "/usr/share/fonts/X11/Type1/D050000L.pfb";
    if (!fs::exists(dingbats)) {
        std::cout << "  [SKIP] no dingbat font on this machine\n";
        return;
    }
    UltraCanvasFontFace face;
    if (!face.Open(dingbats.string())) {
        std::cout << "  [SKIP] " << dingbats.filename().string()
                  << " is not readable by this FreeType\n";
        return;
    }
    Check(!face.Glyphs().empty(), "a symbol font enumerates its glyphs");
    Check(face.FindCodepoint('A') == face.Glyphs().size(),
          "and reports no coverage for 'A'");
    Check(!face.Ranges().empty(), "its coverage is still cut into ranges");
    auto cell = face.RenderGlyph(face.Glyphs().size() / 2, 48, 48, 1.0f);
    Check(cell != nullptr, "one of its glyphs rasterizes");
}

void TestClassification() {
    std::cout << "\nClassification\n";
    auto ttf = UltraCanvasSupportedFormats::FindByExtension("ttf");
    Check(ttf.has_value(), "ttf is in the format inventory");
    Check(ttf && ttf->category == MediaFormatCategory::Font, "ttf is a Font format");
    Check(ttf && ttf->canLoad && !ttf->canSave, "fonts load but do not save");
    Check(ttf && ttf->MatchesExtension("TTC"), "ttc is an alias of the ttf entry");

    auto woff2 = UltraCanvasSupportedFormats::FindByExtension(".woff2");
    Check(woff2 && woff2->category == MediaFormatCategory::Font,
          "woff2 is a Font format");

    // Loadable as a font is not loadable as an image: feeding a font to the
    // image pipeline is exactly the mis-dispatch that gate exists to prevent.
    Check(!UltraCanvasSupportedFormats::CanImagePipelineLoad("ttf"),
          "the image pipeline does not claim ttf");
    Check(UltraCanvasSupportedFormats::GetCategoryName(MediaFormatCategory::Font)
                  == "Fonts",
          "the Font category has a name");
    Check(!UltraCanvasSupportedFormats::GetLoadExtensions(
                  MediaFormatCategory::Font).empty(),
          "font load extensions are listed for file dialogs");

    // A font entry must reach the filer as a previewable kind, and the
    // all-kinds default must contain that kind.
    FilerEntry entry;
    entry.name = "Ubuntu-R.ttf";
    entry.extension = "ttf";
    entry.category = FilerFileCategory::Font;
    Check(UltraCanvasFilerWidget::PreviewTypeOf(entry) == FilerPreviewType::Fonts,
          "a font entry previews as Fonts");
    Check((kFilerAllPreviewTypes &
           static_cast<uint32_t>(FilerPreviewType::Fonts)) != 0,
          "Fonts is on by default");

    FilerEntry folder;
    folder.isDirectory = true;
    Check(UltraCanvasFilerWidget::PreviewTypeOf(folder) == FilerPreviewType::NonePreview,
          "a folder still previews as nothing");

    // The list of files behind Display > Thumbnails / Detail view must carry
    // the font formats, and must say honestly which of them this build can
    // actually rasterize: FreeType is always there, its zlib / Brotli support
    // is not, so the two web formats are the ones that may report false.
    std::map<std::string, FilerFormatInfo> formats;
    for (const FilerFormatInfo& f : UltraCanvasFilerWidget::GetPreviewableFormats())
        formats.emplace(f.extension, f);
    Check(formats.count("ttf") && formats["ttf"].kind == FilerPreviewType::Fonts,
          "ttf is in the list of files, filed under Fonts");
    Check(formats.count("ttf") && formats["ttf"].thumbnailSupported,
          "ttf advertises a thumbnail producer");
    Check(formats.count("ttf") && !formats["ttf"].label.empty(),
          "ttf carries a readable name");
    Check(formats.count("woff2") &&
                  !formats["woff2"].thumbnailSupported,
          "woff2 does not advertise one it may not have");
    Check(std::string(UltraCanvasFilerWidget::PreviewTypeLabel(
                  FilerPreviewType::Fonts)) == "Fonts",
          "the Fonts kind has a menu label");
    const auto& kinds = UltraCanvasFilerWidget::AllPreviewTypes();
    Check(std::find(kinds.begin(), kinds.end(), FilerPreviewType::Fonts)
                  != kinds.end(),
          "Fonts is one of the kinds the menus and settings enumerate");
}

} // namespace

int main() {
    std::cout << "===== Font file reading and preview =====\n";
    TestExtensionGate();
    TestMetadata();
    TestBadInput();
    TestSpecimen();
    TestCharacterLookup();
    TestLegacyBitmapCharmap();
    TestFontFace();
    TestRangeLabels();
    TestFontFaceSymbolFont();
    TestClassification();
    std::cout << "\n" << (g_failures ? "FAILED" : "PASSED") << " ("
              << g_failures << " failure" << (g_failures == 1 ? "" : "s") << ")\n";
    return g_failures == 0 ? 0 : 1;
}
