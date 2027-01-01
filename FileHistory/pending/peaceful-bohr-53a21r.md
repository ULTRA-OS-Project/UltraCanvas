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
