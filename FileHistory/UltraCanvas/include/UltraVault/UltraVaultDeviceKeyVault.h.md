# UltraCanvas/include/UltraVault/UltraVaultDeviceKeyVault.h

- **0.6.0** Holds: whether an account has a secret, without opening the file (and deriving its key) every time it is asked
- **0.5.0** UseWithPassphrase: Use() for a vault behind a Primary Password
- **0.4.0** ChangePassphrase, NeedsPassphrase, ForgetDeviceKey: a Primary Password
- **0.3.0** several vaults in one process, from any thread: one lock, the store's owner remembered, a vault re-opens its own file before every access
- **0.2.0** GetLastUnlockStatus / DescribeUnlockStatus: why the vault stayed closed; UTF-8 paths throughout
