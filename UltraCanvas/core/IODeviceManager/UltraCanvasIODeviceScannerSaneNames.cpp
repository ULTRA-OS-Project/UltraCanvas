// core/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
// What SANE's free-form names mean. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "IODeviceManager/UltraCanvasIODeviceScannerSaneNames.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <sstream>

namespace UltraCanvas {

namespace {

std::string Lower(const std::string& text) {
    std::string folded = text;
    std::transform(folded.begin(), folded.end(), folded.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return folded;
}

bool Contains(const std::string& text, const char* part) {
    return text.find(part) != std::string::npos;
}

bool ContainsAny(const std::string& text, std::initializer_list<const char*> parts) {
    return std::any_of(parts.begin(), parts.end(),
                       [&](const char* part) { return Contains(text, part); });
}

// The first whole number in a name: 24 in "24bit Color", 0 without one.
int FirstNumber(const std::string& text) {
    for (size_t i = 0; i < text.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) continue;
        int value = 0;
        for (; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])) &&
               value < 100000;
             ++i) {
            value = value * 10 + (text[i] - '0');
        }
        return value;
    }
    return 0;
}

// The address as both sides can be compared: lower case, without the brackets
// of a URL, the zone of a link-local address or a root dot.
std::string NormaliseHost(std::string host) {
    host = Lower(host);
    if (!host.empty() && host.front() == '[') host.erase(0, 1);
    const size_t end = host.find_first_of("]%");
    if (end != std::string::npos) host.erase(end);
    while (!host.empty() && host.back() == '.') host.pop_back();
    return host;
}

// The host of an address that is a URL; empty for anything else.
std::string UrlHost(const std::string& url) {
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos) return std::string();
    const size_t start = scheme + 3;
    if (start < url.size() && url[start] == '[') {
        const size_t close = url.find(']', start);
        return close == std::string::npos ? std::string()
                                          : NormaliseHost(url.substr(start, close - start));
    }
    const size_t end = url.find_first_of(":/", start);
    return NormaliseHost(url.substr(start, end == std::string::npos ? end : end - start));
}

}  // namespace

// ============================================================================
// COLOUR MODES AND SOURCES
// ============================================================================

ScanColorMode SaneColorModeFromName(const std::string& name, int* outBitsPerSample) {
    const std::string folded = Lower(name);
    if (outBitsPerSample) *outBitsPerSample = 0;

    const bool colour = ContainsAny(folded, {"color", "colour", "rgb"});
    const bool grey = ContainsAny(folded, {"gray", "grey"});
    const bool dithered = ContainsAny(folded, {"halftone", "half tone", "dither", "diffusion"});
    const bool oneBit = ContainsAny(folded, {"lineart", "line art", "line-art", "black & white",
                                             "black and white", "black/white", "binary", "b/w",
                                             "monochrome", "b&w"});

    // Dithered and plain black and white come first: "Gray[Error Diffusion]"
    // and "Black & White: Halftone" are one bit a pixel whatever else the
    // name says. One bit of each colour is nothing this module can hold.
    if (dithered || oneBit) {
        if (colour) return ScanColorMode::Unknown;
        if (outBitsPerSample) *outBitsPerSample = 1;
        return dithered ? ScanColorMode::Halftone : ScanColorMode::Lineart;
    }
    if (!colour && !grey) return ScanColorMode::Unknown;

    // A number in a colour name counts all three channels ("48 bits color"),
    // one in a grey name its only one; "Grayscale: 256 Levels" counts greys.
    if (outBitsPerSample) {
        const int number = FirstNumber(folded);
        if (number == 48 || (number == 16 && grey) || (number == 16 && colour)) {
            *outBitsPerSample = 16;
        } else if (number == 24 || number == 8 || number == 256) {
            *outBitsPerSample = 8;
        }
    }
    return colour ? ScanColorMode::Color : ScanColorMode::Grayscale;
}

std::string SaneNameForColorMode(const std::vector<std::string>& offered, ScanColorMode mode,
                                 int bitDepth) {
    // SANE's own words, as sane/saneopts.h spells them.
    const char* standard = nullptr;
    switch (mode) {
        case ScanColorMode::Color:     standard = "Color"; break;
        case ScanColorMode::Grayscale: standard = "Gray"; break;
        case ScanColorMode::Lineart:   standard = "Lineart"; break;
        case ScanColorMode::Halftone:  standard = "Halftone"; break;
        case ScanColorMode::Unknown:   return std::string();
    }
    const bool deep = bitDepth == 16;
    const bool tones = mode == ScanColorMode::Color || mode == ScanColorMode::Grayscale;

    const std::string* best = nullptr;
    int bestScore = 0;
    for (const std::string& name : offered) {
        int bits = 0;
        if (SaneColorModeFromName(name, &bits) != mode) continue;
        int score = 1000;
        // The depth matters more than the wording: 16 bits nobody asked for
        // is a page twice the size, 8 in place of 16 is not what was asked.
        // A name that states no depth has an option of its own for it.
        if (tones && bits != 0) score += (bits == 16) == deep ? 50 : -500;
        if (name == standard) score += 100;
        // Of two that say the same, the one that says it without extras.
        if (name.find('[') != std::string::npos) score -= 20;
        if (Contains(Lower(name), "fast")) score -= 20;
        score -= static_cast<int>(std::min<size_t>(name.size(), 19));
        if (!best || score > bestScore) {
            best = &name;
            bestScore = score;
        }
    }
    return best ? *best : std::string();
}

ScanSource SaneSourceFromName(const std::string& name) {
    const std::string folded = Lower(name);
    const bool feeder = ContainsAny(folded, {"adf", "feeder"});
    if (Contains(folded, "duplex")) return ScanSource::ADFDuplex;
    if (feeder) {
        // "ADF Front" and "ADF Back" are one side each, as "ADF" is.
        return ContainsAny(folded, {"both sides", "2-sided", "two-sided"}) ? ScanSource::ADFDuplex
                                                                          : ScanSource::ADF;
    }
    if (ContainsAny(folded, {"transparency", "tpu", "slide", "negative", "film"})) {
        return ScanSource::TransparencyUnit;
    }
    if (ContainsAny(folded, {"flatbed", "platen", "glass", "document table"})) {
        return ScanSource::Flatbed;
    }
    return ScanSource::Auto;
}

std::string SaneNameForSource(const std::vector<std::string>& offered, ScanSource source) {
    if (source == ScanSource::Auto) return std::string();
    const std::string* best = nullptr;
    for (const std::string& name : offered) {
        if (SaneSourceFromName(name) != source) continue;
        // "ADF Back" scans the sheet's other side: asked for the feeder's one
        // side, that is the front.
        const bool back = Contains(Lower(name), "back");
        if (!best || (Contains(Lower(*best), "back") && !back)) best = &name;
    }
    return best ? *best : std::string();
}

// ============================================================================
// RANGES
// ============================================================================

double SaneAdjustmentValue(int percent, double minimum, double maximum) {
    if (!(maximum > minimum)) return minimum;
    const double part = std::clamp(percent, -100, 100) / 100.0;
    const double middle = minimum < 0.0 && maximum > 0.0 ? 0.0 : (minimum + maximum) / 2.0;
    return part < 0.0 ? middle + part * (middle - minimum) : middle + part * (maximum - middle);
}

double SaneThresholdValue(int percent, double minimum, double maximum) {
    if (!(maximum > minimum)) return minimum;
    return minimum + std::clamp(percent, 0, 100) / 100.0 * (maximum - minimum);
}

// ============================================================================
// THE SAME SCANNER TWICE
// ============================================================================

bool SaneDeviceIsEsclScanner(const IODeviceInfo& sane, const IODeviceInfo& escl) {
    const std::string& name = sane.connectionPath;
    const bool airscan = name.rfind("airscan:", 0) == 0;
    const bool saneEscl = name.rfind("escl:", 0) == 0;
    if (!airscan && !saneEscl) return false;

    // Where SANE reaches it: "escl:https://192.168.1.50:443" in the name, or
    // "ip=192.168.1.50" in the type, which is the description here.
    std::string host;
    if (saneEscl) {
        host = UrlHost(name.substr(5));
    } else {
        std::istringstream words(sane.description);
        std::string word;
        while (words >> word) {
            if (Lower(word.substr(0, 3)) == "ip=") host = NormaliseHost(word.substr(3));
        }
    }
    if (!host.empty()) {
        if (host == UrlHost(escl.connectionPath) || host == NormaliseHost(escl.location)) {
            return true;
        }
        const auto addresses = escl.attributes.find("addresses");
        if (addresses != escl.attributes.end()) {
            std::istringstream list(addresses->second);
            std::string address;
            while (list >> address) {
                if (host == NormaliseHost(address)) return true;
            }
        }
    }

    // "airscan:e0:Office Scanner": the instance the scanner announces itself
    // as, unique on the network - the name ours is listed under.
    if (airscan) {
        const size_t colon = name.find(':', 8);
        if (colon != std::string::npos && !escl.name.empty() &&
            Lower(name.substr(colon + 1)) == Lower(escl.name)) {
            return true;
        }
    }
    return false;
}

}  // namespace UltraCanvas
