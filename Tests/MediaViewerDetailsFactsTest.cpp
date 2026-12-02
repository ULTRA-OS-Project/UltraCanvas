// Tests/MediaViewerDetailsFactsTest.cpp
// The media viewer's Details panel says only what is true of the file.
//
// An SVG is rasterized to be shown, but the rendering's channels, alpha,
// 72 dpi and loader are no facts about a drawing: it is described by its own
// size (with its units, or "not set" when only a view box is given), its view
// box, the program that wrote it, the size it is shown at - and a Metadata
// section only when the markup carries some (<title>, <desc>, the RDF block in
// <metadata>). A .svgz reads the same through gzip.
//
// A GIF always decodes to four bands; its panel names it indexed and says
// whether the file marks a colour transparent, not "Channels: 4, Alpha: yes".
// A file with no embedded metadata gets no Metadata section at all.
//
// A sound shows its length, sample rate, channels and bit depth, a Tags
// section only when it has tags, and the info bar names who and what.
//
// Also the parser (UltraCanvasSvgFileInfo) on its own. Headless.
// Version: 1.1.0 - a sound's facts and tags
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasSvgFileInfo.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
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

void WriteBytes(const fs::path& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out << bytes;
}

bool Has(const std::string& text, const std::string& what) {
    return text.find(what) != std::string::npos;
}

// A gzip member around `text`, its deflate data one stored block (text
// under 64 KB); the reader does not check the trailer's CRC, so it is zero.
std::string Gzip(const std::string& text) {
    std::string out("\x1F\x8B\x08\x00\x00\x00\x00\x00\x00\x03", 10);
    const unsigned len = static_cast<unsigned>(text.size());
    out += '\x01';   // final block, stored
    out += static_cast<char>(len & 0xFF);
    out += static_cast<char>((len >> 8) & 0xFF);
    out += static_cast<char>(~len & 0xFF);
    out += static_cast<char>((~len >> 8) & 0xFF);
    out += text;
    out.append(4, '\0');   // CRC-32, not checked
    for (int i = 0; i < 4; ++i) out += static_cast<char>((len >> (8 * i)) & 0xFF);
    return out;
}

// A 1x1 GIF89a, two-colour global table; with a Graphic Control Extension
// marking colour 0 transparent when asked.
std::string TinyGif(bool transparent) {
    std::string g("GIF89a\x01\x00\x01\x00\x80\x00\x00", 13);
    g.append("\x00\x00\x00\xFF\xFF\xFF", 6);
    if (transparent) g.append("\x21\xF9\x04\x01\x00\x00\x00\x00", 8);
    g.append("\x2C\x00\x00\x00\x00\x01\x00\x01\x00\x00", 10);
    g.append("\x02\x02\x44\x01\x00", 5);
    g += '\x3B';
    return g;
}

// A 1x1 RGBA PNG with no ancillary chunks.
std::string TinyPng() {
    static const unsigned char png[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
        0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1F,0x15,0xC4,
        0x89,0x00,0x00,0x00,0x0D,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x64,0x60,0xF8,0x5F,
        0x0F,0x00,0x02,0x87,0x01,0x80,0xEB,0x47,0xBA,0x92,0x00,0x00,0x00,0x00,0x49,0x45,
        0x4E,0x44,0xAE,0x42,0x60,0x82 };
    return std::string(reinterpret_cast<const char*>(png), sizeof(png));
}

const char* kPlainSvg =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"321\" height=\"208\">"
    "<rect width=\"100\" height=\"50\" fill=\"red\"/></svg>";

const char* kInkscapeSvg =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<!-- Created with Inkscape (http://www.inkscape.org/) -->\n"
    "<svg xmlns=\"http://www.w3.org/2000/svg\"\n"
    "     xmlns:dc=\"http://purl.org/dc/elements/1.1/\"\n"
    "     xmlns:cc=\"http://creativecommons.org/ns#\"\n"
    "     xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"\n"
    "     xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\"\n"
    "     xmlns:sodipodi=\"http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd\"\n"
    "     width=\"120mm\" height=\"80mm\" viewBox=\"0 0 120 80\"\n"
    "     inkscape:version=\"1.3.2 (091e20e, 2023-11-25)\" sodipodi:docname=\"card.svg\">\n"
    "  <title>Business card</title>\n"
    "  <desc>Front side,\n     light theme</desc>\n"
    "  <metadata><rdf:RDF><cc:Work rdf:about=\"\">\n"
    "    <dc:format>image/svg+xml</dc:format>\n"
    "    <dc:type rdf:resource=\"http://purl.org/dc/dcmitype/StillImage\"/>\n"
    "    <dc:title>Business card</dc:title>\n"
    "    <dc:creator><cc:Agent><dc:title>A. Designer</dc:title></cc:Agent></dc:creator>\n"
    "    <dc:subject><rdf:Bag><rdf:li>card</rdf:li><rdf:li>print</rdf:li></rdf:Bag></dc:subject>\n"
    "    <cc:license rdf:resource=\"http://creativecommons.org/licenses/by/4.0/\"/>\n"
    "  </cc:Work></rdf:RDF></metadata>\n"
    "  <rect width=\"100\" height=\"50\"/>\n"
    "</svg>\n";

const char* kIllustratorSvg =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
    "<!-- Generator: Adobe Illustrator 27.0.0, SVG Export Plug-In . SVG Version: 6.00 Build 0)  -->\n"
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"10 20 321 208\"><rect width=\"1\" height=\"1\"/></svg>";

std::string GetValue(const SvgFileInfo& info, const std::string& key) {
    for (const auto& [k, v] : info.metadata) if (k == key) return v;
    return "";
}

void TestParser() {
    std::cout << "\nSVG parser\n";
    const SvgFileInfo plain = ParseSvgFileInfo(kPlainSvg);
    Check(plain.valid, "a plain SVG parses");
    Check(DescribeSvgSize(plain) == "321 x 208 px", "a number without a unit is px");
    Check(DescribeSvgViewBox(plain).empty() && plain.metadata.empty() && plain.generator.empty(),
          "no view box, no metadata, no generator");

    const SvgFileInfo ink = ParseSvgFileInfo(kInkscapeSvg);
    Check(DescribeSvgSize(ink) == "120 x 80 mm", "120mm x 80mm keeps its unit");
    Check(DescribeSvgViewBox(ink) == "120 x 80", "the view box");
    Check(ink.generator == "Inkscape 1.3.2", "Inkscape's version, without its build");
    Check(GetValue(ink, "Title") == "Business card", "the title");
    size_t titles = 0;
    for (const auto& [k, v] : ink.metadata) if (k == "Title") ++titles;
    Check(titles == 1, "<title> and dc:title saying the same are one row");
    Check(GetValue(ink, "Description") == "Front side, light theme", "the description, one line");
    Check(GetValue(ink, "Creator") == "A. Designer", "the creator from its cc:Agent");
    Check(GetValue(ink, "Keywords") == "card, print", "the keywords from the bag");
    Check(GetValue(ink, "Licence") == "http://creativecommons.org/licenses/by/4.0/", "the licence");
    Check(GetValue(ink, "Saved as") == "card.svg", "Inkscape's file name");
    bool noise = false;
    for (const auto& [k, v] : ink.metadata)
        if (v == "image/svg+xml" || v.find("StillImage") != std::string::npos) noise = true;
    Check(!noise, "dc:format and dc:type, the same in every SVG, are left out");

    const SvgFileInfo ai = ParseSvgFileInfo(kIllustratorSvg);
    Check(ai.generator == "Adobe Illustrator 27.0.0", "Illustrator from its comment");
    Check(DescribeSvgSize(ai) == "not set - it scales to fit", "only a view box: no size");
    Check(DescribeSvgViewBox(ai) == "from 10, 20, 321 x 208", "a view box off the origin");

    Check(DescribeSvgSize(ParseSvgFileInfo(
              "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100%\" height=\"100%\"/>")) ==
              "not set - it scales to fit", "a percentage is no size");
    Check(!ParseSvgFileInfo("<html/>").valid && !ParseSvgFileInfo("not xml").valid,
          "no <svg> root: not valid");
}

std::string DetailsOf(UltraCanvasMediaViewer& viewer, const fs::path& file, std::string* title = nullptr) {
    viewer.SetFiles({ PathToUtf8(file) });
    viewer.SetDetailsVisible(true);
    auto* text = dynamic_cast<UltraCanvasTextArea*>(viewer.FindChildById("MV_Details_Text"));
    auto* panel = dynamic_cast<UltraCanvasGroupBox*>(viewer.FindChildById("MV_Details_Panel"));
    if (title) *title = panel ? panel->GetTitle() : "";
    return text ? text->GetText() : "";
}

// A one-second 8 kHz mono WAVE, with a RIFF INFO list when `tagged`.
std::string TinyWave(bool tagged) {
    auto le16 = [](uint32_t v) { return std::string{ char(v), char(v >> 8) }; };
    auto le32 = [](uint32_t v) { return std::string{ char(v), char(v >> 8), char(v >> 16), char(v >> 24) }; };
    std::string body = "WAVE" + std::string("fmt ") + le32(16) +
                       le16(1) + le16(1) + le32(8000) + le32(16000) + le16(2) + le16(16);
    if (tagged) {
        const std::string list = std::string("INFO") + "INAM" + le32(6) + std::string("Title", 6) +
                                 "IART" + le32(6) + std::string("Maker", 6);
        body += "LIST" + le32(uint32_t(list.size())) + list;
    }
    body += "data" + le32(16000) + std::string(16000, '\0');
    return "RIFF" + le32(uint32_t(body.size())) + body;
}

} // namespace

int main() {
    std::cout << "MediaViewerDetailsFactsTest\n";
    UCImage::InitializeImageSubsysterm("MediaViewerDetailsFactsTest");
    TestParser();

    const fs::path dir = fs::temp_directory_path() / PathFromUtf8(
        "uc-mediaviewer-facts-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    WriteBytes(dir / "plain.svg", kPlainSvg);
    WriteBytes(dir / "card.svg", kInkscapeSvg);
    WriteBytes(dir / "card.svgz", Gzip(kInkscapeSvg));
    WriteBytes(dir / "solid.gif", TinyGif(false));
    WriteBytes(dir / "clear.gif", TinyGif(true));
    WriteBytes(dir / "bare.png", TinyPng());

    auto viewer = CreateMediaViewer("Viewer", 0, 0, 900, 600);

    std::cout << "\nAn SVG\n";
    std::string title;
    std::string md = DetailsOf(*viewer, dir / "plain.svg", &title);
    Check(title == "Drawing information", "titled as a drawing");
    Check(Has(md, "Vector drawing (SVG)"), "its type");
    Check(Has(md, "**Drawing size**") && Has(md, "321 x 208 px"), "its own size");
    for (const char* row : { "**Channels**", "**Bits/channel**", "**Alpha**",
                             "**Resolution**", "**Loader**", "**Colour space**" })
        Check(!Has(md, row), std::string("no ") + row + " - a fact of the rendering, not the file");
    Check(!Has(md, "Metadata"), "nothing in the markup: no Metadata section");

    md = DetailsOf(*viewer, dir / "card.svg");
    Check(Has(md, "120 x 80 mm"), "a size in millimetres stays in millimetres");
    Check(Has(md, "**View box**"), "the view box");
    Check(Has(md, "Inkscape 1.3.2"), "the program that wrote it");
    Check(Has(md, "Metadata") && Has(md, "A. Designer") && Has(md, "Business card"),
          "a Metadata section with the creator and title");

    md = DetailsOf(*viewer, dir / "card.svgz");
    Check(Has(md, "Vector drawing (SVGZ)") && Has(md, "A. Designer"), "a .svgz reads the same");

    std::cout << "\nA GIF\n";
    md = DetailsOf(*viewer, dir / "solid.gif");
    Check(Has(md, "indexed"), "indexed colour");
    Check(!Has(md, "**Channels**") && !Has(md, "**Alpha**"), "no decoded channels or alpha band");
    Check(Has(md, "**Transparency**") && Has(md, "| no |"), "no transparent colour");
    md = DetailsOf(*viewer, dir / "clear.gif");
    Check(Has(md, "**Transparency**") && Has(md, "| yes |"), "a transparent colour is found");

    std::cout << "\nA PNG without metadata\n";
    md = DetailsOf(*viewer, dir / "bare.png", &title);
    Check(title == "Image information", "titled as an image");
    Check(Has(md, "**Channels**"), "a true-colour PNG has channels");
    Check(!Has(md, "Metadata") && !Has(md, "No embedded metadata"), "no Metadata section");
    Check(!Has(md, "**Resolution**"), "no resolution the file does not set");

    std::cout << "\nA sound\n";
    WriteBytes(dir / "tagged.wav", TinyWave(true));
    WriteBytes(dir / "bare.wav", TinyWave(false));
    md = DetailsOf(*viewer, dir / "tagged.wav", &title);
    if (title != "Audio information") {
        std::cout << "  (no audio view in this build: " << title << ")\n";
    } else {
        Check(Has(md, "**Duration**") && Has(md, "0:01.000"), "its length");
        Check(Has(md, "**Sample rate**") && Has(md, "8 kHz"), "its sample rate");
        Check(Has(md, "**Channels**") && Has(md, "Mono"), "its channels");
        Check(Has(md, "**Bit depth**") && Has(md, "16 bits"), "its bit depth");
        Check(Has(md, "Tags") && Has(md, "**Title**") && Has(md, "**Artist**") && Has(md, "Maker"),
              "a Tags section with title and artist");
        auto* info = dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById("MV_InfoLabel"));
        Check(info && Has(info->GetText(), "Maker - Title") && Has(info->GetText(), "0:01"),
              "the info bar names who and what, and the length");
        md = DetailsOf(*viewer, dir / "bare.wav");
        Check(Has(md, "**Sample rate**") && !Has(md, "Tags"), "no tags: no Tags section");
        viewer->StopPlayback();
    }

    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << (g_failures == 0 ? "All checks passed\n" : "Some checks FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
