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
        constexpr int kAtOnce = 6;
        std::atomic<int> got[kAtOnce] = {}, after{0}; std::atomic<bool> gone[kAtOnce] = {};
        std::unique_ptr<UltraCanvasVideoPlayer> p[kAtOnce];
        for (int k = 0; k < kAtOnce; ++k) {
            p[k] = std::make_unique<UltraCanvasVideoPlayer>();
            p[k]->onFrameReady = [&, k](UCVideoFramePtr) { if (gone[k]) ++after; ++got[k]; };
            if (!p[k]->LoadFromFile(argv[1])) { std::printf("cannot load\n"); return 2; }
            p[k]->SetMute(true); p[k]->Play();
        }
        const auto t = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        auto all = [&] { for (auto& g : got) if (g < 2) return false; return true; };
        while (!all() && std::chrono::steady_clock::now() < t) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.002, false);
        for (int k = 0; k < kAtOnce; ++k) {
            std::this_thread::sleep_for(std::chrono::microseconds(700 * (closed % 40)));
            p[k].reset(); gone[k] = true; ++closed; played += got[k] >= 2; frames += got[k];
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false); late += after;
    }
    std::printf("closed %d, played %d, frames %d, late %d\n", closed, played, frames, late);
    return 0;
}
