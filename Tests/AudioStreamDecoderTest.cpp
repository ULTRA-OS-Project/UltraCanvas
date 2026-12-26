// Tests/AudioStreamDecoderTest.cpp
// UCAudioStreamDecoder: MP3 decoded as it comes in, the way an internet radio
// does - in pieces of any size, joined in the middle of a frame, behind an ID3
// tag, without an end. The sound is a 440 Hz tone. No device is opened.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasAudio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        ++failures; \
    } \
} while (0)

#ifdef ULTRACANVAS_ENABLE_AUDIO

// 0.6 s of 440 Hz: MPEG-2 Layer III, 24 kHz, mono, 16 kbit/s, no tags.
static const char* const kTone =
    "//MkxAAHiC7pGUMAAoW5bvwHd67+jgYPg+HygIAgCGD4Pg/UCDsuf5Ddy6p9mtfr//MkxAQI4H68AZooAPYXLHEBEgUPJDIQ5AUI"
    "BNeou0fAFAod/MYSXwVER766yyzh//MkxAMIiE54Ad0AAZjMOg0FDBIYAIDZgaFR3e4RmsFZgiCRZovU7MZltYbV/CvS//MkxAMI"
    "GE5kAN+wQUNrkBIebjdjRCYB4OZpoMcmE+BmAsKDuRD8Yp8xKuZ2Je7i//MkxAUIaFZcAN+wQMcwgIPAijNQgqhkGevNkYOgMABm"
    "iAzN4InKLFvlyvT8gedU//MkxAYI+FZUAOeyQANCs4mCDLgpMCwSUwV9STAGCTCswiJTKZjBkrt3uud5anX6//MkxAUHiEZoANew"
    "QUAJ+MppRxgQhDGVoz0YKoHRgKl81mGpTItV/eWNNDKE44vw//MkxAkHUEpwANewQMgHMBwE8zTUGzBoAdBSliu9GabiFeJgkDhw"
    "BMchwEDGDITH//MkxA4G6Ep0AEb6IcdKhjmAwcBLJn5l1ntS1u5djjRyoJA3kAAKYGABJrZhQhgx//MkxBUHcEpoAN+wQSNuSZaF"
    "CaOwRv1nUibcBUNMbu1kGA6AqaZRQJhQgAj3FvvZ//MkxBoHcEpsAN+wQSOctlqYK8ocMQARnEElmYDBwfF+MY3AkGAO0yH5ZT2A"
    "OoB0//MkxB8HIEpwAA76BZG3ILhnhwhiERgymWQr2YKIFZcBlb6Sukrjqv7y3OQOmoew//MkxCUHEEpsAA68BUGZAAUHQw31/jAC"
    "AyBJlUkV6WBRau87enoFRyP/GNINMBgI//MkxCsHIE5sANeeQZMgVrMwOgPQSZOVwoZmp1bmWOVK/xe01qBMZCjAhBmM1xRY//Mk"
    "xDEHcEZoANewQcG0CgBJUGcmHqXLKssa0zEl4hcMGZYcYmDpglA7m0mr2YdA//MkxDYHoEpsAN+wQRmcYQYKpc4sWvaF1cblDBjV"
    "SqABwemPOaYlFRg+gsHXMcEY//MkxDoIiE5gAOeyQceA8AyIYqFgKznNi9e5isrsxAbMBkBhQfGNOQIAuYNQEB1u//MkxDoJaFZU"
    "AOe0QJ8RjFAFD4soQIE2OPPDkor63hXiDhpoAURmc5aHBQwMwcTd//MkxDcJQFZUAOe0QJmczEDAzAYgkGvR14cjdPhV/PCnjDWw"
    "QCG0RQkRAAGwzvV5//MkxDUIiFJcAOeyQAwdALgEddjtxinpBKr+Z2Je4hds/rUzwELBCmO012YFYHYo//MkxDUHiEpoAN+wQUYW"
    "9EfmK+at529fkz5oWnLFplogYDIURiyPlGBKCUFFppNJ//MkxDkHaE5oANewQYCmanFl7jlZlzulwj5/jRDzAkCBM1FjEwagOTOR"
    "MVnT+0ws//MkxD4H4E5kAN+wQVreduIP4oAVQOYMI5h8YmUiMf89w8/zCACSEVglcbl9fOoB//MkxEEHqEZoANewQRJBP3PulkDB"
    "Agxk7PzgTDD4/xeIT8jq2g31XXjLhJOD8ELB//MkxEUIEFKAAVwAAG8ef+PQehoZ/+Xxxz//3Ju/6bk1KcrzMyaRAIB00AgEJIyC"
    "//MkxEcN2MqcyZtoAIUFBQUEgoKhBQrwoKKqTEFNRTMuMTAwqqqqqqqqqqqqqqqq//MkxDIHGELUYcYQAaqqqqqqqqqqqqqqqqqq"
    "qqqqqqqqqqqqqqqqqqqqqqqqqqqq";

static std::vector<uint8_t> FromBase64(const std::string& text) {
    static const std::string digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<uint8_t> out;
    uint32_t bits = 0;
    int have = 0;
    for (const char c : text) {
        const size_t value = digits.find(c);
        if (value == std::string::npos) break;
        bits = (bits << 6) | static_cast<uint32_t>(value);
        have += 6;
        if (have >= 8) {
            have -= 8;
            out.push_back(static_cast<uint8_t>(bits >> have));
        }
    }
    return out;
}

// `bytes`, then the tone again and again, at most `piece` bytes at a time;
// ends after `limit` bytes.
struct Station {
    std::vector<uint8_t> bytes, tone;
    size_t piece = 1000, limit = 0, sent = 0;
    size_t operator()(uint8_t* out, size_t wanted) {
        size_t count = std::min({wanted, piece, limit - sent});
        for (size_t i = 0; i < count; ++i, ++sent) {
            out[i] = sent < bytes.size() ? bytes[sent] : tone[(sent - bytes.size()) % tone.size()];
        }
        return count;
    }
};

// How often the left channel of the second half of `samples` goes up through
// zero in a second: the tone's frequency.
static double Frequency(const std::vector<float>& samples, int channels, int rate) {
    const size_t frames = samples.size() / channels;
    size_t ups = 0;
    for (size_t i = frames / 2 + 1; i < frames; ++i) {
        if (samples[(i - 1) * channels] < 0 && samples[i * channels] >= 0) ++ups;
    }
    return static_cast<double>(ups) * rate / static_cast<double>(frames - frames / 2);
}

static void Hears440(const Station& station, const char* what) {
    auto decoder = UCAudioStreamDecoder::Open(station, 48000, 2);
    CHECK(decoder != nullptr);
    if (!decoder) {
        std::fprintf(stderr, "  %s\n", what);
        return;
    }
    std::vector<float> samples(48000 * 2 * 2);   // two seconds, over three rounds of the tone
    const size_t frames = decoder->ReadFrames(samples.data(), 48000 * 2);
    const double heard = Frequency(samples, 2, 48000);
    std::printf("  %s: %zu frames, %.0f Hz\n", what, frames, heard);
    CHECK(frames == 48000 * 2);
    CHECK(std::fabs(heard - 440) < 15);
    CHECK(std::equal(samples.begin(), samples.begin() + 1, samples.begin() + 1));   // mono on both sides
}

static void TestStreams() {
    Station plain;
    plain.tone = FromBase64(kTone);
    plain.limit = 1 << 20;
    CHECK(plain.tone.size() == 1296);
    Hears440(plain, "pieces of 1000 bytes");

    Station slow = plain;
    slow.piece = 7;
    Hears440(slow, "pieces of 7 bytes");

    Station large = plain;
    large.piece = 1 << 20;
    Hears440(large, "as much as is asked for");

    Station joined = plain;   // where a listener comes in: the middle of a frame
    joined.bytes.assign(plain.tone.begin() + 101, plain.tone.end());
    Hears440(joined, "joined in the middle of a frame");

    Station tagged = plain;
    tagged.bytes = {'I', 'D', '3', 3, 0, 0, 0, 0, 39, 8};   // a tag of 39 * 128 + 8 bytes
    tagged.bytes.resize(tagged.bytes.size() + 39 * 128 + 8, 0);
    Hears440(tagged, "behind an ID3 tag");
}

static void TestEnds() {
    Station ends;
    ends.tone = FromBase64(kTone);
    ends.limit = ends.tone.size();
    auto decoder = UCAudioStreamDecoder::Open(ends, 48000, 2);
    CHECK(decoder != nullptr);
    if (decoder) {
        std::vector<float> samples(48000 * 2 * 2);
        const size_t frames = decoder->ReadFrames(samples.data(), 48000 * 2);
        CHECK(frames > 20000 && frames < 40000);   // 0.6 s and what an encoder adds
        CHECK(decoder->ReadFrames(samples.data(), 100) == 0);
    }

    CHECK(UCAudioStreamDecoder::Open({}, 48000, 2) == nullptr);
    CHECK(UCAudioStreamDecoder::Open([](uint8_t*, size_t) { return size_t(0); }) == nullptr);
    // A page where the station should be: it is read to its end, not for ever.
    std::string page = "<!DOCTYPE html><html><body>This station has moved.</body></html>";
    size_t at = 0;
    CHECK(UCAudioStreamDecoder::Open([&](uint8_t* out, size_t wanted) {
        const size_t count = std::min(wanted, page.size() - at);
        std::memcpy(out, page.data() + at, count);
        at += count;
        return count;
    }) == nullptr);
}

#endif

int main() {
#ifdef ULTRACANVAS_ENABLE_AUDIO
    TestStreams();
    TestEnds();
#else
    CHECK(UCAudioStreamDecoder::Open([](uint8_t*, size_t) { return size_t(0); }) == nullptr);
#endif
    if (failures) {
        std::fprintf(stderr, "AudioStreamDecoderTest: %d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("AudioStreamDecoderTest: all checks passed\n");
    return EXIT_SUCCESS;
}
