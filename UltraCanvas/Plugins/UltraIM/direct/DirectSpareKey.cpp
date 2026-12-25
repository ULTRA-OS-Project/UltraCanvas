// Plugins/UltraIM/direct/DirectSpareKey.cpp
// ChatCube Direct - the spare key: six random words, and the ID's key
// encrypted under them (DirectSpareKey.h says what and why)
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectSpareKey.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCrypt/UltraCryptCore.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int kVersion = 1;
// What a copy of ours records, and the most one is opened with: a copy that
// asks for more was not made here.
constexpr uint32_t kMostPasses = 10;
constexpr uint32_t kMostMemoryKiB = 1024 * 1024;
constexpr uint32_t kLeastMemoryKiB = 8 * 1024;

// What the copy is bound to. A copy made for one device does not open as
// another's, nor one ID's as another's - whatever it says of itself.
std::vector<uint8_t> BoundTo(const std::string& userId, const std::string& deviceId) {
    const std::string bound = "chatcube-spare-key-v1\n" + userId + "\n" + deviceId;
    return std::vector<uint8_t>(bound.begin(), bound.end());
}

bool MakeKey(const std::vector<std::string>& words, UltraCryptKdfParams& params, UltraCryptSecureBuffer& key) {
    std::string passphrase = SparePassphrase(words);
    const UltraCryptSecureBuffer secret(passphrase.data(), passphrase.size());
    UltraCrypt_SecureZero(passphrase.data(), passphrase.size());
    params.outputLength = 32;
    return static_cast<bool>(UltraCrypt_DeriveKeyFromPassword(secret, params, key)) && key.GetSize() == 32;
}

} // namespace

int SpareWordIndex(const std::string& word) {
    // The list is in alphabetical order (bytes: lower-case letters and "-").
    size_t low = 0, high = kSpareWordCount;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        const int order = word.compare(SpareWord(middle));
        if (order == 0) return static_cast<int>(middle);
        if (order < 0) high = middle;
        else low = middle + 1;
    }
    return -1;
}

bool DrawSpareWords(std::vector<std::string>& out) {
    out.clear();
    // Evenly: a number that would favour the list's first words is drawn again.
    constexpr uint32_t kRange = 65536 - (65536 % kSpareWordCount);
    while (out.size() < kSpareWords) {
        std::vector<uint8_t> bytes;
        if (!UltraCrypt_RandomBytes(bytes, 2) || bytes.size() != 2) {
            out.clear();
            return false;
        }
        const uint32_t drawn = (static_cast<uint32_t>(bytes[0]) << 8) | bytes[1];
        if (drawn < kRange) out.emplace_back(SpareWord(drawn % kSpareWordCount));
    }
    return true;
}

bool ReadSpareWords(const std::string& typed, std::vector<std::string>& words, std::string& problem) {
    words.clear();
    problem.clear();
    std::string word;
    const auto end = [&]() {
        if (!word.empty()) words.push_back(word);
        word.clear();
    };
    for (const char c : typed) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isspace(u) || c == ',' || c == ';' || c == '.') end();
        else word += static_cast<char>(std::tolower(u));
    }
    end();
    for (const std::string& one : words) {
        if (SpareWordIndex(one) >= 0) continue;
        problem = "\"" + one + "\" is not one of the words - look at how it is written";
        return false;
    }
    if (words.size() != kSpareWords) {
        problem = "The passphrase has six words - " + std::to_string(words.size()) +
                  (words.size() == 1 ? " was typed" : " were typed");
        return false;
    }
    return true;
}

std::string SparePassphrase(const std::vector<std::string>& words) {
    std::string out;
    for (const std::string& word : words) {
        if (!out.empty()) out += ' ';
        out += word;
    }
    return out;
}

bool ReadSpareKeyNote(const std::string& copy, SpareKeyNote& out) {
    UltraCanvas::JSONParseResult parsed;
    const JSONValue json = UltraCanvas::JSON::Parse(copy, &parsed);
    if (!parsed.success || !json.IsObject() || json["v"].GetInteger(0) != kVersion) return false;
    out.userId = json["user"].GetString();
    out.deviceId = json["device"].GetString();
    out.madeMs = json["made"].GetInteger(0);
    return !out.userId.empty() && !out.deviceId.empty();
}

bool SealSpareKey(const Identity& id, const std::string& deviceId, const std::vector<std::string>& words,
                  int64_t nowMs, std::string& copy, std::string& error) {
    copy.clear();
    if (!id.IsValid() || deviceId.empty() || words.size() != kSpareWords) {
        error = "A spare key is made on the device that holds the ChatCube ID's key";
        return false;
    }
    UltraCryptKdfParams cost = UltraCrypt_RecommendedKdfParams();
    cost.salt.clear();              // a new one, written back
    UltraCryptSecureBuffer key;
    if (!MakeKey(words, cost, key)) {
        error = "The key of the spare copy could not be made";
        return false;
    }
    UltraCryptAeadParams sealing;
    sealing.algorithm = UltraCryptAeadAlgorithm::XChaCha20Poly1305;
    sealing.associatedData = BoundTo(id.userId, deviceId);
    std::vector<uint8_t> ciphertext;
    if (!UltraCrypt_AeadSeal(key, sealing, id.signSecret.Data(), id.signSecret.GetSize(), ciphertext)) {
        error = "The spare copy could not be encrypted";
        return false;
    }
    JSONValue kdf = JSONValue::MakeObject();
    kdf.Set("alg", JSONValue("argon2id"));
    kdf.Set("salt", JSONValue(Base64(cost.salt)));
    kdf.Set("ops", JSONValue(static_cast<int64_t>(cost.iterations)));
    kdf.Set("mem", JSONValue(static_cast<int64_t>(cost.memoryKiB)));
    JSONValue json = JSONValue::MakeObject();
    json.Set("v", JSONValue(static_cast<int64_t>(kVersion)));
    json.Set("user", JSONValue(id.userId));
    json.Set("device", JSONValue(deviceId));
    json.Set("made", JSONValue(nowMs));
    json.Set("kdf", kdf);
    json.Set("n", JSONValue(Base64(sealing.nonce)));
    json.Set("c", JSONValue(Base64(ciphertext)));
    copy = UltraCanvas::JSON::Serialize(json);
    return true;
}

SpareKeyOpened OpenSpareKey(const std::string& copy, const std::string& userId, const std::string& deviceId,
                            const std::vector<std::string>& words, Identity& out) {
    out = Identity();
    UltraCanvas::JSONParseResult parsed;
    const JSONValue json = UltraCanvas::JSON::Parse(copy, &parsed);
    SpareKeyNote note;
    if (!parsed.success || !ReadSpareKeyNote(copy, note) || note.userId != userId || note.deviceId != deviceId)
        return SpareKeyOpened::NotThis;
    const JSONValue& kdf = json["kdf"];
    UltraCryptKdfParams cost;
    cost.salt = FromBase64(kdf["salt"].GetString());
    const int64_t passes = kdf["ops"].GetInteger(0), memory = kdf["mem"].GetInteger(0);
    if (kdf["alg"].GetString() != "argon2id" || cost.salt.size() != UltraCrypt_GetKdfSaltSize() || passes < 1 ||
        passes > kMostPasses || memory < kLeastMemoryKiB || memory > kMostMemoryKiB)
        return SpareKeyOpened::NotThis;
    cost.iterations = static_cast<uint32_t>(passes);
    cost.memoryKiB = static_cast<uint32_t>(memory);
    UltraCryptAeadParams sealing;
    sealing.algorithm = UltraCryptAeadAlgorithm::XChaCha20Poly1305;
    sealing.nonce = FromBase64(json["n"].GetString());
    sealing.associatedData = BoundTo(userId, deviceId);
    const std::vector<uint8_t> ciphertext = FromBase64(json["c"].GetString());
    if (sealing.nonce.size() != UltraCrypt_GetNonceSize(sealing.algorithm) || ciphertext.empty() ||
        words.size() != kSpareWords)
        return ciphertext.empty() ? SpareKeyOpened::NotThis : SpareKeyOpened::WrongWords;
    UltraCryptSecureBuffer key, secret;
    if (!MakeKey(words, cost, key)) return SpareKeyOpened::WrongWords;
    if (!UltraCrypt_AeadOpen(key, sealing, ciphertext.data(), ciphertext.size(), secret))
        return SpareKeyOpened::WrongWords;
    // What was opened is the ID's key when its hash is the ID: that, and not
    // what the copy says of itself, is whose key it is.
    Identity id;
    std::string error;
    if (secret.GetSize() != 64 || !IdentityFromSecret(secret, id, error) || id.userId != userId)
        return SpareKeyOpened::NotThis;
    out = std::move(id);
    return SpareKeyOpened::Yes;
}

} // namespace UltraIMDirect
