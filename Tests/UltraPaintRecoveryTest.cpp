// Tests/UltraPaintRecoveryTest.cpp
// The copies UltraPaint keeps of unsaved images when it has to quit without
// asking (Apps/UltraPaint/UltraPaintRecovery.h): an image comes back with its
// layers, its file and its unsaved changes, and the image a copy was made of
// stays as it was. A copy can be taken at once and written by another thread
// while the image goes on changing: the copies kept every few minutes.
//
// A password-protected image is protected in its copy too. A file written
// since the copy was made is not put at risk: the image comes back without
// it. What a start cut off while writing left behind is cleared away, and
// nothing else in the folder is.
//
// The data folder is pointed at a scratch folder first, so the user's own is
// never read or written. Headless.
// Author: UltraCanvas Framework

#include "UltraPaintRecovery.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUCDContainer.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

namespace {

void SetEnv(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

void WriteText(const fs::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
}

size_t FilesIn(const fs::path& folder) {
    std::error_code ec;
    size_t n = 0;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) ++n;
    return n;
}

// Red under a half-transparent layer "Ink" with one blue pixel.
std::shared_ptr<UCRasterDocument> MakeImage(const std::string& file) {
    auto doc = std::make_shared<UCRasterDocument>(40, 30, RasterPixel(200, 10, 20, 255));
    const int ink = doc->AddLayer("Ink");
    doc->GetLayer(ink)->SetPixel(7, 5, RasterPixel(1, 2, 250, 255));
    doc->SetLayerOpacity(ink, 0.5f);
    doc->SetFilePath(file);
    doc->SetModified(true);
    return doc;
}

bool IsThatImage(const UCRasterDocument& doc) {
    return doc.GetWidth() == 40 && doc.GetHeight() == 30 && doc.GetLayerCount() == 2 &&
           doc.GetLayer(0)->GetPixel(3, 3) == RasterPixel(200, 10, 20, 255) &&
           doc.GetLayer(1)->name == "Ink" && doc.GetLayer(1)->opacity > 0.49f && doc.GetLayer(1)->opacity < 0.51f &&
           doc.GetLayer(1)->GetPixel(7, 5) == RasterPixel(1, 2, 250, 255);
}

} // namespace

int main() {
    std::cerr << "=== UltraPaint: copies of unsaved images ===" << std::endl;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path scratch = fs::temp_directory_path() / ("ultrapaint-recovery-" + std::to_string(stamp));
    fs::create_directories(scratch);
    SetEnv("XDG_DATA_HOME", PathToUtf8(scratch));
    const fs::path folder = PaintRecovery::Folder();
    TEST("the folder is under the data folder", PathToUtf8(folder).rfind(PathToUtf8(scratch), 0) == 0);
    TEST("without a folder there are no copies", PaintRecovery::List().empty());

    std::string error, first, second, guarded;
    const fs::path photo = scratch / PathFromUtf8("Öl_画像.png");
    WriteText(photo, "the file as it was last saved");
    {
        const auto doc = MakeImage(PathToUtf8(photo));
        TEST("a copy is kept", PaintRecovery::Keep(*doc, 0, first, error) && fs::exists(PathFromUtf8(first)));
        TEST("the image keeps its file and its unsaved changes",
             doc->IsModified() && doc->GetFilePath() == PathToUtf8(photo));
        TEST("an untitled one too", PaintRecovery::Keep(*MakeImage(""), 3, second, error));
    }
#ifndef _WIN32
    TEST("nobody else can look into the folder",
         (fs::status(folder).permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
#endif

    auto copies = PaintRecovery::List();
    TEST("both are found, the first one kept first",
         copies.size() == 2 && copies[0].path == first && copies[1].path == second);
    if (copies.size() == 2) {
        TEST("each goes by its image's name", copies[0].Name() == "Öl_画像.png" && copies[1].Name() == "Untitled 3");
        TEST("and says when it was kept", copies[0].keptAt > 0 && std::time(nullptr) - copies[0].keptAt < 60);
        const auto doc = PaintRecovery::Open(copies[0], "", error);
        TEST("the image comes back with its layers", doc && IsThatImage(*doc));
        TEST("with its file, and unsaved", doc && doc->GetFilePath() == PathToUtf8(photo) && doc->IsModified());
        const auto untitled = PaintRecovery::Open(copies[1], "", error);
        TEST("an untitled one comes back without a file, and unsaved",
             untitled && IsThatImage(*untitled) && untitled->GetFilePath().empty() && untitled->IsModified());

        fs::last_write_time(photo, fs::last_write_time(PathFromUtf8(first)) + std::chrono::seconds(5));
        copies = PaintRecovery::List();
        const auto older = PaintRecovery::Open(copies[0], "", error);
        TEST("a file written since is left alone: the image comes back without it",
             copies[0].imageChangedSince && older && older->GetFilePath().empty() && IsThatImage(*older));
    }

    {
        // Taken, then painted on and saved before the copy was written.
        const fs::path file = scratch / "sketch.png";
        const auto doc = MakeImage(PathToUtf8(file));
        PaintRecoveryWork work;
        TEST("a copy is taken", PaintRecovery::Take(*doc, 0, {}, work, error) && !PaintRecovery::IsThere(work.path));
        doc->GetLayer(1)->SetPixel(7, 5, RasterPixel(9, 9, 9, 255));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        WriteText(file, "the newer image");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        bool written = false;
        std::thread([&]() { written = PaintRecovery::Write(work, error); }).join();
        TEST("and written by another thread", written && PaintRecovery::IsThere(work.path));
        copies = PaintRecovery::List();
        const auto found = std::find_if(copies.begin(), copies.end(), [&](const auto& c) { return c.path == work.path; });
        TEST("it holds the image as it was taken",
             found != copies.end() && IsThatImage(*PaintRecovery::Open(*found, "", error)));
        TEST("and is no newer than that", found != copies.end() && found->imageChangedSince);
        PaintRecovery::Remove(work.path);
        TEST("once removed it is not there", !PaintRecovery::IsThere(work.path) && !PaintRecovery::IsThere(""));
    }

    if (UCD::EncryptionAvailable()) {
        auto doc = MakeImage("");
        doc->SetUCDPassword("correct horse", true);
        TEST("a protected image is kept", PaintRecovery::Keep(*doc, 1, guarded, error));
        TEST("its copy is protected too", UCRasterDocument::IsPasswordProtected(guarded));
        PaintRecoveryCopy copy;
        copy.path = guarded;
        TEST("it does not open without the password", !PaintRecovery::Open(copy, "", error));
        TEST("nor with another", !PaintRecovery::Open(copy, "wrong", error) && error == UCD::kWrongPassword);
        const auto opened = PaintRecovery::Open(copy, "correct horse", error);
        TEST("it does with its own, and stays protected",
             opened && IsThatImage(*opened) && opened->HasUCDPassword() && opened->GetUCDHidesPreview());
        PaintRecovery::Remove(guarded);

        // Not hiding its preview, it says so again; the copy has none to show.
        doc->SetUCDPassword("correct horse", false);
        PaintRecovery::Keep(*doc, 1, copy.path, error);
        UCD::Reader reader;
        TEST("no copy shows a preview of a protected image",
             reader.Open(copy.path, error) && reader.GetThumbnail().empty());
        const auto shown = PaintRecovery::Open(copy, "correct horse", error);
        TEST("and the image knows whether its file may", shown && !shown->GetUCDHidesPreview());
        PaintRecovery::Remove(copy.path);
    }

    // Cut off while writing: a staged copy, and a note whose copy never came.
    WriteText(folder / ".ucsave-123-4.ucd", "half a copy");
    WriteText(folder / "20270101-000000-000-009.json", "{}");
    WriteText(folder / "readme.txt", "somebody's own");
    fs::path note = PathFromUtf8(second);
    fs::remove(note.replace_extension(".json"));
    copies = PaintRecovery::List();
    TEST("half a copy is not offered", copies.size() == 2);
    TEST("it is cleared away, with a note that has no copy",
         !fs::exists(folder / ".ucsave-123-4.ucd") && !fs::exists(folder / "20270101-000000-000-009.json"));
    TEST("another file is not touched", fs::exists(folder / "readme.txt"));
    TEST("a copy without its note is offered all the same",
         copies.size() == 2 && copies[1].path == second && copies[1].Name() == "Untitled");

    PaintRecovery::Remove(first);
    PaintRecovery::Remove(second);
    TEST("a removed copy leaves nothing behind", PaintRecovery::List().empty() && FilesIn(folder) == 1);

    // No place to write to: said, not ignored.
    WriteText(scratch / "occupied", "a file where the folder should be");
    SetEnv("XDG_DATA_HOME", PathToUtf8(scratch / "occupied"));
    error.clear();
    std::string none;
    TEST("a copy that cannot be written is reported",
         !PaintRecovery::Keep(*MakeImage(""), 1, none, error) && none.empty() && !error.empty());

    fs::remove_all(scratch);
    std::cerr << (failCount ? "FAILED " : "Passed ") << (testCount - failCount) << " of " << testCount << std::endl;
    return failCount ? 1 : 0;
}
