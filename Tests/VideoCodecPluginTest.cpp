// Tests/VideoCodecPluginTest.cpp
// Headless test for the video codec plugin path: that a container registered by
// an application is classified as video, appears in the format inventory, and —
// the part that makes the registration more than a declaration — is actually
// decoded by UltraCanvasVideoPlayer and by CaptureVideoThumbnail, including the
// generic thumbnail fallback for a plugin that supplied only a decoder.
// Uses a synthetic in-process codec, so it needs no media assets and no
// platform video backend. Exits non-zero on any failure.
// Also: the platform backend starts and stops at once, many times over,
// without hanging - its stop used to be lost when it came before the backend's
// event loop had begun to run, and the process then hung at exit.
// And: the player refuses what is no file to play - an empty one, one that
// does not exist, a folder - before any codec or backend sees it; it used to
// "load" them and fail later, after the caller had shown a player.
// Also: a player destroyed while a frame callback runs, which may still ask it
// for its position.
// Also: a video this computer has no decoder for. The player used to show
// "Buffering..." for good; now it says which format it is and what adds the
// decoder, also where the sound plays on without its picture and nothing fails.
// Author: UltraCanvas Framework

#include "../UltraCanvas/libspecific/Video/VideoCodecPlugin.h"
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasVideoPlayer.h"
#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasVideoThumbnail.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "UltraCanvasPathUtf8.h"

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool cond, const std::string& what) {
    if (cond) {
        std::printf("  ok   %s\n", what.c_str());
    } else {
        std::printf("  FAIL %s\n", what.c_str());
        ++failures;
    }
}

constexpr int kWidth = 32;
constexpr int kHeight = 16;
constexpr uint8_t kMarkerBlue = 0xC0;

std::atomic<int> sessionsOpened{0};
std::atomic<int> thumbnailGrabs{0};

UCVideoFramePtr MakeFrame(double pts) {
    auto frame = std::make_shared<UCVideoFrame>();
    VideoFrameInfo info;
    info.width = kWidth;
    info.height = kHeight;
    info.pixelFormat = VideoPixelFormat::RGBA32;
    info.stride = kWidth * 4;
    info.pts = pts;
    auto& data = frame->MutableData();
    data.assign(static_cast<size_t>(info.stride) * kHeight, 0);
    // A recognisable marker so a test can tell this codec's frame from anything
    // the platform backend might have produced.
    for (size_t i = 0; i < data.size(); i += 4) {
        data[i] = kMarkerBlue;
        data[i + 3] = 0xFF;
    }
    frame->SetInfo(info);
    return frame;
}

// A decode session that produces one frame as soon as it is played. Enough to
// drive both the player's frame delivery and the generic thumbnail grab, which
// waits on exactly this signal.
class FakeSession : public IVideoDecodeSession {
public:
    FakeSession() {
        info.width = kWidth;
        info.height = kHeight;
        info.frameRate = 25.0;
        info.duration = 4.0;
        info.hasAudio = false;
    }
    ~FakeSession() override { JoinWorker(); }

    bool Play() override {
        JoinWorker();
        worker = std::thread([this] {
            if (onLoaded) onLoaded();
            if (onFrame) onFrame(MakeFrame(position));
        });
        return true;
    }
    bool Pause() override { return true; }
    bool Stop() override { JoinWorker(); return true; }
    bool Seek(double seconds) override { position = seconds; return true; }

    double GetPosition() const override { return position; }
    double GetDuration() const override { return info.duration; }
    const VideoStreamInfo& GetStreamInfo() const override { return info; }

    void SetVolume(float) override {}
    void SetMute(bool) override {}
    void SetLoop(bool) override {}
    void SetPlaybackRate(float) override {}

private:
    void JoinWorker() { if (worker.joinable()) worker.join(); }

    VideoStreamInfo info;
    double position = 0.0;
    std::thread worker;
};

std::unique_ptr<IVideoDecodeSession> OpenFakeSession(const std::string& source,
                                                     const VideoDecodeOptions&) {
    // A real plugin checks the file; this one only refuses a source it was
    // never meant to claim, which is the behaviour the caller relies on.
    if (source.find(".ucvid") == std::string::npos) return nullptr;
    ++sessionsOpened;
    return std::make_unique<FakeSession>();
}

MediaCodecRegistration FakeCodec() {
    MediaCodecRegistration codec;
    codec.extension = "ucvid";
    codec.aliases = { "ucvid2" };
    codec.description = "UltraCanvas test video";
    codec.kind = MediaCodecKind::Video;
    codec.provider = "VideoCodecPluginTest";
    return codec;
}

std::string WriteSourceFile(const std::string& name) {
    const std::string path = "/tmp/" + name;
    std::ofstream f(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    f << "not really a video, the plugin does not care";
    return path;
}

bool FrameLooksLikeOurs(const UCVideoFramePtr& frame) {
    return frame && frame->IsValid() && frame->GetData() &&
           frame->GetData()[0] == kMarkerBlue;
}

// ===== CASES =====

void TestUnregisteredExtensionIsInert() {
    std::printf("Before registration\n");
    const std::string path = WriteSourceFile("uc-videoplugin-a.ucvid");
    Check(!IsMediaFileOfKind(MediaCodecKind::Video, path),
          "the extension is not video yet");
    Check(!FindVideoDecoderFor(path), "no decoder is registered for it");
    std::remove(path.c_str());
}

void TestRegistrationReachesClassificationAndInventory() {
    std::printf("Registration\n");
    RegisterVideoCodecPlugin(FakeCodec(), OpenFakeSession);

    const std::string path = WriteSourceFile("uc-videoplugin-b.ucvid");
    Check(IsMediaFileOfKind(MediaCodecKind::Video, path), "the file is now video");
    Check(CanDecodeMediaFile(MediaCodecKind::Video, path),
          "supplying a decoder implies canDecode");
    Check(static_cast<bool>(FindVideoDecoderFor(path)), "the decoder is found by path");

    const std::string aliasPath = WriteSourceFile("uc-videoplugin-b.UCVID2");
    Check(static_cast<bool>(FindVideoDecoderFor(aliasPath)),
          "an alias resolves to the same plugin, case-insensitively");

    bool listed = false;
    for (const auto& f : UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Video)) {
        if (f.MatchesExtension("ucvid")) {
            listed = true;
            Check(f.canLoad, "listed as loadable");
            Check(!f.canSave, "not listed as saveable");
            Check(f.provider == "VideoCodecPluginTest", "the provider is the plugin's");
        }
    }
    Check(listed, "the format inventory lists it, so file dialogs offer it");

    std::remove(path.c_str());
    std::remove(aliasPath.c_str());
}

void TestPlayerDecodesThroughThePlugin() {
    std::printf("UltraCanvasVideoPlayer\n");
    const std::string path = WriteSourceFile("uc-videoplugin-c.ucvid");
    sessionsOpened = 0;

    UltraCanvasVideoPlayer player;
    std::atomic<bool> gotFrame{false};
    player.onFrameReady = [&](UCVideoFramePtr f) { if (FrameLooksLikeOurs(f)) gotFrame = true; };

    Check(player.LoadFromFile(path), "LoadFromFile reaches the plugin's factory");
    Check(sessionsOpened == 1, "exactly one session was opened");
    Check(player.IsLoaded(), "the player reports a loaded source");
    Check(player.GetStreamInfo().width == kWidth &&
          player.GetStreamInfo().height == kHeight,
          "stream info comes from the plugin's session");
    Check(player.GetLastError().empty(), "no error was recorded");

    Check(player.Play(), "Play starts the plugin's session");
    for (int i = 0; i < 200 && !gotFrame; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    Check(gotFrame, "a decoded frame arrives through onFrameReady");
    Check(FrameLooksLikeOurs(player.GetCurrentFrame()),
          "GetCurrentFrame returns the plugin's frame");

    player.Stop();
    player.Unload();
    std::remove(path.c_str());
}

// The callback is held until the player is on its way out, and only then asks
// it: the player used to have let go of its insides by that time, with libc++
// (macOS, iOS, Android, Windows on ARM), whose unique_ptr is empty while it
// destroys.
void TestPlayerDestroyedDuringAFrame() {
    std::printf("UltraCanvasVideoPlayer destroyed during a frame callback\n");
    const std::string path = WriteSourceFile("uc-videoplugin-i.ucvid");
    std::atomic<bool> inCallback{false};
    std::atomic<bool> answered{false};
    auto player = std::make_unique<UltraCanvasVideoPlayer>();
    UltraCanvasVideoPlayer* const playing = player.get();
    player->onFrameReady = [&, playing](UCVideoFramePtr) {
        inCallback = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const double position = playing->GetPosition();
        const double duration = playing->GetDuration();
        playing->GetState();
        answered = position >= 0.0 && duration >= 0.0;
    };
    Check(player->LoadFromFile(path) && player->Play(), "it plays");
    for (int i = 0; i < 200 && !inCallback; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    Check(inCallback, "a frame callback is running");
    player.reset();
    Check(answered, "the callback got its answers, and the player waited for it");
    std::remove(path.c_str());
}

void TestPlayerRefusesNoFile() {
    std::printf("UltraCanvasVideoPlayer refuses what is no file to play\n");
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8("uc-videoplugin-nofile");
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "folder.ucvid", ec);   // a folder with the codec's extension
    const std::string empty = PathToUtf8(dir / "empty.ucvid");
    { std::ofstream f(PathFromUtf8(empty), std::ios::binary); }
    const std::string missing = PathToUtf8(dir / "missing.ucvid");
    const std::string folder = PathToUtf8(dir / "folder.ucvid");

    struct Case { const char* what; std::string path; const char* reason; };
    const Case cases[] = {
        { "an empty file",          empty,   "empty" },
        { "a file that is not there", missing, "does not exist" },
        { "a folder",               folder,  "Not a file" },
        { "no path at all",         std::string(), "No video file" },
    };
    for (const Case& c : cases) {
        sessionsOpened = 0;
        UltraCanvasVideoPlayer player;
        std::string reported;
        player.onError = [&reported](const std::string& message) { reported = message; };
        const bool loaded = player.LoadFromFile(c.path);
        Check(!loaded, std::string(c.what) + ": LoadFromFile is false");
        Check(sessionsOpened == 0, std::string(c.what) + ": the codec's factory never saw it");
        Check(!player.IsLoaded() && player.GetState() == VideoPlaybackState::Error,
              std::string(c.what) + ": nothing loaded, the state is Error");
        Check(player.GetLastError().find(c.reason) != std::string::npos && reported == player.GetLastError(),
              std::string(c.what) + ": says why, in GetLastError and onError (" + player.GetLastError() + ")");
    }

    // A source that did open is let go when the next one is refused.
    const std::string good = WriteSourceFile("uc-videoplugin-h.ucvid");
    UltraCanvasVideoPlayer player;
    Check(player.LoadFromFile(good) && player.IsLoaded(), "a file with something in it still opens");
    Check(!player.LoadFromFile(empty) && !player.IsLoaded(),
          "... and an empty one loaded after it leaves nothing loaded");
    player.Unload();
    std::remove(good.c_str());
    fs::remove_all(dir, ec);
}

void TestUnclaimedSourceBypassesThePlugin() {
    std::printf("A source no plugin claims\n");
    // Precedence must not mean interception: an extension no plugin registered
    // has to go straight to the platform backend. (Whether that backend then
    // succeeds is its business — it builds a pipeline and reports an
    // undecodable source later on its bus, which is why the plugin runs first
    // for what it *did* claim.)
    const std::string path = WriteSourceFile("uc-videoplugin-d.ucnothing");
    sessionsOpened = 0;
    thumbnailGrabs = 0;

    Check(!FindVideoDecoderFor(path), "no plugin decoder matches it");
    Check(!FindVideoThumbnailGrabberFor(path), "no plugin grabber matches it");

    UltraCanvasVideoPlayer player;
    player.LoadFromFile(path);
    Check(sessionsOpened == 0, "the plugin's factory was never called");
    player.Unload();

    CaptureVideoThumbnail(path, VideoThumbnailRequest{});
    Check(sessionsOpened == 0 && thumbnailGrabs == 0,
          "and neither was its thumbnail path");
    std::remove(path.c_str());
}

void TestThumbnailFallsBackToTheDecoder() {
    std::printf("CaptureVideoThumbnail, decoder only\n");
    const std::string path = WriteSourceFile("uc-videoplugin-e.ucvid");
    sessionsOpened = 0;
    thumbnailGrabs = 0;

    UCVideoFramePtr frame = CaptureVideoThumbnail(path, VideoThumbnailRequest{});
    Check(FrameLooksLikeOurs(frame),
          "a plugin with no dedicated grabber still produces a thumbnail");
    Check(thumbnailGrabs == 0, "no dedicated grabber was called - there is none");
    Check(sessionsOpened >= 1, "the generic path drove the plugin's factory");
    std::remove(path.c_str());
}

void TestDedicatedThumbnailGrabberWins() {
    std::printf("CaptureVideoThumbnail, dedicated grabber\n");
    // Re-registering adds the grabber; per the upgrade rule the decoder stays.
    RegisterVideoCodecPlugin(FakeCodec(), {},
                             [](const std::string&, const VideoThumbnailRequest&) {
                                 ++thumbnailGrabs;
                                 return MakeFrame(0.0);
                             });

    const std::string path = WriteSourceFile("uc-videoplugin-f.ucvid");
    sessionsOpened = 0;
    thumbnailGrabs = 0;

    UCVideoFramePtr frame = CaptureVideoThumbnail(path, VideoThumbnailRequest{});
    Check(FrameLooksLikeOurs(frame), "the grabber's frame comes back");
    Check(thumbnailGrabs == 1, "the dedicated grabber was used");
    Check(sessionsOpened == 0, "no decode session was opened for it");
    Check(static_cast<bool>(FindVideoDecoderFor(path)),
          "re-registering kept the decoder it already had");

    // And the request's size bound is still applied to a plugin's frame.
    VideoThumbnailRequest small;
    small.maxWidth = 8;
    UCVideoFramePtr scaled = CaptureVideoThumbnail(path, small);
    Check(scaled && scaled->IsValid() && scaled->GetWidth() <= 8,
          "maxWidth is honoured for a plugin frame too");

    std::remove(path.c_str());
}

void TestUnregisterDropsDecodingButNotRecognition() {
    std::printf("Unregistering\n");
    const std::string path = WriteSourceFile("uc-videoplugin-g.ucvid");

    UnregisterVideoCodecPlugin("ucvid");
    Check(!FindVideoDecoderFor(path), "the decoder is gone");
    Check(!FindVideoThumbnailGrabberFor(path), "the grabber is gone");
    Check(IsMediaFileOfKind(MediaCodecKind::Video, path),
          "the format stays recognised - the registry entry is separate");

    UnregisterMediaCodec(MediaCodecKind::Video, "ucvid");
    Check(!IsMediaFileOfKind(MediaCodecKind::Video, path),
          "unregistering the codec too removes it entirely");
    std::remove(path.c_str());
}

// ----- no decoder -----

// A session that shows nothing: with the decoders it was told are missing, and
// failing as it is played where it was told why.
std::vector<MissingVideoDecoder> blindMissing;
std::string blindFailure;
int blindPlayed = 0;

class BlindSession : public IVideoDecodeSession {
public:
    bool Play() override {
        ++blindPlayed;
        if (!blindFailure.empty() && onError) onError(blindFailure);
        return true;
    }
    bool Pause() override { return true; }
    bool Stop() override { return true; }
    bool Seek(double) override { return true; }
    double GetPosition() const override { return 0.0; }
    double GetDuration() const override { return 4.0; }
    const VideoStreamInfo& GetStreamInfo() const override { return info; }
    std::vector<MissingVideoDecoder> GetMissingDecoders() const override { return blindMissing; }
    void SetVolume(float) override {}
    void SetMute(bool) override {}
    void SetLoop(bool) override {}
    void SetPlaybackRate(float) override {}

private:
    VideoStreamInfo info;
};

bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void TestMissingDecoderIsSaid() {
    std::printf("A video without its decoder\n");
    const MissingVideoDecoder picture{ false, "H.264", "gstreamer1.0-libav" };
    const MissingVideoDecoder sound{ true, "MPEG-4 AAC", "gstreamer1.0-libav" };
    Check(DescribeMissingVideoDecoders({}).empty(), "nothing missing, nothing said");
    Check(DescribeMissingVideoDecoders({ picture, sound }) ==
          "This computer has no decoder for this video's format (H.264, MPEG-4 AAC). "
          "Installing gstreamer1.0-libav usually adds it.",
          "both formats and, once, what adds them: " + DescribeMissingVideoDecoders({ picture, sound }));
    Check(DescribeMissingVideoDecoders({ { true, "WMA Version 9", "" } }) ==
          "No sound: this computer has no decoder for its format (WMA Version 9).",
          "the sound alone, and nothing known that adds it");

    MediaCodecRegistration codec;
    codec.extension = "ucblind";
    codec.description = "UltraCanvas test video without a picture";
    codec.kind = MediaCodecKind::Video;
    codec.provider = "VideoCodecPluginTest";
    RegisterVideoCodecPlugin(codec, [](const std::string&, const VideoDecodeOptions&) -> std::unique_ptr<IVideoDecodeSession> {
        return std::make_unique<BlindSession>();
    });
    const std::string path = WriteSourceFile("uc-videoplugin-j.ucblind");

    auto element = std::make_shared<UltraCanvasVideoPlayerElement>("player", 0, 0, 640, 400);
    element->SetBounds(Rect2Df(0, 0, 640, 400));
    element->SetStyle(element->GetStyle());     // lays the bar out in the bounds
    Check(element->GetStageMessage() == "No video loaded", "the element, empty: " + element->GetStageMessage());

    blindMissing.clear();
    blindFailure.clear();
    Check(element->LoadFromFile(path) && element->GetStageMessage() == "Buffering...",
          "opened, and the picture on its way: " + element->GetStageMessage());

    // The sound plays on: no error, and no picture will ever come
    blindMissing = { picture };
    element->Play();
    Check(element->GetPlayer()->GetState() == VideoPlaybackState::Playing &&
          element->GetStageMessage() == DescribeMissingVideoDecoders({ picture }),
          "no decoder for the picture, the sound plays: " + element->GetStageMessage());

    // Nothing left to play: the player's error is the same sentence
    blindMissing = { picture, sound };
    blindFailure = "Your GStreamer installation is missing a plug-in.";
    Check(element->LoadFromFile(path), "opened again");
    element->Play();
    Check(element->GetPlayer()->GetLastError() == DescribeMissingVideoDecoders({ picture, sound }),
          "GetLastError names the decoders: " + element->GetPlayer()->GetLastError());
    Check(element->GetStageMessage() == DescribeMissingVideoDecoders({ picture, sound }), "and so does the element");

    // The bar is dead then, as with nothing loaded
    UCEvent press;
    press.type = UCEventType::MouseDown;
    press.button = UCMouseButton::Left;
    press.pointer = Point2Di(10 + element->GetStyle().buttonSize / 2, 400 - element->GetStyle().controlBarHeight / 2);
    blindPlayed = 0;
    element->OnEvent(press);
    Check(blindPlayed == 0, "its play button does nothing");

    // Failed for another reason: said too, and forgotten with the next video
    blindMissing = { sound };
    blindFailure = "The file is damaged.";
    Check(element->LoadFromFile(path), "opened again");
    element->Play();
    Check(element->GetStageMessage() == "This video cannot be played.\nThe file is damaged.",
          "another failure: " + element->GetStageMessage());
    blindMissing.clear();
    blindFailure.clear();
    Check(element->LoadFromFile(path) && element->GetStageMessage() == "Buffering...", "the next video starts anew");
    element->Unload();
    Check(element->GetStageMessage() == "No video loaded", "and unloaded, nothing of it is left");

    UnregisterVideoCodecPlugin("ucblind");
    UnregisterMediaCodec(MediaCodecKind::Video, "ucblind");
    std::remove(path.c_str());
}

// A small AVI whose picture is in a format no system has a decoder for (the
// second of ATI's VCR formats), with or without a sound everyone plays.
std::string UndecodableAvi(const std::string& name, bool withSound) {
    const auto u16 = [](uint32_t v) { return std::string{ char(v & 0xFF), char((v >> 8) & 0xFF) }; };
    const auto u32 = [&](uint32_t v) { return u16(v & 0xFFFF) + u16(v >> 16); };
    const auto chunk = [&](const std::string& id, const std::string& data) { return id + u32(uint32_t(data.size())) + data; };
    const auto list = [&](const std::string& type, const std::string& data) { return chunk("LIST", type + data); };
    const auto zeros = [&](int n) { std::string s; for (int i = 0; i < n; ++i) s += u32(0); return s; };
    constexpr uint32_t kFrames = 5, kWide = 32, kHigh = 16;

    std::string tracks = list("strl",
        chunk("strh", "vidsVCR2" + zeros(3) + u32(1) + u32(25) + u32(0) + u32(kFrames) + u32(64) + u32(0xFFFFFFFF) +
                      u32(0) + u32(0) + u16(kWide) + u16(kHigh)) +
        chunk("strf", u32(40) + u32(kWide) + u32(kHigh) + u16(1) + u16(24) + "VCR2" + u32(kWide * kHigh * 3) + zeros(4)));
    if (withSound) {
        tracks += list("strl",
            chunk("strh", "auds" + zeros(4) + u32(2) + u32(16000) + u32(0) + u32(1600 * kFrames) + u32(3200) +
                          u32(0xFFFFFFFF) + u32(2) + zeros(2)) +
            chunk("strf", u16(1) + u16(1) + u32(8000) + u32(16000) + u16(2) + u16(16)));
    }
    std::string frames, index;
    const auto frame = [&](const std::string& id, size_t size) {
        index += id + u32(0x10) + u32(uint32_t(frames.size()) + 4) + u32(uint32_t(size));
        frames += chunk(id, std::string(size, '\0'));
    };
    for (uint32_t i = 0; i < kFrames; ++i) {
        frame("00dc", 64);
        if (withSound) frame("01wb", 640);
    }
    const std::string header = chunk("avih", u32(40000) + zeros(2) + u32(0x10) + u32(kFrames) + u32(0) +
                                             u32(withSound ? 2 : 1) + u32(0) + u32(kWide) + u32(kHigh) + zeros(4));
    const std::string path = PathToUtf8(std::filesystem::temp_directory_path() / PathFromUtf8(name));
    std::ofstream(PathFromUtf8(path), std::ios::binary)
        << chunk("RIFF", "AVI " + list("hdrl", header + tracks) + list("movi", frames) + chunk("idx1", index));
    return path;
}

// The same from GStreamer itself. One without its AVI reader lacks that: then
// it is the container that is named, and nothing plays.
void TestGStreamerNamesTheMissingDecoder() {
    IVideoBackend* backend = GetVideoBackend();
    if (!backend || backend->GetName() != "gstreamer") return;
    std::printf("GStreamer names the decoder that is missing\n");
    for (const bool withSound : { false, true }) {
        const std::string what = withSound ? "with a sound: " : "the picture alone: ";
        const std::string path = UndecodableAvi(withSound ? "uc-nodecoder-sound.avi" : "uc-nodecoder.avi", withSound);
        UltraCanvasVideoPlayer player;
        std::atomic<bool> failed{false};
        player.onError = [&failed](const std::string&) { failed = true; };
        if (!player.LoadFromFile(path)) {
            std::printf("  skip %sGStreamer has no playbin here\n", what.c_str());
            std::remove(path.c_str());
            return;
        }
        for (int i = 0; i < 1000 && player.GetMissingDecoders().empty(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        const auto missing = player.GetMissingDecoders();
        Check(missing.size() == 1 && !missing[0].sound && !missing[0].format.empty(),
              what + "one decoder is missing (" + (missing.empty() ? "none" : missing[0].format) + ")");
        const bool readsAvi = !missing.empty() && Has(missing[0].format, "VCR");
        Check(missing.empty() || (readsAvi ? missing[0].broughtBy.empty() : Has(missing[0].broughtBy, "plugins-good")),
              what + "named is only what helps (" + (missing.empty() ? "" : missing[0].broughtBy) + ")");
        if (withSound && readsAvi) {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            Check(!failed, what + "and nothing failed, the sound plays");
        } else {
            for (int i = 0; i < 1000 && !failed; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            Check(failed && player.GetLastError() == DescribeMissingVideoDecoders(missing),
                  what + "the error says so: " + player.GetLastError());
        }
        player.Unload();
        std::remove(path.c_str());
    }
}

// Where the file itself cannot be taken apart it is another package than the
// decoders': the player named gstreamer1.0-libav for all, which reads neither
// of these. A GStreamer that has the right one has nothing to say here.
void TestPackageForTheFileType() {
    IVideoBackend* backend = GetVideoBackend();
    if (!backend || backend->GetName() != "gstreamer") return;
    std::printf("The package that reads the file type\n");
    std::string stream;                                     // 64 empty packets of a transport stream
    for (int i = 0; i < 64; ++i)
        stream += std::string("\x47\x1F\xFF", 3) + char(0x10 | (i & 15)) + std::string(184, '\xFF');
    const std::string windowsMedia = std::string("\x30\x26\xB2\x75\x8E\x66\xCF\x11\xA6\xD9\x00\xAA\x00\x62\xCE\x6C", 16) +
                                     std::string(4096, '\0');
    const struct { const char* file; const std::string& data; const char* set; } files[] = {
        { "uc-filetype.ts", stream, "plugins-bad" },
        { "uc-filetype.wmv", windowsMedia, "plugins-ugly" },
    };
    for (const auto& file : files) {
        const std::filesystem::path path = std::filesystem::temp_directory_path() / file.file;
        std::ofstream(path, std::ios::binary) << file.data;
        UltraCanvasVideoPlayer player;
        std::atomic<bool> failed{false};
        player.onError = [&failed](const std::string&) { failed = true; };
        if (player.LoadFromFile(PathToUtf8(path))) {
            for (int i = 0; i < 1000 && !failed; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const auto missing = player.GetMissingDecoders();
            Check(failed, std::string(file.file) + ": it does not play");
            if (missing.empty()) std::printf("  skip %s: what reads it is here\n", file.file);
            else Check(missing.size() == 1 && !missing[0].sound && Has(missing[0].broughtBy, file.set),
                       std::string(file.file) + ": " + player.GetLastError());
        }
        player.Unload();
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }
}

// A file that begins like an MP4 and goes on with nothing. GStreamer loses the
// error now and then, the busier the computer the more often: the thumbnail then
// took eight seconds and the player never said that it cannot play the file.
void TestDamagedVideosEndAtOnce() {
    IVideoBackend* backend = GetVideoBackend();
    if (!backend || std::string(backend->GetName()) != "gstreamer") return;
    std::printf("Damaged videos, from eight threads at once\n");
    std::error_code ec;
    const std::filesystem::path file = std::filesystem::temp_directory_path(ec) / "uc-damaged-video.mp4";
    {
        const char start[] = "\0\0\0\x20" "ftypisom" "\0\0\2\0" "isomiso2avc1mp41";
        std::ofstream out(file, std::ios::binary);
        out.write(start, sizeof start - 1);
        out.write("\0\0\0\0\0\0\0\0", 8);
    }
    const std::string path = PathToUtf8(file);

    std::mutex m;
    std::condition_variable cv;
    bool finished = false;
    std::thread watchdog([&] {
        std::unique_lock<std::mutex> lock(m);
        if (!cv.wait_for(lock, std::chrono::seconds(100), [&] { return finished; })) {
            std::printf("  FAIL a damaged video held a thread for good\n");
            std::fflush(stdout);
            std::_Exit(1);
        }
    });

    std::atomic<int> pictures{0}, late{0}, silent{0};
    std::vector<std::thread> threads;
    for (int number = 0; number < 8; ++number) {
        threads.emplace_back([&] {
            for (int round = 0; round < 12; ++round) {
                const auto start = std::chrono::steady_clock::now();
                if (CaptureVideoThumbnail(path, {})) ++pictures;
                if (std::chrono::steady_clock::now() - start > std::chrono::seconds(5)) ++late;

                std::mutex told;
                std::condition_variable tell;
                bool failed = false;
                UltraCanvasVideoPlayer player;
                player.onError = [&](const std::string&) {
                    std::lock_guard<std::mutex> lock(told);
                    failed = true;
                    tell.notify_one();
                };
                player.LoadFromFile(path);
                std::unique_lock<std::mutex> lock(told);
                if (!tell.wait_for(lock, std::chrono::seconds(5), [&] { return failed; })) ++silent;
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    {
        std::lock_guard<std::mutex> lock(m);
        finished = true;
    }
    cv.notify_one();
    watchdog.join();
    std::filesystem::remove(file, ec);
    Check(pictures == 0, "none has a thumbnail");
    Check(late == 0, "each is told at once (" + std::to_string(late) + " of 96 took over 5 s)");
    Check(silent == 0, "the player reports each (" + std::to_string(silent) + " of 96 it did not)");
}

void TestBackendStopsRightAfterStart() {
    std::printf("The platform backend, started and stopped at once\n");
    // The GStreamer backend runs an event loop on a thread of its own. A stop
    // that came before that loop had begun to run was lost, the loop then ran
    // for ever and the stop waited for it: the process hung, typically at exit
    // (a static destructor stops the backend), more often the busier the
    // machine. Starting and stopping back to back hits that window almost
    // every time. A watchdog fails the test instead of letting it hang.
    IVideoBackend* backend = GetVideoBackend();
    Check(backend != nullptr, "there is a video backend");
    if (!backend) return;

    std::mutex m;
    std::condition_variable cv;
    bool finished = false;
    std::thread watchdog([&] {
        std::unique_lock<std::mutex> lock(m);
        if (!cv.wait_for(lock, std::chrono::seconds(30), [&] { return finished; })) {
            std::printf("  FAIL the backend did not stop within 30 s of a start\n");
            std::fflush(stdout);
            std::_Exit(1);
        }
    });

    constexpr int kRounds = 200;
    int started = 0;
    for (int i = 0; i < kRounds; ++i) {
        if (backend->Initialize()) ++started;
        backend->Shutdown();
    }
    {
        std::lock_guard<std::mutex> lock(m);
        finished = true;
    }
    cv.notify_one();
    watchdog.join();
    Check(true, std::to_string(kRounds) + " starts and stops, none hung (" + backend->GetName() +
                    (started ? "" : ", which never started here") + ")");
}

} // namespace

int main() {
    std::printf("=== video codec plugin test ===\n");
    TestUnregisteredExtensionIsInert();
    TestRegistrationReachesClassificationAndInventory();
    TestPlayerDecodesThroughThePlugin();
    TestPlayerDestroyedDuringAFrame();
    TestPlayerRefusesNoFile();
    TestUnclaimedSourceBypassesThePlugin();
    TestThumbnailFallsBackToTheDecoder();
    TestDedicatedThumbnailGrabberWins();
    TestUnregisterDropsDecodingButNotRecognition();
    TestMissingDecoderIsSaid();
    TestGStreamerNamesTheMissingDecoder();
    TestPackageForTheFileType();
    TestDamagedVideosEndAtOnce();
    TestBackendStopsRightAfterStart();

    if (failures == 0) {
        std::printf("=== all checks passed ===\n");
        return 0;
    }
    std::printf("=== %d check(s) failed ===\n", failures);
    return 1;
}
