// UltraCanvas/core/UltraCanvasAudioFileInfo.cpp
// See UltraCanvasAudioFileInfo.h.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasAudioFileInfo.h"
#include "UltraCanvasVideoFileInfo.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>

namespace UltraCanvas {

namespace {

using Bytes = std::vector<uint8_t>;

// ===== THE FILE =====

class FileBytes {
public:
    explicit FileBytes(const std::string& path) : in(PathFromUtf8(path), std::ios::binary) {
        if (!in) return;
        in.seekg(0, std::ios::end);
        size = static_cast<uint64_t>(in.tellg());
        in.seekg(0);
    }
    bool IsOpen() const { return static_cast<bool>(in); }
    uint64_t Size() const { return size; }
    // Up to `n` bytes at `offset`; fewer at the end of the file.
    Bytes Read(uint64_t offset, uint64_t n) {
        Bytes out;
        if (offset >= size) return out;
        n = std::min<uint64_t>(n, size - offset);
        out.resize(static_cast<size_t>(n));
        in.clear();
        in.seekg(static_cast<std::streamoff>(offset));
        in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(n));
        out.resize(static_cast<size_t>(in.gcount()));
        return out;
    }
private:
    std::ifstream in;
    uint64_t size = 0;
};

constexpr uint64_t kMaxTagBytes = 16u * 1024u * 1024u;   // a tag with a large cover

uint16_t U16BE(const uint8_t* p) { return uint16_t((p[0] << 8) | p[1]); }
uint16_t U16LE(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t U32BE(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint32_t U32LE(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
uint64_t U64LE(const uint8_t* p) { return uint64_t(U32LE(p)) | (uint64_t(U32LE(p + 4)) << 32); }
uint64_t U64BE(const uint8_t* p) { return (uint64_t(U32BE(p)) << 32) | U32BE(p + 4); }
uint32_t Synchsafe(const uint8_t* p) { return (uint32_t(p[0] & 0x7F) << 21) | (uint32_t(p[1] & 0x7F) << 14) | (uint32_t(p[2] & 0x7F) << 7) | (p[3] & 0x7F); }

// ===== TEXT =====

void AppendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) out += char(cp);
    else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
    else { out += char(0xF0 | (cp >> 18)); out += char(0x80 | ((cp >> 12) & 0x3F)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
}

std::string Latin1ToUtf8(const uint8_t* p, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) AppendUtf8(out, p[i]);
    return out;
}

bool IsValidUtf8(const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n;) {
        const uint8_t c = p[i];
        size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (len == 0 || i + len > n) return false;
        for (size_t k = 1; k < len; ++k) if ((p[i + k] & 0xC0) != 0x80) return false;
        i += len;
    }
    return true;
}

// UTF-8 when it is valid UTF-8, Latin-1 otherwise (RIFF INFO, AIFF text).
std::string Utf8OrLatin1(const uint8_t* p, size_t n) {
    return IsValidUtf8(p, n) ? std::string(reinterpret_cast<const char*>(p), n) : Latin1ToUtf8(p, n);
}

std::string Utf16ToUtf8(const uint8_t* p, size_t n, bool bigEndian) {
    std::string out;
    for (size_t i = 0; i + 1 < n; i += 2) {
        uint32_t u = bigEndian ? U16BE(p + i) : U16LE(p + i);
        if (u >= 0xD800 && u < 0xDC00 && i + 3 < n) {
            const uint32_t lo = bigEndian ? U16BE(p + i + 2) : U16LE(p + i + 2);
            if (lo >= 0xDC00 && lo < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); i += 2; }
        }
        AppendUtf8(out, u);
    }
    return out;
}

std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == '\0' || std::isspace(static_cast<unsigned char>(s.back())))) s.pop_back();
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    return s.substr(a);
}

std::string ImageTypeOf(const std::string& mime, const uint8_t* data, size_t n) {
    if (n >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) return "JPEG";
    if (n >= 8 && std::memcmp(data, "\x89PNG", 4) == 0) return "PNG";
    if (n >= 6 && std::memcmp(data, "GIF8", 4) == 0) return "GIF";
    if (n >= 12 && std::memcmp(data, "RIFF", 4) == 0 && std::memcmp(data + 8, "WEBP", 4) == 0) return "WebP";
    std::string m = mime;
    for (auto& c : m) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (m.find("jpeg") != std::string::npos || m.find("jpg") != std::string::npos) return "JPEG";
    if (m.find("png") != std::string::npos) return "PNG";
    return m.empty() ? "picture" : m;
}

// ===== TAGS =====
// The labels a person reads, and the order they are shown in. A tag under
// any other name follows them in the order the file has it.

const std::vector<std::string>& LabelOrder() {
    static const std::vector<std::string> order = {
        "Title", "Artist", "Album", "Album artist", "Track", "Disc", "Date", "Genre",
        "Composer", "Lyricist", "Conductor", "Performer", "Original artist", "Publisher",
        "Copyright", "Grouping", "Subtitle", "BPM", "Key", "Language", "ISRC",
        "Description", "Comment", "Lyrics", "Encoded by" };
    return order;
}

struct TagSet {
    std::vector<std::pair<std::string, std::string>> items;
    std::string trackTotal, discTotal;

    void Add(const std::string& label, std::string value) {
        value = Trim(value);
        if (label.empty() || value.empty()) return;
        for (auto& [k, v] : items) {
            if (k != label) continue;
            if (v == value) return;
            // A second value for the same tag (two artists): both.
            if (v.find(value) == std::string::npos) v += ", " + value;
            return;
        }
        items.emplace_back(label, value);
    }
    bool Has(const std::string& label) const {
        for (const auto& kv : items) if (kv.first == label) return true;
        return false;
    }
    // Whatever is set stays; a later, weaker source (ID3v1) only fills gaps.
    void AddIfMissing(const std::string& label, const std::string& value) {
        if (!Has(label)) Add(label, value);
    }

    std::vector<std::pair<std::string, std::string>> Finish() {
        auto withTotal = [&](const char* label, const std::string& total) {
            for (auto& [k, v] : items) {
                if (k != label) continue;
                // "3/12" (ID3, Vorbis) as "3 of 12"; a bare "03" as "3".
                std::string num = v, of = total;
                const size_t slash = v.find('/');
                if (slash != std::string::npos) { num = Trim(v.substr(0, slash)); of = Trim(v.substr(slash + 1)); }
                auto strip = [](std::string s) {
                    while (s.size() > 1 && s[0] == '0') s.erase(0, 1);
                    return s;
                };
                num = strip(num);
                of = strip(of);
                v = (of.empty() || of == "0") ? num : num + " of " + of;
            }
        };
        withTotal("Track", trackTotal);
        withTotal("Disc", discTotal);
        const auto& order = LabelOrder();
        auto rank = [&](const std::string& k) {
            const auto it = std::find(order.begin(), order.end(), k);
            return it == order.end() ? order.size() : size_t(it - order.begin());
        };
        std::stable_sort(items.begin(), items.end(),
                         [&](const auto& a, const auto& b) { return rank(a.first) < rank(b.first); });
        return items;
    }
};

// A genre as ID3 writes it: "(17)", "17", "(17)Rock", "Rock".
std::string GenreText(const std::string& raw) {
    std::string s = Trim(raw);
    if (s.size() > 2 && s[0] == '(' && std::isdigit(static_cast<unsigned char>(s[1]))) {
        const size_t close = s.find(')');
        if (close != std::string::npos) {
            const std::string rest = Trim(s.substr(close + 1));
            if (!rest.empty()) return rest;
            const std::string name = Id3GenreName(std::atoi(s.c_str() + 1));
            return name.empty() ? s : name;
        }
    }
    if (!s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
        const std::string name = Id3GenreName(std::atoi(s.c_str()));
        if (!name.empty()) return name;
    }
    return s;
}

// Vorbis comments (FLAC, Ogg): KEY=value, keys case-insensitive.
const char* VorbisLabel(const std::string& upper) {
    static const std::map<std::string, const char*> names = {
        {"TITLE", "Title"}, {"ARTIST", "Artist"}, {"ALBUM", "Album"},
        {"ALBUMARTIST", "Album artist"}, {"ALBUM ARTIST", "Album artist"}, {"ALBUM_ARTIST", "Album artist"},
        {"TRACKNUMBER", "Track"}, {"DISCNUMBER", "Disc"}, {"DATE", "Date"}, {"YEAR", "Date"},
        {"GENRE", "Genre"}, {"COMPOSER", "Composer"}, {"LYRICIST", "Lyricist"},
        {"CONDUCTOR", "Conductor"}, {"PERFORMER", "Performer"}, {"ORGANIZATION", "Publisher"},
        {"LABEL", "Publisher"}, {"PUBLISHER", "Publisher"}, {"COPYRIGHT", "Copyright"},
        {"GROUPING", "Grouping"}, {"SUBTITLE", "Subtitle"}, {"BPM", "BPM"}, {"KEY", "Key"},
        {"INITIALKEY", "Key"}, {"LANGUAGE", "Language"}, {"ISRC", "ISRC"},
        {"DESCRIPTION", "Description"}, {"COMMENT", "Comment"}, {"LYRICS", "Lyrics"},
        {"UNSYNCEDLYRICS", "Lyrics"}, {"ENCODED-BY", "Encoded by"}, {"ENCODEDBY", "Encoded by"},
    };
    const auto it = names.find(upper);
    return it == names.end() ? nullptr : it->second;
}

// "REPLAYGAIN_TRACK_GAIN" -> "Replaygain track gain".
std::string Readable(const std::string& key) {
    std::string out;
    for (char c : key) out += (c == '_') ? ' ' : char(std::tolower(static_cast<unsigned char>(c)));
    if (!out.empty()) out[0] = char(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

void ParseFlacPicture(const uint8_t* p, size_t n, AudioFileInfo& info);

std::string Base64Decode(const std::string& in) {
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    uint32_t buf = 0;
    int bits = 0;
    for (char c : in) {
        const size_t v = chars.find(c);
        if (v == std::string::npos) continue;
        buf = (buf << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) { bits -= 8; out += char((buf >> bits) & 0xFF); }
    }
    return out;
}

// A Vorbis comment block: vendor, then count x (length, "KEY=value"), all
// little-endian. The vendor names the encoder.
void ParseVorbisComments(const uint8_t* p, size_t n, TagSet& tags, AudioFileInfo& info) {
    if (n < 8) return;
    const uint32_t vendorLen = U32LE(p);
    if (4ull + vendorLen + 4 > n) return;
    const std::string vendor = Trim(std::string(reinterpret_cast<const char*>(p + 4), vendorLen));
    size_t pos = 4 + vendorLen;
    const uint32_t count = U32LE(p + pos);
    pos += 4;
    std::string encoderTag;
    for (uint32_t i = 0; i < count && pos + 4 <= n; ++i) {
        const uint32_t len = U32LE(p + pos);
        pos += 4;
        if (pos + len > n) break;
        const std::string field(reinterpret_cast<const char*>(p + pos), len);
        pos += len;
        const size_t eq = field.find('=');
        if (eq == std::string::npos) continue;
        std::string key = field.substr(0, eq);
        for (auto& c : key) c = char(std::toupper(static_cast<unsigned char>(c)));
        const std::string value = field.substr(eq + 1);
        if (key == "METADATA_BLOCK_PICTURE") {
            const std::string pic = Base64Decode(value);
            ParseFlacPicture(reinterpret_cast<const uint8_t*>(pic.data()), pic.size(), info);
            continue;
        }
        if (key == "COVERART") {   // the old, unofficial form: the bare image
            const std::string pic = Base64Decode(value);
            info.coverArtType = ImageTypeOf("", reinterpret_cast<const uint8_t*>(pic.data()), pic.size());
            info.coverArtBytes = pic.size();
            continue;
        }
        if (key == "ENCODER") { encoderTag = value; continue; }
        if (key == "TRACKTOTAL" || key == "TOTALTRACKS") { tags.trackTotal = Trim(value); continue; }
        if (key == "DISCTOTAL" || key == "TOTALDISCS") { tags.discTotal = Trim(value); continue; }
        if (key == "GENRE") { tags.Add("Genre", GenreText(value)); continue; }
        if (const char* label = VorbisLabel(key)) tags.Add(label, value);
        else tags.Add(Readable(key), value);
    }
    info.encoder = !encoderTag.empty() ? Trim(encoderTag) : vendor;
}

// A FLAC PICTURE block (also inside METADATA_BLOCK_PICTURE): type, MIME,
// description, width, height, depth, colours, data length, data. Type 3 (the
// front cover) wins over any other picture.
void ParseFlacPicture(const uint8_t* p, size_t n, AudioFileInfo& info) {
    if (n < 32) return;
    const uint32_t type = U32BE(p);
    size_t pos = 4;
    const uint32_t mimeLen = U32BE(p + pos); pos += 4;
    if (pos + mimeLen + 4 > n) return;
    const std::string mime(reinterpret_cast<const char*>(p + pos), mimeLen); pos += mimeLen;
    const uint32_t descLen = U32BE(p + pos); pos += 4;
    if (pos + descLen + 20 > n) return;
    pos += descLen;
    const uint32_t w = U32BE(p + pos), h = U32BE(p + pos + 4);
    pos += 16;
    const uint32_t dataLen = U32BE(p + pos); pos += 4;
    if (!info.coverArtType.empty() && type != 3) return;
    info.coverArtType = ImageTypeOf(mime, p + pos, std::min<size_t>(dataLen, n - pos));
    info.coverArtBytes = dataLen;
    info.coverArtWidth = int(w);
    info.coverArtHeight = int(h);
}

// ===== ID3 =====

// ID3v2 frames, v2.3 / v2.4 ids and their v2.2 three-letter forms.
const char* Id3Label(const std::string& id) {
    static const std::map<std::string, const char*> names = {
        {"TIT2", "Title"}, {"TT2", "Title"}, {"TPE1", "Artist"}, {"TP1", "Artist"},
        {"TALB", "Album"}, {"TAL", "Album"}, {"TPE2", "Album artist"}, {"TP2", "Album artist"},
        {"TRCK", "Track"}, {"TRK", "Track"}, {"TPOS", "Disc"}, {"TPA", "Disc"},
        {"TYER", "Date"}, {"TYE", "Date"}, {"TDRC", "Date"}, {"TCON", "Genre"}, {"TCO", "Genre"},
        {"TCOM", "Composer"}, {"TCM", "Composer"}, {"TEXT", "Lyricist"}, {"TXT", "Lyricist"},
        {"TPE3", "Conductor"}, {"TP3", "Conductor"}, {"TOPE", "Original artist"}, {"TOA", "Original artist"},
        {"TPUB", "Publisher"}, {"TPB", "Publisher"}, {"TCOP", "Copyright"}, {"TCR", "Copyright"},
        {"TIT1", "Grouping"}, {"TT1", "Grouping"}, {"TIT3", "Subtitle"}, {"TT3", "Subtitle"},
        {"TBPM", "BPM"}, {"TBP", "BPM"}, {"TKEY", "Key"}, {"TKE", "Key"},
        {"TLAN", "Language"}, {"TLA", "Language"}, {"TSRC", "ISRC"}, {"TRC", "ISRC"},
        {"TENC", "Encoded by"}, {"TEN", "Encoded by"},
    };
    const auto it = names.find(id);
    return it == names.end() ? nullptr : it->second;
}

// An ID3v2 text in encoding `enc`: 0 Latin-1, 1 UTF-16 with BOM, 2 UTF-16BE,
// 3 UTF-8. v2.4 separates several values with NUL: they come back joined.
std::string Id3Text(uint8_t enc, const uint8_t* p, size_t n) {
    std::vector<std::string> parts;
    if (enc == 1 || enc == 2) {
        size_t start = 0;
        bool big = enc == 2;
        auto flush = [&](size_t end) {
            size_t s = start;
            if (enc == 1 && end - s >= 2) {
                if (p[s] == 0xFF && p[s + 1] == 0xFE) { big = false; s += 2; }
                else if (p[s] == 0xFE && p[s + 1] == 0xFF) { big = true; s += 2; }
            }
            parts.push_back(Utf16ToUtf8(p + s, end - s, big));
        };
        size_t i = 0;
        for (; i + 1 < n; i += 2) {
            if (p[i] == 0 && p[i + 1] == 0) { flush(i); start = i + 2; }
        }
        if (start < n) flush(n - ((n - start) % 2));
    } else {
        size_t start = 0;
        for (size_t i = 0; i <= n; ++i) {
            if (i == n || p[i] == 0) {
                if (i > start) parts.push_back(enc == 3 ? std::string(reinterpret_cast<const char*>(p + start), i - start)
                                                         : Latin1ToUtf8(p + start, i - start));
                start = i + 1;
            }
        }
    }
    std::string out;
    for (auto& s : parts) {
        s = Trim(s);
        if (s.empty()) continue;
        if (!out.empty()) out += ", ";
        out += s;
    }
    return out;
}

// The length of a NUL-terminated string in encoding `enc` (with its
// terminator), for frames that have a description before the value.
size_t Id3TerminatedLength(uint8_t enc, const uint8_t* p, size_t n) {
    if (enc == 1 || enc == 2) {
        for (size_t i = 0; i + 1 < n; i += 2) if (p[i] == 0 && p[i + 1] == 0) return i + 2;
        return n;
    }
    for (size_t i = 0; i < n; ++i) if (p[i] == 0) return i + 1;
    return n;
}

Bytes RemoveUnsync(const uint8_t* p, size_t n) {
    Bytes out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(p[i]);
        if (p[i] == 0xFF && i + 1 < n && p[i + 1] == 0x00) ++i;
    }
    return out;
}

// An ID3v2 tag at `offset`; returns its whole length (0 when there is none).
uint64_t ReadId3v2(FileBytes& file, uint64_t offset, TagSet& tags, AudioFileInfo& info, std::string& version) {
    const Bytes h = file.Read(offset, 10);
    if (h.size() < 10 || std::memcmp(h.data(), "ID3", 3) != 0 || h[3] < 2 || h[3] > 4) return 0;
    const int major = h[3];
    const uint8_t flags = h[5];
    const uint32_t size = Synchsafe(h.data() + 6);
    const uint64_t total = 10ull + size + ((flags & 0x10) ? 10 : 0);
    Bytes body = file.Read(offset + 10, std::min<uint64_t>(size, kMaxTagBytes));
    if (major < 4 && (flags & 0x80)) body = RemoveUnsync(body.data(), body.size());
    version = "ID3v2." + std::to_string(major);

    size_t pos = 0;
    if (flags & 0x40) {   // extended header
        if (body.size() < 4) return total;
        pos = major == 4 ? Synchsafe(body.data()) : U32BE(body.data()) + 4;
    }
    const size_t idLen = major == 2 ? 3 : 4, headLen = major == 2 ? 6 : 10;
    while (pos + headLen <= body.size()) {
        const uint8_t* f = body.data() + pos;
        if (f[0] == 0) break;   // padding
        const std::string id(reinterpret_cast<const char*>(f), idLen);
        uint32_t len = major == 2 ? (uint32_t(f[3]) << 16 | uint32_t(f[4]) << 8 | f[5])
                     : major == 4 ? Synchsafe(f + 4) : U32BE(f + 4);
        const uint16_t fflags = major == 2 ? 0 : U16BE(f + 8);
        pos += headLen;
        if (len > body.size() - pos) break;
        Bytes data(body.begin() + long(pos), body.begin() + long(pos + len));
        pos += len;
        if (major == 4 && (fflags & 0x0002)) data = RemoveUnsync(data.data(), data.size());
        if (major == 4 && (fflags & 0x0001) && data.size() >= 4) data.erase(data.begin(), data.begin() + 4);
        if ((major == 3 && (fflags & 0x00C0)) || (major == 4 && (fflags & 0x000C))) continue;   // compressed / encrypted
        if (data.empty()) continue;
        const uint8_t enc = data[0];
        const uint8_t* d = data.data() + 1;
        const size_t dn = data.size() - 1;

        if (id == "APIC" || id == "PIC") {
            size_t p = 0;
            std::string mime;
            if (id == "PIC") { if (dn < 4) continue; mime = std::string(reinterpret_cast<const char*>(d), 3); p = 3; }
            else { const size_t m = Id3TerminatedLength(0, d, dn); mime = std::string(reinterpret_cast<const char*>(d), m ? m - 1 : 0); p = m; }
            if (p >= dn) continue;
            const uint8_t picType = d[p++];
            p += Id3TerminatedLength(enc, d + p, dn - p);
            if (p > dn) continue;
            if (!info.coverArtType.empty() && picType != 3) continue;
            info.coverArtType = ImageTypeOf(mime, d + p, dn - p);
            info.coverArtBytes = dn - p;
            continue;
        }
        if (id == "COMM" || id == "COM" || id == "USLT" || id == "ULT") {
            if (dn < 3) continue;
            const size_t descLen = Id3TerminatedLength(enc, d + 3, dn - 3);
            const std::string desc = Id3Text(enc, d + 3, descLen);
            // iTunes' own bookkeeping (iTunNORM, iTunSMPB ...) is no comment.
            if (desc.rfind("iTun", 0) == 0) continue;
            const std::string text = Id3Text(enc, d + 3 + descLen, dn - 3 - descLen);
            tags.Add((id == "COMM" || id == "COM") ? "Comment" : "Lyrics", text);
            continue;
        }
        if (id == "TXXX" || id == "TXX") {
            const size_t descLen = Id3TerminatedLength(enc, d, dn);
            const std::string desc = Id3Text(enc, d, descLen);
            if (desc.empty()) continue;
            // A user-defined frame under a known tag's name (ffmpeg writes
            // "comment" so) is that tag.
            std::string upper = desc;
            for (auto& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
            const char* known = VorbisLabel(upper);
            tags.Add(known ? known : desc, Id3Text(enc, d + descLen, dn - descLen));
            continue;
        }
        if (id == "TSSE" || id == "TSS") { info.encoder = Id3Text(enc, d, dn); continue; }
        if ((id == "TLEN" || id == "TLE") && info.duration <= 0) {
            const double ms = std::atof(Id3Text(enc, d, dn).c_str());   // locale-ok: digits only
            if (ms > 0) info.duration = ms / 1000.0;
            continue;
        }
        if (id[0] != 'T') continue;
        const char* label = Id3Label(id);
        if (!label) continue;
        std::string text = Id3Text(enc, d, dn);
        if (std::strcmp(label, "Genre") == 0) {
            // v2.4 lists several genres NUL-separated, which Id3Text joined
            // with ", "; each may be an ID3v1 number.
            std::string joined;
            size_t from = 0;
            while (from <= text.size()) {
                size_t to = text.find(", ", from);
                if (to == std::string::npos) to = text.size();
                const std::string g = GenreText(text.substr(from, to - from));
                if (!g.empty()) joined += (joined.empty() ? "" : ", ") + g;
                from = to + 2;
            }
            text = joined;
        }
        tags.Add(label, text);
    }
    return total;
}

// The 128-byte ID3v1 tag at the end of the file. Only what a v2 tag left out.
bool ReadId3v1(FileBytes& file, TagSet& tags) {
    if (file.Size() < 128) return false;
    const Bytes t = file.Read(file.Size() - 128, 128);
    if (t.size() < 128 || std::memcmp(t.data(), "TAG", 3) != 0) return false;
    auto field = [&](size_t at, size_t len) {
        size_t n = 0;
        while (n < len && t[at + n] != 0) ++n;
        return Trim(Latin1ToUtf8(t.data() + at, n));
    };
    tags.AddIfMissing("Title", field(3, 30));
    tags.AddIfMissing("Artist", field(33, 30));
    tags.AddIfMissing("Album", field(63, 30));
    tags.AddIfMissing("Date", field(93, 4));
    const bool v11 = t[125] == 0 && t[126] != 0;
    tags.AddIfMissing("Comment", field(97, v11 ? 28 : 30));
    if (v11) tags.AddIfMissing("Track", std::to_string(t[126]));
    tags.AddIfMissing("Genre", Id3GenreName(t[127]));
    return true;
}

// ===== MP3 =====

struct MpegHeader {
    int version = 0;     // 1, 2 or 25 (2.5)
    int layer = 0;       // 1..3
    int bitrate = 0;     // kb/s
    int sampleRate = 0;
    int channelMode = 0; // 0 stereo, 1 joint, 2 dual, 3 mono
    int frameBytes = 0;
    int samples = 0;
};

bool ParseMpegHeader(const uint8_t* p, MpegHeader& h) {
    if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0) return false;
    const int ver = (p[1] >> 3) & 3, lay = (p[1] >> 1) & 3;
    const int bri = (p[2] >> 4) & 15, sri = (p[2] >> 2) & 3, pad = (p[2] >> 1) & 1;
    if (ver == 1 || lay == 0 || bri == 0 || bri == 15 || sri == 3) return false;
    h.version = ver == 3 ? 1 : ver == 2 ? 2 : 25;
    h.layer = 4 - lay;
    static const int rates[3][3] = { {44100, 48000, 32000}, {22050, 24000, 16000}, {11025, 12000, 8000} };
    h.sampleRate = rates[h.version == 1 ? 0 : h.version == 2 ? 1 : 2][sri];
    static const int br[2][3][15] = {
        { {0,32,64,96,128,160,192,224,256,288,320,352,384,416,448},
          {0,32,48,56,64,80,96,112,128,160,192,224,256,320,384},
          {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320} },
        { {0,32,48,56,64,80,96,112,128,144,160,176,192,224,256},
          {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160},
          {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160} } };
    h.bitrate = br[h.version == 1 ? 0 : 1][h.layer - 1][bri];
    h.channelMode = (p[3] >> 6) & 3;
    if (h.layer == 1) { h.samples = 384; h.frameBytes = (12 * h.bitrate * 1000 / h.sampleRate + pad) * 4; }
    else {
        h.samples = (h.layer == 3 && h.version != 1) ? 576 : 1152;
        h.frameBytes = h.samples / 8 * h.bitrate * 1000 / h.sampleRate + pad;
    }
    return h.frameBytes > 4;
}

bool ReadMp3(FileBytes& file, uint64_t audioStart, uint64_t audioEnd, AudioFileInfo& info) {
    // The first frame: within 64 KB of the tag, and confirmed by the frame
    // after it (a stray 0xFFE in junk is no frame).
    const Bytes buf = file.Read(audioStart, 65536);
    MpegHeader h;
    size_t at = 0;
    bool found = false;
    for (; at + 4 <= buf.size(); ++at) {
        if (!ParseMpegHeader(buf.data() + at, h)) continue;
        MpegHeader next;
        const size_t n = at + size_t(h.frameBytes);
        if (n + 4 <= buf.size() && !ParseMpegHeader(buf.data() + n, next)) continue;
        found = true;
        break;
    }
    if (!found) return false;
    const uint64_t first = audioStart + at;
    info.format = "MP3";
    info.codec = std::string("MPEG-") + (h.version == 1 ? "1" : h.version == 2 ? "2" : "2.5") +
                 " Layer " + (h.layer == 1 ? "I" : h.layer == 2 ? "II" : "III");
    info.sampleRate = h.sampleRate;
    info.channels = h.channelMode == 3 ? 1 : 2;
    static const char* modes[] = { "Stereo", "Joint stereo", "Dual channel", "Mono" };
    info.channelMode = modes[h.channelMode];

    // Xing / Info (LAME and most encoders) after the side information, or
    // VBRI (Fraunhofer) 32 bytes in: the frame count, so the length of a VBR file.
    const Bytes f = file.Read(first, std::min<uint64_t>(uint64_t(h.frameBytes) + 4, 2048));
    const size_t side = h.version == 1 ? (h.channelMode == 3 ? 17 : 32) : (h.channelMode == 3 ? 9 : 17);
    uint64_t frames = 0, bytes = 0;
    int delay = 0, padding = 0;   // the encoder's silence at either end (LAME tag)
    const size_t x = 4 + side;
    if (f.size() >= x + 8 && (std::memcmp(f.data() + x, "Xing", 4) == 0 || std::memcmp(f.data() + x, "Info", 4) == 0)) {
        info.variableBitRate = std::memcmp(f.data() + x, "Xing", 4) == 0;
        const uint32_t xf = U32BE(f.data() + x + 4);
        size_t p = x + 8;
        if ((xf & 1) && p + 4 <= f.size()) { frames = U32BE(f.data() + p); p += 4; }
        if ((xf & 2) && p + 4 <= f.size()) { bytes = U32BE(f.data() + p); p += 4; }
        if (xf & 4) p += 100;
        if (xf & 8) p += 4;
        // The LAME tag: "LAME3.100" and its kin, nine characters.
        if (p + 9 <= f.size()) {
            std::string tag(reinterpret_cast<const char*>(f.data() + p), 9);
            if (tag.rfind("LAME", 0) == 0 || tag.rfind("Lavc", 0) == 0 || tag.rfind("Lavf", 0) == 0) {
                while (!tag.empty() && !std::isprint(static_cast<unsigned char>(tag.back()))) tag.pop_back();
                tag = Trim(tag);
                if (tag.rfind("LAME", 0) == 0 && tag.size() > 4 && std::isdigit(static_cast<unsigned char>(tag[4])))
                    tag = "LAME " + tag.substr(4);
                if (info.encoder.empty()) info.encoder = tag;
                if (p + 24 <= f.size()) {
                    const uint8_t* g = f.data() + p + 21;
                    delay = (g[0] << 4) | (g[1] >> 4);
                    padding = ((g[1] & 15) << 8) | g[2];
                }
            }
        }
    } else if (f.size() >= 36 + 18 && std::memcmp(f.data() + 36, "VBRI", 4) == 0) {
        info.variableBitRate = true;
        bytes = U32BE(f.data() + 36 + 10);
        frames = U32BE(f.data() + 36 + 14);
    }
    const uint64_t audioBytes = audioEnd > first ? audioEnd - first : 0;
    if (frames > 0) {
        double samples = double(frames) * h.samples;
        if (delay + padding < samples) samples -= delay + padding;
        info.duration = samples / h.sampleRate;
        info.bitRate = int64_t(double(bytes ? bytes : audioBytes) * 8.0 / info.duration);
    } else {
        info.bitRate = int64_t(h.bitrate) * 1000;
        if (info.duration <= 0) info.duration = double(audioBytes) * 8.0 / double(info.bitRate);
    }
    return true;
}

// ===== AAC (ADTS) =====

bool ReadAdts(FileBytes& file, uint64_t start, uint64_t end, AudioFileInfo& info) {
    static const int rates[] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
    uint64_t pos = start;
    uint64_t frames = 0;
    for (; frames < 400000 && pos + 7 <= end; ++frames) {
        const Bytes h = file.Read(pos, 7);
        if (h.size() < 7 || h[0] != 0xFF || (h[1] & 0xF6) != 0xF0) break;
        const uint32_t len = (uint32_t(h[3] & 3) << 11) | (uint32_t(h[4]) << 3) | (h[5] >> 5);
        if (len < 7) break;
        if (frames == 0) {
            const int profile = (h[2] >> 6) & 3, sri = (h[2] >> 2) & 15;
            const int ch = ((h[2] & 1) << 2) | (h[3] >> 6);
            if (sri >= 13) return false;
            static const char* names[] = { "AAC Main", "AAC LC", "AAC SSR", "AAC LTP" };
            info.codec = names[profile];
            info.sampleRate = rates[sri];
            info.channels = ch == 7 ? 8 : ch;
        }
        pos += len;
    }
    if (frames < 2) return false;
    info.format = "AAC (ADTS)";
    // 1024 samples a frame; a file longer than the frames counted is
    // judged by the share of it they cover.
    info.duration = double(frames) * 1024.0 / info.sampleRate;
    if (frames == 400000 && pos < end) info.duration *= double(end - start) / double(pos - start);
    if (info.duration > 0) info.bitRate = int64_t(double(end - start) * 8.0 / info.duration);
    return true;
}

// ===== FLAC =====

void ParseStreamInfo(const uint8_t* s, AudioFileInfo& info) {
    info.sampleRate = int((uint32_t(s[10]) << 12) | (uint32_t(s[11]) << 4) | (s[12] >> 4));
    info.channels = ((s[12] >> 1) & 7) + 1;
    info.bitsPerSample = (((s[12] & 1) << 4) | (s[13] >> 4)) + 1;
    const uint64_t total = (uint64_t(s[13] & 15) << 32) | U32BE(s + 14);
    if (info.sampleRate > 0 && total > 0) info.duration = double(total) / info.sampleRate;
}

bool ReadFlac(FileBytes& file, uint64_t start, TagSet& tags, AudioFileInfo& info) {
    if (file.Read(start, 4) != Bytes{ 'f', 'L', 'a', 'C' }) return false;
    info.format = info.codec = "FLAC";
    uint64_t pos = start + 4;
    for (int blocks = 0; blocks < 256; ++blocks) {
        const Bytes h = file.Read(pos, 4);
        if (h.size() < 4) break;
        const bool last = h[0] & 0x80;
        const int type = h[0] & 0x7F;
        const uint32_t len = (uint32_t(h[1]) << 16) | (uint32_t(h[2]) << 8) | h[3];
        pos += 4;
        if (type == 0 && len >= 34) {
            const Bytes s = file.Read(pos, 34);
            if (s.size() == 34) ParseStreamInfo(s.data(), info);
        } else if (type == 4 || type == 6) {
            const Bytes b = file.Read(pos, std::min<uint64_t>(len, kMaxTagBytes));
            if (type == 4) ParseVorbisComments(b.data(), b.size(), tags, info);
            else ParseFlacPicture(b.data(), b.size(), info);
        }
        pos += len;
        if (last) break;
    }
    if (info.duration > 0) {
        info.bitRate = int64_t(double(file.Size() - start) * 8.0 / info.duration);
    }
    if (!tags.items.empty() || !info.coverArtType.empty()) info.tagFormat = "Vorbis comments";
    return info.sampleRate > 0;
}

// ===== OGG =====

struct OggPage {
    uint64_t offset = 0;
    uint8_t type = 0;
    int64_t granule = 0;
    uint32_t serial = 0;
    Bytes body;
    std::vector<uint8_t> lacing;
};

bool ReadOggPage(FileBytes& file, uint64_t offset, OggPage& page) {
    const Bytes h = file.Read(offset, 27);
    if (h.size() < 27 || std::memcmp(h.data(), "OggS", 4) != 0) return false;
    page.offset = offset;
    page.type = h[5];
    page.granule = int64_t(U64LE(h.data() + 6));
    page.serial = U32LE(h.data() + 14);
    const Bytes seg = file.Read(offset + 27, h[26]);
    if (seg.size() < h[26]) return false;
    page.lacing.assign(seg.begin(), seg.end());
    uint64_t len = 0;
    for (uint8_t s : seg) len += s;
    page.body = file.Read(offset + 27 + h[26], len);
    return page.body.size() == len;
}

bool ReadOgg(FileBytes& file, TagSet& tags, AudioFileInfo& info) {
    // The first logical stream's first two packets: identification, comments.
    std::vector<Bytes> packets;
    Bytes current;
    uint64_t pos = 0;
    uint32_t serial = 0;
    bool haveSerial = false;
    uint64_t gathered = 0;
    while (packets.size() < 2 && gathered < kMaxTagBytes) {
        OggPage page;
        if (!ReadOggPage(file, pos, page)) break;
        pos += 27 + page.lacing.size() + page.body.size();
        if (!haveSerial) { serial = page.serial; haveSerial = true; }
        if (page.serial != serial) continue;
        size_t at = 0;
        for (uint8_t s : page.lacing) {
            current.insert(current.end(), page.body.begin() + long(at), page.body.begin() + long(at + s));
            at += s;
            gathered += s;
            if (s < 255) { packets.push_back(std::move(current)); current.clear(); if (packets.size() == 2) break; }
        }
    }
    if (packets.empty()) return false;
    const Bytes& id = packets[0];
    int preSkip = 0;
    int granuleRate = 0;
    if (id.size() >= 30 && std::memcmp(id.data(), "\x01vorbis", 7) == 0) {
        info.codec = "Vorbis";
        info.channels = id[11];
        info.sampleRate = int(U32LE(id.data() + 12));
        granuleRate = info.sampleRate;
        if (packets.size() > 1 && packets[1].size() > 7 && std::memcmp(packets[1].data(), "\x03vorbis", 7) == 0)
            ParseVorbisComments(packets[1].data() + 7, packets[1].size() - 7, tags, info);
    } else if (id.size() >= 19 && std::memcmp(id.data(), "OpusHead", 8) == 0) {
        info.codec = "Opus";
        info.channels = id[9];
        preSkip = U16LE(id.data() + 10);
        // Opus always runs at 48 kHz; the input rate is only what it was made from.
        info.sampleRate = 48000;
        granuleRate = 48000;
        if (packets.size() > 1 && packets[1].size() > 8 && std::memcmp(packets[1].data(), "OpusTags", 8) == 0)
            ParseVorbisComments(packets[1].data() + 8, packets[1].size() - 8, tags, info);
    } else if (id.size() >= 51 && std::memcmp(id.data(), "\x7F" "FLAC", 5) == 0 &&
               std::memcmp(id.data() + 9, "fLaC", 4) == 0) {
        info.codec = "FLAC";
        ParseStreamInfo(id.data() + 17, info);
        granuleRate = info.sampleRate;
        info.duration = 0;   // from the last page, as for the others
        if (packets.size() > 1 && packets[1].size() > 4 && (packets[1][0] & 0x7F) == 4)
            ParseVorbisComments(packets[1].data() + 4, packets[1].size() - 4, tags, info);
    } else {
        return false;
    }
    info.format = "Ogg";
    if (!tags.items.empty() || !info.coverArtType.empty()) info.tagFormat = "Vorbis comments";

    // The length: the last page of the stream holds the last granule.
    const uint64_t tail = std::min<uint64_t>(file.Size(), 256 * 1024);
    const Bytes end = file.Read(file.Size() - tail, tail);
    for (size_t i = end.size() >= 27 ? end.size() - 27 : 0; i-- > 0;) {
        if (std::memcmp(end.data() + i, "OggS", 4) != 0) continue;
        const int64_t granule = int64_t(U64LE(end.data() + i + 6));
        if (U32LE(end.data() + i + 14) != serial || granule <= 0) continue;
        if (granuleRate > 0) info.duration = double(granule - preSkip) / granuleRate;
        break;
    }
    if (info.duration > 0) info.bitRate = int64_t(double(file.Size()) * 8.0 / info.duration);
    return info.channels > 0;
}

// ===== WAVE =====

std::string WaveCodec(uint16_t tag) {
    switch (tag) {
        case 0x0001: return "PCM";
        case 0x0002: return "Microsoft ADPCM";
        case 0x0003: return "IEEE float";
        case 0x0006: return "A-law";
        case 0x0007: return "mu-law";
        case 0x0011: return "IMA ADPCM";
        case 0x0031: return "GSM 6.10";
        case 0x0050: return "MPEG audio";
        case 0x0055: return "MP3";
        case 0x00FF: return "AAC";
        default: return "format 0x" + [&] { char b[8]; std::snprintf(b, sizeof(b), "%04X", tag); return std::string(b); }();
    }
}

const char* RiffInfoLabel(const std::string& id) {
    static const std::map<std::string, const char*> names = {
        {"INAM", "Title"}, {"IART", "Artist"}, {"IPRD", "Album"}, {"ICRD", "Date"},
        {"IGNR", "Genre"}, {"ICMT", "Comment"}, {"ICOP", "Copyright"}, {"ITRK", "Track"},
        {"IPRT", "Track"}, {"IENG", "Engineer"}, {"ISBJ", "Subject"}, {"ITCH", "Encoded by"},
        {"IKEY", "Keywords"}, {"ILNG", "Language"}, {"ICMS", "Commissioned by"}, {"IMUS", "Composer"},
        {"IWRI", "Lyricist"}, {"IPUB", "Publisher"},
    };
    const auto it = names.find(id);
    return it == names.end() ? nullptr : it->second;
}

bool ReadWave(FileBytes& file, TagSet& tags, AudioFileInfo& info, std::string& id3Version) {
    const Bytes h = file.Read(0, 12);
    if (h.size() < 12) return false;
    const bool rf64 = std::memcmp(h.data(), "RF64", 4) == 0 || std::memcmp(h.data(), "BW64", 4) == 0;
    if ((std::memcmp(h.data(), "RIFF", 4) != 0 && !rf64) || std::memcmp(h.data() + 8, "WAVE", 4) != 0)
        return false;
    info.format = "WAVE";
    uint64_t pos = 12, dataBytes = 0, ds64Data = 0;
    uint32_t byteRate = 0;
    bool riffInfo = false;
    for (int chunks = 0; chunks < 4096 && pos + 8 <= file.Size(); ++chunks) {
        const Bytes c = file.Read(pos, 8);
        const std::string id(reinterpret_cast<const char*>(c.data()), 4);
        const uint64_t len = U32LE(c.data() + 4);
        const uint64_t body = pos + 8;
        if (id == "ds64" && len >= 16) {
            const Bytes d = file.Read(body, 16);
            if (d.size() == 16) ds64Data = U64LE(d.data() + 8);
        } else if (id == "fmt " && len >= 16) {
            const Bytes f = file.Read(body, std::min<uint64_t>(len, 40));
            if (f.size() < 16) break;   // the file ends inside it
            uint16_t tag = U16LE(f.data());
            info.channels = U16LE(f.data() + 2);
            info.sampleRate = int(U32LE(f.data() + 4));
            byteRate = U32LE(f.data() + 8);
            info.bitsPerSample = U16LE(f.data() + 14);
            if (tag == 0xFFFE && f.size() >= 26) tag = U16LE(f.data() + 24);   // extensible: the sub-format
            info.codec = WaveCodec(tag);
            if (tag != 0x0001 && tag != 0x0003 && tag != 0x0006 && tag != 0x0007) info.bitsPerSample = 0;
        } else if (id == "data") {
            dataBytes = (rf64 && len == 0xFFFFFFFFull) ? ds64Data : len;
        } else if (id == "LIST" && len >= 4) {
            const Bytes l = file.Read(body, std::min<uint64_t>(len, kMaxTagBytes));
            if (l.size() >= 4 && std::memcmp(l.data(), "INFO", 4) == 0) {
                size_t p = 4;
                while (p + 8 <= l.size()) {
                    const std::string sub(reinterpret_cast<const char*>(l.data() + p), 4);
                    const uint32_t sl = U32LE(l.data() + p + 4);
                    p += 8;
                    if (sl > l.size() - p) break;
                    size_t n = sl;
                    while (n > 0 && l[p + n - 1] == 0) --n;
                    const std::string text = Utf8OrLatin1(l.data() + p, n);
                    if (sub == "ISFT") info.encoder = Trim(text);
                    else if (const char* label = RiffInfoLabel(sub)) { tags.Add(label, text); riffInfo = true; }
                    p += sl + (sl & 1);
                }
            }
        } else if (id == "id3 " || id == "ID3 ") {
            ReadId3v2(file, body, tags, info, id3Version);
        }
        if (id == "data" && rf64 && len == 0xFFFFFFFFull) pos = body + ds64Data + (ds64Data & 1);
        else pos = body + len + (len & 1);
    }
    if (byteRate > 0 && dataBytes > 0) info.duration = double(dataBytes) / byteRate;
    if (byteRate > 0) info.bitRate = int64_t(byteRate) * 8;
    std::string fmt;
    if (riffInfo) fmt = "RIFF INFO";
    if (!id3Version.empty()) fmt += (fmt.empty() ? "" : " + ") + id3Version;
    info.tagFormat = fmt;
    return info.sampleRate > 0;
}

// ===== AIFF =====

double Extended80(const uint8_t* p) {
    const int exponent = ((p[0] & 0x7F) << 8) | p[1];
    const uint64_t mantissa = U64BE(p + 2);
    if (exponent == 0 && mantissa == 0) return 0;
    return std::ldexp(double(mantissa), exponent - 16383 - 63);
}

bool ReadAiff(FileBytes& file, TagSet& tags, AudioFileInfo& info, std::string& id3Version) {
    const Bytes h = file.Read(0, 12);
    if (h.size() < 12 || std::memcmp(h.data(), "FORM", 4) != 0) return false;
    const bool aifc = std::memcmp(h.data() + 8, "AIFC", 4) == 0;
    if (!aifc && std::memcmp(h.data() + 8, "AIFF", 4) != 0) return false;
    info.format = aifc ? "AIFF-C" : "AIFF";
    info.codec = "PCM";
    uint64_t pos = 12;
    uint32_t frames = 0;
    bool textChunks = false;
    for (int chunks = 0; chunks < 4096 && pos + 8 <= file.Size(); ++chunks) {
        const Bytes c = file.Read(pos, 8);
        const std::string id(reinterpret_cast<const char*>(c.data()), 4);
        const uint64_t len = U32BE(c.data() + 4);
        const uint64_t body = pos + 8;
        if (id == "COMM" && len >= 18) {
            const Bytes m = file.Read(body, std::min<uint64_t>(len, 64));
            if (m.size() < 18) break;
            info.channels = U16BE(m.data());
            frames = U32BE(m.data() + 2);
            info.bitsPerSample = U16BE(m.data() + 6);
            info.sampleRate = int(Extended80(m.data() + 8) + 0.5);
            if (aifc && m.size() >= 22) {
                const std::string comp(reinterpret_cast<const char*>(m.data() + 18), 4);
                if (comp == "sowt") info.codec = "PCM (little-endian)";
                else if (comp == "fl32" || comp == "FL32") info.codec = "32-bit float";
                else if (comp == "fl64" || comp == "FL64") info.codec = "64-bit float";
                else if (comp == "ulaw" || comp == "ULAW") info.codec = "mu-law";
                else if (comp == "alaw" || comp == "ALAW") info.codec = "A-law";
                else if (comp != "NONE") info.codec = comp;
            }
        } else if (id == "NAME" || id == "AUTH" || id == "(c) " || id == "ANNO") {
            const Bytes t = file.Read(body, std::min<uint64_t>(len, 65536));
            const std::string text = Utf8OrLatin1(t.data(), t.size());
            tags.Add(id == "NAME" ? "Title" : id == "AUTH" ? "Artist" : id == "(c) " ? "Copyright" : "Comment", text);
            textChunks = true;
        } else if (id == "ID3 " || id == "id3 ") {
            ReadId3v2(file, body, tags, info, id3Version);
        }
        pos = body + len + (len & 1);
    }
    if (info.sampleRate > 0 && frames > 0) info.duration = double(frames) / info.sampleRate;
    if (info.duration > 0) info.bitRate = int64_t(double(file.Size()) * 8.0 / info.duration);
    std::string fmt = textChunks ? "AIFF text" : "";
    if (!id3Version.empty()) fmt += (fmt.empty() ? "" : " + ") + id3Version;
    info.tagFormat = fmt;
    return info.sampleRate > 0;
}

// ===== MPEG-4 (the iTunes item list) =====

const char* ItunesLabel(const std::string& key) {
    static const std::map<std::string, const char*> names = {
        {"\xA9nam", "Title"}, {"\xA9" "ART", "Artist"}, {"\xA9" "alb", "Album"}, {"aART", "Album artist"},
        {"\xA9" "day", "Date"}, {"\xA9" "gen", "Genre"}, {"\xA9wrt", "Composer"}, {"\xA9" "cmt", "Comment"},
        {"\xA9lyr", "Lyrics"}, {"cprt", "Copyright"}, {"\xA9grp", "Grouping"}, {"desc", "Description"},
        {"\xA9pub", "Publisher"}, {"\xA9" "con", "Conductor"}, {"\xA9st3", "Subtitle"},
    };
    const auto it = names.find(key);
    return it == names.end() ? nullptr : it->second;
}

void ReadIlst(const uint8_t* p, size_t n, TagSet& tags, AudioFileInfo& info) {
    size_t pos = 0;
    while (pos + 8 <= n) {
        const uint32_t size = U32BE(p + pos);
        if (size < 8 || size > n - pos) break;
        const std::string key(reinterpret_cast<const char*>(p + pos + 4), 4);
        const uint8_t* item = p + pos + 8;
        const size_t itemLen = size - 8;
        pos += size;
        // The item's children: "data" (and for "----", "mean" and "name").
        std::string name;
        for (size_t q = 0; q + 8 <= itemLen;) {
            const uint32_t cs = U32BE(item + q);
            if (cs < 8 || cs > itemLen - q) break;
            const std::string ct(reinterpret_cast<const char*>(item + q + 4), 4);
            const uint8_t* d = item + q + 8;
            const size_t dn = cs - 8;
            q += cs;
            if (ct == "name" && dn > 4) { name = std::string(reinterpret_cast<const char*>(d + 4), dn - 4); continue; }
            if (ct != "data" || dn < 8) continue;
            const uint32_t type = U32BE(d) & 0xFFFFFF;
            const uint8_t* v = d + 8;
            const size_t vn = dn - 8;
            if (key == "covr") {
                if (info.coverArtType.empty()) {
                    info.coverArtType = ImageTypeOf(type == 14 ? "image/png" : type == 13 ? "image/jpeg" : "", v, vn);
                    info.coverArtBytes = vn;
                }
                continue;
            }
            if (key == "trkn" || key == "disk") {
                if (vn < 6) continue;
                const int num = U16BE(v + 2), total = U16BE(v + 4);
                if (num <= 0) continue;
                tags.Add(key == "trkn" ? "Track" : "Disc", std::to_string(num));
                if (total > 0) (key == "trkn" ? tags.trackTotal : tags.discTotal) = std::to_string(total);
                continue;
            }
            if (key == "gnre" && vn >= 2) { tags.Add("Genre", Id3GenreName(U16BE(v) - 1)); continue; }
            if (key == "tmpo" && vn >= 2) { if (U16BE(v)) tags.Add("BPM", std::to_string(U16BE(v))); continue; }
            if (type != 1) continue;   // UTF-8 text only
            const std::string text(reinterpret_cast<const char*>(v), vn);
            if (key == "\xA9too") { info.encoder = Trim(text); continue; }
            if (key == "----") {
                if (!name.empty() && name.rfind("iTun", 0) != 0) tags.Add(name, text);
                continue;
            }
            if (const char* label = ItunesLabel(key)) {
                tags.Add(label, std::strcmp(label, "Genre") == 0 ? GenreText(text) : text);
            }
        }
    }
}

// moov / udta / meta / ilst: walked by hand, since the video reader does not
// keep tags.
bool FindMp4Box(FileBytes& file, uint64_t start, uint64_t end, const char* type, uint64_t& bodyStart, uint64_t& bodyEnd) {
    for (uint64_t pos = start; pos + 8 <= end;) {
        const Bytes h = file.Read(pos, 16);
        if (h.size() < 8) return false;
        uint64_t size = U32BE(h.data());
        uint64_t head = 8;
        if (size == 1 && h.size() >= 16) { size = U64BE(h.data() + 8); head = 16; }
        else if (size == 0) size = end - pos;
        if (size < head || pos + size > end) return false;
        if (std::memcmp(h.data() + 4, type, 4) == 0) { bodyStart = pos + head; bodyEnd = pos + size; return true; }
        pos += size;
    }
    return false;
}

void ReadMp4Tags(FileBytes& file, TagSet& tags, AudioFileInfo& info) {
    uint64_t moovS, moovE, udtaS, udtaE, metaS, metaE, ilstS, ilstE;
    if (!FindMp4Box(file, 0, file.Size(), "moov", moovS, moovE)) return;
    if (!FindMp4Box(file, moovS, moovE, "udta", udtaS, udtaE)) return;
    if (!FindMp4Box(file, udtaS, udtaE, "meta", metaS, metaE)) return;
    // ISO's meta is a full box (4 bytes of version and flags); QuickTime's is not.
    const Bytes peek = file.Read(metaS, 12);
    if (peek.size() == 12 && std::memcmp(peek.data() + 4, "hdlr", 4) != 0) metaS += 4;
    if (!FindMp4Box(file, metaS, metaE, "ilst", ilstS, ilstE)) return;
    const Bytes ilst = file.Read(ilstS, std::min<uint64_t>(ilstE - ilstS, kMaxTagBytes));
    ReadIlst(ilst.data(), ilst.size(), tags, info);
    if (!tags.items.empty() || !info.coverArtType.empty()) info.tagFormat = "iTunes";
}

// ===== MATROSKA (the Tags element) =====
// The container reader keeps only the title; the tags are SimpleTag pairs
// (TagName / TagString) under Segment / Tags / Tag, found through the
// SeekHead or by walking the segment's top-level elements.

bool EbmlVarInt(FileBytes& file, uint64_t pos, uint64_t& value, int& length, bool keepMarker) {
    const Bytes b = file.Read(pos, 8);
    if (b.empty() || b[0] == 0) return false;
    length = 1;
    while (length <= 8 && !(b[0] & (0x80 >> (length - 1)))) ++length;
    if (length > 8 || b.size() < size_t(length)) return false;
    value = keepMarker ? b[0] : (b[0] & (0xFF >> length));
    for (int i = 1; i < length; ++i) value = (value << 8) | b[size_t(i)];
    return true;
}

struct EbmlElement { uint64_t id = 0, size = 0, body = 0; bool unknownSize = false; };

bool ReadEbmlElement(FileBytes& file, uint64_t pos, EbmlElement& e) {
    int idLen = 0, sizeLen = 0;
    if (!EbmlVarInt(file, pos, e.id, idLen, true)) return false;
    if (!EbmlVarInt(file, pos + uint64_t(idLen), e.size, sizeLen, false)) return false;
    e.unknownSize = e.size == ((1ull << (7 * sizeLen)) - 1);
    e.body = pos + uint64_t(idLen) + uint64_t(sizeLen);
    return true;
}

void ReadMkvTagsAt(FileBytes& file, uint64_t pos, TagSet& tags, AudioFileInfo& info) {
    EbmlElement t;
    if (!ReadEbmlElement(file, pos, t) || t.id != 0x1254C367 || t.unknownSize) return;
    const Bytes body = file.Read(t.body, std::min<uint64_t>(t.size, kMaxTagBytes));
    // A small in-memory walk: Tag (0x7373) > SimpleTag (0x67C8) > TagName
    // (0x45A3) / TagString (0x4487). Targets (0x63C0) are skipped: a track's
    // own statistics (DURATION, BPS ...) are bookkeeping, not tags.
    auto varint = [&](size_t at, uint64_t& v, int& len, bool marker) {
        if (at >= body.size() || body[at] == 0) return false;
        len = 1;
        while (len <= 8 && !(body[at] & (0x80 >> (len - 1)))) ++len;
        if (len > 8 || at + size_t(len) > body.size()) return false;
        v = marker ? body[at] : (body[at] & (0xFF >> len));
        for (int i = 1; i < len; ++i) v = (v << 8) | body[at + size_t(i)];
        return true;
    };
    std::function<void(size_t, size_t, int)> walk = [&](size_t from, size_t to, int depth) {
        std::string name, value;
        bool trackLevel = false;
        for (size_t at = from; at < to;) {
            uint64_t id = 0, size = 0;
            int il = 0, sl = 0;
            if (!varint(at, id, il, true) || !varint(at + size_t(il), size, sl, false)) return;
            const size_t b = at + size_t(il) + size_t(sl);
            if (size > to - b) return;
            const size_t e = b + size_t(size);
            if (id == 0x7373 && depth == 0) walk(b, e, 1);
            else if (id == 0x63C0 && depth == 1) {
                // TagTrackUID (0x63C5) in the targets: this Tag is one track's.
                for (size_t q = b; q < e;) {
                    uint64_t tid = 0, ts = 0; int a1 = 0, a2 = 0;
                    if (!varint(q, tid, a1, true) || !varint(q + size_t(a1), ts, a2, false)) break;
                    if (tid == 0x63C5) trackLevel = true;
                    q += size_t(a1) + size_t(a2) + size_t(ts);
                }
            }
            else if (id == 0x67C8 && depth == 1 && !trackLevel) walk(b, e, 2);
            else if (id == 0x45A3 && depth == 2) name.assign(reinterpret_cast<const char*>(body.data() + b), size_t(size));
            else if (id == 0x4487 && depth == 2) value.assign(reinterpret_cast<const char*>(body.data() + b), size_t(size));
            at = e;
        }
        if (depth != 2 || name.empty() || value.empty()) return;
        std::string upper = name;
        for (auto& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
        if (upper == "ENCODER") { info.encoder = Trim(value); return; }
        if (upper == "PART_NUMBER" || upper == "TRACK") { tags.Add("Track", value); return; }
        if (upper == "TOTAL_PARTS") { tags.trackTotal = Trim(value); return; }
        if (upper == "DATE_RELEASED" || upper == "DATE_RECORDED") { tags.Add("Date", value); return; }
        if (upper == "GENRE") { tags.Add("Genre", GenreText(value)); return; }
        if (const char* label = VorbisLabel(upper)) tags.Add(label, value);
        else tags.Add(Readable(upper), value);
    };
    walk(0, body.size(), 0);
}

void ReadMkvTags(FileBytes& file, TagSet& tags, AudioFileInfo& info) {
    EbmlElement head, seg;
    if (!ReadEbmlElement(file, 0, head) || head.id != 0x1A45DFA3) return;
    if (!ReadEbmlElement(file, head.body + head.size, seg) || seg.id != 0x18538067) return;
    const uint64_t segEnd = seg.unknownSize ? file.Size() : std::min(file.Size(), seg.body + seg.size);
    for (uint64_t pos = seg.body; pos < segEnd;) {
        EbmlElement e;
        if (!ReadEbmlElement(file, pos, e)) return;
        if (e.id == 0x1254C367) { ReadMkvTagsAt(file, pos, tags, info); return; }
        if (e.id == 0x114D9B74 && !e.unknownSize) {   // SeekHead: where Tags is
            const Bytes sh = file.Read(e.body, std::min<uint64_t>(e.size, 65536));
            for (size_t i = 0; i + 4 < sh.size(); ++i) {
                // Seek > SeekID 0x53AB (4 bytes: the Tags id) ... SeekPosition 0x53AC
                if (!(sh[i] == 0x53 && sh[i + 1] == 0xAB && sh[i + 2] == 0x84 && i + 7 <= sh.size() &&
                      U32BE(sh.data() + i + 3) == 0x1254C367)) continue;
                for (size_t j = i + 7; j + 3 < sh.size() && j < i + 32; ++j) {
                    if (sh[j] != 0x53 || sh[j + 1] != 0xAC) continue;
                    const int len = sh[j + 2] & 0x7F;
                    if (len < 1 || len > 8 || j + 3 + size_t(len) > sh.size()) break;
                    uint64_t off = 0;
                    for (int k = 0; k < len; ++k) off = (off << 8) | sh[j + 3 + size_t(k)];
                    ReadMkvTagsAt(file, seg.body + off, tags, info);
                    if (!tags.items.empty()) return;
                    break;
                }
            }
        }
        if (e.unknownSize) return;   // a live stream's cluster: nothing more to walk
        pos = e.body + e.size;
    }
}

// ===== ASF (WMA) =====

bool GuidIs(const uint8_t* p, const char* text) {
    // "75B22630-668E-11CF-A6D9-00AA0062CE6C": the first three fields little-endian.
    auto hex = [&](size_t at) {
        auto v = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
        return uint8_t(v(text[at]) * 16 + v(text[at + 1]));
    };
    static const size_t at[16] = { 6, 4, 2, 0, 11, 9, 16, 14, 19, 21, 24, 26, 28, 30, 32, 34 };
    for (int i = 0; i < 16; ++i) if (p[i] != hex(at[i])) return false;
    return true;
}

std::string AsfString(const uint8_t* p, size_t n) {
    return Trim(Utf16ToUtf8(p, n, false));
}

bool ReadAsf(FileBytes& file, TagSet& tags, AudioFileInfo& info) {
    const Bytes h = file.Read(0, 30);
    if (h.size() < 30 || !GuidIs(h.data(), "75B22630-668E-11CF-A6D9-00AA0062CE6C")) return false;
    const uint64_t headerSize = U64LE(h.data() + 16);
    const uint32_t count = U32LE(h.data() + 24);
    const Bytes all = file.Read(30, std::min<uint64_t>(headerSize > 30 ? headerSize - 30 : 0, kMaxTagBytes));
    info.format = "ASF";
    size_t pos = 0;
    for (uint32_t i = 0; i < count && pos + 24 <= all.size(); ++i) {
        const uint8_t* o = all.data() + pos;
        const uint64_t size = U64LE(o + 16);
        if (size < 24 || size > all.size() - pos) break;
        const uint8_t* b = o + 24;
        const size_t bn = size_t(size) - 24;
        pos += size_t(size);
        if (GuidIs(o, "8CABDCA1-A947-11CF-8EE4-00C00C205365") && bn >= 80) {   // file properties
            const uint64_t play = U64LE(b + 40);      // 100 ns
            const uint64_t preroll = U64LE(b + 56);   // ms
            const double d = double(play) / 1e7 - double(preroll) / 1000.0;
            if (d > 0) info.duration = d;
        } else if (GuidIs(o, "B7DC0791-A9B7-11CF-8EE6-00C00C205365") && bn >= 54 + 16 &&
                   GuidIs(b, "F8699E40-5B4D-11CF-A8FD-00805F5C442B") && info.sampleRate == 0) {   // audio stream
            const uint8_t* w = b + 54;   // WAVEFORMATEX
            const uint16_t tag = U16LE(w);
            info.channels = U16LE(w + 2);
            info.sampleRate = int(U32LE(w + 4));
            info.bitRate = int64_t(U32LE(w + 8)) * 8;
            switch (tag) {
                case 0x0160: info.codec = "WMA 1"; break;
                case 0x0161: info.codec = "WMA 2"; break;
                case 0x0162: info.codec = "WMA Pro"; break;
                case 0x0163: info.codec = "WMA Lossless"; info.bitsPerSample = U16LE(w + 14); break;
                case 0x000A: info.codec = "WMA Voice"; break;
                default: info.codec = WaveCodec(tag); break;
            }
        } else if (GuidIs(o, "75B22633-668E-11CF-A6D9-00AA0062CE6C") && bn >= 10) {   // content description
            const uint16_t lens[5] = { U16LE(b), U16LE(b + 2), U16LE(b + 4), U16LE(b + 6), U16LE(b + 8) };
            static const char* labels[5] = { "Title", "Artist", "Copyright", "Comment", "Rating" };
            size_t p = 10;
            for (int k = 0; k < 5 && p + lens[k] <= bn; ++k) {
                tags.Add(labels[k], AsfString(b + p, lens[k]));
                p += lens[k];
            }
        } else if (GuidIs(o, "D2D0A440-E307-11D2-97F0-00A0C95EA850") && bn >= 2) {   // extended content description
            static const std::map<std::string, const char*> names = {
                {"WM/AlbumTitle", "Album"}, {"WM/AlbumArtist", "Album artist"}, {"WM/Year", "Date"},
                {"WM/Genre", "Genre"}, {"WM/Composer", "Composer"}, {"WM/TrackNumber", "Track"},
                {"WM/Track", "Track"}, {"WM/PartOfSet", "Disc"}, {"WM/Publisher", "Publisher"},
                {"WM/Lyrics", "Lyrics"}, {"WM/Conductor", "Conductor"}, {"WM/Writer", "Lyricist"},
                {"WM/BeatsPerMinute", "BPM"}, {"WM/InitialKey", "Key"}, {"WM/ISRC", "ISRC"},
                {"WM/EncodedBy", "Encoded by"}, {"WM/Language", "Language"}, {"WM/SubTitle", "Subtitle"},
            };
            const uint16_t n = U16LE(b);
            size_t p = 2;
            for (uint16_t k = 0; k < n && p + 2 <= bn; ++k) {
                const uint16_t nl = U16LE(b + p); p += 2;
                if (p + nl + 4 > bn) break;
                const std::string name = AsfString(b + p, nl); p += nl;
                const uint16_t vt = U16LE(b + p), vl = U16LE(b + p + 2); p += 4;
                if (p + vl > bn) break;
                const uint8_t* v = b + p;
                p += vl;
                std::string value;
                if (vt == 0) value = AsfString(v, vl);
                else if (vt == 3 && vl >= 4) value = std::to_string(U32LE(v));
                else if (vt == 4 && vl >= 8) value = std::to_string(U64LE(v));
                else if (vt == 5 && vl >= 2) value = std::to_string(U16LE(v));
                else if (vt == 1 && name == "WM/Picture" && vl > 5) {
                    // type, data length, MIME (UTF-16, NUL), description, data
                    const uint32_t dataLen = U32LE(v + 1);
                    size_t q = 5;
                    while (q + 1 < vl && (v[q] || v[q + 1])) q += 2;
                    const std::string mime = Utf16ToUtf8(v + 5, q - 5, false);
                    q += 2;
                    while (q + 1 < vl && (v[q] || v[q + 1])) q += 2;
                    q += 2;
                    if (info.coverArtType.empty() && q <= vl) {
                        info.coverArtType = ImageTypeOf(mime, v + q, vl - q);
                        info.coverArtBytes = dataLen;
                    }
                    continue;
                }
                if (value.empty()) continue;
                if (name == "WM/ToolName" || name == "WM/EncodingSettings") { info.encoder = value; continue; }
                const auto it = names.find(name);
                if (it != names.end()) tags.Add(it->second, std::strcmp(it->second, "Genre") == 0 ? GenreText(value) : value);
                // Other WM/ and technical attributes (IsVBR, MediaPrimaryClassID ...) are bookkeeping.
            }
        }
    }
    if (!tags.items.empty() || !info.coverArtType.empty()) info.tagFormat = "ASF";
    if (info.codec.empty()) return false;
    return true;
}

bool HasExtension(const std::string& path, std::initializer_list<const char*> exts) {
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string e = path.substr(dot + 1);
    for (auto& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
    for (const char* x : exts) if (e == x) return true;
    return false;
}

} // namespace

std::string AudioFileInfo::Tag(const std::string& label) const {
    for (const auto& [k, v] : tags) if (k == label) return v;
    return {};
}

std::string Id3GenreName(int index) {
    static const char* genres[] = {
        "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal",
        "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial",
        "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk",
        "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise",
        "Alternative Rock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic",
        "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream", "Southern Rock", "Comedy", "Cult", "Gangsta",
        "Top 40", "Christian Rap", "Pop/Funk", "Jungle", "Native American", "Cabaret", "New Wave", "Psychedelic", "Rave", "Showtunes",
        "Trailer", "Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll", "Hard Rock",
        "Folk", "Folk-Rock", "National Folk", "Swing", "Fast Fusion", "Bebop", "Latin", "Revival", "Celtic", "Bluegrass",
        "Avantgarde", "Gothic Rock", "Progressive Rock", "Psychedelic Rock", "Symphonic Rock", "Slow Rock", "Big Band", "Chorus", "Easy Listening", "Acoustic",
        "Humour", "Speech", "Chanson", "Opera", "Chamber Music", "Sonata", "Symphony", "Booty Bass", "Primus", "Porn Groove",
        "Satire", "Slow Jam", "Club", "Tango", "Samba", "Folklore", "Ballad", "Power Ballad", "Rhythmic Soul", "Freestyle",
        "Duet", "Punk Rock", "Drum Solo", "A Cappella", "Euro-House", "Dance Hall", "Goa", "Drum & Bass", "Club-House", "Hardcore Techno",
        "Terror", "Indie", "BritPop", "Negerpunk", "Polsk Punk", "Beat", "Christian Gangsta Rap", "Heavy Metal", "Black Metal", "Crossover",
        "Contemporary Christian", "Christian Rock", "Merengue", "Salsa", "Thrash Metal", "Anime", "Jpop", "Synthpop", "Abstract", "Art Rock",
        "Baroque", "Bhangra", "Big Beat", "Breakbeat", "Chillout", "Downtempo", "Dub", "EBM", "Eclectic", "Electro",
        "Electroclash", "Emo", "Experimental", "Garage", "Global", "IDM", "Illbient", "Industro-Goth", "Jam Band", "Krautrock",
        "Leftfield", "Lounge", "Math Rock", "New Romantic", "Nu-Breakz", "Post-Punk", "Post-Rock", "Psytrance", "Shoegaze", "Space Rock",
        "Trop Rock", "World Music", "Neoclassical", "Audiobook", "Audio Theatre", "Neue Deutsche Welle", "Podcast", "Indie Rock", "G-Funk", "Dubstep",
        "Garage Rock", "Psybient",
    };
    constexpr int count = int(sizeof(genres) / sizeof(genres[0]));
    return (index >= 0 && index < count) ? genres[index] : std::string();
}

bool ReadAudioFileInfo(const std::string& utf8Path, AudioFileInfo& out) {
    out = AudioFileInfo{};
    FileBytes file(utf8Path);
    if (!file.IsOpen() || file.Size() < 12) return false;
    TagSet tags;
    std::string id3Version;
    bool read = false;

    const Bytes head = file.Read(0, 16);
    auto is = [&](const char* magic, size_t at = 0) {
        return head.size() >= at + std::strlen(magic) && std::memcmp(head.data() + at, magic, std::strlen(magic)) == 0;
    };
    if (is("RIFF") || is("RF64") || is("BW64")) {
        read = ReadWave(file, tags, out, id3Version);
    } else if (is("FORM")) {
        read = ReadAiff(file, tags, out, id3Version);
    } else if (is("OggS")) {
        read = ReadOgg(file, tags, out);
    } else if (is("fLaC")) {
        read = ReadFlac(file, 0, tags, out);
    } else if (head.size() >= 16 && GuidIs(head.data(), "75B22630-668E-11CF-A6D9-00AA0062CE6C")) {
        read = ReadAsf(file, tags, out);
    } else if (is("ftyp", 4) || is("\x1A\x45\xDF\xA3")) {
        // MPEG-4 / Matroska: the container reader has the stream facts.
        VideoFileInfo vi;
        if (ReadVideoFileInfo(utf8Path, vi) && vi.hasAudio) {
            out.format = vi.container;
            out.codec = vi.audioCodec;
            out.duration = vi.duration;
            out.sampleRate = vi.sampleRate;
            out.channels = vi.channels;
            out.bitsPerSample = vi.bitsPerSample;
            out.bitRate = vi.audioBitRate > 0 ? vi.audioBitRate : vi.overallBitRate;
            out.encoder = vi.encoder;
            if (!vi.title.empty()) tags.Add("Title", vi.title);
            read = true;
        }
        if (is("ftyp", 4)) {
            ReadMp4Tags(file, tags, out);
            // Tags with no sound track the reader could follow: still an
            // MPEG-4 file, and what it says of itself.
            if (!read && (!tags.items.empty() || !out.coverArtType.empty())) {
                out.format = "MPEG-4";
                read = true;
            }
        } else {
            ReadMkvTags(file, tags, out);
            if (!tags.items.empty()) out.tagFormat = "Matroska";
        }
    } else {
        // MP3, AAC (ADTS) or a FLAC file behind an ID3 tag.
        const uint64_t tagLen = ReadId3v2(file, 0, tags, out, id3Version);
        uint64_t end = file.Size();
        TagSet v1;
        if (ReadId3v1(file, v1)) {
            end -= 128;
            for (const auto& [k, v] : v1.items) tags.AddIfMissing(k, v);
            id3Version += id3Version.empty() ? "ID3v1" : " + ID3v1";
        }
        const Bytes after = file.Read(tagLen, 4);
        if (after.size() == 4 && std::memcmp(after.data(), "fLaC", 4) == 0) {
            read = ReadFlac(file, tagLen, tags, out);
        } else if (after.size() >= 2 && after[0] == 0xFF && (after[1] & 0xF6) == 0xF0 &&
                   (HasExtension(utf8Path, { "aac", "adts" }) || !HasExtension(utf8Path, { "mp3", "mp2", "mp1" }))) {
            read = ReadAdts(file, tagLen, end, out);
        }
        if (!read) read = ReadMp3(file, tagLen, end, out);
        if (read && !id3Version.empty())
            out.tagFormat = out.tagFormat.empty() ? id3Version : out.tagFormat + " + " + id3Version;
    }
    if (!read) { out = AudioFileInfo{}; return false; }
    if (out.tagFormat.empty() && !id3Version.empty() && !tags.items.empty()) out.tagFormat = id3Version;
    out.tags = tags.Finish();
    if (out.tags.empty() && out.coverArtType.empty()) out.tagFormat.clear();
    return true;
}

} // namespace UltraCanvas
