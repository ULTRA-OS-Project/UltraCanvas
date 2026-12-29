// Apps/ChatCube/ui/ChatCubeSounds.cpp
// The sounds ChatCube makes (ChatCubeSounds.h): what each is made of, and
// the thread that plays them.
// Version: 0.2.0 - a device whose id changed since it was chosen is found by its name, before the default
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeSounds.h"

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kRate = 44100;
constexpr double kTwoPi = 6.283185307179586;

// One note of a sound: a sine with a little of its octave above, coming in
// over `attack` seconds, dying away at `decay` (0: held) and going out over
// the last 20 ms, so nothing clicks.
struct Note {
    double hz;
    double start;
    double length;
    double gain;
    double decay;
    double octave = 0.25;
    double attack = 0.006;
};

std::vector<int16_t> Render(const std::vector<Note>& notes, double seconds) {
    const int frames = static_cast<int>(kRate * seconds);
    std::vector<int16_t> pcm(static_cast<size_t>(frames), 0);
    for (const Note& n : notes) {
        const int from = static_cast<int>(n.start * kRate);
        const int count = static_cast<int>(n.length * kRate);
        for (int i = 0; i < count && from + i < frames; ++i) {
            const double t = static_cast<double>(i) / kRate;
            const double attack = std::min(1.0, t / n.attack);
            const double decay = std::exp(-t * n.decay);
            const double tail = std::min(1.0, (n.length - t) / 0.02);
            const double v = n.gain * attack * decay * tail *
                             (std::sin(kTwoPi * n.hz * t) + n.octave * std::sin(2.0 * kTwoPi * n.hz * t));
            const int sum = pcm[static_cast<size_t>(from + i)] + static_cast<int>(v * 32767.0);
            pcm[static_cast<size_t>(from + i)] = static_cast<int16_t>(std::max(-32767, std::min(32767, sum)));
        }
    }
    return pcm;
}

std::vector<char> ToWav(const std::vector<int16_t>& pcm) {
    std::vector<char> out;
    out.reserve(44 + pcm.size() * 2);
    auto put32 = [&out](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
    auto put16 = [&out](uint16_t v) { for (int i = 0; i < 2; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
    auto tag = [&out](const char* t) { out.insert(out.end(), t, t + 4); };
    const uint32_t dataBytes = static_cast<uint32_t>(pcm.size() * 2);
    tag("RIFF"); put32(36 + dataBytes); tag("WAVE");
    tag("fmt "); put32(16); put16(1); put16(1); put32(kRate); put32(kRate * 2); put16(2); put16(16);
    tag("data"); put32(dataBytes);
    for (int16_t s : pcm) put16(static_cast<uint16_t>(s));
    return out;
}

// A message sound that played less than this ago is not played again.
std::chrono::milliseconds Gap(SoundEvent event) {
    switch (event) {
        case SoundEvent::MessageIn:  return std::chrono::milliseconds(1500);
        case SoundEvent::MessageOut: return std::chrono::milliseconds(400);
        default: break;
    }
    return std::chrono::milliseconds(0);
}

// The id of the output device listed with this name now, "" when there is none.
std::string OutputNamed(const std::string& name) {
    if (name.empty()) return std::string();
    for (const AudioDeviceInfo& device : UltraCanvasAudioDevices::ListOutputDevices())
        if (device.name == name) return device.id;
    return std::string();
}

} // namespace

const char* SoundEventKey(SoundEvent event) {
    switch (event) {
        case SoundEvent::Ring:       return "ring";
        case SoundEvent::Calling:    return "calling";
        case SoundEvent::CallEnded:  return "call-ended";
        case SoundEvent::MessageIn:  return "message-in";
        case SoundEvent::MessageOut: break;
    }
    return "message-out";
}

std::string SoundEventName(SoundEvent event) {
    switch (event) {
        case SoundEvent::Ring:       return Tr("Someone calls you");
        case SoundEvent::Calling:    return Tr("You call someone");
        case SoundEvent::CallEnded:  return Tr("A call ended");
        case SoundEvent::MessageIn:  return Tr("A message came");
        case SoundEvent::MessageOut: break;
    }
    return Tr("A message was sent");
}

bool SoundRepeats(SoundEvent event) {
    return event == SoundEvent::Ring || event == SoundEvent::Calling;
}

SoundChoice SoundChoice::FromSetting(const std::string& text) {
    SoundChoice choice;
    if (text.empty() || text == "default") return choice;
    if (text == "none") {
        choice.kind = Kind::Silent;
        return choice;
    }
    choice.kind = Kind::File;
    choice.file = text;
    return choice;
}

std::string SoundChoice::ToSetting() const {
    switch (kind) {
        case Kind::Silent: return "none";
        case Kind::File:   return file.empty() ? "default" : file;
        case Kind::BuiltIn: break;
    }
    return "default";
}

std::vector<char> MakeSoundWav(SoundEvent event) {
    switch (event) {
        case SoundEvent::Ring:
            // A rising chord, struck twice, then the pause before it rings again.
            return ToWav(Render({{659.25, 0.00, 0.50, 0.24, 5.0}, {830.61, 0.14, 0.50, 0.24, 5.0},
                                 {987.77, 0.28, 0.50, 0.24, 5.0}, {1318.51, 0.42, 0.70, 0.26, 4.0},
                                 {659.25, 1.10, 0.50, 0.24, 5.0}, {830.61, 1.24, 0.50, 0.24, 5.0},
                                 {987.77, 1.38, 0.50, 0.24, 5.0}, {1318.51, 1.52, 0.80, 0.26, 3.5}},
                                3.4));
        case SoundEvent::Calling:
            // The tone a telephone gives while the other one rings: a second
            // of it, held and quiet, and three of silence.
            return ToWav(Render({{425.0, 0.0, 1.0, 0.11, 0.0, 0.05, 0.03}}, 4.0));
        case SoundEvent::CallEnded:
            // Two notes, the second lower.
            return ToWav(Render({{587.33, 0.00, 0.22, 0.24, 8.0}, {440.0, 0.16, 0.30, 0.24, 8.0}}, 0.5));
        case SoundEvent::MessageIn:
            // Two soft notes, the second a fourth above the first.
            return ToWav(Render({{880.0, 0.00, 0.22, 0.28, 9.0}, {1174.66, 0.12, 0.34, 0.28, 9.0}}, 0.48));
        case SoundEvent::MessageOut:
            break;
    }
    // Short and quiet, going up: it is heard with every message written.
    return ToWav(Render({{1046.5, 0.00, 0.07, 0.15, 18.0}, {1567.98, 0.05, 0.13, 0.15, 18.0}}, 0.22));
}

Sounds::Sounds(std::string cacheFolder) : cacheFolder_(std::move(cacheFolder)) {}

Sounds::~Sounds() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_one();
    if (thread_.joinable()) thread_.join();
}

void Sounds::Post(Command command) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stop_) return;
    // Nothing to stop where nothing ever played.
    if (!thread_.joinable()) {
        if (command.kind != Command::Kind::Play && command.kind != Command::Kind::Preview) return;
        thread_ = std::thread([this]() { Loop(); });
    }
    if (!command.ownDevice && (command.kind == Command::Kind::Play || command.kind == Command::Kind::Preview)) {
        command.device = device_;
        command.deviceName = deviceName_;
    }
    commands_.push_back(std::move(command));
    wake_.notify_one();
}

void Sounds::SetChoices(const SoundChoices& choices) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (choices_ == choices) return;
        choices_ = choices;
    }
    Command command;
    command.kind = Command::Kind::Reset;
    Post(std::move(command));
}

void Sounds::SetOutputDevice(const std::string& deviceId, const std::string& deviceName) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        deviceName_ = deviceName;
        if (device_ == deviceId) return;
        device_ = deviceId;
    }
    Command command;
    command.kind = Command::Kind::Reset;
    Post(std::move(command));
}

void Sounds::Play(SoundEvent event) {
    Command command;
    command.kind = Command::Kind::Play;
    command.event = event;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        command.choice = choices_.Get(event);
    }
    if (command.choice.kind == SoundChoice::Kind::Silent) return;
    const auto gap = Gap(event);
    if (gap.count() > 0) {
        const auto now = std::chrono::steady_clock::now();
        auto last = lastPlayed_.find(event);
        if (last != lastPlayed_.end() && now - last->second < gap) return;
        lastPlayed_[event] = now;
    }
    Post(std::move(command));
}

void Sounds::Stop(SoundEvent event) {
    Command command;
    command.kind = Command::Kind::Stop;
    command.event = event;
    Post(std::move(command));
}

void Sounds::StopAll() {
    Command command;
    command.kind = Command::Kind::StopAll;
    Post(std::move(command));
}

void Sounds::Preview(SoundEvent event, const SoundChoice& choice) {
    Command command;
    command.kind = Command::Kind::Preview;
    command.event = event;
    command.choice = choice;
    Post(std::move(command));
}

void Sounds::Preview(SoundEvent event, const SoundChoice& choice, const std::string& deviceId,
                     const std::string& deviceName) {
    Command command;
    command.kind = Command::Kind::Preview;
    command.event = event;
    command.choice = choice;
    command.device = deviceId;
    command.deviceName = deviceName;
    command.ownDevice = true;
    Post(std::move(command));
}

std::string Sounds::BuiltInPath(SoundEvent event) {
    const std::filesystem::path path =
        PathFromUtf8(cacheFolder_) / PathFromUtf8(std::string("sound-") + SoundEventKey(event) + ".wav");
    if (!written_[event]) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        const std::vector<char> wav = MakeSoundWav(event);
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(wav.data(), static_cast<std::streamsize>(wav.size()));
        if (!file) return std::string();
        written_[event] = true;
    }
    return PathToUtf8(path);
}

bool Sounds::StartFile(Loaded& slot, const std::string& path, const std::string& device, bool repeat) {
    if (path.empty()) return false;
    if (!slot.player || slot.path != path || slot.device != device) {
        if (slot.player) slot.player->Stop();
        slot = Loaded();
        auto player = std::make_shared<UltraCanvasAudioPlayer>();
        if (!device.empty()) player->SetOutputDevice(device);
        if (!player->LoadFromFile(path)) return false;
        slot.player = player;
        slot.path = path;
        slot.device = device;
    }
    // From its start again: Stop rewinds.
    slot.player->Stop();
    slot.player->SetLoop(repeat);
    if (slot.player->Play()) return true;
    slot = Loaded();
    return false;
}

void Sounds::Start(Loaded& slot, const Command& command, bool repeat) {
    const SoundChoice& choice = command.choice;
    if (choice.kind == SoundChoice::Kind::Silent) {
        if (slot.player) slot.player->Stop();
        return;
    }
    // The person's file, then ChatCube's own sound; on the chosen device - by
    // its id, then by its name, looked up only when the id opens nothing -
    // then on the system's default.
    std::vector<std::string> paths;
    if (choice.kind == SoundChoice::Kind::File && !choice.file.empty()) paths.push_back(choice.file);
    paths.push_back(BuiltInPath(command.event));
    std::string named;
    bool looked = false;
    for (const std::string& path : paths) {
        if (StartFile(slot, path, command.device, repeat)) return;
        if (command.device.empty()) continue;
        if (!looked) named = OutputNamed(command.deviceName);
        looked = true;
        if (!named.empty() && named != command.device && StartFile(slot, path, named, repeat)) return;
        if (StartFile(slot, path, std::string(), repeat)) return;
    }
}

void Sounds::Loop() {
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        wake_.wait(lock, [this]() { return stop_ || !commands_.empty(); });
        if (stop_) break;
        const Command command = std::move(commands_.front());
        commands_.pop_front();
        lock.unlock();
        switch (command.kind) {
            case Command::Kind::Play:
                Start(players_[command.event], command, SoundRepeats(command.event));
                break;
            case Command::Kind::Preview:
                Start(preview_, command, false);
                break;
            case Command::Kind::Stop: {
                auto it = players_.find(command.event);
                if (it != players_.end() && it->second.player) it->second.player->Stop();
                break;
            }
            case Command::Kind::StopAll:
                for (auto& entry : players_)
                    if (entry.second.player) entry.second.player->Stop();
                if (preview_.player) preview_.player->Stop();
                break;
            case Command::Kind::Reset:
                // Another sound or another device: what is loaded goes.
                for (auto& entry : players_)
                    if (entry.second.player) entry.second.player->Stop();
                players_.clear();
                if (preview_.player) preview_.player->Stop();
                preview_ = Loaded();
                break;
        }
        lock.lock();
    }
    lock.unlock();
    // The players go on the thread that used them.
    for (auto& entry : players_)
        if (entry.second.player) entry.second.player->Stop();
    players_.clear();
    if (preview_.player) preview_.player->Stop();
    preview_ = Loaded();
}

} // namespace ChatCube
