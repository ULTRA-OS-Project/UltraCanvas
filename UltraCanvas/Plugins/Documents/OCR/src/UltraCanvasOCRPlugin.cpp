// UltraCanvasOCRPlugin.cpp
// OCR plugin facade: engine selection, image bridging, and exporters.
// Version: 0.2.2 - RecognizeFile reads the picture upright by its EXIF orientation, as the file
//                  loader reads pictures (UltraCanvasFileLoader::OrientDecodedImage)
// Version: 0.2.1 - RecognizeFile decodes with libvips (every type the image pipeline reads,
//                  UTF-8 names), Leptonica only as the fallback
// Version: 0.2.0 - RecognizeRaw, RegisterOCRTextRecognition
// Version: 0.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasOCRPlugin.h"

#ifdef ULTRACANVAS_OCR_SUPPORT

//#include "PixelFX/PixelFX.h"

#include "UltraCanvasFileLoader.h"

#include <algorithm>
#include <cstring>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>
#include <utility>

#ifdef ULTRACANVAS_OCR_TESSERACT_SUPPORT
#include "TesseractOCREngine.h"
#endif

namespace UltraCanvas {

// ===== ENGINE FACTORY =====
namespace {

std::unique_ptr<IOCREngine> MakeEngine(OCREngineKind kind) {
    switch (kind) {
#ifdef ULTRACANVAS_OCR_TESSERACT_SUPPORT
        case OCREngineKind::Tesseract:
        case OCREngineKind::Auto:
            return std::make_unique<TesseractOCREngine>();
#endif
        default:
            return nullptr;
    }
}

// Convert a VImage to a tightly-packed 8-bit raster Tesseract can consume.
// Returns false on conversion failure.
bool ImageToRaw(const vips::VImage& src,
                std::vector<uint8_t>& out,
                int& outW, int& outH, int& outBpp, int& outStride) {
    try {
        // Force RGB / 8-bit; Tesseract handles greyscale internally.
        vips::VImage img = src;
        // Alpha onto white - flatten()'s own background is black, which
        // left a transparent screenshot's dark text on black.
        if (img.has_alpha()) {
            const double white = img.interpretation() == VIPS_INTERPRETATION_RGB16 ||
                                 img.interpretation() == VIPS_INTERPRETATION_GREY16 ? 65535.0 : 255.0;
            img = img.flatten(vips::VImage::option()->set(
                    "background", std::vector<double>(static_cast<size_t>(img.bands() - 1), white)));
        }
        // 16-bit is scaled to 8, not clipped (a cast would clip).
        if (img.bands() != 1) img = img.colourspace(VIPS_INTERPRETATION_sRGB);
        else if (img.interpretation() == VIPS_INTERPRETATION_GREY16) img = img.colourspace(VIPS_INTERPRETATION_B_W);
        if (img.format() != VIPS_FORMAT_UCHAR) img = img.cast(VIPS_FORMAT_UCHAR);

        outW = img.width();
        outH = img.height();
        outBpp = img.bands(); // 1 or 3
        outStride = outW * outBpp;

        size_t bytes = 0;
        void* mem = img.write_to_memory(&bytes);
        if (!mem || bytes < static_cast<size_t>(outStride) * outH) {
            if (mem) g_free(mem);
            return false;
        }
        out.assign(static_cast<uint8_t*>(mem),
                   static_cast<uint8_t*>(mem) + bytes);
        g_free(mem);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void XmlEscape(std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '&':  out += "&amp;";  break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out += c;        break;
        }
    }
    s.swap(out);
}

} // namespace

// ===== FACADE =====
UltraCanvasOCR::UltraCanvasOCR(const OCRConfig& cfg) : config(cfg) {
    Rebuild();
}

UltraCanvasOCR::~UltraCanvasOCR() = default;
UltraCanvasOCR::UltraCanvasOCR(UltraCanvasOCR&&) noexcept = default;
UltraCanvasOCR& UltraCanvasOCR::operator=(UltraCanvasOCR&&) noexcept = default;

void UltraCanvasOCR::Rebuild() {
    engine = MakeEngine(config.engine);
    if (engine) engine->Initialize(config);
}

void UltraCanvasOCR::SetConfig(const OCRConfig& cfg) {
    config = cfg;
    Rebuild();
}

const OCRConfig& UltraCanvasOCR::Config() const { return config; }

OCREngineKind UltraCanvasOCR::EngineInUse() const {
    return engine ? engine->Kind() : OCREngineKind::Auto;
}

OCRResult UltraCanvasOCR::RecognizeFile(const std::string& path) {
    if (!engine) { OCRResult r; r.error = "No OCR engine available"; return r; }
    // libvips first: every picture type the image pipeline reads (WebP,
    // HEIC, AVIF, JPEG XL ... which Leptonica does not), and its file names
    // are UTF-8 on every platform. The engine's own reader is the fallback.
    try {
        // Upright, as the file loader reads pictures: a phone photo stored on
        // its side is read the way its text runs. Opened sequentially, so a
        // picture to be turned is decoded into memory first.
        const vips::VImage image = UltraCanvasFileLoader::OrientDecodedImage(
                vips::VImage::new_from_file(path.c_str(),
                                            vips::VImage::option()->set("access", VIPS_ACCESS_SEQUENTIAL)),
                true);
        std::vector<uint8_t> raw;
        int w = 0, h = 0, bpp = 0, stride = 0;
        if (ImageToRaw(image, raw, w, h, bpp, stride))
            return engine->RecognizeRaw(raw.data(), w, h, bpp, stride);
    } catch (const std::exception&) {
        // not a picture libvips reads: the engine's reader may
    }
    return engine->RecognizeFile(path);
}

OCRResult UltraCanvasOCR::RecognizeBuffer(const void* data, size_t bytes,
                                          const std::string& formatHint) {
    if (!engine) { OCRResult r; r.error = "No OCR engine available"; return r; }
    return engine->RecognizeBuffer(data, bytes, formatHint);
}

OCRResult UltraCanvasOCR::RecognizeImage(const vips::VImage& img) {
    if (!engine) { OCRResult r; r.error = "No OCR engine available"; return r; }
    std::vector<uint8_t> raw;
    int w = 0, h = 0, bpp = 0, stride = 0;
    if (!ImageToRaw(img, raw, w, h, bpp, stride)) {
        OCRResult r; r.error = "Failed to convert VImage to raw raster";
        return r;
    }
    return engine->RecognizeRaw(raw.data(), w, h, bpp, stride);
}

OCRResult UltraCanvasOCR::RecognizeRaw(const uint8_t* pixels, int width, int height,
                                       int bytesPerPixel, int bytesPerLine) {
    if (!engine) { OCRResult r; r.error = "No OCR engine available"; return r; }
    if (!pixels || width <= 0 || height <= 0) { OCRResult r; r.error = "Empty image"; return r; }
    return engine->RecognizeRaw(pixels, width, height, bytesPerPixel, bytesPerLine);
}

std::future<OCRResult> UltraCanvasOCR::RecognizeFileAsync(const std::string& path) {
    // Engines are not yet cancellation-aware (Phase 2). The stop_token is
    // accepted now so callers can be written against the final shape.
    return std::async(std::launch::async,
                      [this, path]() { return RecognizeFile(path); });
}

std::future<OCRResult> UltraCanvasOCR::RecognizeImageAsync(const vips::VImage& img) {
    return std::async(std::launch::async,
                      [this, img]() { return RecognizeImage(img); });
}

std::vector<OCREngineKind> UltraCanvasOCR::AvailableEngines() {
    std::vector<OCREngineKind> out;
#ifdef ULTRACANVAS_OCR_TESSERACT_SUPPORT
    out.push_back(OCREngineKind::Tesseract);
#endif
    return out;
}

std::string UltraCanvasOCR::DefaultModelsDir() {
    // Resolved against the bundled media/ocr/ directory by the host app.
    return "media/ocr";
}

const char* UltraCanvasOCR::EngineKindName(OCREngineKind k) {
    switch (k) {
        case OCREngineKind::Auto:         return "Auto";
        case OCREngineKind::Tesseract:    return "Tesseract";
        case OCREngineKind::ONNX:         return "ONNX";
        case OCREngineKind::AppleVision:  return "AppleVision";
        case OCREngineKind::WindowsMedia: return "WindowsMedia";
    }
    return "Unknown";
}

// ===== EXPORTERS =====
std::string OCRResultToPlainText(const OCRResult& result) {
    if (!result.plainText.empty()) return result.plainText;
    std::string out;
    for (const auto& line : result.lines) {
        out += line.text;
        out += '\n';
    }
    return out;
}

std::string OCRResultToHOCR(const OCRResult& result, const Size2Di& imageSize,
                            const std::string& sourceName) {
    std::ostringstream out;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.0 Transitional//EN\""
        << " \"http://www.w3.org/TR/xhtml1/DTD/xhtml1-transitional.dtd\">\n"
        << "<html xmlns=\"http://www.w3.org/1999/xhtml\" xml:lang=\"en\">\n"
        << " <head>\n"
        << "  <meta http-equiv=\"Content-Type\" content=\"text/html;charset=utf-8\"/>\n"
        << "  <meta name=\"ocr-system\" content=\"UltraCanvasOCR\"/>\n"
        << "  <meta name=\"ocr-capabilities\""
        << " content=\"ocr_page ocr_carea ocr_par ocr_line ocrx_word\"/>\n"
        << " </head>\n <body>\n";

    std::string src = sourceName; XmlEscape(src);
    out << "  <div class=\"ocr_page\" id=\"page_1\""
        << " title=\"image &quot;" << src << "&quot;; bbox 0 0 "
        << imageSize.width << ' ' << imageSize.height << "; ppageno 0\">\n";

    int lineId = 0, wordId = 0;
    for (const auto& line : result.lines) {
        out << "   <span class=\"ocr_line\" id=\"line_" << (++lineId) << "\""
            << " title=\"bbox " << line.box.x << ' ' << line.box.y << ' '
            << (line.box.x + line.box.width) << ' '
            << (line.box.y + line.box.height) << "\">";
        for (int idx : line.wordIndices) {
            if (idx < 0 || idx >= (int)result.words.size()) continue;
            const auto& w = result.words[idx];
            std::string t = w.text; XmlEscape(t);
            out << "<span class=\"ocrx_word\" id=\"word_" << (++wordId) << "\""
                << " title=\"bbox " << w.box.x << ' ' << w.box.y << ' '
                << (w.box.x + w.box.width) << ' ' << (w.box.y + w.box.height)
                << "; x_wconf " << (int)(w.confidence * 100.0f) << "\">"
                << t << "</span> ";
        }
        out << "</span>\n";
    }
    out << "  </div>\n </body>\n</html>\n";
    return out.str();
}

std::string OCRResultToALTO(const OCRResult& result, const Size2Di& imageSize,
                            const std::string& sourceName) {
    std::ostringstream out;
    std::string src = sourceName; XmlEscape(src);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<alto xmlns=\"http://www.loc.gov/standards/alto/ns-v4#\">\n"
        << " <Description>\n"
        << "  <MeasurementUnit>pixel</MeasurementUnit>\n"
        << "  <sourceImageInformation><fileName>" << src
        << "</fileName></sourceImageInformation>\n"
        << " </Description>\n"
        << " <Layout>\n"
        << "  <Page ID=\"page1\" PHYSICAL_IMG_NR=\"1\""
        << " WIDTH=\""  << imageSize.width  << "\""
        << " HEIGHT=\"" << imageSize.height << "\">\n"
        << "   <PrintSpace HPOS=\"0\" VPOS=\"0\""
        << " WIDTH=\""  << imageSize.width  << "\""
        << " HEIGHT=\"" << imageSize.height << "\">\n";

    int lineId = 0, wordId = 0;
    for (const auto& line : result.lines) {
        ++lineId;
        out << "    <TextLine ID=\"line_" << lineId << "\""
            << " HPOS=\""   << line.box.x      << "\""
            << " VPOS=\""   << line.box.y      << "\""
            << " WIDTH=\""  << line.box.width  << "\""
            << " HEIGHT=\"" << line.box.height << "\">\n";
        for (int idx : line.wordIndices) {
            if (idx < 0 || idx >= (int)result.words.size()) continue;
            const auto& w = result.words[idx];
            std::string t = w.text; XmlEscape(t);
            ++wordId;
            out << "     <String ID=\"word_" << wordId << "\""
                << " CONTENT=\""  << t << "\""
                << " HPOS=\""     << w.box.x      << "\""
                << " VPOS=\""     << w.box.y      << "\""
                << " WIDTH=\""    << w.box.width  << "\""
                << " HEIGHT=\""   << w.box.height << "\""
                << " WC=\""       << std::fixed << std::setprecision(2)
                                  << w.confidence << "\"/>\n";
        }
        out << "    </TextLine>\n";
    }

    out << "   </PrintSpace>\n  </Page>\n </Layout>\n</alto>\n";
    return out.str();
}

// ===== FILE LOADER HOOK =====
namespace {

// The languages the recognizer reads: those asked for, else every language
// installed (not the helper models: osd, equ), else English.
std::vector<std::string> RecognitionLanguages(const std::vector<std::string>& asked) {
    if (!asked.empty()) return asked;
    std::vector<std::string> languages;
    for (const std::string& code : UltraCanvasOCR::InstalledLanguages()) {
        if (code == "osd" || code == "equ") continue;
        const OCRLanguageInfo* info = UltraCanvasOCR::FindLanguage(code);
        if (info && info->isScript) continue;
        languages.push_back(code);
    }
    // English first: Tesseract finds the data folder by the first language.
    const auto english = std::find(languages.begin(), languages.end(), "eng");
    if (english != languages.end()) std::rotate(languages.begin(), english, english + 1);
    if (languages.empty()) languages.push_back("eng");
    return languages;
}

} // namespace

void RegisterOCRTextRecognition(const std::vector<std::string>& languages) {
    struct Shared {
        std::mutex mutex;
        std::vector<std::string> languages;
        std::unique_ptr<UltraCanvasOCR> ocr;
    };
    auto shared = std::make_shared<Shared>();
    shared->languages = languages;
    UltraCanvasFileLoader::SetImageTextRecognizer(
            [shared](const UltraCanvasFileLoader::TextRecognitionImage& image, std::string& text,
                     std::string& error) {
        std::lock_guard<std::mutex> lock(shared->mutex);
        auto recognize = [&image](UltraCanvasOCR& ocr) {
            if (image.path.empty())
                return ocr.RecognizeRaw(image.pixels, image.width, image.height, image.bytesPerPixel,
                                        image.bytesPerLine);
            return ocr.RecognizeFile(image.path);
        };
        if (!shared->ocr) {
            OCRConfig config;
            config.languages = RecognitionLanguages(shared->languages);
            shared->ocr = std::make_unique<UltraCanvasOCR>(config);
        }
        OCRResult result = recognize(*shared->ocr);
        // Languages installed in different folders cannot be loaded together:
        // the first one alone, then.
        if (!result.Ok() && shared->ocr->Config().languages.size() > 1 &&
            result.error.rfind("Engine not initialised", 0) == 0) {
            OCRConfig config = shared->ocr->Config();
            config.languages.resize(1);
            shared->ocr = std::make_unique<UltraCanvasOCR>(config);
            result = recognize(*shared->ocr);
        }
        if (!result.Ok()) {
            error = "Text recognition failed: " + result.error;
            return false;
        }
        text = result.plainText;
        return true;
    });
}

} // namespace UltraCanvas

#endif // ULTRACANVAS_OCR_SUPPORT
