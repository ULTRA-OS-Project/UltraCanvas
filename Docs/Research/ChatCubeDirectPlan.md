# ChatCube Direct, UltraIM and UltraRTC — Implementation Plan

**Date:** 2026-10-21
**Status:** Accepted plan; implementation in progress
**Supersedes the order of work in:** [`../ChatCube/HANDOFF_UltraIM_ChatCube.md`](../ChatCube/HANDOFF_UltraIM_ChatCube.md)
(its analysis of the v1 draft still holds; its phase order does not)
**Builds on:** [`UltraRTCDesignProposal.md`](UltraRTCDesignProposal.md)

---

## 1. Goal

The first deliverable is **an ULTRA OS native messenger**, ChatCube Direct:

- chat from one ChatCube to another **without a server** carrying the
  messages: peer to peer over the internet, and with no server at all on a
  local network;
- **group chats** through a server;
- **voice and video calls**.

Clients for Matrix, Telegram and the other messengers with an open API come
afterwards, as further provider plug-ins of the same framework. (They did:
Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP and IRC - see
[`Docs/Modules/UltraIM/README.md`](../Modules/UltraIM/README.md).)

## 2. Decisions

| Id | Question | Decision |
|---|---|---|
| — | What "without a server" means | 1:1 messages, files and calls go **directly between the two peers**. Over the internet a relay server is still the rendezvous: login, contacts, presence, connection set-up (signalling), offline queue. It never sees 1:1 content. **On a local network peers also find each other through mDNS and chat with no server at all.** |
| D1 | Relay server stack | **Python + SQLite**, `Server/ChatCubeRelay/`, next to `Server/OAuthCallback/` and deployed the same way. coturn alongside for TURN. |
| D2 | WebRTC engine | **libdatachannel** (C++, MPL-2.0) behind the `UltraRtc_*` API of the UltraRTC proposal. This promotes the proposal's tier 2 to the only tier for now; the Rust tier can still be added behind the same API. |
| D3 | Provider plug-ins | **Loadable modules** (`.so` / `.dll` / `.dylib`) with a host table and ABI version, found in a plug-in directory at run time. |
| D4 | UltraIM public surface | **`UltraIM_*` free functions**, as UltraNet, FileLoader and PixelFX. |
| D5 | End-to-end encryption | **From v1.** Key-pair identity; every message is encrypted to its recipient; the relay stores and forwards ciphertext only. |
| D6 | Telegram through TDLib (its own sockets) | **TDLib, with its own sockets.** The Telegram provider (`Plugins/UltraIM/telegram`, framework 0.9.376) loads TDLib's `libtdjson` at run time, and TDLib opens its own MTProto connections, so Telegram is the one provider whose traffic does not go through UltraNet. |
| D7 | Where the modules live | In this repository, **next to UltraNet**: `UltraCanvas/{include,core}/UltraIM/`, `UltraCanvas/{include,core}/UltraRTC/`, provider plug-ins under `UltraCanvas/Plugins/UltraIM/<name>/`, the app in `Apps/ChatCube/`, the relay in `Server/ChatCubeRelay/`. |

## 3. Layers

```
ChatCube app (Apps/ChatCube)            UltraCanvas UI: contact list, bubbles,
  │  UltraIM_* calls ▼  ▲ UltraIM events  input, sign-in, call window
UltraIM module (UI-free)                 types, provider registry, event bus
  │                                      with an injected dispatcher, DSO host
  ├── Plugins/UltraIM/direct  ── ChatCube Direct provider ─────────────┐
  └── Plugins/UltraIM/matrix, telegram  (xmpp … later)                │
                                                                      │
UltraRTC module (UI-free)  ◄── peers, data channels, audio/video ─────┤
  └── libdatachannel + libjuice + usrsctp + libsrtp (vendored)         │
UltraNet  ◄── relay REST (HTTPS), relay WebSocket (wss), mDNS ────────┤
UltraCrypt ◄── identity keys, key agreement, AEAD ─────────────────────┘
UltraVault ◄── private key and session token at rest
```

Dependency rule: UltraNet, UltraRTC, UltraCrypt ← UltraIM ← ChatCube. UltraIM
and UltraRTC include no UltraCanvas UI header.

## 4. Identity and encryption (D5)

- **One identity key pair per account**, Ed25519, generated on the device
  with `UltraCrypt_GenerateSignatureKeyPair` and stored in the provider's key
  vault (UltraVault, `identity`). It leaves that computer in two ways only,
  both the owner's doing: the data folder copied, and account recovery, which
  lets the relay keep a copy (*Account recovery* in the relay's README).
- **A key per device, and a list of the ID's devices** (`DirectDevices.h`;
  [`ChatCubeMultiDeviceDesignProposal.md`](ChatCubeMultiDeviceDesignProposal.md)):
  every device makes an Ed25519 key of its own at its first sign-in (the
  vault's `device`), and which devices belong to an ID is a log the ID signs,
  each entry chained to the one before: `"chatcube-device-v1\n" user \n seq
  \n prev \n action \n device \n key \n at \n note`. `main` (the installation
  that holds the ID's key), `add` and `remove` are signed with the ID's key,
  `leave` with the device's own; a device taken out is never listed again.
  The relay keeps the list (1.10) and cannot add to it. Since relay 1.11
  everything else is a device's: it signs in with its own key
  (`"chatcube-login-v2\n" nonce \n device`), publishes its own prekeys, and a
  message is sealed for each device of its recipient, in a session between
  the two devices - the envelope names both (`fd`, `td`). The ID's key
  registers the ID and signs the list. Signalling for links is a device's
  too (`"chatcube-signal-v2"`, naming both devices; a link is between two
  devices), and so is the local network's handshake (`"chatcube-lan-v2"`:
  the device's key, the ID's certificate for it). A call rings on every
  device of the person called, and is the first answering device's. A
  group's member list takes an entry from a linked device too, signed with
  that device's key and carrying the ID's certificate for it
  (`"chatcube-group-v2"`, relay 1.14).
- **A device that is out, and the spare key** (`DirectDevicesOut.cpp`,
  `DirectSpareKey.h`; relay 1.13 for the logout): the main device takes a
  device off the list (`remove`, with `erase` to have it delete its chats),
  a linked device takes itself off (`leave`). A device that is off the list
  is told so by the relay and believes the list - which must continue its
  own under the ID's key - not the relay; then it forgets the ID. Any device
  has another logged out at the relay at once, confirmed by a link e-mailed
  to the owner - or, for an owner who registered one for it on the main
  device, by the code of an authenticator the relay checks (relay 1.14):
  the relay names it (`skip`) and nobody seals for it; that is
  the relay's doing and undone by the main device, and made final only by
  the list. So that a lost main device does not cost the ID, one linked
  device keeps a copy of the ID's key under a passphrase of six words drawn
  from the EFF's list of 7776 (Argon2id, XChaCha20-Poly1305, bound to ID and
  device): with it that device writes a `main` entry naming its own key and
  is the main device - the one before is out.
- **Linking a device** (`DirectLinking.h`, relay 1.12): the new device and
  the ID's main device meet in a pairing the relay carries and cannot read.
  The new device commits to an X25519 key (`SHA-256("chatcube-link-commit-v1\n"
  key nonce)`), the main device answers with its key, the new one reveals;
  the key for the rest is `HKDF-SHA256(X25519, salt = SHA-256("chatcube-link-v1\n"
  commit keys nonces), "chatcube-link-key-v1")`, one half for each direction,
  and both show six digits of `SHA-256("chatcube-link-number-v1\n" that
  salt)`. Somebody in between has to fix both of its keys before it knows
  either of theirs, so the numbers differ (one chance in a million): the
  owner compares them, and each device asks. A QR code needs none - it
  carries sixteen bytes of the commitment and a secret, which the main device
  proves it read (`HMAC-SHA256(secret, "chatcube-link-qr-v1\n" commit key
  nonce)`). The new device then says its device key and signs
  `"chatcube-link-device-v1\n" salt \n key` with it; the main device writes
  the `add` entry and hands over the ID's public key and list. A linked device
  never holds the ID's key.
- **What the owner writes is on all their devices**: a copy for each of the
  owner's other devices, sealed like any other, its body wrapped
  (`{"type": "own", "peer", "body"}`). A device takes such a copy from a
  device on its own ID's list alone, as its owner's words and nobody else's.
- **User id** = lowercase hex of the first 16 bytes of SHA-256 of the public
  key, shown grouped (`3f2a 9c01 …`) so two people can compare it.
- **Key agreement** uses the X25519 form of a key (`UltraCrypt_SignaturePublicKeyToKeyExchange` /
  `UltraCrypt_SignatureSecretKeyToKeyExchange`), so one key
  pair both signs and encrypts. The keys that agree are the two **devices'**:
  the ID's key signs the list of its devices, and seals nothing.
- **Message envelope** (the same on every path — data channel, LAN, relay):
  ```json
  { "v": 2, "id": "<uuid, the clientMessageId>", "from": "<userId>", "fd": "<device>",
    "to": "<userId>", "td": "<device>", "conv": "<conversationId>", "ts": 1760000000000,
    "h": { "s": "<session>", "d": "<X25519 key>", "n": 4, "p": 7,
           "k": "<ML-KEM key offered>", "c": "<ML-KEM ciphertext>",
           "i": { "p": "<prekey id>", "e": "<X25519 key>", "c": "<ML-KEM ciphertext>" } },
    "nonce": "<base64>", "ct": "<base64 ciphertext>" }
  ```
  `ct` is XChaCha20-Poly1305 over the JSON body (`type`, `text`,
  attachment metadata, reply id) under a key of this one message, with
  everything else in the envelope as associated data, so nothing in it can be
  altered unnoticed. `k`, `c` and `i` are there only when they are needed.
- **A key for every message, thrown away after it** (*forward secrecy*,
  `DirectRatchet.h`): whoever recorded the envelopes and later gets an
  identity key, or the whole device, does not open what was read before.
  - *The start*, after Signal's PQXDH: every device leaves a **prekey bundle**
    at the relay (`PUT /v1/prekeys`) - an X25519 and an ML-KEM-768 key, signed
    with the device's key ("identity" below is that key), renewed every week.
    Whoever writes first derives the
    session's root key from three X25519 agreements and an ML-KEM secret:
    `HKDF-SHA256(DH(myId, theirPrekey) | DH(e, theirId) | DH(e, theirPrekey) |
    KEM, salt = SHA-256(both ids and keys, the bundle, e, the ciphertext))`.
    The other side need not be there.
  - *The turns*, the Double Ratchet: when the direction changes, the sender
    makes a new X25519 key and mixes what it agrees on into the root key;
    at the start and then about once a day an ML-KEM secret as well. So a
    session somebody looked into closes again behind them.
  - *The messages*: within a turn, a chain of HMAC-SHA256 that only runs
    forward. A message that overtakes others leaves their keys behind until
    they come.
- **A quantum computer** breaks X25519, not (as far as anybody knows)
  ML-KEM-768 (FIPS 203, `UltraCrypt_KemEncapsulate`); every session has both,
  and both would have to fall. Not covered: the *signatures* are Ed25519, so
  somebody who has such a computer **while** two people talk could pose as
  one of them. What was recorded before stays shut.
- **Nothing is sealed any other way.** Until sessions were between devices,
  a ChatCube or relay from before was written to under one fixed key for the
  two IDs (envelope `"v": 1`:
  `HKDF-SHA256(X25519(mySecret, theirPublic), "chatcube-msg-v1")`). That is
  gone: ChatCube and the relay are updated together (relay 1.11), a message
  for a device whose prekeys are not known waits for them, and an envelope
  from before - no `td`, or `"v": 1` - is asked for again and sealed anew.
- **Nothing gets lost for it** (`DirectSessions.h`, `DirectKeys.cpp`): a
  message this device has no key for - its record was lost, or restored from
  an old copy - is not acknowledged but asked for again (`resend`), in a new
  session. For that, a copy of what the relay took stays in the sender's
  outbox until its arrival is confirmed.
- **The limits.** What is still on the device can be read by whoever has the
  device: the history itself, the prekeys' private halves (up to five weeks
  after they were made - they open a first message nobody has answered yet),
  the copies of messages whose arrival is not confirmed (35 days; in a group,
  where nobody confirms, seven) - and with a stolen identity key these copies
  can be asked for. Calls are protected by DTLS-SRTP, which has forward secrecy
  but no ML-KEM.
- **Groups**: the sender encrypts the body once per member (fine for the
  group sizes v1 targets) and posts all copies in one request; the relay
  fans them out without being able to read any.
- **Who is in a group** is a log its members sign, each entry chained to the
  one before: `"chatcube-group-v1\n" group \n seq \n prev \n action \n actor
  \n subject \n at \n note`, Ed25519. The group's id is the hash of its owner
  and a nonce. The sender encrypts for the members the log names, so the
  relay cannot add a reader (`DirectRoster.h`, `chatcube_relay/roster.py`).
- **Whoever is new asks**: until the owner accepts, nothing goes back to them
  - no receipt, presence, picture, link or call (*UltraIM README*, *Contacts
  and requests*).
- **On the disk** the message store is encrypted with a random key kept in
  the identity's vault.
- **The security code** is what two people compare to know that nobody is in
  between: sixty digits, thirty from each one's identity key, the smaller ID's
  first, so both screens show the same (`SecurityCode`, `DirectCrypto.h`).
  Thirty digits are `h = SHA-512(h, key)` taken 5201 times, starting with
  `"chatcube-code-v1\n" id "\n"`, and six times five bytes of it, big-endian,
  modulo 100000. An ID is already the hash of its key, so the relay cannot put
  another key under a known ID; what the code rules out is that the ID itself
  came from somebody else. That it was compared is kept on the device, with the
  key it was compared for.
- **Not yet**: hiding a message's size, signatures a quantum computer cannot
  forge.
- **Login to the relay** is challenge–response: the relay sends a random
  nonce, the device signs it with its own key, the relay verifies against
  the key the ID's device list names for it and issues a session token for
  that device. No password exists.
- **P2P links are bound to the identity.** The DTLS fingerprint in every SDP
  offer/answer is signed inside the signalling message - by the key of the
  device that sends it, which the ID's signed list names - so the relay
  cannot sit in the middle of a call or a data channel.

### Framework additions this needs

UltraCrypt had Ed25519 signatures and AEAD but no key agreement. It was
added to UltraCrypt (not to ChatCube, so the next caller finds it):

- `UltraCrypt_SignaturePublicKeyToKeyExchange` /
  `UltraCrypt_SignatureSecretKeyToKeyExchange` — Ed25519 → X25519, over
  libsodium's conversion functions;
- `UltraCrypt_KeyExchange` — the X25519 shared secret, as an
  `UltraCryptSecureBuffer` to feed `UltraCrypt_DeriveKeyHkdf`;
- `UltraCrypt_GenerateKeyExchangeKeyPair` — an ephemeral pair.

## 5. Transport and delivery rules

| Situation | Path |
|---|---|
| Both online, data channel open | send on the data channel; nothing reaches the server |
| Both online, no channel yet | open one (signalling through the relay), queue the message locally until it opens; after 10 s fall back to the relay queue |
| Recipient offline | `POST /v1/messages` — the relay queues the ciphertext until the recipient acknowledges it |
| Same local network | found by mDNS (`_chatcube._tcp`, TXT `id=<userId>`, `dev=<device>`); signalling over a direct TCP link between the two devices to the advertised port; then the same data channel. Works with no relay configured |
| Group text | always through the relay (store + fan-out) |
| 1:1 call | WebRTC audio/video between the peers (STUN, TURN only as last resort) |
| Group call | not in v1 (needs an SFU); `CanCall()` answers no for groups |

Every message carries its client-generated id, so a message that arrived by
two paths during a reconnect is shown once.

TURN (coturn) only forwards packets when a direct path cannot be built; it
never stores anything and knows no users. The relay issues short-lived TURN
credentials (coturn `use-auth-secret`), so no TURN password ships in the app.

### Framework addition this needs

The UltraNet mDNS plug-in browses and resolves but cannot advertise. Service
registration (Avahi entry group / `DNSServiceRegister` /
`DnsServiceRegister`) is added to that plug-in for LAN chat.

## 6. Relay server (D1)

`Server/ChatCubeRelay/` — Python 3.11+, FastAPI + uvicorn, SQLite, the same
deployment shape as `Server/OAuthCallback/`.

```
POST   /v1/register            {publicKey, displayName}            → {userId}
POST   /v1/login/challenge     {userId}                            → {nonce}
POST   /v1/login               {userId, nonce, signature}          → {token, expires}
POST   /v1/logout
GET    /v1/users/{userId}      public key + display name (contact discovery)
PUT    /v1/prekeys             the keys others begin a session with
POST   /v1/prekeys/query       {ids}                               → theirs
GET|PUT|DELETE /v1/contacts[/{userId}]     contacts, and who asks to be one
GET|PUT|DELETE /v1/blocks[/{userId}]
POST   /v1/messages            [{to, envelope}]   offline 1:1 or group copies
GET    /v1/messages?since=     the caller's queue
POST   /v1/messages/ack        {ids}              deletes acknowledged copies
POST   /v1/groups              {title, members}   → {groupId}
GET    /v1/groups              the caller's groups
POST|DELETE /v1/groups/{id}/members[/{userId}]
GET|POST /v1/groups/{id}/log   the member list the members sign
GET    /v1/turn-credentials    short-lived coturn credentials
WS     /v1/ws?token=           frames: presence, typing, signal.offer,
                               signal.answer, signal.ice, signal.hangup,
                               message.new, message.ack
```

The relay never parses `envelope.ct`. Self-hosted relays with their own
certificate are trusted by key (`UltraNetHttpOptions::pinnedPublicKey`),
never by turning verification off.

## 7. UltraIM module (D3, D4)

Public headers in `UltraCanvas/include/UltraIM/`:

- `UltraIMTypes.h` — `UltraIMMessage`, `UltraIMAttachment`,
  `UltraIMReplyContext`, `UltraIMContact`, `UltraIMConversation`,
  `UltraIMMessageType`, `UltraIMDeliveryStatus`, `UltraIMPresence`,
  `UltraIMCapabilityFlags`, `UltraIMLoginType`, `UltraIMCredentials`,
  `UltraIMConnectionState`, `UltraIMEvent`, `UltraIMEventType`,
  `UltraIMResult`, `UltraIMResultCode`, `UltraIMSendOptions` (with
  `clientMessageId`), `UltraIMConfig`, `UltraIMProviderInfo`
- `UltraIMPlugins.h` — `IUltraIMProviderPlugin` (handoff 3.3: message
  actions take the conversation id, `CanCall(conversationId, video)`),
  `UltraIMPluginHost` + `ULTRAIM_PLUGIN_HOST_ABI_VERSION`, the exported
  `UltraIM_PluginInit` entry point
- `UltraIMCore.h` — the `UltraIM_*` functions of handoff 3.4

Plug-in modules link the shared core (the framework is one shared library on
every platform), export `UltraIM_PluginInit(const UltraIMPluginHost*)`, and
register their provider through the host table. `UltraIM_RefreshProviders()`
loads every module in the plug-in directory once. Threading: plug-ins raise
events from any thread; the manager hands each to the dispatcher the app
installs (ChatCube installs `PostToUIThread`), so every app callback runs on
the UI thread. The manager never calls into a plug-in while holding its lock.

## 8. UltraRTC module (D2)

`UltraCanvas/{include,core}/UltraRTC/`, the API of the UltraRTC proposal §2,
implemented in phases:

1. peers, ICE servers, SDP and candidates passed through unchanged, data
   channels, events marshalled through an injected dispatcher;
2. audio: Opus (libopus, already a dependency) over libdatachannel's Opus
   RTP packetiser; microphone through a frame-callback mode of
   `UltraCanvasAudioRecorder`, playback through a push mode of the audio
   player, a first jitter buffer;
3. video: camera through IODeviceManager, VP8 through FFmpeg (VideoFX),
   `UltraCanvasVideoTile` and `UltraCanvasCallView` elements in the
   catalogue.

libdatachannel v0.24.6 and its dependencies (libjuice, usrsctp, libsrtp,
plog) are vendored under `UltraCanvas/third_party/libdatachannel/` with the
examples and tests removed. The module is built when OpenSSL is found (it is
libdatachannel's DTLS backend); without it, every call answers
`Unsupported`.

## 9. Phases

| # | Deliverable | Done when |
|---|---|---|
| 1 | This plan; registry entries | committed |
| 2 | UltraIM module: types, plug-in interface, manager, dispatcher, DSO host | builds with no UI header; unit tests pass |
| 3 | UltraRTC phase 1: vendored engine, peers, data channels | a test connects two peers in one process and exchanges messages |
| 4 | UltraCrypt key agreement | unit tests; doc updated |
| 5 | Relay server | pytest suite: register, login, contacts, queue, groups, WS signalling |
| 6 | Direct plug-in: relay client, E2E envelope, data channels, offline queue, groups | integration test: two clients through a local relay exchange 1:1 messages P2P and a group message through the relay |
| 7 | ChatCube app on the real UltraCanvas API | starts, signs in to a relay, shows contacts, sends and receives, ticks update, a message shows once |
| 8 | LAN without server: mDNS advertising, TCP signalling | two instances on one network chat with no relay configured - done: `DirectProviderTests` (by address, and over mDNS alone), ChatCube against `chatcube-peer` with no relay |
| 9 | Voice calls (UltraRTC phase 2) | a 1:1 call between two ChatCubes - done: audio both ways in `DirectProviderTests`, ChatCube's call bar run against `chatcube-peer` |
| 10 | Video calls (UltraRTC phase 3) | a 1:1 video call between two ChatCubes - done: pictures across in `UltraRTCTests` and `DirectProviderTests`, ChatCube's video panel run against `chatcube-peer`'s test picture |
| 11 | Matrix, then Telegram and other providers | per provider - Matrix done: `MatrixProviderTests` against a real Synapse, ChatCube with a Matrix account next to Direct, end-to-end encrypted rooms through vodozemac (`MatrixCryptoTests`, and matrix-nio on the other side of an encrypted room); Telegram done: TDLib loaded at run time, `TelegramProviderTests` against an in-memory stand-in for libtdjson and `TelegramTdlibTests` against the real one; XMPP and others next |

Every phase ends with a clean build, its tests, and a push.
