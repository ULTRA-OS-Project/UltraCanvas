// UltraAI/adapters/_shared/src/ImageBytes.cpp
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module

#include "UltraAIImageBytes.h"

#include <cstring>

namespace UltraAI {

namespace {

const uint8_t kPngSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

bool StartsWith(const std::vector<uint8_t>& bytes, const void* prefix, size_t length) {
    return bytes.size() >= length && std::memcmp(bytes.data(), prefix, length) == 0;
}

uint32_t Big32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

void AppendBig32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

// The checksum of a PNG chunk (its type and data).
uint32_t Crc32(const uint8_t* data, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
    }
    return crc ^ 0xFFFFFFFFu;
}

std::string XmlAttribute(const std::string& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            default:
                if (static_cast<unsigned char>(c) >= 0x20) out += c;
        }
    }
    return out;
}

std::string XmpPacket(AIPictureOrigin origin, const std::string& madeWith) {
    const char* type = origin == AIPictureOrigin::Made ? "trainedAlgorithmicMedia"
                                                       : "compositeWithTrainedAlgorithmicMedia";
    return std::string("<?xpacket begin=\"\xEF\xBB\xBF\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>"
                       "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">"
                       "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">"
                       "<rdf:Description rdf:about=\"\""
                       " xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\""
                       " xmlns:Iptc4xmpExt=\"http://iptc.org/std/Iptc4xmpExt/2008-02-29/\""
                       " xmp:CreatorTool=\"") + XmlAttribute(madeWith) + "\""
                       " Iptc4xmpExt:DigitalSourceType=\"http://cv.iptc.org/newscodes/digitalsourcetype/" + type + "\"/>"
                       "</rdf:RDF></x:xmpmeta><?xpacket end=\"w\"?>";
}

// Where the segments of a JPEG that must come first end: after the start
// marker and a JFIF or Exif header.
size_t AfterJpegHeader(const std::vector<uint8_t>& bytes) {
    size_t at = 2;
    while (at + 4 <= bytes.size() && bytes[at] == 0xFF && (bytes[at + 1] == 0xE0 || bytes[at + 1] == 0xE1)) {
        const size_t length = (static_cast<size_t>(bytes[at + 2]) << 8) | bytes[at + 3];
        if (length < 2 || at + 2 + length > bytes.size()) return 0;
        at += 2 + length;
    }
    return at;
}

} // namespace

std::string ImageMimeOf(const std::vector<uint8_t>& bytes) {
    if (StartsWith(bytes, kPngSignature, sizeof(kPngSignature))) return "image/png";
    if (StartsWith(bytes, "\xFF\xD8\xFF", 3))                    return "image/jpeg";
    if (StartsWith(bytes, "RIFF", 4) && bytes.size() >= 12 && std::memcmp(bytes.data() + 8, "WEBP", 4) == 0) {
        return "image/webp";
    }
    if (StartsWith(bytes, "GIF8", 4)) return "image/gif";
    if (StartsWith(bytes, "BM", 2))   return "image/bmp";
    return {};
}

bool ImageSizeOf(const std::vector<uint8_t>& bytes, int32_t& outWidth, int32_t& outHeight) {
    const std::string mime = ImageMimeOf(bytes);
    uint32_t width = 0, height = 0;
    if (mime == "image/png") {
        if (bytes.size() < 24 || std::memcmp(bytes.data() + 12, "IHDR", 4) != 0) return false;
        width  = Big32(bytes.data() + 16);
        height = Big32(bytes.data() + 20);
    } else if (mime == "image/jpeg") {
        size_t at = 2;
        while (at + 4 <= bytes.size()) {
            if (bytes[at] != 0xFF) return false;
            const uint8_t marker = bytes[at + 1];
            if (marker == 0xFF) { ++at; continue; }         // fill bytes
            const size_t length = (static_cast<size_t>(bytes[at + 2]) << 8) | bytes[at + 3];
            // Start of frame: C0..CF but for the tables C4, C8 and CC.
            if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
                if (at + 9 > bytes.size()) return false;
                height = (static_cast<uint32_t>(bytes[at + 5]) << 8) | bytes[at + 6];
                width  = (static_cast<uint32_t>(bytes[at + 7]) << 8) | bytes[at + 8];
                break;
            }
            if (length < 2) return false;
            at += 2 + length;
        }
    }
    if (width == 0 || height == 0 || width > 0x7FFFFFFFu || height > 0x7FFFFFFFu) return false;
    outWidth  = static_cast<int32_t>(width);
    outHeight = static_cast<int32_t>(height);
    return true;
}

bool MarkAsMadeByAI(std::vector<uint8_t>& bytes, AIPictureOrigin origin, const std::string& madeWith) {
    const std::string mime = ImageMimeOf(bytes);
    const std::string xmp  = XmpPacket(origin, madeWith);
    if (mime == "image/png") {
        // An iTXt chunk of its own right after the header chunk: the keyword,
        // not compressed, no language, no translated keyword.
        const size_t afterHeader = 8 + 4 + 4 + 13 + 4;
        if (bytes.size() < afterHeader || Big32(bytes.data() + 8) != 13) return false;
        static const char kHead[] = "iTXtXML:com.adobe.xmp\0\0\0\0";        // and the literal's own final zero
        std::vector<uint8_t> chunk(kHead, kHead + sizeof(kHead));
        chunk.insert(chunk.end(), xmp.begin(), xmp.end());
        std::vector<uint8_t> whole;
        AppendBig32(whole, static_cast<uint32_t>(chunk.size() - 4));
        whole.insert(whole.end(), chunk.begin(), chunk.end());
        AppendBig32(whole, Crc32(chunk.data(), chunk.size()));
        bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(afterHeader), whole.begin(), whole.end());
        return true;
    }
    if (mime == "image/jpeg") {
        const size_t at = AfterJpegHeader(bytes);
        static const char kName[] = "http://ns.adobe.com/xap/1.0/";         // with its final zero
        const size_t length = 2 + sizeof(kName) + xmp.size();
        if (!at || length > 0xFFFF) return false;
        std::vector<uint8_t> segment = {0xFF, 0xE1, static_cast<uint8_t>(length >> 8), static_cast<uint8_t>(length)};
        segment.insert(segment.end(), kName, kName + sizeof(kName));
        segment.insert(segment.end(), xmp.begin(), xmp.end());
        bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(at), segment.begin(), segment.end());
        return true;
    }
    return false;
}

} // namespace UltraAI
