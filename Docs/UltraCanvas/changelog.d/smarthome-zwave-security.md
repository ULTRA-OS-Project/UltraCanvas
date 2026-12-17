- **SmartHome: Z-Wave does S0 and S2 security.** Door locks and alarm keypads
  can be controlled now. A device that asks for security at
  inclusion gets S2 (Access Control, Authenticated and Unauthenticated, as it
  requests) or, for one from before 2017, S0; its commands are then sent and
  read encrypted, and a plain report of a lock's state is not believed once
  the lock has its keys. Written in-tree (`SmartHome/protocols/ZWave/security/`:
  AES-CMAC, AES-CCM, X25519, the S2 key derivations and nonce generator, S0),
  with no third party. The network keys are kept in `zwave-<home id>.keys` in
  the SmartHome data directory, readable by its owner only. The file also
  keeps the S2 sequence number each secure device last had from the
  controller, so after a restart the numbers carry on past the ones the
  device still remembers; a random start reused one of them now and then, and
  the device dropped that command as a repeat without a word.
- **SmartHome: `PairingInput`, a backend's question while it adds a device.**
  `SmartHomeListener::PairingInput` (or `SmartHomeAPI::SetOnPairingInput`)
  receives a `SmartHomePairingInput`; `SmartHomeAPI::ProvidePairingInput`
  answers it. The one question so far is a Z-Wave S2 device's 5-digit PIN
  (`Kind` `"zwave-s2-pin"`, the rest of its key in `Detail`). A wrong PIN is
  found and the device told; an empty answer, or no listener at all, adds it
  without that security.
- **SmartHome: Z-Wave devices no longer read freed memory.** Eight getters on
  the Z-Wave device objects (a lock's state, a light's level and others)
  looked a value up in a copy of the node that was already gone; they keep the
  copy now, and the lookup refuses a temporary at compile time.
- **SmartHome: the Z-Wave node being added is no longer a data race.** It is
  written by the stick's reader thread and read by the one that reports the
  join; it is atomic now, and cleared before each inclusion or exclusion so
  one never reports the node of the one before.
- **SmartHome: `SmartHomeZWaveSecurity`** checks the crypto against RFC 4493,
  RFC 7748 and frames recorded from zwave-js, and includes an S2 lock (with
  its PIN), an S0 lock and a lock given the wrong PIN through the backend,
  against a fake controller and fake locks on pseudo terminals.
