// Apps/UltraMail/engine/UltraMailSecureKeys.h
// The user's S/MIME identity for an account - the certificate (with its
// chain) and the private key imported from a PKCS #12 file - kept in
// UltraMail's vault beside the account's password: encrypted at rest, and
// behind the Primary Password when one is set. Two entries per account,
// "<account>.smime.cert" and "<account>.smime.key".
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailCredentialVault.h"
#include "UltraMailSecureMime.h"

#include <set>
#include <string>

namespace UltraMail {

bool StoreSmimeIdentity(CredentialVault& vault, const std::string& accountId, const SmimeIdentity& identity);
bool LoadSmimeIdentity(const CredentialVault& vault, const std::string& accountId, SmimeIdentity& out);
bool RemoveSmimeIdentity(CredentialVault& vault, const std::string& accountId);

// Every secret the vault holds for an account that is removed from UltraMail:
// the password, the sign-in tokens and the S/MIME identity. True when none is
// left (none was there counts); false as well while the vault is locked.
// Never the storage key, whatever id is given: without it no stored mail opens.
bool RemoveAccountSecrets(CredentialVault& vault, const std::string& accountId);

// Adds every account id the vault holds a secret for - a password, sign-in
// tokens or an S/MIME identity. False while the vault is locked. An entry that
// is not an account's (the storage key) has to be left out here.
bool AddSecretOwners(const CredentialVault& vault, std::set<std::string>& accountIds);

} // namespace UltraMail
