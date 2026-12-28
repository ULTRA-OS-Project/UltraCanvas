// Temporary: closes a playing movie again and again, through the player.
#include "UltraCanvasVideoPlayer.h"
#include "../UltraCanvas/libspecific/Video/VideoCodecPlugin.h"
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
using namespace UltraCanvas;
namespace UltraCanvas { VideoDecoderFactory FindVideoDecoderFor(const std::string&) { return {}; } }
int main(int argc, char** argv) {
    const int seconds = std::atoi(argv[2]);
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    int closed = 0, played = 0, frames = 0, late = 0;
    while (std::chrono::steady_clock::now() < end) {
        std::atomic<int> got{0}, after{0}; std::atomic<bool> gone{false};
        auto p = std::make_unique<UltraCanvasVideoPlayer>();
        p->onFrameReady = [&](UCVideoFramePtr) { if (gone) ++after; ++got; };
        if (!p->LoadFromFile(argv[1])) { std::printf("cannot load\n"); return 2; }
        p->SetMute(true); p->Play();
        const auto t = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (got < 2 && std::chrono::steady_clock::now() < t) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.005, false);
        std::this_thread::sleep_for(std::chrono::microseconds(700 * (closed % 40)));
        p.reset(); gone = true; ++closed; played += got >= 2; frames += got;
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false); late += after;
    }
    std::printf("closed %d, played %d, frames %d, late %d\n", closed, played, frames, late);
    return 0;
}
