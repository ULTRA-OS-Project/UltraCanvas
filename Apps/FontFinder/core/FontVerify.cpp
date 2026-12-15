// Apps/FontFinder/core/FontVerify.cpp
// See FontVerify.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontVerify.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraCrypt/UltraCryptCore.h"

#include <cctype>

namespace FontFinder {

using UltraCanvas::Tr;

namespace {

const auto kAlgorithm = UltraCryptSignatureAlgorithm::Ed25519;

std::string Trim(const std::string& s) {
    const size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string Lower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

} // namespace

bool ParsePublicKeyHex(const std::string& hex, std::vector<uint8_t>& key) {
    const std::string trimmed = Trim(hex);
    std::vector<uint8_t> bytes;
    if (trimmed.size() != 64 || !UltraCrypt_FromHex(trimmed, bytes) || bytes.size() != 32) return false;
    key = std::move(bytes);
    return true;
}

bool VerifyCatalogSignature(const std::string& catalogBytes, const std::string& signatureFileBytes,
                            const PublicKeys& keys, std::string& error) {
    error.clear();
    if (!UltraCrypt_IsAvailable()) {
        error = Tr("This FontFinder was built without the cryptography that checks the font list.");
        return false;
    }
    if (keys.empty()) {
        error = Tr("This FontFinder trusts no key to check the font list with.");
        return false;
    }
    std::vector<uint8_t> signature;
    const size_t raw = UltraCrypt_GetSignatureSize(kAlgorithm);
    if (signatureFileBytes.size() == raw) {
        signature.assign(signatureFileBytes.begin(), signatureFileBytes.end());
    } else {
        const std::string trimmed = Trim(signatureFileBytes);
        if (trimmed.size() != raw * 2 || !UltraCrypt_FromHex(trimmed, signature) || signature.size() != raw) {
            error = Tr("The font list's signature could not be read.");
            return false;
        }
    }
    for (const auto& key : keys) {
        if (key.size() != UltraCrypt_GetSignaturePublicKeySize(kAlgorithm)) continue;
        if (UltraCrypt_Verify(kAlgorithm, key, catalogBytes.data(), catalogBytes.size(), signature)) return true;
    }
    error = Tr("The font list is not signed by a key FontFinder trusts, so it was not used.");
    return false;
}

std::string Sha256Hex(const std::string& bytes) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, bytes.data(), bytes.size(), digest)) return {};
    return UltraCrypt_ToHex(digest);
}

std::string Sha256HexOfFile(const std::string& path) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256, path, digest)) return {};
    return UltraCrypt_ToHex(digest);
}

bool HashMatches(const std::string& a, const std::string& b) {
    const std::string x = Lower(a), y = Lower(b);
    if (x.size() != 64 || y.size() != 64) return false;
    return UltraCrypt_ConstantTimeEquals(x.data(), x.size(), y.data(), y.size());
}

} // namespace FontFinder
