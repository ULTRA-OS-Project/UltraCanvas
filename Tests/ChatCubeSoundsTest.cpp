// Tests/ChatCubeSoundsTest.cpp
// ChatCube's sounds and devices, the parts that need no sound card
// (Apps/ChatCube/ui/ChatCubeSounds.cpp, ChatCubeCallDevices.cpp):
//   - each event's own sound is a WAV file as the player reads one - 16-bit
//     mono at 44.1 kHz, as long as its header says - that is heard, never
//     clipped, and starts and ends without a click;
//   - the ring and the calling tone, which repeat, end in the pause before
//     their next turn, and the other sounds are short;
//   - a choice survives the settings file ("default", "none", a path), and
//     anything unreadable is ChatCube's own sound, never silence;
//   - a chosen device is found by its id, by its name once the system gave
//     it another id, and not at all while it is unplugged;
//   - the devices handed to the calls are the ones chosen, each with its
//     name (UltraRtc_GetPreferredDevices), the ring's device not among them;
//   - what a call made of a change is said for a device that would not open,
//     and only for one (DeviceMoveNote);
//   - playing and stopping with no sound card neither blocks nor crashes.
// Opens no window.
// Version: 1.1.0 - the names handed to the calls, ResolveDevice, DeviceMoveNote
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "ChatCubeCallDevices.h"
#include "ChatCubeSounds.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraRTC/UltraRTC.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace ChatCube;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

namespace {

uint32_t U32(const std::vector<char>& wav, size_t at) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) v = (v << 8) | static_cast<uint8_t>(wav[at + static_cast<size_t>(i)]);
    return v;
}

uint16_t U16(const std::vector<char>& wav, size_t at) {
    return static_cast<uint16_t>(static_cast<uint8_t>(wav[at]) | (static_cast<uint8_t>(wav[at + 1]) << 8));
}

// The samples of a WAV as MakeSoundWav writes one; empty when it is not one.
std::vector<int16_t> Samples(const std::vector<char>& wav) {
    std::vector<int16_t> pcm;
    if (wav.size() < 44 || std::memcmp(wav.data(), "RIFF", 4) != 0 || std::memcmp(wav.data() + 8, "WAVE", 4) != 0 ||
        std::memcmp(wav.data() + 12, "fmt ", 4) != 0 || std::memcmp(wav.data() + 36, "data", 4) != 0)
        return pcm;
    if (U32(wav, 4) != wav.size() - 8) return pcm;                 // the RIFF size
    if (U16(wav, 20) != 1 || U16(wav, 22) != 1) return pcm;        // PCM, mono
    if (U32(wav, 24) != 44100 || U16(wav, 34) != 16) return pcm;   // 44.1 kHz, 16 bits
    const uint32_t bytes = U32(wav, 40);
    if (bytes != wav.size() - 44 || bytes % 2 != 0) return pcm;
    for (size_t at = 44; at + 1 < wav.size(); at += 2) pcm.push_back(static_cast<int16_t>(U16(wav, at)));
    return pcm;
}

int Peak(const std::vector<int16_t>& pcm, size_t from, size_t to) {
    int peak = 0;
    for (size_t i = from; i < to && i < pcm.size(); ++i) peak = std::max(peak, std::abs(static_cast<int>(pcm[i])));
    return peak;
}

} // namespace

int main() {
    // ===== the sounds themselves =====
    std::set<std::string> keys;
    for (SoundEvent event : kAllSoundEvents) {
        const std::string key = SoundEventKey(event);
        keys.insert(key);
        const std::vector<char> wav = MakeSoundWav(event);
        const std::vector<int16_t> pcm = Samples(wav);
        TEST(key + ": a 16-bit mono WAV at 44.1 kHz, as long as its header says", !pcm.empty());
        if (pcm.empty()) continue;
        const double seconds = static_cast<double>(pcm.size()) / 44100.0;
        const int peak = Peak(pcm, 0, pcm.size());
        TEST(key + ": heard", peak > 2000);
        TEST(key + ": not clipped", peak < 32000);
        TEST(key + ": no click at its start or its end", std::abs(pcm.front()) < 400 && std::abs(pcm.back()) < 400);
        if (SoundRepeats(event)) {
            TEST(key + ": a turn of three to five seconds", seconds >= 3.0 && seconds <= 5.0);
            // The pause before the next turn: the last second is silent.
            TEST(key + ": ends in a pause", Peak(pcm, pcm.size() - 44100, pcm.size()) < 200);
        } else {
            TEST(key + ": short", seconds > 0.1 && seconds < 1.0);
        }
        TEST(key + ": has a name", !SoundEventName(event).empty());
    }
    TEST("every event has a key of its own", keys.size() == kAllSoundEvents.size());
    TEST("the ring and the calling tone repeat, the others do not",
         SoundRepeats(SoundEvent::Ring) && SoundRepeats(SoundEvent::Calling) && !SoundRepeats(SoundEvent::CallEnded) &&
             !SoundRepeats(SoundEvent::MessageIn) && !SoundRepeats(SoundEvent::MessageOut));

    // ===== a choice, as the settings file keeps it =====
    TEST("nothing set is ChatCube's own sound", SoundChoice::FromSetting("").kind == SoundChoice::Kind::BuiltIn);
    TEST("\"default\" is ChatCube's own sound", SoundChoice::FromSetting("default").kind == SoundChoice::Kind::BuiltIn);
    TEST("\"none\" is no sound", SoundChoice::FromSetting("none").kind == SoundChoice::Kind::Silent);
    const SoundChoice file = SoundChoice::FromSetting("/home/me/\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA/ring.ogg");
    TEST("anything else is a file", file.kind == SoundChoice::Kind::File &&
                                        file.file == "/home/me/\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA/ring.ogg");
    for (const char* text : {"default", "none", "/tmp/a sound.wav"})
        TEST(std::string("written as it was read: ") + text, SoundChoice::FromSetting(text).ToSetting() == text);
    SoundChoice noFile;
    noFile.kind = SoundChoice::Kind::File;
    TEST("a file choice without a file is written as the default", noFile.ToSetting() == "default");
    SoundChoices choices;
    choices.Set(SoundEvent::CallEnded, SoundChoice::FromSetting("none"));
    TEST("a choice is its event's alone",
         choices.Get(SoundEvent::CallEnded).kind == SoundChoice::Kind::Silent &&
             choices.Get(SoundEvent::Ring).kind == SoundChoice::Kind::BuiltIn &&
             choices.Get(SoundEvent::MessageOut).kind == SoundChoice::Kind::BuiltIn);

    // ===== a chosen device among those there are =====
    const std::vector<DeviceEntry> list = {{"in:usb-headset", "USB headset", false},
                                           {"in:built-in", "Built-in microphone", true},
                                           {"in:webcam", "Webcam", false}};
    TEST("the system's choice is no entry", FindDevice(DeviceChoice(), list) == -1);
    TEST("found by its id", FindDevice({"in:built-in", "Built-in microphone"}, list) == 1);
    TEST("the id wins over the name", FindDevice({"in:webcam", "USB headset"}, list) == 2);
    TEST("found by its name once the system gave it another id", FindDevice({"in:hw:2,0", "USB headset"}, list) == 0);
    TEST("unplugged: not there", FindDevice({"in:gone", "Conference speaker"}, list) == -1);
    TEST("unplugged, and no name kept: not there", FindDevice({"in:gone", ""}, list) == -1);

    TEST("to open: the id it has now", ResolveDevice({"in:hw:2,0", "USB headset"}, list) == "in:usb-headset");
    TEST("to open, unplugged: the id kept", ResolveDevice({"in:gone", "Conference speaker"}, list) == "in:gone");
    TEST("to open, the system's choice: none", ResolveDevice(DeviceChoice(), list).empty());

    // ===== the devices of a call =====
    CallDevices devices;
    devices.microphone = {"in:usb-headset", "USB headset"};
    devices.speaker = {"out:usb-headset", "USB headset"};
    devices.ringer = {"out:loudspeakers", "Loudspeakers"};
    devices.camera = {"/dev/video2", "Webcam"};
    TEST("no call goes on: there is nothing to say", DeviceMoveNote(ApplyCallDevices(devices)).empty());
    const UltraRtcDevices used = UltraRtc_GetPreferredDevices();
    TEST("the calls use the microphone, speaker and camera chosen",
         used.microphone == "in:usb-headset" && used.speaker == "out:usb-headset" && used.camera == "/dev/video2");
    TEST("each with its name, to be found by once its id changed",
         used.microphoneName == "USB headset" && used.speakerName == "USB headset" && used.cameraName == "Webcam");
    ApplyCallDevices(CallDevices());
    TEST("and the system's again", UltraRtc_GetPreferredDevices().microphone.empty() &&
                                       UltraRtc_GetPreferredDevices().speaker.empty() &&
                                       UltraRtc_GetPreferredDevices().camera.empty());

    // ===== what a change came to, in words =====
    UltraRtcDevicesMoved moved;
    TEST("nothing in use: nothing to say", DeviceMoveNote(moved).empty());
    moved.microphone = moved.speaker = moved.camera = UltraRtcDeviceMove::Moved;
    TEST("all moved: nothing to say", DeviceMoveNote(moved).empty());
    moved.microphone = UltraRtcDeviceMove::FellBack;
    TEST("the system's in its place: said", DeviceMoveNote(moved) ==
         "The microphone could not be opened. The call uses the system's choice instead.");
    moved.microphone = UltraRtcDeviceMove::Moved;
    moved.speaker = UltraRtcDeviceMove::Kept;
    TEST("the one before goes on: said",
         DeviceMoveNote(moved) == "The speaker could not be opened. The call goes on with the one before.");
    moved.camera = UltraRtcDeviceMove::Lost;
    moved.speaker = UltraRtcDeviceMove::Lost;
    TEST("two gone: both named",
         DeviceMoveNote(moved) == "The speaker could not be opened. The camera could not be opened.");

    // ===== playing, with or without a sound card =====
    std::error_code ec;
    const std::filesystem::path folder = std::filesystem::temp_directory_path(ec) / "chatcube-sounds-test";
    std::filesystem::remove_all(folder, ec);
    {
        Sounds sounds(UltraCanvas::PathToUtf8(folder));
        const auto began = std::chrono::steady_clock::now();
        sounds.Stop(SoundEvent::Ring);                      // nothing ever played
        sounds.Play(SoundEvent::Ring);
        sounds.Play(SoundEvent::MessageIn);
        sounds.Play(SoundEvent::MessageIn);                 // a moment later: not again
        sounds.SetOutputDevice("out:no-such-device", "No such device");     // gives way to the default
        sounds.Play(SoundEvent::Calling);
        SoundChoices silent;
        silent.Set(SoundEvent::MessageOut, SoundChoice::FromSetting("none"));
        silent.Set(SoundEvent::CallEnded, SoundChoice::FromSetting("/no/such/file.wav"));   // ChatCube's own instead
        sounds.SetChoices(silent);
        sounds.Play(SoundEvent::MessageOut);
        sounds.Play(SoundEvent::CallEnded);
        sounds.Preview(SoundEvent::Ring, SoundChoice());
        sounds.Preview(SoundEvent::Ring, SoundChoice(), "");
        sounds.Preview(SoundEvent::Ring, SoundChoice(), "out:gone", "Gone");
        const double asked = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        TEST("asking for a sound returns at once", asked < 0.5);
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        sounds.Stop(SoundEvent::Calling);
        sounds.StopAll();
    }
    TEST("the sounds' thread ended with them", true);
    // What was played was written first: ChatCube's own sound of each event asked for.
    for (const char* name : {"sound-ring.wav", "sound-calling.wav", "sound-message-in.wav", "sound-call-ended.wav"})
        TEST(std::string("written to the cache: ") + name,
             std::filesystem::exists(folder / UltraCanvas::PathFromUtf8(name)));
    TEST("a silent event's sound is not written", !std::filesystem::exists(folder / "sound-message-out.wav"));
    std::filesystem::remove_all(folder, ec);

    std::cerr << testCount - failCount << " of " << testCount << " tests passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
