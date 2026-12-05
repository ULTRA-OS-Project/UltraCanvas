// Apps/FontFinder/core/FontVerify.h
// What FontFinder trusts: a catalogue whose detached Ed25519 signature
// (catalog.json.sig, 128 hex digits) checks against one of the public keys
// built into FontFinder, and a downloaded file whose SHA-256 is the
// catalogue's. The scheme is the mirror builder's (Server/FontMirror,
// fontmirror/signing.py) and UltraStore's. All of it through UltraCrypt.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace FontFinder {

// The 32-byte Ed25519 public keys a catalogue may be signed with.
using PublicKeys = std::vector<std::vector<uint8_t>>;

// A public key from its 64 hex digits (whitespace around them ignored).
bool ParsePublicKeyHex(const std::string& hex, std::vector<uint8_t>& key);

// The exact bytes of catalog.json against the bytes of catalog.json.sig
// (hex, or the raw 64 bytes). false, with a sentence a person reads in
// `error`, when the signature is malformed or no key accepts it.
bool VerifyCatalogSignature(const std::string& catalogBytes, const std::string& signatureFileBytes,
                            const PublicKeys& keys, std::string& error);

// Lower-case hex SHA-256 of bytes, and of a file (UTF-8 path); "" when the
// file cannot be read or UltraCrypt has no backend.
std::string Sha256Hex(const std::string& bytes);
std::string Sha256HexOfFile(const std::string& path);

// Two hex digests equal, compared in constant time.
bool HashMatches(const std::string& a, const std::string& b);

} // namespace FontFinder
