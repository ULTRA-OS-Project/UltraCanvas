# UltraCanvas/Plugins/UltraIM/direct/DirectCrypto.h

- **0.4.2** (2026-12-27) IdDeletionMessage
- **0.4.1** RecoverMessage
- **0.4.0** SignalMessage names both devices: signalling is a device's, signed with its own key
- **0.3.1** Identity::IsKnown (a linked device has its ID's public key alone); Envelope::ownCopy, ownPeer
- **0.3.0** an envelope names the two devices it is between (fromDevice, toDevice: "fd", "td"), which are authenticated with the rest of it
- **0.2.1** SecurityCode
- **0.2.0** the envelope of a session with forward secrecy (v 2, DirectRatchet.h); SealWith, OpenWith
- **0.1.0**
