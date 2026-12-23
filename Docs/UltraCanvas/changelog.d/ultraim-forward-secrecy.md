- **UltraIM, ChatCube Direct: sessions with forward secrecy, post-quantum.** Every
  message is sealed with a key of its own from a session (a start after PQXDH, the
  Double Ratchet, ML-KEM-768 mixed in at the start and daily): envelope version 2,
  store schema 7, `DirectRatchet`, `DirectSessions`, `DirectKeys`. ChatCubes and
  relays from before are written to as they were. The plug-in interface is
  unchanged.
- **ChatCube relay 1.9.0:** `PUT /v1/prekeys`, `POST /v1/prekeys/query`; database
  schema 8.
