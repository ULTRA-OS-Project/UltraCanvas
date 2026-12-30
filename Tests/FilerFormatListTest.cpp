// Tests/FilerFormatListTest.cpp
// The list of files behind Display > Thumbnails and Display > Detail view:
// UltraCanvasFilerWidget::GetPreviewableFormats().
//
// The rule this guards: every format the FileLoader inventory reports for
// this build must be in that list, filed under the preview kind its media
// category belongs to. A format the file manager can open but cannot list is
// a format whose thumbnail nobody can switch on - which is how audio files
// were missing from both lists.
// It is also a page of switches, opened with a click: it names the audio
// formats without asking the system which of them it decodes, because on Linux
// that starts GStreamer - seconds, the first time on a computer.
// Version: 1.4.0 - making the list does not start GStreamer
// Version: 1.3.1 - layered images are filed as bitmaps
// Version: 1.3.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasSupportedFormats.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
#endif
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

// The preview kinds a media category may legitimately land in. Most map one
// to one; Documents split three ways because PDF renders a page, plain text
// previews as text and the rest as a document page.
std::set<FilerPreviewType> KindsFor(MediaFormatCategory category) {
    switch (category) {
        case MediaFormatCategory::Bitmap:  return {FilerPreviewType::Bitmaps};
        case MediaFormatCategory::Vector:  return {FilerPreviewType::VectorGraphics};
        case MediaFormatCategory::Model3D: return {FilerPreviewType::Models3D};
        case MediaFormatCategory::Document:
            return {FilerPreviewType::PDF, FilerPreviewType::Text,
                    FilerPreviewType::Docs};
        case MediaFormatCategory::Spreadsheet:
            return {FilerPreviewType::Spreadsheets};
        case MediaFormatCategory::Audio:   return {FilerPreviewType::Audio};
        case MediaFormatCategory::Video:   return {FilerPreviewType::Videos};
        case MediaFormatCategory::Font:    return {FilerPreviewType::Fonts};
        case MediaFormatCategory::LayeredImage: return {FilerPreviewType::Bitmaps};
    }
    return {};
}

std::string KindNames(const std::set<FilerPreviewType>& kinds) {
    std::string out;
    for (FilerPreviewType k : kinds) {
        if (!out.empty()) out += " / ";
        out += UltraCanvasFilerWidget::PreviewTypeLabel(k);
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    // The inventory probes libvips per format, so the image subsystem has to
    // be up before it is asked anything.
    UCImage::InitializeImageSubsysterm(argv[0]);

    const std::vector<FilerFormatInfo> list =
            UltraCanvasFilerWidget::GetPreviewableFormats();
    std::map<std::string, FilerFormatInfo> byExtension;
    for (const FilerFormatInfo& f : list) byExtension.emplace(f.extension, f);

    // Before anything below asks the whole inventory, which does start it.
#if defined(__linux__) && !defined(__ANDROID__)
    // The core links GStreamer, this test does not: null in a build without it.
    using IsInitialized = int (*)();
    const auto started = reinterpret_cast<IsInitialized>(dlsym(RTLD_DEFAULT, "gst_is_initialized"));
    std::cout << "\n=== Making the list ===\n";
    Check(!started || !started(), "does not start GStreamer");
#endif
#ifdef ULTRACANVAS_ENABLE_AUDIO
    // Played on this computer or not: the switch is there.
    for (const char* ext : {"mp3", "wav", "flac", "ogg", "oga", "opus", "m4a", "m4b",
                            "aac", "wma", "mka", "aiff", "aif", "aifc"}) {
        auto it = byExtension.find(ext);
        Check(it != byExtension.end() && it->second.kind == FilerPreviewType::Audio &&
                      !it->second.label.empty(),
              std::string(ext) + " is listed as audio, by name");
    }
#endif

    std::cout << "\n=== The list holds every FileLoader format, per file type ===\n";
    size_t checked = 0;
    for (const MediaFormatInfo& f : UltraCanvasFileLoader::GetSupportedFormats()) {
        std::vector<std::string> extensions = {f.extension};
        extensions.insert(extensions.end(), f.aliases.begin(), f.aliases.end());
        for (const std::string& ext : extensions) {
            if (ext.empty()) continue;
            ++checked;
            auto it = byExtension.find(ext);
            const std::string category =
                    UltraCanvasSupportedFormats::GetCategoryName(f.category);
            const bool present = it != byExtension.end();
            Check(present, ext + " (" + category + ") is in the list");
            if (!present) continue;
            const std::set<FilerPreviewType> allowed = KindsFor(f.category);
            Check(allowed.count(it->second.kind) != 0,
                  ext + " is filed under \"" +
                          UltraCanvasFilerWidget::PreviewTypeLabel(it->second.kind) +
                          "\", one of " + KindNames(allowed));
            Check(!it->second.label.empty(), ext + " carries a readable name");
        }
    }
    Check(checked > 0, "the FileLoader reports formats at all");

    // The kinds have to cover every media category, or a format of an
    // uncovered one could not be filed anywhere.
    std::cout << "\n=== Every media category has a preview kind ===\n";
    for (MediaFormatCategory c : {MediaFormatCategory::Bitmap,
                                  MediaFormatCategory::Vector,
                                  MediaFormatCategory::Model3D,
                                  MediaFormatCategory::Document,
                                  MediaFormatCategory::Spreadsheet,
                                  MediaFormatCategory::Audio,
                                  MediaFormatCategory::Video,
                                  MediaFormatCategory::LayeredImage}) {
        Check(!KindsFor(c).empty(),
              std::string(UltraCanvasSupportedFormats::GetCategoryName(c)) +
                      " maps to a preview kind");
    }
    std::cout << "\n=== The list itself ===\n";
    Check(!list.empty(), "the list is not empty");
    std::set<std::string> seen;
    bool unique = true, sorted = true;
    uint32_t previousKind = 0;
    std::string previousExtension;
    for (const FilerFormatInfo& f : list) {
        if (!seen.insert(f.extension).second) unique = false;
        if (f.kind == FilerPreviewType::NonePreview) sorted = false;
        const uint32_t kind = static_cast<uint32_t>(f.kind);
        // Grouped by kind in enum order, extensions sorted inside a group.
        if (kind < previousKind) sorted = false;
        if (kind == previousKind && f.extension < previousExtension) sorted = false;
        previousKind = kind;
        previousExtension = f.extension;
    }
    Check(unique, "each extension appears once");
    Check(sorted, "the list is grouped by kind and sorted inside each group");

    // Audio is the kind with no thumbnail producer: its rows must say so
    // rather than offering a switch that changes nothing.
    std::cout << "\n=== What the rows claim about this build ===\n";
    for (const FilerFormatInfo& f : list) {
        if (f.kind != FilerPreviewType::Audio) continue;
        Check(!f.thumbnailSupported,
              f.extension + ": no thumbnail producer is advertised");
    }
    // Every spreadsheet format has a reader for its preview page - .xls too
    // since the legacy workbook reader (UltraCanvasSpreadsheetXls.h).
    for (const char* ext : {"xls", "xlsx", "ods"}) {
        auto it = byExtension.find(ext);
        Check(it != byExtension.end(), std::string(ext) + ": listed");
        if (it != byExtension.end()) {
            Check(it->second.kind == FilerPreviewType::Spreadsheets,
                  std::string(ext) + ": filed under Spreadsheets");
            Check(it->second.thumbnailSupported,
                  std::string(ext) + ": a page preview is advertised");
        }
    }
    // An e-book's text is not read either, but its cover is: the EPUB and
    // MOBI engines are built into every build, so the switch always does
    // something.
    for (const char* ext : {"epub", "mobi", "prc", "azw", "azw3"}) {
        auto it = byExtension.find(ext);
        Check(it != byExtension.end(), std::string(ext) + ": listed");
        if (it != byExtension.end()) {
            Check(it->second.kind == FilerPreviewType::Docs,
                  std::string(ext) + ": filed under Docs");
            Check(it->second.thumbnailSupported,
                  std::string(ext) + ": a thumbnail (the cover) is advertised");
        }
    }
    for (const char* ext : {"txt", "md", "csv", "html"}) {
        auto it = byExtension.find(ext);
        if (it == byExtension.end()) continue;
        Check(it->second.thumbnailSupported,
              std::string(ext) + ": a page preview is advertised");
    }

    std::cout << "\n"
              << (g_failures == 0 ? "All checks passed\n"
                                  : std::to_string(g_failures) + " check(s) FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
