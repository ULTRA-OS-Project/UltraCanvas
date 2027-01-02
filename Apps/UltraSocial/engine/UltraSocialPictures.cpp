// Apps/UltraSocial/engine/UltraSocialPictures.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraSocialPictures.h"

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "UltraLocalisation/UltraLocalisation.h"

#include <filesystem>
#include <set>
#include <system_error>

namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::TrF;
using UltraCanvas::UltraCanvasFileLoader;

namespace UltraSocial {

std::string PicturesDir(const std::string& dataDir) {
    return PathToUtf8(PathFromUtf8(dataDir) / "pictures");
}

bool PreparePicture(const std::string& path, const std::string& dataDir,
                    std::string& mediaPath, std::string& error) {
    mediaPath.clear();
    UltraCanvas::FilePictureFormats networks;
    networks.types    = {"png", "jpg", "gif", "webp"};
    networks.maxSide  = 2048;
    networks.maxBytes = 950000;
    UltraCanvas::FilePictureFile picture;
    if (!UltraCanvasFileLoader::LoadPictureAs(path, networks, picture, error)) return false;
    // The type sent is read from the name (GuessMimeType), so a file whose
    // name says another type than its bytes is written anew, too.
    if (!picture.converted && picture.name == PathToUtf8(PathFromUtf8(path).filename())) {
        mediaPath = path;
        return true;
    }

    const fs::path dir = PathFromUtf8(PicturesDir(dataDir));
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        error = TrF("The folder {0} cannot be created: {1}", PathToUtf8(dir), ec.message());
        return false;
    }
    const fs::path name = PathFromUtf8(picture.name);
    fs::path target = dir / name;
    for (int n = 2; fs::exists(target, ec); ++n) {
        target = dir / PathFromUtf8(PathToUtf8(name.stem()) + "-" + std::to_string(n) + PathToUtf8(name.extension()));
    }
    if (!UltraCanvasFileLoader::SaveFile(PathToUtf8(target), picture.bytes, error)) return false;
    mediaPath = PathToUtf8(target);
    return true;
}

std::size_t PrunePictures(const std::string& dataDir, const std::vector<OutboxEntry>& queued) {
    std::set<fs::path> needed;
    for (const OutboxEntry& entry : queued) {
        for (const MediaAttachment& media : entry.draft.media) {
            needed.insert(PathFromUtf8(media.filePath).lexically_normal());
        }
    }
    std::vector<fs::path> unused;
    std::error_code ec;
    for (fs::directory_iterator it(PathFromUtf8(PicturesDir(dataDir)), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code failed;
        if (it->is_regular_file(failed) && !needed.count(it->path().lexically_normal())) unused.push_back(it->path());
    }
    std::size_t removed = 0;
    for (const fs::path& file : unused) {
        if (fs::remove(file, ec)) ++removed;
    }
    return removed;
}

} // namespace UltraSocial
