// core/UltraCanvasUserFonts.cpp
// The platform-independent half of UltraCanvasUserFonts: the checks on the
// file and its name, the copy into the user's font folder, the font made
// available in this program, and the fallback for platforms with no fonts a
// user installs (Android, iOS, WebAssembly). The backends are
// OS/<Platform>/UltraCanvas*UserFonts.*.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#include "UltraCanvasUserFonts.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

std::string LowerAscii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

// The extensions every platform's font system installs.
bool InstallableExtension(const std::string& fileName) {
    const size_t dot = fileName.rfind('.');
    if (dot == std::string::npos) return false;
    const std::string ext = LowerAscii(fileName.substr(dot + 1));
    return ext == "ttf" || ext == "otf" || ext == "ttc" || ext == "otc";
}

// A name that is one file in one folder on every platform: no folder part,
// no name Windows reserves a character of, not hidden, not "." or "..".
bool ValidFileName(const std::string& name) {
    if (name.empty() || name.size() > 200 || name.front() == '.' || name.back() == '.' ||
        name.back() == ' ') {
        return false;
    }
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7f) return false;
        switch (c) {
            case '/': case '\\': case ':': case '*': case '?': case '"': case '<': case '>': case '|':
                return false;
            default:
                break;
        }
    }
    return InstallableExtension(name);
}

// The file name from a UTF-8 path, without converting it through a path.
std::string BaseName(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

bool SameBytes(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    const auto sizeA = fs::file_size(a, ec);
    if (ec) return false;
    const auto sizeB = fs::file_size(b, ec);
    if (ec || sizeA != sizeB) return false;
    std::ifstream inA(a, std::ios::binary);
    std::ifstream inB(b, std::ios::binary);
    if (!inA || !inB) return false;
    std::array<char, 64 * 1024> bufA{};
    std::array<char, 64 * 1024> bufB{};
    while (inA && inB) {
        inA.read(bufA.data(), static_cast<std::streamsize>(bufA.size()));
        inB.read(bufB.data(), static_cast<std::streamsize>(bufB.size()));
        const std::streamsize n = inA.gcount();
        if (n != inB.gcount()) return false;
        if (!std::equal(bufA.begin(), bufA.begin() + n, bufB.begin())) return false;
    }
    return inA.eof() && inB.eof();
}

// A name for the copy in progress, in the font folder itself so the final
// rename is one step on one disk. Hidden on Linux and macOS, so a font
// list that happens to scan the folder meanwhile passes it by.
fs::path TemporaryName(const fs::path& folder, const std::string& fileName) {
    static std::atomic<unsigned> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return folder / PathFromUtf8("." + fileName + ".part-" + std::to_string(stamp) + "-" +
                                 std::to_string(counter.fetch_add(1)));
}

// The font folder and the path inside it, both resolved, for the
// "is it in there" test.
bool InsideFolder(const fs::path& folder, const fs::path& candidate) {
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(folder, ec);
    if (ec || base.empty()) return false;
    const fs::path full = fs::weakly_canonical(candidate, ec);
    if (ec || full.empty()) return false;
    const fs::path relative = full.lexically_relative(base);
    if (relative.empty()) return false;
    const fs::path first = *relative.begin();
    return first != ".." && first != ".";
}

std::vector<std::string> FamiliesOf(const FontFileInfo& info) {
    std::vector<std::string> families;
    for (const FontFaceInfo& face : info.faces) {
        if (face.family.empty()) continue;
        if (std::find(families.begin(), families.end(), face.family) == families.end()) {
            families.push_back(face.family);
        }
    }
    return families;
}

void MakeAvailableHere(const std::string& installedPath) {
    UltraCanvasApplicationBase* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    if (!app->RegisterFontFile(installedPath)) {
        debugOutput << "UltraCanvas: InstallUserFontFile: installed, but this program could not "
                       "load " << installedPath << std::endl;
    }
}

} // namespace

bool UserFontInstallAvailable() {
    return UserFontBackend::Available();
}

std::string GetUserFontDirectory() {
    if (!UserFontBackend::Available()) return {};
    return UserFontBackend::Directory();
}

bool InstallUserFontFile(const std::string& sourcePath, const UserFontInstallOptions& options,
                         UserFontInstallResult& result, std::string& error) {
    result = UserFontInstallResult{};
    error.clear();
    if (!UserFontBackend::Available()) {
        error = Tr("Fonts cannot be installed on this computer.");
        return false;
    }
    const std::string folderUtf8 = UserFontBackend::Directory();
    if (folderUtf8.empty()) {
        error = Tr("Fonts cannot be installed on this computer.");
        return false;
    }

    const std::string fileName = options.fileName.empty() ? BaseName(sourcePath) : options.fileName;
    if (!ValidFileName(fileName)) {
        error = TrF("\"{0}\" is not a font file that can be installed.", fileName);
        return false;
    }

    std::error_code ec;
    const fs::path source = PathFromUtf8(sourcePath);
    if (sourcePath.empty() || !fs::is_regular_file(source, ec)) {
        error = TrF("\"{0}\" is not a font file that can be installed.", BaseName(sourcePath));
        return false;
    }

    // What FreeType finds inside, not what the name says: a page of HTML
    // saved as .ttf by a failed download is refused here.
    FontFileInfo info;
    if (!ReadFontFileInfo(sourcePath, info) || info.faces.empty()) {
        error = TrF("\"{0}\" is not a font file that can be installed.", fileName);
        return false;
    }
    if (info.format != FontFileFormat::TrueType && info.format != FontFileFormat::OpenType) {
        error = TrF("\"{0}\" is a {1} font. Only TrueType and OpenType fonts can be installed.",
                    fileName, std::string(FontFormatName(info.format)));
        return false;
    }
    const bool scalable = std::all_of(info.faces.begin(), info.faces.end(),
                                      [](const FontFaceInfo& face) { return face.scalable; });
    if (!scalable) {
        error = TrF("\"{0}\" is not a font file that can be installed.", fileName);
        return false;
    }

    const fs::path folder = PathFromUtf8(folderUtf8);
    fs::create_directories(folder, ec);
    if (!fs::is_directory(folder, ec)) {
        error = TrF("\"{0}\" could not be copied.", fileName);
        return false;
    }
    const fs::path destination = folder / PathFromUtf8(fileName);
    const std::string destinationUtf8 = PathToUtf8(destination);
    result.installedPath = destinationUtf8;
    result.families = FamiliesOf(info);

    const bool exists = fs::exists(destination, ec);
    if (exists && SameBytes(source, destination)) {
        // Installed already: make sure the system and this program know.
        result.alreadyInstalled = true;
        if (!UserFontBackend::Activate(destinationUtf8, info, error)) return false;
        if (options.makeAvailableHere) MakeAvailableHere(destinationUtf8);
        return true;
    }
    if (exists && !options.replaceExisting) {
        error = TrF("A different font named \"{0}\" is installed already.", fileName);
        return false;
    }

    const fs::path temporary = TemporaryName(folder, fileName);
    fs::copy_file(source, temporary, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        fs::remove(temporary, ec);
        error = TrF("\"{0}\" could not be copied.", fileName);
        return false;
    }

    if (exists) {
        // The old file's registration is withdrawn before the new one takes
        // its name, so Windows holds no handle on it.
        std::string ignored;
        UserFontBackend::Deactivate(destinationUtf8, ignored);
    }
    fs::rename(temporary, destination, ec);
    if (ec) {
        std::error_code removeError;
        fs::remove(temporary, removeError);
        if (exists) {
            FontFileInfo oldInfo;
            std::string ignored;
            if (ReadFontFileInfo(destinationUtf8, oldInfo)) UserFontBackend::Activate(destinationUtf8, oldInfo, ignored);
            error = TrF("\"{0}\" is in use by another program.", fileName);
        } else {
            error = TrF("\"{0}\" could not be copied.", fileName);
        }
        return false;
    }
    result.replaced = exists;

    if (!UserFontBackend::Activate(destinationUtf8, info, error)) {
        // Nothing is left half installed: a file the system did not take is
        // not left behind for the next scan to trip over.
        fs::remove(destination, ec);
        UserFontBackend::AfterRemoval(destinationUtf8);
        if (error.empty()) error = TrF("\"{0}\" could not be installed.", fileName);
        return false;
    }
    if (options.makeAvailableHere) MakeAvailableHere(destinationUtf8);
    return true;
}

bool UninstallUserFontFile(const std::string& installedPath, std::string& error) {
    error.clear();
    if (!UserFontBackend::Available()) {
        error = Tr("Fonts cannot be installed on this computer.");
        return false;
    }
    const std::string fileName = BaseName(installedPath);
    if (!IsUserFontFile(installedPath)) {
        error = TrF("\"{0}\" is not one of your installed fonts.", fileName);
        return false;
    }

    FontFileInfo info;
    const bool readable = ReadFontFileInfo(installedPath, info);
    if (!UserFontBackend::Deactivate(installedPath, error)) {
        if (error.empty()) error = TrF("\"{0}\" could not be deleted.", fileName);
        return false;
    }
    std::error_code ec;
    fs::remove(PathFromUtf8(installedPath), ec);
    if (ec) {
        // Still there: put its registration back, so it is installed as it was.
        std::string ignored;
        if (readable) UserFontBackend::Activate(installedPath, info, ignored);
        error = TrF("\"{0}\" is in use by another program.", fileName);
        return false;
    }
    UserFontBackend::AfterRemoval(installedPath);
    return true;
}

bool IsUserFontFile(const std::string& path) {
    if (path.empty() || !UserFontBackend::Available()) return false;
    const std::string folder = UserFontBackend::Directory();
    if (folder.empty()) return false;
    std::error_code ec;
    const fs::path candidate = PathFromUtf8(path);
    if (!fs::is_regular_file(candidate, ec)) return false;
    if (!IsFontFileExtension(BaseName(path))) return false;
    return InsideFolder(PathFromUtf8(folder), candidate);
}

std::vector<std::string> GetUserFontFiles() {
    std::vector<std::string> files;
    if (!UserFontBackend::Available()) return files;
    const std::string folderUtf8 = UserFontBackend::Directory();
    if (folderUtf8.empty()) return files;
    std::error_code ec;
    const fs::path folder = PathFromUtf8(folderUtf8);
    if (!fs::is_directory(folder, ec)) return files;
    fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        std::error_code typeError;
        if (!it->is_regular_file(typeError)) continue;
        const std::string name = PathToUtf8(it->path().filename());
        if (name.empty() || name.front() == '.') continue;   // a copy in progress
        if (IsFontFileExtension(name)) files.push_back(PathToUtf8(it->path()));
    }
    std::sort(files.begin(), files.end());
    return files;
}

#ifndef ULTRACANVAS_HAS_NATIVE_USER_FONTS
namespace UserFontBackend {
    bool Available() { return false; }
    std::string Directory() { return {}; }
    bool Activate(const std::string&, const FontFileInfo&, std::string& error) {
        error = Tr("Fonts cannot be installed on this computer.");
        return false;
    }
    bool Deactivate(const std::string&, std::string& error) {
        error = Tr("Fonts cannot be installed on this computer.");
        return false;
    }
    void AfterRemoval(const std::string&) {}
} // namespace UserFontBackend
#endif

} // namespace UltraCanvas
