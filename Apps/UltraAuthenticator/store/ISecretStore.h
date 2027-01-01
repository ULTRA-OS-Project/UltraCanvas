// Apps/UltraAuthenticator/store/ISecretStore.h
// The interface secrets are read and written through.
//
// This exists to be replaced. UltraVault is the designated system-wide
// credential store for ULTRA OS, and shaping this interface like its
// Put/Get/Delete/List surface means the swap is a constructor change rather
// than a rewrite of the app.
//
// UltraVault v0.1 (UltraCanvas/include/UltraVault/UltraVault.h) has since
// landed, and its File backend rests on the same UltraCrypt primitives this
// store does. It is not yet a drop-in for an authenticator, for two reasons
// worth writing down rather than rediscovering:
//
//  - `UltraVault::SecretValue` carries a plain `std::vector<uint8_t>`, so a
//    retrieved secret is copied into unzeroized heap memory. TOTP seeds are
//    the second factor itself and must not leave an UltraCryptSecureBuffer.
//  - Its lifecycle is process-global and idempotent per process. An
//    authenticator has to lock and unlock its own vault independently of
//    whatever another module (UltraAI resolving apiKeyVaultRef, say) has open.
//
// Both are addressable in UltraVault; until they are, EncryptedFileStore
// stays the implementation behind this interface.
//
// Every value is an UltraCryptSecureBuffer: implementations must never take or
// hand back a secret in a std::string.
//
// Version: 0.2.0 - StoreResult::message is what the person reads
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ISECRETSTORE_H
#define ISECRETSTORE_H

#include "UltraCrypt/UltraCryptCore.h"

#include <string>
#include <vector>

namespace UltraCanvas {
namespace Authenticator {

enum class StoreResultCode : uint8_t {
    Ok,
    NotOpen,               // no vault is open
    AlreadyExists,         // Create() against an existing file
    NotFound,              // no entry under that key
    AuthenticationFailed,  // wrong password, or the file was altered
    InvalidArgument,
    Corrupt,               // malformed container (distinct from tampering)
    IoError,
    BackendUnavailable,    // built without a crypto backend
    TooManyAttempts,       // unlock refused until the back-off delay elapses
    InternalError
};

struct StoreResult {
    StoreResultCode code = StoreResultCode::InternalError;
    bool success = false;
    std::string message;   // a sentence for the person, in their language; never contains secret material

    operator bool() const { return success; }

    static StoreResult Ok();
    static StoreResult Error(StoreResultCode code, const std::string& message);
};

class ISecretStore {
public:
    virtual ~ISecretStore() = default;

    virtual bool IsOpen() const = 0;

    // Inserts or replaces. Implementations persist before returning success:
    // an authenticator that loses a just-added account has failed at its job.
    virtual StoreResult Put(const std::string& key,
                            const UltraCryptSecureBuffer& value) = 0;

    virtual StoreResult Get(const std::string& key,
                            UltraCryptSecureBuffer& outValue) const = 0;

    virtual StoreResult Delete(const std::string& key) = 0;

    // Moves an entry to a new key, optionally rewriting its value, as one
    // operation. This is on the interface rather than left to callers because
    // the obvious composition — Put under the new key, then Delete the old —
    // has a window in which a crash leaves the same secret under both keys.
    // Implementations must apply both halves to a single persisted state, and
    // must leave the store unchanged if the write fails.
    //
    // Renaming an account is the reason this exists: the label lives inside
    // the stored otpauth:// URI *and* determines the key, so a rename changes
    // both at once.
    virtual StoreResult Replace(const std::string& oldKey,
                                const std::string& newKey,
                                const UltraCryptSecureBuffer& newValue) = 0;

    // Keys only — never values. Listing must not materialise secrets.
    virtual StoreResult List(std::vector<std::string>& outKeys) const = 0;

    virtual size_t Count() const = 0;
};

} // namespace Authenticator
} // namespace UltraCanvas

#endif // ISECRETSTORE_H
