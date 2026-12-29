// Apps/ChatCube/ui/ChatCubeSounds.h
// The sounds ChatCube makes: someone calls (a ring, again and again until
// the call is answered), you call (the calling tone, the same way), a call
// ended, a message came, a message went out.
//
//   sounds.SetChoices(settings.sounds);          // which sound for which event
//   sounds.SetOutputDevice(deviceId, name);      // "" = the system's default
//   sounds.Play(SoundEvent::Ring);               // returns at once
//   sounds.Stop(SoundEvent::Ring);               // answered, declined, given up
//
// Each event has a sound of ChatCube's own, made here - a few soft notes,
// written once into ChatCube's cache folder as a WAV and played from there,
// so there is no sound file to ship - and the person may put a file of
// theirs in its place, or nothing (SoundChoice). A file that cannot be
// played gives way to ChatCube's own sound: a ring that is silent because a
// file was moved would be a missed call.
//
// Everything that touches the sound device runs on a thread of its own:
// opening the device the first time, and starting and stopping it, waits for
// the system's sound server, and the window must not wait with it.
//
// Version: 0.2.0 - SetOutputDevice and Preview take the device's name too: it is found by that once its id changed
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasAudioPlayer;
}

namespace ChatCube {

enum class SoundEvent { Ring, Calling, CallEnded, MessageIn, MessageOut };

constexpr std::array<SoundEvent, 5> kAllSoundEvents = {SoundEvent::Ring, SoundEvent::Calling, SoundEvent::CallEnded,
                                                       SoundEvent::MessageIn, SoundEvent::MessageOut};

// The event's name in settings.json and in its WAV file's name: "ring",
// "calling", "call-ended", "message-in", "message-out".
const char* SoundEventKey(SoundEvent event);
// What the Settings window calls it: "Someone calls you", ...
std::string SoundEventName(SoundEvent event);
// A sound that goes on until it is stopped (the ring, the calling tone).
bool SoundRepeats(SoundEvent event);

// What plays for one event.
struct SoundChoice {
    enum class Kind { BuiltIn, Silent, File };
    Kind        kind = Kind::BuiltIn;
    std::string file;                   // Kind::File: the sound file (UTF-8)

    // As settings.json keeps it: "default", "none", or the file's path.
    static SoundChoice FromSetting(const std::string& text);
    std::string ToSetting() const;
    bool operator==(const SoundChoice& other) const { return kind == other.kind && file == other.file; }
    bool operator!=(const SoundChoice& other) const { return !(*this == other); }
};

// The choice for every event.
struct SoundChoices {
    std::array<SoundChoice, kAllSoundEvents.size()> choices;

    const SoundChoice& Get(SoundEvent event) const { return choices[static_cast<size_t>(event)]; }
    void Set(SoundEvent event, SoundChoice choice) { choices[static_cast<size_t>(event)] = std::move(choice); }
    bool operator==(const SoundChoices& other) const { return choices == other.choices; }
};

// ChatCube's own sound for the event: a WAV file's bytes, 16-bit mono PCM at
// 44.1 kHz. A repeating sound ends in the pause before its next turn, so
// played in a loop it rings as a telephone does.
std::vector<char> MakeSoundWav(SoundEvent event);

class Sounds {
public:
    // cacheFolder: where the built-in sounds' WAV files are written (UTF-8).
    explicit Sounds(std::string cacheFolder);
    ~Sounds();
    Sounds(const Sounds&) = delete;
    Sounds& operator=(const Sounds&) = delete;

    // Which sound each event has. A change ends whatever is playing.
    void SetChoices(const SoundChoices& choices);
    // The device the sounds play on ("" = the system's default). One that is
    // not there under its id is looked for by its name, as it is listed; one
    // that will not open gives way to the default.
    void SetOutputDevice(const std::string& deviceId, const std::string& deviceName = std::string());

    // Plays the event's sound from its start; a repeating one goes on until
    // Stop. Nothing for an event set to no sound, and nothing for a message
    // sound that played a moment ago (a burst of messages chimes once).
    // Returns at once.
    void Play(SoundEvent event);
    // Ends the event's sound if it is playing.
    void Stop(SoundEvent event);
    // Ends every sound.
    void StopAll();
    // The Settings window's Play button: `choice` once, whatever is set for
    // the event (a silent choice plays nothing), a repeating sound one turn.
    void Preview(SoundEvent event, const SoundChoice& choice);
    // The same on a device of the caller's choosing ("" = the system's
    // default) - the speaker's test.
    void Preview(SoundEvent event, const SoundChoice& choice, const std::string& deviceId,
                 const std::string& deviceName = std::string());

private:
    struct Command {
        enum class Kind { Play, Stop, StopAll, Preview, Reset };
        Kind        kind = Kind::Play;
        SoundEvent  event = SoundEvent::MessageIn;
        SoundChoice choice;             // Play, Preview: what to play
        std::string device;             // Play, Preview: where
        std::string deviceName;         // and the name that device has
        bool        ownDevice = false;  // `device` is the caller's, not the one set for the sounds
    };
    // A sound loaded, and what it was loaded from.
    struct Loaded {
        std::shared_ptr<UltraCanvas::UltraCanvasAudioPlayer> player;
        std::string path;
        std::string device;
    };
    void Post(Command command);
    void Loop();                        // the sounds' thread
    // On that thread:
    void Start(Loaded& slot, const Command& command, bool repeat);
    bool StartFile(Loaded& slot, const std::string& path, const std::string& device, bool repeat);
    std::string BuiltInPath(SoundEvent event);

    std::string cacheFolder_;
    std::mutex mutex_;                  // commands_, choices_, device_, deviceName_, stop_
    std::condition_variable wake_;
    std::deque<Command> commands_;
    SoundChoices choices_;
    std::string device_, deviceName_;
    bool stop_ = false;
    std::thread thread_;                // started by the first sound
    std::map<SoundEvent, std::chrono::steady_clock::time_point> lastPlayed_;   // the caller's thread
    // The thread's own: a player an event, kept between plays, and the
    // Settings window's.
    std::map<SoundEvent, Loaded> players_;
    Loaded preview_;
    std::map<SoundEvent, bool> written_;
};

} // namespace ChatCube
