// Apps/UltraAuthenticator/AccountStore.cpp
// Version: 0.2.0 - its messages are whole sentences in the person's language
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "AccountStore.h"

#include "AccountExport.h"
#include "UltraCrypt/OtpAuthUri.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstring>

namespace UltraCanvas {
namespace Authenticator {

namespace {

// Wraps a URI string in a secure buffer for storage, wiping the source. The
// URI carries the Base32 secret, so it is exactly as sensitive as the seed and
// must not sit in a plain std::string any longer than necessary.
UltraCryptSecureBuffer AdoptUri(std::string& uri) {
    return UltraCryptSecureBuffer::AdoptString(uri);
}

// Copies a stored value back out as a string for parsing, then the caller
// wipes it. Kept in one place so every call site wipes the same way.
std::string CopyOutUri(const UltraCryptSecureBuffer& value) {
    return std::string(reinterpret_cast<const char*>(value.Data()),
                       value.GetSize());
}

void WipeString(std::string& s) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
}

// What the parser refused, for the person at the screen: a sentence for what
// a scanned code or a typed key can be, the parser's own words for the rest.
std::string OtpMessage(const Otp::Result& refused) {
    switch (refused.problem) {
        case Otp::Problem::NotOtpAuth:
            return Tr("That is not the setup code of an account.");
        case Otp::Problem::MigrationUri:
            return Tr("That code holds several accounts exported by another app, which cannot be read here. "
                      "Add the accounts one by one.");
        case Otp::Problem::SecretNotBase32:
            return Tr("That setup key is not valid: a setup key has only the letters A to Z and the digits 2 to 7.");
        case Otp::Problem::SecretTooShort:
            // Base32 carries five bits a character.
            return TrF("That setup key is too short: it needs at least {0} characters.", (Otp::kMinSecretBytes * 8 + 4) / 5);
        default:
            return TrF("The account cannot be read: {0}", refused.message);
    }
}

StoreResult TooManyAttempts(uint32_t waitSeconds) {
    return StoreResult::Error(StoreResultCode::TooManyAttempts,
                              TrN("Too many wrong passwords. Try again in {n} second.",
                                  "Too many wrong passwords. Try again in {n} seconds.", waitSeconds));
}

} // namespace

std::string AccountStore::MakeKey(const Otp::Parameters& params) {
    std::string key = params.issuer.empty()
                          ? params.accountName
                          : params.issuer + ":" + params.accountName;
    if (key.size() > kMaxAccountKeyLength) key.resize(kMaxAccountKeyLength);
    return key;
}

StoreResult AccountStore::Create(const std::string& path,
                                 const UltraCryptSecureBuffer& password) {
    StoreResult created = vault_.Create(path, password);
    if (created) path_ = path;
    return created;
}

StoreResult AccountStore::Open(const std::string& path,
                               const UltraCryptSecureBuffer& password) {
    StoreResult opened = vault_.Open(path, password);
    if (opened) path_ = path;
    return opened;
}

void AccountStore::Close() {
    vault_.Close();
    path_.clear();
    throttle_.RecordSuccess();   // a fresh session starts with a clean slate
}

void AccountStore::Lock() {
    // Keep path_: that is the whole difference from Close().
    vault_.Close();
}

StoreResult AccountStore::Attach(const std::string& path) {
    if (vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("The vault is already open."));
    }
    if (!EncryptedFileStore::Exists(path)) {
        return StoreResult::Error(StoreResultCode::NotFound,
                                  TrF("The vault file does not exist: {0}", path));
    }
    path_ = path;
    throttle_.RecordSuccess();   // a fresh session starts with a clean slate
    return StoreResult::Ok();
}

StoreResult AccountStore::Unlock(const UltraCryptSecureBuffer& password,
                                 int64_t nowUnix) {
    if (path_.empty()) {
        return StoreResult::Error(StoreResultCode::NotOpen,
                                  Tr("No vault is open."));
    }
    if (vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("The vault is already open."));
    }
    // The throttle is consulted before the password so that a refused attempt
    // costs nothing and reveals nothing: the caller learns only that it has to
    // wait, which it was already told.
    const uint32_t wait = throttle_.SecondsUntilAllowed(nowUnix);
    if (wait > 0) {
        return TooManyAttempts(wait);
    }
    StoreResult opened = vault_.Open(path_, password);
    if (!opened) {
        if (opened.code == StoreResultCode::AuthenticationFailed) {
            throttle_.RecordFailure(nowUnix);
        }
        return opened;
    }
    throttle_.RecordSuccess();
    return StoreResult::Ok();
}

StoreResult AccountStore::AddFromUri(const std::string& otpauthUri,
                                     std::string& outKey) {
    outKey.clear();
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    // Validate before storing. A URI that cannot be parsed back is a URI that
    // silently loses an account, so parsing is the gate for writing.
    Otp::Parameters params;
    UltraCryptSecureBuffer secret;
    Otp::Result parsed = Otp::ParseOtpAuthUri(otpauthUri, params, secret);
    if (!parsed) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  OtpMessage(parsed));
    }

    const std::string key = MakeKey(params);
    if (key.empty()) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("Enter the account name."));
    }

    // Refuse to clobber. Replacing an account silently destroys a second
    // factor; the caller must Remove first and mean it.
    UltraCryptSecureBuffer existing;
    if (vault_.Get(key, existing)) {
        return StoreResult::Error(StoreResultCode::AlreadyExists,
                                  TrF("There is already an account named \"{0}\".", key));
    }

    // Re-build the URI from the validated parameters rather than storing the
    // caller's bytes verbatim: what goes in the vault is then always in our
    // own canonical form, with no unknown parameters or odd encoding riding
    // along to be replayed later.
    std::string canonical;
    Otp::Result built = Otp::BuildOtpAuthUri(params, secret, canonical);
    if (!built) {
        WipeString(canonical);
        return StoreResult::Error(StoreResultCode::InternalError, OtpMessage(built));
    }

    UltraCryptSecureBuffer value = AdoptUri(canonical);
    StoreResult put = vault_.Put(key, value);
    if (!put) return put;

    outKey = key;
    return StoreResult::Ok();
}

StoreResult AccountStore::Remove(const std::string& key) {
    return vault_.Delete(key);
}

StoreResult AccountStore::Update(const std::string& key,
                                 const Otp::Parameters& newParams,
                                 std::string& outKey) {
    outKey.clear();
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    // Load first: this both proves the account exists and yields the seed,
    // which the rewrite has to carry across unchanged.
    Otp::Parameters current;
    UltraCryptSecureBuffer secret;
    StoreResult loaded = LoadEntry(key, current, secret);
    if (!loaded) return loaded;

    const std::string newKey = MakeKey(newParams);
    if (newKey.empty()) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("Enter the account name."));
    }

    // BuildOtpAuthUri is the validator, exactly as on the add path: parameters
    // that could not be written back out are parameters that would lose the
    // account, so they are rejected before anything is written.
    std::string canonical;
    Otp::Result built = Otp::BuildOtpAuthUri(newParams, secret, canonical);
    if (!built) {
        WipeString(canonical);
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  OtpMessage(built));
    }

    UltraCryptSecureBuffer value = AdoptUri(canonical);
    StoreResult replaced = vault_.Replace(key, newKey, value);
    if (!replaced) return replaced;

    outKey = newKey;
    return StoreResult::Ok();
}

StoreResult AccountStore::ChangePassword(
    const UltraCryptSecureBuffer& currentPassword,
    const UltraCryptSecureBuffer& newPassword) {
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }
    if (newPassword.GetSize() == 0) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("Choose a new master password."));
    }

    // Verify the current password against the file rather than against the
    // open session. Being unlocked says somebody knew the password at launch;
    // it does not say the person asking for a change does.
    {
        EncryptedFileStore probe;
        StoreResult opened = probe.Open(path_, currentPassword);
        if (!opened) {
            return StoreResult::Error(StoreResultCode::AuthenticationFailed,
                                      Tr("That password is not right."));
        }
        probe.Close();
    }

    return vault_.ChangePassword(newPassword);
}

StoreResult AccountStore::VerifyPassword(const UltraCryptSecureBuffer& password) const {
    EncryptedFileStore probe;
    StoreResult opened = probe.Open(path_, password);
    if (!opened) {
        return StoreResult::Error(StoreResultCode::AuthenticationFailed,
                                  Tr("That password is not right."));
    }
    probe.Close();
    return StoreResult::Ok();
}

StoreResult AccountStore::EnableRecovery(const UltraCryptSecureBuffer& masterPassword,
                                         const UltraCryptSecureBuffer& serverShare,
                                         const std::string& escrowId,
                                         const std::string& serviceUrl) {
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }
    StoreResult verified = VerifyPassword(masterPassword);
    if (!verified) return verified;
    return vault_.EnableRecovery(serverShare, escrowId, serviceUrl);
}

StoreResult AccountStore::DisableRecovery(const UltraCryptSecureBuffer& masterPassword) {
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }
    StoreResult verified = VerifyPassword(masterPassword);
    if (!verified) return verified;
    return vault_.DisableRecovery();
}

VaultRecoveryInfo AccountStore::LockedRecoveryInfo() const {
    VaultRecoveryInfo info;
    if (!path_.empty()) EncryptedFileStore::ReadRecoveryInfo(path_, info);
    return info;
}

StoreResult AccountStore::Recover(const UltraCryptSecureBuffer& serverShare,
                                  const UltraCryptSecureBuffer& newPassword,
                                  int64_t nowUnix) {
    if (path_.empty()) {
        return StoreResult::Error(StoreResultCode::NotOpen,
                                  Tr("No vault is open."));
    }
    if (vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("The vault is already open."));
    }
    const uint32_t wait = throttle_.SecondsUntilAllowed(nowUnix);
    if (wait > 0) {
        return TooManyAttempts(wait);
    }
    StoreResult opened = vault_.OpenWithRecovery(path_, serverShare, newPassword);
    if (!opened) {
        if (opened.code == StoreResultCode::AuthenticationFailed) {
            throttle_.RecordFailure(nowUnix);
        }
        return opened;
    }
    throttle_.RecordSuccess();
    return StoreResult::Ok();
}

StoreResult AccountStore::Reveal(const std::string& key,
                                 const UltraCryptSecureBuffer& password,
                                 UltraCryptSecureBuffer& outUri) const {
    outUri.Clear();
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    // Same reasoning as ChangePassword: re-authenticate against the file. This
    // is the gate that makes handing a seed back defensible at all, so it runs
    // before the entry is even looked up — a wrong password must not be able
    // to learn whether an account exists.
    {
        EncryptedFileStore probe;
        StoreResult opened = probe.Open(path_, password);
        if (!opened) {
            return StoreResult::Error(StoreResultCode::AuthenticationFailed,
                                      Tr("That password is not right."));
        }
        probe.Close();
    }

    return vault_.Get(key, outUri);
}

StoreResult AccountStore::ExportAll(
    const UltraCryptSecureBuffer& masterPassword,
    const UltraCryptSecureBuffer& exportPassphrase,
    const std::string& path, size_t& outCount) const {
    outCount = 0;
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }
    if (exportPassphrase.GetSize() == 0) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  Tr("Enter the backup passphrase."));
    }

    // Refuse to reuse the master password. Advising against it would not be
    // enough: the whole point of a separate passphrase is that a backup found
    // on a USB stick must not open with the password that unlocks the machine.
    if (UltraCrypt_ConstantTimeEquals(exportPassphrase.Data(),
                                      exportPassphrase.GetSize(),
                                      masterPassword.Data(),
                                      masterPassword.GetSize())) {
        return StoreResult::Error(
            StoreResultCode::InvalidArgument,
            Tr("The backup passphrase must be different from your master password."));
    }

    // Re-authenticate before reading every seed in the vault.
    {
        EncryptedFileStore probe;
        StoreResult opened = probe.Open(path_, masterPassword);
        if (!opened) {
            return StoreResult::Error(StoreResultCode::AuthenticationFailed,
                                      Tr("That password is not right."));
        }
        probe.Close();
    }

    std::vector<std::string> keys;
    StoreResult listed = vault_.List(keys);
    if (!listed) return listed;

    // The URIs are gathered, sealed and destroyed inside this call; nothing
    // here hands the caller a seed.
    std::vector<UltraCryptSecureBuffer> uris;
    uris.reserve(keys.size());
    for (const std::string& key : keys) {
        UltraCryptSecureBuffer value;
        StoreResult got = vault_.Get(key, value);
        if (!got) return got;
        uris.push_back(std::move(value));
    }

    StoreResult sealed = SealAccountExport(uris, exportPassphrase, path);
    for (UltraCryptSecureBuffer& uri : uris) uri.Clear();
    if (!sealed) return sealed;

    outCount = keys.size();
    return StoreResult::Ok();
}

StoreResult AccountStore::ImportAll(
    const UltraCryptSecureBuffer& exportPassphrase, const std::string& path,
    ImportSummary& outSummary) {
    outSummary = ImportSummary{};
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    std::vector<UltraCryptSecureBuffer> uris;
    StoreResult opened = OpenAccountExport(path, exportPassphrase, uris);
    if (!opened) return opened;

    for (UltraCryptSecureBuffer& uri : uris) {
        std::string text(reinterpret_cast<const char*>(uri.Data()),
                         uri.GetSize());
        std::string key;
        // AddFromUri is the single gate: a backup gets no more trust than a
        // scanned QR code, and it validates and re-canonicalises each entry.
        StoreResult added = AddFromUri(text, key);
        WipeString(text);
        uri.Clear();

        if (added) {
            ++outSummary.added;
        } else if (added.code == StoreResultCode::AlreadyExists) {
            ++outSummary.skippedExisting;
        } else {
            ++outSummary.rejected;
        }
    }
    return StoreResult::Ok();
}

StoreResult AccountStore::LoadEntry(const std::string& key,
                                    Otp::Parameters& outParams,
                                    UltraCryptSecureBuffer& outSecret) const {
    UltraCryptSecureBuffer value;
    StoreResult got = vault_.Get(key, value);
    if (!got) return got;

    std::string uri = CopyOutUri(value);
    Otp::Result parsed = Otp::ParseOtpAuthUri(uri, outParams, outSecret);
    WipeString(uri);
    if (!parsed) {
        // The vault authenticated this value, so a parse failure here is not
        // tampering — it is a URI we wrote and can no longer read.
        return StoreResult::Error(StoreResultCode::Corrupt,
                                  TrF("The account \"{0}\" cannot be read: {1}", key, parsed.message));
    }
    return StoreResult::Ok();
}

StoreResult AccountStore::List(std::vector<Account>& outAccounts) const {
    outAccounts.clear();
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    std::vector<std::string> keys;
    StoreResult listed = vault_.List(keys);
    if (!listed) return listed;

    std::sort(keys.begin(), keys.end());
    outAccounts.reserve(keys.size());
    for (const std::string& key : keys) {
        Account account;
        account.key = key;
        UltraCryptSecureBuffer secret;      // destroyed at the end of each turn
        StoreResult loaded = LoadEntry(key, account.params, secret);
        if (!loaded) return loaded;
        outAccounts.push_back(std::move(account));
    }
    return StoreResult::Ok();
}

StoreResult AccountStore::GenerateTotp(const std::string& key, int64_t unixTime,
                                       std::string& outCode,
                                       uint32_t& outSecondsRemaining) const {
    outCode.clear();
    outSecondsRemaining = 0;
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    Otp::Parameters params;
    UltraCryptSecureBuffer secret;
    StoreResult loaded = LoadEntry(key, params, secret);
    if (!loaded) return loaded;

    // A caller's mistake, not a person's: the window asks by the account's
    // type. In English, like the one in AdvanceHotp.
    if (params.type != Otp::Type::Totp) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  "'" + key + "' is a counter-based (HOTP) "
                                  "account; use AdvanceHotp");
    }

    Otp::Result generated = Otp::GenerateTotp(secret, params, unixTime, outCode);
    if (!generated) {
        return StoreResult::Error(StoreResultCode::InternalError,
                                  OtpMessage(generated));
    }
    outSecondsRemaining = Otp::SecondsRemaining(unixTime, params.periodSeconds);
    return StoreResult::Ok();
}

StoreResult AccountStore::AdvanceHotp(const std::string& key,
                                      std::string& outCode) {
    outCode.clear();
    if (!vault_.IsOpen()) {
        return StoreResult::Error(StoreResultCode::NotOpen, Tr("No vault is open."));
    }

    Otp::Parameters params;
    UltraCryptSecureBuffer secret;
    StoreResult loaded = LoadEntry(key, params, secret);
    if (!loaded) return loaded;

    if (params.type != Otp::Type::Hotp) {
        return StoreResult::Error(StoreResultCode::InvalidArgument,
                                  "'" + key + "' is a time-based (TOTP) "
                                  "account; use GenerateTotp");
    }

    std::string code;
    Otp::Result generated = Otp::GenerateHotp(secret, params, params.counter,
                                              code);
    if (!generated) {
        return StoreResult::Error(StoreResultCode::InternalError,
                                  OtpMessage(generated));
    }

    // Persist the advanced counter *before* handing the code back. If the
    // process dies between the two, the user sees no code and the counter has
    // moved — annoying but safe. The other order re-issues a spent code after
    // a crash, which is the failure that matters.
    Otp::Parameters advanced = params;
    advanced.counter = params.counter + 1;

    std::string canonical;
    Otp::Result built = Otp::BuildOtpAuthUri(advanced, secret, canonical);
    if (!built) {
        WipeString(canonical);
        return StoreResult::Error(StoreResultCode::InternalError, OtpMessage(built));
    }

    UltraCryptSecureBuffer value = AdoptUri(canonical);
    StoreResult put = vault_.Put(key, value);
    if (!put) return put;

    outCode = code;
    return StoreResult::Ok();
}

} // namespace Authenticator
} // namespace UltraCanvas
