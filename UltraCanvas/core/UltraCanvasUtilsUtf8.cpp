// core/UltraCanvasUtilsUtf8.cpp
// UTF-8 string utilities - out-of-line half of UltraCanvasUtilsUtf8.h.
// Version: 1.2.0
// Last Modified: 2026-10-01
// Author: UltraCanvas Framework

#include "UltraCanvasUtilsUtf8.h"
#include <cstring>

namespace UltraCanvas {
    // Substring by codepoint position/count (-1 count = to end)
    std::string utf8_substr(const std::string& s, int pos, int count) {
        const char* start = g_utf8_offset_to_pointer(s.c_str(), pos);
        if (count < 0) return std::string(start);
        const char* end = g_utf8_offset_to_pointer(start, count);
        return std::string(start, static_cast<size_t>(end - start));
    }

    // Erase codepoints at position (in-place)
    void utf8_erase(std::string& s, int cpPos, int cpCount) {
        size_t bStart = utf8_cp_to_byte(s, cpPos);
        size_t bEnd = utf8_cp_to_byte(s, cpPos + cpCount);
        s.erase(bStart, bEnd - bStart);
    }

    // Replace codepoints at position (in-place)
    void utf8_replace(std::string& s, int cpPos, int cpCount, const std::string& rep) {
        size_t bStart = utf8_cp_to_byte(s, cpPos);
        size_t bEnd = utf8_cp_to_byte(s, cpPos + cpCount);
        s.replace(bStart, bEnd - bStart, rep);
    }

    // Encode a codepoint to UTF-8
    std::string utf8_encode(gunichar cp) {
        char buf[6];
        int len = g_unichar_to_utf8(cp, buf);
        return std::string(buf, static_cast<size_t>(len));
    }

    // Replace malformed bytes with U+FFFD (see the header for why).
    std::string utf8_make_valid(const std::string& s) {
        if (s.empty()) return s;
        if (g_utf8_validate(s.c_str(), static_cast<gssize>(s.size()), nullptr)) return s;
        gchar* fixed = g_utf8_make_valid(s.c_str(), static_cast<gssize>(s.size()));
        std::string result = fixed ? fixed : std::string();
        g_free(fixed);
        return result;
    }

    std::string utf8_lower(const std::string& s) {
        if (s.empty()) return s;
        gchar* lower = g_utf8_strdown(s.c_str(), static_cast<gssize>(s.size()));
        if (!lower) return s;
        std::string result(lower);
        g_free(lower);
        return result;
    }

    // Forward find. Returns codepoint position, or -1 if not found.
    // Case-insensitive mode uses g_utf8_strdown (preserves codepoint count).
    int utf8_find(const std::string& haystack, const std::string& needle,
                        int startCp, bool caseSensitive) {
        if (needle.empty()) return -1;
        if (caseSensitive) {
            const char* base = haystack.c_str();
            const char* from = g_utf8_offset_to_pointer(base, startCp);
            const char* found = strstr(from, needle.c_str());
            if (!found) return -1;
            return static_cast<int>(g_utf8_pointer_to_offset(base, found));
        }
        gchar* lH = g_utf8_strdown(haystack.c_str(), -1);
        gchar* lN = g_utf8_strdown(needle.c_str(), -1);
        const char* from = g_utf8_offset_to_pointer(lH, startCp);
        const char* found = strstr(from, lN);
        int result = found ? static_cast<int>(g_utf8_pointer_to_offset(lH, found)) : -1;
        g_free(lH);
        g_free(lN);
        return result;
    }

    // All non-overlapping matches (see the header for why this is not a utf8_find loop).
    std::vector<int> utf8_find_all(const std::string& haystack, const std::string& needle,
                                   bool caseSensitive) {
        std::vector<int> result;
        if (needle.empty() || haystack.empty()) return result;
        gchar* lH = caseSensitive ? nullptr : g_utf8_strdown(haystack.c_str(), -1);
        gchar* lN = caseSensitive ? nullptr : g_utf8_strdown(needle.c_str(), -1);
        const char* base = caseSensitive ? haystack.c_str() : lH;
        const char* pattern = caseSensitive ? needle.c_str() : lN;
        const size_t patternBytes = std::strlen(pattern);
        if (patternBytes > 0) {
            // Codepoint offsets are accumulated from the previous match, so the
            // whole scan touches each byte a constant number of times.
            const char* last = base;
            int lastCp = 0;
            const char* found = base;
            while ((found = std::strstr(found, pattern)) != nullptr) {
                lastCp += static_cast<int>(g_utf8_pointer_to_offset(last, found));
                last = found;
                result.push_back(lastCp);
                found += patternBytes;
            }
        }
        g_free(lH);
        g_free(lN);
        return result;
    }

    // One pass: copy the text between matches, then the replacement.
    std::string utf8_replace_all(const std::string& haystack, const std::string& needle,
                                 const std::string& rep, bool caseSensitive) {
        const std::vector<int> matches = utf8_find_all(haystack, needle, caseSensitive);
        if (matches.empty()) return haystack;
        const int needleCp = static_cast<int>(g_utf8_strlen(needle.c_str(), -1));
        const char* base = haystack.c_str();
        const char* end = base + haystack.size();
        std::string result;
        result.reserve(haystack.size());
        // Match positions ascend, so the codepoint-to-pointer walk only ever
        // moves forward from where the previous match ended.
        const char* copied = base;
        int copiedCp = 0;
        for (int matchCp : matches) {
            const char* matchStart = g_utf8_offset_to_pointer(copied, matchCp - copiedCp);
            const char* matchEnd = g_utf8_offset_to_pointer(matchStart, needleCp);
            if (matchEnd > end) matchEnd = end;
            result.append(copied, matchStart);
            result += rep;
            copied = matchEnd;
            copiedCp = matchCp + needleCp;
        }
        result.append(copied, end);
        return result;
    }

    // Reverse find. Returns codepoint position, or -1.
    int utf8_rfind(const std::string& haystack, const std::string& needle,
                        int maxCp, bool caseSensitive) {
        if (needle.empty()) return -1;
        std::string h, n;
        if (caseSensitive) {
            h = haystack; n = needle;
        } else {
            gchar* lH = g_utf8_strdown(haystack.c_str(), -1);
            gchar* lN = g_utf8_strdown(needle.c_str(), -1);
            h = lH; n = lN;
            g_free(lH); g_free(lN);
        }
        size_t maxByte = (maxCp < 0) ? std::string::npos : utf8_cp_to_byte(h, maxCp);
        size_t bp = h.rfind(n, maxByte);
        if (bp == std::string::npos) return -1;
        return static_cast<int>(g_utf8_pointer_to_offset(h.c_str(), h.c_str() + bp));
    }

    // Replace occurrences of 'find' with 'rep' in 'src'. maxCount=0 means replace all.
    std::string utf8_strreplace(const std::string& src, const std::string& find,
                                const std::string& rep, int maxCount) {
        if (find.empty()) return src;
        std::string result = src;
        size_t pos = 0;
        int count = 0;
        while ((pos = result.find(find, pos)) != std::string::npos) {
            result.replace(pos, find.size(), rep);
            pos += rep.size();
            if (maxCount > 0 && ++count >= maxCount) break;
        }
        return result;
    }

    // Split by single-byte delimiter (e.g. '\n')
    std::vector<std::string> utf8_split(const std::string& s, char delim) {
        std::vector<std::string> result;
        size_t start = 0, pos;
        while ((pos = s.find(delim, start)) != std::string::npos) {
            result.push_back(s.substr(start, pos - start));
            start = pos + 1;
        }
        result.push_back(s.substr(start));
        return result;
    }

    // Split text into lines, handling all EOL styles: \r\n, \n, \r
    std::vector<std::string> utf8_split_lines(const std::string& s) {
        std::vector<std::string> result;
        size_t start = 0;
        size_t len = s.size();
        while (start <= len) {
            size_t pos = start;
            while (pos < len && s[pos] != '\r' && s[pos] != '\n') {
                pos++;
            }
            result.push_back(s.substr(start, pos - start));
            if (pos >= len) break;
            if (s[pos] == '\r' && pos + 1 < len && s[pos + 1] == '\n') {
                start = pos + 2; // \r\n
            } else {
                start = pos + 1; // \n or \r
            }
        }
        return result;
    }

    // Shard a logical-line body (no terminator) into pieces <= hardLimit codepoints.
    // Emits all pieces except the last into 'out'; returns the remaining tail so the
    // caller can decide whether to append the terminal '\n' to it.
    static std::string shard_logical_line(std::string body,
                                          std::vector<std::string>& out,
                                          int softLimit, int hardLimit) {
        while (true) {
            int n = utf8_length(body);
            if (n <= hardLimit) return body;

            size_t softByte = utf8_cp_to_byte(body, softLimit);
            size_t hardByte = utf8_cp_to_byte(body, hardLimit);
            int splitCp = -1;
            size_t splitByte = 0;

            const char* base = body.c_str();
            const char* p = base + softByte;
            const char* end = base + hardByte;
            int cpIdx = softLimit;
            while (p < end) {
                gunichar cp = g_utf8_get_char(p);
                if (utf8_is_break_char_cp(cp)) {
                    splitCp = cpIdx;
                    splitByte = static_cast<size_t>(p - base);
                    break;
                }
                p = g_utf8_next_char(p);
                cpIdx++;
            }

            size_t cutByte;
            if (splitCp >= 0) {
                const char* afterBreak = g_utf8_next_char(base + splitByte);
                cutByte = static_cast<size_t>(afterBreak - base);
            } else {
                cutByte = hardByte;
            }

            out.push_back(body.substr(0, cutByte));
            body.erase(0, cutByte);
        }
    }

    std::vector<std::string> utf8_split_lines_sharded(const std::string& s,
                                                      int softLimit, int hardLimit) {
        std::vector<std::string> result;
        size_t start = 0;
        size_t len = s.size();
        while (start <= len) {
            size_t pos = start;
            while (pos < len && s[pos] != '\r' && s[pos] != '\n') {
                pos++;
            }
            std::string body = s.substr(start, pos - start);
            bool terminal = (pos < len);

            std::string tail = shard_logical_line(std::move(body), result, softLimit, hardLimit);
            if (terminal) tail.append("\n");
            result.push_back(std::move(tail));

            if (pos >= len) break;
            if (s[pos] == '\r' && pos + 1 < len && s[pos + 1] == '\n') {
                start = pos + 2;
            } else {
                start = pos + 1;
            }
        }
        return result;
    }
}
