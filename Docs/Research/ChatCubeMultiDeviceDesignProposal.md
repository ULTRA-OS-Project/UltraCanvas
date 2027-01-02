# ChatCube Direct on several devices — Design Proposal

**Date:** 2026-12-24
**Status:** All ten decisions (M1 to M10) were taken on 2026-12-24 (§15).
Phase 1 is implemented, in its four steps (§14): every device has a key of
its own and the device list of §4.2 exists (relay 1.10); everything is a
device's - signing in, prekeys, sessions, the relay's queue, the envelope's
`fd` and `td` (relay 1.11); a device is linked and chats - the pairing of
§5, copies to the owner's own devices, *Settings > Networks > Devices*
(relay 1.12); and a device is removed, signs itself out or is logged out,
and a linked device becomes the main one with the spare key (§11; relay
1.13). What of §11 waits for a later phase is listed in §14.
Phase 2 has begun: its first step, what the owner does to a chat on all
their devices (§6.5's `state`), is built (§14).
**Builds on:** [`ChatCubeDirectPlan.md`](ChatCubeDirectPlan.md) (identity,
relay, groups) and on the sessions with forward secrecy of
[pull request 1634](https://github.com/ULTRA-OS-Project/UltraCanvas/pull/1634)
(merged on 2026-12-24): relay 1.9, envelope version 2, one session per pair
of people.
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
5. **Linking**, approved on the main device: a phone scans a QR code, a
   computer takes a code and compares a number.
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
  (§4.2) and nothing else: no sign-in, no prekeys, no session and no group
  entry is made with it any more.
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

Every ID has a list, with one device or with several. A new ID writes the
first entry when it is made. An ID from before devices gets its list at the
first start of a ChatCube that knows them: it makes the device's own key and
writes `main`. Nothing works without a list (M8, §7).

The relay checks every entry by the same rules as the clients
(`chatcube_relay/devices.py`), and takes one only from a signed-in device of
that ID - but for a list's first entry, which nobody could be signed in to
deliver. So nobody adds a device with a signature alone, or with a sign-in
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
2. **Main device**, *Settings > Devices > Link a device*. A password or
   authenticator code that protects the ID is asked for first. Then, by the
   kind of device it is (M2):
   - **a phone or tablet** scans the QR code with its camera
     (`UltraCanvasQRCode.h`);
   - **a computer** - Linux, Windows, macOS - asks for the pairing code.
3. The two agree on a key over the pairing (X25519, each side committing to
   its key before showing it). A QR code carries the hash of the new
   device's key, which the main device checks: nothing is left to compare.
   After a typed code, **both screens show a six-digit number**, and each
   device asks whether the other shows the same: the main device before it
   links, the new one before it takes the ID it is given (somebody in
   between could otherwise hand it an ID of their own). A phone whose
   camera cannot be used takes the pairing code and the number, as a
   computer does.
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

The QR code is always shown by the new device and read by the main one,
never the other way round. Whoever photographs it gains nothing, because only
a signed-in main device can act on it. That is why a computer that is the
main device takes a typed code instead of showing a QR code to a new phone.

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

- **Prekeys**: one bundle per device, signed by that device's key - the
  message 1634 signs, `"chatcube-prekey-v1\n" key_id \n id \n created \n x
  \n k`, where `key_id` is now the hash of the device's key. Whose device it
  is, the device list says.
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

Both are always there.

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
| `own` | what the owner wrote elsewhere (§6.3), whom they let in there (`accept`), or what only the main device was sent (§6.6). Each is confirmed (`own-receipt`) |
| `state` | read up to here in a conversation; deleted for myself; a conversation deleted; a call made, taken or missed elsewhere |
| `history`, `history-request` | §10 |

What needs no such body, because the relay keeps it for the ID: who the
contacts are, groups and their members, the profile's name. Whom the owner
*lets in* is another matter: a device accepts nobody on a relay's word, so
the device it was said on tells the others (`own` with the body `accept`).
Blocks go the same way, with `state`.

Kept per device, on purpose: the password and authenticator that protect
sign-in, the look, notification settings, and the sign-ins to Matrix,
Telegram and the other networks - each of those has devices of its own.

### 6.6 People who are no contact yet

Someone whose contact request is not answered yet does not get to read the
device list (M7): the relay gives them the main device alone - its key, its
certificate and its prekeys. The few words they may leave therefore reach the
main device, which passes them on to the owner's other devices as an `own`
copy marked `via: main`. *Wants to chat with you* still appears on every
device at once - it comes from the relay's contact list - and any device can
accept. From the acceptance on, they write to all devices.

## 7. The relay (1.10)

ChatCube is in testing, so there is no path for a ChatCube from before
devices (M8): the relay and every ChatCube are updated together. Relay 1.10
answers a sign-in that names no device with `upgrade_required`, and a
ChatCube that meets an older relay says that it needs relay 1.10. Copies
that still wait in a queue at the update go to the main device, which holds
the keys they were sealed for; sessions then begin anew, between devices.

| | |
|---|---|
| `POST /v1/login/challenge`, `POST /v1/login` | take a `device`, which signs `"chatcube-login-v2\n" nonce \n device` with its own key. The relay lets in a device the list names, that was not removed or replaced, and that is not logged out (§11.2). Nobody signs in with the ID's key any more. A session belongs to one device. |
| `POST /v1/link`, `POST /v1/link/join`, `POST /v1/link/{id}`, `.../close` | a pairing (§5): opened without a session, joined by a signed-in main device with its code or id, carries the two sides' frames, gone after ten minutes or when one side closes it |
| `GET /v1/users/{id}/devices?since=<seq>` | `{seq, head, entries, skip}` - the signed list, and the devices nobody seals for just now (dormant, or logged out); to accepted contacts and fellow group members |
| `POST /v1/devices` | `{entry}` - `add`, `remove`, `main`, `leave`; checked as a group's log entry is. 409 `conflict` when the list has moved on. A `main` entry without a session: §4.2 |
| `GET /v1/devices`, `PUT /v1/devices/{device}` | the owner's own: each device with its name (set by the device itself, or by the main one), when it was added, when it was last online, and whether it is dormant or logged out (by which device, when) |
| `POST /v1/devices/{device}/logout` | the emergency logout (§11.2), asked by any signed-in device of the ID for another one: `{code}` for an owner who chose the authenticator; otherwise 202 and a link to the confirmed address. Five an hour |
| `GET` / `POST /logout-device?token=` | the page the link opens: which device, which one asked and when, and a button - a form `POST` the relay takes only from its own page, as `/recover`. Good for 30 minutes, once |
| `DELETE /v1/devices/{device}/logout` | the main device lets a device back in. The main device itself: asked with its own key, and confirmed as the logout was |
| `PUT` / `DELETE /v1/profile/authenticator` | the authenticator that confirms an emergency logout: `{secret, code}`, proven with a first code; kept encrypted with the relay's recovery key, as the recovery copy is |
| `PUT /v1/profile` | also `emergency_logout`: `email` (the default) or `code`; the profile says `emergency_logout_available` |
| `PUT /v1/prekeys`, `POST /v1/prekeys/query` | per device: `{<user>: {<device>: bundle}}`. To someone who may not read the list (§6.6), the main device's alone |
| `POST /v1/messages` | each copy names its `device`. The answer carries each recipient's list number (§6.4) |
| `GET /v1/messages`, `POST /v1/messages/ack` | the calling device's queue alone |
| WebSocket | `message.new` to the device the copy is for; `signal` with `device` and `to_device`; `presence` names the devices that are online; `devices.update {user_id, seq}` to contacts, fellow members and the owner's other devices; `device.logged_out {device, by}` to the owner's devices; `typing` not to the writer's own devices |

**Database** (one more migration): `devices` (user, device, key, name, added,
removed, last online, logged out when and by which device), `device_log`, the
list's number and head on `users`, how an emergency logout is confirmed and
the authenticator's secret;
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
and those are entries signed with the ID's key today. From now on an entry
is signed by the device that makes it (`"chatcube-group-v2\n" ... \n device`)
and carries the device's key and certificate; the relay and every member
check the certificate and that the list has not removed the device. The
entries already in a group's log, signed with ID keys, stay valid as they
are.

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
2. The relay wants a confirmation that is more than a device's word (M9):
   by default a **link e-mailed to the confirmed address** (a page with a
   button, as recovery has). An owner who chose so beforehand gives the
   **code of an authenticator** the ID registered with the relay instead.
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
  An owner whose mailbox is open on every device chooses the authenticator
  code instead of the link.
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
  **spare-key passphrase** is six random words (M10): ChatCube draws them
  from a fixed list of 7776 words - about 77 bits of chance - shows them
  once for the owner to write down, and has them typed back before it goes
  on. It takes no passphrase of the owner's own making. The main device
  encrypts the ID's key under it (Argon2id, then XChaCha20-Poly1305 -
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
4. a linked device that became main keeps its history and its sessions: its
   own key is the one it had;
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
| The main device, while another computer still has the ID's key (it is told so when it starts) | *Recover my ChatCube ID* there | That computer is the main device, by the e-mailed link - with recovery off too (relay 1.17.0) |
| The main device, with no spare key, no recovery, no backup and no other computer that has the key | - | The linked devices go on chatting, but no device can be added or removed, and the first words of a contact request reach nobody (§6.6). This is the one case that still ends in a new ID - which is why ChatCube asks for a spare key or recovery when the first device is linked (§5) |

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
    an emergency logout* - the e-mail link, or an authenticator code
    instead.
- **In a chat**: the one-line notices of §4.3.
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
| a replaced main device still has the ID's key | it can write list entries, but deliver them only through a relay that helps it, or to a ChatCube on its own local network that has not heard of the real ones - one that has refuses the fork and says so. It can open messages somebody recorded from before sessions. An owner who fears that much makes a new ID; nobody else has to |
| the thief also reads the owner's e-mail | they can confirm a logout or a recovery as the owner can. The mailbox is the root of an ID with recovery today, and stays it; for the logout, the authenticator code instead of the link takes the mailbox out of it |
| the relay does not log a device out, or lets one back in | an emergency logout is the relay's word (§11.2). A removal and a replaced main device are on the signed list, and hold regardless |
| a device's record is copied | forward secrecy is per device: the copy opens what that device had stored; a session somebody looked into closes again behind them, as 1634 has it, and removing the device ends it for good |

**New costs, said plainly.** The relay learns how many devices an ID has and
when each is online. Contacts learn the number, and when a device comes or
goes. A message costs one small sealed copy per device instead of per
person. And with an authenticator registered for the emergency logout, the
relay keeps one more secret.

## 14. Phases

Each ends in something a person can use.

| | Delivers | Mainly in |
|---|---|---|
| 0 | Pull request 1634 merged (done, 2026-12-24); relay 1.9 live | - |
| 1 | **A second device that chats.** Device keys and the signed list; linking by QR code on a phone and by number on a computer; a session, prekeys and a queue per device; copies to all devices, the owner's own included; every existing ID given its list at the first start; removing a device; the emergency logout confirmed by e-mail; the spare key and a new main device (by recovery too); *Settings > Devices*. Linked devices use the relay's queue only; no calls on them yet. | relay (`app.py`, `store.py`, `migrations.py`, a `devices.py` beside `roster.py`); `DirectDevices.*` (new), `DirectSessions`, `DirectStore`, `DirectProvider`; the sign-in card and settings |
| 2 | **The same ChatCube everywhere.** Read state, deletions and calls told between devices; direct links and the local network per device; calls ring everywhere; groups made and changed from any device; the emergency logout confirmed by an authenticator code. | `DirectLinks`, `DirectLan`, `DirectCalls`, `DirectRoster`, `roster.py` |
| 3 | **The history comes along.** Copy at linking, files on demand, catching up after a long absence. | `DirectHistory.*` (new), `DirectStore` |
| 4 | **Housekeeping.** The main device handed over while it works; a device logged out from the relay's page with no device at hand; dormant devices; fewer bytes for big groups and files (the body sealed once, only its key per device). | relay and provider |

Phase 1 comes in steps, each a pull request that leaves ChatCube working:

| Step | | |
|---|---|---|
| 1a | The device key and the signed device list: the rules, each ChatCube's own list begun and kept in step with the relay's, the relay's calls for it | done |
| 1b | Signing in, prekeys, sessions and the relay's queue per device; the envelope's `fd` and `td`; a copy for each device of the recipient, by their list; the relay takes only a ChatCube that knows devices; a recovered ID becomes the main device (the first part of §11.4). The ID's key still signs what phase 2 moves to devices: signalling, the local network's handshake, a group's entries | done |
| 1c | Linking a device (pairing code and number; the QR code shown, and taken as text), copies to the owner's own other devices, a stranger's words passed on by the main device, *Settings > Networks > Devices* | done |
| 1d | Removing a device and signing one out; a device that is out learns so, by the list; the emergency logout by e-mail, and the way back from it; the spare key; a linked device that becomes the main one | done |

Left out of step 1c, said plainly: the main device's **camera** does not read
the QR code yet (the page takes the pairing code; the QR code's text is
understood, so a scanner only has to hand it over); a pairing over the
**local network** with no relay (§5); and, between the owner's devices, what
the table of §6.5 calls `state` - read marks, deletions for oneself, blocks -
and the owner's picture, which come with phase 2.

Step 1d, as built, and where it differs from §11:

- **The way out is believed by the list, not the relay** (§11.1). A device
  that is off the list is told so by the relay (`device_removed`, with the
  list) once it proved its key; it forgets the ID - and deletes its chats
  for `erase` - only when that list continues its own under the ID's key
  and takes it off. A relay can lock a device out; it cannot make one
  forget.
- **Chats that are kept are their ID's.** A device that left without
  `erase` keeps them, and has them again when it is linked to the same ID;
  another ID that comes to the computer begins with none.
- **A logged-out main device asks itself to be let back in** (§11.2, "a
  mistake"): `POST /v1/devices/back-in`, proving its key as at a sign-in,
  and the same e-mailed confirmation - whose page says not to confirm for a
  device that is lost.
- **The spare key** (§11.3) as proposed, with two things made firmer: a
  device takes a spare key from its ID's main device only, and replaces one
  it keeps only after its owner deleted it at the device.
- **A device that was removed cannot use a spare key it still keeps.** The
  list's rule that a device taken out stays out holds for a `main` entry
  too, so that device would need a new key and the confirmation of §11.2
  to deliver the entry with nobody signed in. Until then the spare key
  works on a device that is still on the list - which is the case it is
  for: the main device lost, broken, or stolen and logged out. A removal
  leaves the copy in the device's vault, so that nothing is lost for when
  this comes.

Left out of step 1d, said plainly: the logout confirmed by an
**authenticator's code** instead of the e-mailed link (M9's second half,
with phase 2); the logout from the relay's page **with no device at hand**
(phase 4); the spare key **tried from time to time** so that a forgotten
passphrase is noticed (§11.3, "looking after it"); *Recover my ChatCube ID*
on a device that is **already linked** (§11.4 - recovery still wants a
computer with no ID, or one that is not on its ID's list: next
paragraph); the main device **handed over while it works**
(phase 4); and what a device that was logged out **missed** meanwhile - it
catches up once history travels between devices (phase 3).

**The ID on a computer that is not on its list** (§11.4, last paragraph; built
after phase 3). A data folder copied, or an ID recovered elsewhere, before
devices had keys leaves the ID's key on two computers, and the first to start
is the main device. The other one is refused, and until 0.1.83 was told to use
*Recover my ChatCube ID* - which was on the sign-in page only, that it never
sees, and refused a computer with an ID. It now says that it is not listed
(`UltraIMDeviceSafety::isNotListedHere`), and takes both ways as it is:
recovery, for that same ID alone, gives it the leave to write itself as the
main device; a link makes it a linked device, which deletes the ID's secret
key from its vault. Its chats, password and outbox stay. The ID's key alone
still signs nobody in.

Since relay 1.17.0 that recovery needs no copy of the key at the relay: the
computer signs with the key it has, and the owner confirms by the link
e-mailed to the ID's confirmed address. It gives the leave of §11.4 and no
key. A main device that was replaced has the key as well, and may have been
stolen, together with a mailbox that is open on it. So for an ID that ever
changed its main device this works only once none of its devices was connected
for seven days, and where a logout is confirmed by an authenticator (M9), its
code is asked for too. With recovery on, neither applies: there the mailbox
alone is enough already.

Phase 2 comes in steps too:

| Step | | |
|---|---|---|
| 2a | What the owner does to a chat, on all their devices: read, deleted for oneself, a chat deleted, somebody blocked (`state`, §6.5) | done |
| 2b | Signalling, direct links and the local network per device (§8): a link is between two devices, a linked device links directly and takes part at home, the owner's own devices link to each other there | done |
| 2c | Calls ring on every device; the first to answer takes the call, the others stop ("answered elsewhere"); a linked device calls | done |
| 2d | Groups made and changed from any device: an entry signed by the device that makes it (§9; relay 1.14) | done |
| 2e | The emergency logout confirmed by an authenticator's code (M9; relay 1.14) | done |

Step 2a, as built, and where it differs from §6.5:

- **Read is "up to the newest message that was there"**, by the time that
  message was sent, not a list of messages: one number, whatever the chat's
  length. A device keeps the mark, so a message from before it that gets
  there later comes in as read. The price: a message whose sender's clock
  is behind, and that reaches one device after the chat was read on
  another, counts as read there too.
- **A mark reaches no further than five minutes past the device's own
  now**: a device whose clock is far ahead cannot read, for the others,
  what is yet to be written.
- **The device it was read on tells the sender**; the others report
  nothing, so the sender hears it once.
- **A request is not read this way** - it is answered, and whom the owner
  lets in travels as `own` with `accept` (step 1c).
- **A deleted chat stays where something newer has come**: what arrived
  after it was deleted began the chat again on the device it was deleted
  on, too.
- **A block is told twice**, on purpose: sealed between the devices, at
  once, and by the relay's list at a device's next sign-in. Either alone
  blocks; neither alone unblocks a device that has not heard.
- Not in 2a: the **call's line** in the chat (with calls, step 2c), and the
  owner's **picture** on a linked device.

Step 2b, first half, as built, and where it differs from §8:

- **The relay is as it was.** It hands a signal to every device of the
  person it is for and names the sender's ID only; which device sent it and
  which is to take it are in the payload (`fd`, `td`), under the sending
  device's signature (`"chatcube-signal-v2"`). No relay to update for it.
- **A link is begun when there is something to send**, as before, and now
  for each device of the other person. Their being online says that one of
  their devices is: a device that does not answer is left alone for a
  minute, unless its owner comes online meanwhile.
- **Between the owner's own devices only at home**: the relay refuses a
  signal to oneself, so they link when the local network carries their
  signalling, and use the relay otherwise.
- **A call** was still set up with the other person's main device, and
  not taken from a linked one, until step 2c.

Step 2b, second half - the local network - as built:

- **The handshake is the device's** (hello `v` 2): the ID's key, the
  device's key and the ID's certificate for it; each end signs the other's
  nonce with its device key over both addresses. A ChatCube from before
  devices is refused (M8).
- **A certificate is not the last word.** It says the ID signed for the
  device once; a device that a followed list has taken out is refused all
  the same (for a stranger nearby, nobody's list is followed).
- **The announcement names the device** (`dev=`), and every device of a
  contact - and of the owner - that is seen is connected to.
- **Not run here: mDNS itself.** The test machine has no responder; the
  tests connect by address, which is the same connection from there on.

Step 2c, as built, and where it differs from §8:

- **One signal for every device.** The invite names no device (`"*"`): the
  relay hands it to each device of the person as it is, so it is one
  signature and one frame however many devices there are. Only a call's
  signals may be for every device; a link's offer must name one.
- **The call is the first answering device's.** The caller binds the call
  to the device whose accept came first; the callee to the device that
  invited. Nothing from another device is heard in it - not from another
  device of the caller's own either.
- **The reason to hang up on the others is not `elsewhere`** but the
  hangup that names the device that took the call (`by`, `answered`), which
  the call manager already had for several ChatCubes of one account: they
  end with "answered elsewhere" or "declined elsewhere".
- **No line in the chat.** §8 has the call's line reach the other devices
  as `state`. ChatCube keeps no line for a call in a chat at all - a call
  is told in the status line - so there is nothing to pass on yet.
- **Not handled:** two people calling each other at the same moment from
  different devices; a third device may ring until the ring time is over.

Step 2d, as built, and where it differs from §9:

- **The main device signs as before**, with the ID's key, so its groups
  need no newer relay. A linked device signs with its own key
  (`"chatcube-group-v2"`, naming the device, with its key and the ID's
  certificate for it) and needs relay 1.14; with an older one it says that
  this is the main device's there.
- **Who checks that the device is still its owner's: the relay, and only
  the relay.** §9 has "the relay and every member" check that the list has
  not removed the device. A member cannot: an entry a device signed while
  it was its owner's has to hold for whoever reads the group's list later,
  when the device may long be gone, and nothing in the list says the time
  - a member that refused such entries would lose every group a removed
  device ever changed. So a member checks the certificate (the device
  *was* the ID's), and the relay takes a device's entry from that device
  alone, signed in - which a device off the list, or logged out, is not.
  Against a relay working together with a stolen, removed device that is
  no protection; an entry signed with the ID's key has the same gap when
  the main device is the stolen one.
- **A group from before the lists** is still written down (`adopt`) by a
  main device.

Step 2e, as built, and where it differs from §7 and §11.2:

- **Registering the authenticator is choosing it.** §7 has a separate
  `emergency_logout` setting (`email` or `code`) beside the authenticator.
  There is none: with an authenticator registered a logout takes its code,
  and taking it off goes back to the link. The profile and the owner's
  device list say which (`emergency_logout`, `logout_by`).
- **The link is no way around the code.** With an authenticator registered
  no link is sent, and one from before confirms nothing - otherwise the
  code would protect nothing from somebody who reads the mailbox.
- **Only the main device registers one or takes it off.** A linked device
  that could would need nothing else to log the others out. (A stolen main
  device can - as it can remove every other device. That case is the spare
  key's, §11.3.)
- **A code is good once**, and for its own half minute and the one either
  side. The first code, which shows that the authenticator is set up, is
  not used up.
- **Tries are counted per device, and so are the e-mailed links now** (five
  an hour). Step 1d counted links for the ID as a whole, which let a stolen
  device use them up and keep its owner from logging it out.
- **A relay without a recovery key keeps no authenticator** (the key is
  sealed with it), and says so; an owner with no e-mail address but an
  authenticator can log a device out all the same.
- **In the app** the choice is in the main device's own *Manage* menu, and
  a line under the list says what confirms a logout: the page has no room
  for more.
- **Not done:** the owner cannot tell from the app which authenticator
  entry is the registered one after the set-up is closed - they take it off
  and set up a new one. And an authenticator kept only on the device that
  is stolen is lost with it; the set-up says to keep it elsewhere.

Phase 3 comes in steps too - commits on one branch, each verified and pushed
with no pull request open, and one pull request when the phase is complete
(rule 11 of `AGENTS.md`):

| Step | | |
|---|---|---|
| 3a | The record: a message's place in its conversation, so that older messages stand where they belong; a conversation's messages in pages, and the form they travel in | done |
| 3b | Two devices of one owner link directly through the relay too, not only on a local network (relay 1.15: it passes their signalling) | done |
| 3c | The history between devices: `history-request` / `history`, over a direct link only, pulled by the device that wants it, in pages, going on where it stopped (§10) | done |
| 3d | At linking: *Copy my chats to this device?* - everything, the last 30 days, or nothing; its progress; and saying when no device is there to give it | done |
| 3e | Files on demand: a file of an older message is fetched from another of the owner's devices when it is opened | done |
| 3f | Catching up after a long absence | done |
| 3g | The history from before a device was linked is the owner's to give: later than at linking, the device that has it asks first | done |

Step 3a, as built:

- **A message has a place** (`messages.ord`, schema 9). Until now the order
  of a conversation was the order of the rows, which is right while every
  message is added as it arrives and wrong once older ones come from
  another device. The place follows the arrivals - it never goes back, so a
  message that comes late still stands last, as before - and is the
  message's own time wherever that is later. A message brought from another
  device keeps the place it had there: the history is shown in the order
  the device it came from showed it in, and a message from in between
  stands in between. The pages of a chat, its last line and the search go
  by place. A record from before gets its places when it is first opened.
- **Sender time alone would not do**: somebody whose clock runs ahead would
  have every answer to them sorted above what it answers.
- **A page** is a conversation's messages before a place, newest first, and
  never ends between two messages of one place. What was deleted on the
  device that gets it stays deleted; what is unread on the device that has
  it arrives unread, and is reported read from wherever it is read.
- **What travels** (`DirectHistory.h`) is the message as the record keeps
  it and its small preview picture - not its file (3e), and not where the
  file is on the other device. Whether a message is the owner's own is read
  from who sent it, not from what the other device says beside it.
- **What it does not prove:** who wrote a message. The history is the word
  of one of the owner's own devices - which holds the chats, and could show
  them any text. A device taken out of the ID is asked for nothing more.

Step 3b, as built (the relay's half):

- **Relay 1.15** passes a signal that a device sends to its own ID on to
  that ID's other devices - not back to the sender, and to nobody else. The
  signalling is signed by the device and names the device it is for, as
  between two people (2b). Before, two devices of one owner could only link
  on a local network, which carries its own signalling.
- The history itself never goes through the relay - only the few messages
  that set the link up.
- **A device links with another of its owner's** when it has something for
  it that goes no other way (`LinkWithOwnDevice`): over the local network,
  or through a relay that says it passes such signals (`own_signals` in
  the sign-in answer; an older relay does not, and the history then goes on
  the local network only). The owner's devices have no "is online" for
  each other, so an attempt that reached nobody is given up at once (the
  relay says `undeliverable`) and tried again after a minute. A device that
  hears from one of the owner's that is not on its list yet - linked a
  moment ago - reads the list first, and then answers.

Step 3c, as built:

- **The device that wants the history asks for it**, a page at a time, and
  the other answers - two sealed bodies between two devices of one owner:

  | | |
  |---|---|
  | `history-request {id, what: "chats", from}` | the chats that device has, a hundred at a time, newest first. Somebody the owner has not let in is no chat yet |
  | `history-request {id, what: "messages", chat, before, since, limit}` | a page of that chat before a place, newest first, and nothing from before `since` |
  | `history {id, what, chats \| chat + messages, next}` | the answer; `next` says where the next page begins, 0 that this was the last |

  Asked for, nothing is sent faster than it is taken, and what stops - a
  device turned off, a link gone - goes on with the next question. Where it
  stands is in the record (which chats, and before which place each goes
  on), so it survives a restart, and a round can be called off and asked
  for again.
- **Over the direct link, or not at all.** Both bodies are sealed in the
  session of the two devices like everything between them, and handed to
  the link alone - never to the relay's queue, which never held the history.
  With no link there is nothing to do but wait, and the application is told
  so (`UltraIMHistoryState::waiting`).
- **From which device:** any other of the owner's, in the order of the
  list - so the main one first - and the next when that one is not there.
  Asked for by the owner, a link is tried at once, whatever a try of a
  moment ago came to.
  When it turns to another device in the middle of a chat, that chat is
  asked for again from its newest message: two devices need not have given
  a message the same place, and what is here already is not taken twice.
- **A page** is at most a hundred messages and what one envelope holds
  (about 40 KB with the previews; a preview is at most 24 KB), never cut
  between two messages of one place.
- **The last 30 days, and then the rest:** `since` is a place, so asking for
  everything later goes on, in each chat, before where the first round
  stopped.
- **A device its owner had logged out** (§11.2) is given nothing and asked
  for nothing; let back in, it gets the rest.
- **An answer is taken only for what was asked** - that device, that
  question, that chat. A device that answers the same place again, or a
  list that does not get on, is taken to have reached its end: a faulty
  device cannot keep another asking for ever. A message names who sent it
  as an ID and its file as a sender makes file ids, or it is not taken -
  the preview's file is named by both.
- **What it does not change:** any device on the list is the owner's, and
  is given the history when it asks. A linked device in the wrong hands,
  not logged out yet, can so read what was written before it was linked -
  as it reads everything written since. The emergency logout ends both.
- UltraIM: `UltraIM_RequestHistory(provider, scope, cb)`,
  `UltraIM_GetHistoryState(provider)` and a `HistoryChange` event
  (plug-in interface 23).

Step 3d, as built:

- **The device that was linked asks**, once it is signed in: *Copy your
  chats to this device?* - *Everything*, *The last 30 days*, *Not now*. The
  status line says where the copying stands (*chat 3 of 12*), that it is
  done, and - when no other device is running - *Open ChatCube on another
  of your devices to bring your earlier messages here*.
- **Later**, under Settings > Networks > Devices, this device's *Manage*
  menu copies everything, the last 30 days, the rest after the last 30
  days, or stops; the page says where it stands while it is going.
- A chat that is open shows the earlier messages it gets.
- Asked on the new device, not on the one that gives: that one is not
  asked whether it wants to (see "what it does not change" above).

Step 3e, as built:

- **A message comes with its preview, its file is fetched when it is asked
  for** (`DownloadAttachment`; in ChatCube: a click on the file, the
  picture, the video or the voice message):

  | | |
  |---|---|
  | `file-request {id, chat, message, from, count}` | the parts of that message's file from part `from` on, eight at most (256 KB) |
  | `file-part {id, seq, data}` | one part - as many answers as parts were asked for |
  | `file-part {id, none: true}` | that device does not have the file (any more), or not as the message says it is |

  The parts are the ones a file is sent in (32 KB), kept where the parts
  of a file from its sender are kept, and the file is put together and
  checked the same way: its size, and its hash where the message names one.
  A device cannot hand over another file than the one the message is about;
  one that tries is not asked again.
- **Over the direct link**, as the history, from the first device that has
  the file: one that says it has it not, or answers nothing three times
  over, is passed by for the next. A link is tried with every device of
  the owner's side by side - the reader is waiting - and again every two
  seconds, not after the minute a link that did not open is otherwise left
  alone.
- **Said, when it does not come:** *it is on another of your devices - open
  ChatCube there* when none can be reached, *none of your devices that are
  running ChatCube has it* when those that can do not have it. Of a message
  younger than ten minutes nothing is said: its file may be on its way from
  its sender still.
- With no other device nothing changes: a file comes from its sender, or
  not at all.

Step 3f, as built:

- **The relay says how long it keeps a message** for a device that is
  away (`keeps_seconds` in the sign-in answer of relay 1.15; 30 days).
- **A device that was away for longer** - less a day - **asks the owner's
  other devices for what it missed**, by itself, at sign-in: every chat
  from its newest message down to an hour before the device was last
  connected (which it writes down every few minutes, and when it signs
  out). It is the history's own questions and answers, as a round of its
  own beside the one the owner asked for; a message that is here already is
  not taken twice.
- Nothing is said while it goes; when no other device is there to ask, the
  same line as for the history says so.
- A device that was away for less asks nobody: what it missed waited for it.

Step 3g, as built:

- **Why.** Until this step any of the owner's devices gave the whole
  history to any other that asked. A linked device that came into the
  wrong hands, and was not yet logged out, could so fetch years of chats
  that were never sent to it.
- **What was written since a device was linked is its own**: it was sent
  to it, too. It is given that whenever it asks - which is all a device
  catching up needs (3f; it asks for nothing of before its own linking) -
  and is shown the chats of that, not which others there were before.
- **What was written before is given unasked in one case**: by the main
  device, to a device it linked itself within the last quarter of an hour
  (`historyAllowMs`). The owner stood at both and compared the number
  (§5), and the main device's own clock made the entry's time. That is
  kept as the owner's word: how far back the device may be given
  (`history-grant/<device>` in the record).
- **Otherwise the device that has the chats asks its owner first**: later
  than that; on a linked device, which did not do the linking; and for a
  device that did not come by being linked at all - one that became the
  main device by recovery (§11.1) is given nothing of before unasked,
  however new it is. The rule is one function, `HistoryGivingFor`
  (`DirectHistory.h`).
- **On the wire** a request says how far back its round reaches (`since`,
  now of the list of chats too), its word for what it began (`ask`) and
  that it understands a "not now" (`waits`). The answer to one that is not
  given is `{"type": "history-wait", "why": "approval"}`; the owner's
  answer follows as `"allowed"` or `"refused"`, at once when the link
  stands. A ChatCube from before this step says none of the three: it is
  told nothing, which it takes for a lost answer, and asks again - so it
  is given the history as soon as the owner allowed it, and a no holds for
  an hour.
- **The device that asks turns to the main device first**, where there is
  a way to it - also when it has a link with another device already and
  none with that one: the main device may give unasked what another would
  ask the owner about, and a question that needs no answer is not put. It
  waits for that link once, for as long as it takes to open or to fail.
- **The device that asked** says that it waits (`awaitsApproval`, and on
  which device), asks that device again every quarter of a minute, and
  meanwhile tries the owner's other devices - the main one may give it
  unasked, and one the owner allowed it on does. A no ends what it began
  (`refused`); asked for again by the owner, it asks under a new word, and
  the owner is asked again.
- **The owner's word is forgotten** when the device is logged out (§11.2)
  or leaves the list: let back in, it asks anew. A question nobody asks
  any more - the device was given the chats by another, or is gone - goes
  by itself.
- **Not asked about**: a file of a message the device already has (3e).
  It names the file by an id it can only know from the message.
- **What it does not close**: "written since it was linked" is told by a
  message's place (3a), which follows the time its sender's clock gave it.
  Where somebody's clock in a chat runs ahead, the messages of that chat
  written in the hours before a linking can count as written after it.
- **In the application**: the question on the device that has the chats
  (*Let "Laptop" copy your earlier chats?* - Enter says no), also in
  *Settings > Networks > Devices* beside the device that asks; on the
  device that asked, the line that it waits, or that it was not allowed.

**Tests**, as 1634 set the bar: a `DirectDeviceTests` suite beside
`DirectSessionTests` - two and three devices of one ID against a contact
with two, over the relay, a link and the local network; a device linked
while messages are on their way; a device removed, then tried again; the
relay naming a device the ID did not sign; a pairing with somebody in the
middle; a logout asked for without its confirmation; a main device that was
replaced and tries to sign in, or to write an entry; a spare key and a wrong
passphrase; a list that forks. Each protection taken out of the code in turn must make a test fail.
Relay tests for every row of §7, and for an ID from before devices that
starts the new ChatCube.

## 15. Decisions

Decided on 2026-12-24:

| Id | Question | Decision | Not chosen |
|---|---|---|---|
| M1 | Do all devices hold the ID's key? | **No.** Every device has its own key and the main device alone the ID's (§4.1), with the emergency logout (§11.2) and the spare key (§11.3) | Every device holds it and the relay keeps a list to log devices out from: all devices equal and less to build, but a stolen device keeps a key that cannot be changed, and shutting it out rests on the relay |
| M2 | How is a linking confirmed? | **By the kind of main device** (§5): a phone or tablet scans the QR code the new device shows; a computer - Linux, Windows, macOS - takes the pairing code, and both screens show a six-digit number to compare | One way for every device |
| M3 | Where does a new device's history come from? | **From another device, over a direct link** (§10) | An encrypted backup at the relay: works with the old device off, but the relay then keeps history |
| M4 | How many devices? | **Five linked, beside the main one** | More: every message grows with it |
| M5 | When does a silent device stop getting copies? | **After 45 days** (dormant) | Never: senders seal for devices that will not come back |
| M6 | Are contacts told when someone links a device? | **Yes, one quiet line in the chat** | No: quieter, but a device nobody expected goes unnoticed |
| M7 | Who may read a device list? | **Accepted contacts and fellow group members**; a request reaches the main device (§6.6) | Anyone who may write: requests reach every device directly, and anyone who knows an ID learns how many devices it has |
| M8 | ChatCubes from before devices | **Not supported.** ChatCube is in testing, with two users: the relay and every ChatCube are updated together (§7) | A path through the main device for older ChatCubes, in both directions |
| M9 | What confirms an emergency logout? | **A link to the confirmed e-mail address by default; an authenticator code instead, for an owner who chooses it** (§11.2) | Both together; or a device's word alone, with which any stolen device that is still signed in could log the others out |
| M10 | The spare key's passphrase | **Six random words that ChatCube makes** (§11.3) | A passphrase of the owner's own: easier to keep in mind, and easier to guess for whoever steals the device |

## 16. Not in this proposal

- **Waking a phone.** The relay has no push service, so a phone gets its
  messages when ChatCube runs. A queue per device makes that safe - nothing
  is lost - but it is not instant. Worth a proposal of its own.
- The sign-ins to Matrix, Telegram and the other networks: per device, as
  each network has its own idea of devices.
- The security code two people compare (`ChatCubeDirectPlan.md` §4) is made
  of the two IDs' keys, which devices do not change: compared once, it holds
  for every device the ID signs for.
- Signatures a quantum computer cannot forge, and a new key for an ID that
  keeps its contacts: open in `ChatCubeDirectPlan.md` §4, and not made harder
  by this.
