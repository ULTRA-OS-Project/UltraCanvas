# ChatCube Direct on several devices — Design Proposal

**Date:** 2026-12-24
**Status:** Proposal. Decided on 2026-12-24 (M1): every device has a key of
its own, with an emergency logout from any device and a spare copy of the
ID's key behind a passphrase (§11). M2 to M10 are for review. Nothing here is
implemented.
**Builds on:** [`ChatCubeDirectPlan.md`](ChatCubeDirectPlan.md) (identity,
relay, groups) and on the sessions with forward secrecy of
[pull request 1634](https://github.com/ULTRA-OS-Project/UltraCanvas/pull/1634),
which is open while this is written. This proposal assumes it has landed:
relay 1.9, envelope version 2, one session per pair of people.
**Touches:** `UltraCanvas/Plugins/UltraIM/direct/`, `Server/ChatCubeRelay/`,
`Apps/ChatCube/ui/`

---

## 1. Purpose

One ChatCube ID on a phone, a laptop and a desktop at the same time:

- every device shows the same conversations, what the owner wrote included;
- each device sends and receives by itself - the others may be switched off;
- a new device can bring the history along;
- a lost device can be shut out, at once and from any other device, and
  reads nothing written after that;
- losing one device - whichever it is - does not cost the ID.

What does not change: the ID and the contacts stay the same, the relay still
cannot read a message, and it still keeps only what has not been delivered.

## 2. Where ChatCube stands today

A ChatCube ID is one Ed25519 key in the data folder. It can already reach a
second computer - the folder copied, or *Recover my ChatCube ID* - and the
relay lets one ID hold several connections (`Hub` in
`chatcube_relay/app.py`). But nothing keeps two devices in step:

| | Today |
|---|---|
| The relay's queue | One per ID. The first device that fetches a copy acknowledges it and the relay deletes it; a device that was off never sees it. |
| A direct message (both online) | Goes over one link, to one device. |
| What the owner wrote | Is in the history of the device it was written on, nowhere else. |
| The history | Stays on each device; a recovered ID starts empty. |
| A lost device | Cannot be shut out: it has the ID's key, and the key cannot be taken back. |

Pull request 1634 makes two copies of one key worse than incomplete. A
session - the keys of the next messages - is kept on one device, and each
person publishes one set of prekeys. Two devices with the same key overwrite
each other's prekeys, cannot open what was sealed for the other one's
session, ask for it again, and so keep starting each other's sessions anew.
Several devices therefore need a session **per device**, which is the core
of this proposal.

What already helps: contacts, blocks and groups are kept by the relay, so
every device reads the same lists (`DirectPeople.cpp` already expects a block
"said on another device"); every message has an id its sender made, so a
message that arrives twice is shown once; a group's member list is a signed
log (`DirectRoster.h`), and the device list below is the same idea again.

## 3. The design in short

```
              ChatCube ID  3f2a 9c01 ...   (the ID key, as today)
                     │ signs the device list
     ┌───────────────┼────────────────────┐
 main device     linked device        linked device
 has the ID key  "Phone"              "Laptop"
 and its own     its own key          its own key
     │               │                    │
     └── a session with each device of every contact, and with each other ──┘
```

1. **A main device and linked devices.** Every device has a key of its own.
   The main device also has the ID's key; a linked device never gets it.
2. **A device list the ID signs.** Which devices belong to an ID is a signed
   log, like a group's member list. The relay keeps it and hands it out, but
   cannot add a device to it.
3. **A session for every pair of devices.** Whoever writes seals one copy for
   each device of the other person, and one for each of their own other
   devices - that is how a device learns what its owner wrote elsewhere.
4. **A queue per device at the relay.** A copy is deleted when the device it
   is for has it, or after 30 days - as today, per device.
5. **Linking by a QR code or a number to compare**, approved on the main
   device.
6. **The history goes from device to device**, over a direct link, never
   into the relay's keeping.
7. **Removing a device** is an entry in the list: from then on nobody seals
   anything for it.
8. **An emergency logout from any device**, confirmed by a link to the
   owner's e-mail address or an authenticator code: the relay stops serving a
   device at once, the main device included.
9. **A spare key.** A copy of the ID's key that only a passphrase opens, kept
   on a linked device the owner chooses, turns that device into the main one
   when the main device is gone.

## 4. Devices and keys

### 4.1 The main device and linked devices

- **Every device has a key of its own**, the main one too: an Ed25519 pair
  made on the device (the X25519 form of the same key for sessions, as the
  ID's key has). Its device id is the first 16 hexadecimal digits of the
  SHA-256 of its public key. A device signs in, publishes prekeys and begins
  sessions with *that* key.
- The **main device** also holds the ID's key. That key signs the device list
  (§4.2) and nothing else - except toward an older ChatCube, which knows
  nothing of devices. For those the main device goes on signing prekeys and
  beginning sessions with the ID's key, so nothing changes for them and they
  see exactly this one device (§6.6).
- A **linked device** never holds the ID's key in a form it can use. (A copy
  behind a passphrase, on a device the owner chooses, is the spare key of
  §11.3.)
- Only the main device adds and removes devices. A linked device does
  everything else by itself.

**Decided (M1):** the devices do not share the ID's key, although sharing it -
which is what copying the folder does - would make them equal. A key cannot
be taken back. A linked device that is stolen holds only a key the ID has
disowned: it can neither put itself back on the list nor sign as the owner,
and that holds whatever the relay does. What makes up for the devices not
being equal is in §11: an emergency logout from any device, and a spare key
that turns a linked device into the main one.

The main device has a key of its own beside the ID's for the day it is
replaced. The new main device is another installation with another key, and
the old one - which still holds the ID's key - can no longer sign in.

### 4.2 The device list

A log, each entry chained to the one before, as `DirectRoster.h` does it:

```
"chatcube-device-v1\n" user \n seq \n prev \n action \n device \n key \n at \n note
```

| Action | Signed by | Meaning |
|---|---|---|
| `main` | the ID's key | `device` with public key `key` is the main device: the installation that holds the ID's key. The first entry of every list. A later one replaces the main device, and the one it replaces is out (§11.4). Carries a `cert` as `add` does. |
| `add` | the ID's key | `device` with public key `key` belongs to this ID. Carries a `cert` too: the ID's signature over `"chatcube-device-cert-v1\n" user \n key`, which the device shows where no list is in reach (§8). |
| `remove` | the ID's key | the device is out (`note`: `erase` asks it to delete its history). |
| `leave` | the device itself | a device signs itself out. |

Someone with no list has one device, the main one - everybody today. The
list begins when the first device is linked: the main device makes its own
key then and writes `main` first.

The relay checks every entry by the same rules as the clients, in the manner
of `chatcube_relay/roster.py`, and takes one only from a signed-in device of
that ID. So nobody adds a device with a signature alone, or with a sign-in
alone - and whoever has the ID's key on a device that was shut out can write
entries but deliver none.

One entry is also taken from a device that is not signed in: a `main` entry
that comes straight after an approved account recovery, or with the
confirmation an emergency logout needs (§11.2). That is how an owner with no
device left, or whose devices a thief removed, takes the ID back (§11.4).

### 4.3 What other people's ChatCubes do with it

- A ChatCube reads the list of everyone it writes to - contacts and fellow
  members of its groups - and follows it from the first entry. It seals
  copies for the devices *the list* names. A device the relay names and the
  ID did not sign for gets nothing.
- Every sealed message says how far its sender's list is (`dl`: the number
  and hash of the last entry), as `pv` says which profile picture the sender
  has. A ChatCube that sees a newer number than the relay gave it asks the
  relay again, and failing that the sender (`devices-request`). So the relay
  cannot keep a removal from the people the owner still talks to.
- When a contact's list changes, the chat says so in one quiet line: *Anna
  linked a new device* / *Anna removed a device* / *Anna's main device
  changed*. It cannot be forged by the relay; the line is there so that a
  device nobody expected is noticed.
- A list that does not continue the one a ChatCube already holds - another
  entry at a number it has seen - is refused, and the chat says so: only
  somebody with the ID's key can have written it.
- Who may read a list: accepted contacts and fellow group members. Someone
  whose contact request is not answered yet sees only the main device (§6.6).

## 5. Linking a device

Started on the new device, approved on the main device.

1. **New device**, on the sign-in card: *Link this device to my ChatCube
   ID*. It makes its device key and opens a pairing at the relay
   (`POST /v1/link`, no session; ten minutes; limited per network address as
   recovery starts are). It shows a **QR code** and, under it, an eight
   character **pairing code**.
2. **Main device**, *Settings > Devices > Link a device*: scan the code
   (`ScanQRCodeImage`, `UltraCanvasQRCode.h` - a camera, or a screenshot when
   both are on one screen), or type the pairing code. A password or
   authenticator code that protects the ID is asked for first.
3. The two agree on a key over the pairing (X25519, each side committing to
   its key before showing it). With the QR code the main device already
   holds the hash of the new device's key and checks it. With the typed
   code, **both screens show a six-digit number** the owner compares; the
   main device asks *Is this the number on the other device?*
4. The main device shows what it is about to do in plain words - *"Phone"
   will receive all your messages from now on* - and on **Link** writes the
   `add` entry.
5. Over the pairing's key it sends the new device: the ID's public key and
   name, the relay's address, the `add` entry with its certificate. Not the
   ID's key.
6. The new device signs in with its own key, publishes its prekeys, and reads
   contacts and groups from the relay. Every other device of the owner and
   every contact learn of it (`devices.update`). The history follows (§10).
7. After the **first** device is linked, the main device asks for the two
   things a lost device will need (§11): *Keep a spare key on "Phone"?* and
   how an emergency logout is to be confirmed.

On a local network the new device also appears under *On this network* as a
device waiting to be linked, and the pairing runs over `DirectLan` with no
relay. The number is compared all the same.

Linking is the one moment somebody can be talked into giving their messages
away ("scan this code to join our group"). Hence: it starts only from the
sign-in card of a ChatCube that has no ID yet, the main device names what it
gives, and every other device of the owner says *A new device was linked:
"Phone"* at once.

## 6. Messages

### 6.1 Sessions and prekeys

Pull request 1634's session (`DirectRatchet.h`) is kept as it is; it is
counted per device instead of per person:

- **Prekeys**: one bundle per device, signed by that device's key
  (`"chatcube-prekey-v2\n" user \n device \n id \n created \n x \n k`). The
  main device publishes a second bundle as well, signed with the ID's key as
  today, for older ChatCubes.
- **The start** (PQXDH): the "identity" on each side is the device's key. Both
  IDs and both device keys go into the salt, so a session belongs to these
  two devices of these two people and to nobody else.
- **The record**: `peers`, `sessions` and `message_keys` in `DirectStore` get
  the other side's device beside its user id.
- A first message from a device the reader does not know yet carries the
  device's certificate, so it can be checked before the list was read.

### 6.2 The envelope

Version 2 gains two fields, both part of what is authenticated:

```json
{ "v": 2, "id": "...", "from": "<user>", "fd": "<device>",
  "to": "<user>", "td": "<device>", "conv": "...", "ts": 0, "h": {}, "nonce": "", "ct": "" }
```

Left out, each means the main device - what an envelope of today says.

### 6.3 Who gets a copy

| Message | Copies sealed for |
|---|---|
| 1:1 | every device of the other person, and every other device of the writer |
| Group | every device of every member, and every other device of the writer |
| Receipt (delivered, read) | every device of the message's writer; a read also goes to the reader's other devices |
| Edit, delete for everyone | as the message they change |
| Profile picture | every device of every contact, and the owner's other devices |

A copy for the writer's own devices has the body it has for everybody else,
wrapped: `{"type": "own", "peer": "<whom it was for>", "body": {...}}`. The
device that gets it files it as its owner's own message in that chat.

`outbox` in `DirectStore` is keyed by message, recipient **and device**; each
copy goes its own way - the direct link when that device has one, the relay
otherwise (§8) - and is kept until that device confirms it, as 1634 does per
person.

A message counts as delivered when the first of the other person's devices
has it, and as read when it was read on one.

### 6.4 Staying in step with someone's devices

The relay's answer to `POST /v1/messages` names, for each recipient, how far
their device list is. A ChatCube that is behind reads the list and sends the
copies that were missing; a copy for a device that has been removed is
dropped and reported back (`gone`).

### 6.5 What the owner's devices tell each other

Sealed bodies between the owner's own devices, never shown as messages:

| Body | Says |
|---|---|
| `own` | what the owner wrote elsewhere (§6.3) |
| `state` | read up to here in a conversation; deleted for myself; a conversation deleted; a call made, taken or missed elsewhere |
| `history`, `history-request` | §10 |

What needs no such body, because the relay keeps it for the ID: contacts,
requests accepted, blocks, groups and their members, the profile's name.

Kept per device, on purpose: the password and authenticator that protect
sign-in, the look, notification settings, and the sign-ins to Matrix,
Telegram and the other networks - each of those has devices of its own.

### 6.6 People with an older ChatCube, and people who are no contact yet

An older ChatCube - from before this, or from before sessions - seals for the
ID's key and so reaches **the main device only**. Two rules cover it:

- **In:** the main device passes on what only it could read, as an `own`
  copy marked `via: main`.
- **Out:** a linked device cannot write to an older ChatCube directly (that
  one would not know its key). It hands the message to the main device,
  which sends it. Until the main device has been online the message shows a
  clock, and the chat says once: *Anna's ChatCube is older - messages to her
  go through your main device.*

The relay tells which contacts know devices (it notes it at sign-in, as it
notes `requests` today), so ChatCube knows before it sends.

The same *in* rule serves **contact requests**. Someone who is no contact
yet does not get to read the device list, so the few words they may leave
reach the main device. *Wants to chat with you* still appears on every
device at once - it comes from the relay's contact list - and any device can
accept. From the acceptance on, they write to all devices.

## 7. The relay (1.10)

| | |
|---|---|
| `POST /v1/login/challenge`, `POST /v1/login` | take a `device`, which signs `"chatcube-login-v2\n" nonce \n device` with its own key. The relay lets in a device the list names, that was not removed or replaced, and that is not logged out (§11.2). An ID that has a list no longer signs in with the ID's key alone. `devices: true` from both sides says each knows devices. A session belongs to one device. |
| `POST /v1/link`, `GET` / `POST /v1/link/{id}` | a pairing (§5): opened without a session, joined by a signed-in main device, carries the two sides' frames, gone after ten minutes or one use |
| `GET /v1/users/{id}/devices?since=<seq>` | `{seq, head, entries, skip}` - the signed list, and the devices nobody seals for just now (dormant, or logged out); to accepted contacts and fellow group members |
| `POST /v1/devices` | `{entry}` - `add`, `remove`, `main`, `leave`; checked as a group's log entry is. 409 `conflict` when the list has moved on. A `main` entry without a session: §4.2 |
| `GET /v1/devices` | the owner's own: each device with its name, when it was added, when it was last online, and whether it is dormant or logged out (by which device, when) |
| `POST /v1/devices/{device}/logout` | the emergency logout (§11.2), asked by any signed-in device of the ID for another one: `{code}` when an authenticator confirms it; otherwise, or as well, 202 and a link to the confirmed address. Five an hour |
| `GET` / `POST /logout-device?token=` | the page the link opens: which device, which one asked and when, and a button - a form `POST` the relay takes only from its own page, as `/recover`. Good for 30 minutes, once |
| `DELETE /v1/devices/{device}/logout` | the main device lets a device back in. The main device itself: asked with its own key, and confirmed as the logout was |
| `PUT` / `DELETE /v1/profile/authenticator` | the authenticator that confirms an emergency logout: `{secret, code}`, proven with a first code; kept encrypted with the relay's recovery key, as the recovery copy is |
| `PUT /v1/profile` | also `emergency_logout`: `email`, `code` or `both`; the profile says `emergency_logout_available` |
| `PUT /v1/prekeys`, `POST /v1/prekeys/query` | per device. A caller that knows devices gets `{<user>: {<device>: bundle}}`; any other gets the main device's bundle for older ChatCubes, as now |
| `POST /v1/messages` | each copy names `device` (left out: the main device). The answer carries each recipient's list number (§6.4) |
| `GET /v1/messages`, `POST /v1/messages/ack` | the calling device's queue alone |
| WebSocket | `message.new` to the device the copy is for; `signal` with `device` and `to_device`; `presence` names the devices that are online; `devices.update {user_id, seq}` to contacts, fellow members and the owner's other devices; `device.logged_out {device, by}` to the owner's devices; `typing` not to the writer's own devices |

**Database** (one more migration): `devices` (user, device, key, name, added,
removed, last online, logged out when and by which device), `device_log`, the
list's number and head on `users`, whether the user's ChatCube knows devices,
how an emergency logout is confirmed and the authenticator's secret;
`messages`, `prekeys` and `sessions` get a `device` column
(`UNIQUE (recipient, device, message_id)`); the e-mailed links get the
purpose `logout`.

**Limits.** `CHATCUBE_RELAY_MAX_DEVICES`: five linked devices beside the
main one. A group message is one copy per device, so a private group of 64
can come to more copies than one request carries (256): ChatCube already
splits a file's parts over requests and does the same here; the relay counts
a message once however many requests bring it.

**Dormant devices.** A linked device that has not signed in for 45 days is
marked `dormant`: nobody seals for it any more (its queue would only expire).
It wakes at its next sign-in and fetches what it missed from the owner's
other devices (§10).

**Device names** ("Phone") are the owner's alone: the relay keeps them as it
keeps the e-mail address, and no other answer carries them.

What the relay holds is still only undelivered ciphertext, now one copy per
device, each deleted when its device has it or after 30 days.

## 8. Direct links, the local network, calls

- **Links** are per pair of devices: `LinkManager` keys a link by user and
  device. Signalling names both devices and is signed by the sending device's
  key; the receiver checks the key against the list. A 1:1 message goes over
  the link to each device that has one and through the relay to the rest. Two
  devices of one owner link to each other too - at home, over the local
  network.
- **The local network**: the mDNS record gains `dev=<device>`; the handshake
  of `DirectLan` proves the device's key, and the device shows its
  certificate, so two ChatCubes that have no relay in reach still know whom
  they talk to. A removal they have not heard of cannot be known there - the
  list number in every message (§4.3) closes that as soon as either hears.
- **Calls**: `call-invite` goes to every device and all of them ring. The
  first `call-accept` takes the call; the caller hangs up on the others with
  the reason `elsewhere`, and they stop ringing. The call's line in the chat
  reaches the other devices as `state`.

## 9. Groups

Membership stays a matter of IDs: a group's signed list names people, not
devices, and nothing in it changes when someone links a device. Sealing
changes - every device of every member (§6.3).

A linked device must be able to make a group, add someone, join and leave,
and those are entries signed with the ID's key today. So an entry may be
signed by a device instead (`"chatcube-group-v2\n" ... \n device`), carrying
the device's key and certificate; the relay and every member check the
certificate and that the list has not removed the device.

A member with an older ChatCube cannot check such an entry and would take the
change for the relay's own. While a group has such a member, the relay
refuses a device-signed entry (409 `needs_main_device`) and ChatCube says
*Do this on your main device* - which signs it with the ID's key, as today.

Somebody who joins a group still sees what is written from then on. A new
*device* of somebody who was already in it gets the earlier messages from
its owner's other devices (§10), not from the group.

## 10. The history on a new device

The relay never held the history, and this keeps it so.

- **At linking**, the new device asks *Copy my chats to this device?* -
  everything, the last 30 days, or nothing. The device that has them sends
  them over a **direct link** between the two (local network or WebRTC; TURN
  when nothing else connects, and TURN stores nothing): the conversations,
  then the messages newest first in batches, so the newest chats are usable
  at once. It can stop and go on later; each conversation remembers how far
  it came.
- **Pictures and files**: the small previews come with the messages. A file
  itself is fetched when it is opened, from whichever of the owner's devices
  has it and is online - the same parts a file is sent in today.
- **Catching up**: a device that was off for longer than the relay keeps a
  copy (30 days), or that was dormant, asks its siblings for what it lacks
  (`history-request`: conversation, since when). The store's
  `UNIQUE(conv, client_id)` makes a message that comes twice one message.
- Nothing of this passes through the relay's queue. Two devices that are
  never online together do not exchange history, and ChatCube says so
  (*Open ChatCube on "Desktop" to bring the older messages here*).

## 11. Removing a device, losing one, replacing the main device

### 11.1 Removing a device

*Settings > Devices > Remove*, on the main device:

1. the main device writes `remove`;
2. the relay deletes that device's queue, prekeys and sign-ins and closes its
   connections;
3. everybody's ChatCube forgets its sessions with that device and seals
   nothing for it any more - on the list's word, not the relay's;
4. the device, at its next sign-in, is told it was removed, signs out, and
   deletes its history when the entry says `erase` (never a spare key:
   §11.3). A thief's ChatCube will not do the last part: what was on the
   device stays readable to whoever has the device. Nothing written
   afterwards is.

A device removes **itself** with *Sign out of this device* (`leave`).

### 11.2 Emergency logout, from any device

Removing needs the main device, and the main device may be at home - or be
the one that was stolen. So any device of the ID can have another one, the
main one included, **logged out at the relay at once**:

1. *Settings > Devices > "Laptop" > Log out now*, on any device.
2. The relay wants a confirmation that is more than a device's word: a **link
   e-mailed to the confirmed address** (a page with a button, as recovery
   has), or the **code of an authenticator** the ID registered with the
   relay, or both - as the owner chose beforehand.
3. From that moment the relay lets that device in no more, closes its
   connections, and names it in the answers about the device list, so that
   **nobody seals for it** (as for a dormant device). Every other device of
   the owner is told, and the address gets an e-mail: which device was logged
   out, by which one, and when.
4. What follows makes it final: the main device removes the device (§11.1),
   or, when it was the main device, a new main device replaces it (§11.4).

What it is, and what it is not:

- It is the relay's doing, not a signed entry, so it holds as far as the
  relay is honest. It gives the relay nothing it lacks today: the relay can
  only withhold, which it always could. And contacts lose nothing by
  believing it - a device they skip catches up from its siblings (§10).
- **A mistake**: the main device lets the device back in (*Let it back in*).
  A main device that was logged out comes back only with the same
  confirmation again.
- **Somebody who steals a linked device and reads the owner's e-mail** could
  log the owner's other devices out. The main device undoes that and removes
  the stolen device, which ends it: a removed device can ask for nothing.
  Owners who want more choose *both*, the link and the code.
- **The authenticator** here is one the relay can check, so the relay keeps
  its secret (encrypted with the relay's recovery key, as the recovery copy
  is). It is not the authenticator that protects a device's sign-in: that
  one's secret stays in the device's vault and is checked there. An
  authenticator app on the phone is lost with the phone - UltraAuthenticator
  on another device, or the e-mail link, is the answer to that.
- A relay that can send no e-mail and has no recovery key cannot offer it and
  says so (`emergency_logout_available: false`). ChatCube then says that a
  device can only be removed on the main device.
- With no device at hand (a later phase): the same page, reached from the
  relay's own site with the e-mail address alone.

### 11.3 The spare key

So that losing the main device does not cost the ID, a linked device of the
owner's choice keeps **a copy of the ID's key that only a passphrase opens**.

- **Making it**, on the main device: *Settings > Devices > "Phone" > Keep a
  spare key on this device* - offered when the first device is linked. The
  owner sets a **spare-key passphrase**: ChatCube offers six random words to
  write down, or takes the owner's own of 16 characters or more. The main
  device encrypts the ID's key under it (Argon2id, then XChaCha20-Poly1305 -
  what the key vault's password protection uses - with the ID and the device
  as associated data) and sends the result to that device over their
  session. The passphrase is kept nowhere.
- **Keeping it**: the linked device stores the sealed copy in its vault. It
  cannot open it, and neither can whoever takes the device, without the
  passphrase.
- **Using it**: *Make this the main device*, on that device, asks for the
  passphrase, opens the copy, and goes on as §11.4 says.
- **Looking after it**: a few times a year the device asks for the
  passphrase and tries it on the copy, so a forgotten one is noticed while
  the main device can still make a new spare.
- **Replacing or deleting it** happens only with the owner at the device
  that keeps it, never on the main device's word alone, and `erase` leaves
  it: the main device may be the one in the wrong hands.

**The cost.** A spare key is the ID's key outside the main device. If the
device that keeps it is stolen, removing the device does not take the copy
back: from then on the passphrase alone stands between the thief and the ID,
and the thief can try passphrases for as long as they like. Hence six words
rather than a short password, one device rather than several, and a device
that is not usually in the same bag as the main one. Owners who would rather
trust their relay turn on account recovery instead; both can be on.

### 11.4 A new main device

However a device comes by the ID's key - the spare key, account recovery, or
the main device handing it over while it still works (a later phase) - it
becomes the main device in the same way:

1. it checks that the key is the ID's: the user id is the key's hash;
2. it writes a `main` entry that names its own device key. A device that is
   signed in delivers it as any entry; one that is not - a new computer after
   a recovery, or a device a thief removed - delivers it with the recovery's
   approval or the confirmation of §11.2 (§4.2);
3. the device that was main is out: its own key is no longer the one the
   list names, so it cannot sign in - although it still holds the ID's key -
   and can deliver no entry;
4. a linked device that became main keeps its history and its sessions. For
   older ChatCubes it publishes prekeys the ID's key signs, and their
   sessions begin anew, as 1634 does after a lost record;
5. the contacts' chats say *Anna's main device changed*.

*Recover my ChatCube ID* therefore works on a device that is already linked:
it becomes the main one and keeps its history. On a new computer it gives a
main device with an empty history, which the linked devices fill (§10).

A copy of the data folder, restored, **is** the main device it was copied
from - same key, nothing to write. If the main device was replaced in the
meantime, the restored one is told so and offered *Link this device
instead*, as the old main device is, should it turn up again.

### 11.5 When a device is lost

| Lost | Do | Result |
|---|---|---|
| A linked device | *Remove* on the main device. Away from it: *Log out now* on any device first | It reads nothing new and cannot come back |
| The main device, broken | *Make this the main device* (spare key), or *Recover my ChatCube ID* | The same ID with a new main device. Nothing else changes |
| The main device, stolen | *Log out now* on any device, then a new main device as above. Should the thief have removed the owner's devices first, the spare key still works: its `main` entry is delivered with the confirmation of §11.2 | The stolen computer is out at the relay and replaced on the list. It still holds the ID's key unless a password protects its vault: §13 says what that is still good for |
| The main device, with no spare key, no recovery and no backup | - | The linked devices go on chatting with everyone whose ChatCube knows devices. No device can be added or removed, and older ChatCubes cannot be reached. This is the one case that still ends in a new ID - which is why ChatCube asks for a spare key or recovery when the first device is linked (§5) |

### 11.6 Two copies of one data folder

Copying the data folder stays what it is: a backup, or a move of one device.
Two running copies of one installation were never supported and stop working
with sessions; the relay notices two connections of one device and ChatCube
says *This ChatCube is open on another computer - link that one as a device*.

## 12. What the owner sees

- **Sign-in card**: *Link this device to my ChatCube ID*, beside *Recover my
  ChatCube ID*.
- **Settings > Devices**: this device and the others - name, *main* or
  *linked*, added when, last online, *dormant*, *logged out*.
  - On the main device: *Link a device*, *Rename*, *Remove*, *Let it back
    in*, *Keep a spare key on this device*.
  - On a linked device: *Sign out of this device*, and *Make this the main
    device* where a spare key is kept.
  - On any device: *Log out now* beside every other device, and *Confirming
    an emergency logout* - the e-mail link, an authenticator code, or both.
- **In a chat**: the one-line notices of §4.3; a clock on a message that
  waits for the main device (§6.6).
- **Edit profile > Getting this ID back** says what it means once devices
  exist: the key comes back as the *main* device, here or on a new computer,
  and names the spare key as the way that needs no relay.

All of it built from UltraCanvas elements, every text through `Tr`.

## 13. What holds, and what does not

| If | Then |
|---|---|
| the relay adds a device of its own | no ChatCube seals for it: the ID did not sign it |
| the relay hides a new device | that device gets nothing until it stops - a delay, nothing read |
| the relay hides a removal | every message of the owner's says how far the list is; a contact who hears from the owner learns of it |
| somebody sits in the middle of a linking | the number on the two screens differs, or the QR code's hash does not fit |
| a linked device is stolen | logged out from any device at once, then removed: it reads nothing new, cannot return, cannot sign as the owner. It keeps the history it had |
| the stolen device kept a spare key | as above for the device; for the ID's key, the passphrase alone holds from then on (§11.3) |
| the main device is stolen | logged out from any device, then replaced by a new main device: at an honest relay it is out for good. It keeps the ID's key, unless a password protects its vault |
| a replaced main device still has the ID's key | it can write list entries, but deliver them only through a relay that helps it, or to a ChatCube on its own local network that has not heard of the real ones - one that has refuses the fork and says so. It can pose as the owner to an older ChatCube on a local network, and open messages somebody recorded from before sessions. An owner who fears that much makes a new ID; nobody else has to |
| the thief also reads the owner's e-mail | they can confirm a logout or a recovery as the owner can. The mailbox is the root of an ID with recovery today, and stays it; *both* (link and code) raises the bar |
| the relay does not log a device out, or lets one back in | an emergency logout is the relay's word (§11.2). A removal and a replaced main device are on the signed list, and hold regardless |
| a device's record is copied | forward secrecy is per device: the copy opens what that device had stored; a session somebody looked into closes again behind them, as 1634 has it, and removing the device ends it for good |

**New costs, said plainly.** The relay learns how many devices an ID has and
when each is online. Contacts learn the number, and when a device comes or
goes. A message costs one small sealed copy per device instead of per
person. Until everybody's ChatCube knows devices, some messages wait for
the main device (§6.6). And with an authenticator registered for the
emergency logout, the relay keeps one more secret.

## 14. Phases

Each ends in something a person can use.

| | Delivers | Mainly in |
|---|---|---|
| 0 | Pull request 1634 merged; relay 1.9 live | - |
| 1 | **A second device that chats.** Device keys and the signed list; linking by QR code and number; a session, prekeys and a queue per device; copies to all devices, the owner's own included; older ChatCubes through the main device; removing a device; the emergency logout confirmed by e-mail; the spare key and a new main device (by recovery too); *Settings > Devices*. Linked devices use the relay's queue only; no calls on them yet. | relay (`app.py`, `store.py`, `migrations.py`, a `devices.py` beside `roster.py`); `DirectDevices.*` (new), `DirectSessions`, `DirectStore`, `DirectProvider`; the sign-in card and settings |
| 2 | **The same ChatCube everywhere.** Read state, deletions and calls told between devices; direct links and the local network per device; calls ring everywhere; groups made and changed from any device; the emergency logout confirmed by an authenticator code. | `DirectLinks`, `DirectLan`, `DirectCalls`, `DirectRoster`, `roster.py` |
| 3 | **The history comes along.** Copy at linking, files on demand, catching up after a long absence. | `DirectHistory.*` (new), `DirectStore` |
| 4 | **Housekeeping.** The main device handed over while it works; a device logged out from the relay's page with no device at hand; dormant devices; fewer bytes for big groups and files (the body sealed once, only its key per device). | relay and provider |

**Tests**, as 1634 set the bar: a `DirectDeviceTests` suite beside
`DirectSessionTests` - two and three devices of one ID against a contact
with two, over the relay, a link and the local network; a device linked
while messages are on their way; a device removed, then tried again; the
relay naming a device the ID did not sign; a pairing with somebody in the
middle; a logout asked for without its confirmation; a main device that was
replaced and tries to sign in, or to write an entry; a spare key and a wrong
passphrase; a list that forks. Each protection taken out of the code in turn must make a test fail.
Relay tests for every row of §7, run against a relay 1.9 and an older
ChatCube too.

## 15. Decisions

M1 was decided on 2026-12-24. The others are proposed, for review.

| Id | Question | Proposed | The other way |
|---|---|---|---|
| M1 | Do all devices hold the ID's key? | **Decided: no.** Every device has its own key and the main device alone the ID's (§4.1), with the emergency logout (§11.2) and the spare key (§11.3) | Every device holds it and the relay keeps a list to log devices out from: all devices equal and less to build, but a stolen device keeps a key that cannot be changed, and shutting it out rests on the relay |
| M2 | How is a linking confirmed? | **QR code, or a six-digit number compared on both screens** | QR code only: one path less, but no way for two computers without a camera |
| M3 | Where does a new device's history come from? | **From another device, over a direct link** (§10) | An encrypted backup at the relay: works with the old device off, but the relay then keeps history |
| M4 | How many devices? | **Five linked, beside the main one** | More: every message grows with it |
| M5 | When does a silent device stop getting copies? | **After 45 days** (dormant) | Never: senders seal for devices that will not come back |
| M6 | Are contacts told when someone links a device? | **Yes, one quiet line in the chat** | No: quieter, but a device nobody expected goes unnoticed |
| M7 | Who may read a device list? | **Accepted contacts and fellow group members**; a request reaches the main device (§6.6) | Anyone who may write: requests reach every device directly, and anyone who knows an ID learns how many devices it has |
| M8 | Older ChatCubes | **Through the main device**, in both directions (§6.6) | Not at all from a linked device: less to build, but at first nearly every contact is "older" |
| M9 | What confirms an emergency logout? | **A link to the confirmed e-mail address; an authenticator code instead or as well, as the owner chooses** (§11.2) | A device's word alone: any stolen device that is still signed in could then log the others out |
| M10 | The spare key's passphrase | **Six random words ChatCube offers, or the owner's own of 16 characters or more; on one device** (§11.3) | A shorter one: easier to keep in mind, and guessable by whoever steals the device |

## 16. Not in this proposal

- **Waking a phone.** The relay has no push service, so a phone gets its
  messages when ChatCube runs. A queue per device makes that safe - nothing
  is lost - but it is not instant. Worth a proposal of its own.
- The sign-ins to Matrix, Telegram and the other networks: per device, as
  each network has its own idea of devices.
- A security code two people compare, signatures a quantum computer cannot
  forge, a new key for an ID that keeps its contacts: open in
  `ChatCubeDirectPlan.md` §4, and not made harder by this.
- `ChatCubeDirectPlan.md` §4 still says the ID's key never leaves the
  device; recovery and the copied folder already contradict it. To be put
  right with phase 1.
