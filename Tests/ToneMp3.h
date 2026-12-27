// Tests/ToneMp3.h
// A short MP3 for the tests that play one, in the source: kTone, and FromBase64
// to have its bytes.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <string>
#include <vector>

// 0.6 s of 440 Hz: MPEG-2 Layer III, 24 kHz, mono, 16 kbit/s, no tags.
inline const char* const kTone =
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

inline std::vector<uint8_t> FromBase64(const std::string& text) {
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
