// Apps/UltraPaint/UltraPaintRecovery.cpp
// The copies kept of unsaved images. See the header.
// Author: UltraCanvas Framework

#include "UltraPaintRecovery.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUCDContainer.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <system_error>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

// The note beside a copy: the same name, *.json.
fs::path NoteOf(const fs::path& copy) {
    fs::path note = copy;
    return note.replace_extension(".json");
}

// "20270101-180203-417-1": in the order they were kept, and no two alike.
std::string NewName() {
    static int serial = 0;
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &seconds);
#else
    gmtime_r(&seconds, &utc);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &utc);
    char name[64];
    std::snprintf(name, sizeof(name), "%s-%03d-%03d", stamp, static_cast<int>(ms), ++serial);
    return name;
}

} // namespace

std::string PaintRecoveryCopy::Name() const {
    if (!imagePath.empty()) return PathToUtf8(PathFromUtf8(imagePath).filename());
    return untitledNumber > 1 ? TrF("Untitled {0}", std::to_string(untitledNumber)) : Tr("Untitled");
}

fs::path PaintRecovery::Folder() {
    const fs::path root = UltraCanvasLocalDataFolderRoot();
    return root.empty() ? fs::path() : root / "UltraPaint" / "Recovery";
}

bool PaintRecovery::Keep(const UCRasterDocument& doc, int untitledNumber, std::string& copyPath, std::string& error) {
    copyPath.clear();
    PaintRecoveryWork work;
    if (!Take(doc, untitledNumber, {}, work, error) || !Write(work, error)) return false;
    copyPath = work.path;
    return true;
}

bool PaintRecovery::Take(const UCRasterDocument& doc, int untitledNumber,
                         const std::vector<std::shared_ptr<UCRasterLayer>>& stack,
                         PaintRecoveryWork& work, std::string& error) {
    const fs::path folder = Folder();
    if (folder.empty()) { error = "there is no data folder"; return false; }
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) { error = PathToUtf8(folder) + ": " + ec.message(); return false; }
    // Nobody else's business, whatever the umask says.
    fs::permissions(folder, fs::perms::owner_all, fs::perm_options::replace, ec);

    const fs::path copy = folder / PathFromUtf8(NewName() + ".ucd");
    JSONValue note = JSONValue::MakeObject();
    note.Set("image", JSONValue(doc.GetFilePath()));
    note.Set("untitled", JSONValue(static_cast<int64_t>(untitledNumber)));
    note.Set("kept", JSONValue(static_cast<int64_t>(std::time(nullptr))));
    try {
        work.contents = doc.TakeUCDCopy(error, stack);
    } catch (const std::exception& e) { error = e.what(); }   // not enough memory for it
    if (!work.contents) return false;
    // The note first: a copy, which appears whole or not at all, has one. Its
    // time is the pixels' (List), however long the copy takes.
    const std::string notePath = PathToUtf8(NoteOf(copy));
    if (!JSON::SerializeToFile(notePath, note)) { error = "could not write " + notePath; return false; }
    work.path = PathToUtf8(copy);
    return true;
}

bool PaintRecovery::Write(const PaintRecoveryWork& work, std::string& error) {
    try {
        if (work.contents->WriteToFile(work.path, error)) return true;
    } catch (const std::exception& e) { error = e.what(); }
    std::error_code ec;
    fs::remove(NoteOf(PathFromUtf8(work.path)), ec);
    return false;
}

bool PaintRecovery::IsThere(const std::string& copyPath) {
    std::error_code ec;
    return !copyPath.empty() && fs::exists(PathFromUtf8(copyPath), ec);
}

std::vector<PaintRecoveryCopy> PaintRecovery::List() {
    std::vector<PaintRecoveryCopy> copies;
    const fs::path folder = Folder();
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(folder, ec)) return copies;

    std::vector<fs::path> leftovers;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& file = it->path();
        // A copy is written under a name of its own first (WriteFileAtomically).
        if (PathToUtf8(file.filename()).rfind(".ucsave-", 0) == 0) { leftovers.push_back(file); continue; }
        if (file.extension() == ".json") {
            fs::path copy = file;
            std::error_code ignored;
            if (!fs::exists(copy.replace_extension(".ucd"), ignored)) leftovers.push_back(file);
        }
        if (file.extension() != ".ucd") continue;
        PaintRecoveryCopy copy;
        copy.path = PathToUtf8(file);
        const JSONValue note = JSON::ParseFile(PathToUtf8(NoteOf(file)));
        copy.imagePath = note.Get("image").GetString();
        copy.untitledNumber = static_cast<int>(note.Get("untitled").GetInteger());
        copy.keptAt = static_cast<std::time_t>(note.Get("kept").GetInteger());
        if (!copy.imagePath.empty()) {
            std::error_code imageEc, noteEc;
            const auto imageTime = fs::last_write_time(PathFromUtf8(copy.imagePath), imageEc);
            const auto taken = fs::last_write_time(NoteOf(file), noteEc);
            copy.imageChangedSince = !imageEc && !noteEc && imageTime > taken;
        }
        copies.push_back(std::move(copy));
    }
    for (const auto& file : leftovers) fs::remove(file, ec);
    std::sort(copies.begin(), copies.end(),
              [](const PaintRecoveryCopy& a, const PaintRecoveryCopy& b) { return a.path < b.path; });
    return copies;
}

std::shared_ptr<UCRasterDocument> PaintRecovery::Open(const PaintRecoveryCopy& copy, const std::string& password,
                                                      std::string& error) {
    auto doc = std::make_shared<UCRasterDocument>();
    if (!doc->LoadUCD(copy.path, error, password)) return nullptr;
    doc->SetFilePath(copy.imageChangedSince ? std::string() : copy.imagePath);
    doc->SetModified(true);
    return doc;
}

void PaintRecovery::Remove(const std::string& copyPath) {
    if (copyPath.empty()) return;
    std::error_code ec;
    const fs::path copy = PathFromUtf8(copyPath);
    fs::remove(copy, ec);
    fs::remove(NoteOf(copy), ec);
}

} // namespace UltraCanvas
