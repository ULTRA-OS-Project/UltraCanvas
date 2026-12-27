// Tests/VideoPlayerFullScreenTest.cpp
// A video player's full screen (UltraCanvasVideoPlayerElement): the button at
// the end of the bar and a double click on the picture ask the host for it
// (onFullScreenRequested) and, once the player has it, back; Escape and F11
// do the same from the keyboard, which the player takes only while it has the
// screen. Without VideoPlayerStyle::showFullScreenButton there is none of it.
//
// Headless: the element is given its bounds and its events, no video is
// loaded and no window opened.
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasVideoPlayerElement.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace UltraCanvas;

static int g_passed = 0;
static int g_failed = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        if (condition) { ++g_passed; std::printf("PASS %s\n", name); }        \
        else { ++g_failed; std::printf("FAIL %s (line %d)\n", name, __LINE__); } \
    } while (0)

namespace {

constexpr int kWidth = 640, kHeight = 400;

UCEvent Pointer(UCEventType type, int x, int y, UCMouseButton button = UCMouseButton::Left) {
    UCEvent e;
    e.type = type;
    e.button = button;
    e.pointer = Point2Di(x, y);
    return e;
}

UCEvent Key(UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    return e;
}

struct Asked {
    std::shared_ptr<UltraCanvasVideoPlayerElement> player;
    std::vector<bool> wanted;       // what onFullScreenRequested was called with

    explicit Asked(bool button) {
        player = std::make_shared<UltraCanvasVideoPlayerElement>("player", 0, 0, kWidth, kHeight);
        player->SetBounds(Rect2Df(0, 0, kWidth, kHeight));
        VideoPlayerStyle style = player->GetStyle();
        style.showFullScreenButton = button;
        player->SetStyle(style);    // lays the bar out in the bounds
        player->onFullScreenRequested = [this](bool on) { wanted.push_back(on); };
    }
    bool Send(const UCEvent& e) { return player->OnEvent(e); }
};

} // namespace

int main() {
    const VideoPlayerStyle style;
    // The last button of the bar at the element's foot, and the picture.
    const int buttonX = kWidth - 10 - style.buttonSize / 2, barY = kHeight - style.controlBarHeight / 2;
    const int pictureX = kWidth / 2, pictureY = kHeight / 3;

    {
        Asked a(true);
        TEST("not full screen to begin with", !a.player->IsFullScreen());
        TEST("the button is the player's", a.Send(Pointer(UCEventType::MouseDown, buttonX, barY)));
        TEST("and asks for full screen", a.wanted == std::vector<bool>{true});
        TEST("which the host gives, not the player", !a.player->IsFullScreen());
        a.player->SetFullScreen(true);
        TEST("the host said so", a.player->IsFullScreen());
        a.Send(Pointer(UCEventType::MouseDown, buttonX, barY));
        TEST("then the button leads back", a.wanted == (std::vector<bool>{true, false}));
    }
    {
        Asked a(true);
        TEST("a double click on the picture is taken", a.Send(Pointer(UCEventType::MouseDoubleClick, pictureX, pictureY)));
        a.player->SetFullScreen(true);
        a.Send(Pointer(UCEventType::MouseDoubleClick, pictureX, pictureY));
        TEST("and goes there and back", a.wanted == (std::vector<bool>{true, false}));
        a.wanted.clear();
        a.Send(Pointer(UCEventType::MouseDoubleClick, 200, barY));
        a.Send(Pointer(UCEventType::MouseDoubleClick, pictureX, pictureY, UCMouseButton::Right));
        a.Send(Pointer(UCEventType::MouseDown, pictureX, pictureY));
        TEST("not one on the bar, of the right button, or a single one", a.wanted.empty());
    }
    {
        Asked a(true);
        TEST("in its place it leaves the keys alone", !a.player->AcceptsFocus());
        TEST("Escape among them", !a.Send(Key(UCKeys::Escape)) && a.wanted.empty());
        a.player->SetFullScreen(true);
        TEST("full screen takes the keys", a.player->AcceptsFocus());
        TEST("Escape leaves it", a.Send(Key(UCKeys::Escape)) && a.wanted == std::vector<bool>{false});
        TEST("F11 too", a.Send(Key(UCKeys::F11)) && a.wanted == (std::vector<bool>{false, false}));
        UCEvent withCtrl = Key(UCKeys::Escape);
        withCtrl.ctrl = true;
        TEST("not with Ctrl", !a.Send(withCtrl) && a.wanted.size() == 2);
        TEST("Space plays nothing without a video", !a.Send(Key(UCKeys::Space)));
        a.player->SetFullScreen(false);
        TEST("back in its place: no keys", !a.player->AcceptsFocus() && !a.Send(Key(UCKeys::Escape)));
    }
    {
        Asked a(false);
        a.Send(Pointer(UCEventType::MouseDown, buttonX, barY));
        const bool taken = a.Send(Pointer(UCEventType::MouseDoubleClick, pictureX, pictureY));
        TEST("a player without the button asks for nothing", a.wanted.empty() && !taken);
    }

    std::printf("%d of %d passed\n", g_passed, g_passed + g_failed);
    return g_failed == 0 ? 0 : 1;
}
