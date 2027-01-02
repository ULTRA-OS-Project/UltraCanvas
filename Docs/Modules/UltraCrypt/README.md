# UltraCrypt — Cryptographic Services for ULTRA OS

**Status:** Stages 1, 2 and 5 implemented and under test; stages 3 and 4 in
progress (§8).
**Version:** 0.4.0
**Author:** UltraCanvas Framework / ULTRA OS
**Last Modified:** 2026-12-31

UltraCrypt is the cryptographic module of the ULTRA OS / UltraCanvas
framework: the single place where hashing, message authentication,
authenticated encryption, digital signatures, key derivation and secure
random generation are implemented, so that no application, plugin or sibling
module ever has to write its own.

It follows the same rules as UltraNet and UltraDatabase — clear structure,
names understandable from the name itself, `UltraCryptResult` from every
blocking operation, and a backing library that is completely wrapped so it
can be replaced without affecting callers.

This document specifies **what UltraCrypt must provide and why** (§1–2), the
**backend decision** and how it was reached (§3), and the **public surface**
(§5).

**Implemented so far** — `UltraCanvas/{include,core}/UltraCrypt/`, backed by
libsodium, covered by `Tests/UltraCryptTests.cpp`:
`UltraCryptSecureBuffer`, `UltraCrypt_SecureZero`,
`UltraCrypt_ConstantTimeEquals`, the random family, SHA-1 (legacy-gated) and
SHA-256/512 (one-shot, streaming and file), HMAC-SHA-1/256/512, AEAD
(XChaCha20-Poly1305 plus the hardware-gated AES-256-GCM interop path),
Argon2id key derivation (one lane through libsodium; more - what files
written elsewhere record, LibreOffice's ODF 1.4 encryption 4 - through the
module's own RFC 9106 implementation on libsodium's BLAKE2b,
`UltraCryptArgon2.cpp`, checked against libargon2), HKDF-SHA-256/512, Ed25519 signatures (§5.8),
X25519 key agreement (§5.8.1), ML-KEM-768 key encapsulation (§5.8.2, on the
vendored mlkem-native),
AES-128/192/256-CBC and -CTR, AES-GCM decryption on the same portable AES
(`UltraCrypt_AesGcmDecrypt`, every CPU, the GCM specification's vectors) and
PBKDF2-HMAC-SHA-256/512 (and -SHA-1, legacy-gated) for foreign
formats (§5.9, §5.10), and X.509 certificates with their trust check, CMS
signed and enveloped data and PKCS #12 (§5.11) - the one part on a second,
optional backend, OpenSSL 3, since libsodium has nothing of public-key
infrastructure.
(The RFC 4648 Base32/Base64
codecs live in UltraCanvasUtils, §5.7; UltraCrypt keeps only the secure-buffer
Base32 decoder.) First consumer: the UCD document encryption envelope
(`UltraCanvas/Plugins/Documents/UCDCryptoEnvelope.{h,cpp}`, tested by
`Tests/UCDCryptoEnvelopeTests.cpp`), which replaced the broken encryption
described in §1.1.

Everything UltraAuthenticator's OTP engine needs — `UltraCrypt_Hmac` with
SHA-1/256/512, and `UltraCrypt_Base32Decode` yielding a secure buffer — is
therefore in place.

**Notes on two of these.** SHA-1 is vendored (~150 lines in
`UltraCryptCore.cpp`) because libsodium omits it; `UltraCrypt_Hash` refuses it
unless `UltraCryptHashOptions::allowLegacy` is set, while `UltraCrypt_Hmac`
accepts it freely since HMAC-SHA-1 is sound and TOTP requires it. Two callers
set `allowLegacy`, each for a password hash and key derivation, which SHA-1's
collisions do not reach: the reader of password-protected Office files
(`UltraCanvasOfficeEncryption.cpp`), because Office 2010 derives its keys with
SHA-1, and the reader of password-protected OpenDocument files
(`UltraCanvasOdfEncryption.cpp`), because ODF's PBKDF2 is HMAC-SHA-1 -
`UltraCrypt_DeriveKeyPbkdf2` takes SHA-1 only with `allowLegacy`, and checks
it against RFC 6070. Office's writer uses SHA-512 and nothing writes ODF
encryption, so nothing UltraCanvas writes depends on SHA-1. HKDF is
built on the HMAC primitives rather than libsodium's `crypto_kdf_hkdf_*`,
which only exists from 1.0.19 — the current Ubuntu LTS ships 1.0.18. AES is
vendored too (`UltraCryptAes.cpp`, ~470 lines), because libsodium has no AES
block cipher at all: it is bitsliced and constant-time, so the reasoning that
kept AES-GCM out of this module's own formats (§3.4) — that a table-driven
software AES leaks its key through the cache — does not apply to it.

**On a second backend:** X.509 and CMS (§5.11), on OpenSSL 3's libcrypto,
for S/MIME (UltraMail) and anything else the public-key infrastructure
reaches. Optional: without OpenSSL 3 those calls answer
`BackendUnavailable`, the rest of the module is unaffected.
BLAKE3-256, once listed as optional, has been dropped altogether (§9).

---

## 1. Why this module exists

Before this module there was **no sanctioned way for UltraCanvas code to
compute a hash, an HMAC, derive a key, or encrypt a blob.** Outside vendored
third-party code, only three files in the repository touched a crypto
library, and all three were TLS backends doing TLS.

The result was that every component needing cryptography had independently
hand-rolled one, reached around the rules, or stalled at design stage. The
last column says where each stands now:

| Consumer | Requires | State today |
|---|---|---|
| **UCD file format v2** ([spec](../../UltraCanvas/UCD-FileFormat-v2.md) §4.3–4.4) | XChaCha20-Poly1305, Argon2id, HKDF-SHA256, SHA-256, CSPRNG (file UUID, salts, nonces) | Was fully specified with **none of the primitives in existence**. Now implemented as far as the container and its password protection: sections sealed with XChaCha20-Poly1305 under an Argon2id key (`UltraCanvasUCDContainer.h`, `UCDContainerTest`). SuperVault (§4.4) is still to come |
| **UltraCanvasDocument** (UCD v1 encryption) | AEAD + password KDF | **Resolved** — the cryptography is `UCDCryptoEnvelope`, on UltraCrypt; the v1 document code itself has since been removed. See §1.1 for what it was |
| **AnchorPoint** | SHA-256 file integrity | ✅ Migrated. `Apps/AnchorPoint/net/Sha256.h` has been deleted; `Protocol.cpp` hashes through `UltraCrypt_HashFile` |
| **UltraVault** ([design](../../../UltraAI/Docs/UltraVault.md)) | AEAD + password KDF for its file-backed fallback backend | Was a design document only. v0.1 has shipped with a Memory and a File backend, the file sealed with XChaCha20-Poly1305 under an Argon2id key; native keyring backends are still planned |
| **UltraDatabase** | At-rest encryption | ✅ Done for SQLite: every page of the database, its WAL and its journal sealed with XChaCha20-Poly1305 (`UltraDatabaseEncryption.h`) |
| **UltraAuthenticator** ([investigation](../../UltraAuthenticator/UltraAuthenticator-Investigation.md)) | HMAC-SHA-1/256/512, CSPRNG, AEAD, KDF, constant-time compare, secure memory | ✅ Unblocked and built on UltraCrypt: the OTP engine (since moved here, §5.13), its vault, its account layer and the application |

Six consumers, one missing service. That was the case for building it once.

### 1.1 What the absence already produced

`UltraCanvas/Plugins/Documents/UltraCanvasDocument.cpp` is the cautionary
example. (The file was removed on 2026-11-18 - see the end of this section;
what follows describes it as it was.) Its `EncryptData` / `DecryptData` are guarded by
`#ifdef ULTRACANVAS_USE_OPENSSL`, **a macro no build file anywhere defines**.
The branch that actually compiles is:

```cpp
// Fallback - no encryption
output = input;
return true;
```

So `Save()` with a password writes a header claiming `AES256` over entirely
plaintext content, and `Load()` accepts *any* password. With the macro defined
it is worse, not better: the line appending the ciphertext is commented out
(output would contain only the IV, destroying the document) and `DecryptData`
never assigns its output — both still returning `true`. Supporting routines
are independently unsound: a single SHA-256 round used as a password hash with
a `std::hash<std::string>` fallback, `std::mt19937` for salt generation, and
PBKDF2 at 10 000 iterations with the salt taken from the IV.

**That file was not in the CMake source list, so this was dormant code and
never a shipping vulnerability** — it must not be reported as one. Its
relevance is diagnostic: it is exactly what a missing shared API produces.
Plausible, well-intentioned security code that silently does nothing.

**Resolved.** The cryptography now lives in
`UltraCanvas/Plugins/Documents/UCDCryptoEnvelope.{h,cpp}`, which depends only
on UltraCrypt and is therefore compiled and unit-tested on its own
(`Tests/UCDCryptoEnvelopeTests.cpp`) rather than reviewed by eye.
`UltraCanvasDocument::EncryptData` / `DecryptData` became thin adapters over
it, `SetPassword` / `VerifyPassword` used Argon2id with a constant-time
comparison instead of a bare SHA-256 with a `std::hash` fallback, and
`GeneratePasswordHash` / `GenerateSalt` went. Every regression test in that
suite fails against the old implementation.

Two caveats stated plainly:

1. `UltraCanvasDocument.{h,cpp}` **never compiled**, for reasons unrelated
   to cryptography — it referenced undeclared types (`UCComponentData` before
   its definition, an `UltraCanvasWindow` the framework does not have),
   defined `GetCurrentDateTime` twice and included a JSON library the build
   does not carry: 11 errors in the header and 88 in the source when it was
   last tried. It was never in the build, so the crypto changes inside it
   were verified by inspection alone, and the pair was **removed on
   2026-11-18**. What remains is what was verified by tests: the envelope,
   which UltraAuthenticator's account export uses as well.
2. Because the old code never produced ciphertext, **no readable encrypted
   `.ucd` file can exist**, so the new envelope carries no backward-compatibility
   burden and none is implemented.

---

## 2. Scope

**In scope** — data-at-rest and data-integrity primitives: hashing, HMAC,
authenticated encryption (AEAD), digital signatures (Ed25519), password-based
and key-derivation functions, cryptographically secure random generation,
constant-time comparison, and secure (zeroizing) memory; and, for formats the
world defined, X.509 certificates and CMS (§5.11): what S/MIME is made of.

**Out of scope:**

- **Transport security.** TLS stays in UltraNet, per-platform and OS-native.
  UltraCrypt never opens a socket, and a TLS connection's certificate is the
  platform's TLS to check; UltraCrypt checks certificates as data - a signed
  message's signer, a recipient's key (§5.11).
- **Credential storage and policy.** That is UltraVault's job; UltraVault
  *consumes* UltraCrypt for its file-backed fallback backend.
- **Protocol-level constructions** (the UCD envelope, SuperVault's request
  flow). Those live in their consumers and are built *from* these
  primitives. The one exception is one-time passwords (§5.13): HOTP / TOTP
  and the `otpauth://` link moved in from UltraAuthenticator once a second
  program - ChatCube's sign-in - had to check the codes the first one shows.

---

## 3. The backend decision — this needs a ruling before implementation

**Correction to an earlier assumption:** it is *not* true that OpenSSL is
already linked on every platform. `master_dependencies.yaml` states the policy
explicitly — *"UltraNet uses whichever TLS backend libcurl was built against;
we never call OpenSSL directly … OpenSSL is only an explicit dependency on
Linux"* — and `UltraCanvas/CMakeLists.txt:1407` confirms it: `OpenSSL::SSL` /
`OpenSSL::Crypto` are linked under `ULTRACANVAS_PLATFORM STREQUAL "Linux"`
only. Windows links `secur32`/`crypt32` (Schannel); macOS links
`Security.framework` (SecureTransport).

So there is no free ride. §3.1 lists what has to be covered; §3.2 and §3.3
compare the candidates against it; §3.4 explains what actually separates them.

> **Ruling (2026-08-10):** UCD v2 is our own format, so it does not need to
> offer a menu of algorithms — it should use the single best one. That
> decision has been taken (§3.5) and it removes two of the three things that
> made this a close call. The analysis in §3.1–3.4 is kept as the record of
> *why*; §3.7 records why the OS-native route was rejected.

### 3.1 What the backend must supply

Derived from the consumer table in §1 — nothing here is speculative:

| # | Primitive | Required by |
|---|---|---|
| 1 | SHA-256 | AnchorPoint, UCD `SVLT` creation hash, UCD section checksums |
| 2 | SHA-512 | TOTP SHA-512 variant |
| 3 | SHA-1 (HMAC use only) | TOTP issuer compatibility — the default TOTP algorithm |
| 4 | HMAC-SHA-1 / -256 / -512 | UltraAuthenticator (RFC 4226/6238) |
| 5 | AES-256-GCM | UCD v2 encryption type 1 |
| 6 | ChaCha20-Poly1305 | UCD v2 encryption type 2 |
| 7 | Argon2id | UCD v2 recommended KDF, UltraVault, authenticator store |
| 8 | PBKDF2-HMAC-SHA256 | UCD v2 fallback KDF |
| 9 | HKDF-SHA256 | UCD v2 §4.4 SuperVault subkey derivation |
| 10 | ~~BLAKE3-256~~ | **Dropped** (§9): the UCD v2 `SVLT` hash algorithm field is SHA-256 only |
| 11 | CSPRNG | Salts, nonces, file UUIDs |
| 12 | Constant-time compare | Every MAC/tag check |
| 13 | Secure memory (zeroize, page-lock) | Authenticator seeds, vault master keys |

### 3.2 Algorithm coverage

Assessed against the versions **actually packaged on the current Ubuntu LTS**
(24.04), since that is what a build will link by default:
OpenSSL 3.0.13, libsodium 1.0.18, mbedTLS 2.28.8.

| # | Primitive | OpenSSL 3.0 | libsodium 1.0.18 | mbedTLS 2.28 |
|---|---|---|---|---|
| 1 | SHA-256 | ✅ | ✅ | ✅ |
| 2 | SHA-512 | ✅ | ✅ | ✅ |
| 3 | SHA-1 | ✅ | ❌ deliberately omitted — **vendored, ~150 lines** | ✅ |
| 4 | HMAC-SHA-1/256/512 | ✅ | ⚠️ SHA-256/512 only | ✅ |
| 5 | AES-256-GCM | ✅ **portable software impl** | ⚠️ **AES-NI hardware only** | ✅ **portable software impl** |
| 6 | ChaCha20-Poly1305 | ✅ | ✅ (+ XChaCha20) | ✅ |
| 7 | Argon2id | ❌ **needs OpenSSL 3.2+** | ✅ native | ❌ |
| 8 | PBKDF2-HMAC-SHA256 | ✅ | ❌ (offers scrypt instead) | ✅ |
| 9 | HKDF-SHA256 | ✅ | ⚠️ dedicated API is 1.0.19+ — **built on HMAC** | ✅ |
| 10 | ~~BLAKE3-256~~ (dropped, §9) | ❌ | ❌ | ❌ |
| 11 | CSPRNG | ✅ `RAND_bytes` | ✅ `randombytes_buf` | ✅ CTR-DRBG |
| 12 | Constant-time compare | ✅ `CRYPTO_memcmp` | ✅ `sodium_memcmp` | ✅ |
| 13 | Secure memory | ⚠️ `OPENSSL_cleanse`; secure heap is opt-in and awkward | ✅ **best in class** — `sodium_malloc` (guard pages), `sodium_mlock`, `sodium_memzero` | ❌ none |

### 3.3 Practical and operational comparison

| Dimension | OpenSSL | libsodium | mbedTLS |
|---|---|---|---|
| Licence | Apache-2.0 | ISC | Apache-2.0 |
| Approx. added size (static) | ~4–5 MB | **~300 KB** | ~1 MB |
| Present on Linux today | ✅ already linked for UltraNet | ❌ new | ❌ new |
| Present on Windows today | ❌ **none** — Schannel is used | ❌ new | ❌ new |
| Present on macOS today | ❌ **none** — SecureTransport is used | ❌ new | ❌ new |
| Effect on documented TLS policy | ⚠️ contradicts "OS-native on Win/macOS" | ✅ none — different concern | ✅ none |
| Cross-platform byte-identical results | ✅ | ✅ | ✅ |
| API surface to wrap | Very large, many legacy traps | Small, misuse-resistant by design | Moderate |
| Hardware assumptions | none | **requires AES-NI for AES-GCM** | none |
| Distro packaging | universal | universal | universal |

### 3.4 Reading the tables — what actually separates them

The tables look close because each candidate covers most of the list. The
decision turns on **two specific cells**, not on the totals.

**First: nobody gives you Argon2id from a system library.** Ubuntu 24.04 LTS
ships OpenSSL **3.0.13**, and OpenSSL only gained an Argon2 KDF in **3.2**.
Debian 12 is likewise on 3.0. So "just use OpenSSL" does *not* deliver the KDF
that UCD v2 names as its recommendation — it would still need a vendored
Argon2 (the reference implementation is packaged as `libargon2-dev`, ~2k
lines, CC0/Apache-2.0), or a bump to a vendored OpenSSL 3.2+, which is a very
large thing to vendor. libsodium is the only candidate with Argon2id built in,
because libsodium is where the reference implementation is best maintained.

**Second: libsodium's AES-256-GCM is hardware-gated.** libsodium ships no
software fallback for AES-GCM — `crypto_aead_aes256gcm_is_available()` returns
false on any CPU without AES-NI (or the ARMv8 crypto extensions). OpenSSL and
mbedTLS both include portable constant-time software implementations.

That second point lands squarely on ULTRA OS's stated hardware target —
*"affordable hardware, from ARM and RISC-V to x86."* ARMv8 crypto extensions
are **optional**, and a number of popular SBCs omit them; RISC-V's scalar
crypto extension is newer still and rare in shipping silicon. On such a
machine, a UCD file written elsewhere with encryption type 1 (AES-256-GCM)
would simply **not open** — which destroys the "one format, opens everywhere"
property that motivated picking a single portable library in the first place.
*(The exact SBC list should be confirmed on the actual target hardware before
this is treated as settled; the general point — that the extension is optional
and frequently absent — is not in doubt.)*

**Everything else on the list is cheap to repair, and these two are not
symmetric in cost:**

| Gap | Repair | Risk |
|---|---|---|
| OpenSSL: no Argon2id | link/vendor the reference `libargon2` | Low — well-trodden, RFC 9106 vectors |
| OpenSSL: weak secure memory | implement `UltraCryptSecureBuffer` over `mlock`/`VirtualLock` + explicit wipe (~80 lines) | Low |
| libsodium: no SHA-1 | vendor a SHA-1 compression function (~150 lines), HMAC path only | Low — FIPS 180-4 vectors |
| libsodium: no PBKDF2 | implement over its HMAC (~40 lines) | Low — RFC 6070 vectors |
| libsodium: no SHA-384 | **drop it** — no consumer needs it (it was speculative in §5.2) | None |
| libsodium: HKDF in 1.0.18 | implement over HMAC-SHA256 (~30 lines) | Low — RFC 5869 vectors |
| **libsodium: no software AES-GCM** | **write or vendor a constant-time AES-GCM** | **High — precisely the thing that must never be hand-rolled; vendoring one means shipping a second crypto library** |
| any: no BLAKE3 | **dropped from the spec** — `SVLT` hash algorithm is SHA-256 only | None |

PBKDF2, HKDF and SHA-1 are all safe to implement given a correct HMAC — they
are constructions *over* a primitive, with official test vectors, not new
primitives. AES-GCM is not in that category.

### 3.5 Decision

**Cipher: XChaCha20-Poly1305, alone. KDF: Argon2id, alone. Backend: libsodium.**

UCD v2 previously listed AES-256-GCM, ChaCha20-Poly1305 and a SuperVault mode
as three "encryption types", with Argon2id and PBKDF2 as two KDFs. Since the
format is ours and unshipped, that menu buys nothing and costs every reader a
code path. It is replaced by one cipher and one KDF; the header field at offset
16 now selects the **key source** (none / password / SuperVault) rather than an
algorithm, and algorithm agility lives in the format version number.

**Why XChaCha20-Poly1305 is the best single choice:**

- **It is constant-time in portable software.** No hardware dependency, so it
  behaves identically on x86, on ARM without the optional crypto extensions,
  and on RISC-V — the full range ULTRA OS targets. AES in software is either
  slow or timing-vulnerable; that is the whole reason the ChaCha family exists.
- **Its 192-bit nonce makes random nonces safe outright.** UCD gives every
  encrypted section a fresh random nonce. At 96 bits (what AES-GCM and IETF
  ChaCha20-Poly1305 use) random generation carries a birthday bound that a
  long-lived key would eventually meet, which is exactly the kind of subtle
  accounting that goes wrong years later. At 192 bits the concern disappears,
  and with it the need for any counter or collision bookkeeping in the writer.
- **It is fast without acceleration** — typically faster than software AES on
  the low-cost boards in question.
- Nonce-reuse catastrophe is the top practical failure mode of both GCM and
  Poly1305 constructions; the widest nonce available is the cheapest possible
  insurance against it.

AES-256-GCM is retained in the *module* (hardware-gated, for reading foreign
data), but nothing UltraCanvas writes will use it.

**Why the ruling settles the backend question.** The two objections to
libsodium in §3.4 were its lack of software AES-GCM and its lack of PBKDF2.
With one cipher and one KDF, neither is required any more:

| Earlier gap | Status after the ruling |
|---|---|
| No software AES-GCM (rows 5) | **Moot** — UltraCanvas never writes AES-GCM |
| No PBKDF2 (row 8) | **Moot** — Argon2id is the only KDF |
| No SHA-384 | Dropped — no consumer needs it |
| No SHA-1 | Still needed for TOTP; ~150 lines, HMAC path only, FIPS 180-4 vectors |
| HKDF only in 1.0.19+ | ~30 lines over HMAC-SHA-256, RFC 5869 vectors |

What remains is two small, well-vectored constructions over a correct HMAC.
Against that, libsodium supplies the only native Argon2id, XChaCha20-Poly1305
as a first-class primitive, the best secure-memory support of any candidate
(`sodium_malloc` guard pages, `sodium_mlock`, `sodium_memzero` — which the
authenticator and UltraVault genuinely need), a ~300 KB footprint against
OpenSSL's ~4–5 MB, and no disturbance to the Windows/macOS TLS policy.

mbedTLS and OpenSSL were the right answers only under the assumption that
portable AES-GCM was mandatory. It is not, so libsodium wins on every
remaining axis.

### 3.6 Consequent changes

Recorded here because they follow from §3.5 rather than being open questions:

1. **UCD v2 spec updated** — offset 16 becomes *key source* (`0` none, `1`
   password/Argon2id, `2` SuperVault); §4.3 fixes the cipher at
   XChaCha20-Poly1305 with the section header as associated data; §4.4's
   SuperVault path uses the same cipher; `SECU` now stores Argon2id cost
   parameters rather than a bare iteration count.
2. **`UltraCryptKdfAlgorithm` collapses to `Argon2id`** (§5.5). PBKDF2 is gone
   from the surface; nothing needs it.
3. **`UltraCryptAeadAlgorithm` keeps two entries** (§5.4):
   `XChaCha20Poly1305` (default, everything we write) and `Aes256Gcm`
   (hardware-gated, for reading foreign data only).
4. **`UltraCryptHashAlgorithm::SHA384` dropped** (§5.2); no consumer needs it.
5. Cost parameters are always stored with the ciphertext, never assumed, so
   raising the recommended Argon2id costs later cannot orphan existing files.

### 3.7 libsodium versus the native Windows and macOS crypto APIs

Option A (§3) proposed using each OS's own crypto stack rather than a
portable library, mirroring how UltraNet handles TLS. It was rejected in
prose; this subsection records the comparison properly, because the ruling in
§3.5 makes the answer much sharper than it was.

The native stacks are:

- **Windows — CNG** (Cryptography Next Generation, `bcrypt.dll`), the modern
  replacement for CryptoAPI. Handle-based C API.
- **macOS — CommonCrypto** (in libSystem, C API) and **CryptoKit**
  (macOS 10.15+, **Swift only**). Randomness comes from Security.framework.

#### Algorithm coverage against the settled requirement set

| Requirement (post-§3.5) | libsodium | Windows CNG | macOS native |
|---|---|---|---|
| **XChaCha20-Poly1305** (the cipher) | ✅ first-class | ❌ **absent** | ❌ **absent** (neither CommonCrypto nor CryptoKit) |
| **Argon2id** (the KDF) | ✅ native | ❌ **absent** (PBKDF2 only) | ❌ **absent** (PBKDF2 only) |
| AES-256-GCM (interop reads) | ⚠️ AES-NI only | ✅ | ⚠️ CommonCrypto's GCM is a narrow, late-added surface; CryptoKit has it but is Swift-only |
| ChaCha20-Poly1305 (IETF, 96-bit nonce) | ✅ | ⚠️ recent Windows only — version-gated | ⚠️ CryptoKit only (Swift), absent from CommonCrypto |
| SHA-256 / SHA-512 | ✅ | ✅ | ✅ |
| SHA-1 (HMAC path, TOTP) | ❌ ~150 lines to add | ✅ | ✅ |
| HMAC-SHA-1/256/512 | ⚠️ SHA-256/512 only | ✅ | ✅ |
| HKDF-SHA256 | ⚠️ dedicated API in 1.0.19+ | ✅ (Windows 10 1903+) | ❌ CommonCrypto; ✅ CryptoKit (Swift) |
| PBKDF2 | ❌ (not needed post-ruling) | ✅ | ✅ |
| CSPRNG | ✅ `randombytes_buf` | ✅ `BCryptGenRandom` | ✅ `SecRandomCopyBytes` / `arc4random_buf` |
| Constant-time compare | ✅ `sodium_memcmp` | ❌ no API (trivial to write) | ⚠️ `timingsafe_bcmp` from BSD libc |
| Zeroize | ✅ `sodium_memzero` | ✅ `SecureZeroMemory` | ✅ `memset_s` |
| Page-lock / guarded allocation | ✅ `sodium_mlock`, `sodium_malloc` (guard pages) | ⚠️ `VirtualLock` only, no guarded allocator | ⚠️ `mlock` only, no guarded allocator |

*Version-gated cells should be confirmed against the minimum Windows and
macOS versions ULTRA OS intends to support; the two ❌ rows at the top do not
depend on version and are the decisive ones.*

#### Structural and operational comparison

| Dimension | libsodium | Native (CNG + CommonCrypto/CryptoKit) |
|---|---|---|
| Number of crypto implementations to maintain | **1** | **3** (Linux still needs one — the OS stacks cover only Windows and macOS) |
| Cross-platform byte-identical output | ✅ by construction | ⚠️ must be established by test, per algorithm |
| Language fit for a C++20 framework | ✅ plain C | ⚠️ CNG is verbose C; **CryptoKit is Swift-only** and needs a bridging layer on macOS |
| Added binary size | ~300 KB | **0** |
| New third-party dependency | yes | **none** |
| Security updates | our vendoring/packaging responsibility | ✅ shipped by the OS vendor |
| FIPS-validated modules available | ❌ | ✅ (CNG) — may matter for some procurement |
| Hardware acceleration | ✅ built in | ✅ handled by OS |
| Code signing / notarization impact | one more binary to sign | ✅ nothing extra |
| Supply-chain exposure | one vendored library | ✅ none added |
| API misuse resistance | ✅ designed for it | ⚠️ general-purpose, easy to misconfigure |
| Test burden | one implementation against published vectors | three implementations, plus mandatory cross-platform fixture tests |

#### What the tables say

**The two algorithms just standardised on are precisely the two that no OS
crypto stack provides.** XChaCha20-Poly1305 is a CFRG draft that OS vendors
have not adopted, and Argon2id (RFC 9106) has not reached CNG or CommonCrypto
either — both platforms still offer PBKDF2 as their password KDF. That is not
a version-gating problem that will age out soon; it is a difference in what
these APIs are for.

So a native-backend build cannot implement §3.5 at all. It leaves two choices,
and both are worse than simply vendoring libsodium:

1. **Revert the cipher and KDF** to AES-256-GCM plus PBKDF2 — the lowest
   common denominator of OS crypto APIs — giving up portable constant-time
   encryption on unaccelerated ARM/RISC-V hardware, giving up the 192-bit
   nonce that removes nonce-reuse accounting, and giving up memory-hard
   password hashing. The format would be designed around API availability
   rather than around what is best, which is the opposite of the principle
   behind the ruling.
2. **Vendor XChaCha20-Poly1305 and Argon2id anyway** and use the OS only for
   SHA-2, HMAC and randomness. But those are the easy, uncontroversial parts;
   the vendored pieces would be the hard ones. The result is a third-party
   crypto dependency *plus* three platform backends — strictly more work and
   more risk than one library, for no benefit.

The honest case *for* native remains real and is worth stating: zero added
binary size, no supply-chain exposure, OS-vendor security updates, nothing
extra to sign or notarize, and FIPS-validated modules on Windows if
procurement ever demands them. If a FIPS requirement appears, this decision
should be revisited — but it would be a decision to change the algorithms
too, not merely the backend.

One further practical obstacle on macOS: the modern API (CryptoKit) is
**Swift-only**, so a C++20 framework would have to carry a Swift bridging
layer to reach it, while the C API that is directly callable (CommonCrypto) is
the older and considerably weaker one — no ChaCha, no HKDF, and a GCM surface
that arrived late and narrow. UltraNet tolerates this for TLS because
SecureTransport is a complete TLS implementation behind a C API; there is no
equivalent for the primitives UltraCrypt needs.

**Conclusion: native backends are the right call for TLS and the wrong one
here.** TLS wants the OS because the OS owns the trust store and cipher
policy; data-at-rest wants one implementation because the requirement is that
a file written anywhere opens everywhere. §3.5 stands.

## 4. Placement, naming and build target

UltraCrypt follows the **UltraNet / UltraDatabase layout** exactly, being a
sibling module of the same generation:

| Aspect | Convention followed |
|---|---|
| Sources | `UltraCanvas/{include,core}/UltraCrypt/` |
| Public header | `UltraCrypt/UltraCryptCore.h` |
| Documentation | `Docs/Modules/UltraCrypt/README.md` (this file) |
| Registry entry | `Masterfile_modules.md` §7 |
| Namespace | **None** — matching UltraNet and UltraDatabase, which place their surface in the global namespace behind a module prefix |
| Functions | `UltraCrypt_<Verb><Noun>` free functions |
| Types | `UltraCrypt`-prefixed (`UltraCryptResult`, `UltraCryptSecureBuffer`, …) |
| Blocking ops | Return `UltraCryptResult` with `operator bool()` |

Because UltraVault, UltraDatabase and headless tools also need UltraCrypt and
must **not** pull in the UI layer, its sources are deliberately free of any UI
dependency — they include nothing from UltraCanvas beyond fixed-width integer
types — and are compiled into a small standalone static target, `UltraCrypt`,
that the framework, the sibling modules and applications all link. UltraCanvas
core links it for the UCD v2 format.

```cpp
#include "UltraCrypt/UltraCryptCore.h"
```

---

## 5. Proposed public surface

Conventions: PascalCase identifiers; module-prefixed free functions and types;
no backend type in any public header; a structured result with `operator
bool()` matching `UltraNetResult` / `UltraDbResult`; options carried in structs
so calls stay readable and extensible; **nothing throws**.

### 5.0 Result type and lifecycle

```cpp
enum class UltraCryptResultCode : uint8_t {
    Ok,
    NotSupported,          // algorithm not available in this build
    InvalidArgument,
    InvalidKeySize,
    InvalidNonceSize,
    AuthenticationFailed,  // AEAD tag mismatch — ciphertext or AAD was altered
    EntropyFailure,        // CSPRNG unavailable: never fall back to a PRNG
    BackendUnavailable,
    InternalError
};

struct UltraCryptResult {
    UltraCryptResultCode code = UltraCryptResultCode::InternalError;
    bool success = false;
    std::string message;

    operator bool() const { return success; }

    static UltraCryptResult Ok();
    static UltraCryptResult Error(UltraCryptResultCode code,
                                  const std::string& message);
};

// Idempotent and thread-safe; called automatically on first use, but callers
// that care about deterministic initialisation order may call it explicitly.
UltraCryptResult UltraCrypt_Initialize();
void             UltraCrypt_Shutdown();
bool             UltraCrypt_IsAvailable();
std::string      UltraCrypt_GetBackendName();   // e.g. "libsodium 1.0.19"
```

**Error-reporting rule:** `message` is for developers and logs. It must never
contain key material, plaintext, or password-derived data, and it must not
distinguish *why* an AEAD open failed beyond `AuthenticationFailed` — that
distinction is an oracle.

### 5.1 UltraCryptSecureBuffer — the type secrets travel in

Every entry point that touches key material takes or returns an
`UltraCryptSecureBuffer` rather than `std::string` / `std::vector<uint8_t>`,
so secrets cannot be copied by accident, are wiped on destruction, and are
kept out of swap where the OS allows it.

```cpp
class UltraCryptSecureBuffer {
public:
    UltraCryptSecureBuffer();
    explicit UltraCryptSecureBuffer(size_t size);          // zero-filled
    UltraCryptSecureBuffer(const void* data, size_t size);
    ~UltraCryptSecureBuffer();                              // zeroizes, then frees

    // Move-only: copying a secret must be deliberate, never implicit.
    UltraCryptSecureBuffer(UltraCryptSecureBuffer&&) noexcept;
    UltraCryptSecureBuffer& operator=(UltraCryptSecureBuffer&&) noexcept;
    UltraCryptSecureBuffer(const UltraCryptSecureBuffer&) = delete;
    UltraCryptSecureBuffer& operator=(const UltraCryptSecureBuffer&) = delete;
    UltraCryptSecureBuffer Clone() const;                   // explicit copy

    uint8_t*       Data();
    const uint8_t* Data() const;
    size_t         GetSize() const;
    bool           IsEmpty() const;

    void Resize(size_t size);     // grow/shrink, wiping any discarded bytes
    void Clear();                 // zeroize and release

    // Best-effort mlock()/VirtualLock(): keeps pages out of swap. Returns
    // false when the OS refuses (RLIMIT_MEMLOCK) — a hint, never a guarantee.
    bool LockPages();

    // Adopts the bytes of a std::string and wipes the source in place. For
    // bridging from UI text fields, which cannot hand over a secure buffer.
    static UltraCryptSecureBuffer AdoptString(std::string& text);
};

// Compiler-barrier-protected wipe; not elided by optimizers.
void UltraCrypt_SecureZero(void* data, size_t size);

// Length-independent comparison. Use for every MAC / tag / digest check.
// False when the sizes differ.
bool UltraCrypt_ConstantTimeEquals(const void* a, size_t aSize,
                                   const void* b, size_t bSize);
```

### 5.2 Hashing

```cpp
enum class UltraCryptHashAlgorithm : uint8_t {
    SHA1,        // LEGACY: HMAC-SHA-1 (TOTP) only; see allowLegacy below
    SHA256,
    SHA512,      // SHA-384 deliberately absent: no consumer needs it (§3.6)
    // No BLAKE variants. BLAKE3 was dropped with the SVLT hash ruling (§9);
    // BLAKE2b-256 is available from libsodium should diversity from SHA-2
    // ever be wanted, but nothing asks for it.
};

struct UltraCryptHashOptions {
    // Every way to a plain digest refuses SHA1 without it: UltraCrypt_Hash,
    // UltraCrypt_HashFile and UltraCryptHasher.
    bool allowLegacy = false;
};

class UltraCryptHasher {          // streaming; for files and large payloads
public:
    // A constructor returns nothing, so a refusal shows in IsValid(): made
    // for SHA1 without allowLegacy, the hasher takes no data and Final()
    // returns an empty digest. Neither copied nor moved.
    explicit UltraCryptHasher(UltraCryptHashAlgorithm algorithm,
                              const UltraCryptHashOptions& options =
                                  UltraCryptHashOptions());
    ~UltraCryptHasher();
    UltraCryptHasher(const UltraCryptHasher&) = delete;

    void Update(const void* data, size_t size);
    // Finalises and returns the digest; the object must be Reset() to reuse.
    std::vector<uint8_t> Final();
    void Reset();

    size_t GetDigestSize() const;
    // False when there is no backend to hash with, and when SHA1 was asked
    // for without allowLegacy.
    bool   IsValid() const;
};

size_t UltraCrypt_GetDigestSize(UltraCryptHashAlgorithm algorithm);
bool   UltraCrypt_IsHashAvailable(UltraCryptHashAlgorithm algorithm);

UltraCryptResult UltraCrypt_Hash(
        UltraCryptHashAlgorithm algorithm,
        const void* data, size_t size,
        std::vector<uint8_t>& outDigest,
        const UltraCryptHashOptions& options = UltraCryptHashOptions());

// NotSupported for SHA1 without allowLegacy, before the file is opened.
UltraCryptResult UltraCrypt_HashFile(
        UltraCryptHashAlgorithm algorithm,
        const std::string& filePath,
        std::vector<uint8_t>& outDigest,
        const UltraCryptHashOptions& options = UltraCryptHashOptions());

std::string UltraCrypt_ToHex(const std::vector<uint8_t>& bytes);
bool        UltraCrypt_FromHex(const std::string& hex,
                               std::vector<uint8_t>& outBytes);
```

*Serves:* AnchorPoint integrity, UCD `SVLT` creation hash, UCD section
checksums.

### 5.3 HMAC

```cpp
// Accepts keys of any length (the standard HMAC key schedule is applied).
// SHA1 is permitted here without allowLegacy: HMAC-SHA-1 remains sound and
// TOTP interoperability requires it.
UltraCryptResult UltraCrypt_Hmac(UltraCryptHashAlgorithm algorithm,
                                 const UltraCryptSecureBuffer& key,
                                 const void* data, size_t size,
                                 std::vector<uint8_t>& outMac);
```

One call over the whole message: there is no streaming HMAC. (The proposal
had a `UltraCryptHmacHasher` class of the shape of `UltraCryptHasher`; no
consumer needed one - an OTP counter is eight bytes - and it was not built.)

*Serves:* UltraAuthenticator (RFC 4226 / 6238), any future signed-manifest work.

### 5.4 Authenticated encryption (AEAD)

AEAD is the only encryption UltraCanvas uses for anything it defines. There is
**no raw block-cipher surface**, and the one unauthenticated mode — AES-CBC,
§5.9 — exists solely because formats defined elsewhere require it. That is
deliberate and is what prevents the next `UltraCanvasDocument` from
appearing.

```cpp
enum class UltraCryptAeadAlgorithm : uint8_t {
    // The default, and the only cipher UltraCanvas ever writes. 192-bit
    // nonce, so randomly generated nonces are safe without bookkeeping;
    // constant-time in portable software on hardware without AES support.
    XChaCha20Poly1305,

    // Interop only — for reading data produced elsewhere. Hardware-gated:
    // UltraCrypt_IsAeadAvailable returns false without AES-NI / ARMv8 crypto.
    // Never select this for new output.
    Aes256Gcm
};

struct UltraCryptAeadParams {
    UltraCryptAeadAlgorithm algorithm =
        UltraCryptAeadAlgorithm::XChaCha20Poly1305;

    // Seal: if empty, a fresh random nonce is generated and written back here
    // — the caller must store it. Supplying a nonce is allowed but then
    // keeping it unique per key is the caller's responsibility.
    // Open: must be set to the nonce used at Seal time.
    std::vector<uint8_t> nonce;

    // Authenticated but not encrypted. UCD writers put the section header
    // here, so a header edit invalidates the tag.
    std::vector<uint8_t> associatedData;
};

size_t UltraCrypt_GetKeySize(UltraCryptAeadAlgorithm algorithm);    // 32 both
size_t UltraCrypt_GetNonceSize(UltraCryptAeadAlgorithm algorithm);  // 24 / 12
size_t UltraCrypt_GetTagSize(UltraCryptAeadAlgorithm algorithm);    // 16
bool   UltraCrypt_IsAeadAvailable(UltraCryptAeadAlgorithm algorithm);

// Ciphertext is plaintext-length + tag size; the tag is appended.
UltraCryptResult UltraCrypt_AeadSeal(const UltraCryptSecureBuffer& key,
                                     UltraCryptAeadParams& params,
                                     const void* plaintext, size_t size,
                                     std::vector<uint8_t>& outCiphertext);

// Returns AuthenticationFailed — and leaves outPlaintext empty — if the
// ciphertext, the AAD or the nonce was altered. Never returns partially
// verified plaintext.
UltraCryptResult UltraCrypt_AeadOpen(const UltraCryptSecureBuffer& key,
                                     const UltraCryptAeadParams& params,
                                     const void* ciphertext, size_t size,
                                     UltraCryptSecureBuffer& outPlaintext);
```

Taking `UltraCryptAeadParams&` by non-const reference in Seal is the deliberate
shape: generating the nonce by default makes nonce reuse — the catastrophic
failure mode of both GCM and Poly1305 — something a caller has to opt *into*
rather than something they forget to avoid.

*Serves:* UCD v2 §4.3 section pipeline, UltraVault file backend,
UltraAuthenticator's store, UltraDatabase at-rest encryption — all of which
use `XChaCha20Poly1305` and none of which need to choose.

### 5.5 Key derivation

```cpp
// One KDF. Argon2id is memory-hard, is the current standard (RFC 9106) and is
// what every UltraCanvas format and store uses. No alternative is offered:
// a second KDF would be a second code path in every reader for no benefit.
enum class UltraCryptKdfAlgorithm : uint8_t {
    Argon2id
};

struct UltraCryptKdfParams {
    UltraCryptKdfAlgorithm algorithm = UltraCryptKdfAlgorithm::Argon2id;

    // If empty, UltraCrypt_DeriveKeyFromPassword generates 16 random bytes
    // and writes them back — the caller stores them (UCD keeps them in SECU).
    std::vector<uint8_t> salt;

    uint32_t iterations   = 0;   // Argon2id passes
    uint32_t memoryKiB    = 0;   // Argon2id memory cost
    uint32_t parallelism  = 0;   // Argon2id lanes
    size_t   outputLength = 32;
};

// Current-guidance cost parameters: 3 passes, 64 MiB, parallelism 1. These are
// revisited as hardware moves, so stored data must always record the
// parameters it was written with rather than assuming today's defaults —
// otherwise raising the defaults orphans every existing file.
UltraCryptKdfParams UltraCrypt_RecommendedKdfParams(
        UltraCryptKdfAlgorithm algorithm = UltraCryptKdfAlgorithm::Argon2id);

UltraCryptResult UltraCrypt_DeriveKeyFromPassword(
        const UltraCryptSecureBuffer& password,
        UltraCryptKdfParams& params,
        UltraCryptSecureBuffer& outKey);

// HKDF (RFC 5869) — derives subkeys from existing high-entropy key material.
// Not for passwords: it is deliberately fast. UCD v2 §4.4 uses exactly this:
//   HKDF-SHA256(keyMaterial, salt = SECU salt, info = "UCD-SVLT-v1" + UUID)
UltraCryptResult UltraCrypt_DeriveKeyHkdf(
        UltraCryptHashAlgorithm algorithm,
        const UltraCryptSecureBuffer& inputKeyMaterial,
        const std::vector<uint8_t>& salt,
        const std::vector<uint8_t>& info,
        size_t outputLength,
        UltraCryptSecureBuffer& outKey);
```

### 5.6 Random generation

```cpp
// All draw from the OS CSPRNG. On failure they return EntropyFailure and
// leave the output untouched — there is deliberately no PRNG fallback.
UltraCryptResult UltraCrypt_RandomBytes(void* out, size_t size);
UltraCryptResult UltraCrypt_RandomBytes(std::vector<uint8_t>& out, size_t size);
UltraCryptResult UltraCrypt_RandomSecureBuffer(size_t size,
                                               UltraCryptSecureBuffer& out);

// Uniform in [0, bound) without modulo bias.
UltraCryptResult UltraCrypt_RandomUInt32(uint32_t bound, uint32_t& out);

// RFC 4122 version 4, lowercase hyphenated. UCD v2 needs one per file.
UltraCryptResult UltraCrypt_GenerateUuidV4(std::string& out);
```

### 5.7 Companion encodings — resolved: they live in UltraCanvasUtils

TOTP provisioning needs **Base32** (RFC 4648) and several consumers want
**Base64**. These are encodings, not cryptography, and the ruling was that they
belong with the framework's other utilities: `UltraCanvas::Base64Encode` /
`Base64Decode` were already declared in `UltraCanvasUtils.h`, and
`UltraCanvas::Base32Encode` / `Base32Decode` now sit beside them. The copies
UltraCrypt used to carry (`UltraCrypt_Base64Encode`, `UltraCrypt_Base64Decode`,
`UltraCrypt_Base32Encode`) are gone.

Two details follow from UltraCrypt being headless:

- The codecs are declared in `UltraCanvasTextUtils.h` (which
  `UltraCanvasUtils.h` includes) and compiled into the small
  `UltraCanvasTextUtils` static library, together with the framework's other
  platform-free string helpers (`Trim`, `Split`, `ToLowerCase`, `StartsWith`,
  the whitespace trims). `UltraCanvasUtils.cpp` itself is platform glue —
  process launching, `<windows.h>` — that a headless module cannot compile.
  Both the UltraCanvas library and UltraCrypt link that library, so each symbol
  exists exactly once even in an application that links both; UltraCrypt
  includes only `UltraCanvasTextUtils.h`, never `UltraCanvasUtils.h`.
- UltraCrypt keeps one function in this area, `UltraCrypt_Base32Decode`, which
  decodes into an `UltraCryptSecureBuffer` and wipes the intermediate on every
  path. It *calls* `UltraCanvas::Base32Decode`; it is a destination, not a
  second implementation. It stays in UltraCrypt because its dominant use is
  decoding a TOTP seed, and `Base32Decode`'s failure contract — leaving the
  partial output in place rather than clearing it — exists precisely so this
  wrapper can zero it with `UltraCrypt_SecureZero`, which Utils cannot call
  without inverting the dependency.

```cpp
// UltraCanvasTextUtils.h (also reachable via UltraCanvasUtils.h)
std::vector<uint8_t> Base64Decode(const std::string& input);           // lenient
std::string          Base64Encode(const std::vector<uint8_t>& in, bool wrap = true);
std::string          Base32Encode(const std::vector<uint8_t>& in, bool pad = true);
std::string          Base32Encode(const uint8_t* data, size_t size, bool pad = true);
bool                 Base32Decode(const std::string& input, std::vector<uint8_t>& out); // strict

// UltraCryptCore.h — the one crypto-relevant variant
UltraCryptResult UltraCrypt_Base32Decode(const std::string& text,
                                         UltraCryptSecureBuffer& out);
```

`Base32Decode` is strict (any character outside the alphabet, or data after
padding, fails) while `Base64Decode` keeps its long-standing lenient contract;
the asymmetry is deliberate, because the Base32 consumer is the `otpauth://`
parser, which must refuse a malformed seed rather than silently produce a
different one.

---

### 5.8 Digital signatures (Ed25519)

One scheme, Ed25519 (RFC 8032): deterministic, 64-byte detached signatures,
32-byte public keys, 64-byte secret keys in the backend's form (the 32-byte
seed with the public key appended). The verifier holds nothing but a public
key, so a signing key never leaves the machine that signs. This is what a
signed catalog, manifest or update is checked with.

```cpp
enum class UltraCryptSignatureAlgorithm : uint8_t { Ed25519 };

size_t UltraCrypt_GetSignaturePublicKeySize(UltraCryptSignatureAlgorithm); // 32
size_t UltraCrypt_GetSignatureSecretKeySize(UltraCryptSignatureAlgorithm); // 64
size_t UltraCrypt_GetSignatureSeedSize(UltraCryptSignatureAlgorithm);      // 32
size_t UltraCrypt_GetSignatureSize(UltraCryptSignatureAlgorithm);          // 64
bool   UltraCrypt_IsSignatureAvailable(UltraCryptSignatureAlgorithm);

// A fresh pair from the CSPRNG.
UltraCryptResult UltraCrypt_GenerateSignatureKeyPair(
        UltraCryptSignatureAlgorithm, std::vector<uint8_t>& outPublicKey,
        UltraCryptSecureBuffer& outSecretKey);

// The pair a 32-byte seed determines; a seed kept in a vault is the whole
// signing identity.
UltraCryptResult UltraCrypt_SignatureKeyPairFromSeed(
        UltraCryptSignatureAlgorithm, const UltraCryptSecureBuffer& seed,
        std::vector<uint8_t>& outPublicKey, UltraCryptSecureBuffer& outSecretKey);

// The public key a secret key carries.
UltraCryptResult UltraCrypt_GetSignaturePublicKey(
        UltraCryptSignatureAlgorithm, const UltraCryptSecureBuffer& secretKey,
        std::vector<uint8_t>& outPublicKey);

// Deterministic detached signature over the exact bytes given.
UltraCryptResult UltraCrypt_Sign(UltraCryptSignatureAlgorithm,
                                 const UltraCryptSecureBuffer& secretKey,
                                 const void* data, size_t size,
                                 std::vector<uint8_t>& outSignature);

// SignatureInvalid when the signature does not match the message and key —
// one code whether the message, the signature or the key is off.
UltraCryptResult UltraCrypt_Verify(UltraCryptSignatureAlgorithm,
                                   const std::vector<uint8_t>& publicKey,
                                   const void* data, size_t size,
                                   const std::vector<uint8_t>& signature);

// The same over a file's bytes as they are on disk.
UltraCryptResult UltraCrypt_SignFile(UltraCryptSignatureAlgorithm,
                                     const UltraCryptSecureBuffer& secretKey,
                                     const std::string& filePath,
                                     std::vector<uint8_t>& outSignature);
UltraCryptResult UltraCrypt_VerifyFile(UltraCryptSignatureAlgorithm,
                                       const std::vector<uint8_t>& publicKey,
                                       const std::string& filePath,
                                       const std::vector<uint8_t>& signature);
```

Rules: a key or signature of the wrong length is refused with
`InvalidKeySize` / `InvalidArgument` before anything is checked; a
verification failure is `SignatureInvalid` and nothing else, since a verifier
has no business telling a wrong key from a wrong byte. Signing is
deterministic, so there is no nonce to store and no entropy failure at
signing time. Covered by the RFC 8032 §7.1 vectors (TEST 1, 2, 3 and
SHA(abc)) plus a flipped message bit, a flipped signature bit, a wrong key and
a file with a byte appended.

*Serves:* UltraStore's signed catalog, and any signed manifest or update.

#### 5.8.1 Key agreement (X25519)

Two parties who know each other's public key derive the same secret without
sending it. An Ed25519 identity converts to an X25519 pair, so one key pair
both signs and agrees on keys.

```cpp
size_t UltraCrypt_GetKeyExchangeKeySize();          // 32
size_t UltraCrypt_GetKeyExchangeSecretSize();       // 32
UltraCryptResult UltraCrypt_GenerateKeyExchangeKeyPair(std::vector<uint8_t>& outPublicKey,
                                                       UltraCryptSecureBuffer& outSecretKey);
UltraCryptResult UltraCrypt_SignaturePublicKeyToKeyExchange(UltraCryptSignatureAlgorithm,
                                                            const std::vector<uint8_t>& signaturePublicKey,
                                                            std::vector<uint8_t>& outKeyExchangePublicKey);
UltraCryptResult UltraCrypt_SignatureSecretKeyToKeyExchange(UltraCryptSignatureAlgorithm,
                                                            const UltraCryptSecureBuffer& signatureSecretKey,
                                                            UltraCryptSecureBuffer& outKeyExchangeSecretKey);
UltraCryptResult UltraCrypt_KeyExchange(const UltraCryptSecureBuffer& mySecretKey,
                                        const std::vector<uint8_t>& theirPublicKey,
                                        UltraCryptSecureBuffer& outSharedSecret);
```

Rules: the raw shared secret is not a key — derive one with
`UltraCrypt_DeriveKeyHkdf` and an `info` naming its purpose, then use it
with `UltraCrypt_AeadSeal`. A public key that is a low-order point (it would
give an all-zero secret) is refused with `InvalidArgument`; wrong lengths
with `InvalidKeySize`. Covered by the RFC 7748 §6.1 vector, the low-order
refusal, and converted Ed25519 identities and an ephemeral pair agreeing.

*Serves:* ChatCube Direct's end-to-end message encryption
(`Docs/Research/ChatCubeDirectPlan.md` §4).

#### 5.8.2 Key encapsulation (ML-KEM-768)

What X25519 rests on, a large quantum computer would undo - and a message
recorded today could be opened then. ML-KEM (FIPS 203, the standardised
Kyber) does not rest on it. One side makes a secret for the other's public
key and sends the ciphertext that carries it:

```cpp
enum class UltraCryptKemAlgorithm : uint8_t { MLKEM768 };
size_t UltraCrypt_GetKemPublicKeySize(UltraCryptKemAlgorithm);      // 1184
size_t UltraCrypt_GetKemSecretKeySize(UltraCryptKemAlgorithm);      // 2400
size_t UltraCrypt_GetKemCiphertextSize(UltraCryptKemAlgorithm);     // 1088
size_t UltraCrypt_GetKemSharedSecretSize(UltraCryptKemAlgorithm);   // 32
size_t UltraCrypt_GetKemSeedSize(UltraCryptKemAlgorithm);           // 64
UltraCryptResult UltraCrypt_GenerateKemKeyPair(UltraCryptKemAlgorithm,
                                               std::vector<uint8_t>& outPublicKey,
                                               UltraCryptSecureBuffer& outSecretKey);
UltraCryptResult UltraCrypt_KemKeyPairFromSeed(UltraCryptKemAlgorithm,
                                               const UltraCryptSecureBuffer& seed,
                                               std::vector<uint8_t>& outPublicKey,
                                               UltraCryptSecureBuffer& outSecretKey);
UltraCryptResult UltraCrypt_KemEncapsulate(UltraCryptKemAlgorithm,
                                           const std::vector<uint8_t>& theirPublicKey,
                                           std::vector<uint8_t>& outCiphertext,
                                           UltraCryptSecureBuffer& outSharedSecret);
UltraCryptResult UltraCrypt_KemDecapsulate(UltraCryptKemAlgorithm,
                                           const UltraCryptSecureBuffer& mySecretKey,
                                           const std::vector<uint8_t>& ciphertext,
                                           UltraCryptSecureBuffer& outSharedSecret);
```

Rules: use it **with** X25519, never instead of it - both secrets, one after
the other, into `UltraCrypt_DeriveKeyHkdf` - so what comes out holds as long
as one of the two does. It authenticates nobody. A ciphertext that was altered
or is for another key is no error; it gives a secret nobody else has, and the
message sealed with the right one does not open.

libsodium had no ML-KEM for long, and the supported systems ship such older
releases, so the algorithm comes from the vendored
`UltraCanvas/third_party/mlkem-native` (its portable C, in every build); the
random numbers are the backend's. Covered by vectors of a second, independent
implementation (key pair, decapsulation, implicit rejection), both ways round,
and refusals of bytes that are no key.

*Serves:* ChatCube Direct's forward secrecy
(`Docs/Research/ChatCubeDirectPlan.md` §4).

---

### 5.9 AES-CBC — interop only

Encrypted Office files (ECMA-376 agile encryption), PDF's AESV2 / AESV3,
OpenSSL's `enc` output and many other formats defined elsewhere are AES in
CBC mode. libsodium has no AES block cipher (its AES-256-GCM is AES-NI code
that does not expose one), so UltraCrypt carries its own:
`core/UltraCrypt/UltraCryptAes.cpp`.

- **Constant-time.** Bitsliced: eight 64-bit planes, each holding one bit of
  every state byte, through Boyar and Peralta's 113-gate S-box circuit (the
  one BearSSL's `aes_ct` uses). No table is indexed by a secret byte and no
  branch depends on one — the cache-timing leak of a table-driven AES is
  exactly the hazard §3.4 names, and this design does not have it.
- **Portable.** No AES instructions, no libsodium — it works on every CPU and
  in a build without a backend (only a generated IV then fails, with the
  RNG's error).
- **Speed.** About 15 MB/s encrypting and 23 MB/s decrypting on a current
  x86-64 core (decryption runs four blocks at once; CBC encryption is a serial
  chain). Ample for reading a file; not a bulk cipher.

```cpp
enum class UltraCryptCbcPadding : uint8_t {
    Pkcs7,   // PKCS #7 / RFC 5652: 1-16 bytes, each the pad length
    NoPadding // the plaintext is a whole number of blocks (the format pads)
};

struct UltraCryptCbcParams {
    // Encrypt: if empty, a fresh random IV is generated and written back here.
    // Decrypt: must be the IV used at encryption.
    std::vector<uint8_t> iv;
    UltraCryptCbcPadding padding = UltraCryptCbcPadding::Pkcs7;
};

size_t UltraCrypt_GetAesBlockSize();   // 16; also the IV size

UltraCryptResult UltraCrypt_AesCbcEncrypt(const UltraCryptSecureBuffer& key,
                                          UltraCryptCbcParams& params,
                                          const void* plaintext, size_t size,
                                          std::vector<uint8_t>& outCiphertext);

UltraCryptResult UltraCrypt_AesCbcDecrypt(const UltraCryptSecureBuffer& key,
                                          const UltraCryptCbcParams& params,
                                          const void* ciphertext, size_t size,
                                          UltraCryptSecureBuffer& outPlaintext);
```

The key is 16, 24 or 32 bytes (AES-128 / 192 / 256); anything else is
`InvalidKeySize`, an IV that is not 16 bytes `InvalidNonceSize`, a ciphertext
that is not whole blocks `InvalidArgument`. With `Pkcs7`, padding that does
not check out is `DecryptionFailed` with an empty output; the check runs
without a branch on the plaintext. `NoPadding` is for formats that pad their own
way — agile encryption pads each 4096-byte segment to the block and records
the true length elsewhere.

**Using it safely.** CBC has no integrity. A changed ciphertext decrypts to
changed plaintext, and a wrong key can — rarely — produce plaintext that ends
in valid padding, so `DecryptionFailed` is a hint, not proof. Two rules
follow:

1. **Never for UltraCanvas's own data.** Everything UltraCanvas defines is
   sealed with XChaCha20-Poly1305 (§5.4).
2. **Check the format's MAC first.** When a format carries one over the
   ciphertext (agile encryption's `dataIntegrity` HMAC, an encrypt-then-MAC
   tag), verify it with `UltraCrypt_Hmac` and `UltraCrypt_ConstantTimeEquals`
   *before* decrypting, and decrypt nothing that fails. A decrypter that
   answers "bad padding" to ciphertexts an attacker chose is a padding oracle,
   and that recovers the plaintext without the key.

*Serves:* reading (and, where a format must be written back, writing)
password-protected files from other programs. First consumer: the decryptor
of password-protected `.xlsx` and `.docx` files
(`UltraCanvas/core/UltraCanvasOfficeEncryption.cpp`, ECMA-376 agile
encryption), which checks the files' `dataIntegrity` HMAC before it decrypts a
byte — the rule above, applied. See `Docs/UltraCanvas/UltraCanvasOfficeEncryption.md`.

### 5.10 AES-CTR and PBKDF2 — interop only

For the formats defined elsewhere that are built on them: Matrix's room-key
export files (PBKDF2-HMAC-SHA-512, AES-256-CTR, HMAC-SHA-256 - the format
Element and every other Matrix client read and write), its encrypted
attachments and secret-storage passphrases, WebCrypto's AES-CTR.

```cpp
struct UltraCryptCtrParams {
    // Encrypt: if empty, a fresh random IV is generated and written back.
    // A format that wants its own shape of IV (Matrix: random with bit 63
    // clear) supplies it. Decrypt: the IV used at encryption.
    std::vector<uint8_t> iv;
};

// The ciphertext is exactly as long as the plaintext.
UltraCryptResult UltraCrypt_AesCtrEncrypt(const UltraCryptSecureBuffer& key,
                                          UltraCryptCtrParams& params,
                                          const void* plaintext, size_t size,
                                          std::vector<uint8_t>& outCiphertext);
UltraCryptResult UltraCrypt_AesCtrDecrypt(const UltraCryptSecureBuffer& key,
                                          const UltraCryptCtrParams& params,
                                          const void* ciphertext, size_t size,
                                          UltraCryptSecureBuffer& outPlaintext);

// SHA256 or SHA512; SHA1 only with options.allowLegacy (OpenDocument's
// password key); iterations >= 1; salt may be empty.
UltraCryptResult UltraCrypt_DeriveKeyPbkdf2(UltraCryptHashAlgorithm algorithm,
                                            const UltraCryptSecureBuffer& password,
                                            const std::vector<uint8_t>& salt,
                                            uint32_t iterations,
                                            size_t outputLength,
                                            UltraCryptSecureBuffer& outKey,
                                            const UltraCryptHashOptions& options =
                                                UltraCryptHashOptions());

// AES-GCM decryption (interop only): the module's own AES and GHASH, every
// CPU. The ciphertext ends with the 16-byte tag, checked before anything is
// released (AuthenticationFailed, output empty).
UltraCryptResult UltraCrypt_AesGcmDecrypt(const UltraCryptSecureBuffer& key,
                                          const UltraCryptGcmParams& params,
                                          const void* ciphertext, size_t size,
                                          UltraCryptSecureBuffer& outPlaintext);
```

The IV is the first counter block, and each next block adds one to it as a
128-bit big-endian number (NIST SP 800-38A) — the same bytes as WebCrypto's
`length: 64` counter for as long as that does not wrap, which Matrix rules
out by clearing bit 63 of its IVs. CTR runs on the same bitsliced,
constant-time AES as CBC, four blocks a pass. PBKDF2 keys the password's HMAC
state once and copies it for every iteration, so a format's 500 000 rounds
cost what they should and no more.

**Using them safely.** CTR has no integrity either, and needs no padding, so
there is no padding oracle — but one counter block used twice under one key
gives away the XOR of two plaintexts, so every message needs its own IV. The
rule of §5.9 holds: check the format's MAC (or the hash Matrix attachments
carry) before decrypting. PBKDF2 is not memory-hard; it is here to read and
write what others defined, never for anything UltraCanvas defines itself —
that is Argon2id (§5.5).

*Serves:* the Matrix provider's room-key export and import
(`UltraCanvas/Plugins/UltraIM/matrix/MatrixCrypto.cpp`), which checks the
file's HMAC before it decrypts a byte. Tested against SP 800-38A F.5 (CTR),
RFC 7914 §11 (PBKDF2-SHA-256) and SHA-512 values, plus the 128-bit counter
carry, any message length and the refusals.

### 5.11 X.509 and CMS — on OpenSSL 3

`include/UltraCrypt/UltraCryptX509.h`, `core/UltraCrypt/UltraCryptX509.cpp`.
What S/MIME (RFC 8551) is made of, and what any other use of the public-key
infrastructure needs; the mail around it (MIME, which part is signed, whose
certificate to learn) stays with the caller.

```cpp
bool UltraCrypt_IsX509Available();          // built with OpenSSL 3

// What a certificate says: common name, addresses (subject and rfc822
// alternative names, lowercased), issuer, validity, SHA-256 fingerprint.
UltraCryptResult UltraCrypt_ReadCertificate(const std::string& certificate,
                                            UltraCryptCertificateInfo& out);
// Whether it is vouched for: a chain to a trusted root (the system's - see
// "The system's roots" below - and/or roots given), through the
// intermediates given, for a purpose (any, mail signing, mail encryption),
// at a time. Trusted / Untrusted / Expired / NotYetValid / Revoked /
// WrongPurpose, with OpenSSL's reason.
UltraCryptResult UltraCrypt_CheckCertificate(const std::string& certificatePem,
                                             const std::vector<std::string>& intermediatesPem,
                                             const UltraCryptTrustOptions& options,
                                             UltraCryptTrustCheck& out);
// A certificate, its chain and private key (PEM in a secure buffer).
UltraCryptResult UltraCrypt_ImportPkcs12(const std::vector<uint8_t>& pkcs12,
                                         const UltraCryptSecureBuffer& password,
                                         UltraCryptX509Identity& out);
// CMS: signed data checked (detached, or with its content) and made
// (detached, SHA-256, the chain carried); enveloped data made (AES-256-CBC)
// and opened.
UltraCryptCmsType UltraCrypt_CmsTypeOf(const std::vector<uint8_t>& der);
UltraCryptResult UltraCrypt_CmsVerifyDetached(const std::vector<uint8_t>& content,
                                              const std::vector<uint8_t>& signatureDer,
                                              UltraCryptCmsSignature& out);
UltraCryptResult UltraCrypt_CmsVerifyAttached(const std::vector<uint8_t>& signedDer,
                                              std::vector<uint8_t>& outContent,
                                              UltraCryptCmsSignature& out);
UltraCryptResult UltraCrypt_CmsSignDetached(const std::vector<uint8_t>& content,
                                            const UltraCryptX509Identity& signer,
                                            std::vector<uint8_t>& outSignatureDer);
UltraCryptResult UltraCrypt_CmsEncrypt(const std::vector<uint8_t>& content,
                                       const std::vector<std::string>& recipientsPem,
                                       std::vector<uint8_t>& outEnvelopedDer);
UltraCryptResult UltraCrypt_CmsDecrypt(const std::vector<uint8_t>& envelopedDer,
                                       const UltraCryptX509Identity& recipient,
                                       UltraCryptSecureBuffer& outContent);
```

**Why a second backend.** libsodium has no RSA, no ECDSA over the NIST
curves, no ASN.1 and no certificates, and an S/MIME certificate is RSA or
P-256 more often than not; writing X.509 path validation or a CMS parser here
is precisely the hand-rolled cryptography this module exists to prevent.
OpenSSL 3's libcrypto is the library every system already carries for its
TLS - Linux's packages, MSYS2 on Windows, vcpkg's build for macOS 14 - so it
costs no new dependency. It does not displace libsodium (§3.5): everything
UltraCanvas encrypts of its own stays XChaCha20-Poly1305 with Argon2id; this
section reads and writes what the world defined, as §5.9 and §5.10 do.

**Wrapped completely.** No OpenSSL type reaches a header; the module links
libcrypto privately by its file, so the installed package names no OpenSSL
target for a consumer to find, and a build without OpenSSL 3 (the browser
build, a system without it) has every call answer `BackendUnavailable`.

**The system's roots** are the operating system's, as a mail program's
should be (`core/UltraCrypt/UltraCryptSystemRoots.cpp`): OpenSSL's default
store is the system's only on Linux (`/etc/ssl/certs`); on Windows and macOS
it is whatever the OpenSSL build carried - Mozilla's set from MSYS2, nothing
at all from vcpkg - so without more no real authority's certificate was
trusted there.

| Platform | Roots |
|---|---|
| Windows | the ROOT store (the user's view, which includes the machine's) and the machine's AuthRoot store (the third-party roots of Windows' automatic root update), less the Disallowed stores |
| macOS | the system anchors (`SecTrustCopyAnchorCertificates`), and the certificates the admin and user trust settings mark as trusted roots (Keychain Access); "Never Trust" leaves one out |
| Linux, elsewhere | OpenSSL's default store |

They are read once and added to OpenSSL's default store; `SSL_CERT_FILE` or
`SSL_CERT_DIR`, when set, is the whole answer instead. Two limits, stated so
nobody rediscovers them: Windows fetches a third-party root into AuthRoot
only the first time its own chain building needs it, so a root this machine
has never used may be missing; and macOS's per-policy trust settings (a root
trusted for SSL only) are read as trusted for every purpose.

**The rules it keeps.** Nothing throws. A signature check answers one
question - does it hold for exactly these bytes (`SignatureInvalid` when not)
- and leaves whether the signer is vouched for to `UltraCrypt_CheckCertificate`,
so a caller cannot mistake "holds" for "trusted". Private keys, a PKCS #12
password and decrypted content pass through OpenSSL's secure-memory BIOs and
arrive in `UltraCryptSecureBuffer`. An older PKCS #12 file (RC2, 3DES) loads
OpenSSL's legacy provider, once, alongside the default one.

*Serves:* UltraMail's S/MIME (`Apps/UltraMail/engine/UltraMailSmime.cpp`),
which links no OpenSSL of its own. Tested against a test authority made for
the suite: certificate fields (PEM and DER), the six trust verdicts, PKCS #12
(modern, RC2, wrong password, not PKCS #12), detached signatures (holding, a
changed content or signature byte, a key that is not the certificate's),
enveloped data (RSA and EC recipients, another recipient refused), and the
system's roots - a root shipped with the system (Microsoft's on Windows,
which no OpenSSL bundle carries; ISRG Root X1 on macOS and Linux) trusted
through them; Windows and macOS CI run the suite for that
(`ULTRACANVAS_BUILD_CRYPT_TESTS`).

### 5.12 RSA and ECDSA signature checks — JWS RS256 / ES256

`include/UltraCrypt/UltraCryptPublicKey.h`, `core/UltraCrypt/UltraCryptPublicKey.cpp`,
on the same OpenSSL 3 backend as §5.11 and as optional. For signatures the
world makes and hands over with a key by its parts - an OpenID Connect
provider's ID token and key set (JWKS), JOSE, WebCrypto; everything
UltraCanvas signs of its own stays Ed25519 (§5.8).

```cpp
bool UltraCrypt_IsRsaEcdsaAvailable();

// RS256: RSASSA-PKCS1-v1_5 with SHA-256. The key as a JWK's n and e
// (big-endian bytes); below 2048 bits it is InvalidKeySize.
UltraCryptResult UltraCrypt_CheckRsaPublicKey(const std::vector<uint8_t>& modulus,
                                              const std::vector<uint8_t>& exponent);
UltraCryptResult UltraCrypt_VerifyRsaPkcs1Sha256(const std::vector<uint8_t>& modulus,
                                                 const std::vector<uint8_t>& exponent,
                                                 const void* data, size_t size,
                                                 const std::vector<uint8_t>& signature);

// ES256: ECDSA on P-256 with SHA-256. The key as a JWK's x and y (32 bytes
// each; a point off the curve is InvalidArgument); the signature as r || s,
// 64 bytes, as JWS gives it - converted to DER inside.
UltraCryptResult UltraCrypt_CheckP256PublicKey(const std::vector<uint8_t>& x,
                                               const std::vector<uint8_t>& y);
UltraCryptResult UltraCrypt_VerifyEcdsaP256Sha256(const std::vector<uint8_t>& x,
                                                  const std::vector<uint8_t>& y,
                                                  const void* data, size_t size,
                                                  const std::vector<uint8_t>& signature);
```

Checks only; a signature that does not hold is `SignatureInvalid`, whichever
byte is off, as for Ed25519. The P-256 key is read as a SubjectPublicKeyInfo
assembled from the point, since `OSSL_PARAM_BLD`'s EC import fails on
OpenSSL 3.0.2 (Ubuntu 22.04) and `d2i_PUBKEY` reads alike everywhere.

*Serves:* the UltraDBAdmin relay's OpenID Connect sign-in
(`Apps/UltraDBAdmin/relay/RelaySignIn.cpp`), which takes the provider's keys
whose parts these accept and checks the ID token's signature with them; its
state and nonce come from `UltraCrypt_RandomBytes`, so the relay calls no
OpenSSL itself. Tested against vectors made by Python's `cryptography`: both
signatures holding, a changed byte of the data or the signature, another
modulus, a 1024-bit modulus, an even exponent, a point off the curve, short
coordinates and signatures.

### 5.13 One-time passwords — HOTP, TOTP and `otpauth://`

`include/UltraCrypt/UltraOtp.h` and `include/UltraCrypt/OtpAuthUri.h`
(namespace `UltraCanvas::Otp`), `core/UltraCrypt/UltraOtp.cpp` and
`OtpAuthUri.cpp`: RFC 4226 / RFC 6238 on `UltraCrypt_Hmac`, and the
de-facto `otpauth://` key URI an authenticator scans from a QR code. Until
2026-11 the files were UltraAuthenticator's (`Apps/UltraAuthenticator/otp/`).

<!-- doc-check: int64_t unixTime; std::string typed; uint64_t lastAcceptedStep; -->
```cpp
namespace Otp = UltraCanvas::Otp;
Otp::Parameters params;                         // TOTP, SHA-1, 6 digits, 30 s
UltraCryptSecureBuffer secret;
Otp::NewTotpSecret(secret);                     // 20 random bytes
params.issuer = "ChatCube";
params.accountName = "Erin";
std::string link;
Otp::BuildOtpAuthUri(params, secret, link);     // show as a QR code; it holds the secret

std::string code;
Otp::GenerateTotp(secret, params, unixTime, code);                 // the showing side

uint64_t accepted = 0;                                             // the checking side
Otp::Result ok = Otp::VerifyTotp(secret, params, unixTime, typed,
                                 1 /* steps either side */, lastAcceptedStep, accepted);
```

`VerifyTotp` accepts the code of the current time step or of up to
`windowSteps` (at most 2) either side, and only a step later than the one
accepted last: a code is good once, so the caller keeps `accepted` and hands
it back. Every candidate is computed and compared in constant time, whichever
matched; spaces in the typed code are ignored, anything else but its digits
fails, and the message never says which part was wrong. Rate limiting is the
caller's: ChatCube Direct pauses after five wrong codes.

A failed `Otp::Result` carries an English message for a log and, where a person
has to do something about it, `problem`: `NotOtpAuth`, `MigrationUri` (another
app's export of several accounts), `SecretNotBase32` or `SecretTooShort`,
`Other` for the rest. UltraCrypt does not translate; the application says the
problem in the person's language, as UltraAuthenticator's `AccountStore` does.

*Serves:* UltraAuthenticator (generation, the URI parser it scans with),
ChatCube Direct's sign-in (`NewTotpSecret`, `BuildOtpAuthUri`, `VerifyTotp`).
Tested by `Tests/UltraOtpTests.cpp`: the RFC vectors, the window, single
use, the digit count, a short secret.

## 6. Usage sketches

**UCD v2 section encryption (§4.3 pipeline):**

<!-- doc-check: std::vector<uint8_t> sectionHeaderBytes; std::vector<uint8_t> payload; -->
```cpp
UltraCryptKdfParams kdf =
    UltraCrypt_RecommendedKdfParams(UltraCryptKdfAlgorithm::Argon2id);
UltraCryptSecureBuffer key;
if (!UltraCrypt_DeriveKeyFromPassword(password, kdf, key)) return false;
// kdf.salt / iterations / memoryKiB now hold what must be written to SECU.

UltraCryptAeadParams aead;                  // defaults to XChaCha20Poly1305
aead.associatedData = sectionHeaderBytes;   // header tampering breaks the tag
std::vector<uint8_t> ciphertext;
if (!UltraCrypt_AeadSeal(key, aead, payload.data(), payload.size(), ciphertext))
    return false;
// aead.nonce holds the generated nonce — store it with the section.
```

**UCD v2 SuperVault subkey (§4.4 step 6):**

<!-- doc-check: std::string kSvltInfoPrefix; std::string fileUuid; UltraCryptSecureBuffer serviceKeyMaterial; std::vector<uint8_t> kdfSalt; -->
```cpp
std::vector<uint8_t> info(kSvltInfoPrefix.begin(), kSvltInfoPrefix.end());
info.insert(info.end(), fileUuid.begin(), fileUuid.end());

UltraCryptSecureBuffer sectionKey;
UltraCrypt_DeriveKeyHkdf(UltraCryptHashAlgorithm::SHA256, serviceKeyMaterial,
                         kdfSalt, info, 32, sectionKey);
```

**TOTP code (RFC 6238):**

<!-- doc-check: int64_t unixTimeUtc; uint64_t period; -->
```cpp
uint64_t counter = static_cast<uint64_t>(unixTimeUtc) / period;
uint8_t  message[8];
for (int i = 0; i < 8; ++i)
    message[7 - i] = static_cast<uint8_t>(counter >> (i * 8));

std::vector<uint8_t> mac;
UltraCrypt_Hmac(UltraCryptHashAlgorithm::SHA1, seed, message, sizeof(message), mac);

const size_t offset = mac[mac.size() - 1] & 0x0F;          // RFC 4226 §5.3
const uint32_t binary = ((mac[offset]     & 0x7F) << 24)
                      | ((mac[offset + 1] & 0xFF) << 16)
                      | ((mac[offset + 2] & 0xFF) <<  8)
                      |  (mac[offset + 3] & 0xFF);
```

---

## 7. Testing requirements

Cryptographic code is the least tolerant of "looks right", so the test suite
is part of the deliverable, not a follow-up:

- **Published test vectors, all mandatory** (implemented in
  `Tests/UltraCryptTests.cpp`): FIPS 180-4 (SHA-1 and SHA-2), RFC 2202 / 4231
  (HMAC-SHA-1 / SHA-2), RFC 5869 (HKDF), RFC 4648 (Base32/64), RFC 8032
  (Ed25519), RFC 8439
  (ChaCha20-Poly1305) plus the XChaCha20-Poly1305 vectors from
  draft-irtf-cfrg-xchacha and libsodium's own suite, NIST CAVP GCM for the
  interop-only AES path, FIPS 197 App. C and SP 800-38A F.2 for AES-CBC, and RFC 4226 App. D / RFC 6238 App. B once the OTP
  engine lands.

  **One gap, stated plainly:** RFC 9106's Argon2id vectors use parallelism 4,
  which libsodium's `crypto_pwhash` does not expose (it fixes lanes at 1), so
  they cannot be run against this API. Argon2id is instead covered by
  determinism, salt sensitivity, password sensitivity and cost-parameter
  sensitivity tests, and `parallelism != 1` is rejected rather than silently
  ignored so a stored parameter set never misdescribes how a key was derived.
- **Negative tests:** every AEAD open must be exercised with a flipped
  ciphertext bit, a flipped AAD bit, a wrong nonce and a truncated tag, each
  asserting `AuthenticationFailed` **and** an empty output. AES-CBC's
  padding check is exercised with a wrong key, pad bytes of 0, 17 and 255, and
  padding with one byte off, each asserting `DecryptionFailed` and an empty
  output.
- **Round-trip and cross-platform:** a fixture file sealed on one platform must
  open on the other two in CI — this is the guarantee Option B exists to
  provide, so it must be tested, not assumed.
- **X.509 and CMS** (§5.11), against a test authority embedded in the
  suite (valid to 2126): every trust verdict, both PKCS #12 encryptions and
  a wrong password, and each refusal, with the stub build's
  `BackendUnavailable` checked where OpenSSL 3 is absent.
- **Hygiene:** `UltraCryptSecureBuffer` wipe-on-destroy verified; a test
  asserting no public header includes a backend header (the wrapped-engine
  rule, mechanically checked); ASan/UBSan on the `UltraCrypt` target.

---

## 8. Suggested rollout

| Stage | Contents |
|---|---|
| **1** | ✅ **Done** — backend ratified (libsodium); `UltraCryptSecureBuffer`, `UltraCrypt_SecureZero`, `UltraCrypt_ConstantTimeEquals`, random, SHA-1/SHA-2 hashing, HMAC-SHA-1/SHA-2, published test vectors |
| **2** | ✅ **Done** — AEAD (XChaCha20-Poly1305; AES-256-GCM interop path), Argon2id, HKDF. The Base32/64 codecs have since moved to UltraCanvasUtils (§5.7) |
| **3** | ◐ **All but one item** — the v1 document encryption rewritten on UltraCrypt as `UCDCryptoEnvelope` (§1.1), `AnchorPoint/net/Sha256.h` retired, the UCD v2 container written with its password protection (`UltraCanvasUCDContainer.h`), SQLite files encrypted at rest (`UltraDatabaseEncryption.h`), UltraVault's file backend shipped. Still to do: UCD v2's SuperVault key source (spec §4.4), which the container refuses to open so far |
| **4** | ◐ **Started** — Ed25519 signatures (§5.8), for UltraStore's signed catalog; AES-CBC for foreign formats (§5.9). Still optional: XChaCha20-Poly1305 at volume, key agreement |
| **5** | ✅ **Done** — X.509 and CMS on OpenSSL 3 (§5.11), for UltraMail's S/MIME; RSA / ECDSA checks (§5.12), for the UltraDBAdmin relay's sign-in |

Stage 1 alone unblocks UltraAuthenticator's OTP engine; Stage 2 unblocks its
storage layer and the UCD v2 format.

---

## 9. Open questions

**Resolved:**

- ~~Backend choice~~ — **libsodium** (§3.5), settled by the single-cipher ruling.
- ~~UCD default cipher~~ — **XChaCha20-Poly1305 only**, with Argon2id as the
  only KDF (§3.5–3.6). The spec has been updated accordingly.
- ~~Companion encodings~~ — **UltraCanvasUtils.** Base32 joins the existing
  Base64 there; UltraCrypt's copies are removed and it keeps only the
  secure-buffer Base32 decoder, which delegates (§5.7).
- ~~SHA-1 exposure~~ — **yes, exposed.** `UltraCryptHashAlgorithm::SHA1` stays
  available for hashing behind `allowLegacy`, and HMAC-SHA-1 is ungated, as
  RFC 6238 TOTP requires.
- ~~`UltraCanvasDocument`'s dormant encryption~~ — **leave it.** The file is
  out of the build and likely to be deleted; its encryption path was already
  superseded by `UCDCryptoEnvelope` (§1.1). Nothing further is to be done to it.
  *(Deleted on 2026-11-18.)*
- ~~Naming convention~~ — **keep the `UltraCrypt_` prefix** and the global
  namespace, matching UltraNet and UltraDatabase. The framework accepts having
  both patterns.
- ~~libsodium linkage~~ — **keep linking the distro package.** Consequence,
  stated so nobody rediscovers it: Ubuntu's 1.0.18 lacks `crypto_kdf_hkdf_*`,
  so HKDF remains this module's own RFC 5869 construction over
  `UltraCrypt_Hmac`, tested against the RFC vectors.

- ~~BLAKE3-256 as UCD v2 `SVLT` hash algorithm `1`~~ — **collapsed to
  SHA-256 only.** Code point `1` has been removed from `UCD-FileFormat-v2.md`;
  `0` = SHA-256 is the sole assigned value and readers reject anything else. A
  future algorithm would arrive with a record-version bump, consistent with the
  one-algorithm principle already applied to the cipher and KDF. The evidence
  the ruling rested on, kept so nobody has to redo the comparison:

  | | SHA-256 only | BLAKE3-256 as code point `1` |
  |---|---|---|
  | Availability | Already in libsodium (`crypto_hash_sha256`), already used by this module | In neither libsodium (which has BLAKE2b) nor OpenSSL 3.0; would mean vendoring the reference C implementation and registering a new third-party dependency |
  | Standardisation | FIPS 180-4 | None — a 2020 design with a single reference implementation |
  | Speed | Hardware-accelerated on every current x86 (SHA-NI) and ARMv8 CPU; the creation hash is computed once per document, so throughput is irrelevant | Fastest *software* hash available, but that headline compares against software SHA-256, not accelerated SHA-256 |
  | SuperVault service | One algorithm to implement and verify server-side | Two, plus a negotiation surface; every reader must handle a code point no writer may ever emit |
  | Diversity from SHA-2, if ever wanted | — | BLAKE2b-256 gives the same property for free from libsodium |

**Still open:** nothing. New questions go here.

## See also

- [Masterfile_modules.md](../../../Masterfile_modules.md) §7 — registry entry
- [UltraCanvasJSON](../../UltraCanvas/UltraCanvasJSON.md) — the wrapped-engine precedent
- [UCD File Format v2](../../UltraCanvas/UCD-FileFormat-v2.md) — the largest consumer
- [UltraAuthenticator investigation](../../UltraAuthenticator/UltraAuthenticator-Investigation.md)
- [UltraVault design](../../../UltraAI/Docs/UltraVault.md) — consumes UltraCrypt
