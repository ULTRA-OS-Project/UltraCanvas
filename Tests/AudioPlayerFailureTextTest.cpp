// Tests/AudioPlayerFailureTextTest.cpp
// What UltraCanvasAudioPlayerElement says in place of its controls after a
// failed load (GetFailureText): the whole reason in a bar with room for it, a
// few words in a smaller one - the format there is no decoder for, or that the
// file cannot be played - with the whole reason in the tooltip, and the whole
// again when the bar grows. The text stays inside the bar at every size.
//
// Opens a real window (measuring text needs a render context), so it runs
// under Xvfb (xvfb-run -a) and skips itself without a DISPLAY.
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasAudioPlayerElement.h"
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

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

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
};

std::string WriteFile(const fs::path& path) {
    const std::string name = PathToUtf8(path);
    if (std::FILE* file = OpenFileUtf8(name, "wb")) {
        std::fputs("no sound in here", file);
        std::fclose(file);
    }
    return name;
}

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("AudioPlayerFailureTextTest")) SKIP_ALL("application would not initialise");
    WindowConfig cfg;
    cfg.title = "AudioPlayerFailureTextTest";
    cfg.width = 900;
    cfg.height = 300;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    // A format that is known, and that nothing here decodes
    MediaCodecRegistration codec;
    codec.extension = "ucsilent";
    codec.description = "Test sound";
    codec.kind = MediaCodecKind::Audio;
    codec.notes = "its decoder exists on no computer, and this text is here to be a long one";
    RegisterMediaCodec(codec);

    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "uc-audio-player-failure-text";
    fs::create_directories(folder, ec);
    const std::string unknown = WriteFile(folder / "song.ucsilent");
    const std::string broken = WriteFile(folder / "a file with a rather long name that is no sound at all.mp3");

    auto player = CreateAudioPlayer("player", 10, 10, 860, 56);
    window->AddChild(player);
    // The text is chosen after a layout pass, which the next one shows
    bool sized = true;
    const auto at = [&](float width, float height) {
        player->SetElementSize(Size2Df(width, height));
        for (int i = 0; i < 3; ++i) {
            window->UpdateAndRender();
            app.ProcessPostedTasks();
        }
        sized = sized && player->GetWidth() == width && player->GetHeight() == height;
        return player->GetFailureText();
    };
    const auto label = [&] { return player->FindChildById("player.Failure"); };
    const auto inside = [&] {
        const auto shown = label();
        return shown && shown->GetX() >= 0 && shown->GetY() >= 0 &&
               shown->GetX() + shown->GetWidth() <= player->GetWidth() + 0.5f &&
               shown->GetY() + shown->GetHeight() <= player->GetHeight() + 0.5f;
    };

    TEST("nothing failed, nothing said", at(860, 56).empty());

    TEST("no decoder: the file does not load", !player->LoadFromFile(unknown));
    const std::string whole = player->GetLastError();
    TEST("the player names the format", player->GetPlayer()->GetMissingFormat() == "Test sound");
    TEST("a wide bar says all of it", at(860, 56) == whole);
    TEST("so it needs no tooltip", label() && label()->GetTooltip().empty());
    TEST("a narrow one says what is missing", at(200, 56) == "No decoder for Test sound");
    TEST("with the whole reason in the tooltip", label() && label()->GetTooltip() == whole);
    TEST("inside the bar", inside());
    TEST("a narrow one with the height for it says all", at(200, 300) == whole);
    TEST("inside that too", inside());
    TEST("a tiny one cuts the few words short", at(90, 36) == "No decoder for Test sound" && inside());
    TEST("all of it again with the room", at(860, 56) == whole && label()->GetTooltip().empty());

    TEST("damaged: the file does not load", !player->LoadFromFile(broken));
    TEST("no format is blamed", player->GetPlayer()->GetMissingFormat().empty());
    TEST("a narrow bar says only that", at(220, 56) == "This file cannot be played." && inside());

    player->Unload();
    TEST("unloaded, nothing is said", at(220, 56).empty());
    TEST("the bar had every size it was asked for", sized);

    UnregisterMediaCodec(MediaCodecKind::Audio, "ucsilent");
    fs::remove_all(folder, ec);
    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
