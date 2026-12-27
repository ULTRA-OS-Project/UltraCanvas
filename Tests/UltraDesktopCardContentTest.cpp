// Tests/UltraDesktopCardContentTest.cpp
// What a paste brings to UltraDesktop's Sticker board (UltraDesktopCardContent):
// the clipboard read into files, a text or a picture, in that order, with a
// picture before a text that is only its address; the paste keys; a text split
// into a note's title and body without cutting a character; and the files the
// board writes for itself - a pasted picture, a long text -, with only those
// ever removed again. Headless: a clipboard of its own stands in for the
// platform's.
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "UltraDesktopCardContent.h"

#include "UltraCanvasClipboard.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraDesktop;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

struct Held {
    std::vector<std::string> files;
    std::string text;
    std::vector<uint8_t> picture;
    std::string pictureType;
};

class HeldClipboard : public UltraCanvasClipboardBackend {
public:
    explicit HeldClipboard(std::shared_ptr<Held> held) : held_(std::move(held)) {}
    bool Initialize() override { return true; }
    void Shutdown() override {}
    bool GetClipboardText(std::string& text) override { text = held_->text; return !text.empty(); }
    bool SetClipboardText(const std::string&) override { return false; }
    bool GetClipboardImage(std::vector<uint8_t>& data, std::string& type) override {
        data = held_->picture;
        type = held_->pictureType;
        return !data.empty();
    }
    bool SetClipboardImage(const std::vector<uint8_t>&, const std::string&) override { return false; }
    bool GetClipboardFiles(std::vector<std::string>& files) override { files = held_->files; return !files.empty(); }
    bool SetClipboardFiles(const std::vector<std::string>&) override { return false; }
    bool HasClipboardChanged() override { return false; }
    void ResetChangeState() override {}
    std::vector<std::string> GetAvailableFormats() override { return {}; }
    bool IsFormatAvailable(const std::string&) override { return false; }

private:
    std::shared_ptr<Held> held_;
};

// A PNG of one red pixel.
const std::vector<uint8_t> kPixel = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53, 0xDE, 0x00, 0x00, 0x00,
    0x0C, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0xC9,
    0xFE, 0x92, 0xEF, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};

// A folder of this run's own under the system's temporary one.
struct Scratch {
    fs::path folder;
    Scratch() {
        std::error_code ec;
        const fs::path base = fs::temp_directory_path(ec);
        for (int n = 0;; ++n) {
            folder = base / PathFromUtf8("ultradesktop-card-content-\u00e4-" + std::to_string(n));
            if (fs::create_directory(folder, ec) || n > 1000) break;
        }
    }
    ~Scratch() {
        std::error_code ec;
        fs::remove_all(folder, ec);
    }
    std::string Path(const std::string& name) const { return PathToUtf8(folder / PathFromUtf8(name)); }
};

void TestReading(const Scratch& scratch) {
    std::cout << "\nThe clipboard as something for a card\n";
    auto held = std::make_shared<Held>();
    UltraCanvasClipboard clipboard;
    clipboard.InitializeWithBackend(std::make_unique<HeldClipboard>(held));
    Check(ReadCardContent(nullptr).Empty(), "no clipboard is nothing");
    Check(ReadCardContent(&clipboard).Empty(), "an empty one is nothing");

    const std::string file = KeepPastedText("x", scratch.Path("files"));
    held->files = {file, scratch.Path("gone.txt")};
    held->text = file;
    held->picture = kPixel;
    held->pictureType = "image/png";
    CardContent content = ReadCardContent(&clipboard);
    Check(content.files == std::vector<std::string>{file}, "copied files first, those that exist");
    Check(content.text.empty() && content.picture.empty(), "and only them");

    held->files.clear();
    held->text = "  Milk\r\nBread\r\n";
    content = ReadCardContent(&clipboard);
    Check(content.text == "Milk\nBread" && content.picture.empty(), "a text before a picture of it, with plain line ends");
    held->text = "https://example.org/garden.png\n";
    content = ReadCardContent(&clipboard);
    Check(content.picture == kPixel && content.pictureType == "image/png" && content.text.empty(),
          "a picture before its address");
    held->picture.clear();
    content = ReadCardContent(&clipboard);
    Check(content.text == "https://example.org/garden.png", "an address alone is a text");
    held->text = std::string("\x89PNG\0\0", 6);
    held->picture = kPixel;
    content = ReadCardContent(&clipboard);
    Check(content.picture == kPixel && content.text.empty(), "a picture's bytes handed out as text are no text");
    held->text = " \n\t ";
    held->picture.clear();
    Check(ReadCardContent(&clipboard).Empty(), "and white space is nothing");
}

void TestPasteKeys() {
    std::cout << "\nThe paste keys\n";
    const auto key = [](UCKeys code, bool ctrl, bool shift, bool alt, bool meta) {
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.virtualKey = code;
        event.ctrl = ctrl;
        event.shift = shift;
        event.alt = alt;
        event.meta = meta;
        return event;
    };
    Check(IsPasteKey(key(UCKeys::V, true, false, false, false)), "Ctrl+V");
    Check(IsPasteKey(key(UCKeys::V, false, false, false, true)), "Cmd+V");
    Check(IsPasteKey(key(UCKeys::Insert, false, true, false, false)), "Shift+Insert");
    Check(!IsPasteKey(key(UCKeys::V, false, false, false, false)), "not V alone");
    Check(!IsPasteKey(key(UCKeys::V, true, false, true, false)), "nor with AltGr, a character on some keyboards");
    Check(!IsPasteKey(key(UCKeys::Insert, true, false, false, false)), "nor Ctrl+Insert, which copies");
    UCEvent up = key(UCKeys::V, true, false, false, false);
    up.type = UCEventType::KeyUp;
    Check(!IsPasteKey(up), "nor its release");
}

void TestNoteText() {
    std::cout << "\nA text as a note\n";
    NoteText note = SplitNoteText("Call the plumber");
    Check(note.title == "Call the plumber" && note.body.empty(), "one line is the title");
    note = SplitNoteText("\n Shopping \n\nMilk\nBread\n");
    Check(note.title == "Shopping" && note.body == "Milk\nBread", "the first line the title, the rest the body");
    std::string longLine;
    while (longLine.size() < 200) longLine += "sentence ";
    note = SplitNoteText(longLine + "\nEnd");
    Check(note.title.size() < 90 && note.title.ends_with("sentence\u2026"), "a long first line is cut at a word");
    Check(note.body.starts_with("sentence sentence") && note.body.ends_with("\nEnd"), "and the body has all of it");
    std::string umlauts;
    for (int i = 0; i < 120; ++i) umlauts += "\u00e4";
    note = SplitNoteText(umlauts);
    Check(note.title == umlauts.substr(0, note.title.size() - 3) + "\u2026" && note.title.size() % 2 == 1,
          "a long word is cut between two characters, not inside one");
}

void TestOwnFiles(const Scratch& scratch) {
    std::cout << "\nThe board's own files\n";
    const std::string folder = scratch.Path("stickerboard");
    const std::string first = KeepPastedPicture(kPixel, "image/png", folder);
    const std::string second = KeepPastedPicture(kPixel, "image/png", folder);
    std::error_code ec;
    Check(!first.empty() && fs::file_size(PathFromUtf8(first), ec) == kPixel.size() && first.ends_with(".png"),
          "a pasted picture is kept as it came");
    Check(!second.empty() && second != first, "another in the same second gets a name of its own");
    Check(KeepPastedPicture({'n', 'o'}, "image/png", folder).empty(), "what is no picture is not kept");
    Check(KeepPastedPicture(kPixel, "image/png", "").empty(), "nor is anything without a folder");
    const std::string text = KeepPastedText("Milk", folder);
    Check(text.ends_with(".txt") && fs::file_size(PathFromUtf8(text), ec) == 4, "a long text becomes a text file");

    Check(IsBoardFile(first, folder) && !IsBoardFile(folder, folder), "the files in the folder are the board's");
    const std::string elsewhere = KeepPastedText("Mine", scratch.Path("documents"));
    Check(!IsBoardFile(elsewhere, folder) && !IsBoardFile(folder + "/../documents/a.txt", folder), "others are not");
    DropBoardFile(first, folder);
    DropBoardFile(elsewhere, folder);
    Check(!fs::exists(PathFromUtf8(first), ec) && fs::exists(PathFromUtf8(elsewhere), ec),
          "and only the board's own are removed");
}

} // namespace

int main() {
    std::cout << "UltraDesktopCardContentTest\n";
    const Scratch scratch;
    TestReading(scratch);
    TestPasteKeys();
    TestNoteText();
    TestOwnFiles(scratch);
    std::cout << "\n" << (g_failures == 0 ? "All passed" : std::to_string(g_failures) + " failed") << "\n";
    return g_failures == 0 ? 0 : 1;
}
