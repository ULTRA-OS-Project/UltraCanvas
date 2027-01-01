// Apps/UltraDesktop/ui/UltraDesktopRadio.h
// Internet radio for the widget board, with no UI: the stations and the
// player.
//
// The stations come from Radio Browser (radio-browser.info), an open directory
// kept by its users, asked without an account and without a key. It asks two
// things of a program: to say in its User-Agent which one it is, and to tell
// it when a station is played (CountRadioPlay), which is what its order "most
// listened to" is made from. Only stations that send MP3 are asked for: it is
// what UCAudioStreamDecoder decodes on every platform.
//
// A station is a web address that never stops answering. RadioPlayer reads it
// on one thread and decodes it on another; the sound goes to the desktop's
// output (UltraCanvasAudioPlayer's sink). Between the sound a station can send
// the title of what is on (RadioSound takes the two apart).
// Version: 0.2.0 - RadioStation::languages, LanguagesOf
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraDesktop {

// ===== THE STATIONS =====

struct RadioStation {
    std::string id;            // the directory's, for CountRadioPlay; "" for an address typed in
    std::string name;          // "Deutschlandfunk"
    std::string address;       // "https://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"
    std::string tags;          // "news, culture": at most three, as the station's listeners wrote them
    std::string country;       // "DE"; "" when not given
    std::vector<std::string> languages;   // as RadioQuery::language: {"de", "en"}; empty when not given
    int bitrate = 0;           // kbit/s; 0 when not given
};

struct RadioStations {
    bool ok = false;
    std::string error;
    std::vector<RadioStation> stations;   // the most listened to first
};

// What to ask for: any of the three may be empty; a country and a language: its stations in that one.
struct RadioQuery {
    std::string country;       // "DE"
    std::string language;      // a tag as NewsLanguage's: "de"
    std::string name;          // a part of the station's name
    bool operator==(const RadioQuery&) const = default;
};

// Whether the directory can be asked for the stations in this language.
bool IsRadioLanguage(const std::string& tag);
// The request for them, without the server: "/json/stations/search?...".
std::string RadioStationsPath(const RadioQuery& query, int count = 100);
// Reads the directory's answer; a station that cannot be played here, or is there twice, is left out.
// A letter the directory has lost (U+FFFD in "S\uFFFDdwestfalen") is put back when another station's name or
// the station's own address tells which it was.
RadioStations ParseRadioStations(const std::string& json);
// The languages the stations of a list send in, the one of the most stations first.
std::vector<std::string> LanguagesOf(const RadioStations& list);
// Asks the directory, one of its servers after the other. Blocking.
RadioStations FetchRadioStations(const RadioQuery& query);
// Tells the directory that a station is being played. Blocking; it does not matter whether it arrives.
void CountRadioPlay(const std::string& id);

// ===== A STATION'S STREAM =====

// The first address in a playlist file (M3U or PLS), which is what some
// stations give out as theirs; "" when there is none.
std::string PlaylistAddress(const std::string& text);

// The bytes of a station that sends titles: after every `every` bytes of sound
// a byte says how long the title's block is, most often 0. With 0 for `every`
// all of it is sound.
class RadioSound {
public:
    explicit RadioSound(size_t every = 0) : every_(every), left_(every) {}
    // Hands on the sound in `data`, and each title that is complete ("" when the station takes it back).
    void Feed(const uint8_t* data, size_t size, const std::function<void(const uint8_t*, size_t)>& sound,
              const std::function<void(const std::string&)>& title);

private:
    size_t every_;
    size_t left_;              // sound until the next length byte
    size_t block_ = 0;         // of the title's block, still to come
    std::string text_;
};

// "StreamTitle='Artist - Song';StreamUrl='';" -> "Artist - Song", as UTF-8: many stations write Latin-1.
std::string RadioTitle(const std::string& block);

// ===== THE PLAYER =====

enum class RadioState { Stopped, Connecting, Playing, Failed };

struct RadioStatus {
    RadioState state = RadioState::Stopped;
    std::string address;       // of the station played last
    std::string title;         // what is on, when the station says so
    std::string error;         // why not, when Failed
};

// Plays one station at a time. The calls return at once, on any one thread.
class RadioPlayer {
public:
    // Where the sound goes: the desktop's output, or a test's own.
    class Output {
    public:
        virtual ~Output() = default;
        virtual bool Open(int sampleRate, int channels, double seconds) = 0;   // room for that much; not running yet
        virtual size_t Push(const float* samples, size_t frames) = 0;          // how many there was room for
        virtual double Queued() = 0;                                           // seconds not heard yet
        virtual void Run(bool on) = 0;
        virtual void SetVolume(float volume) = 0;                              // 0..1
    };

    // `changed` is called on the player's threads when the status is another.
    explicit RadioPlayer(std::function<void()> changed, std::function<std::unique_ptr<Output>()> output = {});
    ~RadioPlayer();
    RadioPlayer(const RadioPlayer&) = delete;
    RadioPlayer& operator=(const RadioPlayer&) = delete;

    void Play(const std::string& address);
    void Stop();
    void SetVolume(float volume);   // 0..1, as loud as it sounds, not as the samples are
    RadioStatus GetStatus() const;

    struct Session;            // one station being played

private:
    void End();
    void DropFinished();

    std::function<void()> changed_;
    std::function<std::unique_ptr<Output>()> output_;
    std::shared_ptr<Session> session_;
    std::vector<std::shared_ptr<Session>> ending_;   // stopped, their threads not yet back
    float volume_ = 0.7f;
};

} // namespace UltraDesktop
