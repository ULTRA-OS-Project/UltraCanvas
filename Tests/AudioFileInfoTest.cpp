// Tests/AudioFileInfoTest.cpp
// ReadAudioFileInfo (UltraCanvasAudioFileInfo.h): a sound file's facts and
// tags from its headers. Each format is written here byte by byte - small,
// silent, but with the headers a real encoder writes - so the test needs no
// encoder: an MP3 with an ID3v2.3 tag (UTF-16 and Latin-1 text, a numbered
// genre, "3/12", a cover) and an ID3v1 tag filling a gap; a VBR MP3 whose
// Xing header and LAME tag give its frame count and the encoder's delay; FLAC
// with STREAMINFO, Vorbis comments and a picture; Ogg Opus and Ogg Vorbis
// with their comment headers and the length from the last page; WAVE with a
// RIFF INFO list; AIFF with its 80-bit sample rate and a NAME chunk; an M4A's
// iTunes item list; AAC in ADTS frames. A truncated or foreign file is
// refused, never a crash.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasAudioFileInfo.h"
#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

bool Near(double a, double b, double tolerance = 0.01) { return std::fabs(a - b) <= tolerance; }

// ----- byte helpers -----
std::string BE16(uint32_t v) { return { char(v >> 8), char(v) }; }
std::string BE32(uint32_t v) { return { char(v >> 24), char(v >> 16), char(v >> 8), char(v) }; }
std::string LE16(uint32_t v) { return { char(v), char(v >> 8) }; }
std::string LE32(uint32_t v) { return { char(v), char(v >> 8), char(v >> 16), char(v >> 24) }; }
std::string LE64(uint64_t v) { return LE32(uint32_t(v)) + LE32(uint32_t(v >> 32)); }
std::string Synchsafe(uint32_t v) { return { char((v >> 21) & 0x7F), char((v >> 14) & 0x7F), char((v >> 7) & 0x7F), char(v & 0x7F) }; }

void Write(const fs::path& p, const std::string& bytes) {
    std::ofstream out(p, std::ios::binary);
    out << bytes;
}

// ----- ID3 -----
std::string Id3Frame23(const std::string& id, const std::string& data) {
    return id + BE32(uint32_t(data.size())) + std::string(2, '\0') + data;
}
std::string Latin1Text(const std::string& id, const std::string& s) { return Id3Frame23(id, std::string(1, '\0') + s); }
// UTF-16 with a BOM, for text outside Latin-1 ("Björk" stays in, "日本" needs it).
std::string Utf16Text(const std::string& id, const std::u16string& s) {
    std::string d = "\x01\xFF\xFE";
    for (char16_t c : s) d += LE16(c);
    return Id3Frame23(id, d);
}
std::string Id3v23(const std::string& frames) {
    return std::string("ID3\x03\x00\x00", 6) + Synchsafe(uint32_t(frames.size())) + frames;
}
std::string Id3v1(const std::string& title, const std::string& album, int genre) {
    std::string t = "TAG";
    auto field = [&](const std::string& s, size_t n) { std::string f = s.substr(0, n); f.resize(n, '\0'); t += f; };
    field(title, 30); field("", 30); field(album, 30); field("1999", 4); field("", 28);
    t += '\0'; t += char(7); t += char(genre);
    return t;
}

// An MPEG-1 Layer III frame, 128 kb/s, 44.1 kHz, joint stereo: 417 bytes.
std::string Mp3Frame(const std::string& payload = "") {
    std::string f("\xFF\xFB\x90\x40", 4);
    f += payload;
    f.resize(417, '\0');
    return f;
}

// ----- the files -----

std::string MakeMp3() {
    const std::string apic = std::string("\x00image/jpeg\x00\x03\x00", 14) + "\xFF\xD8\xFF\xE0" + std::string(96, 'j');
    const std::string tag = Id3v23(
        Utf16Text("TIT2", u"Café 日本") +
        Latin1Text("TPE1", "Bj\xF6rk") +
        Latin1Text("TRCK", "3/12") +
        Latin1Text("TCON", "(8)") +
        Id3Frame23("COMM", std::string("\x00" "eng" "\x00" "Nice", 9)) +
        Id3Frame23("COMM", std::string("\x00" "eng" "iTunNORM\x00 0000", 18)) +
        Id3Frame23("APIC", apic));
    std::string audio;
    for (int i = 0; i < 100; ++i) audio += Mp3Frame();
    return tag + audio + Id3v1("Other title", "From v1", 17);
}

std::string MakeVbrMp3() {
    // Xing with frames (1) and bytes (2) and no TOC, then the LAME tag: its
    // version string and, 21 bytes in, the encoder delay and padding.
    std::string x = std::string(32, '\0') + "Xing" + BE32(3) + BE32(1000) + BE32(1000 * 417);
    std::string lame = "LAME3.100" + std::string(12, '\0');
    lame += char(576 >> 4); lame += char(((576 & 15) << 4) | (1000 >> 8)); lame += char(1000 & 0xFF);
    x += lame;
    std::string audio = Mp3Frame(x);
    for (int i = 0; i < 20; ++i) audio += Mp3Frame();
    return audio;
}

std::string VorbisComments(const std::string& vendor, const std::vector<std::string>& fields) {
    std::string c = LE32(uint32_t(vendor.size())) + vendor + LE32(uint32_t(fields.size()));
    for (const auto& f : fields) c += LE32(uint32_t(f.size())) + f;
    return c;
}

std::string MakeFlac() {
    // 48 kHz, 2 channels, 24 bits, 96000 samples = 2 s.
    std::string si(34, '\0');
    const uint64_t rate = 48000, ch = 2, bps = 24, total = 96000;
    const uint64_t packed = (rate << 44) | ((ch - 1) << 41) | ((bps - 1) << 36) | total;
    for (int i = 0; i < 8; ++i) si[size_t(10 + i)] = char(packed >> (56 - 8 * i));
    const std::string vc = VorbisComments("reference libFLAC 1.4.3 20230623",
        { "TITLE=Lossless", "ARTIST=One", "ARTIST=Two", "TRACKNUMBER=5", "TRACKTOTAL=9",
          "DISCNUMBER=01", "GENRE=Classical", "REPLAYGAIN_TRACK_GAIN=-6.2 dB" });
    std::string pic = BE32(3) + BE32(9) + "image/png" + BE32(0) + BE32(300) + BE32(200) + BE32(24) + BE32(0) +
                      BE32(8) + std::string("\x89PNG\r\n\x1A\n", 8);
    auto block = [](int type, bool last, const std::string& body) {
        return std::string(1, char((last ? 0x80 : 0) | type)) + BE32(uint32_t(body.size())).substr(1) + body;
    };
    return "fLaC" + block(0, false, si) + block(4, false, vc) + block(6, true, pic) + std::string(1000, '\0');
}

std::string OggPage(uint8_t type, int64_t granule, uint32_t seq, const std::string& packet) {
    std::string lacing;
    size_t left = packet.size();
    while (left >= 255) { lacing += char(255); left -= 255; }
    lacing += char(left);
    return "OggS" + std::string(1, '\0') + std::string(1, char(type)) + LE64(uint64_t(granule)) +
           LE32(0x1234) + LE32(seq) + LE32(0) + std::string(1, char(lacing.size())) + lacing + packet;
}

std::string MakeOpus() {
    const std::string head = "OpusHead" + std::string(1, '\x01') + std::string(1, '\x02') + LE16(312) + LE32(44100) + LE16(0) + '\0';
    const std::string tags = "OpusTags" + VorbisComments("libopus 1.4", { "title=Short", "album=Ogg Album", "date=2020-05-01" });
    return OggPage(2, 0, 0, head) + OggPage(0, 0, 1, tags) +
           OggPage(0, 48000, 2, std::string(100, 'a')) + OggPage(4, 3 * 48000 + 312, 3, std::string(100, 'b'));
}

std::string MakeVorbis() {
    const std::string id = "\x01vorbis" + LE32(0) + std::string(1, '\x01') + LE32(22050) + LE32(0) + LE32(64000) + LE32(0) + "\xB8\x01";
    const std::string comments = "\x03vorbis" + VorbisComments("Xiph.Org libVorbis I 20200704", { "ARTIST=Voice" }) + "\x01";
    return OggPage(2, 0, 0, id) + OggPage(0, 0, 1, comments) + OggPage(4, 22050 * 4, 2, std::string(50, 'c'));
}

std::string MakeWave() {
    const std::string fmt = LE16(1) + LE16(1) + LE32(8000) + LE32(16000) + LE16(2) + LE16(16);
    auto info = [](const char* id, const std::string& text) {
        std::string t = text + '\0';
        std::string c = std::string(id, 4) + LE32(uint32_t(t.size())) + t;
        if (t.size() & 1) c += '\0';
        return c;
    };
    const std::string list = "INFO" + info("INAM", "Wave title") + info("IART", "Wave artist") +
                             info("ICRD", "2001") + info("ISFT", "Recorder 2.0");
    const std::string data(32000, '\0');   // 2 s
    const std::string body = "WAVE" + std::string("fmt ") + LE32(16) + fmt +
                             "LIST" + LE32(uint32_t(list.size())) + list +
                             "data" + LE32(uint32_t(data.size())) + data;
    return "RIFF" + LE32(uint32_t(body.size())) + body;
}

std::string MakeAiff() {
    // 44100 as an 80-bit extended: exponent 16398, mantissa 0xAC44 << 48.
    const std::string rate = std::string("\x40\x0E\xAC\x44", 4) + std::string(6, '\0');
    const std::string comm = BE16(1) + BE32(22050) + BE16(16) + rate;   // 0.5 s mono
    const std::string name = "An AIFF";
    std::string body = "AIFF" + std::string("COMM") + BE32(uint32_t(comm.size())) + comm +
                       "NAME" + BE32(uint32_t(name.size())) + name + '\0' +
                       "SSND" + BE32(8 + 44100) + std::string(8 + 44100, '\0');
    return "FORM" + BE32(uint32_t(body.size())) + body;
}

std::string Atom(const char* type, const std::string& body) { return BE32(uint32_t(8 + body.size())) + type + body; }

std::string MakeM4a() {
    auto data = [](uint32_t type, const std::string& v) { return Atom("data", BE32(type) + BE32(0) + v); };
    const std::string ilst = Atom("ilst",
        Atom("\xA9nam", data(1, "Apple song")) +
        Atom("\xA9" "ART", data(1, "Apple artist")) +
        Atom("trkn", data(0, BE16(0) + BE16(7) + BE16(10) + BE16(0))) +
        Atom("gnre", data(0, BE16(18))) +   // ID3 genre 17 + 1: Rock
        Atom("covr", data(13, std::string("\xFF\xD8\xFF\xDB", 4) + std::string(60, 'c'))) +
        Atom("\xA9too", data(1, "Lavf60.16.100")));
    const std::string hdlr = Atom("hdlr", std::string(8, '\0') + "mdirappl" + std::string(9, '\0'));
    const std::string meta = Atom("meta", std::string(4, '\0') + hdlr + ilst);
    return Atom("ftyp", "M4A " + BE32(0) + "M4A isom") + Atom("moov", Atom("udta", meta));
}

std::string MakeAdts() {
    // AAC LC, 44.1 kHz, stereo, 200-byte frames: 43 frames = 1024 * 43 samples.
    std::string out;
    for (int i = 0; i < 43; ++i) {
        const uint32_t len = 200;
        std::string h = { char(0xFF), char(0xF1), char((1 << 6) | (4 << 2) | 0), char((2 << 6) | ((len >> 11) & 3)),
                          char((len >> 3) & 0xFF), char(((len & 7) << 5) | 0x1F), char(0xFC) };
        h.resize(len, '\0');
        out += h;
    }
    return out;
}

} // namespace

int main() {
    std::cout << "AudioFileInfoTest\n";
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8(
        "uc-audio-info-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    auto read = [&](const char* name, const std::string& bytes, AudioFileInfo& info) {
        Write(dir / name, bytes);
        return ReadAudioFileInfo(PathToUtf8(dir / name), info);
    };
    AudioFileInfo a;

    std::cout << "\nMP3 with ID3v2.3 and ID3v1\n";
    Check(read("song.mp3", MakeMp3(), a), "read");
    Check(a.format == "MP3" && a.codec == "MPEG-1 Layer III", "MPEG-1 Layer III");
    Check(a.sampleRate == 44100 && a.channels == 2 && a.channelMode == "Joint stereo", "44.1 kHz, joint stereo");
    Check(a.bitRate == 128000 && !a.variableBitRate, "128 kb/s, constant");
    Check(Near(a.duration, 100 * 417 * 8 / 128000.0), "the length from the size and the bit rate");
    Check(a.Tag("Title") == "Caf\xC3\xA9 \xE6\x97\xA5\xE6\x9C\xAC", "a UTF-16 title in UTF-8");
    Check(a.Tag("Artist") == "Bj\xC3\xB6rk", "a Latin-1 artist in UTF-8");
    Check(a.Tag("Track") == "3 of 12", "3/12 as 3 of 12");
    Check(a.Tag("Genre") == "Jazz", "genre (8) is Jazz");
    Check(a.Tag("Comment") == "Nice", "the comment, not iTunes' bookkeeping");
    Check(a.Tag("Album") == "From v1", "ID3v1 fills what v2 left out");
    Check(a.tags.front().first == "Title", "Title first");
    Check(a.coverArtType == "JPEG" && a.coverArtBytes == 100, "the front cover: JPEG, 100 bytes");
    Check(a.tagFormat == "ID3v2.3 + ID3v1", "both tags named");

    std::cout << "\nVBR MP3 with Xing and LAME\n";
    Check(read("vbr.mp3", MakeVbrMp3(), a), "read");
    Check(a.variableBitRate, "variable bit rate");
    Check(Near(a.duration, (1000.0 * 1152 - 576 - 1000) / 44100), "the length from the frame count, less the encoder delay and padding");
    Check(a.encoder == "LAME 3.100", "the encoder from the LAME tag");
    Check(a.tags.empty() && a.tagFormat.empty(), "no tags");

    std::cout << "\nFLAC\n";
    Check(read("a.flac", MakeFlac(), a), "read");
    Check(a.codec == "FLAC" && a.sampleRate == 48000 && a.channels == 2 && a.bitsPerSample == 24, "48 kHz, stereo, 24 bits");
    Check(Near(a.duration, 2.0), "2 s from the sample count");
    Check(a.Tag("Artist") == "One, Two", "two artists");
    Check(a.Tag("Track") == "5 of 9" && a.Tag("Disc") == "1", "track 5 of 9, disc 1");
    Check(a.Tag("Replaygain track gain") == "-6.2 dB", "an unknown comment under its own name");
    Check(a.encoder == "reference libFLAC 1.4.3 20230623", "the vendor string as the encoder");
    Check(a.coverArtType == "PNG" && a.coverArtWidth == 300 && a.coverArtHeight == 200, "a PNG cover, 300 x 200");
    Check(a.tagFormat == "Vorbis comments", "Vorbis comments");

    std::cout << "\nOgg Opus\n";
    Check(read("a.opus", MakeOpus(), a), "read");
    Check(a.format == "Ogg" && a.codec == "Opus" && a.sampleRate == 48000 && a.channels == 2, "Opus, 48 kHz, stereo");
    Check(Near(a.duration, 3.0), "3 s: the last granule less the pre-skip");
    Check(a.Tag("Title") == "Short" && a.Tag("Album") == "Ogg Album" && a.Tag("Date") == "2020-05-01", "lower-case keys read");

    std::cout << "\nOgg Vorbis\n";
    Check(read("a.ogg", MakeVorbis(), a), "read");
    Check(a.codec == "Vorbis" && a.sampleRate == 22050 && a.channels == 1, "Vorbis, 22.05 kHz, mono");
    Check(Near(a.duration, 4.0) && a.Tag("Artist") == "Voice", "4 s, the artist");

    std::cout << "\nWAVE\n";
    Check(read("a.wav", MakeWave(), a), "read");
    Check(a.codec == "PCM" && a.sampleRate == 8000 && a.channels == 1 && a.bitsPerSample == 16, "PCM, 8 kHz, mono, 16 bits");
    Check(Near(a.duration, 2.0) && a.bitRate == 128000, "2 s at 128 kb/s");
    Check(a.Tag("Title") == "Wave title" && a.Tag("Artist") == "Wave artist" && a.Tag("Date") == "2001", "RIFF INFO tags");
    Check(a.encoder == "Recorder 2.0" && a.tagFormat == "RIFF INFO", "ISFT is the encoder");

    std::cout << "\nAIFF\n";
    Check(read("a.aiff", MakeAiff(), a), "read");
    Check(a.sampleRate == 44100 && a.channels == 1 && a.bitsPerSample == 16, "the 80-bit 44100");
    Check(Near(a.duration, 0.5) && a.Tag("Title") == "An AIFF", "0.5 s, the NAME chunk");

    std::cout << "\nM4A tags\n";
    Check(read("a.m4a", MakeM4a(), a), "read");
    Check(a.Tag("Title") == "Apple song" && a.Tag("Artist") == "Apple artist", "title and artist");
    Check(a.Tag("Track") == "7 of 10" && a.Tag("Genre") == "Rock", "track 7 of 10, genre Rock");
    Check(a.coverArtType == "JPEG" && a.encoder == "Lavf60.16.100" && a.tagFormat == "iTunes", "cover, encoder, iTunes");

    std::cout << "\nAAC (ADTS)\n";
    Check(read("a.aac", MakeAdts(), a), "read");
    Check(a.codec == "AAC LC" && a.sampleRate == 44100 && a.channels == 2, "AAC LC, 44.1 kHz, stereo");
    Check(Near(a.duration, 43 * 1024 / 44100.0), "the length from the frame count");

    std::cout << "\nNot audio, or cut short\n";
    Check(!read("text.mp3", "just some text, not a sound at all", a), "text named .mp3 is refused");
    const std::string flac = MakeFlac();
    // Cut inside a header: refused, or read as far as it goes - never a
    // value past the end (a sample rate from bytes that are not there).
    int refusedOrPlausible = 0;
    for (size_t cut : { size_t(4), size_t(10), size_t(30), size_t(60) }) {
        AudioFileInfo t;
        const bool ok = read("cut.flac", flac.substr(0, cut), t);
        if (!ok || t.sampleRate == 48000) ++refusedOrPlausible;
    }
    const std::string wave = MakeWave();
    for (size_t cut : { size_t(12), size_t(20), size_t(30), size_t(50) }) {
        AudioFileInfo t;
        const bool ok = read("cut.wav", wave.substr(0, cut), t);
        if (!ok || t.sampleRate == 8000) ++refusedOrPlausible;
    }
    Check(refusedOrPlausible == 8, "truncated FLAC and WAVE files: refused or read as far as they go");
    Check(Id3GenreName(0) == "Blues" && Id3GenreName(191) == "Psybient" && Id3GenreName(192).empty(),
          "the ID3 genre list");

    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << (g_failures == 0 ? "All checks passed\n" : "Some checks FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
