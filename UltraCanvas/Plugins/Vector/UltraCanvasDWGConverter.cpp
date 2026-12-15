// UltraCanvas/Plugins/Vector/UltraCanvasDWGConverter.cpp
// DWG (AutoCAD Drawing) converter - see UltraCanvasCADConverters.h.
//
// Reading is native: UltraCanvasDWGDecoder.cpp decodes the R13-R2018
// drawing database (bit-coded objects, compressed R2004+ pages, Reed-
// Solomon R2007 pages) and renders it as tagged DXF, which the DXF reader
// turns into the document - so a .dwg previews and opens without any
// external program. GNU LibreDWG's dwg2dxf, when installed, is only tried
// for drawings older than the decoder reads (pre-R13); a damaged file goes
// to it only when ULTRACANVAS_DWG2DXF names it.
//
// A drawing is not always named .dwg: AutoCAD writes the same database to
// .dwt (template), .dws (drawing standards) and .sv$ (automatic save), and
// copies it verbatim to .bak. IsDrawingExtension() names the first three
// alongside .dwg for callers that dispatch on the suffix;
// IsAmbiguousDrawingExtension() marks .bak, whose suffix half the world
// uses, as one to confirm with ValidateFile() before claiming it.
//
// Writing still delegates to LibreDWG's dxf2dwg (ULTRACANVAS_DXF2DWG names
// the executable, otherwise PATH): DWG is a proprietary format with no
// public specification and the framework is MIT-licensed, so the GPL
// implementation stays an optional external process. Without the tool the
// export warns with that guidance and fails cleanly; the DXF the export is
// built on is AutoCAD's own exchange format and opens everywhere DWG does.
// Version: 1.4.0 - the LibreDWG converters are started without a shell, on files in a
//          directory of the call's own (was /tmp/uc_dwg_<number>); found on PATH by
//          looking, not through "command -v"; a damaged drawing is handed to dwg2dxf
//          only when ULTRACANVAS_DWG2DXF names it
// Version: 1.3.1 - ULTRACANVAS_DXF2DWG / ULTRACANVAS_DWG2DXF read as UTF-8 and checked as paths
// Version: 1.3.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasCADConverters.h"
#include "UltraCanvasDWGDecoder.h"
#include "DataFormats/UltraCanvasVectorStorage.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <system_error>
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"   // RunProcessCaptured: a program and its arguments, no shell
#if !defined(_WIN32) && !defined(_WIN64)
#include <stdlib.h>   // mkdtemp
#include <unistd.h>   // mkdtemp on macOS
#endif

namespace UltraCanvas {
namespace VectorConverter {

FormatCapabilities DWGConverter::GetCapabilities() const {
    // The content is the DXF writer's; capabilities are identical.
    return DXFConverter().GetCapabilities();
}

// The converter named by the variable, when it exists: read as UTF-8
// (GetEnvUtf8) and checked as a path (PathFromUtf8), since on Windows the
// narrow getenv and a narrow ifstream both go through the ANSI code page.
static std::string ConverterFromEnv(const char* variable) {
    const std::string env = UltraCanvas::GetEnvUtf8(variable);
    std::error_code ec;
    if (!env.empty() && std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(env), ec)) return env;
    return {};
}

// `program` as the system would find it on PATH, or "". Looked up here, in
// the directories PATH names, rather than by asking a shell ("command -v"):
// the answer is a file that exists, on every platform, and no shell runs.
static std::string ConverterOnPath(const std::string& program) {
#if defined(_WIN32) || defined(_WIN64)
    const char separator = ';';
    const std::string name = program + ".exe";
#else
    const char separator = ':';
    const std::string& name = program;
#endif
    const std::string path = UltraCanvas::GetEnvUtf8("PATH");
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find(separator, start);
        if (end == std::string::npos) end = path.size();
        // An empty entry means the current directory, which is not somewhere
        // to pick a converter up from.
        if (end > start) {
            const std::filesystem::path candidate =
                    UltraCanvas::PathFromUtf8(path.substr(start, end - start)) / UltraCanvas::PathFromUtf8(name);
            std::error_code ec;
            if (candidate.is_absolute() && std::filesystem::is_regular_file(candidate, ec)) {
                return UltraCanvas::PathToUtf8(candidate);
            }
        }
        start = end + 1;
    }
    return {};
}

std::string DWGConverter::FindDxf2Dwg() {
    if (std::string env = ConverterFromEnv("ULTRACANVAS_DXF2DWG"); !env.empty()) return env;
    return ConverterOnPath("dxf2dwg");
}

std::string DWGConverter::FindDwg2Dxf() {
    if (std::string env = ConverterFromEnv("ULTRACANVAS_DWG2DXF"); !env.empty()) return env;
    return ConverterOnPath("dwg2dxf");
}

// A directory of this call's own for the two files a converter works on,
// removed with everything in it when the call is over. The files used to be
// /tmp/uc_dwg_<number>.dwg and .dxf, the number an address mixed with a
// size: a name another user of the machine can predict and plant first - as
// a link, so that the drawing is written over a file of the victim's, or as
// the "converted" drawing that is then read back. mkdtemp makes a directory
// with an unguessable name that only this user can enter; on Windows the
// temporary directory is already the user's own.
namespace {
class ConverterWorkDir {
public:
    ConverterWorkDir() {
        std::error_code ec;
        const std::filesystem::path root = std::filesystem::temp_directory_path(ec);
        if (ec) return;
#if defined(_WIN32) || defined(_WIN64)
        std::random_device random;
        for (int attempt = 0; attempt < 16 && dir.empty(); ++attempt) {
            const std::filesystem::path candidate = root / UltraCanvas::PathFromUtf8(
                    "uc-dwg-" + std::to_string(random()) + "-" + std::to_string(random()));
            // False, without an error, when the name is taken: never reuse one.
            if (std::filesystem::create_directory(candidate, ec) && !ec) dir = candidate;
        }
#else
        std::string pattern = UltraCanvas::PathToUtf8(root / "uc-dwg-XXXXXX");
        if (mkdtemp(pattern.data())) dir = UltraCanvas::PathFromUtf8(pattern);
#endif
    }
    ~ConverterWorkDir() {
        std::error_code ec;
        if (!dir.empty()) std::filesystem::remove_all(dir, ec);
    }
    ConverterWorkDir(const ConverterWorkDir&) = delete;
    ConverterWorkDir& operator=(const ConverterWorkDir&) = delete;

    bool Ok() const { return !dir.empty(); }
    std::filesystem::path File(const char* name) const { return dir / name; }

private:
    std::filesystem::path dir;
};

bool WriteWholeFile(const std::filesystem::path& path, const std::string& data) {
    std::ofstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

std::string ReadWholeFile(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// Runs a LibreDWG converter on `input` and returns what it wrote, "" when it
// failed. The program is started directly with its arguments as a list
// (RunProcessCaptured) - the command used to be pasted together and given to
// a shell, where a converter path with a space in it, as under "Program
// Files", was split in two, and anything else in that string was syntax.
std::string RunConverter(const std::string& tool, const std::string& input,
                         const char* inputName, const char* outputName) {
    ConverterWorkDir work;
    if (!work.Ok()) return {};
    const std::filesystem::path inputPath = work.File(inputName);
    const std::filesystem::path outputPath = work.File(outputName);
    if (!WriteWholeFile(inputPath, input)) return {};
    const ProcessOutput run = RunProcessCaptured(
            {tool, "-y", "-o", UltraCanvas::PathToUtf8(outputPath), UltraCanvas::PathToUtf8(inputPath)}, {});
    if (!run.Succeeded()) return {};
    return ReadWholeFile(outputPath);
}
}   // namespace

std::string DWGConverter::DecodeToDxf(const std::string& data,
                                      const ConversionOptions& options) {
    DWGDecodeResult res = DecodeDWG(data, options.WarningCallback);
    if (!res.ok) {
        if (options.WarningCallback) {
            options.WarningCallback("DWG import: " + res.error);
        }
        return {};
    }
    return res.dxf;
}

std::shared_ptr<VectorStorage::VectorDocument> DWGConverter::ImportFromString(
        const std::string& data, const ConversionOptions& options) {
    if (!ValidateData(data)) {
        if (options.WarningCallback) {
            options.WarningCallback("Not a DWG file (missing AC10xx magic)");
        }
        return nullptr;
    }

    // Native decoder first.
    const bool decodedHere = DWGDecoderSupportsVersion(data);
    if (decodedHere) {
        std::string dxf = DecodeToDxf(data, options);
        if (!dxf.empty()) {
            auto doc = DXFConverter().ImportFromString(dxf, options);
            if (doc) return doc;
        }
    } else if (options.WarningCallback) {
        options.WarningCallback("DWG import: " + data.substr(0, 6) +
                                " (pre-R13) drawings are not decoded natively");
    }

    // Fallback: LibreDWG's dwg2dxf. A drawing older than the decoder reads
    // goes to whichever dwg2dxf is installed. One the decoder does read and
    // has just refused is a damaged file - the kind somebody builds on
    // purpose - and a parser written in C is not where to send it because a
    // program of that name happens to be on PATH: that takes
    // ULTRACANVAS_DWG2DXF, which is somebody saying so.
    std::string tool = decodedHere ? ConverterFromEnv("ULTRACANVAS_DWG2DXF") : FindDwg2Dxf();
    if (tool.empty()) {
        if (options.WarningCallback) {
            options.WarningCallback(decodedHere
                    ? "DWG import failed: the drawing is damaged. Setting "
                      "ULTRACANVAS_DWG2DXF to LibreDWG's dwg2dxf has that "
                      "program try it instead"
                    : "DWG import failed; LibreDWG's dwg2dxf (ULTRACANVAS_DWG2DXF "
                      "or PATH) would be tried as a fallback when installed");
        }
        return nullptr;
    }

    const std::string dxfData = RunConverter(tool, data, "drawing.dwg", "drawing.dxf");
    if (dxfData.empty()) {
        if (options.WarningCallback) {
            options.WarningCallback("dwg2dxf failed to convert the drawing");
        }
        return nullptr;
    }
    return DXFConverter().ImportFromString(dxfData, options);
}

std::string DWGConverter::ExportToString(
        const VectorStorage::VectorDocument& document,
        const ConversionOptions& options) {
    std::string tool = FindDxf2Dwg();
    if (tool.empty()) {
        if (options.WarningCallback) {
            options.WarningCallback(
                    "DWG export needs LibreDWG's dxf2dwg tool (set "
                    "ULTRACANVAS_DXF2DWG or put dxf2dwg on PATH); DWG is a "
                    "proprietary format with no public specification. "
                    "Export DXF instead - AutoCAD's own exchange format.");
        }
        return {};
    }

    DXFConverter dxf;
    std::string dxfData = dxf.ExportToString(document, options);
    if (dxfData.empty()) return {};

    const std::string result = RunConverter(tool, dxfData, "drawing.dxf", "drawing.dwg");
    if (result.empty() || !ValidateData(result)) {
        if (options.WarningCallback) {
            options.WarningCallback("dxf2dwg failed to convert the drawing");
        }
        return {};
    }
    return result;
}

bool DWGConverter::ValidateFile(const std::string& filename) const {
    std::ifstream file(UltraCanvas::PathFromUtf8(filename), std::ios::binary);
    if (!file.is_open()) return false;
    std::string head(6, '\0');
    file.read(head.data(), static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<size_t>(file.gcount()));
    return ValidateData(head);
}

bool DWGConverter::ValidateData(const std::string& data) const {
    // Every DWG starts with its version string: "AC10xx" / "AC1015" etc.
    return data.size() >= 6 && data.compare(0, 4, "AC10") == 0 &&
           std::isdigit(static_cast<unsigned char>(data[4])) &&
           std::isdigit(static_cast<unsigned char>(data[5]));
}

namespace {

// The lowercase tail after the last dot of an extension or a path, without
// the dot. "Plan.DWT" and ".dwt" and "dwt" all give "dwt"; a name with no
// dot is taken to be the extension itself.
std::string LowerExtensionOf(const std::string& extensionOrPath) {
    size_t dot = extensionOrPath.find_last_of('.');
    std::string ext = dot == std::string::npos ? extensionOrPath
                                               : extensionOrPath.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

}   // namespace

bool DWGConverter::IsDrawingExtension(const std::string& extensionOrPath) {
    // A drawing, a template, a standards file and an automatic save are one
    // format under four names - AutoCAD writes the same drawing database to
    // all of them, so what opens a .dwg opens these unchanged.
    const std::string ext = LowerExtensionOf(extensionOrPath);
    return ext == "dwg" || ext == "dwt" || ext == "dws" || ext == "sv$";
}

bool DWGConverter::IsAmbiguousDrawingExtension(const std::string& extensionOrPath) {
    return LowerExtensionOf(extensionOrPath) == "bak";
}

} // namespace VectorConverter
} // namespace UltraCanvas
