// Apps/UltraDesktop/ui/UltraDesktopRadio.cpp
// The radio's stations and its player. See the header.
// Version: 0.2.0 - the languages a station sends in
// Version: 0.1.1 - a letter the directory lost ("S\uFFFDdwestfalen") is put back: WithLostLetters
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopRadio.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasAudio.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRADESKTOP_HAVE_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <limits>
#include <map>
#include <set>
#include <string_view>
#include <thread>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr const char* kUserAgent = "UltraDesktop/1.0";
// The directory's servers; each has all of it.
constexpr const char* kServers[] = {"https://de1.api.radio-browser.info", "https://de2.api.radio-browser.info",
                                    "https://fi1.api.radio-browser.info", "https://all.api.radio-browser.info"};

// The directory's own words for the languages: English, in small letters.
// Only those it has a station in that sends MP3 (none in Gujarati, Marathi and Greenlandic, 2026-12-26).
const std::vector<std::pair<std::string, std::string>>& RadioLanguages() {
    static const std::vector<std::pair<std::string, std::string>> languages = {
            {"af", "afrikaans"}, {"am", "amharic"}, {"ar", "arabic"}, {"az", "azerbaijani"}, {"be", "belarusian"},
            {"bg", "bulgarian"}, {"bn", "bengali"}, {"bs", "bosnian"}, {"ca", "catalan"}, {"cs", "czech"},
            {"cy", "welsh"}, {"da", "danish"}, {"de", "german"}, {"el", "greek"}, {"en", "english"},
            {"es", "spanish"}, {"et", "estonian"}, {"eu", "basque"}, {"fa", "persian"}, {"fi", "finnish"},
            {"fil", "tagalog"}, {"fo", "faroese"}, {"fr", "french"}, {"ga", "irish"}, {"gd", "gaelic"},
            {"gl", "galician"}, {"ha", "hausa"}, {"he", "hebrew"}, {"hi", "hindi"},
            {"hr", "croatian"}, {"hu", "hungarian"}, {"hy", "armenian"}, {"id", "indonesian"}, {"ig", "igbo"},
            {"is", "icelandic"}, {"it", "italian"}, {"ja", "japanese"}, {"ka", "georgian"}, {"kk", "kazakh"},
            {"km", "khmer"}, {"kn", "kannada"}, {"ko", "korean"}, {"ku", "kurdish"},
            {"ky", "kyrgyz"}, {"lb", "luxembourgish"}, {"lo", "lao"}, {"lt", "lithuanian"}, {"lv", "latvian"},
            {"mk", "macedonian"}, {"ml", "malayalam"}, {"mn", "mongolian"}, {"ms", "malay"},
            {"mt", "maltese"}, {"my", "burmese"}, {"nb", "norwegian"}, {"ne", "nepali"}, {"nl", "dutch"},
            {"nn", "norwegian"}, {"om", "oromo"}, {"pa", "punjabi"}, {"pl", "polish"}, {"ps", "pashto"},
            {"pt", "portuguese"}, {"ro", "romanian"}, {"ru", "russian"}, {"rw", "kinyarwanda"}, {"si", "sinhala"},
            {"sk", "slovak"}, {"sl", "slovenian"}, {"so", "somali"}, {"sq", "albanian"}, {"sr", "serbian"},
            {"sv", "swedish"}, {"sw", "swahili"}, {"ta", "tamil"}, {"te", "telugu"}, {"tg", "tajik"}, {"th", "thai"},
            {"ti", "tigrinya"}, {"tr", "turkish"}, {"uk", "ukrainian"}, {"ur", "urdu"}, {"uz", "uzbek"},
            {"vi", "vietnamese"}, {"yo", "yoruba"}, {"zh-Hans", "chinese"}, {"zh-Hant", "chinese"}};
    return languages;
}

std::string RadioLanguage(const std::string& tag) {
    for (const auto& [language, name] : RadioLanguages()) {
        if (language == tag) return name;
    }
    return {};
}

std::string Encoded(const std::string& text) {
    static const char* digits = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char c : text) {
        if (std::isalnum(c) && c < 0x80) out += static_cast<char>(c);
        else {
            out += '%';
            out += digits[c >> 4];
            out += digits[c & 15];
        }
    }
    return out;
}

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// Blanks and line ends at both ends off, and inside made one blank.
std::string Tidy(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if (static_cast<unsigned char>(c) > ' ') out += c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool IsWebAddress(const std::string& text) {
    const std::string start = Lower(text.substr(0, 8));
    return start.rfind("http://", 0) == 0 || start.rfind("https://", 0) == 0;
}

// ===== A LOST LETTER =====
// Some names stand in the directory as "WDR 4 S\uFFFDdwestfalen": the letter was lost before it got there, so
// no other reading of the bytes brings it back. Another station of the country may have the same word
// whole ("WDR 2 Südwestfalen"), and the station's own address may have it in plain letters
// (".../wdr4/suedwestfalen/...").

constexpr std::string_view kLost = "\xEF\xBF\xBD";   // U+FFFD

// The words of `text`, in any script, and between them each other character by itself.
std::vector<std::string> WordsAndRest(const std::string& text) {
    std::vector<std::string> parts;
    bool inWord = false;
    for (const char c : text) {
        const unsigned char byte = static_cast<unsigned char>(c);
        const bool letter = byte >= 0x80 || std::isalnum(byte);
        if (letter && inWord) parts.back() += c;
        else parts.emplace_back(1, c);
        inWord = letter;
    }
    return parts;
}

// `word` with its lost letters taken from `whole`; "" when that is another word.
std::string FromWord(std::string_view word, std::string_view whole) {
    std::string out;
    while (!word.empty() && !whole.empty()) {
        size_t size = 1;
        if (word.starts_with(kLost)) {
            // No ASCII letter gets lost: "Radio" does not say what "R\uFFFDdio" was.
            if (static_cast<unsigned char>(whole[0]) < 0x80 || whole.starts_with(kLost)) return {};
            while (size < whole.size() && (static_cast<unsigned char>(whole[size]) & 0xC0) == 0x80) ++size;
            word.remove_prefix(kLost.size());
        } else {
            if (word[0] != whole[0]) return {};
            word.remove_prefix(1);
        }
        out += whole.substr(0, size);
        whole.remove_prefix(size);
    }
    return word.empty() && whole.empty() ? out : std::string();
}

// Whether `address` (in small letters) begins with `word`; `out` is then the word with the letters found there.
bool FromAddress(std::string_view word, std::string_view address, bool german, bool capital, std::string& out) {
    if (word.empty()) return true;
    if (address.empty()) return false;
    const std::string before = out;
    if (!word.starts_with(kLost)) {
        if (std::tolower(static_cast<unsigned char>(word[0])) != address[0]) return false;
        out += word[0];
        if (FromAddress(word.substr(1), address.substr(1), german, capital, out)) return true;
        out = before;
        return false;
    }
    const std::string_view rest = word.substr(kLost.size());
    if (german) {
        static constexpr std::string_view letters[][3] = {{"ae", "ä", "Ä"}, {"oe", "ö", "Ö"}, {"ue", "ü", "Ü"}, {"ss", "ß", "ß"},
                                                          {"a", "ä", "Ä"}, {"o", "ö", "Ö"}, {"u", "ü", "Ü"}};
        for (const auto& [plain, small, large] : letters) {
            if (!address.starts_with(plain)) continue;
            out += capital ? large : small;
            if (FromAddress(rest, address.substr(plain.size()), german, capital, out)) return true;
            out = before;
        }
    }
    // Which accent it had the address does not say.
    if (address[0] < 'a' || address[0] > 'z') return false;
    out += capital ? static_cast<char>(address[0] - 'a' + 'A') : address[0];
    if (FromAddress(rest, address.substr(1), german, capital, out)) return true;
    out = before;
    return false;
}

// `text` with the letters back that can be told; the others stay U+FFFD.
std::string WithLostLetters(const std::string& text, const std::vector<std::string>& words, const std::string& address,
                            bool german) {
    if (text.find(kLost) == std::string::npos) return text;
    std::string out;
    for (const std::string& word : WordsAndRest(text)) {
        std::string whole;
        // How much of the word is there: of too little, something else is easily found.
        size_t letters = 0;
        for (size_t i = 0; i < word.size(); ++i) {
            if (word.compare(i, kLost.size(), kLost) == 0) i += kLost.size() - 1;
            else if ((static_cast<unsigned char>(word[i]) & 0xC0) != 0x80) ++letters;
        }
        if (word.find(kLost) != std::string::npos) {
            for (size_t i = 0; letters >= 2 && whole.empty() && i < words.size(); ++i) whole = FromWord(word, words[i]);
            const bool capital = word.rfind(kLost, 0) == 0 ||
                                 std::none_of(word.begin(), word.end(), [](char c) { return c >= 'a' && c <= 'z'; });
            for (size_t i = 0; letters >= 3 && whole.empty() && i < address.size(); ++i) {
                FromAddress(word, std::string_view(address).substr(i), german, capital, whole);
            }
        }
        out += whole.empty() ? word : whole;
    }
    return out;
}

// The languages in what the directory has for a station, "swiss german,english": {"de", "en"}.
std::vector<std::string> LanguageTags(const std::string& written) {
    const std::vector<std::string> words = WordsAndRest(Lower(written));
    std::vector<std::string> tags;
    std::set<std::string> names;   // Norwegian and Chinese are on the list twice
    for (const auto& [tag, name] : RadioLanguages()) {
        if (std::find(words.begin(), words.end(), name) != words.end() && names.insert(name).second) tags.push_back(tag);
    }
    return tags;
}

} // namespace

// ===== THE STATIONS =====

bool IsRadioLanguage(const std::string& tag) { return !RadioLanguage(tag).empty(); }

std::string RadioStationsPath(const RadioQuery& query, int count) {
    std::string path = "/json/stations/search?codec=MP3&hidebroken=true&order=clickcount&reverse=true&limit=" +
                       std::to_string(count);
    if (!query.country.empty()) path += "&countrycode=" + Encoded(query.country);
    if (const std::string language = RadioLanguage(query.language); !language.empty()) path += "&language=" + language;
    if (!query.name.empty()) path += "&name=" + Encoded(query.name);
    return path;
}

RadioStations ParseRadioStations(const std::string& json) {
    RadioStations list;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    if (!parsed.success || !root.IsArray()) {
        list.error = Tr("The service's answer could not be read");
        return list;
    }
    list.ok = true;
    // By country: the words with a letter of the kind that gets lost, those of the most listened to first.
    std::map<std::string, std::vector<std::string>> words;
    for (const JSONValue& entry : root.GetElements()) {
        std::vector<std::string>& known = words[entry.Get("countrycode").GetString()];
        for (std::string& word : WordsAndRest(entry.Get("name").GetString() + " " + entry.Get("tags").GetString())) {
            if (std::any_of(word.begin(), word.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }) &&
                word.find(kLost) == std::string::npos) {
                known.push_back(std::move(word));
            }
        }
    }
    std::set<std::string> seen;
    for (const JSONValue& entry : root.GetElements()) {
        RadioStation station;
        station.id = entry.Get("stationuuid").GetString();
        station.address = Tidy(entry.Get("url_resolved").GetString());
        if (station.address.empty()) station.address = Tidy(entry.Get("url").GetString());
        station.country = entry.Get("countrycode").GetString();
        const std::string written = Lower(entry.Get("homepage").GetString() + " " + station.address);
        const bool german = station.country == "DE" || station.country == "AT" ||
                            Lower(entry.Get("language").GetString()).find("german") != std::string::npos;
        const auto whole = [&](const std::string& text) {
            return WithLostLetters(text, words[station.country], written, german);
        };
        station.name = whole(Tidy(entry.Get("name").GetString()));
        station.languages = LanguageTags(entry.Get("language").GetString());
        station.bitrate = static_cast<int>(entry.Get("bitrate").GetNumber());
        if (station.name.empty() || !IsWebAddress(station.address) || entry.Get("hls").GetNumber() != 0 ||
            Lower(entry.Get("codec").GetString("MP3")) != "mp3") {
            continue;
        }
        // Many are there more than once, in several qualities: the one more people hear counts.
        if (!seen.insert(station.address).second || !seen.insert(Lower(station.name)).second) continue;
        const std::string tags = whole(entry.Get("tags").GetString());
        size_t start = 0;
        for (int kept = 0; kept < 3 && start < tags.size();) {
            const size_t end = std::min(tags.find(',', start), tags.size());
            if (const std::string tag = Tidy(tags.substr(start, end - start)); !tag.empty()) {
                station.tags += (station.tags.empty() ? "" : ", ") + tag;
                ++kept;
            }
            start = end + 1;
        }
        list.stations.push_back(std::move(station));
    }
    return list;
}

std::vector<std::string> LanguagesOf(const RadioStations& list) {
    std::vector<std::pair<std::string, size_t>> counts;
    for (const RadioStation& station : list.stations) {
        for (const std::string& tag : station.languages) {
            const auto at = std::find_if(counts.begin(), counts.end(), [&](const auto& count) { return count.first == tag; });
            if (at == counts.end()) counts.emplace_back(tag, 1);
            else ++at->second;
        }
    }
    std::stable_sort(counts.begin(), counts.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::vector<std::string> tags;
    for (const auto& [tag, count] : counts) tags.push_back(tag);
    return tags;
}

#ifdef ULTRADESKTOP_HAVE_NET
namespace {

// What the directory answers to `path`; "" with `error` when none of its servers does.
std::string AskDirectory(const std::string& path, std::string& error) {
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    // The one that answered last first: one that is away takes a while to say so.
    static std::atomic<size_t> good{0};
    const size_t servers = std::size(kServers);
    const size_t first = good.load();
    for (size_t i = 0; i < servers; ++i) {
        const size_t server = (first + i) % servers;
        UltraNetHttpRequest request;
        request.url = kServers[server] + path;
        request.options.timeoutMs = 15000;
        request.options.connectTimeoutMs = 5000;
        request.options.maxReceiveSize = int64_t(8) << 20;
        request.headers.Set("User-Agent", kUserAgent);
        UltraNetResponse response;
        const UltraNetResult result = UltraNet_HttpRequest(request, response);
        if (response.IsComplete() && response.statusCode == 200) {
            good.store(server);
            return response.GetBodyAsString();
        }
        error = response.statusCode >= 300 ? TrF("The server answered {0}", response.statusCode)
                : result.message.empty()   ? Tr("No answer from the server")
                                           : result.message;
    }
    return {};
}

} // namespace
#endif

RadioStations FetchRadioStations(const RadioQuery& query) {
    RadioStations list;
#ifdef ULTRADESKTOP_HAVE_NET
    const std::string answer = AskDirectory(RadioStationsPath(query), list.error);
    return answer.empty() ? list : ParseRadioStations(answer);
#else
    (void)query;
    list.error = Tr("This build has no network support");
    return list;
#endif
}

void CountRadioPlay(const std::string& id) {
#ifdef ULTRADESKTOP_HAVE_NET
    std::string error;
    if (!id.empty()) AskDirectory("/json/url/" + Encoded(id), error);
#else
    (void)id;
#endif
}

// ===== A STATION'S STREAM =====

std::string PlaylistAddress(const std::string& text) {
    size_t start = 0;
    while (start < text.size()) {
        const size_t end = std::min(text.find_first_of("\r\n", start), text.size());
        std::string line = Tidy(text.substr(start, end - start));
        start = end + 1;
        // PLS: "File1=http://..."; M3U: the address alone, "#" before what is not one.
        if (Lower(line.substr(0, 4)) == "file") {
            if (const size_t equals = line.find('='); equals != std::string::npos) line = Tidy(line.substr(equals + 1));
        }
        if (IsWebAddress(line)) return line;
    }
    return {};
}

void RadioSound::Feed(const uint8_t* data, size_t size, const std::function<void(const uint8_t*, size_t)>& sound,
                      const std::function<void(const std::string&)>& title) {
    while (size > 0) {
        if (every_ == 0) {
            sound(data, size);
            return;
        }
        size_t used = 1;
        if (block_ > 0) {
            used = std::min(size, block_);
            text_.append(reinterpret_cast<const char*>(data), used);
            block_ -= used;
            if (block_ == 0) {
                title(RadioTitle(text_));
                text_.clear();
                left_ = every_;
            }
        } else if (left_ > 0) {
            used = std::min(size, left_);
            sound(data, used);
            left_ -= used;
        } else {
            block_ = size_t(*data) * 16;
            if (block_ == 0) left_ = every_;
        }
        data += used;
        size -= used;
    }
}

std::string RadioTitle(const std::string& block) {
    const std::string key = "StreamTitle='";
    const size_t start = block.find(key);
    if (start == std::string::npos) return {};
    // The title may hold an apostrophe itself: it ends at the one before a semicolon.
    size_t end = block.find("';", start + key.size());
    if (end == std::string::npos) end = block.find_last_of('\'');
    if (end == std::string::npos || end < start + key.size()) return {};
    std::string title = block.substr(start + key.size(), end - start - key.size());
    if (!IsWellFormedUtf8(title)) {
        std::string utf8;
        for (const unsigned char c : title) {
            if (c < 0x80) utf8 += static_cast<char>(c);
            else {
                utf8 += static_cast<char>(0xC0 | (c >> 6));
                utf8 += static_cast<char>(0x80 | (c & 0x3F));
            }
        }
        title = utf8;
    }
    title = Tidy(title);
    return title == "-" ? std::string() : title;   // no artist and no song
}

// ===== THE PLAYER =====

namespace {

constexpr int kSampleRate = 48000;
constexpr int kChannels = 2;
constexpr double kRoomSeconds = 4.0;          // of decoded sound
constexpr double kStartSeconds = 1.0;         // before it is heard, at first and after a gap
constexpr size_t kMostBytes = 1 << 20;        // not decoded yet; a file is not read faster than it plays
constexpr int kTries = 3;                     // a station that breaks off is connected to again
constexpr size_t kNoSoundBytes = 1 << 19;     // with no MP3 in them: it is something else
constexpr size_t kGoodBytes = 1 << 19;        // half a minute or more: it did play, the tries begin anew

class DesktopOutput : public RadioPlayer::Output {
public:
    bool Open(int sampleRate, int channels, double seconds) override {
        AudioSinkConfig config;
        config.sampleRate = sampleRate;
        config.channels = channels;
        config.bufferMs = static_cast<int>(seconds * 1000);
        if (!player_.OpenSink(config)) return false;
        player_.Pause();
        return true;
    }
    size_t Push(const float* samples, size_t frames) override { return player_.PushSinkFrames(samples, frames); }
    double Queued() override { return player_.GetSinkQueuedSeconds(); }
    void Run(bool on) override { on ? player_.Play() : player_.Pause(); }
    void SetVolume(float volume) override { player_.SetVolume(volume); }

private:
    UltraCanvasAudioPlayer player_;
};

} // namespace

struct RadioPlayer::Session {
    std::string address;
    std::function<void()> changed;
    std::unique_ptr<Output> output;
    std::atomic<bool> stop{false};
    std::atomic<float> volume{0.7f};
    std::atomic<int> running{2};       // the threads

    std::mutex mutex;                  // of what follows
    std::condition_variable moved;     // bytes came or went, or it is over
    std::deque<uint8_t> bytes;
    bool over = false;                 // no more bytes will come,
    std::string reason;                // and why
    RadioStatus status;

    std::thread reader, decoder;

    void Set(RadioState state, const std::string& error = {}) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            // What went wrong first is what is said, and nothing after a stop.
            if (stop || status.state == RadioState::Failed || (status.state == state && error.empty())) return;
            status.state = state;
            status.error = error;
        }
        if (changed) changed();
    }
    void Fail(const std::string& error) {
        Set(RadioState::Failed, error);
        Finish();
    }
    void Title(const std::string& title) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stop || status.title == title) return;
            status.title = title;
        }
        if (changed) changed();
    }
    // The threads come to their end.
    void Finish() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stop = true;
        }
        moved.notify_all();
    }

    // The reader: the station's bytes, as they come.
    void Read();
    // What has come is still played; then the decoder says why no more does.
    void End(const std::string& why);
    std::string Reason(const std::string& other) {
        std::lock_guard<std::mutex> lock(mutex);
        return reason.empty() ? other : reason;
    }
    // The decoder: from the bytes to the output.
    void Decode();
    size_t Take(uint8_t* out, size_t wanted, const std::function<void()>& waiting);
};

#ifdef ULTRADESKTOP_HAVE_NET
void RadioPlayer::Session::Read() {
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    const auto before = UltraNet_SetThreadAbortCheck([this]() { return stop.load(); });
    std::string url = address;
    std::string error;
    int playlists = 0;
    for (int tries = 0; !stop && tries < kTries;) {
        size_t heard = 0;
        bool playlist = false, refused = false;
        std::string text;                       // of a playlist
        RadioSound sound;
        UltraNetHttpRequest request;
        request.url = url;
        request.options.timeoutMs = -1;         // it never ends
        request.options.stallTimeoutMs = 20000;
        request.options.connectTimeoutMs = 10000;
        request.options.maxReceiveSize = std::numeric_limits<int64_t>::max();
        request.headers.Set("User-Agent", kUserAgent);
        request.headers.Set("Accept", "audio/mpeg, */*");
        request.headers.Set("Icy-MetaData", "1");
        request.onHeaders = [&](const UltraNetResponse& response) {
            if (response.statusCode < 200 || response.statusCode >= 300) {
                error = TrF("The server answered {0}", response.statusCode);
                refused = response.statusCode < 500;   // it will not say anything else in a second
                return false;
            }
            const std::string type = Lower(response.contentType.substr(0, response.contentType.find(';')));
            playlist = type.find("mpegurl") != std::string::npos || type.find("scpls") != std::string::npos ||
                       type.find("pls+xml") != std::string::npos;
            if (!playlist && type.rfind("text/", 0) == 0) {
                error = Tr("There is no radio station at this address");
                refused = true;
                return false;
            }
            if (type.find("aac") != std::string::npos || type.find("ogg") != std::string::npos ||
                type.find("opus") != std::string::npos || type.rfind("video/", 0) == 0) {
                error = TrF("The station sends its sound as {0}; only MP3 can be played", type);
                refused = true;
                return false;
            }
            const std::string every = response.headers.Get("icy-metaint");
            sound = RadioSound(static_cast<size_t>(std::max(0L, std::strtol(every.c_str(), nullptr, 10))));
            return true;
        };
        request.onDataChunk = [&](const std::vector<uint8_t>& chunk) {
            if (playlist) {
                if (text.size() < 65536) text.append(chunk.begin(), chunk.end());
                return;
            }
            sound.Feed(chunk.data(), chunk.size(), [&](const uint8_t* data, size_t size) {
                std::unique_lock<std::mutex> lock(mutex);
                moved.wait(lock, [&]() { return stop || bytes.size() < kMostBytes; });
                if (stop) return;
                bytes.insert(bytes.end(), data, data + size);
                heard += size;
                moved.notify_all();
            }, [&](const std::string& title) { Title(title); });
        };
        UltraNetResponse response;
        const UltraNetResult result = UltraNet_HttpRequest(request, response);
        if (stop) break;
        if (refused) break;
        if (playlist && ++playlists <= 3) {
            const std::string next = PlaylistAddress(text);
            if (next.empty()) {
                error = Tr("There is no radio station at this address");
                break;
            }
            url = next;
            error.clear();
            continue;
        }
        if (error.empty()) {
            error = result.message.empty() ? Tr("The station broke off") : result.message;
        }
        tries = heard >= kGoodBytes ? 1 : tries + 1;
        if (tries >= kTries) break;
        std::unique_lock<std::mutex> lock(mutex);
        moved.wait_for(lock, std::chrono::seconds(1), [&]() { return stop.load(); });
        if (heard > 0) error.clear();
    }
    UltraNet_SetThreadAbortCheck(before);
    End(error);
}
#else
void RadioPlayer::Session::Read() { End(Tr("This build has no network support")); }
#endif

void RadioPlayer::Session::End(const std::string& why) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        over = true;
        reason = why;
    }
    moved.notify_all();
}

size_t RadioPlayer::Session::Take(uint8_t* out, size_t wanted, const std::function<void()>& waiting) {
    std::unique_lock<std::mutex> lock(mutex);
    while (!stop && bytes.empty() && !over) {
        moved.wait_for(lock, std::chrono::milliseconds(50));
        if (!stop && bytes.empty() && !over) {
            lock.unlock();
            waiting();
            lock.lock();
        }
    }
    if (stop) return 0;
    const size_t count = std::min(wanted, bytes.size());
    std::copy_n(bytes.begin(), count, out);
    bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(count));
    moved.notify_all();
    return count;
}

void RadioPlayer::Session::Decode() {
    bool audible = false;
    // The station is late: silence until there is enough again, not a stutter.
    const auto waiting = [&]() {
        if (!audible || output->Queued() > 0.05) return;
        audible = false;
        output->Run(false);
        Set(RadioState::Connecting);
    };
    const auto run = [&]() {
        audible = true;
        output->Run(true);
        Set(RadioState::Playing);
    };
    size_t taken = 0;
    bool opening = true;
    const auto stream = UCAudioStreamDecoder::Open([&](uint8_t* out, size_t wanted) -> size_t {
        if (opening && taken >= kNoSoundBytes) return 0;
        const size_t count = Take(out, wanted, waiting);
        taken += count;
        return count;
    }, kSampleRate, kChannels);
    opening = false;
    if (stop) return;
    if (!stream) {
        const std::string unread = Tr("The station's sound could not be read");
        return Fail(taken > 0 ? unread : Reason(unread));
    }
    if (!output->Open(kSampleRate, kChannels, kRoomSeconds)) return Fail(Tr("There is no sound output"));
    float loud = -1;
    const auto wait = [&]() {
        if (const float wanted = volume.load(); wanted != loud) {
            loud = wanted;
            output->SetVolume(loud);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    };
    wait();
    std::vector<float> samples(static_cast<size_t>(kSampleRate / 20) * kChannels);
    while (!stop) {
        const size_t frames = stream->ReadFrames(samples.data(), samples.size() / kChannels);
        if (frames == 0) break;
        for (size_t done = 0; done < frames && !stop;) {
            done += output->Push(samples.data() + done * kChannels, frames - done);
            if (!audible && output->Queued() >= kStartSeconds) run();
            if (done < frames) wait();
        }
    }
    if (!stop && !audible) run();
    while (!stop && output->Queued() > 0.05) wait();
    output->Run(false);
    if (!stop) Fail(Reason(Tr("The station broke off")));
}

RadioPlayer::RadioPlayer(std::function<void()> changed, std::function<std::unique_ptr<Output>()> output)
    : changed_(std::move(changed)), output_(std::move(output)) {
    if (!output_) output_ = []() { return std::make_unique<DesktopOutput>(); };
}

RadioPlayer::~RadioPlayer() {
    End();
    for (const auto& session : ending_) {
        session->reader.join();
        session->decoder.join();
    }
}

void RadioPlayer::End() {
    if (!session_) return;
    session_->Finish();
    ending_.push_back(std::move(session_));
    session_.reset();
}

void RadioPlayer::DropFinished() {
    std::erase_if(ending_, [](const std::shared_ptr<Session>& session) {
        if (session->running > 0) return false;
        session->reader.join();
        session->decoder.join();
        return true;
    });
}

void RadioPlayer::Play(const std::string& address) {
    End();
    DropFinished();
    session_ = std::make_shared<Session>();
    session_->address = address;
    session_->changed = changed_;
    session_->output = output_();
    session_->volume = volume_ * volume_;
    session_->status.address = address;
    session_->status.state = RadioState::Connecting;
    // The player joins both threads before it lets go of the session.
    Session* session = session_.get();
    session->reader = std::thread([session]() {
        session->Read();
        --session->running;
    });
    session->decoder = std::thread([session]() {
        session->Decode();
        session->output.reset();   // here, not on the caller's thread: a sound device takes its time
        --session->running;
    });
    if (changed_) changed_();
}

void RadioPlayer::Stop() {
    if (!session_) return;
    End();
    if (changed_) changed_();
}

void RadioPlayer::SetVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
    if (session_) session_->volume = volume_ * volume_;
}

RadioStatus RadioPlayer::GetStatus() const {
    if (!session_) return {};
    std::lock_guard<std::mutex> lock(session_->mutex);
    return session_->status;
}

} // namespace UltraDesktop
