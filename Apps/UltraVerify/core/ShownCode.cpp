// Apps/UltraVerify/core/ShownCode.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "ShownCode.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCrypt/UltraCryptCore.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>

using UltraCanvas::JSONValue;

namespace UltraVerify {

namespace {

constexpr const char* kContext = "ultraverify show v1\n";
constexpr auto kAlgorithm = UltraCryptSignatureAlgorithm::Ed25519;

// What stands after `mark` in an address, up to the next slash, question mark
// or hash; empty without the mark.
std::string PartAfter(const std::string& address, const std::string& mark) {
    const size_t at = address.find(mark);
    if (at == std::string::npos) return {};
    const size_t from = at + mark.size();
    return address.substr(from, address.find_first_of("/?#", from) - from);
}

std::string Trimmed(const std::string& text) {
    const size_t from = text.find_first_not_of(" \t\r\n");
    return from == std::string::npos ? std::string() : text.substr(from, text.find_last_not_of(" \t\r\n") - from + 1);
}

std::string EncodeBase64Url(const std::vector<uint8_t>& data) {
    std::string out = UltraCanvas::Base64Encode(data, false);
    while (!out.empty() && out.back() == '=') out.pop_back();
    std::replace(out.begin(), out.end(), '+', '-');
    std::replace(out.begin(), out.end(), '/', '_');
    return out;
}

} // namespace

bool DecodeBase64Url(const std::string& text, std::vector<uint8_t>& out) {
    static const std::string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    out.clear();
    if (text.size() % 4 == 1) return false;
    uint32_t held = 0;
    int bits = 0;
    for (const char c : text) {
        const size_t value = letters.find(c);
        if (value == std::string::npos) return false;
        held = (held << 6) | static_cast<uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((held >> bits) & 0xFF));
        }
    }
    // The bits left over are nothing: a text with other ones there is another
    // text for the same bytes, and a code has one.
    return (held & ((1u << bits) - 1)) == 0;
}

std::string OrganisationIn(const std::string& scanned) {
    const std::string text = Trimmed(scanned);
    if (text.size() > kLongestCode || text.find("://") == std::string::npos) return {};
    const std::string id = PartAfter(text, "/o/");
    const bool plain = std::all_of(id.begin(), id.end(), [](unsigned char c) { return (c < 128 && std::isalnum(c)) || c == '-' || c == '_'; });
    return plain ? id : std::string();
}

CheckedCode CheckCode(const std::string& scanned, const std::vector<SigningKey>& keys, int64_t now) {
    CheckedCode out;
    std::string code = Trimmed(scanned);
    if (code.size() > 2 * kLongestCode) return out;
    if (const std::string inAddress = PartAfter(code, "/check/"); !inAddress.empty()) code = inAddress;
    const size_t first = code.find('.');
    const size_t last = code.rfind('.');
    if (code.size() > kLongestCode || first == std::string::npos || first == 0 || last == first || last + 1 == code.size() ||
        code.find('.', first + 1) != last) return out;
    const std::string id = code.substr(0, first), signedPart = kContext + code.substr(0, last);
    std::vector<uint8_t> payload, signature;
    if (!DecodeBase64Url(code.substr(first + 1, last - first - 1), payload) || !DecodeBase64Url(code.substr(last + 1), signature)) return out;

    if (keys.empty() || !UltraCrypt_IsSignatureAvailable(kAlgorithm)) {
        out.verdict = Verdict::NoKeys;
        return out;
    }
    const auto key = std::find_if(keys.begin(), keys.end(), [&id](const SigningKey& k) { return k.id == id; });
    if (key == keys.end()) {
        out.verdict = Verdict::UnknownKey;
        return out;
    }
    // Nothing of the payload is read before the signature is right.
    out.verdict = Verdict::Changed;
    if (!UltraCrypt_Verify(kAlgorithm, key->key, signedPart.data(), signedPart.size(), signature)) return out;
    UltraCanvas::JSONParseResult parse;
    const JSONValue said = UltraCanvas::JSON::Parse(std::string(payload.begin(), payload.end()), &parse);
    if (!parse.success || !said.IsObject()) return out;
    static const std::array<const char*, 4> known = {"age_16", "age_18", "identity", "acts"};
    out.what = said.Get("s").GetString();
    out.name = said.Get("n").GetString();
    out.strength = said.Get("l").GetString();
    out.organisation = said.Get("o").GetString();
    out.at = said.Get("t").GetInteger(0);
    out.until = out.at + kShownSeconds;
    if (std::find(known.begin(), known.end(), out.what) == known.end() || out.name.empty() || out.at <= 0) return out;
    const int64_t age = now - out.at;
    out.verdict = age > kShownSeconds ? Verdict::TooOld : age < -kClockAhead ? Verdict::TooEarly : Verdict::Good;
    return out;
}

// ----- the keys on this machine -----

std::string KeysPath() {
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasDataFolder("UltraVerify") / "keys.json");
}

std::vector<SigningKey> LoadKeys(const std::string& path) {
    std::ifstream in(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    UltraCanvas::JSONParseResult parse;
    const JSONValue held = UltraCanvas::JSON::Parse(text, &parse);
    std::vector<SigningKey> out;
    if (!parse.success || !held.IsObject() || !held.Get("keys").IsArray()) return out;
    for (const JSONValue& row : held.Get("keys").GetElements()) {
        SigningKey key{row.Get("kid").GetString(), {}};
        if (!key.id.empty() && DecodeBase64Url(row.Get("key").GetString(), key.key) && key.key.size() == UltraCrypt_GetSignaturePublicKeySize(kAlgorithm)) out.push_back(std::move(key));
    }
    return out;
}

bool SaveKeys(const std::vector<SigningKey>& keys, const std::string& path) {
    JSONValue list = JSONValue::MakeArray();
    for (const SigningKey& key : keys) {
        JSONValue row = JSONValue::MakeObject();
        row.Set("kid", JSONValue(key.id));
        row.Set("key", JSONValue(EncodeBase64Url(key.key)));
        list.Append(std::move(row));
    }
    JSONValue held = JSONValue::MakeObject();
    held.Set("keys", std::move(list));
    const std::string text = UltraCanvas::JSON::Serialize(held, UltraCanvas::JSONSerializeOptions()) + "\n";
    std::error_code ec;
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(path).parent_path(), ec);
    return UltraCanvas::WriteFileAtomically(path, [&text](const std::string& to) {
               std::ofstream out(UltraCanvas::PathFromUtf8(to), std::ios::binary | std::ios::trunc);
               out << text;
               out.close();
               return out ? std::string() : std::string("the keys could not be written");
           }).empty();
}

} // namespace UltraVerify
