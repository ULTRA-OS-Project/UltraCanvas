// core/UltraCrypt/UltraCryptKem.cpp
// Key encapsulation (UltraCryptCore.h, "Key encapsulation"): ML-KEM-768 of
// FIPS 203 through the vendored mlkem-native, with UltraCrypt's random numbers
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCrypt/UltraCryptCore.h"
#include "UltraCryptMlKem.h"

#include <utility>

namespace {

constexpr size_t kPublicBytes = MLKEM768_PUBLICKEYBYTES;
constexpr size_t kSecretBytes = MLKEM768_SECRETKEYBYTES;
constexpr size_t kCiphertextBytes = MLKEM768_CIPHERTEXTBYTES;
constexpr size_t kSharedBytes = MLKEM768_BYTES;
constexpr size_t kSeedBytes = 2 * MLKEM768_SYMBYTES;      // d and z of FIPS 203

bool Known(UltraCryptKemAlgorithm algorithm) {
    return algorithm == UltraCryptKemAlgorithm::MLKEM768;
}

UltraCryptResult Unknown() {
    return UltraCryptResult::Error(UltraCryptResultCode::NotSupported, "unknown key encapsulation algorithm");
}

} // namespace

size_t UltraCrypt_GetKemPublicKeySize(UltraCryptKemAlgorithm algorithm)    { return Known(algorithm) ? kPublicBytes : 0; }
size_t UltraCrypt_GetKemSecretKeySize(UltraCryptKemAlgorithm algorithm)    { return Known(algorithm) ? kSecretBytes : 0; }
size_t UltraCrypt_GetKemCiphertextSize(UltraCryptKemAlgorithm algorithm)   { return Known(algorithm) ? kCiphertextBytes : 0; }
size_t UltraCrypt_GetKemSharedSecretSize(UltraCryptKemAlgorithm algorithm) { return Known(algorithm) ? kSharedBytes : 0; }
size_t UltraCrypt_GetKemSeedSize(UltraCryptKemAlgorithm algorithm)         { return Known(algorithm) ? kSeedBytes : 0; }

UltraCryptResult UltraCrypt_KemKeyPairFromSeed(UltraCryptKemAlgorithm algorithm,
                                               const UltraCryptSecureBuffer& seed,
                                               std::vector<uint8_t>& outPublicKey,
                                               UltraCryptSecureBuffer& outSecretKey) {
    if (!Known(algorithm)) return Unknown();
    if (seed.GetSize() != kSeedBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidKeySize, "the seed must be 64 bytes");
    std::vector<uint8_t> pk(kPublicBytes, 0);
    UltraCryptSecureBuffer sk(kSecretBytes);
    if (sk.GetSize() != kSecretBytes || ultracrypt_mlkem768_keypair_derand(pk.data(), sk.Data(), seed.Data()) != 0)
        return UltraCryptResult::Error(UltraCryptResultCode::InternalError, "key pair generation failed");
    outPublicKey = std::move(pk);
    outSecretKey = std::move(sk);
    return UltraCryptResult::Ok();
}

UltraCryptResult UltraCrypt_GenerateKemKeyPair(UltraCryptKemAlgorithm algorithm,
                                               std::vector<uint8_t>& outPublicKey,
                                               UltraCryptSecureBuffer& outSecretKey) {
    if (!Known(algorithm)) return Unknown();
    UltraCryptSecureBuffer seed;
    if (auto random = UltraCrypt_RandomSecureBuffer(kSeedBytes, seed); !random) return random;
    return UltraCrypt_KemKeyPairFromSeed(algorithm, seed, outPublicKey, outSecretKey);
}

UltraCryptResult UltraCrypt_KemEncapsulate(UltraCryptKemAlgorithm algorithm,
                                           const std::vector<uint8_t>& theirPublicKey,
                                           std::vector<uint8_t>& outCiphertext,
                                           UltraCryptSecureBuffer& outSharedSecret) {
    if (!Known(algorithm)) return Unknown();
    if (theirPublicKey.size() != kPublicBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidKeySize, "public key must be 1184 bytes");
    UltraCryptSecureBuffer coins;
    if (auto random = UltraCrypt_RandomSecureBuffer(MLKEM768_SYMBYTES, coins); !random) return random;
    std::vector<uint8_t> ciphertext(kCiphertextBytes, 0);
    UltraCryptSecureBuffer shared(kSharedBytes);
    if (shared.GetSize() != kSharedBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InternalError, "out of memory");
    const int r = ultracrypt_mlkem768_enc_derand(ciphertext.data(), shared.Data(), theirPublicKey.data(), coins.Data());
    if (r == MLK_ERR_INVALID_PK)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidArgument, "not a valid ML-KEM-768 public key");
    if (r != 0) return UltraCryptResult::Error(UltraCryptResultCode::InternalError, "encapsulation failed");
    outCiphertext = std::move(ciphertext);
    outSharedSecret = std::move(shared);
    return UltraCryptResult::Ok();
}

UltraCryptResult UltraCrypt_KemDecapsulate(UltraCryptKemAlgorithm algorithm,
                                           const UltraCryptSecureBuffer& mySecretKey,
                                           const std::vector<uint8_t>& ciphertext,
                                           UltraCryptSecureBuffer& outSharedSecret) {
    if (!Known(algorithm)) return Unknown();
    if (mySecretKey.GetSize() != kSecretBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidKeySize, "secret key must be 2400 bytes");
    if (ciphertext.size() != kCiphertextBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidArgument, "ciphertext must be 1088 bytes");
    UltraCryptSecureBuffer shared(kSharedBytes);
    if (shared.GetSize() != kSharedBytes)
        return UltraCryptResult::Error(UltraCryptResultCode::InternalError, "out of memory");
    const int r = ultracrypt_mlkem768_dec(shared.Data(), ciphertext.data(), mySecretKey.Data());
    if (r == MLK_ERR_INVALID_SK)
        return UltraCryptResult::Error(UltraCryptResultCode::InvalidArgument, "not a valid ML-KEM-768 secret key");
    if (r != 0) return UltraCryptResult::Error(UltraCryptResultCode::InternalError, "decapsulation failed");
    outSharedSecret = std::move(shared);
    return UltraCryptResult::Ok();
}
