// Apps/UltraDBAdmin/engine/DbAdminDocuments.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminDocuments.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cctype>

namespace UltraDBAdmin {
namespace {

bool Blank(const std::string& text) {
    for (unsigned char c : text)
        if (!std::isspace(c)) return false;
    return true;
}

// The end of the JSON string that starts at `at` (its opening quote): the
// index after its closing quote, or npos.
size_t StringEnd(const std::string& json, size_t at) {
    for (size_t i = at + 1; i < json.size(); ++i) {
        if (json[i] == '\\') { ++i; continue; }
        if (json[i] == '"') return i + 1;
    }
    return std::string::npos;
}

// The end of the value that starts at `at`: a string, an object or an array
// with what it holds, or a bare token (a number, true, false, null).
size_t ValueEnd(const std::string& json, size_t at) {
    if (at >= json.size()) return std::string::npos;
    if (json[at] == '"') return StringEnd(json, at);
    if (json[at] == '{' || json[at] == '[') {
        int depth = 0;
        for (size_t i = at; i < json.size(); ++i) {
            const char c = json[i];
            if (c == '"') {
                i = StringEnd(json, i);
                if (i == std::string::npos) return i;
                --i;
            } else if (c == '{' || c == '[') {
                ++depth;
            } else if (c == '}' || c == ']') {
                if (--depth == 0) return i + 1;
            }
        }
        return std::string::npos;
    }
    size_t i = at;
    while (i < json.size() && json[i] != ',' && json[i] != '}' && json[i] != ']' &&
           !std::isspace(static_cast<unsigned char>(json[i])))
        ++i;
    return i;
}

size_t SkipSpace(const std::string& json, size_t at) {
    while (at < json.size() && std::isspace(static_cast<unsigned char>(json[at]))) ++at;
    return at;
}

// The text of the top-level member `key` of the object `json`, as written;
// false when there is none. `json` is known to be a well-formed object.
bool MemberText(const std::string& json, const std::string& key, std::string& out) {
    size_t at = SkipSpace(json, 0);
    if (at >= json.size() || json[at] != '{') return false;
    ++at;
    const std::string quoted = UltraCanvas::JSON::EscapeString(key);
    for (;;) {
        at = SkipSpace(json, at);
        if (at >= json.size() || json[at] != '"') return false;
        const size_t nameEnd = StringEnd(json, at);
        if (nameEnd == std::string::npos) return false;
        const bool match = json.compare(at, nameEnd - at, quoted) == 0;
        at = SkipSpace(json, nameEnd);
        if (at >= json.size() || json[at] != ':') return false;
        at = SkipSpace(json, at + 1);
        const size_t valueEnd = ValueEnd(json, at);
        if (valueEnd == std::string::npos) return false;
        if (match) {
            out = json.substr(at, valueEnd - at);
            return true;
        }
        at = SkipSpace(json, valueEnd);
        if (at >= json.size() || json[at] != ',') return false;
        ++at;
    }
}

bool ParseObject(const std::string& text, UltraCanvas::JSONValue& value, std::string& error) {
    UltraCanvas::JSONParseResult parsed;
    value = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success) {
        error = parsed.errorMessage + (parsed.errorLine > 0 ? " (line " + std::to_string(parsed.errorLine) + ", column " +
                                                                  std::to_string(parsed.errorColumn) + ")"
                                                            : std::string());
        return false;
    }
    if (!value.IsObject()) {
        error = "it is not a JSON object - write it between { and }";
        return false;
    }
    return true;
}

std::string FilterOf(const DocumentQuery& query) { return Blank(query.filter) ? std::string("{}") : query.filter; }

} // namespace

std::string CheckJsonObject(const std::string& text, const char* what) {
    if (Blank(text)) return std::string();
    UltraCanvas::JSONValue value;
    std::string error;
    if (!ParseObject(text, value, error)) return std::string(what) + ": " + error + ".";
    return std::string();
}

UltraDbResult FindDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                            size_t page, std::vector<std::string>& out) {
    out.clear();
    std::string error = CheckJsonObject(query.filter, "The filter");
    if (error.empty()) error = CheckJsonObject(query.sort, "The sort");
    if (!error.empty()) return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, error);
    UltraDbFindOptions options;
    options.sort = Blank(query.sort) ? std::string() : query.sort;
    options.limit = query.pageSize > 0 ? query.pageSize : 50;
    options.skip = static_cast<int64_t>(page) * options.limit;
    return UltraDb_DocFind(session, collection, FilterOf(query), {}, options, out);
}

UltraDbResult CountDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                             int64_t& count) {
    count = -1;
    const std::string error = CheckJsonObject(query.filter, "The filter");
    if (!error.empty()) return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, error);
    return UltraDb_DocCount(session, collection, FilterOf(query), {}, count);
}

bool IdFilter(const std::string& document, std::string& filter, std::string& error) {
    filter.clear();
    UltraCanvas::JSONValue value;
    if (!ParseObject(document, value, error)) return false;
    std::string id;
    if (!value.Find("_id") || !MemberText(document, "_id", id)) {
        error = "the document has no _id";
        return false;
    }
    filter = "{\"_id\": " + id + "}";
    return true;
}

std::string DocumentId(const std::string& document) {
    std::string id;
    if (!MemberText(document, "_id", id)) return std::string();
    return OneLineJson(id, 200);
}

UltraDbResult SaveDocument(const std::string& session, const std::string& collection, const std::string& original,
                           const std::string& edited, std::string& message) {
    message.clear();
    UltraCanvas::JSONValue value;
    std::string error;
    if (!ParseObject(edited, value, error))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "The document: " + error + ".");
    if (Blank(original)) {
        std::string id;
        const UltraDbResult result = UltraDb_DocInsert(session, collection, edited, {}, &id);
        if (result) message = "Inserted the document " + OneLineJson(id, 120) + ".";
        return result;
    }
    std::string filter;
    if (!IdFilter(original, filter, error))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "The document as read: " + error + ".");
    std::string before, after;
    MemberText(original, "_id", before);
    if (value.Find("_id") && MemberText(edited, "_id", after) && OneLineJson(after, 4096) != OneLineJson(before, 4096))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    "The _id cannot change: MongoDB keeps a document's _id for good. Insert a copy "
                                    "with the new _id (New, paste) and delete this one.");
    UltraDbDocumentWrite written;
    const UltraDbResult result =
        UltraDb_DocUpdate(session, collection, filter, edited, {}, UltraDbDocUpdate::Replace, false, written);
    if (!result) return result;
    message = written.matched == 0 ? "No document has that _id any more: it was deleted meanwhile. Nothing was written."
              : written.modified == 0 ? "The document was already like that."
                                      : "Replaced the document " + OneLineJson(before, 120) + ".";
    return UltraDbResult::Ok();
}

UltraDbResult DeleteDocument(const std::string& session, const std::string& collection, const std::string& document,
                             int64_t& deleted) {
    deleted = 0;
    std::string filter, error;
    if (!IdFilter(document, filter, error))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, "The document: " + error + ".");
    return UltraDb_DocDelete(session, collection, filter, {}, /*many=*/false, deleted);
}

std::string IndentJson(const std::string& json) {
    UltraCanvas::JSONParseResult parsed;
    UltraCanvas::JSON::Parse(json, &parsed);
    if (!parsed.success) return json;
    std::string out;
    out.reserve(json.size() * 2);
    int depth = 0;
    auto newline = [&]() {
        out += '\n';
        out.append(static_cast<size_t>(depth) * 2, ' ');
    };
    for (size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const size_t end = StringEnd(json, i);
            out.append(json, i, end - i);
            i = end - 1;
        } else if (c == '{' || c == '[') {
            // An empty {} or [] stays on its line.
            const size_t next = SkipSpace(json, i + 1);
            if (next < json.size() && (json[next] == '}' || json[next] == ']')) {
                out += c;
                out += json[next];
                i = next;
                continue;
            }
            out += c;
            ++depth;
            newline();
        } else if (c == '}' || c == ']') {
            --depth;
            newline();
            out += c;
        } else if (c == ',') {
            out += c;
            newline();
        } else if (c == ':') {
            out += ": ";
        } else if (!std::isspace(static_cast<unsigned char>(c))) {
            out += c;
        }
    }
    return out;
}

std::string OneLineJson(const std::string& json, size_t max) {
    std::string out;
    for (size_t i = 0; i < json.size() && out.size() <= max; ++i) {
        const char c = json[i];
        if (c == '"') {
            const size_t end = StringEnd(json, i);
            if (end == std::string::npos) { out.append(json, i, std::string::npos); break; }
            out.append(json, i, end - i);
            i = end - 1;
        } else if (c == ':' || c == ',') {
            out += c;
            out += ' ';
        } else if (!std::isspace(static_cast<unsigned char>(c))) {
            out += c;
        }
    }
    if (out.size() > max) {
        size_t cut = max;
        // Not inside a UTF-8 sequence.
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        out.resize(cut);
        out += "…";
    } else {
        while (!out.empty() && out.back() == ' ') out.pop_back();
    }
    return out;
}

} // namespace UltraDBAdmin
