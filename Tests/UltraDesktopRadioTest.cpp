// Tests/UltraDesktopRadioTest.cpp
// The widget board's radio with no internet and no sound card: Radio Browser's
// answer, the request for it, letters it has lost, playlists and the titles between the sound; and
// the player against a station on this machine - it plays, it says what is on,
// it goes on after a gap and after a connection that breaks off, it stops at
// once, and it says why when it cannot play.
//
// `--check-radio [country]` does use the network: it asks the directory for
// the country's stations and reads the first of them for a moment.
// `--check-radio languages` asks for the stations in each language on offer.
// Version: 0.2.0 - the languages of the stations
// Version: 0.1.1 - letters the directory has lost
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "ToneMp3.h"
#include "UltraDesktopRadio.h"
#ifdef ULTRADESKTOP_HAVE_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetSocket.h"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace UltraDesktop;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

using Clock = std::chrono::steady_clock;

bool Within(double seconds, const std::function<bool()>& done) {
    const auto end = Clock::now() + std::chrono::duration<double>(seconds);
    while (Clock::now() < end) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return done();
}

void TestStations() {
    std::cout << "The stations\n";
    const RadioStations list = ParseRadioStations(R"([
        {"stationuuid": "a-1", "name": " Radio\tEins ", "url": "https://one.example.org/listen.pls",
         "url_resolved": "https://one.example.org/live", "tags": "news, culture,,talk,music", "countrycode": "DE",
         "codec": "MP3", "bitrate": 128, "hls": 0},
        {"stationuuid": "a-2", "name": "radio eins", "url": "https://two.example.org/", "url_resolved": "https://two.example.org/",
         "codec": "MP3", "bitrate": 64, "hls": 0},
        {"stationuuid": "a-3", "name": "Same stream", "url_resolved": "https://one.example.org/live", "codec": "MP3"},
        {"stationuuid": "a-4", "name": "Segments", "url_resolved": "https://four.example.org/a.m3u8", "codec": "MP3", "hls": 1},
        {"stationuuid": "a-5", "name": "Other sound", "url_resolved": "https://five.example.org/", "codec": "AAC+"},
        {"stationuuid": "a-6", "name": "No address", "url_resolved": "", "codec": "MP3"},
        {"stationuuid": "a-7", "name": "Not the web", "url_resolved": "file:///etc/passwd", "codec": "MP3"},
        {"stationuuid": "a-8", "name": "Unresolved", "url": "http://eight.example.org:8000/", "url_resolved": "", "codec": "MP3"}
    ])");
    Check(list.ok && list.stations.size() == 2, "what cannot be played, and what is there twice, is left out");
    if (list.stations.size() == 2) {
        const RadioStation& one = list.stations[0];
        Check(one.id == "a-1" && one.name == "Radio Eins" && one.address == "https://one.example.org/live" &&
                      one.tags == "news, culture, talk" && one.country == "DE" && one.bitrate == 128,
              "a station's name, stream, tags, country and quality");
        Check(list.stations[1].address == "http://eight.example.org:8000/", "the address as given when it was not followed");
    }
    Check(ParseRadioStations("[]").ok && ParseRadioStations("[]").stations.empty(), "no stations is an answer");
    Check(!ParseRadioStations("<html>").ok && !ParseRadioStations("{}").ok && !ParseRadioStations("").error.empty(),
          "what is no list is an error");

    const std::string path = RadioStationsPath({"DE", "de", "Köln 1&2"}, 30);
    Check(path.rfind("/json/stations/search?", 0) == 0 && path.find("&countrycode=DE") != std::string::npos &&
                  path.find("&language=german") != std::string::npos &&
                  path.find("&name=K%C3%B6ln%201%262") != std::string::npos && path.find("limit=30") != std::string::npos,
          "the request, its words encoded");
    const std::string all = RadioStationsPath({});
    Check(all.find("countrycode") == std::string::npos && all.find("language") == std::string::npos &&
                  all.find("name=") == std::string::npos,
          "nothing asked for: the most listened to of all");
    Check(IsRadioLanguage("zh-Hant") && IsRadioLanguage("nb") && !IsRadioLanguage("tlh") && !IsRadioLanguage(""),
          "the languages the directory knows");
}

// The languages the stations of a country send in: what the board's menu offers to choose one by.
void TestLanguages() {
    std::cout << "The stations' languages\n";
    const RadioStations list = ParseRadioStations(R"([
        {"name": "One", "url_resolved": "https://one.example.org/", "language": "english"},
        {"name": "Two", "url_resolved": "https://two.example.org/", "language": "german,swiss german"},
        {"name": "Three", "url_resolved": "https://three.example.org/", "language": "Swiss German, french,schweizerdeutsch"},
        {"name": "Four", "url_resolved": "https://four.example.org/", "language": ""},
        {"name": "Five", "url_resolved": "https://five.example.org/", "language": "malayalam,norwegian"}])");
    const auto of = [&](size_t i) { return i < list.stations.size() ? list.stations[i].languages : std::vector<std::string>{"?"}; };
    Check(of(0) == std::vector<std::string>{"en"} && of(1) == std::vector<std::string>{"de"} &&
                  of(2) == std::vector<std::string>{"de", "fr"} && of(3).empty(),
          "one, one written twice, several, none");
    Check(of(4) == std::vector<std::string>{"ml", "nb"}, "Malayalam is not Malay; Norwegian is there once");
    Check(LanguagesOf(list) == std::vector<std::string>{"de", "en", "fr", "ml", "nb"}, "of all of them, the most frequent first");
    Check(LanguagesOf({}).empty(), "no stations, none");
    const std::string path = RadioStationsPath({"CH", "de", ""});
    Check(path.find("&countrycode=CH") != std::string::npos && path.find("&language=german") != std::string::npos,
          "a country's stations in one of them are asked for");
}

// WDR 4, Radio Köln, Rádio RCP and Líder FM stood in the directory like this on 2027-01-01.
void TestLostLetters() {
    std::cout << "Letters the directory has lost\n";
    const auto names = [](const std::string& json) {
        std::string all;
        for (const RadioStation& station : ParseRadioStations(json).stations) {
            all += "[" + station.name + (station.tags.empty() ? "" : " | " + station.tags) + "]";
        }
        return all;
    };
    const auto check = [&](const std::string& json, const std::string& expected, const std::string& what) {
        const std::string got = names(json);
        Check(got == expected, what + ": " + got);
    };
    check(R"([{"name": "WDR 4 S\uFFFDdwestfalen", "countrycode": "DE", "url_resolved": "https://icecast.wdr.de/wdr/wdr4/suedwestfalen/mp3/128/stream.mp3"},
              {"name": "WDR 4 M�nsterland", "countrycode": "DE", "url_resolved": "https://icecast.wdr.de/wdr/wdr4/muensterland/mp3/128/stream.mp3"},
              {"name": "Radio K�ln", "countrycode": "DE", "homepage": "https://www.radiokoeln.de/index.html", "url_resolved": "https://stream.lokalradio.nrw/444z7kb"}])",
          "[WDR 4 Südwestfalen][WDR 4 Münsterland][Radio Köln]", "from the station's address");
    check(R"([{"name": "�STERREICH 1", "countrycode": "AT", "url_resolved": "https://a.example.org/oesterreich1"},
              {"name": "Stra�enfest", "countrycode": "", "language": "german", "url_resolved": "https://b.example.org/strassenfest"}])",
          "[ÖSTERREICH 1][Straßenfest]", "a large letter, and ß");
    check(R"([{"name": "R�dio RCP", "countrycode": "BR", "url_resolved": "https://a.example.org/1", "tags": "forr�"},
              {"name": "Ràdio Flaixbac", "countrycode": "ES", "url_resolved": "https://b.example.org/2"},
              {"name": "Rádio Forró", "countrycode": "BR", "url_resolved": "https://c.example.org/3", "tags": "forró"}])",
          "[Rádio RCP | forró][Ràdio Flaixbac][Rádio Forró | forró]", "from another station of the same country");
    check(R"([{"name": "L�der FM", "countrycode": "BR", "homepage": "https://riopreto.liderfm.com.br/", "url_resolved": "https://a.example.org/1"}])",
          "[Lider FM]", "without its accent when nothing says which");
    check(R"([{"name": "Jesus � o F�r ����", "countrycode": "BR", "homepage": "https://o.example.org/for-e-far", "url_resolved": "https://a.example.org/1"}])",
          "[Jesus � o F�r ����]", "what nothing tells stays as it is");
    check(R"([{"name": "WDR 4 Südwestfalen", "countrycode": "DE", "url_resolved": "https://a.example.org/1"},
              {"name": "WDR 4 S�dwestfalen", "countrycode": "DE", "url_resolved": "https://a.example.org/2"}])",
          "[WDR 4 Südwestfalen]", "the same station with and without: once");
}

void TestPlaylists() {
    std::cout << "Playlists\n";
    Check(PlaylistAddress("[playlist]\r\nNumberOfEntries=2\r\nFile1=http://a.example.org:8000/x\r\nFile2=http://b/\r\n") ==
                  "http://a.example.org:8000/x",
          "PLS");
    Check(PlaylistAddress("#EXTM3U\n#EXTINF:-1,Station http://no\nhttps://a.example.org/live.mp3\n") ==
                  "https://a.example.org/live.mp3",
          "M3U");
    Check(PlaylistAddress("https://a.example.org/live") == "https://a.example.org/live" && PlaylistAddress("").empty() &&
                  PlaylistAddress("live.mp3\nftp://x\n").empty(),
          "an address alone; none");
}

std::vector<uint8_t> TitleBlock(const std::string& text) {
    std::vector<uint8_t> block(1 + (text.size() + 15) / 16 * 16, 0);
    block[0] = static_cast<uint8_t>((block.size() - 1) / 16);
    std::copy(text.begin(), text.end(), block.begin() + 1);
    return block;
}

void TestTitles() {
    std::cout << "The titles between the sound\n";
    Check(RadioTitle("StreamTitle='Björk - It's Oh So Quiet';StreamUrl='http://x';") == "Björk - It's Oh So Quiet",
          "a title with an apostrophe");
    Check(RadioTitle("StreamTitle='Bj\xF6rk';") == "Björk", "Latin-1 becomes UTF-8");
    Check(RadioTitle("StreamTitle='';").empty() && RadioTitle("StreamTitle=' - ';").empty() && RadioTitle("x").empty() &&
                  RadioTitle("StreamTitle='cut").empty(),
          "no title");
    // 10 bytes of sound between the titles, fed in pieces of every size.
    std::vector<uint8_t> stream;
    std::string sound;
    const auto more = [&](const std::string& block) {
        for (int i = 0; i < 10; ++i) {
            sound += static_cast<char>('a' + sound.size() % 26);
            stream.push_back(static_cast<uint8_t>(sound.back()));
        }
        const std::vector<uint8_t> bytes = TitleBlock(block);
        stream.insert(stream.end(), bytes.begin(), bytes.end());
    };
    more("StreamTitle='One';");
    more("");
    more("StreamTitle='A longer title than sixteen bytes';");
    more("StreamTitle='';");
    bool same = true;
    for (size_t piece = 1; piece <= stream.size(); ++piece) {
        RadioSound reader(10);
        std::string heard, titles;
        for (size_t at = 0; at < stream.size(); at += piece) {
            reader.Feed(stream.data() + at, std::min(piece, stream.size() - at),
                        [&](const uint8_t* data, size_t size) { heard.append(reinterpret_cast<const char*>(data), size); },
                        [&](const std::string& title) { titles += "[" + title + "]"; });
        }
        same = same && heard == sound && titles == "[One][A longer title than sixteen bytes][]";
    }
    Check(same, "sound and titles taken apart, in pieces of any size");
}

#ifdef ULTRADESKTOP_HAVE_NET

// The sound output of the tests: it keeps the pace of a real one, and listens.
struct Heard {
    std::mutex mutex;
    double queued = 0, played = 0;      // seconds
    bool open = false, running = false, closed = false;
    int starts = 0;
    float volume = -1;
    std::vector<float> left;
    Clock::time_point since;
};

class TestOutput : public RadioPlayer::Output {
public:
    TestOutput(Heard& heard, bool works) : heard_(heard), works_(works) {}
    ~TestOutput() override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        heard_.closed = true;
    }
    bool Open(int sampleRate, int channels, double seconds) override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        rate_ = sampleRate;
        channels_ = channels;
        room_ = seconds;
        heard_.open = works_;
        return works_;
    }
    size_t Push(const float* samples, size_t frames) override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        Play();
        const size_t taken = std::min(frames, static_cast<size_t>(std::max(0.0, room_ - heard_.queued) * rate_));
        heard_.queued += static_cast<double>(taken) / rate_;
        for (size_t i = 0; i < taken; ++i) heard_.left.push_back(samples[i * channels_]);
        return taken;
    }
    double Queued() override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        Play();
        return heard_.queued;
    }
    void Run(bool on) override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        Play();
        if (on && !heard_.running) ++heard_.starts;
        heard_.running = on;
        heard_.since = Clock::now();
    }
    void SetVolume(float volume) override {
        std::lock_guard<std::mutex> lock(heard_.mutex);
        heard_.volume = volume;
    }

private:
    void Play() {
        const auto now = Clock::now();
        if (heard_.running) {
            const double passed = std::min(heard_.queued, std::chrono::duration<double>(now - heard_.since).count());
            heard_.queued -= passed;
            heard_.played += passed;
        }
        heard_.since = now;
    }
    Heard& heard_;
    bool works_;
    int rate_ = 1, channels_ = 1;
    double room_ = 0;
};

// Stations on this machine, each at an address of its own.
class Stations {
public:
    std::atomic<int> connections{0};

    bool Start() {
        UltraNetSocketOptions options;
        options.bindAddress = "127.0.0.1";
        listener_ = UltraNet_TcpListen(0, options);
        UltraNetEndpoint local;
        if (listener_ == UltraNetInvalidHandle) return false;
        UltraNet_SocketLocalEndpoint(listener_, local);
        port_ = local.port;
        thread_ = std::thread([this]() {
            while (!stop_) {
                UltraNetEndpoint remote;
                const auto client = UltraNet_TcpAccept(listener_, remote, 100);
                if (client == UltraNetInvalidHandle) continue;
                ++connections;
                clients_.emplace_back([this, client]() { Serve(client); });
            }
        });
        return true;
    }
    ~Stations() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
        for (std::thread& client : clients_) client.join();
        UltraNet_SocketClose(listener_);
    }
    std::string Address(const std::string& path) const { return "http://127.0.0.1:" + std::to_string(port_) + path; }

private:
    using Handle = UltraNetHandle;

    bool Send(Handle client, const std::vector<uint8_t>& bytes) {
        for (size_t at = 0; at < bytes.size();) {
            int sent = 0;
            const std::vector<uint8_t> rest(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end());
            if (stop_ || !UltraNet_TcpSend(client, rest, sent).success || sent <= 0) return false;
            at += static_cast<size_t>(sent);
        }
        return true;
    }
    bool Send(Handle client, const std::string& text) {
        return Send(client, std::vector<uint8_t>(text.begin(), text.end()));
    }
    // `seconds` of the tone (16 kbit/s), at once or as fast as it plays, a title before each second.
    bool Tone(Handle client, double seconds, bool live, bool titles) {
        static const std::vector<uint8_t> tone = FromBase64(kTone);
        const size_t each = 2000;
        for (double sent = 0; sent < seconds && !stop_; ++sent) {
            std::vector<uint8_t> second;
            for (size_t i = 0; i < each; ++i, ++at_) second.push_back(tone[at_ % tone.size()]);
            if (titles) {
                const std::vector<uint8_t> title = TitleBlock("StreamTitle='Song " + std::to_string(int(sent) / 100 + 1) + "';");
                second.insert(second.end(), title.begin(), title.end());
            }
            if (!Send(client, second)) return false;
            if (live) std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
        return true;
    }
    void Serve(Handle client) {
        std::string request;
        for (int i = 0; i < 20 && request.find("\r\n\r\n") == std::string::npos; ++i) {
            std::vector<uint8_t> data;
            if (!UltraNet_TcpReceive(client, data, 4096, 500).success) break;
            request.append(data.begin(), data.end());
        }
        const std::string path = request.substr(4, request.find(' ', 4) - 4);
        const std::string audio = "HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\n";
        if (path == "/live") {
            const bool titles = request.find("Icy-MetaData: 1") != std::string::npos;
            Send(client, audio + (titles ? "icy-metaint: 2000\r\n\r\n" : "\r\n")) && Tone(client, 1000, true, titles);
        } else if (path == "/gap") {
            // Eleven seconds, of which the decoder keeps eight to itself, and nearly one more when the last bytes come
            // on their own: two or three are heard, and it takes one to begin. Silence for longer than that, and on.
            if (Send(client, audio + "\r\n") && Tone(client, 11, false, false)) {
                for (int i = 0; i < 45 && !stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                Tone(client, 1000, true, false);
            }
        } else if (path == "/short") {
            Send(client, audio + "\r\n") && Tone(client, 0.5, false, false);
        } else if (path == "/list") {
            Send(client, "HTTP/1.0 200 OK\r\nContent-Type: audio/x-mpegurl\r\n\r\n#EXTM3U\n" + Address("/live") + "\n");
        } else if (path == "/page") {
            Send(client, std::string("HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n\r\n<html>Hello</html>"));
        } else if (path == "/aac") {
            Send(client, std::string("HTTP/1.0 200 OK\r\nContent-Type: audio/aacp\r\n\r\n")) && Tone(client, 3, false, false);
        } else if (path == "/noise") {
            Send(client, audio + "\r\n" + std::string(60000, 'x'));
        } else if (path == "/silent") {
            if (Send(client, audio + "\r\n")) {
                while (!stop_) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        } else {
            Send(client, std::string("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n"));
        }
        UltraNet_SocketClose(client);
    }

    Handle listener_ = UltraNetInvalidHandle;
    int port_ = 0;
    std::atomic<bool> stop_{false};
    std::atomic<size_t> at_{0};
    std::thread thread_;
    std::vector<std::thread> clients_;
};

void TestPlayer() {
    std::cout << "The player\n";
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    Stations stations;
    if (!stations.Start()) return Check(false, "a station on this machine");
    std::vector<std::unique_ptr<Heard>> outputs;
    std::atomic<int> changes{0};
    bool works = true;
    RadioPlayer player([&]() { ++changes; }, [&]() {
        outputs.push_back(std::make_unique<Heard>());
        return std::make_unique<TestOutput>(*outputs.back(), works);
    });
    const auto played = [&]() {
        std::lock_guard<std::mutex> lock(outputs.back()->mutex);
        return outputs.back()->played;
    };
    const auto is = [&](RadioState state) { return player.GetStatus().state == state; };
    const auto fails = [&](const std::string& path) {
        player.Play(stations.Address(path));
        Within(8, [&]() { return is(RadioState::Failed); });
        return is(RadioState::Failed) ? player.GetStatus().error : std::string();
    };

    Check(is(RadioState::Stopped) && player.GetStatus().address.empty(), "silent until it is asked to play");
    player.SetVolume(0.5f);
    player.Play(stations.Address("/live"));
    Check(is(RadioState::Connecting) && player.GetStatus().address == stations.Address("/live"), "it connects");
    Check(Within(5, [&]() { return is(RadioState::Playing) && played() > 0.3; }), "it plays");
    Check(Within(2, [&]() { return player.GetStatus().title == "Song 1"; }), "it says what is on");
    {
        std::lock_guard<std::mutex> lock(outputs.back()->mutex);
        const std::vector<float>& left = outputs.back()->left;
        size_t ups = 0;
        for (size_t i = 1; i < left.size(); ++i) ups += left[i - 1] < 0 && left[i] >= 0;
        const double heard = static_cast<double>(ups) * 48000 / static_cast<double>(left.size());
        Check(std::fabs(heard - 440) < 30, "the station's sound, the titles not in it (" + std::to_string(int(heard)) + " Hz)");
        Check(std::fabs(outputs.back()->volume - 0.25f) < 0.001f, "half as loud is a quarter of the signal");
    }
    player.SetVolume(1.0f);
    Check(Within(1, [&]() {
              std::lock_guard<std::mutex> lock(outputs.back()->mutex);
              return outputs.back()->volume == 1.0f;
          }),
          "louder while it plays");

    // Another station, at once; then none.
    player.Play(stations.Address("/list"));
    Check(is(RadioState::Connecting) && player.GetStatus().title.empty(), "another station: the title is gone with the first");
    Check(Within(5, [&]() { return is(RadioState::Playing); }), "a station's playlist leads to it");
    Check(Within(2, [&]() {
              std::lock_guard<std::mutex> lock(outputs[0]->mutex);
              return outputs[0]->closed && !outputs[0]->running;
          }),
          "the first one's output is closed");
    const auto before = Clock::now();
    player.Stop();
    const double took = std::chrono::duration<double>(Clock::now() - before).count();
    Check(is(RadioState::Stopped) && took < 0.05, "it stops at once");
    const int quiet = changes;
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    Check(changes == quiet, "and says no more");

    player.Play(stations.Address("/gap"));
    Check(Within(5, [&]() { return is(RadioState::Playing); }), "a station with a gap: it plays");
    Check(Within(5, [&]() { return is(RadioState::Connecting); }), "silence, and it says that it waits");
    Check(Within(6, [&]() { return is(RadioState::Playing); }), "it goes on by itself");

    const int one = stations.connections;
    const std::string broke = fails("/short");
    Check(!broke.empty() && stations.connections - one == 3 && played() > 1,
          "a station that breaks off: tried three times, what came is played (" + broke + ")");
    Check(fails("/none").find("404") != std::string::npos, "no such address: the server's answer");
    const std::string page = fails("/page");
    Check(!page.empty() && page != broke, "a web page: " + page);
    Check(fails("/aac").find("aacp") != std::string::npos, "a sound that cannot be decoded: its name");
    const std::string noise = fails("/noise");
    Check(!noise.empty() && noise != broke, "no MP3 behind the name: " + noise);
    works = false;
    const std::string mute = fails("/live");
    Check(!mute.empty() && mute != noise, "no sound card: " + mute);
    works = true;

    player.Play(stations.Address("/silent"));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    player.Stop();
    Check(is(RadioState::Stopped), "a station that sends nothing can be left");
}

// Whether the directory knows each language by the name it is asked with.
int CheckLanguages() {
    std::vector<std::string> tags = {"fil", "zh-Hans", "zh-Hant"};
    for (char a = 'a'; a <= 'z'; ++a) {
        for (char b = 'a'; b <= 'z'; ++b) tags.push_back({a, b});
    }
    size_t asked = 0, empty = 0;
    for (const std::string& tag : tags) {
        if (!IsRadioLanguage(tag)) continue;
        ++asked;
        const RadioStations list = FetchRadioStations({"", tag, ""});
        const bool some = list.ok && !list.stations.empty();
        empty += !some;
        std::cout << (some ? "  [ OK ] " : "  [NONE] ") << tag << " | " << list.stations.size() << " | "
                  << (some ? list.stations[0].name : list.error) << "\n";
    }
    std::cout << asked - empty << " of " << asked << " languages have stations\n";
    return empty == 0 ? 0 : 1;
}

int CheckRadio(const std::string& country) {
    if (country == "languages") return CheckLanguages();
    const RadioStations list = FetchRadioStations({country, "", ""});
    std::cout << country << ": " << (list.ok ? std::to_string(list.stations.size()) + " stations" : list.error) << "\n";
    size_t good = 0, asked = 0;
    for (const RadioStation& station : list.stations) {
        if (asked == 6) break;
        ++asked;
        Heard heard;
        RadioPlayer player({}, [&]() { return std::make_unique<TestOutput>(heard, true); });
        player.Play(station.address);
        Within(15, [&]() {
            std::lock_guard<std::mutex> lock(heard.mutex);
            return heard.played > 1 || player.GetStatus().state == RadioState::Failed;
        });
        const RadioStatus status = player.GetStatus();
        const bool plays = status.state == RadioState::Playing;
        good += plays;
        std::cout << (plays ? "  [ OK ] " : "  [FAIL] ") << station.name << " | " << station.address << " | "
                  << station.bitrate << " | " << station.tags << " | " << (plays ? status.title : status.error) << "\n";
    }
    std::cout << good << " of " << asked << " play\n";
    return good > 0 ? 0 : 1;
}

#endif

} // namespace

int main(int argc, char** argv) {
#ifdef ULTRADESKTOP_HAVE_NET
    if (argc > 1 && std::string(argv[1]) == "--check-radio") return CheckRadio(argc > 2 ? argv[2] : "DE");
#else
    (void)argc;
    (void)argv;
#endif
    TestStations();
    TestLostLetters();
    TestLanguages();
    TestPlaylists();
    TestTitles();
#ifdef ULTRADESKTOP_HAVE_NET
    TestPlayer();
#endif
    std::cout << (failures == 0 ? "All checks passed\n" : std::to_string(failures) + " checks failed\n");
    return failures == 0 ? 0 : 1;
}
