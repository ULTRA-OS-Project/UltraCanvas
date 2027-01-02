## Apps/UltraMail/engine/UltraMailLocalStore.cpp
schema 15 (removed_accounts); RemoveAccount reports a failed delete

## Apps/UltraMail/engine/UltraMailLocalStore.h
schema 15: the removed accounts, until nothing of them is left (ListRemovedAccounts, ForgetRemovedAccount)

## Apps/UltraMail/engine/UltraMailOutbox.cpp
RemoveAccount; Flush asks again before each message whether it still waits

## Apps/UltraMail/engine/UltraMailOutbox.h
RemoveAccount; a message that is gone when its turn comes is not sent

## Apps/UltraMail/engine/UltraMailSecureKeys.cpp
RemoveAccountSecrets

## Apps/UltraMail/engine/UltraMailSecureKeys.h
RemoveAccountSecrets

## Apps/UltraMail/ui/UltraMailApp.cpp
a removed account takes its outbox messages and its S/MIME identity with it, and what could not go at once goes at the next start (UltraMailAccountRemoval.h)

## Apps/UltraMail/ui/UltraMailApp.h
VaultOpened: what removed accounts left behind goes before mail is checked

## Tests/UltraMail/test_outbox.cpp
the messages of a removed account

## UltraCanvas/core/UltraVault/UltraVaultDeviceKeyVault.cpp
## UltraCanvas/include/UltraVault/UltraVaultDeviceKeyVault.h
ListNames: the name of every entry under the vault's prefix

## Apps/UltraMail/engine/UltraMailLocalStore.cpp
## Apps/UltraMail/engine/UltraMailLocalStore.h
what accounts removed by a version before schema 15 left behind is looked for once after the update (HasUnknownRemovals, NoteUnknownRemovals, AddMailOwners)

## Apps/UltraMail/engine/UltraMailOutbox.cpp
## Apps/UltraMail/engine/UltraMailOutbox.h
## Apps/UltraMail/engine/UltraMailDraftStore.cpp
## Apps/UltraMail/engine/UltraMailDraftStore.h
AddOwners: every account id something is filed under

## Apps/UltraMail/engine/UltraMailSecureKeys.cpp
## Apps/UltraMail/engine/UltraMailSecureKeys.h
AddSecretOwners: every account id the vault holds a secret for; RemoveAccountSecrets never deletes the storage key

## Apps/UltraMail/engine/UltraMailAccountRemoval.cpp
## Apps/UltraMail/engine/UltraMailAccountRemoval.h
FinishAccountRemovals finds and deletes, once after the update, what earlier versions left behind

## Apps/UltraMail/ui/UltraMailApp.cpp
the outbox button and the account order after what earlier versions left behind is deleted

## Tests/UltraMail/test_accountremoval.cpp
what an earlier version left behind goes once, with a locked vault later, and never for a new mail.db

## Tests/UltraVaultTests.cpp
ListNames
