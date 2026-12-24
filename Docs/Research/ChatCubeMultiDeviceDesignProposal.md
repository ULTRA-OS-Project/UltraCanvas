# ChatCube Direct on several devices — Design Proposal

**Date:** 2026-12-24
**Status:** Proposal, for review. Nothing here is implemented.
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
- a lost device can be shut out, and reads nothing written after that.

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
 (has the ID     "Phone"              "Laptop"
  key)           own device key       own device key
     │               │                    │
     └── a session with each device of every contact, and with each other ──┘
```

1. **A main device and linked devices.** The main device is the one that has
   the ID's key - today's ChatCube, unchanged. Every further device makes a
   key of its own and never gets the ID's key.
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

## 4. Devices and keys

### 4.1 The main device and linked devices

- The **main device** holds the ID's key and uses it as it does today: it
  signs in with it, signs its prekeys with it, and its sessions begin from it.
  An older ChatCube that knows nothing of devices sees exactly this device,
  and nothing changes for it. Its device id is the word `main`.
- A **linked device** makes an Ed25519 key pair of its own (the X25519 form
  of the same key for sessions, as the ID's key has). Its device id is the
  first 16 hexadecimal digits of the SHA-256 of its public key. It signs in,
  publishes prekeys and begins sessions with *that* key.
- Only the main device adds and removes devices. A linked device does
  everything else by itself.

Why not give every device the ID's key (which is what copying the folder
does)? Because a key cannot be taken back. A linked device that is stolen
holds a key the ID has disowned - it can neither put itself back on the list
nor sign as the owner. That is what makes removing a device mean something.
The price is that devices are not equal; *Moving the main device* (§11) and
account recovery cover the day the main device is gone.

### 4.2 The device list

A log, each entry chained to the one before, as `DirectRoster.h` does it:

```
"chatcube-device-v1\n" user \n seq \n prev \n action \n device \n key \n at \n note
```

| Action | Signed by | Meaning |
|---|---|---|
| `main` | the ID's key | which installation is the main device (`note`: a random number made when ChatCube first holds the key there). The first entry of every list. |
| `add` | the ID's key | `device` with public key `key` belongs to this ID. Carries a `cert` too: the ID's signature over `"chatcube-device-cert-v1\n" user \n key`, which the device shows where no list is in reach (§8). |
| `remove` | the ID's key | the device is out (`note`: `erase` asks it to delete its history). |
| `leave` | the device itself | a device signs itself out. |

Someone with no list has one device, the main one - everybody today. The
list begins when the first device is linked.

The relay checks every entry by the same rules as the clients, in the manner
of `chatcube_relay/roster.py`, and takes one only from a signed-in device of
that ID. So nobody adds a device with a signature alone, or with a sign-in
alone.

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
  linked a new device* / *Anna removed a device*. It cannot be forged by the
  relay; the line is there so that a device nobody expected is noticed.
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
  main device's bundle stays what it is today.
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

Left out, each means `main` - what an envelope of today says.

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
| `POST /v1/login/challenge`, `POST /v1/login` | take a `device`. A linked device signs `"chatcube-login-v2\n" nonce \n device` with its own key; the relay lets in a device the list names and has not removed. `devices: true` from both sides says each knows devices. A session belongs to one device. |
| `POST /v1/link`, `GET` / `POST /v1/link/{id}` | a pairing (§5): opened without a session, joined by a signed-in main device, carries the two sides' frames, gone after ten minutes or one use |
| `GET /v1/users/{id}/devices?since=<seq>` | `{seq, head, entries, dormant}` - the signed list, to accepted contacts and fellow group members |
| `POST /v1/devices` | `{entry}` - `add`, `remove`, `main`, `leave`; checked as a group's log entry is. 409 `conflict` when the list has moved on |
| `GET /v1/devices` | the owner's own: each device with its name, when it was added and when it was last online |
| `PUT /v1/prekeys`, `POST /v1/prekeys/query` | per device. A caller that knows devices gets `{<user>: {<device>: bundle}}`; any other gets the main device's, as now |
| `POST /v1/messages` | each copy names `device` (left out: `main`). The answer carries each recipient's list number (§6.4) |
| `GET /v1/messages`, `POST /v1/messages/ack` | the calling device's queue alone |
| WebSocket | `message.new` to the device the copy is for; `signal` with `device` and `to_device`; `presence` names the devices that are online; `devices.update {user_id, seq}` to contacts, fellow members and the owner's other devices; `typing` not to the writer's own devices |

**Database** (one more migration): `devices` (user, device, key, name, added,
removed, last online), `device_log`, the list's number and head on `users`
and whether the user's ChatCube knows devices; `messages`, `prekeys` and
`sessions` get a `device` column (`UNIQUE (recipient, device, message_id)`).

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
  of `DirectLan` proves the device's key, and a linked device shows its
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
*Do this on your main device*.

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

## 11. Removing a device, losing one, moving the main device

**Removing** (*Settings > Devices > Remove*, on the main device):

1. the main device writes `remove`;
2. the relay deletes that device's queue, prekeys and sign-ins and closes its
   connections;
3. everybody's ChatCube forgets its sessions with that device and seals
   nothing for it any more - on the list's word, not the relay's;
4. the device, at its next sign-in, is told it was removed, signs out, and
   deletes its history when the entry says `erase`. A thief's ChatCube will
   not do the last part: what was on the device stays readable to whoever has
   the device. Nothing written afterwards is.

A device removes **itself** with *Sign out of this device* (`leave`).

**A lost linked device**: remove it. It has no key that signs for the ID.

**A lost main device** is what losing the computer is today: the ID's key
was on it. If recovery is on, or a copy of the data folder exists, the key
comes back on another computer, which writes a new `main` entry; the relay
then lets in only that installation, and the old one is told it was replaced
(a restored old copy is offered *Link this device instead*). Whoever holds
the lost computer still holds the key - unless a password protects it - and
the advice stays: with a thief in mind, make a new ID. Until the key is
back, linked devices go on chatting, but no device can be added or removed.
So when the first device is linked, ChatCube asks the owner to do one of
three things: turn recovery on, set a password on the main device, or keep a
backup of the data folder.

**Moving the main device** (later phase): the main device hands the ID's key
to a linked device over their session, the new one writes `main`, the old
one becomes a linked device with a key of its own or signs out.

**Copying the data folder** stays what it is: a backup, or a move of the
main device. Two running copies of one installation were never supported
and stop working with sessions; the relay notices two connections of one
device and ChatCube says *This ChatCube is open on another computer - link
that one as a device*.

## 12. What the owner sees

- **Sign-in card**: *Link this device to my ChatCube ID*, beside *Recover my
  ChatCube ID*.
- **Settings > Devices**: this device and the others - name, *main* or
  *linked*, added when, last online, *dormant*. *Link a device*, *Rename*,
  *Remove* (main device); *Sign out of this device* (linked device).
- **In a chat**: the one-line notices of §4.3; a clock on a message that
  waits for the main device (§6.6).
- **Edit profile > Getting this ID back** says what it means once devices
  exist: the key comes back as the *main* device.

All of it built from UltraCanvas elements, every text through `Tr`.

## 13. What holds, and what does not

| If | Then |
|---|---|
| the relay adds a device of its own | no ChatCube seals for it: the ID did not sign it |
| the relay hides a new device | that device gets nothing until it stops - a delay, nothing read |
| the relay hides a removal | every message of the owner's says how far the list is; a contact who hears from the owner learns of it |
| somebody sits in the middle of a linking | the number on the two screens differs, or the QR code's hash does not fit |
| a linked device is stolen | removed, it reads nothing new, cannot return, cannot sign as the owner; it keeps the history it had |
| the main device is stolen | as today: the ID's key is gone with it. A password on the key vault is the protection |
| a device's record is copied | forward secrecy is per device: the copy opens what that device had stored; a session somebody looked into closes again behind them, as 1634 has it, and removing the device ends it for good |

**New costs, said plainly.** The relay learns how many devices an ID has and
when each is online. Contacts learn the number, and when a device comes or
goes. A message costs one small sealed copy per device instead of per
person. And until everybody's ChatCube knows devices, some messages wait for
the main device (§6.6).

## 14. Phases

Each ends in something a person can use.

| | Delivers | Mainly in |
|---|---|---|
| 0 | Pull request 1634 merged; relay 1.9 live | - |
| 1 | **A second device that chats.** Device keys and the signed list; linking by QR code and number; a session, prekeys and a queue per device; copies to all devices, the owner's own included; older ChatCubes through the main device; removing a device; *Settings > Devices*. Linked devices use the relay's queue only; no calls on them yet. | relay (`app.py`, `store.py`, `migrations.py`, a `devices.py` beside `roster.py`); `DirectDevices.*` (new), `DirectSessions`, `DirectStore`, `DirectProvider`; the sign-in card and settings |
| 2 | **The same ChatCube everywhere.** Read state, deletions and calls told between devices; direct links and the local network per device; calls ring everywhere; groups made and changed from any device. | `DirectLinks`, `DirectLan`, `DirectCalls`, `DirectRoster`, `roster.py` |
| 3 | **The history comes along.** Copy at linking, files on demand, catching up after a long absence. | `DirectHistory.*` (new), `DirectStore` |
| 4 | **Housekeeping.** Moving the main device; dormant devices; fewer bytes for big groups and files (the body sealed once, only its key per device). | relay and provider |

**Tests**, as 1634 set the bar: a `DirectDeviceTests` suite beside
`DirectSessionTests` - two and three devices of one ID against a contact
with two, over the relay, a link and the local network; a device linked
while messages are on their way; a device removed, then tried again; the
relay naming a device the ID did not sign; a pairing with somebody in the
middle. Each protection taken out of the code in turn must make a test fail.
Relay tests for every row of §7, run against a relay 1.9 and an older
ChatCube too.

## 15. Decisions proposed (for review)

| Id | Question | Proposed | The other way |
|---|---|---|---|
| M1 | Do all devices hold the ID's key? | **No**: one main device has it, linked devices have their own (§4.1) | Every device holds it: all devices equal and less to build, but a stolen device can never really be shut out |
| M2 | How is a linking confirmed? | **QR code, or a six-digit number compared on both screens** | QR code only: one path less, but no way for two computers without a camera |
| M3 | Where does a new device's history come from? | **From another device, over a direct link** (§10) | An encrypted backup at the relay: works with the old device off, but the relay then keeps history |
| M4 | How many devices? | **Five linked, beside the main one** | More: every message grows with it |
| M5 | When does a silent device stop getting copies? | **After 45 days** (dormant) | Never: senders seal for devices that will not come back |
| M6 | Are contacts told when someone links a device? | **Yes, one quiet line in the chat** | No: quieter, but a device nobody expected goes unnoticed |
| M7 | Who may read a device list? | **Accepted contacts and fellow group members**; a request reaches the main device (§6.6) | Anyone who may write: requests reach every device directly, and anyone who knows an ID learns how many devices it has |
| M8 | Older ChatCubes | **Through the main device**, in both directions (§6.6) | Not at all from a linked device: less to build, but at first nearly every contact is "older" |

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
