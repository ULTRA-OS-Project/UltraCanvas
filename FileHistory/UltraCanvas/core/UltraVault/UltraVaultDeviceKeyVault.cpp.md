# UltraCanvas/core/UltraVault/UltraVaultDeviceKeyVault.cpp

- **0.5.1** (2027-01-02) ListNames: the name of every entry under the vault's prefix
- **0.5.0** Holds: what a vault's file holds is remembered (yes or no) until the file changes, instead of deriving its key for every question
- **0.4.1** a device.key.next is closed before it is renamed (Windows renames no open file, so the key stayed behind as .next)
- **0.4.0** ChangePassphrase, NeedsPassphrase, ForgetDeviceKey: a Primary Password
- **0.3.0** several vaults in one process, from any thread: one lock, the store's owner remembered, a vault re-opens its own file before every access
- **0.2.0** GetLastUnlockStatus / DescribeUnlockStatus; UTF-8 paths
