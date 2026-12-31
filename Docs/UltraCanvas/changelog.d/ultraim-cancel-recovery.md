- **UltraIM: `UltraIM_CancelRecovery` gives up a recovery on the computer that
  asked for it.** A recovery by the phone number is kept on disk while it
  waits, and only the account's own devices could stop it. Provider plug-ins
  have to be rebuilt (ABI 30: `IUltraIMProviderPlugin::CancelRecovery`).
