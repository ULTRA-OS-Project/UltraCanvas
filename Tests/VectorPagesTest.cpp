// Tests/VectorPagesTest.cpp
// A drawing with pages through UltraCanvasFileLoader - what ArtCreator's page
// manager opens and saves:
//
//   - SaveVectorPages / LoadVectorPages to XAR: three pages of three sizes
//     come back as three pages, each its size, each with its own objects;
//   - the same to PDF where this build reads PDF (MuPDF);
//   - more than one page to a format without pages (SVG) is refused, and a
//     single page is written there;
//   - CanSaveVectorPages / CanLoadVectorPages: XAR and PDF keep pages, a
//     word-processing document opens as pages where PDF is read.
//
// Files given on the command line are opened too and their pages listed
// (a probe for real files; not part of the checks).
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasVectorFormatsPlugin.h"
#include "DataFormats/UltraCanvasVectorStorage.h"

#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

std::shared_ptr<VectorDocument> MakePage(double w, double h, int rects) {
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{w, h};
    doc->ViewBox = Rect2Dd{0, 0, w, h};
    auto layer = doc->AddLayer("Layer 1");
    for (int i = 0; i < rects; ++i) {
        auto rect = std::make_shared<VectorRect>();
        rect->Bounds = Rect2Dd{10.0 + 30.0 * i, 10, 20, 20};
        rect->Style.Fill = Color(200, 40 * i, 0, 255);
        layer->AddChild(rect);
    }
    return doc;
}

size_t CountShapes(const VectorDocument& doc) {
    size_t n = 0;
    std::function<void(const std::shared_ptr<VectorElement>&)> walk = [&](const std::shared_ptr<VectorElement>& e) {
        if (!e) return;
        if (auto g = std::dynamic_pointer_cast<VectorGroup>(e)) {
            for (const auto& c : g->Children) walk(c);
            return;
        }
        ++n;
    };
    for (const auto& layer : doc.Layers)
        for (const auto& e : layer->Children) walk(e);
    return n;
}

bool Near(double a, double b) { return std::fabs(a - b) < 1.0; }

void RoundTrip(const fs::path& dir, const std::string& ext) {
    std::cout << "\n-- " << ext << " keeps every page --\n";
    auto a = MakePage(400, 300, 1), b = MakePage(595, 842, 2), c = MakePage(200, 500, 3);
    const std::vector<const VectorDocument*> pages = {a.get(), b.get(), c.get()};
    const std::string path = PathToUtf8(dir / ("pages." + ext));
    std::string error;
    Check(UltraCanvasFileLoader::CanSaveVectorPages(ext), "CanSaveVectorPages(" + ext + ")");
    Check(UltraCanvasFileLoader::SaveVectorPages(pages, path, error), "three pages saved" + (error.empty() ? "" : ": " + error));
    auto back = UltraCanvasFileLoader::LoadVectorPages(path, error);
    Check(back.size() == 3, "three pages read back (" + std::to_string(back.size()) + ")" + (error.empty() ? "" : ": " + error));
    if (back.size() != 3) return;
    const double sizes[3][2] = {{400, 300}, {595, 842}, {200, 500}};
    for (int i = 0; i < 3; ++i) {
        const auto& d = *back[i];
        Check(Near(d.Size.width, sizes[i][0]) && Near(d.Size.height, sizes[i][1]),
              "page " + std::to_string(i + 1) + " is " + std::to_string(static_cast<int>(d.Size.width)) + " x " +
              std::to_string(static_cast<int>(d.Size.height)));
        Check(CountShapes(d) == static_cast<size_t>(i + 1),
              "page " + std::to_string(i + 1) + " holds its own " + std::to_string(i + 1) + " object(s) (" +
              std::to_string(CountShapes(d)) + ")");
    }
}

void Probe(const std::string& file) {
    std::string error;
    std::vector<std::string> notes;
    auto pages = UltraCanvasFileLoader::LoadVectorPages(file, error, &notes);
    std::cout << "\n-- probe " << file << ": " << pages.size() << " page(s)" << (error.empty() ? "" : " - " + error) << "\n";
    for (size_t i = 0; i < pages.size(); ++i)
        std::cout << "   page " << i + 1 << ": " << pages[i]->Size.width << " x " << pages[i]->Size.height
                  << ", " << pages[i]->Layers.size() << " layer(s), " << CountShapes(*pages[i]) << " object(s)\n";
    for (const auto& n : notes) std::cout << "   note: " << n << "\n";
}

} // namespace

int main(int argc, char** argv) {
    std::cout << "VectorPagesTest" << std::endl;
    UCImage::InitializeImageSubsysterm("VectorPagesTest");
    RegisterVectorFormatsPlugin();

    const fs::path dir = fs::temp_directory_path() / "VectorPagesTest";
    fs::create_directories(dir);

    RoundTrip(dir, "xar");
    if (UltraCanvasFileLoader::CanLoadVectorPages("pdf")) RoundTrip(dir, "pdf");
    else std::cout << "\n-- pdf: skipped, this build does not read PDF\n";

    std::cout << "\n-- a format without pages --\n";
    auto a = MakePage(100, 100, 1), b = MakePage(100, 100, 2);
    std::string error;
    Check(!UltraCanvasFileLoader::CanSaveVectorPages("svg"), "SVG does not keep pages");
    Check(!UltraCanvasFileLoader::SaveVectorPages({a.get(), b.get()}, PathToUtf8(dir / "two.svg"), error) && !error.empty(),
          "two pages to SVG refused: " + error);
    error.clear();
    Check(UltraCanvasFileLoader::SaveVectorPages({a.get()}, PathToUtf8(dir / "one.svg"), error), "one page to SVG written");
    auto one = UltraCanvasFileLoader::LoadVectorPages(PathToUtf8(dir / "one.svg"), error);
    Check(one.size() == 1, "an SVG opens as one page");

#ifdef ULTRACANVAS_PDF_MUPDF
    Check(UltraCanvasFileLoader::CanLoadVectorPages("docx") && UltraCanvasFileLoader::CanLoadVectorPages("odt"),
          "DOCX and ODT open as pages");
#endif

    for (int i = 1; i < argc; ++i) Probe(argv[i]);

    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << "\n" << (g_failures == 0 ? "PASSED" : "FAILED") << " (" << g_failures << " failure(s))\n";
    return g_failures == 0 ? 0 : 1;
}
