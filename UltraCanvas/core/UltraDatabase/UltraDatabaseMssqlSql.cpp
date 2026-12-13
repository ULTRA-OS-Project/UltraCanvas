// core/UltraDatabase/UltraDatabaseMssqlSql.cpp
// The T-SQL text the SQL Server driver reads without a server: a script cut
// into its batches as sqlcmd and SQL Server Management Studio cut it - at a
// line holding only GO (any case, optionally a repeat count and a comment),
// never at a GO inside text, a [name], a "name" or a comment. A batch is what
// SQL Server runs as one unit: CREATE PROCEDURE / VIEW / TRIGGER must each be
// the only statement of theirs, which is why scripts are written with GO.
//
// Plain text, no ODBC: compiled into every build, so the suite tests it even
// where the driver itself is not built.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabaseInternal.h"

#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace ultradb_internal {

namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }

// Past a quoted run that ends at `close`, a doubled `close` standing for one.
size_t SkipQuoted(const std::string& sql, size_t i, char close) {
    const size_t n = sql.size();
    for (++i; i < n; ++i) {
        if (sql[i] != close) continue;
        if (i + 1 < n && sql[i + 1] == close) { ++i; continue; }
        return i + 1;
    }
    return n;
}

// `line` (without its newline) is a batch separator: GO, then optionally a
// count, then optionally a -- comment. `count` is the repeat count (1 without).
bool IsGoLine(const std::string& line, int& count) {
    size_t i = 0;
    const size_t n = line.size();
    while (i < n && IsSpace(line[i])) ++i;
    if (i + 2 > n || std::toupper(static_cast<unsigned char>(line[i])) != 'G' ||
        std::toupper(static_cast<unsigned char>(line[i + 1])) != 'O')
        return false;
    i += 2;
    if (i < n && !IsSpace(line[i]) && !(line[i] == '-' && i + 1 < n && line[i + 1] == '-')) return false;
    while (i < n && IsSpace(line[i])) ++i;
    count = 1;
    if (i < n && std::isdigit(static_cast<unsigned char>(line[i]))) {
        size_t j = i;
        while (j < n && std::isdigit(static_cast<unsigned char>(line[j]))) ++j;
        const std::string digits = line.substr(i, j - i);
        // A count past any sensible repetition is a mistake, not a loop.
        if (digits.size() > 6) return false;
        count = std::atoi(digits.c_str());
        if (count < 1) return false;
        i = j;
        while (i < n && IsSpace(line[i])) ++i;
    }
    if (i == n) return true;
    return line[i] == '-' && i + 1 < n && line[i + 1] == '-';
}

// True when the batch holds something to run, not only space and comments.
bool HasCode(const std::string& batch) {
    for (size_t i = 0; i < batch.size();) {
        const char c = batch[i];
        if (IsSpace(c)) { ++i; continue; }
        const bool comment = (c == '-' && i + 1 < batch.size() && batch[i + 1] == '-') ||
                             (c == '/' && i + 1 < batch.size() && batch[i + 1] == '*');
        if (!comment) return true;
        i = MssqlSkip(batch, i);
    }
    return false;
}

std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpace(s[b])) ++b;
    while (e > b && IsSpace(s[e - 1])) --e;
    return s.substr(b, e - b);
}

} // namespace

size_t MssqlSkip(const std::string& sql, size_t i) {
    const size_t n = sql.size();
    if (i >= n) return i;
    const char c = sql[i];
    if (c == '\'') return SkipQuoted(sql, i, '\'');
    if (c == '"') return SkipQuoted(sql, i, '"');
    if (c == '[') return SkipQuoted(sql, i, ']');
    if (c == '-' && i + 1 < n && sql[i + 1] == '-') {
        while (i < n && sql[i] != '\n') ++i;
        return i;   // the newline itself is not the comment's
    }
    if (c == '/' && i + 1 < n && sql[i + 1] == '*') {
        // T-SQL nests block comments.
        int depth = 0;
        while (i < n) {
            if (sql[i] == '/' && i + 1 < n && sql[i + 1] == '*') { ++depth; i += 2; continue; }
            if (sql[i] == '*' && i + 1 < n && sql[i + 1] == '/') {
                i += 2;
                if (--depth == 0) return i;
                continue;
            }
            ++i;
        }
        return n;
    }
    return i;
}

std::vector<std::string> MssqlBatches(const std::string& sql) {
    std::vector<std::string> out;
    const size_t n = sql.size();
    size_t batchStart = 0;
    auto emit = [&](size_t end, int count) {
        const std::string batch = Trim(sql.substr(batchStart, end - batchStart));
        if (!HasCode(batch)) return;
        for (int k = 0; k < count; ++k) out.push_back(batch);
    };
    size_t i = 0;
    while (i < n) {
        if (i == 0 || sql[i - 1] == '\n') {
            size_t eol = sql.find('\n', i);
            if (eol == std::string::npos) eol = n;
            int count = 1;
            if (IsGoLine(sql.substr(i, eol - i), count)) {
                emit(i, count);
                batchStart = eol < n ? eol + 1 : n;
                i = batchStart;
                continue;
            }
        }
        const size_t past = MssqlSkip(sql, i);
        i = past > i ? past : i + 1;
    }
    emit(n, 1);
    return out;
}

} // namespace ultradb_internal
