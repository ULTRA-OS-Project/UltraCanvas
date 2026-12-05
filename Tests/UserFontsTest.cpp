// Tests/UserFontsTest.cpp
// Installing a font for the user (UltraCanvasUserFonts.h), on Linux and the
// BSDs, into a private XDG_DATA_HOME (and XDG_CACHE_HOME for fontconfig's
// caches), so the build machine's own font folder is never touched: the
// install, the same file again, a different file under a taken name with
// and without replacing, the names and the files that are refused, a fresh
// fontconfig finding the font and then not finding it once it is
// uninstalled, a path outside the folder (and a link out of it) that is
// never uninstalled, and the sandboxed case that has no user fonts.
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasUserFonts.h"
#include "UltraCanvasPathUtf8.h"

#include <fontconfig/fontconfig.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int checks = 0, failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++checks;                                                                         \
        if (!(cond)) { ++failures; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

#ifndef ULTRACANVAS_TEST_FONTS_DIR
#error "ULTRACANVAS_TEST_FONTS_DIR must name media/fonts"
#endif

static const std::string kFonts = ULTRACANVAS_TEST_FONTS_DIR;

static bool SameFile(const std::string& a, const std::string& b) {
    std::ifstream inA(PathFromUtf8(a), std::ios::binary);
    std::ifstream inB(PathFromUtf8(b), std::ios::binary);
    const std::string bytesA((std::istreambuf_iterator<char>(inA)), std::istreambuf_iterator<char>());
    const std::string bytesB((std::istreambuf_iterator<char>(inB)), std::istreambuf_iterator<char>());
    return !bytesA.empty() && bytesA == bytesB;
}

// Whether a fontconfig started now - as the next program the user runs
// would start it - lists a font from this file.
static bool FreshFontconfigHas(const std::string& file) {
    FcConfig* config = FcInitLoadConfigAndFonts();
    if (!config) return false;
    FcPattern* pattern = FcPatternCreate();
    FcObjectSet* objects = FcObjectSetBuild(FC_FILE, nullptr);
    FcFontSet* set = FcFontList(config, pattern, objects);
    bool found = false;
    for (int i = 0; set && i < set->nfont; ++i) {
        FcChar8* path = nullptr;
        if (FcPatternGetString(set->fonts[i], FC_FILE, 0, &path) == FcResultMatch &&
            reinterpret_cast<const char*>(path) == file) {
            found = true;
        }
    }
    if (set) FcFontSetDestroy(set);
    FcObjectSetDestroy(objects);
    FcPatternDestroy(pattern);
    FcConfigDestroy(config);
    return found;
}

// The files in a folder - an install's hidden copy in progress among them -
// but not fontconfig's `.uuid`: fontconfig 2.13 (Ubuntu 22.04) writes one
// into a font folder whose cache it builds; 2.14 and later do not.
static size_t FilesIn(const fs::path& folder) {
    std::error_code ec;
    size_t count = 0;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename() != ".uuid") ++count;
    return count;
}

int main() {
    char pattern[] = "/tmp/UserFontsTest-XXXXXX";
    const char* root = mkdtemp(pattern);
    if (!root) {
        std::printf("could not make a temporary folder\n");
        return 1;
    }
    const fs::path base = root;
    const fs::path data = base / "data";
    const fs::path elsewhere = base / "elsewhere";
    fs::create_directories(elsewhere);
    setenv("XDG_DATA_HOME", PathToUtf8(data).c_str(), 1);
    setenv("XDG_CACHE_HOME", PathToUtf8(base / "cache").c_str(), 1);
    unsetenv("FLATPAK_ID");
    unsetenv("SNAP_NAME");

    const std::string regular = kFonts + "/Ubuntu-R.ttf";
    const std::string bold = kFonts + "/Ubuntu-B.ttf";
    const std::string inter = kFonts + "/Inter-Variable.ttf";

    // ----- Where fonts go -----
    CHECK(UserFontInstallAvailable());
    const std::string folder = GetUserFontDirectory();
    CHECK(folder == PathToUtf8(data / "fonts"));
    CHECK(GetUserFontFiles().empty());

    // ----- An install -----
    UserFontInstallOptions options;
    UserFontInstallResult result;
    std::string error;
    CHECK(InstallUserFontFile(regular, options, result, error));
    CHECK(error.empty());
    CHECK(result.installedPath == folder + "/Ubuntu-R.ttf");
    CHECK(!result.alreadyInstalled && !result.replaced);
    CHECK(std::find(result.families.begin(), result.families.end(), "Ubuntu") != result.families.end());
    CHECK(SameFile(result.installedPath, regular));
    CHECK(IsUserFontFile(result.installedPath));
    CHECK(GetUserFontFiles() == std::vector<std::string>{result.installedPath});
    CHECK(FilesIn(data / "fonts") == 1);   // no copy in progress left behind

    // ----- The same file again: nothing to do -----
    CHECK(InstallUserFontFile(regular, options, result, error));
    CHECK(result.alreadyInstalled);

    // ----- A different file under a taken name -----
    options.fileName = "Ubuntu-R.ttf";
    CHECK(!InstallUserFontFile(bold, options, result, error));
    CHECK(!error.empty());
    CHECK(SameFile(folder + "/Ubuntu-R.ttf", regular));
    options.replaceExisting = true;
    CHECK(InstallUserFontFile(bold, options, result, error));
    CHECK(result.replaced);
    CHECK(SameFile(folder + "/Ubuntu-R.ttf", bold));
    CHECK(FilesIn(data / "fonts") == 1);

    // ----- Under a name of the caller's choosing (a download named by its hash) -----
    options = UserFontInstallOptions{};
    options.fileName = "Inter.ttf";
    CHECK(InstallUserFontFile(inter, options, result, error));
    const std::string installedInter = result.installedPath;
    CHECK(installedInter == folder + "/Inter.ttf");
    CHECK(std::find(result.families.begin(), result.families.end(), "Inter") != result.families.end());
    CHECK(GetUserFontFiles().size() == 2);

    // ----- What is refused -----
    for (const char* name : {"../escape.ttf", "sub/dir.ttf", ".hidden.ttf", "notes.txt", "font.woff2", "a:b.ttf"}) {
        options.fileName = name;
        CHECK(!InstallUserFontFile(regular, options, result, error));
        CHECK(!error.empty());
    }
    CHECK(!fs::exists(data / "escape.ttf"));

    // Not a font, whatever its name says (a failed download's HTML page).
    const fs::path fake = elsewhere / "Fake.ttf";
    std::ofstream(fake) << "<html><body>Not found</body></html>";
    options = UserFontInstallOptions{};
    CHECK(!InstallUserFontFile(PathToUtf8(fake), options, result, error));
    CHECK(!error.empty());
    // A missing file.
    CHECK(!InstallUserFontFile(PathToUtf8(elsewhere / "Missing.ttf"), options, result, error));
    CHECK(GetUserFontFiles().size() == 2);
    CHECK(FilesIn(data / "fonts") == 2);

    // ----- The next program finds it -----
    CHECK(FreshFontconfigHas(installedInter));

    // ----- Never a file outside the folder -----
    const fs::path outside = elsewhere / "Ubuntu-R.ttf";
    fs::copy_file(PathFromUtf8(regular), outside);
    CHECK(!IsUserFontFile(PathToUtf8(outside)));
    CHECK(!UninstallUserFontFile(PathToUtf8(outside), error));
    CHECK(!error.empty());
    CHECK(fs::exists(outside));
    // ... nor one reached through a link in it, or a "..".
    fs::create_symlink(outside, data / "fonts" / "Link.ttf");
    CHECK(!IsUserFontFile(folder + "/Link.ttf"));
    CHECK(!UninstallUserFontFile(folder + "/Link.ttf", error));
    CHECK(fs::exists(outside));
    fs::remove(data / "fonts" / "Link.ttf");
    CHECK(!IsUserFontFile(folder + "/../elsewhere/Ubuntu-R.ttf"));
    CHECK(!UninstallUserFontFile(folder + "/../../elsewhere/Ubuntu-R.ttf", error));
    CHECK(fs::exists(outside));
    CHECK(!UninstallUserFontFile(folder + "/Missing.ttf", error));

    // ----- Uninstalled -----
    CHECK(UninstallUserFontFile(installedInter, error));
    CHECK(error.empty());
    CHECK(!fs::exists(PathFromUtf8(installedInter)));
    CHECK(!IsUserFontFile(installedInter));
    CHECK(GetUserFontFiles() == std::vector<std::string>{folder + "/Ubuntu-R.ttf"});
    CHECK(!FreshFontconfigHas(installedInter));
    CHECK(UninstallUserFontFile(folder + "/Ubuntu-R.ttf", error));
    CHECK(GetUserFontFiles().empty());

    // ----- A sandbox has no user fonts -----
    setenv("FLATPAK_ID", "org.example.Test", 1);
    CHECK(!UserFontInstallAvailable());
    CHECK(GetUserFontDirectory().empty());
    CHECK(!InstallUserFontFile(regular, options, result, error));
    CHECK(!error.empty());
    CHECK(GetUserFontFiles().empty());
    unsetenv("FLATPAK_ID");

    std::error_code ec;
    fs::remove_all(base, ec);
    std::printf("UserFontsTest: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
