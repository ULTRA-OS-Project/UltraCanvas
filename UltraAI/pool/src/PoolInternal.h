// UltraAI/pool/src/PoolInternal.h
// Shared by the pool's client and its worker: the JSON exchange with the
// server and reading what it answers without trusting its shape.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include "UltraAIPool.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>

namespace UltraAI {
namespace pool_detail {

using nlohmann::json;

// A field of an object, or the default when it is absent or something else.
inline std::string Str(const json& j, const char* key) {
    if (!j.is_object()) return {};
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
inline double Num(const json& j, const char* key, double otherwise = 0.0) {
    if (!j.is_object()) return otherwise;
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number()) return otherwise;
    const double value = it->get<double>();
    return std::isfinite(value) ? value : otherwise;
}
template <typename Int = int>
inline Int Whole(const json& j, const char* key) {
    const double value = Num(j, key);
    if (value <= 0) return 0;
    if (value >= static_cast<double>(std::numeric_limits<Int>::max())) return std::numeric_limits<Int>::max();
    return static_cast<Int>(value);
}
inline bool Flag(const json& j, const char* key) {
    if (!j.is_object()) return false;
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}
inline const json& Part(const json& j, const char* key) {
    static const json nothing;
    if (!j.is_object()) return nothing;
    const auto it = j.find(key);
    return it != j.end() ? *it : nothing;
}

// The entries of a list; none when it is absent or something else.
inline const json& List(const json& j, const char* key) {
    static const json none = json::array();
    const json& list = Part(j, key);
    return list.is_array() ? list : none;
}

std::shared_ptr<ITransport> DefaultTransport();

TransportRequest MakeRequest(const std::string& method, const std::string& url, const std::string& token,
                             const json* body, int timeoutMs);

// What went wrong, from the status and the server's own words.
Error RefusalOf(int statusCode, const std::string& body);

// One exchange. `outStatus` is the HTTP status, 0 when there was none.
Error Exchange(ITransport& transport, const TransportRequest& request, json& out, int* outStatus = nullptr);

} // namespace pool_detail
} // namespace UltraAI
