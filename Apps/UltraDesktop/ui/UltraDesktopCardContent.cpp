// Apps/UltraDesktop/ui/UltraDesktopCardContent.cpp
// What a paste brings to the Sticker board. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopCardContent.h"

#include "UltraCanvasClipboard.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDesktop {

namespace {

// A title's longest first line, in characters.
constexpr size_t kTitleCharacters = 80;

// Whether what the clipboard calls text is one: a program that answers every
// request with the one thing it holds hands a picture's bytes out as text
// too, and those have a NUL.
bool IsText(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") != std::string::npos && text.find('\0') == std::string::npos;
}

// "\r\n" and a lone "\r" as "\n"; the other control characters but the tab
// gone.
std::string CleanText(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\r') {
            if (i + 1 >= text.size() || text[i + 1] != '\n') out += '\n';
        } else if (c >= 32 ? c != 127 : (c == '\n' || c == '\t')) {
            out += static_cast<char>(c);
        }
    }
    return out;
}

std::string Trimmed(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\n") - first + 1);
}

// One address and nothing else: "https://...", "file:...", "data:image/...".
bool IsOnlyAnAddress(const std::string& text) {
    const std::string line = Trimmed(CleanText(text));
    if (line.find_first_of(" \t\n") != std::string::npos) return false;
    return line.rfind("http://", 0) == 0 || line.rfind("https://", 0) == 0 ||
           line.rfind("file:", 0) == 0 || line.rfind("data:", 0) == 0;
}

std::string KeptExtension(const std::string& type) {
    if (type == "image/png") return ".png";
    if (type == "image/jpeg") return ".jpg";
    if (type == "image/gif") return ".gif";
    if (type == "image/webp") return ".webp";
    return {};
}

// "<folder>/<name> 2026-12-24 14-05-12.png", with " (2)" and so on while
// that is taken. No ":" in the time: Windows has no such file names.
fs::path FreshFile(const fs::path& folder, const std::string& name, const std::string& extension) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H-%M-%S", &local);
    const std::string stem = name + " " + stamp;
    std::error_code ec;
    fs::path file = folder / PathFromUtf8(stem + extension);
    for (int n = 2; fs::exists(file, ec); ++n)
        file = folder / PathFromUtf8(stem + " (" + std::to_string(n) + ")" + extension);
    return file;
}

bool MakeFolder(const std::string& folder) {
    if (folder.empty()) return false;
    std::error_code ec;
    fs::create_directories(PathFromUtf8(folder), ec);
    return fs::is_directory(PathFromUtf8(folder), ec);
}

// The bytes as `file`; "" - and no file left behind - when that failed.
std::string WriteBytes(const fs::path& file, const void* bytes, size_t size) {
    const std::string path = PathToUtf8(file);
    std::FILE* out = OpenFileUtf8(path, "wb");
    if (!out) return {};
    const bool written = std::fwrite(bytes, 1, size, out) == size;
    const bool closed = std::fclose(out) == 0;
    if (written && closed) return path;
    std::error_code ec;
    fs::remove(file, ec);
    return {};
}

} // namespace

CardContent ReadCardContent(UltraCanvasClipboard* clipboard) {
    CardContent content;
    if (!clipboard) return content;
    std::vector<std::string> paths;
    if (clipboard->GetFiles(paths)) {
        std::error_code ec;
        for (const std::string& path : paths)
            if (!path.empty() && fs::exists(PathFromUtf8(path), ec)) content.files.push_back(path);
        if (!content.files.empty()) return content;
    }
    std::string text;
    const bool isText = clipboard->GetText(text) && IsText(text);
    if (!isText || IsOnlyAnAddress(text)) {
        std::string type;
        if (clipboard->GetImage(content.picture, type) && !content.picture.empty()) {
            content.pictureType = type;
            return content;
        }
        content.picture.clear();
    }
    if (isText) content.text = Trimmed(CleanText(text));
    return content;
}

bool IsPasteKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown || event.alt) return false;
    if (event.virtualKey == UCKeys::V) return (event.ctrl || event.meta) && !event.shift;
    return event.virtualKey == UCKeys::Insert && event.shift && !event.ctrl && !event.meta;
}

NoteText SplitNoteText(const std::string& text) {
    NoteText note;
    const std::string whole = Trimmed(CleanText(text));
    const size_t lineEnd = whole.find('\n');
    std::string line = Trimmed(whole.substr(0, lineEnd));
    for (char& c : line) if (c == '\t') c = ' ';

    // Where the title's last character that still fits begins: a character
    // is one byte that is not a continuation byte, and what follows it.
    size_t characters = 0, cut = std::string::npos;
    for (size_t i = 0; i < line.size(); ++i) {
        if ((static_cast<unsigned char>(line[i]) & 0xC0) == 0x80) continue;
        if (characters++ == kTitleCharacters) {
            cut = i;
            break;
        }
    }
    if (cut == std::string::npos) {
        note.title = line;
        if (lineEnd != std::string::npos) note.body = Trimmed(whole.substr(lineEnd));
        return note;
    }
    // At the last space, unless that leaves less than half (one long word).
    const size_t space = line.rfind(' ', cut);
    if (space != std::string::npos && space > cut / 2) cut = space;
    note.title = Trimmed(line.substr(0, cut)) + "\u2026";
    note.body = whole;
    return note;
}

std::string BoardFolder() {
    const fs::path data = UltraCanvasDataFolder("UltraDesktop");
    return data.empty() ? std::string() : PathToUtf8(data / "stickerboard");
}

bool IsBoardFile(const std::string& path, const std::string& folder) {
    if (path.empty() || folder.empty()) return false;
    const fs::path file = PathFromUtf8(path).lexically_normal();
    return file.has_filename() && file.parent_path() == PathFromUtf8(folder).lexically_normal();
}

std::string KeepPastedPicture(const std::vector<std::uint8_t>& bytes, const std::string& type,
                              const std::string& folder) {
    // Decoded even where it is kept as it came: what a program hands out as
    // a picture need not be one (see IsText).
    const UCImagePtr image = UCImage::LoadFromMemory(bytes);
    if (!image || !image->IsValid() || !MakeFolder(folder)) return {};
    const std::string kept = KeptExtension(type);
    const fs::path file = FreshFile(PathFromUtf8(folder), Tr("Pasted picture"), kept.empty() ? ".png" : kept);
    if (!kept.empty()) return WriteBytes(file, bytes.data(), bytes.size());
    UCImageSave::ImageExportOptions options;
    options.format = UCImageSaveFormat::PNG;
    if (image->Save(PathToUtf8(file), options).empty()) return PathToUtf8(file);
    std::error_code ec;
    fs::remove(file, ec);
    return {};
}

std::string KeepPastedText(const std::string& text, const std::string& folder) {
    if (text.empty() || !MakeFolder(folder)) return {};
    return WriteBytes(FreshFile(PathFromUtf8(folder), Tr("Pasted text"), ".txt"), text.data(), text.size());
}

void DropBoardFile(const std::string& path, const std::string& folder) {
    if (!IsBoardFile(path, folder)) return;
    std::error_code ec;
    fs::remove(PathFromUtf8(path), ec);
}

} // namespace UltraDesktop
