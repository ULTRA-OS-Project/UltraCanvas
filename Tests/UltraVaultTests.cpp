// Tests/UltraVaultTests.cpp
// Unit tests for the UltraVault module. Self-contained: no test framework, no
// UI stack, so it runs headless anywhere UltraVault builds.
//
// Coverage:
//  - memory backend: CRUD round trip, overwrite, NotFound, key validation,
//    prefix listing, lifecycle (Locked before Initialize, after Shutdown)
//  - file backend (skipped when UltraCrypt has no libsodium backend):
//    persistence across Shutdown/Initialize, wrong passphrase and a tampered
//    file both reported as AccessDenied with identical messages (no oracle),
//    fresh-vault creation, Delete persistence
//  - DeviceKeyVault (same skip rule): locked until unlocked, device-key
//    auto-unlock creates key + vault and a second instance reopens them,
//    profile-prefixed keys, no plaintext on disk, wrong / empty passphrase,
//    OAuth token sets beside the password slot, the names of what is stored
//    (ListNames), 0.1-format migration, the
//    "vault exists but no device key" case that must prompt, two vaults
//    taking turns, and four vaults used at once from four threads - one of
//    them the direct way - each reading back only its own; Holds() answers
//    without opening the file until it changes, and does not wait for a
//    vault that is open
//
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraVault/UltraVault.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraCanvasPathUtf8.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

static int g_failures = 0;
static int g_checks   = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static void TestMemoryBackend() {
    std::printf("memory backend\n");

    // Closed vault: operations report Locked, listing is empty.
    UltraVault::Shutdown();
    UltraVault::SecretValue value;
    Check(UltraVault::Get("ai.test.api_key", value).code ==
              UltraVault::ResultCode::Locked,
          "Get before Initialize is Locked");
    Check(!UltraVault::IsAvailable(), "closed vault is not available");
    Check(UltraVault::List().empty(), "closed vault lists nothing");

    UltraVault::Config config;
    config.backend = UltraVault::Backend::Memory;
    Check(UltraVault::Initialize(config).IsOk(), "memory Initialize");
    Check(UltraVault::IsAvailable(), "open vault is available");
    Check(UltraVault::GetBackendName() == "memory", "backend name");

    // Round trip with mime type.
    auto secret = UltraVault::SecretValue::FromString("sk-live-123");
    Check(UltraVault::Put("ai.anthropic.api_key", secret).IsOk(), "Put");
    Check(UltraVault::Get("ai.anthropic.api_key", value).IsOk(), "Get");
    Check(value.AsString() == "sk-live-123", "value round trip");
    Check(value.mimeType == "text/plain", "mime type round trip");

    // Overwrite.
    Check(UltraVault::Put("ai.anthropic.api_key",
                          UltraVault::SecretValue::FromString("sk-live-456"))
              .IsOk(),
          "overwrite Put");
    UltraVault::Get("ai.anthropic.api_key", value);
    Check(value.AsString() == "sk-live-456", "overwrite visible");

    // Missing keys and validation.
    Check(UltraVault::Get("ai.missing.key", value).code ==
              UltraVault::ResultCode::NotFound,
          "missing key is NotFound");
    Check(UltraVault::Put("has space", secret).code ==
              UltraVault::ResultCode::InvalidKey,
          "whitespace key rejected");
    Check(UltraVault::Put("", secret).code ==
              UltraVault::ResultCode::InvalidKey,
          "empty key rejected");

    // Prefix listing, sorted.
    UltraVault::Put("ai.openai.api_key",
                    UltraVault::SecretValue::FromString("sk-oa"));
    UltraVault::Put("ssh.id_ed25519",
                    UltraVault::SecretValue::FromString("key"));
    auto aiKeys = UltraVault::List("ai.");
    Check(aiKeys.size() == 2, "prefix listing count");
    Check(aiKeys.size() == 2 && aiKeys[0] == "ai.anthropic.api_key" &&
              aiKeys[1] == "ai.openai.api_key",
          "prefix listing sorted");
    Check(UltraVault::List().size() == 3, "full listing count");

    // Delete.
    Check(UltraVault::Delete("ssh.id_ed25519").IsOk(), "Delete");
    Check(UltraVault::Get("ssh.id_ed25519", value).code ==
              UltraVault::ResultCode::NotFound,
          "deleted key is NotFound");
    Check(UltraVault::Delete("ssh.id_ed25519").code ==
              UltraVault::ResultCode::NotFound,
          "double Delete is NotFound");

    // v0.1 stubs answer honestly instead of pretending.
    Check(!UltraVault::Import("/tmp/nothing").IsOk(), "Import is a stub");
    Check(!UltraVault::PromptUserForSecret("k", "p").IsOk(),
          "PromptUserForSecret is a stub");

    UltraVault::Shutdown();
    Check(UltraVault::Get("ai.anthropic.api_key", value).code ==
              UltraVault::ResultCode::Locked,
          "Get after Shutdown is Locked");
}

// Through PathFromUtf8, like everything else here: this suite runs on Windows
// too, where C's remove() reads the name in the ANSI code page.
static void RemoveFile(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(UltraCanvas::PathFromUtf8(path), ec);
}

static void TestFileBackend(const std::string& vaultPath) {
    std::printf("file backend\n");
    RemoveFile(vaultPath);

    auto openVault = [&vaultPath](const std::string& passphrase) {
        UltraVault::Config config;
        config.backend    = UltraVault::Backend::File;
        config.filePath   = vaultPath;
        config.passphrase = passphrase;
        return UltraVault::Initialize(config);
    };

    // Fresh vault: opens with no file, persists on first Put.
    Check(openVault("correct horse").IsOk(), "fresh vault opens");
    Check(UltraVault::GetBackendName() == "file", "backend name");
    Check(UltraVault::Put("ai.anthropic.api_key",
                          UltraVault::SecretValue::FromString("sk-persist"))
              .IsOk(),
          "Put persists");
    UltraVault::Shutdown();

    // Reopen with the right passphrase: the secret survived.
    Check(openVault("correct horse").IsOk(), "reopen with right passphrase");
    UltraVault::SecretValue value;
    Check(UltraVault::Get("ai.anthropic.api_key", value).IsOk() &&
              value.AsString() == "sk-persist",
          "secret survives reopen");

    // Delete persists too.
    UltraVault::Put("ai.tmp.key", UltraVault::SecretValue::FromString("x"));
    Check(UltraVault::Delete("ai.tmp.key").IsOk(), "Delete");
    UltraVault::Shutdown();
    openVault("correct horse");
    Check(UltraVault::Get("ai.tmp.key", value).code ==
              UltraVault::ResultCode::NotFound,
          "Delete survives reopen");
    UltraVault::Shutdown();

    // Wrong passphrase: AccessDenied.
    UltraVault::Result wrongPass = openVault("wrong pass");
    Check(wrongPass.code == UltraVault::ResultCode::AccessDenied,
          "wrong passphrase is AccessDenied");
    Check(!UltraVault::IsAvailable(), "vault stays closed on AccessDenied");

    // Tampered file: same code, same message — no oracle.
    {
        std::fstream f(UltraCanvas::PathFromUtf8(vaultPath),
                       std::ios::in | std::ios::out | std::ios::binary);
        f.seekg(0, std::ios::end);
        const long size = static_cast<long>(f.tellg());
        f.seekp(size - 1);
        char last = 0;
        f.seekg(size - 1);
        f.read(&last, 1);
        f.seekp(size - 1);
        last = static_cast<char>(last ^ 0x01);
        f.write(&last, 1);
    }
    UltraVault::Result tampered = openVault("correct horse");
    Check(tampered.code == UltraVault::ResultCode::AccessDenied,
          "tampered file is AccessDenied");
    Check(tampered.message == wrongPass.message,
          "wrong passphrase and tampering are indistinguishable");

    RemoveFile(vaultPath);
}

// ---- DeviceKeyVault ---------------------------------------------------------

namespace fs = std::filesystem;

static std::string ReadFileBytes(const fs::path& path) {
    std::ifstream is(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(is)),
                       std::istreambuf_iterator<char>());
}

// RFC 4648 Base64, enough to write a 0.1-format vault for the migration test.
static std::string TestBase64(const std::string& in) {
    static const char* alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    std::size_t i = 0;
    while (i + 2 < in.size()) {
        const uint32_t n = (static_cast<uint8_t>(in[i]) << 16) |
                           (static_cast<uint8_t>(in[i + 1]) << 8) |
                           static_cast<uint8_t>(in[i + 2]);
        out += alphabet[(n >> 18) & 63]; out += alphabet[(n >> 12) & 63];
        out += alphabet[(n >> 6) & 63];  out += alphabet[n & 63];
        i += 3;
    }
    if (i + 1 == in.size()) {
        const uint32_t n = static_cast<uint8_t>(in[i]) << 16;
        out += alphabet[(n >> 18) & 63]; out += alphabet[(n >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        const uint32_t n = (static_cast<uint8_t>(in[i]) << 16) |
                           (static_cast<uint8_t>(in[i + 1]) << 8);
        out += alphabet[(n >> 18) & 63]; out += alphabet[(n >> 12) & 63];
        out += alphabet[(n >> 6) & 63];  out += '=';
    }
    return out;
}

static const UltraVault::DeviceKeyVaultProfile kTestProfile{"test.vault", "test.app."};

// Two vaults in one process (two messenger providers, say): the process has
// one open UltraVault store, and Use() lets them take turns without either
// reading the other's.
static void TestDeviceKeyVaultTurns(const fs::path& dir) {
    using UltraVault::DeviceKeyVault;
    std::printf("device-key vaults taking turns\n");
    std::error_code ec;
    fs::remove_all(dir, ec);
    DeviceKeyVault first(UltraCanvas::PathToUtf8(dir / "first"), {"first.vault", "test.first."});
    DeviceKeyVault second(UltraCanvas::PathToUtf8(dir / "second"), {"second.vault", "test.second."});
    bool stored = false;
    Check(first.Use([&](DeviceKeyVault& v) { stored = v.Store("session", "one"); }) && stored, "Use stores in the first");
    Check(second.Use([&](DeviceKeyVault& v) { stored = v.Store("session", "two"); }) && stored, "Use stores in the second");
    Check(!first.IsUnlocked() && !second.IsUnlocked(), "Use closes the vault again");
    std::string a, b;
    Check(first.Use([&](DeviceKeyVault& v) { v.Retrieve("session", a); }) && a == "one", "the first reads its own");
    Check(second.Use([&](DeviceKeyVault& v) { v.Retrieve("session", b); }) && b == "two", "the second reads its own");
    // One left open the old way is opened afresh by Use, not trusted.
    Check(second.TryAutoUnlock(), "the second opened directly");
    a.clear();
    Check(first.Use([&](DeviceKeyVault& v) { v.Retrieve("session", a); }) && a == "one",
          "Use reopens the first even while the second is open");
    DeviceKeyVault nowhere;
    bool ran = false;
    Check(!nowhere.Use([&](DeviceKeyVault&) { ran = true; }) && !ran, "a vault that cannot open does not run the use");
    fs::remove_all(dir, ec);
}

// Several vaults used at once from several threads - ChatCube's three
// messenger providers, each with its own vault, each on its own network
// thread - and one of them used the old direct way (unlocked once, then
// Store / Retrieve) while the others take Use() turns. Every vault must read
// back only what it wrote, and nothing of one vault may land in another's
// file: the process has one open UltraVault store, so without an owner check
// a direct user's writes went into whichever vault had the store at that
// moment.
static void TestDeviceKeyVaultConcurrent(const fs::path& dir) {
    using UltraVault::DeviceKeyVault;
    std::printf("device-key vaults used at once\n");
    std::error_code ec;
    fs::remove_all(dir, ec);
    constexpr int kRounds = 40;
    const char* names[] = {"a", "b", "c"};
    std::atomic<int> wrongReads{0}, failedWrites{0}, failedUses{0};
    std::vector<std::thread> threads;
    for (const char* name : names) {
        threads.emplace_back([&, name]() {
            DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir / name),
                                 {std::string(name) + ".vault", "test." + std::string(name) + "."});
            for (int i = 0; i < kRounds; ++i) {
                const std::string value = std::string(name) + std::to_string(i);
                bool stored = false;
                std::string back;
                const bool used = vault.Use([&](DeviceKeyVault& v) {
                    stored = v.Store("session", value);
                    v.Retrieve("session", back);
                });
                if (!used) ++failedUses;
                else if (!stored) ++failedWrites;
                else if (back != value) ++wrongReads;
                // And read again in a turn of its own, after the others had theirs.
                back.clear();
                if (vault.Use([&](DeviceKeyVault& v) { v.Retrieve("session", back); }) && back != value) ++wrongReads;
            }
        });
    }
    // The direct user: opened once, then used as UltraMail uses its vault.
    std::atomic<int> directWrongReads{0}, directFailedWrites{0};
    threads.emplace_back([&]() {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir / "d"), {"d.vault", "test.d."});
        if (!vault.TryAutoUnlock()) {
            ++directFailedWrites;
            return;
        }
        for (int i = 0; i < kRounds; ++i) {
            const std::string value = "d" + std::to_string(i);
            if (!vault.Store("session", value)) { ++directFailedWrites; continue; }
            std::string back;
            if (!vault.Retrieve("session", back) || back != value) ++directWrongReads;
            std::this_thread::yield();
        }
        vault.Lock();
    });
    for (auto& t : threads) t.join();
    Check(failedUses == 0, "every Use() turn opened its vault (" + std::to_string(failedUses) + " did not)");
    Check(failedWrites == 0, "every Store() in a turn succeeded (" + std::to_string(failedWrites) + " failed)");
    Check(wrongReads == 0, "every turn read back its own value (" + std::to_string(wrongReads) + " wrong)");
    Check(directFailedWrites == 0, "the direct user's every Store() succeeded (" +
                                       std::to_string(directFailedWrites) + " failed)");
    Check(directWrongReads == 0, "the direct user read back its own value every time (" +
                                     std::to_string(directWrongReads) + " wrong)");

    // Afterwards, each file holds its own last value and nothing of the others.
    const std::string last = std::to_string(kRounds - 1);
    for (const char* name : {"a", "b", "c", "d"}) {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir / name),
                             {std::string(name) + ".vault", "test." + std::string(name) + "."});
        std::string back;
        std::vector<std::string> keys;
        Check(vault.Use([&](DeviceKeyVault& v) {
                  v.Retrieve("session", back);
                  keys = UltraVault::List("test.");
              }), std::string("vault ") + name + " opens afterwards");
        Check(back == name + last, std::string("vault ") + name + " kept its last value (got \"" + back + "\")");
        bool onlyOwn = true;
        for (const auto& key : keys) onlyOwn = onlyOwn && key.rfind("test." + std::string(name) + ".", 0) == 0;
        Check(onlyOwn && keys.size() == 1,
              std::string("vault ") + name + " holds only its own secret (" + std::to_string(keys.size()) + " keys)");
    }
    fs::remove_all(dir, ec);
}

static void TestDeviceKeyVault(const fs::path& dir) {
    using UltraVault::DeviceKeyVault;
    using UltraVault::UnlockStatus;
    std::printf("device-key vault\n");
    std::error_code ec;
    fs::remove_all(dir, ec);

    // Locked until unlocked, and a locked vault refuses rather than drops.
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(!vault.IsUnlocked(), "starts locked");
        Check(!vault.Store("erika", "pw"), "Store while locked is refused");
        std::string got;
        Check(!vault.Retrieve("erika", got) && got.empty(), "Retrieve while locked");
        Check(!vault.Has("erika"), "Has while locked");
        Check(vault.Unlock("") == UnlockStatus::WrongPassphrase,
              "empty passphrase is refused");
        Check(!vault.IsUnlocked(), "still locked after empty passphrase");
        Check(vault.KeyFor("erika") == "test.app.erika", "KeyFor uses the profile prefix");
        Check(vault.VaultPath() == UltraCanvas::PathToUtf8(dir / "test.vault"), "VaultPath uses the profile");
    }

    // A default-constructed vault has nowhere to go.
    {
        DeviceKeyVault none;
        Check(none.GetLastUnlockStatus() == UnlockStatus::Locked, "status is Locked before any unlock");
        Check(!none.TryAutoUnlock(), "no directory: auto-unlock fails");
        Check(none.GetLastUnlockStatus() == UnlockStatus::IoError,
              "no directory: auto-unlock says IoError");
        Check(none.Unlock("x") == UnlockStatus::IoError, "no directory: Unlock is IoError");
        Check(!none.PersistDeviceKey("x"), "no directory: no device key");
    }

    // First run: auto-unlock generates a device key and creates the vault.
    std::string secretOnDisk;
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.TryAutoUnlock(), "fresh directory auto-unlocks");
        Check(vault.IsUnlocked(), "unlocked after auto-unlock");
        Check(vault.GetLastUnlockStatus() == UnlockStatus::Ok, "status is Ok after auto-unlock");
        Check(fs::exists(dir / "device.key", ec), "device.key written");
        Check(ReadFileBytes(dir / "device.key").size() == 64, "device key is 32 random bytes as hex");
        Check(vault.TryAutoUnlock(), "auto-unlock is idempotent while open");

        Check(!vault.Has("erika"), "empty vault has nothing");
        Check(vault.Store("erika", "s3cr3t-p@ss"), "Store");
        Check(vault.Has("erika"), "Has after Store");
        std::string got;
        Check(vault.Retrieve("erika", got) && got == "s3cr3t-p@ss", "Retrieve round trip");
        Check(vault.Exists(), "vault file exists after the first write");
        Check(ReadFileBytes(vault.VaultPath()).find("s3cr3t-p@ss") == std::string::npos,
              "plaintext secret is not on disk");
        Check(!fs::exists(dir / "vault.key", ec), "the 0.1 key file is not written");

        // Stored under the namespaced key, visible through UltraVault itself.
        UltraVault::SecretValue raw;
        Check(UltraVault::Get("test.app.erika", raw).IsOk() && raw.AsString() == "s3cr3t-p@ss",
              "secret lives under the profile-prefixed UltraVault key");
        vault.Lock();
        Check(!vault.IsUnlocked(), "locked after Lock");
        Check(!vault.Has("erika"), "nothing readable after Lock");
    }

    // Second instance: the stored device key unlocks it and the secret is there.
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.Exists(), "vault file persists");
        Check(vault.TryAutoUnlock(), "device key reopens the vault");
        std::string got;
        Check(vault.Retrieve("erika", got) && got == "s3cr3t-p@ss", "secret survives reopen");

        // OAuth tokens beside the password slot: one sign-in method per account.
        Check(vault.MethodFor("erika") == UltraVault::SignInMethod::Password, "MethodFor password");
        Check(!vault.StoreOAuthTokens("erika", UltraVault::OAuthTokens{}), "empty token set refused");
        UltraVault::OAuthTokens t;
        t.accessToken = "acc"; t.refreshToken = "ref"; t.expiresAt = 1234567;
        Check(vault.StoreOAuthTokens("erika", t), "StoreOAuthTokens");
        Check(vault.MethodFor("erika") == UltraVault::SignInMethod::OAuth2, "MethodFor OAuth2");
        Check(!vault.Has("erika"), "token set drops the password slot");
        UltraVault::OAuthTokens back;
        Check(vault.RetrieveOAuthTokens("erika", back) && back.accessToken == "acc" &&
                  back.refreshToken == "ref" && back.expiresAt == 1234567,
              "token set round trip");
        Check(back.NeedsRefresh(1234567) && !back.NeedsRefresh(1234566), "NeedsRefresh at expiry");
        Check(vault.Store("erika", "pw2"), "Store password again");
        Check(!vault.HasOAuthTokens("erika"), "password drops the token set");
        Check(vault.StoreOAuthTokens("erika", t) && vault.RemoveOAuthTokens("erika") &&
                  vault.MethodFor("erika") == UltraVault::SignInMethod::NoSignIn,
              "RemoveOAuthTokens");
        Check(!vault.RemoveOAuthTokens("erika"), "removing absent tokens reports false");

        Check(vault.Remove("erika") == false, "Remove of an absent password reports false");
        Check(vault.Store("erika", "pw3") && vault.Remove("erika") && !vault.Has("erika"), "Remove");

        // What is stored, by name: this vault's entries, not another module's.
        std::vector<std::string> names = { "stale" };
        Check(vault.ListNames(names) && names.empty(), "ListNames of an empty vault is empty");
        Check(vault.Store("max", "pw") && vault.StoreOAuthTokens("erika", t) &&
                  UltraVault::Put("other.app.tom", UltraVault::SecretValue::FromString("x")).IsOk(),
              "entries of two accounts and of another module");
        Check(vault.ListNames(names) &&
                  names == std::vector<std::string>{ "erika.oauth.access", "erika.oauth.expires",
                                                     "erika.oauth.refresh", "max" },
              "ListNames names every entry under the prefix, without it");
        Check(vault.Remove("max") && vault.RemoveOAuthTokens("erika") &&
                  UltraVault::Delete("other.app.tom").IsOk(), "and they go again");
        vault.Lock();
    }

    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        std::vector<std::string> names = { "stale" };
        Check(!vault.ListNames(names) && names.empty(), "ListNames of a locked vault reports false");
    }

    // Wrong master password on an existing vault, no oracle beyond the status.
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.Unlock("not the passphrase") == UnlockStatus::WrongPassphrase,
              "wrong passphrase is WrongPassphrase");
        Check(vault.GetLastUnlockStatus() == UnlockStatus::WrongPassphrase,
              "and the status remembers it");
        Check(!vault.IsUnlocked(), "stays locked on wrong passphrase");
        vault.Lock();
    }

    // A vault that exists without a device key (made with a master password)
    // must not be replaced: auto-unlock reports false so the caller prompts,
    // and PersistDeviceKey() after a manual unlock makes the next run silent.
    {
        fs::remove(dir / "device.key", ec);
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(!vault.TryAutoUnlock(), "existing vault without a device key asks for a prompt");
        Check(vault.GetLastUnlockStatus() == UnlockStatus::Locked,
              "and says Locked: a password is needed, not a repair");
        Check(vault.Exists(), "the vault was not replaced");
        const std::string devicePass = ReadFileBytes(dir / "device.key");
        Check(devicePass.empty(), "no device key was invented");
    }
    fs::remove_all(dir, ec);

    // Migration: a 0.1-format vault (vault.key + creds.dat) is carried across
    // on the first unlock and its files removed; a stray key with no data is
    // dropped too.
    {
        fs::create_directories(dir, ec);
        const std::vector<uint8_t> key(32, 0x5A);
        {
            std::ofstream ks(dir / "vault.key", std::ios::binary);
            ks.write(reinterpret_cast<const char*>(key.data()),
                     static_cast<std::streamsize>(key.size()));
        }
        auto xorWith = [&key](const std::string& in) {
            std::string out = in;
            for (std::size_t i = 0; i < out.size(); ++i)
                out[i] = static_cast<char>(static_cast<uint8_t>(out[i]) ^ key[i % key.size()]);
            return out;
        };
        {
            std::ofstream os(dir / "creds.dat");
            os << TestBase64("legacy-acc") << '\t' << TestBase64(xorWith("old-password")) << '\n';
            os << TestBase64("json-acc") << '\t'
               << TestBase64(xorWith("{\"token\":\"t\"}")) << '\n';
            os << "not a record\n";
        }
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.TryAutoUnlock(), "legacy directory auto-unlocks (no vault file yet)");
        std::string got;
        Check(vault.Retrieve("legacy-acc", got) && got == "old-password", "legacy secret migrated");
        Check(vault.Retrieve("json-acc", got) && got == "{\"token\":\"t\"}", "legacy JSON blob migrated");
        Check(!fs::exists(dir / "creds.dat", ec), "creds.dat removed after migration");
        Check(!fs::exists(dir / "vault.key", ec), "vault.key removed after migration");
        Check(vault.Exists(), "migrated secrets are in the vault file");
        vault.Lock();
    }
    fs::remove_all(dir, ec);
    {
        fs::create_directories(dir, ec);
        { std::ofstream ks(dir / "vault.key", std::ios::binary); ks << "orphan"; }
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.TryAutoUnlock(), "orphan key directory auto-unlocks");
        Check(!fs::exists(dir / "vault.key", ec), "orphan 0.1 key file is dropped");
        vault.Lock();
    }
    fs::remove_all(dir, ec);
}

// A profile folder named in a script the Windows code page cannot spell - a
// Thai user name, here with an emoji. The device key's path used to reach the
// filesystem as a std::string, which Windows reads in the ANSI code page, so
// the key could not be found, written or protected and the vault never
// opened. Every path now goes through PathFromUtf8; on Linux and macOS this
// passes either way, and it is the case the Windows build has to get right.
static void TestDeviceKeyVaultInUtf8Folder(const fs::path& base) {
    using UltraVault::DeviceKeyVault;
    using UltraVault::UnlockStatus;
    std::printf("device-key vault in a Thai-and-emoji folder\n");
    const fs::path dir = base / UltraCanvas::PathFromUtf8(
            "\xE0\xB8\x97\xE0\xB8\x94\xE0\xB8\xAA\xE0\xB8\xAD\xE0\xB8\x9A "
            "\xF0\x9F\x94\x91 vault");   // "ทดสอบ 🔑 vault"
    std::error_code ec;
    fs::remove_all(base, ec);
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.TryAutoUnlock(), "a Thai-and-emoji folder auto-unlocks");
        Check(fs::exists(dir / "device.key", ec), "its device key is written there");
        Check(vault.Store("erika", "pw-utf8"), "and a secret stored there");
        vault.Lock();
    }
    {
        DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.TryAutoUnlock(), "the device key there reopens it");
        std::string got;
        Check(vault.Retrieve("erika", got) && got == "pw-utf8", "the secret survives reopen");
        vault.Lock();
    }
    fs::remove_all(base, ec);
}

static void TestDeviceKeyVaultPrimaryPassword(const fs::path& dir) {
    using UltraVault::DeviceKeyVault;
    using UltraVault::UnlockStatus;
    std::printf("device-key vault with a Primary Password\n");
    std::error_code ec;
    fs::remove_all(dir, ec);
    const std::string folder = UltraCanvas::PathToUtf8(dir);
    {
        DeviceKeyVault vault(folder, kTestProfile);
        Check(vault.TryAutoUnlock(), "a new vault opens with its device key");
        Check(!vault.NeedsPassphrase(), "and needs no passphrase");
        Check(vault.Store("erika", "pw-1"), "a secret stored");
        // Another module's entry in the same file is carried over too.
        Check(UltraVault::Put("cloud.acct.token", UltraVault::SecretValue::FromString("tok")).IsOk(),
              "another prefix's secret stored");
        Check(vault.ChangePassphrase("", "Korrekt Pferd Batterie", false) == UnlockStatus::Ok,
              "a Primary Password set (from the device key)");
        Check(!fs::exists(dir / "device.key", ec), "the device key is gone");
        Check(vault.NeedsPassphrase(), "the vault now needs its passphrase");
        std::string got;
        Check(vault.Retrieve("erika", got) && got == "pw-1", "the secret is still there");
        vault.Lock();
    }
    {
        DeviceKeyVault vault(folder, kTestProfile);
        Check(!vault.TryAutoUnlock() && vault.GetLastUnlockStatus() == UnlockStatus::Locked,
              "without the passphrase it stays locked");
        Check(vault.Unlock("wrong") == UnlockStatus::WrongPassphrase, "a wrong one is refused");
        Check(vault.Unlock("Korrekt Pferd Batterie") == UnlockStatus::Ok, "the Primary Password opens it");
        UltraVault::SecretValue other;
        Check(UltraVault::Get("cloud.acct.token", other).IsOk() && other.AsString() == "tok",
              "the other prefix's secret survived");
        // Use() with the typed passphrase: opened, used and closed in one turn.
        vault.Lock();
        std::string through;
        Check(vault.UseWithPassphrase("wrong", [&](DeviceKeyVault& v) { v.Retrieve("erika", through); }) ==
                  UnlockStatus::WrongPassphrase && through.empty(),
              "UseWithPassphrase refuses a wrong passphrase and runs nothing");
        Check(vault.UseWithPassphrase("Korrekt Pferd Batterie", [&](DeviceKeyVault& v) { v.Retrieve("erika", through); }) ==
                  UnlockStatus::Ok && through == "pw-1",
              "UseWithPassphrase opens it with the passphrase and reads");
        Check(!vault.IsUnlocked(), "and closes it again");
        Check(!vault.Use([](DeviceKeyVault&) {}), "Use() without the passphrase cannot open it");
        Check(vault.Unlock("Korrekt Pferd Batterie") == UnlockStatus::Ok, "the Primary Password opens it again");
        Check(vault.ChangePassphrase("not it", "x", false) == UnlockStatus::WrongPassphrase,
              "changing needs the current passphrase");
        Check(vault.Unlock("Korrekt Pferd Batterie") == UnlockStatus::Ok, "which still opens it");
        Check(vault.ChangePassphrase("Korrekt Pferd Batterie", "zweites Passwort", false) == UnlockStatus::Ok,
              "the Primary Password changed");
        vault.Lock();
        Check(vault.Unlock("Korrekt Pferd Batterie") == UnlockStatus::WrongPassphrase, "the old one no longer opens it");
        Check(vault.Unlock("zweites Passwort") == UnlockStatus::Ok, "the new one does");
        // Removed: a fresh device key, and the vault opens silently again.
        Check(vault.ChangePassphrase("zweites Passwort", DeviceKeyVault::NewDeviceKey(), true) == UnlockStatus::Ok,
              "the Primary Password removed");
        Check(fs::exists(dir / "device.key", ec) && !fs::exists(dir / "device.key.next", ec),
              "a device key is back");
        vault.Lock();
    }
    {
        DeviceKeyVault vault(folder, kTestProfile);
        Check(vault.TryAutoUnlock(), "it opens silently again");
        std::string got;
        Check(vault.Retrieve("erika", got) && got == "pw-1", "with its secret");
        // A swap interrupted after the new file was in place: the new key
        // waits in device.key.next and still opens it.
        const std::string next = DeviceKeyVault::NewDeviceKey();
        Check(vault.ChangePassphrase("", next, true) == UnlockStatus::Ok, "a new device key");
        vault.Lock();
        fs::rename(dir / "device.key", dir / "device.key.next", ec);
        Check(vault.TryAutoUnlock(), "a device.key.next left by an interrupted change opens it");
        Check(fs::exists(dir / "device.key", ec), "and becomes the device key");
        // A stale device key after an interrupted Primary Password: forgotten.
        Check(vault.ForgetDeviceKey() && !fs::exists(dir / "device.key", ec), "a device key forgotten");
        vault.Lock();
    }
    fs::remove_all(dir, ec);
}

// What Holds() answers while another vault is open, asked from a thread of its
// own: a call that opened the file would wait for the open vault. -1 when it
// did.
static int HoldsMeanwhile(UltraVault::DeviceKeyVault& asked, const std::string& account,
                          UltraVault::DeviceKeyVault& open) {
    int answer = -1;
    std::future<bool> later;
    open.Use([&](UltraVault::DeviceKeyVault&) {
        later = std::async(std::launch::async, [&]() { return asked.Holds(account); });
        if (later.wait_for(std::chrono::seconds(3)) == std::future_status::ready) answer = later.get() ? 1 : 0;
    });
    if (later.valid()) later.wait();
    return answer;
}

static void TestDeviceKeyVaultHolds(const fs::path& dir) {
    using UltraVault::DeviceKeyVault;
    using UltraVault::UnlockStatus;
    std::printf("device-key vault: what it holds, asked without opening it\n");
    std::error_code ec;
    fs::remove_all(dir, ec);
    const std::string folder = UltraCanvas::PathToUtf8(dir / "one");
    DeviceKeyVault vault(folder, kTestProfile);
    DeviceKeyVault other(UltraCanvas::PathToUtf8(dir / "other"), {"other.vault", "test.other."});

    Check(!DeviceKeyVault().Holds("session") && !vault.Holds(""), "no directory, no account: nothing held");
    Check(!vault.Holds("session"), "nothing held before there is a vault");
    Check(!fs::exists(dir / "one", ec), "and asking makes no vault, no device key and no folder");
    Check(HoldsMeanwhile(vault, "session", other) == 0, "nor does it wait for another vault that is open");

    Check(vault.Use([](DeviceKeyVault& v) { v.Store("session", "secret"); }), "a secret stored");
    Check(vault.Holds("session"), "it is held");
    Check(!vault.IsUnlocked(), "and the vault is closed after the question");
    Check(HoldsMeanwhile(vault, "session", other) == 1, "asked again: known, without opening the file");
    Check(!vault.Holds("password"), "another account's secret is not there");
    Check(HoldsMeanwhile(vault, "password", other) == 0, "which is known from then on too");

    // Written in this process, by whichever object: known without a look.
    DeviceKeyVault again(folder, kTestProfile);
    Check(again.Use([](DeviceKeyVault& v) { v.Store("password", "p"); }), "stored through a second object");
    Check(HoldsMeanwhile(vault, "password", other) == 1, "the first knows of it");
    Check(HoldsMeanwhile(vault, "session", other) == 1, "and still of the rest");
    Check(again.Use([](DeviceKeyVault& v) { v.Remove("session"); }), "removed through the second");
    Check(HoldsMeanwhile(vault, "session", other) == 0, "the first knows of that as well");
    Check(HoldsMeanwhile(vault, "password", other) == 1, "and still of the rest");

    // Changed by somebody else: the file as it was before, put back.
    const fs::path file = UltraCanvas::PathFromUtf8(vault.VaultPath());
    fs::copy_file(file, dir / "kept", fs::copy_options::overwrite_existing, ec);
    Check(vault.Use([](DeviceKeyVault& v) { v.Remove("password"); }) && !vault.Holds("password"), "removed again");
    fs::copy_file(dir / "kept", file, fs::copy_options::overwrite_existing, ec);
    Check(vault.Holds("password"), "a file changed from outside is read again");
    fs::remove(file, ec);
    Check(!vault.Holds("password"), "a file removed holds nothing");
    fs::copy_file(dir / "kept", file, fs::copy_options::overwrite_existing, ec);

    // A device key that does not open the file: no answer, and none tried
    // again until one of the two changes.
    const fs::path keyFile = dir / "one" / "device.key";
    fs::copy_file(keyFile, dir / "key", fs::copy_options::overwrite_existing, ec);
    { std::ofstream out(keyFile, std::ios::binary | std::ios::trunc); out << "not the key"; }
    Check(!vault.Holds("password") && vault.GetLastUnlockStatus() == UnlockStatus::WrongPassphrase,
          "a file its key does not open");
    Check(HoldsMeanwhile(vault, "password", other) == 0, "is not tried again and again");
    fs::copy_file(dir / "key", keyFile, fs::copy_options::overwrite_existing, ec);
    Check(vault.Holds("password"), "the right key back: read again");

    // An application that unlocks its vault and keeps it so.
    Check(vault.TryAutoUnlock() && vault.Store("erika", "pw") && vault.Holds("erika") && !vault.Holds("bernd"),
          "asked of an unlocked vault");
    Check(vault.IsUnlocked(), "which stays unlocked");
    UltraVault::OAuthTokens tokens;
    tokens.accessToken = "a";
    Check(vault.StoreOAuthTokens("erika", tokens) && !vault.Holds("erika"), "tokens drop the password, and it is known");
    Check(vault.Store("erika", "pw") && vault.Holds("erika"), "a password drops the tokens, and is known");

    // Behind a Primary Password the file does not open without it.
    Check(vault.ChangePassphrase("", "Korrekt Pferd Batterie", false) == UnlockStatus::Ok, "a Primary Password set");
    vault.Lock();
    Check(!vault.Holds("erika") && vault.NeedsPassphrase(), "no answer without it: NeedsPassphrase says why");
    fs::remove_all(dir, ec);
}

int main() {
    std::printf("UltraVault tests\n");

    TestMemoryBackend();

    UltraCrypt_Initialize();
    if (UltraCrypt_IsAvailable()) {
        TestFileBackend("ultravault_test.vault");
        TestDeviceKeyVault(fs::temp_directory_path() / "ultravault_devicekey_test");
        TestDeviceKeyVaultTurns(fs::temp_directory_path() / "ultravault_devicekey_turns");
        TestDeviceKeyVaultConcurrent(fs::temp_directory_path() / "ultravault_devicekey_concurrent");
        TestDeviceKeyVaultInUtf8Folder(fs::temp_directory_path() / "ultravault_utf8_test");
        TestDeviceKeyVaultPrimaryPassword(fs::temp_directory_path() / "ultravault_primary_password");
        TestDeviceKeyVaultHolds(fs::temp_directory_path() / "ultravault_devicekey_holds");
    } else {
        std::printf("file backend: SKIPPED (UltraCrypt backend "
                    "unavailable — built without libsodium)\n");
        // Without crypto the file backend must refuse, not degrade.
        UltraVault::Config config;
        config.backend    = UltraVault::Backend::File;
        config.filePath   = "ultravault_test.vault";
        config.passphrase = "pass";
        Check(UltraVault::Initialize(config).code ==
                  UltraVault::ResultCode::BackendUnavailable,
              "file backend refuses without crypto");
        // And the device-key vault says so rather than pretending to open.
        const fs::path dir = fs::temp_directory_path() / "ultravault_devicekey_test";
        UltraVault::DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir), kTestProfile);
        Check(vault.Unlock("pass") == UltraVault::UnlockStatus::Unavailable,
              "device-key vault reports Unavailable without crypto");
        Check(!vault.TryAutoUnlock() && !fs::exists(dir / "device.key"),
              "no device key is left behind when the vault cannot be created");
        // And it says why, so an application can tell the user this build
        // cannot keep passwords - not just that the vault did not open.
        Check(vault.GetLastUnlockStatus() == UltraVault::UnlockStatus::Unavailable,
              "auto-unlock without crypto says Unavailable");
        Check(UltraVault::DeviceKeyVault::DescribeUnlockStatus(vault.GetLastUnlockStatus())
                      .find("libsodium") != std::string::npos,
              "and its description names the missing library");
        std::error_code ec;
        fs::remove_all(dir, ec);
    }

    for (UltraVault::UnlockStatus st : {UltraVault::UnlockStatus::Ok,
                                         UltraVault::UnlockStatus::WrongPassphrase,
                                         UltraVault::UnlockStatus::Unavailable,
                                         UltraVault::UnlockStatus::IoError,
                                         UltraVault::UnlockStatus::Locked}) {
        Check(!UltraVault::DeviceKeyVault::DescribeUnlockStatus(st).empty() &&
                  UltraVault::DeviceKeyVault::DescribeUnlockStatus(st) != "unknown reason",
              "every unlock status has words");
    }

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
