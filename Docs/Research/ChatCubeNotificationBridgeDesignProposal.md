# ChatCube notification bridge — messengers without an API (Design Proposal)

**Date:** 2026-12-31
**Status:** Proposal — for review; no implementation yet. Nothing below has
been tried against LINE or any other real messenger: §11 says what has to be
tested before anything is promised.
**Builds on:**
[`UltraMessageDesignProposal.md`](UltraMessageDesignProposal.md) (§9.4, the
Android listener this makes concrete),
[`ChatCubeMultiDeviceDesignProposal.md`](ChatCubeMultiDeviceDesignProposal.md)
(the owner's own devices and the channel between them),
[`UltraAndroidDesignProposal.md`](UltraAndroidDesignProposal.md) (the Android
runtime on ULTRA OS), and the UltraIM provider contract in
[`Docs/Modules/UltraIM/README.md`](../Modules/UltraIM/README.md#writing-a-provider).

---

## 1. Purpose

ChatCube reaches a network through an UltraIM provider, and a provider needs
an API: ChatCube Direct, Matrix, Telegram, Mastodon, Mattermost, Zulip,
Signal, XMPP and IRC all have one. LINE, KakaoTalk, Viber, WeChat and many
others do not, or not for a personal account. Their only client is their own
app.

The **notification bridge** brings those conversations into ChatCube without
an API and without reimplementing anyone's protocol. Their Android app keeps
running where it runs. A listener next to it reads the **notifications** the
app posts for new messages, and sends a reply back through the notification's
own **reply action**. That is the mechanism smartwatches, Android Auto,
KDE Connect and Microsoft Phone Link already use.

Two places can hold the Android app:

| Source | Where the messenger runs | When it fits |
|---|---|---|
| **The user's own phone** (first) | Their real Android phone, with ChatCube for Android installed next to the messenger | Always: the messenger stays on the phone it is registered on |
| **The UltraAndroid runtime** (second) | The Android container or VM on the ULTRA OS computer | When the messenger allows that runtime as a device of its own (§10), or the user has no Android phone |

### 1.1 What this is not

- **Not a client of LINE or any other messenger.** ChatCube never talks to
  their servers. The messenger's own app does, as it always does.
- **Not screen scraping.** An accessibility service could read the whole
  screen of the messenger and press its buttons. It is ruled out (§4, B1).
- **Not for banking or payment apps.** Their notifications are excluded by
  default (§7), and their apps mostly do not run in the UltraAndroid runtime
  anyway ([UltraAndroid §8](UltraAndroidDesignProposal.md#8-banking-and-payments)).
- **Not for iPhone.** iOS gives apps no access to other apps' notifications.
  Its Bluetooth notification service (ANCS) lets an accessory read them and
  press a positive or negative action, but not type a reply. Out of scope.

---

## 2. What the user gets, and what not

Honest limits belong in the first screen the user sees, not in a footnote.

| The user gets | The user does not get |
|---|---|
| Every message the messenger **notifies about**, in ChatCube, with sender, conversation and time | Messages the messenger does not notify about: muted chats, chats open on the phone at that moment, anything the app chose to keep quiet |
| A reply typed in ChatCube, sent by the messenger as if typed on the phone | A new conversation started from ChatCube: there is no notification to reply to |
| Group messages with each sender's name | Older history: only what arrived since the bridge was switched on, kept from then on (§6) |
| Mark as read, where the notification offers it | Edits, deletions and reactions, unless the app re-posts the notification with them |
| Pictures, where the notification carries one ChatCube may read (§11) | Voice notes, files, calls, stickers as stickers (they arrive as text such as "Sticker") |
| Their own replies, sent from ChatCube, in the conversation | What they typed in the messenger itself, unless the app shows it in its notification |

So the bridge is a **message window onto the phone's notifications**, not a
full client. For many people that is what they need on a computer: see the
message, answer it, move on.

---

## 3. The design in short

```
  The user's phone                                 The ULTRA OS computer
  ┌───────────────────────────────┐                ┌────────────────────────────────────┐
  │ LINE ──posts notification──┐  │                │                                    │
  │                            ▼  │  ChatCube      │  ChatCube (desktop)                │
  │  ChatCube for Android         │  Direct,       │   direct provider ──▶ UltraMessage │
  │   NotificationListener ───────┼─ owner-device ─┼─▶ "bridge" body      bus + journal │
  │   reply action ◀──────────────┼─ channel ◀─────┼── "bridge-reply"        │          │
  └───────────────────────────────┘  (E2E, LAN     │                         ▼          │
                                       or relay)   │   androidapps provider ◀─ messaging│
                                                   │   (ChatCube shows the   .message   │
  The UltraAndroid runtime (same computer)         │    conversations)                  │
  ┌───────────────────────────────┐                │                                    │
  │ LINE ──posts notification──┐  │  adb-forwarded │  UltraMessage adapter              │
  │  ULTRA OS Bridge (small APK)  │──local socket──┼─▶ "android-listener" ──▶ bus       │
  └───────────────────────────────┘                └────────────────────────────────────┘
```

1. **One listener, two hosts.** The same Java `NotificationListenerService`
   runs in ChatCube for Android on the phone, and in a small Java-only
   companion APK, *ULTRA OS Bridge*, in the UltraAndroid runtime.
2. **From the phone: ChatCube Direct's owner-device channel.** The phone and
   the computer are already devices of one ChatCube ID
   ([multi-device §6.5](ChatCubeMultiDeviceDesignProposal.md#65-what-the-owners-devices-tell-each-other)).
   Bridged messages travel as new sealed bodies on that channel: end-to-end
   encrypted, over the local network when both are at home and through the
   relay when not. No new pairing, no new crypto, no new server.
3. **From the runtime: an UltraMessage adapter.** `android-listener`, the
   origin UltraMessage already reserves, talks to the companion over a socket
   that `adb` forwards.
4. **Everything lands on the UltraMessage bus** as `messaging.message`. The
   broker's journal keeps it, which is the bridge's history. The desktop
   message centre shows it with no extra work.
5. **One UltraIM provider, `androidapps`,** reads the bus and gives ChatCube
   the conversations like any other network's. A reply goes back the way the
   message came.

---

## 4. Decisions proposed (for review)

**B1. Notifications only, never screen automation.** An accessibility service
could read entire chat histories and type into the messenger, but it sees
everything on the device, breaks with every update of the messenger's layout,
and is exactly the "unofficial automated access" messengers' terms are written
against. Notification access with the app's own reply action is narrower,
stable (it is a platform contract, not a layout) and what the platform
designed for wearables and cars.

**B2. The user's own phone is the first source.** It is where the messenger is
already registered, so it avoids LINE's one-smartphone-per-account rule (§10)
and every runtime question. It also works today: ChatCube for Android builds
and runs on CI's emulator, while UltraAndroid has no implementation yet.

**B3. Between devices, ChatCube Direct's owner-device channel.** Three new
sealed bodies (§5.3). They are never shown as messages and are sealed only for
the owner's own devices, exactly like `own` and `state` today. A ChatCube
Direct ID is therefore required for the phone source; that is the price of not
building a second pairing and transport.

**B4. The UltraMessage bus is the meeting point and the journal is the
history.** Both sources publish `messaging.message` with `origin`
`android-listener`. The broker runs for the whole session, so messages are kept
while ChatCube is closed, and the message centre gets them too.

**B5. One provider, `androidapps`, module `ultraim_androidapps`.** Each
conversation carries the app it comes from (LINE, Viber, ...), shown as the
conversation's network badge. One provider per app would read better in the
network list, but provider ids must be known before a module loads
([UltraIM, *Writing a provider*](../Modules/UltraIM/README.md#writing-a-provider)),
and the apps a user bridges are not. Revisit if users ask (§12).

**B6. Filtering happens on the source.** The listener forwards only apps the
user chose, default none. Within those, by default only message
notifications (`MessagingStyle`, or category `msg`). Everything else never
leaves the device it was posted on.

**B7. Replies are typed by a person.** The bridge has no bot, no auto-reply
and no reply verb for UltraScript or AI agents. One more reason to stay on the
right side of the messengers' terms (§9).

**B8. A notification action can carry text.** `system.notification.action`
gains an optional `text`, and an `actions[]` entry an optional `input: true`
(the topic becomes `@2`). The bridge needs it for replies, and the same field
later serves the freedesktop inline-reply servers and Windows toasts with a
text box.

**B9. No new UltraIM capability flag.** All 32 bits of
`UltraIMCapabilityFlags` are taken (`LeaveConversation` is `1u << 31`). The
bridge declares `TextMessages | GroupChats | ImageMessages`, and says what it
cannot do (start a conversation) through its synchronous rejections.

---

## 5. The pieces

### 5.1 The listener (Java, shared by both hosts)

`NotificationListenerService` subclass, in the framework's Android Java tree
(`UltraCanvas/OS/Android/java/org/ultraos/ultracanvas/`), as UltraMessage §9.4
planned.

**Reading.** For each posted notification of an allowed package:

| From the notification | Becomes |
|---|---|
| Package name, app label | `service` (`line`, `viber`, ... from a small table; the package name otherwise), shown with the app's icon |
| `getShortcutId()` (the conversation shortcut, Android 11+); else `android.conversationTitle`; else the notification's tag and id | `conversation.id` (prefixed with the package) |
| `android.conversationTitle`, `android.isGroupConversation` | `conversation.title`, `conversation.isGroup` |
| `android.messages`: each message's text, time and sender person | One `messaging.message` each: `text`, time, `sender {id, name}` |
| `android.messagingUser` (the device owner as the app names them) | Messages from that person become `direction: out` |
| Title and text, when there is no `MessagingStyle` | One message: title as sender (or conversation), text as text |
| A hash of package, conversation, sender, time and text | `externalId`: apps re-post the last few messages with every update, so this is what keeps them from arriving twice |

**Actions.** The listener keeps, per conversation, the latest action with
`SEMANTIC_ACTION_REPLY` and a `RemoteInput`, and the latest with
`SEMANTIC_ACTION_MARK_AS_READ`. A reply fills the `RemoteInput` result into an
intent and sends the action's `PendingIntent`, as a watch does. Whether a kept
action still works after the notification is gone depends on the app (§11).
When none is available, the reply is refused with a reason (§5.5).

**What it never does:** read notifications of apps not chosen, dismiss
notifications on the phone (the phone stays as it was), or keep anything after
forwarding it.

### 5.2 Hosts of the listener

| Host | How notification access is granted | Where the listener's output goes |
|---|---|---|
| **ChatCube for Android**, on the phone | The user, in Android's *Notification access* settings, opened by ChatCube with an explanation first. On Android 13 and later, an APK installed outside an app store must first be allowed *restricted settings* in its App info page; ChatCube's explanation says so when it applies | Native code through JNI, then sealed `bridge` bodies (§5.3) |
| **ULTRA OS Bridge** (`org.ultraos.bridge`), in the UltraAndroid runtime | The host, with `adb shell cmd notification allow_listener`, after the user agreed in ChatCube's own settings: the runtime shows no Android settings screen (UltraAndroid §1) | A local socket (§5.4) |

The companion is Java only, with no native library. So it installs on x86_64
and arm64 runtimes alike, and does not wait for the Android dependency sysroot
that ChatCube for Android needs.

### 5.3 From the phone: three new owner-device bodies

Added to the bodies of
[multi-device §6.5](ChatCubeMultiDeviceDesignProposal.md#65-what-the-owners-devices-tell-each-other),
sealed for the owner's other devices only, never shown as messages:

| Body | From → to | Says |
|---|---|---|
| `bridge` | phone → the owner's other devices | One or more bridged messages, in the fields of `messaging.message`; the source device and app |
| `bridge-reply` | a computer → the phone that bridged the conversation | `conversation.id`, the text, a request id; or a mark-as-read |
| `bridge-result` | phone → the asking device | The request id and `sent`, or why not (`no-reply-action`, `app-refused`, `not-allowed`) |

They ride the existing links: the direct link at home, the relay otherwise,
where they wait sealed in the device's queue for up to 30 days like every
other copy. A phone that is off simply delivers when it is back.

Only the main device or linked devices of the same ID receive these bodies.
Nothing new is learnt by contacts or by the relay.

### 5.4 From the runtime: socket and adapter

- The companion listens on an abstract local socket, `org.ultraos.bridge`.
  It accepts a connection only from the uid of `adbd` (shell, or root on
  images where `adbd` runs as root), checked with the socket's peer
  credentials. Other apps in the runtime cannot connect, so they cannot read
  the bridged notifications.
- The UltraMessage adapter `android-listener` (broker-side,
  `UltraCanvas/OS/Linux/UltraMessage/`) asks UltraAndroid's control transport
  for a forward to it. The forward lands on a Unix socket in the user's runtime
  directory where `adb` supports that (`localfilesystem:`), so no other user of
  the computer can connect. Otherwise it lands on a loopback port, and a
  per-start token, handed to the companion when the host grants it access,
  closes the gap. Which one the shipped `adb` offers is checked at
  implementation.
- Frames are UltraMessage's wire format (one UTF-8 JSON object per frame,
  [UltraMessage §5.2](UltraMessageDesignProposal.md#52-wire-format)):
  `hello` (versions, the allowed packages), `messages`, `removed`, `reply`,
  `mark-read`, `result`.

### 5.5 On the computer: the bus and the provider

**On the bus.** The desktop `direct` provider turns each `bridge` body into
`messaging.message` notices, `origin: android-listener`, `account` = the source
(the phone's device id, or `runtime`). The adapter does the same for the
runtime. A reply is a `system.notification.action@2` request with `text`,
routed to whoever published the conversation: the `direct` provider (which
seals a `bridge-reply`) or the adapter (which writes a `reply` frame).

**The provider `androidapps`.**

| UltraIM call | What it does |
|---|---|
| `GetLoginType` | `LinkedDevice`, a new value: the sign-in happens in another app on another device, and "signing in" here means choosing a source (§5.6). Appending an enum value changes `UltraIMTypes.h`, so the plug-in ABI goes from 28 to 29 |
| `FetchConversations` | `UltraMsg_Query` on `messaging.message`, `origin` `android-listener`, grouped by `conversation.id`, newest first |
| `FetchMessages` | The same query for one conversation, paged by time |
| `SendText` | Refused at once with `InvalidState` and the reason ("reply in LINE: no reply is possible from here now") when the conversation has no reply action known; otherwise the `@2` action request, then `MessageDelivered` with `Sent` or `Failed` and the phone's reason |
| Live updates | A subscription to `messaging.message` from `android-listener`, turned into `MessageReceive` and `ConversationUpdate` |
| `SearchMessages` | `UltraIM_SearchByFetching` over its own `FetchMessages` |

### 5.6 Switching it on

In ChatCube, *Settings > Networks > Android apps*:

1. **Choose the source.** One of this ID's devices that runs ChatCube for
   Android, or *This computer's Android runtime* when UltraAndroid is
   installed.
2. **Read what it means.** Notification access lets ChatCube read the
   notifications of the apps chosen, on that device, and nothing else leaves
   it. Replies are sent by the app as if typed there. The messengers' terms
   are the user's to accept (§9).
3. **Grant access** on the phone (ChatCube opens the page) or let ChatCube
   grant it in the runtime.
4. **Choose the apps**, from those installed on the source. Nothing is chosen
   until the user picks.

Each step can be undone in the same place: unchoosing an app stops its
forwarding at once on the source. Switching the bridge off withdraws
notification access in the runtime, and tells the user where to withdraw it on
the phone.

---

## 6. History and storage

- **What exists:** only messages received since the bridge was switched on.
  The broker's journal keeps them with UltraMessage's retention and its opt-in
  at-rest encryption ([UltraMessage §8](UltraMessageDesignProposal.md#8-journal)).
- **What does not:** the messenger's own history. It stays in the messenger.
  There is no backfill, and none is attempted.
- **On the phone:** nothing is kept. The listener forwards and forgets.
- **Deleting** a bridged conversation in ChatCube deletes the journal's
  copies. The messenger is not touched.

---

## 7. Privacy

Notification access is one of the most powerful grants on Android: it sees
every notification, including two-factor codes, bank alerts and other
messengers. The design narrows it as far as it goes:

- **Allow-list per app, default empty, enforced on the source** (B6). No
  notification of an app not chosen is ever serialised.
- **Message notifications only**, by default, even for chosen apps.
- **Banking, payment, authenticator and password-manager apps cannot be
  chosen** without an explicit second confirmation. Android 15 and later
  already hide one-time codes from notification listeners that are not
  trusted system components, which is the behaviour wanted here.
- **End-to-end between the owner's devices** (B3), or local on the computer.
  The relay sees sealed copies, sizes and times, as for any ChatCube message.
- **A messenger's own end-to-end encryption ends at its app.** The
  notification is already plaintext on the phone. The bridge moves it, sealed
  again, only to the owner's own devices. The user is told this in step 2 of
  §5.6.

---

## 8. Relationship to other modules

| Module | What the bridge uses or adds |
|---|---|
| UltraMessage | Uses the broker, journal, `messaging.message` and the reserved origin `android-listener`; adds `system.notification.action@2` (B8) and the `android-listener` adapter for the runtime. Makes its §9.4 concrete |
| ChatCube Direct | Adds three owner-device bodies (§5.3). No relay change: the relay forwards sealed bodies it cannot read |
| UltraIM | Adds the provider `androidapps` and `UltraIMLoginType::LinkedDevice` (ABI 29) |
| UltraAndroid | Uses `InstallApk`, the `adb` control transport and a forward to the companion. Its open question on notifications ([§9](UltraAndroidDesignProposal.md#9-open-questions)) gets this answer for messengers |
| Framework, Android | The shared listener class in `UltraCanvas/OS/Android/java/` |

---

## 9. Terms of service and risk

Messengers' terms commonly forbid unofficial clients and automated access in
broad words, and they can ban accounts that break them. The bridge is
designed to stay far from what those clauses aim at:

- ChatCube never contacts the messenger's servers, never uses its protocol,
  and never holds its credentials. The messenger's own app does all of that.
- What the bridge reads is the notification the app chose to post; what it
  does is press the app's own reply button with text a person typed. That is
  the use the platform designed reply actions for.
- No automation (B7): no bots, no scheduled or scripted sending.

That lowers the risk; it does not remove it. A messenger may still decide it
dislikes the pattern. So the bridge is **opt-in, per app, and called
experimental** until each app has been used for a while (§11), and the user is
told the terms are theirs to accept.

---

## 10. The runtime source and the one-phone rule

LINE allows an account on **one smartphone at a time**: signing in on another
moves the account there and logs the first out. Other messengers have similar
rules. Computers and some tablets are allowed as secondary devices, on rules
of each messenger's own.

So the runtime source is useful only when one of these holds:

- the messenger accepts the runtime as a **secondary** device (for LINE, this
  depends on whether it counts as a tablet; untested);
- the user has **no Android phone** and makes the runtime their only "phone"
  for that messenger (registration needs a number that receives the SMS);
- the messenger has no such rule.

Otherwise the phone source is the answer, which is why it comes first (B2).

---

## 11. Testing, and what must be tried before promising anything

**In CI, without any real messenger.** A small in-tree test app posts
`MessagingStyle` notifications with reply and mark-as-read actions, records
what its actions receive, and lets a test check the round trip:

- on the `emulator-chatcube` job (`.github/workflows/android-build.yml`): the
  test app and ChatCube for Android on the emulator, a desktop ChatCube test
  peer as the owner's other device, a relay started on the runner (as the job
  already does). The test checks the message arrives once, with sender and
  conversation, and that a reply lands in the test app;
- the listener's extraction (§5.1) as unit tests over recorded notification
  extras, including re-posted messages that must not arrive twice.

**By hand, per messenger, before it is listed as working.** Each row is filled
from a real phone, not assumed:

| Check | LINE | Viber | KakaoTalk | WeChat |
|---|---|---|---|---|
| `MessagingStyle` with per-message sender and time | ? | ? | ? | ? |
| Stable conversation id (`getShortcutId`) | ? | ? | ? | ? |
| Reply action works while the notification is shown | ? | ? | ? | ? |
| A kept reply action still works after the notification is gone | ? | ? | ? | ? |
| Mark-as-read action offered, and it clears the phone's badge | ? | ? | ? | ? |
| Pictures readable from the notification | ? | ? | ? | ? |
| Own messages sent in the app appear in the notification | ? | ? | ? | ? |
| Runs and stays signed in as a secondary device in the runtime | ? | ? | ? | ? |

---

## 12. Phasing

**Phase 1: the phone, text only.**
- The listener (§5.1) in ChatCube for Android; the three owner-device bodies;
  the desktop `direct` provider publishing to the bus; the `androidapps`
  provider; `system.notification.action@2`; *Settings > Networks > Android
  apps*.
- The CI round trip of §11 with the test app.
- Shipped as experimental, with the §11 table filled for LINE at least.

**Phase 2: the runtime.**
- *ULTRA OS Bridge* (Java only), the `android-listener` adapter, the socket and
  the grant through `adb`.
- Depends on UltraAndroid's Stage 2 (a running runtime and `InstallApk`).

**Phase 3: richer messages.**
- Pictures where readable, read state both ways, the message centre's reply
  box using the same `@2` action, and per-app networks in ChatCube if B5 is
  revisited.

---

## 13. Open questions

- **One network or one per app** in ChatCube's network list (B5).
- **Kept reply actions.** How long a messenger's reply `PendingIntent` stays
  valid after its notification goes, per app; decides whether ChatCube can
  answer an older conversation.
- **Read state back to the phone.** Use mark-as-read when the user reads in
  ChatCube, or leave the phone alone. The first is tidier and may surprise
  people who read on the phone later.
- **Images.** Whether a listener may open the content URI a `MessagingStyle`
  message carries varies by app and Android version; measure before designing
  more.
- **Battery and data on the phone.** Send each message at once, or batch a few
  seconds. Measure on a real phone.
- **The same messenger on two sources** (the phone and the runtime): refuse,
  or merge by `externalId`.
