// core/UltraDatabase/UltraDatabaseMssqlSql.cpp
// The T-SQL text the SQL Server driver reads without a server: a script cut
// into its batches as sqlcmd and SQL Server Management Studio cut it - at a
// line holding only GO (any case, optionally a repeat count and a comment),
// never at a GO inside text, a [name], a "name" or a comment. A batch is what
// SQL Server runs as one unit: CREATE PROCEDURE / VIEW / TRIGGER must each be
// the only statement of theirs, which is why scripts are written with GO.
//
// And a SELECT ... FOR UPDATE - the row lock UltraDb_RowLockSuffix gives
// every server engine - turned into what SQL Server takes instead: a
// WITH (UPDLOCK, ROWLOCK) hint after each table it reads.
//
// Plain text, no ODBC: compiled into every build, so the suite tests it even
// where the driver itself is not built.
// Version: 0.3.0 - the batches as spans of the script (UltraDb_MssqlScriptBatches)
// Version: 0.2.0 - SELECT ... FOR UPDATE given as table hints (MssqlRowLocks)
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

// Each batch as a span of the script: from its first token (space and
// comments before it are not part of it) to its last, and past its GO line.
std::vector<UltraDbScriptStatement> MssqlBatchSpans(const std::string& sql) {
    std::vector<UltraDbScriptStatement> out;
    const size_t n = sql.size();
    size_t batchStart = 0;
    auto emit = [&](size_t end, size_t terminatorEnd) {
        size_t b = batchStart;
        while (b < end) {   // past space and comments
            if (IsSpace(sql[b])) { ++b; continue; }
            const bool comment = (sql[b] == '-' && b + 1 < end && sql[b + 1] == '-') ||
                                 (sql[b] == '/' && b + 1 < end && sql[b + 1] == '*');
            if (!comment) break;
            b = MssqlSkip(sql, b);
        }
        if (b >= end) return;
        size_t e = end;
        while (e > b && IsSpace(sql[e - 1])) --e;
        out.push_back({ b, e, terminatorEnd });
    };
    size_t i = 0;
    while (i < n) {
        if (i == 0 || sql[i - 1] == '\n') {
            size_t eol = sql.find('\n', i);
            if (eol == std::string::npos) eol = n;
            int count = 1;
            if (IsGoLine(sql.substr(i, eol - i), count)) {
                emit(i, eol);
                batchStart = eol < n ? eol + 1 : n;
                i = batchStart;
                continue;
            }
        }
        const size_t past = MssqlSkip(sql, i);
        i = past > i ? past : i + 1;
    }
    emit(n, n);
    return out;
}

// ===== ROW LOCKS =====

namespace {

enum class TokKind { Word, Name, Text, Punct };

struct Tok {
    TokKind kind;
    size_t begin, end;   // in the statement
    int depth;           // parentheses around it
    std::string upper;   // a word, upper-cased
};

bool IsWordChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '@' || c == '#' || c == '$' ||
           static_cast<unsigned char>(c) >= 0x80;
}

std::vector<Tok> Tokens(const std::string& sql) {
    std::vector<Tok> out;
    int depth = 0;
    const size_t n = sql.size();
    size_t i = 0;
    while (i < n) {
        const char c = sql[i];
        if (IsSpace(c)) { ++i; continue; }
        const size_t past = MssqlSkip(sql, i);
        if (past > i) {
            if (c == '[' || c == '"') out.push_back({ TokKind::Name, i, past, depth, {} });
            else if (c == '\'') out.push_back({ TokKind::Text, i, past, depth, {} });
            // a comment: nothing
            i = past;
            continue;
        }
        if ((c == 'N' || c == 'n') && i + 1 < n && sql[i + 1] == '\'') {   // N'...'
            const size_t end = MssqlSkip(sql, i + 1);
            out.push_back({ TokKind::Text, i, end, depth, {} });
            i = end;
            continue;
        }
        if (IsWordChar(c)) {
            size_t j = i;
            while (j < n && IsWordChar(sql[j])) ++j;
            std::string upper = sql.substr(i, j - i);
            for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            out.push_back({ TokKind::Word, i, j, depth, upper });
            i = j;
            continue;
        }
        if (c == ')') --depth;
        out.push_back({ TokKind::Punct, i, i + 1, depth, std::string(1, c) });
        if (c == '(') ++depth;
        ++i;
    }
    return out;
}

bool IsWord(const Tok& t, const char* word) { return t.kind == TokKind::Word && t.upper == word; }
bool IsPunct(const Tok& t, char c) { return t.kind == TokKind::Punct && t.upper[0] == c; }

// Words that end a table reference (no alias is spelled like them).
bool EndsTableRef(const Tok& t) {
    static const char* const words[] = { "WHERE", "GROUP", "HAVING", "ORDER", "OPTION", "FOR", "JOIN", "INNER",
                                         "LEFT", "RIGHT", "FULL", "CROSS", "OUTER", "ON", "WITH", "UNION",
                                         "EXCEPT", "INTERSECT", "APPLY", "PIVOT", "UNPIVOT", "TABLESAMPLE",
                                         "WINDOW", "INTO" };
    if (t.kind != TokKind::Word) return false;
    for (const char* w : words)
        if (t.upper == w) return true;
    return false;
}

UltraDbResult NoLock(const std::string& why) {
    return UltraDbResult::Error(UltraDbResultCode::Unsupported,
                                "SQL Server locks rows with a table hint, and this SELECT ... FOR UPDATE "
                                "cannot be given one: " + why,
                                "sqlserver");
}

} // namespace

const char* const kMssqlRowLockHint = " WITH (UPDLOCK, ROWLOCK)";

UltraDbResult MssqlRowLocks(const std::string& sql, std::string& out) {
    out = sql;
    std::vector<Tok> t = Tokens(sql);
    while (!t.empty() && IsPunct(t.back(), ';')) t.pop_back();
    const size_t n = t.size();
    if (n < 3 || !IsWord(t[n - 2], "FOR") || !IsWord(t[n - 1], "UPDATE") || t[n - 2].depth != 0) return UltraDbResult::Ok();
    // DECLARE ... CURSOR FOR SELECT ... FOR UPDATE is T-SQL's own: left alone.
    if (!IsWord(t[0], "SELECT")) return UltraDbResult::Ok();
    const size_t last = n - 2;   // the FOR
    std::vector<size_t> inserts;
    bool inFrom = false, expectTable = false, sawFrom = false;
    for (size_t i = 1; i < last; ++i) {
        const Tok& k = t[i];
        if (k.depth != 0) continue;
        if (IsWord(k, "UNION") || IsWord(k, "EXCEPT") || IsWord(k, "INTERSECT"))
            return NoLock("it combines several SELECTs");
        if (IsWord(k, "APPLY") || IsWord(k, "PIVOT") || IsWord(k, "UNPIVOT"))
            return NoLock("it uses " + k.upper);
        if (IsWord(k, "INTO")) return NoLock("it is a SELECT ... INTO");
        if (IsWord(k, "FROM")) {
            if (sawFrom) return NoLock("it has more than one FROM");
            inFrom = sawFrom = expectTable = true;
            continue;
        }
        if (!inFrom) continue;
        if (IsWord(k, "WHERE") || IsWord(k, "GROUP") || IsWord(k, "HAVING") || IsWord(k, "ORDER") ||
            IsWord(k, "OPTION") || IsWord(k, "WINDOW")) {
            inFrom = expectTable = false;
            continue;
        }
        if (IsWord(k, "JOIN") || IsPunct(k, ',')) { expectTable = true; continue; }
        if (!expectTable) continue;   // an ON condition, a join's kind
        // A table: a name of up to four parts, then an alias.
        if (IsPunct(k, '(')) return NoLock("it reads from a subquery");
        if (k.kind != TokKind::Word && k.kind != TokKind::Name) return NoLock("a table could not be read");
        size_t j = i;
        while (j + 2 < last && IsPunct(t[j + 1], '.') && (t[j + 2].kind == TokKind::Word || t[j + 2].kind == TokKind::Name))
            j += 2;
        if (j + 1 < last && IsPunct(t[j + 1], '(')) return NoLock("it reads from a table-valued function");
        if (j + 1 < last && IsWord(t[j + 1], "AS")) {
            j += 2;
            if (j >= last) return NoLock("an alias is missing");
        } else if (j + 1 < last && ((t[j + 1].kind == TokKind::Word && !EndsTableRef(t[j + 1])) ||
                                    t[j + 1].kind == TokKind::Name)) {
            j += 1;
        }
        if (j + 1 < last && IsWord(t[j + 1], "WITH")) return NoLock("a table already has hints of its own");
        inserts.push_back(t[j].end);
        expectTable = false;
        i = j;
    }
    if (inserts.empty()) return NoLock("it reads no table");
    // The text with each hint after its table, and FOR UPDATE taken off.
    std::string rewritten;
    size_t from = 0;
    for (size_t at : inserts) {
        rewritten.append(sql, from, at - from);
        rewritten += kMssqlRowLockHint;
        from = at;
    }
    size_t cut = t[last].begin;
    while (cut > from && IsSpace(sql[cut - 1])) --cut;
    rewritten.append(sql, from, cut - from);
    rewritten.append(sql, t[n - 1].end, std::string::npos);   // what followed: a ';', a comment
    out = rewritten;
    return UltraDbResult::Ok();
}

} // namespace ultradb_internal

std::vector<UltraDbScriptStatement> UltraDb_MssqlScriptBatches(const std::string& script) {
    return ultradb_internal::MssqlBatchSpans(script);
}
