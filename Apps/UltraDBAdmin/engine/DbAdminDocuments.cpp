// Apps/UltraDBAdmin/engine/DbAdminDocuments.cpp
// Version: 0.5.0 - the texts in the person's language (Tr / TrF / TrN)
// Version: 0.4.0 - FindDocumentsAsync, CountDocumentsAsync (UltraDb_DocFindAsync, UltraDb_DocCountAsync)
// Version: 0.3.0 - ImportDocuments in batches (UltraDb_DocInsertBatch); only a duplicate key counts as there
// Version: 0.2.0 - ExportDocuments, SplitDocuments, ImportDocuments
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminDocuments.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"

#include <UltraLocalisation/UltraLocalisation.h>

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include <utility>

namespace UltraDBAdmin {

using UltraCanvas::Tr;
using UltraCanvas::TrF;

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
        // The parser's own message, then where.
        error = parsed.errorLine > 0
                    ? TrF("{0} (line {1}, column {2})", parsed.errorMessage, parsed.errorLine, parsed.errorColumn)
                    : parsed.errorMessage;
        return false;
    }
    if (!value.IsObject()) {
        error = Tr("it is not a JSON object - write it between { and }");
        return false;
    }
    return true;
}

std::string FilterOf(const DocumentQuery& query) { return Blank(query.filter) ? std::string("{}") : query.filter; }

} // namespace

std::string CheckJsonObject(const std::string& text, const std::string& what) {
    if (Blank(text)) return std::string();
    UltraCanvas::JSONValue value;
    std::string error;
    if (!ParseObject(text, value, error)) return TrF("{0}: {1}.", what, error);
    return std::string();
}

namespace {

// The find's options for `page` of the query; false with `error` when its
// filter or sort is not a JSON object.
bool PageOptions(const DocumentQuery& query, size_t page, UltraDbFindOptions& options, UltraDbResult& error) {
    std::string problem = CheckJsonObject(query.filter, Tr("The filter"));
    if (problem.empty()) problem = CheckJsonObject(query.sort, Tr("The sort"));
    if (!problem.empty()) {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, problem);
        return false;
    }
    options.sort = Blank(query.sort) ? std::string() : query.sort;
    options.limit = query.pageSize > 0 ? query.pageSize : 50;
    options.skip = static_cast<int64_t>(page) * options.limit;
    return true;
}

} // namespace

UltraDbResult FindDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                            size_t page, std::vector<std::string>& out) {
    out.clear();
    UltraDbFindOptions options;
    UltraDbResult error;
    if (!PageOptions(query, page, options, error)) return error;
    return UltraDb_DocFind(session, collection, FilterOf(query), {}, options, out);
}

UltraDbResult CountDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                             int64_t& count) {
    count = -1;
    const std::string error = CheckJsonObject(query.filter, Tr("The filter"));
    if (!error.empty()) return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, error);
    return UltraDb_DocCount(session, collection, FilterOf(query), {}, count);
}

UltraDbHandle FindDocumentsAsync(const std::string& session, const std::string& collection,
                                 const DocumentQuery& query, size_t page, UltraDbDocumentsCallback onDone,
                                 UltraDbResult& error) {
    error = UltraDbResult::Ok();
    UltraDbFindOptions options;
    if (!PageOptions(query, page, options, error)) return UltraDbInvalidHandle;
    return UltraDb_DocFindAsync(session, collection, FilterOf(query), {}, options, std::move(onDone), &error);
}

UltraDbHandle CountDocumentsAsync(const std::string& session, const std::string& collection,
                                  const DocumentQuery& query, UltraDbCountCallback onDone, UltraDbResult& error) {
    error = UltraDbResult::Ok();
    const std::string problem = CheckJsonObject(query.filter, Tr("The filter"));
    if (!problem.empty()) {
        error = UltraDbResult::Error(UltraDbResultCode::InvalidArgument, problem);
        return UltraDbInvalidHandle;
    }
    return UltraDb_DocCountAsync(session, collection, FilterOf(query), {}, std::move(onDone), &error);
}

bool IdFilter(const std::string& document, std::string& filter, std::string& error) {
    filter.clear();
    UltraCanvas::JSONValue value;
    if (!ParseObject(document, value, error)) return false;
    std::string id;
    if (!value.Find("_id") || !MemberText(document, "_id", id)) {
        error = Tr("the document has no _id");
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
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, TrF("The document: {0}.", error));
    if (Blank(original)) {
        std::string id;
        const UltraDbResult result = UltraDb_DocInsert(session, collection, edited, {}, &id);
        if (result) message = TrF("Inserted the document {0}.", OneLineJson(id, 120));
        return result;
    }
    std::string filter;
    if (!IdFilter(original, filter, error))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, TrF("The document as read: {0}.", error));
    std::string before, after;
    MemberText(original, "_id", before);
    if (value.Find("_id") && MemberText(edited, "_id", after) && OneLineJson(after, 4096) != OneLineJson(before, 4096))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                    Tr("The _id cannot change: MongoDB keeps a document's _id for good. Insert a copy "
                                       "with the new _id (New, paste) and delete this one."));
    UltraDbDocumentWrite written;
    const UltraDbResult result =
        UltraDb_DocUpdate(session, collection, filter, edited, {}, UltraDbDocUpdate::Replace, false, written);
    if (!result) return result;
    message = written.matched == 0
                  ? Tr("No document has that _id any more: it was deleted meanwhile. Nothing was written.")
              : written.modified == 0 ? Tr("The document was already like that.")
                                      : TrF("Replaced the document {0}.", OneLineJson(before, 120));
    return UltraDbResult::Ok();
}

UltraDbResult DeleteDocument(const std::string& session, const std::string& collection, const std::string& document,
                             int64_t& deleted) {
    deleted = 0;
    std::string filter, error;
    if (!IdFilter(document, filter, error))
        return UltraDbResult::Error(UltraDbResultCode::InvalidArgument, TrF("The document: {0}.", error));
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

// ===== Export and import =====

namespace {

constexpr size_t kExportPage = 500;                  // documents read a page at a time
constexpr size_t kImportBatch = 1000;                // documents sent in one batch, at most
constexpr size_t kImportBatchBytes = 4 * 1024 * 1024;   // and their JSON text, at most (one may be larger)

std::string Lower(std::string text) {
    for (auto& c : text)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return text;
}

// The line `at` is on, from 1.
size_t LineAt(const std::string& text, size_t at) {
    size_t line = 1;
    for (size_t i = 0; i < at && i < text.size(); ++i)
        if (text[i] == '\n') ++line;
    return line;
}

// The file being written: beside its name until it is complete.
class DocumentFile {
public:
    ~DocumentFile() {
        if (!file_) return;
        std::fclose(file_);
        std::error_code ec;
        std::filesystem::remove(UltraCanvas::PathFromUtf8(partial_), ec);
    }
    bool Open(const std::string& path, std::string& error) {
        path_ = path;
        partial_ = path + ".part";
        file_ = UltraCanvas::OpenFileUtf8(partial_, "wb");
        if (!file_) error = Tr("it cannot be written there");
        return file_ != nullptr;
    }
    bool Put(const std::string& bytes, std::string& error) {
        if (!bytes.empty() && std::fwrite(bytes.data(), 1, bytes.size(), file_) != bytes.size()) {
            error = Tr("the file could not be written (is the disk full?)");
            return false;
        }
        return true;
    }
    bool Finish(std::string& error) {
        bool ok = std::fclose(file_) == 0;
        file_ = nullptr;
        if (!ok) error = Tr("the file could not be completed");
        std::error_code ec;
        if (ok) {
            std::filesystem::rename(UltraCanvas::PathFromUtf8(partial_), UltraCanvas::PathFromUtf8(path_), ec);
            if (ec) { error = TrF("it could not be put in place: {0}", ec.message()); ok = false; }
        }
        if (!ok) std::filesystem::remove(UltraCanvas::PathFromUtf8(partial_), ec);
        return ok;
    }

private:
    std::FILE* file_ = nullptr;
    std::string path_, partial_;
};

UltraDbResult FileFailed(const std::string& path, const std::string& error) {
    return UltraDbResult::Error(UltraDbResultCode::Internal,
                                UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(path).filename()) + ": " + error);
}

} // namespace

DocumentFileFormat DocumentFileFormatOf(const std::string& path) {
    return Lower(UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(path).extension())) == ".json"
               ? DocumentFileFormat::JsonArray
               : DocumentFileFormat::JsonLines;
}

UltraDbResult ExportDocuments(const std::string& session, const std::string& collection, const DocumentQuery& query,
                              const std::string& path, DocumentFileFormat format, size_t& written,
                              const std::atomic<bool>* cancel, const std::function<void(size_t)>& progress) {
    written = 0;
    UltraDbFindOptions options;
    if (!Blank(query.sort)) options.sort = query.sort;
    UltraDbResult result;
    const UltraDbHandle cursor = UltraDb_DocOpenCursor(session, collection, FilterOf(query), {}, options, &result);
    if (cursor == UltraDbInvalidHandle) return result;
    DocumentFile file;
    std::string error;
    const bool array = format == DocumentFileFormat::JsonArray;
    if (!file.Open(path, error) || (array && !file.Put("[", error))) {
        UltraDb_DocCloseCursor(cursor);
        return FileFailed(path, error);
    }
    result = UltraDbResult::Ok();
    bool exhausted = false;
    std::vector<std::string> page;
    size_t count = 0;
    while (!exhausted) {
        result = UltraDb_DocFetch(cursor, kExportPage, page, exhausted);
        if (!result) break;
        std::string chunk;
        for (const std::string& document : page) {
            // The driver writes a document on one line: a line break inside a
            // string is \n there.
            if (array) chunk += (count == 0 ? "\n" : ",\n") + document;
            else chunk += document + "\n";
            ++count;
        }
        if (!file.Put(chunk, error)) { result = FileFailed(path, error); break; }
        if (progress) progress(count);
        if (cancel && *cancel) {
            result = UltraDbResult::Error(UltraDbResultCode::Cancelled, Tr("Stopped: no file was written"));
            break;
        }
    }
    UltraDb_DocCloseCursor(cursor);
    if (!result) return result;      // the file removes what it began
    if (array && !file.Put(count == 0 ? "]\n" : "\n]\n", error)) return FileFailed(path, error);
    if (!file.Finish(error)) return FileFailed(path, error);
    written = count;
    return UltraDbResult::Ok();
}

bool SplitDocuments(const std::string& text, std::vector<std::string>& out, std::string& error) {
    out.clear();
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    at = SkipSpace(text, at);
    const bool array = at < text.size() && text[at] == '[';
    if (array) at = SkipSpace(text, at + 1);
    auto fail = [&](size_t where, const std::string& what) {
        error = TrF("document {0} (line {1}): {2}", out.size() + 1, LineAt(text, where), what);
        out.clear();
        return false;
    };
    if (array && at < text.size() && text[at] == ']') {
        if (SkipSpace(text, at + 1) != text.size()) return fail(at + 1, Tr("there is more after the array's end"));
        return true;
    }
    while (at < text.size()) {
        if (text[at] != '{') return fail(at, Tr("it does not start with { - each document is a JSON object"));
        const size_t end = ValueEnd(text, at);
        if (end == std::string::npos) return fail(at, Tr("it is not complete - a } or a \" is missing"));
        out.push_back(text.substr(at, end - at));
        at = SkipSpace(text, end);
        if (!array) continue;
        if (at >= text.size()) break;
        if (text[at] == ',') { at = SkipSpace(text, at + 1); continue; }
        if (text[at] == ']') {
            if (SkipSpace(text, at + 1) != text.size()) return fail(at + 1, Tr("there is more after the array's end"));
            return true;
        }
        return fail(at, Tr("a , or the array's ] should follow it"));
    }
    if (array) return fail(text.size(), Tr("the array's ] is missing"));
    return true;
}

UltraDbResult ImportDocuments(const std::string& session, const std::string& collection,
                              const std::vector<std::string>& documents, DocumentImport& out,
                              const std::atomic<bool>* cancel, const std::function<void(size_t)>& progress) {
    out = DocumentImport();
    size_t at = 0;
    while (at < documents.size()) {
        if (cancel && *cancel) return UltraDbResult::Error(UltraDbResultCode::Cancelled, Tr("Stopped"));
        // A batch: up to kImportBatch documents, or kImportBatchBytes of them.
        size_t end = at, bytes = 0;
        while (end < documents.size() && end - at < kImportBatch &&
               (end == at || bytes + documents[end].size() <= kImportBatchBytes))
            bytes += documents[end++].size();
        const std::vector<std::string> batch(documents.begin() + static_cast<std::ptrdiff_t>(at),
                                             documents.begin() + static_cast<std::ptrdiff_t>(end));
        UltraDbDocumentWrite written;
        const UltraDbResult r = UltraDb_DocInsertBatch(session, collection, batch, false, written);
        out.inserted += static_cast<size_t>(written.modified);
        const UltraDbDocumentError* refused = nullptr;
        for (const UltraDbDocumentError& e : written.errors) {
            if (e.duplicateKey) ++out.duplicates;
            else if (refused == nullptr) refused = &e;
        }
        if (!r && written.errors.empty()) return r;     // the connection, not a document
        if (refused != nullptr) {
            UltraDbResult failed = UltraDbResult::Error(
                refused->code, TrF("document {0}: {1}", at + refused->index + 1, refused->message));
            failed.sqlState = refused->serverCode;
            return failed;
        }
        at = end;
        if (progress) progress(at);
    }
    return UltraDbResult::Ok();
}

} // namespace UltraDBAdmin
