// core/UltraDatabase/UltraDatabaseDocumentJson.cpp
// Values bound into a document store's JSON (UltraDatabaseDocument.h): each
// `?` outside a JSON string replaced by the next parameter, written as
// MongoDB Canonical Extended JSON so its type survives - an Int as
// {"$numberLong": "42"}, a Double as {"$numberDouble": "0.1"}, a Blob as
// {"$binary": {"base64": ..., "subType": "00"}} - and text as a JSON string
// with every character that could end it escaped. A user's text can then
// only ever be a value, never an operator or a second field.
//
// No library: compiled into every build, and tested there.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDatabase/UltraDatabaseDocument.h"

#include "UltraDatabaseInternal.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace {

void AppendJsonString(std::string& out, const std::string& text) {
    static const char* const hex = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out.push_back(hex[c >> 4]);
                    out.push_back(hex[c & 0xF]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('"');
}

std::string Base64(const std::vector<uint8_t>& bytes) {
    static const char* const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < bytes.size(); i += 3) {
        const uint32_t v = (uint32_t(bytes[i]) << 16) | (uint32_t(bytes[i + 1]) << 8) | bytes[i + 2];
        out.push_back(alphabet[(v >> 18) & 63]);
        out.push_back(alphabet[(v >> 12) & 63]);
        out.push_back(alphabet[(v >> 6) & 63]);
        out.push_back(alphabet[v & 63]);
    }
    if (i < bytes.size()) {
        uint32_t v = uint32_t(bytes[i]) << 16;
        if (i + 1 < bytes.size()) v |= uint32_t(bytes[i + 1]) << 8;
        out.push_back(alphabet[(v >> 18) & 63]);
        out.push_back(alphabet[(v >> 12) & 63]);
        out.push_back(i + 1 < bytes.size() ? alphabet[(v >> 6) & 63] : '=');
        out.push_back('=');
    }
    return out;
}

} // namespace

namespace ultradb_internal {

std::string DocumentJsonValue(const UltraDbValue& value) {
    std::string out;
    switch (value.Type()) {
        case UltraDbType::Null:
            return "null";
        case UltraDbType::Boolean:
            return value.AsBool() ? "true" : "false";
        case UltraDbType::Int:
            return "{\"$numberLong\": \"" + std::to_string(value.AsInt64()) + "\"}";
        case UltraDbType::Double: {
            const double d = value.AsDouble();
            const std::string text = std::isnan(d) ? std::string("NaN")
                                   : std::isinf(d) ? std::string(d > 0 ? "Infinity" : "-Infinity")
                                                   : FormatDoubleClassic(d);
            return "{\"$numberDouble\": \"" + text + "\"}";
        }
        case UltraDbType::Blob:
            return "{\"$binary\": {\"base64\": \"" + Base64(value.AsBlob()) + "\", \"subType\": \"00\"}}";
        case UltraDbType::Text:
        default:
            AppendJsonString(out, value.AsString());
            return out;
    }
}

} // namespace ultradb_internal

UltraDbResult UltraDb_DocBindJson(const std::string& json, const UltraDbParams& params, size_t& next,
                                  std::string& out) {
    out.clear();
    out.reserve(json.size());
    const size_t n = json.size();
    for (size_t i = 0; i < n; ++i) {
        const char c = json[i];
        if (c == '"') {
            // A string, copied whole: a '?' in it is text.
            const size_t start = i;
            for (++i; i < n && json[i] != '"'; ++i)
                if (json[i] == '\\') ++i;
            out.append(json, start, (i < n ? i + 1 : n) - start);
            continue;
        }
        if (c != '?') {
            out.push_back(c);
            continue;
        }
        if (next >= params.size())
            return UltraDbResult::Error(UltraDbResultCode::InvalidArgument,
                                        "the JSON has more '?' than the " + std::to_string(params.size()) +
                                            " values given");
        out += ultradb_internal::DocumentJsonValue(params[next++]);
    }
    return UltraDbResult::Ok();
}
