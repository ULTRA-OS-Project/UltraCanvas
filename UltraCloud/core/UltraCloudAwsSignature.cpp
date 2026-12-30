// UltraCloud/core/UltraCloudAwsSignature.cpp
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudAwsSignature.h>

#include <UltraCrypt/UltraCryptCore.h>
#include <UltraNet/UltraNetCore.h>   // UltraNet_ThreadAbortRequested
#include <UltraNet/UltraNetUrl.h>

#include "core/UltraCloudInternal.h"   // Rfc3339, ReadChunk

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>

namespace UltraCloud {

namespace {

constexpr const char* kAlgorithm = "AWS4-HMAC-SHA256";

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A header's value as it is signed: no blanks around it, one between words.
std::string HeaderValue(const std::string& value) {
    std::string out;
    for (const char c : value) {
        const bool blank = c == ' ' || c == '\t';
        if (blank && (out.empty() || out.back() == ' ')) continue;
        out.push_back(blank ? ' ' : c);
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// "20130524T000000Z"
std::string Stamp(int64_t now) {
    std::string stamp;
    for (const char c : internal::Rfc3339(now))
        if (c != '-' && c != ':') stamp.push_back(c);
    return stamp;
}

struct UrlParts { std::string host, path, query; };

// The URL's parts as the transport sends them: the port only when it is not
// the scheme's own, which is what goes into the Host header.
UrlParts PartsOf(const std::string& url) {
    UrlParts parts;
    const std::size_t scheme = url.find("://");
    const std::size_t start = scheme == std::string::npos ? 0 : scheme + 3;
    const std::size_t slash = url.find('/', start);
    const std::size_t query = url.find('?', start);
    const std::size_t hostEnd = std::min(std::min(slash, query), url.size());
    parts.host = Lower(url.substr(start, hostEnd - start));
    const std::string own = url.rfind("http://", 0) == 0 ? ":80" : ":443";
    if (parts.host.size() > own.size() &&
        parts.host.compare(parts.host.size() - own.size(), own.size(), own) == 0)
        parts.host.resize(parts.host.size() - own.size());
    if (slash < query) parts.path = url.substr(slash, std::min(query, url.size()) - slash);
    if (parts.path.empty()) parts.path = "/";
    if (query != std::string::npos) parts.query = url.substr(query + 1);
    return parts;
}

const char* MethodOf(const UltraNetHttpRequest& request) {
    switch (request.method) {
        case UltraNetHttpMethod::Put:    return "PUT";
        case UltraNetHttpMethod::Post:   return "POST";
        case UltraNetHttpMethod::Delete: return "DELETE";
        case UltraNetHttpMethod::Head:   return "HEAD";
        case UltraNetHttpMethod::Custom: return request.customMethod.c_str();
        default:                         return "GET";
    }
}

std::string Scope(const AwsKey& key, const std::string& stamp) {
    return stamp.substr(0, 8) + "/" + key.region + "/s3/aws4_request";
}

// The signature of a canonical request; empty without cryptography.
std::string Signature(const AwsKey& key, const std::string& stamp, const std::string& canonical) {
    const std::string hash = AwsHash(canonical.data(), canonical.size());
    if (hash.empty()) return {};
    const std::string secret = "AWS4" + key.secretAccessKey;
    UltraCryptSecureBuffer signing(secret.data(), secret.size());
    std::vector<uint8_t> mac;
    const std::string text = std::string(kAlgorithm) + "\n" + stamp + "\n" + Scope(key, stamp) +
                             "\n" + hash;
    for (const std::string& part : {stamp.substr(0, 8), key.region, std::string("s3"),
                                    std::string("aws4_request"), text}) {
        if (!UltraCrypt_Hmac(UltraCryptHashAlgorithm::SHA256, signing, part.data(), part.size(), mac))
            return {};
        signing = UltraCryptSecureBuffer(mac.data(), mac.size());
    }
    return UltraCrypt_ToHex(mac);
}

} // namespace

std::string AwsQuery(std::vector<std::pair<std::string, std::string>> params) {
    for (auto& [name, value] : params) {
        name = UltraNet_UrlEncode(name);
        value = UltraNet_UrlEncode(value);
    }
    std::sort(params.begin(), params.end());
    std::string query;
    for (const auto& [name, value] : params)
        query += (query.empty() ? "" : "&") + name + "=" + value;
    return query;
}

std::string AwsHash(const void* data, std::size_t size) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, data, size, digest)) return {};
    return UltraCrypt_ToHex(digest);
}

std::string AwsHashFile(const std::string& path, int64_t offset, int64_t length) {
    constexpr int64_t kPiece = 1024 * 1024;
    UltraCryptHasher hasher(UltraCryptHashAlgorithm::SHA256);
    if (!hasher.IsValid()) return {};
    std::ifstream in(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    if (!in) return {};
    std::vector<uint8_t> piece;
    for (int64_t done = 0; done < length;) {
        if (UltraNet_ThreadAbortRequested()) return {};
        if (!internal::ReadChunk(in, offset + done, std::min(kPiece, length - done), piece) ||
            piece.empty())
            return {};
        hasher.Update(piece.data(), piece.size());
        done += static_cast<int64_t>(piece.size());
    }
    return UltraCrypt_ToHex(hasher.Final());
}

bool AwsSignRequest(UltraNetHttpRequest& request, const AwsKey& key,
                    const std::string& payloadHash, int64_t now) {
    const std::string stamp = Stamp(now);
    const UrlParts url = PartsOf(request.url);
    request.headers.Remove("Authorization");
    request.headers.Set("x-amz-date", stamp);
    request.headers.Set("x-amz-content-sha256", payloadHash);

    std::map<std::string, std::string> signedHeaders = {{"host", url.host}};
    for (const auto& [name, value] : request.headers.Entries())
        signedHeaders[Lower(name)] = HeaderValue(value);
    std::string lines, names;
    for (const auto& [name, value] : signedHeaders) {
        lines += name + ":" + value + "\n";
        names += (names.empty() ? "" : ";") + name;
    }
    const std::string signature =
            Signature(key, stamp, std::string(MethodOf(request)) + "\n" + url.path + "\n" +
                                          url.query + "\n" + lines + "\n" + names + "\n" + payloadHash);
    if (signature.empty()) return false;
    request.headers.Set("Authorization", std::string(kAlgorithm) + " Credential=" + key.accessKeyId +
                                                 "/" + Scope(key, stamp) + ", SignedHeaders=" + names +
                                                 ", Signature=" + signature);
    return true;
}

std::string AwsPresignUrl(const std::string& url, const AwsKey& key, int64_t seconds, int64_t now) {
    const std::string stamp = Stamp(now);
    const UrlParts parts = PartsOf(url);
    const std::string query = AwsQuery({{"X-Amz-Algorithm", kAlgorithm},
                                        {"X-Amz-Credential", key.accessKeyId + "/" + Scope(key, stamp)},
                                        {"X-Amz-Date", stamp},
                                        {"X-Amz-Expires", std::to_string(seconds)},
                                        {"X-Amz-SignedHeaders", "host"}});
    const std::string signature =
            Signature(key, stamp, "GET\n" + parts.path + "\n" + query + "\nhost:" + parts.host +
                                          "\n\nhost\n" + kAwsUnsignedPayload);
    if (signature.empty()) return {};
    return url + "?" + query + "&X-Amz-Signature=" + signature;
}

} // namespace UltraCloud
