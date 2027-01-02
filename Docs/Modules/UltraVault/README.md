# UltraVault

**Credential and secret storage for every ULTRA OS app.**
Sibling of `UltraCanvas` (UI), `UltraNet` (networking), `UltraCrypt`
(cryptography), `UltraDatabase` (storage) and `UltraAI` (AI capabilities).

UltraVault is the single system-level home for API keys, tokens, passphrases
and any other secret, so that no application, plugin or sibling module rolls
its own storage. A secret is stored once under a namespaced key and every
consumer — UltraAI resolving a provider key, UltraCloud holding an OAuth
refresh token, a mail or FTP client keeping a password — reads it back through
the same call.

> **Status (v0.1):** the memory backend (CI / ephemeral) and the encrypted-file
> backend are implemented and tested — Argon2id key derivation with the cost
> parameters stored in the file header, XChaCha20-Poly1305 AEAD with that
> header authenticated as associated data, all via **UltraCrypt**. Sources
> under `UltraCanvas/{include,core}/UltraVault/`, target `UltraVault`, header
> `<UltraVault/UltraVault.h>`, `namespace UltraVault`, unit tests in
> `Tests/UltraVaultTests.cpp`. Platform-native backends (libsecret / Keychain /
> Credential Manager), `Import` and `PromptUserForSecret` are planned.
>
> The full design document — why a dedicated module, the backend comparison
> and the key-naming contract — is
> [`UltraAI/Docs/UltraVault.md`](../../../UltraAI/Docs/UltraVault.md).

---

## Why a module

Every mature platform converges on one system service for secrets — Keychain
on macOS, Credential Manager on Windows, the Secret Service (`libsecret`) on
Linux, Keystore on Android — instead of asking each application to invent its
own. Credential storage does not belong inside the consumer module: UltraAI,
UltraNet, file managers, Git tools, package managers and OAuth-using apps all
need the same thing, and each in-app re-implementation is another place to get
key derivation, wiping and file tampering wrong.

Keeping it separate also keeps the migration path open: when ULTRA OS gains a
kernel-mediated secret store, it becomes one more UltraVault backend and the
public C++ surface does not change.

## Backends

| Backend | State | Notes |
|---|---|---|
| `Memory` | implemented | Process-lifetime store, nothing persisted. Used by CI and tests, and the `Auto` fallback when nothing else is configured. |
| `File` | implemented | One encrypted vault file. Argon2id-derived key (parameters in the header), XChaCha20-Poly1305 AEAD through UltraCrypt. |
| `Libsecret` / `Keychain` / `CredMan` | planned | Host keyrings behind the same surface. |
| `Native` | planned | Kernel-mediated ULTRA OS store. |

`Backend::Auto` picks `File` when a vault path is configured (`Config::filePath`
or the `ULTRAVAULT_FILE` environment variable) and `Memory` otherwise.

## Design rules

- **Nothing throws.** Every fallible operation returns `UltraVault::Result`
  (`Success`, `NotFound`, `AccessDenied`, `Locked`, `BackendUnavailable`,
  `InvalidKey`, `IoError`, `Unknown`).
- **No oracle.** A wrong passphrase and a tampered vault file report the same
  `AccessDenied` with the same message, so the file cannot be used to test
  guesses.
- **Secrets do not linger.** `Initialize()` wipes the passphrase in the
  caller's `Config` after adopting it; `Shutdown()` wipes the decrypted store
  and the derived key.
- **Namespaced keys.** `<vendor>.<app>.<purpose>` — e.g. `ai.anthropic.api_key`.

## Public surface

```cpp
#include <UltraVault/UltraVault.h>

UltraVault::Config config;
config.backend    = UltraVault::Backend::File;
config.filePath   = "/home/user/.config/ultraos/secrets.vault";
config.passphrase = passphraseFromUser;      // wiped in place by Initialize

if (!UltraVault::Initialize(config).IsOk()) return;

UltraVault::Put("ai.anthropic.api_key",
                UltraVault::SecretValue::FromString(key));

UltraVault::SecretValue value;
if (UltraVault::Get("ai.anthropic.api_key", value).IsOk()) {
    UseApiKey(value.AsString());
}

for (const std::string& key : UltraVault::List("ai.")) { /* … */ }

UltraVault::Delete("ai.anthropic.api_key");
UltraVault::Shutdown();
```

| Group | Functions |
|---|---|
| Lifecycle | `Initialize()`, `Initialize(Config&)`, `Shutdown()`, `IsAvailable()`, `GetBackendName()` |
| Secrets | `Put(key, SecretValue, SecretAcl = {})`, `Get(key, out)`, `Delete(key)`, `List(prefix = "")` |
| Bootstrap (planned) | `Import(sourcePath)`, `PromptUserForSecret(key, prompt)` |

`SecretValue` carries arbitrary bytes plus a MIME type (`text/plain`,
`application/x-pem`, …). `SecretAcl` records the owning app id, additional
readers and a "requires user presence" flag; the memory and file backends
store it, OS-native backends will enforce it.

## Per-application vaults: `DeviceKeyVault`

An application that keeps a password or a token set per account does not
drive `Initialize`/`Put`/`Get` itself. It uses `UltraVault::DeviceKeyVault`
(`<UltraVault/UltraVaultDeviceKeyVault.h>`, same target): one encrypted
vault file in a directory the application owns, unlocked without a prompt
by a random passphrase kept owner-only in `device.key` beside it — the
posture of Thunderbird with no Primary Password: encrypted at rest, no
prompt, and the key is readable by whoever can read the directory. A
`DeviceKeyVaultProfile` — the vault file name and the key prefix in the
`<vendor>.<app>.` convention — tells one application's vault from another's.

```cpp
#include <UltraVault/UltraVaultDeviceKeyVault.h>

// Usually a one-line subclass per application fixes the profile
// (Apps/UltraMail/engine/UltraMailCredentialVault.h is the pattern).
UltraVault::DeviceKeyVault vault(dataDir + "/vault",
                                 {"ultramail.vault", "mail.ultramail."});

// First run: a device key is generated and the vault created. Later runs:
// the key unlocks it. False when a vault exists that was made with a master
// password (Locked: prompt once, Unlock(), then PersistDeviceKey()), when
// this build has no crypto backend (Unavailable) or when the folder cannot be
// written (IoError) - GetLastUnlockStatus() says which.
if (!vault.TryAutoUnlock()) {
    // "cannot open the credential vault: this build has no encryption
    // library (UltraCrypt was built without libsodium), so it cannot keep
    // passwords". Store() will refuse, not drop.
    Report("cannot open the credential vault: " +
           UltraVault::DeviceKeyVault::DescribeUnlockStatus(vault.GetLastUnlockStatus()));
}

vault.Store("erika@example.com", password);         // key mail.ultramail.erika@example.com
std::string got;
if (vault.Retrieve("erika@example.com", got)) { /* … */ }

UltraVault::OAuthTokens tokens = { access, refresh, expiresAt };
vault.StoreOAuthTokens("erika@example.com", tokens); // drops the password slot
switch (vault.MethodFor("erika@example.com")) { /* None / Password / OAuth2 */ }

vault.Lock();                                       // wipes the derived key
```

| Group | Members |
|---|---|
| Taking turns | `Use(function)`, `UseWithPassphrase(passphrase, function)` - opens this vault's file, runs the function, closes it again, under the lock every `DeviceKeyVault` in the process shares. The process has **one** open UltraVault store, so two vaults in one program (two messenger providers, say) take turns in it; a vault unlocked directly keeps working too - it re-opens its own file before each read or write when another vault took the store meanwhile (see below) |
| Unlocking | `TryAutoUnlock()`, `Unlock(passphrase) -> UnlockStatus`, `GetLastUnlockStatus()` (why the last attempt left it closed), `DescribeUnlockStatus(status)` (that, in English words, for a log), `UnlockStatusText(status)` from `UltraVaultText.h` (in the person's language, for a window), `PersistDeviceKey(passphrase)`, `IsUnlocked()`, `Lock()`, `Exists()`, `VaultPath()` |
| A Primary Password | `NeedsPassphrase()` (a vault without a device key: it opens only with its passphrase), `ChangePassphrase(current, new, keepAsDeviceKey)`, `NewDeviceKey()`, `ForgetDeviceKey()` - see below |
| Secrets | `Store(account, secret)`, `Retrieve(account, out)`, `Has(account)`, `Holds(account)` (whether there is one, without opening the file each time - see below), `Remove(account)`, `KeyFor(account)`, `ListNames(names)` (the name of every entry under this vault's prefix, without it - to find the secrets of accounts the application no longer has; no secret is read) |
| OAuth2 token sets | `StoreOAuthTokens`, `RetrieveOAuthTokens`, `HasOAuthTokens`, `RemoveOAuthTokens`, `MethodFor(account) -> SignInMethod` |

`UnlockStatus` tells a wrong master password (`WrongPassphrase` — also what a
tampered file reports) from a build that cannot open a vault at all
(`Unavailable`: UltraCrypt without libsodium) and from a path that cannot be
written (`IoError`); after `TryAutoUnlock()`, `Locked` means a vault made with
a master password and no device key. An empty passphrase is refused. The
directory is a UTF-8 path on every platform: a profile folder named in Thai or
Cyrillic opens like an ASCII one on Windows too (before 0.2.0 the device
key's path reached the filesystem through the ANSI code page, and such a
folder never opened). A vault in the 0.1 format
the applications used before UltraVault (secrets XOR-ed against a `vault.key`
sidecar, one line per account in `creds.dat`) is carried across on the first
successful unlock and its files removed.

**A Primary Password.** By default the vault opens with its device key, so the
user is never asked - and anything running as the user can open it too. An
application offers a Primary Password by re-encrypting the file under a
passphrase the user types and dropping the device key:

<!-- doc-check: UltraVault::DeviceKeyVault vault; std::string typed, current; -->
```cpp
vault.ChangePassphrase("", typed, false);              // set: "" = the device key opens it now
vault.NeedsPassphrase();                               // true from now on: ask at every start
vault.ChangePassphrase(current, typed, false);         // change
vault.ChangePassphrase(current, UltraVault::DeviceKeyVault::NewDeviceKey(), true);   // remove
std::string secret;
vault.UseWithPassphrase(typed, [&](UltraVault::DeviceKeyVault& v) { v.Retrieve("identity", secret); });
```

`UseWithPassphrase(passphrase, function)` is `Use()` for such a vault: it
opens the file with the typed passphrase, runs the function and closes it
again in one turn of the process's lock, so no other vault takes the store
in between - a vault with no device key cannot re-open by itself, and an
`Unlock()` followed by a `Retrieve()` could find another module's file open
by then (ChatCube's identity behind a password, next to its Matrix and
Telegram vaults). It answers what `Unlock()` did; the function runs only on
`Ok`.

`ChangePassphrase` proves the current passphrase by opening the file with it,
carries every secret in the file over - whatever its prefix, another module's
too - into a new file under a new salt, and swaps it in only once it is
complete: interrupted, the old file and its passphrase stay. A kept device
key is written beside the old one first (`device.key.next`, which
`TryAutoUnlock` also tries), so whenever the new file is in place a key that
opens it is on disk. A device key left by an interrupted change to a Primary
Password no longer opens the file; the application asks for the passphrase
and, once it works, calls `ForgetDeviceKey()`.

**Is there a secret?** Opening a vault derives its key, which is slow on
purpose (Argon2id: about a tenth of a second and 64 MB), so a question asked
at every event - "is somebody signed in here?" - must not open it. It is put
to `Holds(account)`, on a vault that may well be closed:

<!-- doc-check: UltraVault::DeviceKeyVault vault; -->
```cpp
if (vault.Holds("session")) { /* sign in with what is stored */ }
```

It opens the file (as `Use()` does) the first time, and again only once the
file or its device key has changed; between, the answer comes from memory and
waits for no other vault. Only the yes or no is remembered, for the accounts
asked for, never a secret, and every `Store` and `Remove` in the process keeps
it right. A vault with no file yet holds nothing, and asking makes none.
Behind a Primary Password the file cannot be opened for the question: ask
`NeedsPassphrase()` first.

UltraVault itself is one store per process, so several `DeviceKeyVault`s
in one program - ChatCube's three messenger providers, each with its own
vault on its own network thread - take turns in it. Every call takes one
lock the whole process shares, the vault whose file the store holds is
remembered, and a vault that finds another's file open re-opens its own
(with its device key) before it reads or writes: `Store()` never lands in
another vault's file and `Retrieve()` never answers from one, whether the
vault is used through `Use()` or unlocked once and used directly. Until
0.3.0 a direct user's secrets went into whichever vault held the store at
that moment, its own file lost them, and its `Lock()` closed the other
vault under its user; `Tests/UltraVaultTests.cpp` now drives four vaults
from four threads to hold this. A vault unlocked with a passphrase of its
own (no device key) cannot re-open silently: its calls then fail with
`Locked` rather than touch the wrong file.

## Consumers

- **UltraAI** — `ProviderConfig::apiKeyVaultRef` resolves through
  `UltraVault::Get` when built with `ULTRAAI_USE_ULTRAVAULT` (on by default
  in-tree); see `Docs/Modules/UltraAI/README.md`.
- **UltraCloud** — `VaultSecretStore` keeps cloud account credentials in
  whichever vault the application opened, under `cloud.<accountId>.*`; there
  is no file store of its own any more.
- **UltraFiler** — its own `DeviceKeyVault` (`ultrafiler.vault` /
  `files.ultrafiler.`) under the config directory, holding the remote-drive
  credentials through UltraCloud's `VaultSecretStore`.
- **UltraMail** and **EmailCleaner** — `UltraMail::CredentialVault`
  (`Apps/UltraMail/engine/UltraMailCredentialVault.h`) is `DeviceKeyVault`
  with the profile `ultramail.vault` / `mail.ultramail.`; mail passwords and
  OAuth2 token sets per account.
- **UltraSocial** — `UltraSocial::CredentialVault`
  (`Apps/UltraSocial/engine/UltraSocialCredentialVault.h`), profile
  `ultrasocial.vault` / `social.ultrasocial.`; one credential blob per account.

## Third-party dependencies

None of its own: the cryptography comes from the **UltraCrypt** sibling
(libsodium). See [`Docs/Dependencies.md`](../../Dependencies.md).
