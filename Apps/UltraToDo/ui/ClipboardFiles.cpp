// Apps/UltraToDo/ui/ClipboardFiles.cpp
// See ClipboardFiles.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ClipboardFiles.h"

#include "ToDoFormat.h"            // NowSeconds
#include "core/ToDoTask.h"         // SplitLocalTime

#include "UltraCanvasClipboard.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraToDo {

namespace {
// Whether what the clipboard calls text is text a field can take. A program
// that answers every request with the one thing it holds (xclip serving a
// picture) hands a picture's bytes out as text too: those have a NUL.
bool IsText(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") != std::string::npos && text.find('\0') == std::string::npos;
}

// The extension a picture is kept under as it is; "" for a type that is
// written as PNG instead.
std::string KeptExtension(const std::string& mimeType) {
    if (mimeType == "image/png") return ".png";
    if (mimeType == "image/jpeg") return ".jpg";
    if (mimeType == "image/gif") return ".gif";
    if (mimeType == "image/webp") return ".webp";
    return {};
}

// "<folder>/Pasted image 2026-12-23 14-05-12", with " (2)" and so on while
// the name is taken. No ":" in the time: Windows has no such file names.
fs::path FreshName(const fs::path& folder, const std::string& extension) {
    const LocalTimeParts t = SplitLocalTime(NowSeconds());
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d %02d-%02d-%02d", t.year, t.month, t.day, t.hour, t.minute,
                  t.second);
    const std::string name = TrC("file name", "Pasted image") + " " + stamp;
    std::error_code ec;
    fs::path file = folder / PathFromUtf8(name + extension);
    for (int n = 2; fs::exists(file, ec); ++n)
        file = folder / PathFromUtf8(name + " (" + std::to_string(n) + ")" + extension);
    return file;
}

// The picture as a file in `folder`; "" when it could not be read or written.
std::string WritePicture(const std::vector<uint8_t>& bytes, const std::string& mimeType, const std::string& folder) {
    // Read it even where it is kept as it is: what a program hands out as a
    // picture need not be one (see IsText).
    const UCImagePtr image = UCImage::LoadFromMemory(bytes);
    if (!image || !image->IsValid()) return {};
    std::error_code ec;
    fs::create_directories(PathFromUtf8(folder), ec);
    const std::string kept = KeptExtension(mimeType);
    if (!kept.empty()) {
        const std::string path = PathToUtf8(FreshName(PathFromUtf8(folder), kept));
        std::FILE* out = OpenFileUtf8(path, "wb");
        if (!out) return {};
        const bool written = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
        const bool closed = std::fclose(out) == 0;
        if (written && closed) return path;
        fs::remove(PathFromUtf8(path), ec);
        return {};
    }
    const std::string path = PathToUtf8(FreshName(PathFromUtf8(folder), ".png"));
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::PNG;
    if (image->Save(path, options).empty()) return path;
    fs::remove(PathFromUtf8(path), ec);
    return {};
}
} // namespace

std::string AttachableFiles::Problem() const {
    if (folders > 0) return Tr("A folder cannot be attached. Attach the files in it.");
    if (unreadablePicture) return Tr("The copied picture could not be read.");
    if (files.empty()) return Tr("There is no picture and no file on the clipboard.");
    return {};
}

bool IsPasteKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown || event.alt) return false;
    return (event.virtualKey == UCKeys::V && (event.ctrl || event.meta) && !event.shift) ||
           (event.virtualKey == UCKeys::Insert && event.shift && !event.ctrl);
}

AttachableFiles FilesAmong(const std::vector<std::string>& paths) {
    AttachableFiles found;
    std::error_code ec;
    for (const std::string& path : paths) {
        if (fs::is_regular_file(PathFromUtf8(path), ec)) found.files.push_back(path);
        else if (fs::is_directory(PathFromUtf8(path), ec)) ++found.folders;
    }
    return found;
}

AttachableFiles FilesOnClipboard(const std::string& pasteFolder, bool textFirst) {
    UltraCanvasClipboard* clipboard = GetClipboard();
    if (!clipboard) return {};
    // Copied files first: their paths are on the clipboard as text as well.
    std::vector<std::string> paths;
    if (clipboard->GetFiles(paths) && !paths.empty()) {
        AttachableFiles found = FilesAmong(paths);
        if (!found.files.empty() || found.folders > 0) return found;
    }
    AttachableFiles found;
    std::string text;
    found.isText = clipboard->GetText(text) && IsText(text);
    if (textFirst && found.isText) return found;
    std::vector<uint8_t> bytes;
    std::string format;
    if (!clipboard->GetImage(bytes, format) || bytes.empty()) return found;
    const std::string path = WritePicture(bytes, format, pasteFolder);
    if (!path.empty()) found.files.push_back(path);
    else found.unreadablePicture = !found.isText;   // text alone, said to be a picture as well
    return found;
}

} // namespace UltraToDo
