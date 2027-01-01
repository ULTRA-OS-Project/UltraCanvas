# The ChatCube relay

The server side of **ChatCube Direct**, the ULTRA OS native messenger. A
small [FastAPI](https://fastapi.tiangolo.com/) service - its data in a file
(SQLite) or on a PostgreSQL server - that does what two peers cannot do for
themselves over the internet:

- **accounts** without passwords: an Ed25519 key pair made on the device is
  the identity; login is challenge–response;
- **contacts** and **presence**, contact requests and blocks: who is no
  contact yet can ask, and little more;
- **signalling** for peer-to-peer links and calls (SDP offers and answers,
  ICE candidates) over a WebSocket;
- the **offline queue**: a 1:1 message for someone who is offline waits here
  until their device fetches and acknowledges it;
- **groups**: the member list its members sign, and fan-out of group
  messages;
- the **devices of an ID**: the list of them the ID signs;
- short-lived **TURN credentials** for coturn;
- the **Telegram application's keys** (API ID and hash from my.telegram.org)
  for ChatCube's Telegram account, so they are set here once and never built
  into the application or typed by the user;
- the owner's **e-mail address and phone number** - the address confirmed
  by a link it e-mails there, the number by a code it texts - and, for a
  user who turns it on, **account recovery**: a copy of their key, given
  back to a new computer once the owner approves it through a link e-mailed
  to the confirmed address (see *Account recovery*; the one thing here that
  it *can* read).

It **cannot read a message.** Every message is end-to-end encrypted by the
clients (X25519 + XChaCha20-Poly1305, `Docs/Research/ChatCubeDirectPlan.md`
§4); the relay stores and forwards the envelope as an opaque string, and
signalling payloads are signed by the sending device's key - which the ID's
signed list names - so the relay cannot insert itself into a call or a link
(it hands a signal to every device of the person it is for; the payload
names the one that is to take it). When both people are online, 1:1 messages
do not pass through it at all — they travel on a WebRTC data channel between
the two devices. On a local network ChatCube works without it.

TURN is a different thing (coturn, `deploy/turnserver.conf`): it only
forwards encrypted packets when no direct path between two devices exists,
stores nothing and knows no users. Calls between two different networks
(two homes, a phone on mobile data) mostly need it: without
`CHATCUBE_RELAY_TURN_URLS` and `CHATCUBE_RELAY_TURN_SECRET` they ring, are
answered, and never connect. `curl -s https://relay.example.org/healthz`
says whether the relay hands them out (`"calls":{"stun":true,"turn":true}`),
and the relay warns at start when it has no TURN server.

What the relay stores about people, why and for how long is in section 4 of the
[privacy declaration](../../Docs/Legal/Privacy/ChatCube.md), and its limits are in
section 4.3 of the [terms of service](../../Docs/Legal/Terms/ChatCube.md) (both are
drafts, with a German version beside them): a change here changes them too.

## Identity

- `user_id` = lowercase hex of the first 16 bytes of SHA-256 of the 32-byte
  Ed25519 public key. The relay derives it; nobody chooses it.
- Register: sign `"chatcube-register-v1\n" + <public_key base64> + "\n" + <display name>`.
- Login: `POST /v1/login/challenge` → `nonce`; a **device** signs
  `"chatcube-login-v2\n" + <nonce> + "\n" + <device id>` with its own key;
  `POST /v1/login` → `token`. The relay lets in a device that is on the ID's
  list (see *The devices of an ID*); the ID's key registers the ID and signs
  that list, and opens no session (1.11.0). A nonce is good for one attempt
  and two minutes. Tokens live 30 days, belong to one device, and are stored
  as their SHA-256 only.

## API

Requests and answers are JSON. Errors are
`{"error": "...", "error_description": "..."}` with a 4xx status.
Authenticated calls carry `Authorization: Bearer <token>` (the WebSocket
too, in its upgrade request).

| | |
|---|---|
| `POST /v1/register` | `{public_key, display_name, signature}` → `{user_id}` (idempotent for the same key). A **new** ID may cost a puzzle (1.19.0, *UltraShield*): 428 `puzzle_required` with `puzzle: {challenge, bits, algorithm, expires_in}`, and the same request again with `puzzle: {challenge, nonce}` makes the ID; 429 `too_many_ids` past sixty new IDs for one network in an hour |
| `POST /v1/login/challenge` | `{user_id}` → `{nonce, expires_in}` |
| `POST /v1/login` | `{user_id, device, nonce, signature, requests?}` → `{token, expires_at, user_id, device, display_name, requests, devices, device_entries, own_signals, keeps_seconds, terms, delete_id, reports, waits_for_email}` — the device's signature, by its own key (1.11.0); `device_entries`: a group's entry may be signed by a device (1.14.0); `own_signals`: signalling between the ID's own devices is passed on (1.15.0); `keeps_seconds`: how long a message waits here for a device that is away (30 days; 1.15.0) - a device that was away for longer asks the ID's other devices for what it missed. 403 `unknown_device` for one that is not on the ID's list; 403 `device_removed`, with `devices` - the ID's list - for one that was on it and proved its key, and 403 `logged_out` for one its owner had logged out (1.13.0; see *A device that is out*); 426 `upgrade_required` for a ChatCube from before devices, which names none. `requests: true` from both sides (1.8.0): the client asks its owner before someone new is a contact, and the relay knows contact requests, blocks and signed groups. `devices: true`: the relay keeps device lists (1.10.0) |
| `POST /v1/logout` | ends this session |
| `PUT /v1/terms` | `{version}` ("1.0") → `{terms}` — which version of the terms of service the owner accepted; the sign-in's answer carries it as `terms` ("" for none) to the ID's other devices. An older version than the one kept changes nothing (1.18.0) |
| `POST /v1/account/delete` | `{nonce, signature, code?}` from the ID's **main** device → `{status: "deleted", user_id}` — the ID and all that is kept of it, for good (1.18.0; see *Deleting an ID*). 403 `not_main`, `invalid_signature`, `code_required`, `wrong_code`; 401 `invalid_challenge` |
| `GET` / `POST /delete-id` | the same from a browser, for an owner without the app: a page that takes the ID's e-mail address, and the page its link opens (1.18.0) |
| `POST /v1/reports` | `{user_id?, group_id?, reason, note?, messages?}` → 201 `{report_id}` — somebody, or a group, reported to the operator (1.18.0; see *Reports, and what the operator does about them*). 400 `unknown_reason`, `note_required`, `invalid_request`; 404 `unknown_user`, `unknown_group`; 429 `too_many_reports` |
| `PUT /v1/profile` | `{display_name?, email?, phone?, share_last_seen?}` → the caller's profile. Each left out stays; `""` removes the e-mail or the phone. The e-mail address and the phone number (`+` and the digits) are kept to recover the account with, for the owner alone: no other answer carries them. A changed one is no longer confirmed: the address gets a confirmation link, the number a code (`sent` says which). The answer waits, 20 seconds at most, until the mail server and the SMS gateway have taken them (1.16.0); what could not be sent is not in `sent`, and `email_link_failed` or `phone_code_failed` is true - the profile is saved all the same. ChatCube sends them right after an ID is made, so a new user gets the link at registration. Since 1.19.0 a number gets its code only when the ID has a paid plan (`paid_plan`): without one it is saved, not in `sent`, and not confirmed - see *Phone numbers and what an SMS costs*; 429 `too_many_codes` past three codes a day to one number or ten in thirty days for one paid account, 503 `sms_paused` when the relay's SMS of the day are used up |
| `GET /v1/profile` | `{user_id, public_key, display_name, email, phone, email_verified, phone_verified, waits_for_email, emergency_logout_available, emergency_logout, authenticator_available, recovery_available, phone_codes_available, email_link_failed, phone_code_failed, recovery_enabled, share_last_seen, paid_plan, paid_until, phone_recovery_available, recovery_waiting, sent}` — the caller's own. `email_link_failed`, `phone_code_failed`: the last link for the address, the last code for the number, there now could not be sent (1.16.0). `phone_codes_available`: the relay can text a code *and* tell a paid plan. `paid_plan`, `paid_until` (seconds, 0 for none): the plan the relay knows for this ID, from the last pass; `phone_recovery_available`: the relay texts recovery links; `recovery_waiting`: `{confirmed_at, release_at}` while a recovery by the phone was confirmed and is not yet handed over, else `null` (1.19.0) |
| `GET /confirm-email?token=` | the page the confirmation link opens: the address confirmed (`email_verified`), or 410 when the link expired (a day), was used, was replaced by a newer one, or the address changed since |
| `POST /v1/profile/verify` | `{channel: "phone", code}` → the profile, the number confirmed. 400 `invalid_code`; 400 `use_the_link` for `"email"` |
| `POST /v1/profile/verify/resend` | `{channel: "email" \| "phone"}` → a new link (the one before stops working) or code. 503 `not_sent` when the e-mail or the SMS could not be sent (1.16.0), 503 `not_configured` when the relay has no way to send one; 429 past five an hour; for the phone 402 `plan_required` without a paid plan, and the limits of `PUT /v1/profile` (1.19.0) |
| `PUT /v1/profile/plan` | `{plan_pass}` — the pass the store's portal signed for this ID (*Phone numbers and what an SMS costs*) → the profile, with `paid_plan: true`. 403 `not_a_pass` (not the portal's, not for this relay, run out), 403 `other_id`, 402 `plan_required` for a plan that has ended, 503 `not_configured` on a relay that knows no portal. The account stands for this ID alone from then on: the ID it stood for before loses its phone number (1.19.0) |
| `PUT /v1/recovery/escrow` | `{secret_key}` — the caller's own 64-byte Ed25519 key, base64: recovery on (the address confirmed: else 409 `not_verified`; another key: 400 `wrong_key`) |
| `DELETE /v1/recovery/escrow` | recovery off: the copy is deleted |
| `POST /v1/recovery/start` | `{address}` (the ID's e-mail address, any capitals), no session → `{recovery_id, poll_token, expires_in}`, the same for an address nobody has; a recovery link to the address when an ID with recovery on has it (one that confirmed it before one that did not, 1.20.0). 429 past five an hour per address and per client. With `{user_id, nonce, signature}` as well - from a computer that has the ID's key, the signature by that key over `chatcube-recover-v1\n<nonce>\n<address>`, the nonce from `POST /v1/login/challenge` (1.17.0) - see *With the ID's key*: the answer has `by_key: true` and the link was sent, or says why not: 401 `invalid_challenge` / `invalid_signature`, 403 `other_address`, 409 `not_verified` / `devices_in_use`, 429 past five an hour per ID, 503 `not_configured`, 503 `not_sent` when the e-mail could not be sent. With a phone number as `address` (`+` and the digits, 1.19.0) the link goes by SMS to the ID that has the number confirmed and recovery on: the answer adds `by_phone: true` and `wait`, the seconds between the link's confirmation and the ID being handed over; 429 past two a day and five in thirty days per number, 503 `sms_paused`, 503 `not_configured` on a relay that texts nothing - see *By the phone number* |
| `GET /recover?token=` | the page the recovery link opens: who asked and when, and a button (a form `POST`) to approve - opening the link alone approves nothing. 410 when it expired (30 minutes) or was used |
| `POST /recover` | form `token=` → the recovery approved, the link spent; the page says to go back to the computer that asked. `code=` as well where the page asks for the authenticator's code (*With the ID's key*): a wrong one is 403, and the link still works. 403 when the browser says the form came from another site (`Origin` not the relay's own, `null`, or `Sec-Fetch-Site` not `same-origin`) |
| `POST /v1/recovery/poll` | `{recovery_id, poll_token}`, no session → 202 `{status: "pending", expires_in}` until approved; then once `{user_id, secret_key, display_name, email, phone, main_token, devices}` and the owner is e-mailed a notice; 410 `expired` (or a wrong poll token). `devices` is the ID's device list and `main_token` what lets the computer that has the key now write itself there as the main device (`POST /v1/devices`), once, within 30 minutes (1.11.0). A recovery with the ID's key answers `by_key: true` and no `secret_key` (1.17.0). A recovery by the phone answers 202 `{status: "waiting", release_in, expires_in}` between the confirmation and the hand-over, and 410 `stopped` once its owner stopped it (1.19.0) |
| `DELETE /v1/recovery/waiting` | Stops every recovery by the phone under way for the caller's ID, confirmed or not → the profile (`recovery_waiting: null`). Any device of the ID may (1.19.0) |
| `GET /v1/users/{id}` | `{user_id, public_key, display_name}` — contact discovery by id |
| `GET /v1/devices?since=<seq>` | the caller's own device list (1.10.0; see *The devices of an ID*): `{user_id, public_key, seq, head, main, entries, skip, devices}` — where the list stands, and its entries after number `since`. `devices` is for the owner alone (1.12.0): `[{device, name, main, added_at, last_seen, online, logged_out_at, logged_out_by}]`, the main device first, and with it `logout_available` and `logout_address` (1.13.0; see *Logging a device out*), `logout_by` (`email` or `code`) and `logout_code_available` (1.14.0). `skip` names the devices nobody seals for just now: the ones their owner had logged out |
| `PUT /v1/devices/{device}` | `{name}` (up to 40 characters) — what the owner calls a device ("Phone"). A device names itself; the main device names any. Answers as `GET /v1/devices`; 403 `forbidden` from a linked device for another, 404 `unknown_device`. Nobody but the owner is shown a name (1.12.0) |
| `POST /v1/devices/{device}/logout` | from any **other** device of the ID → 202 `{status: "pending", expires_in}`: a link is e-mailed to the ID's confirmed address, and the device is logged out when its page is confirmed (1.13.0; see *Logging a device out*). 400 `invalid_request` about the calling device itself, 404 `unknown_device`, 503 `not_configured` without a confirmed address or a relay that sends e-mail, 503 `not_sent` when the mail server did not take the e-mail (1.16.1; see below), 429 `too_many_links` after 5 an hour from one device. For an ID with an authenticator registered (1.14.0): `{code}` → 200 `{status: "done"}`, logged out at once; 403 `code_required` without it, 403 `wrong_code`, 429 `too_many_tries` after 5 an hour from one device |
| `DELETE /v1/devices/{device}/logout` | from the ID's **main** device: the device is let back in. Answers as `GET /v1/devices`; 403 `not_main`, 404 `unknown_device` when it is not logged out |
| `POST /v1/devices/back-in` | `{user_id, device, nonce, signature}`, no session - what a sign-in sends - from a **main** device that was logged out → 202: a link is e-mailed, and its page lets the device back in. 409 `conflict` when it is not logged out, 403 `not_main` from a linked device (its main device lets it back in), 401 `invalid_signature`, both 503 and 429 as above. With an authenticator registered: also `code` → 200 `{status: "done"}`, let back in at once; 403 `code_required`, 403 `wrong_code` |
| `PUT /v1/profile/authenticator` | `{secret, code}` from the ID's **main** device (1.14.0): an authenticator whose code confirms a logout from now on, in place of the e-mailed link - `secret` its key (Base32, 80 bits or more), `code` the first code it shows. Answers as `GET /v1/devices`; 403 `not_main`, 403 `wrong_code`, 400 `invalid_request`, 503 `not_configured` on a relay with no recovery key |
| `DELETE /v1/profile/authenticator` | from the main device: the e-mailed link again. 403 `not_main`, 404 `not_found` |
| `GET` / `POST /logout-device`, `/let-device-in` | the pages those links open (a page with a button, as recovery's: opening a link does nothing, the button's `POST` does it, once; 410 for a link that expired or was used, 403 for a form from another site) |
| `POST /v1/link` | no session → `{link_id, code, token, expires_in}` — a pairing for linking a device (1.12.0; see *Linking a device*): the id a QR code carries, the eight-character code a person types, and the token that proves the new device to the relay. 429 `too_many_links` past `CHATCUBE_RELAY_LINK_STARTS_PER_CLIENT` an hour from one network address |
| `POST /v1/link/join` | `{code}` or `{link_id}`, from an ID's **main** device → `{link_id, expires_in}`. 404 `unknown_link` (no such pairing, or it has ended), 403 `not_main` from a linked device, 409 `conflict` when another device joined it already, 429 `too_many_links` after 30 tries an hour (a code is short) |
| `POST /v1/link/{id}` | `{token?, frame?, after}` — one call both ways: `frame` is left for the other side, and `{frames, next, joined, expires_in}` answers what the other side left after number `after`. The new device gives its `token`; the main device is signed in. 401 from anybody else, 404 once the pairing has ended, 400 `too_many_frames` past 16 from one side |
| `POST /v1/link/{id}/close` | `{token?}` — one of the two ends the pairing |
| `POST /v1/devices` | `{entry}` — an entry of the caller's device list: `main`, `add`, `remove`, `leave`. Answers the list as `GET` does, with that entry. 400 `invalid_entry` when it does not hold, 403 `forbidden` when its signer may not do that, 409 `conflict` when the list has moved on (read it, sign again), 400 `too_many_devices` past `CHATCUBE_RELAY_MAX_DEVICES` (1.10.0). With nobody signed in, `{user_id, entry}` is taken for a list's **first** entry, and `{user_id, entry, main_token}` for a new main device after a recovery - the two entries no device could sign in without (1.11.0); anything else is 401 |
| `GET /v1/users/{id}/devices?since=<seq>` | somebody's device list, as above, for whom they let in and for fellow members of a group. Anyone else: `{user_id, public_key, main: {device, key, cert}}` — the main device alone, `null` for an ID without a list (1.10.0) |
| `PUT /v1/prekeys` | `{prekeys: {id, created, x, k, sig}}` — the keys others begin a session with the calling **device** with (1.9.0; per device since 1.11.0; see *Keys for new sessions*): an X25519 and an ML-KEM-768 public key, base64, signed with the device's own key over `"chatcube-prekey-v1\n" key_id "\n" id "\n" created "\n" x "\n" k`, where `key_id` is the hash of the signing key as a user id is of an ID's. 400 `invalid_signature` when they are not |
| `POST /v1/prekeys/query` | `{ids}` (1 to 100) → `{prekeys: {<user id>: {<device id>: {id, created, x, k, sig}}}}` — of each device on their list that left any; of someone who has not let the caller in, the main device's alone (1.11.0) |
| `GET /v1/contacts` | `{contacts: [{user_id, public_key, display_name, accepted, accepted_you, presence, last_seen?}]}` — `last_seen` in Unix seconds, of one who accepted you, is offline and shares it (1.7.0; see *When someone was last online*). `accepted: false`: they ask, you have not answered; `accepted_you: false`: you ask, and `presence` is `unknown` until they answer (1.8.0) |
| `PUT` / `DELETE /v1/contacts/{id}` | add someone, or accept their request / remove; an add puts you in their list too, when you were not, and tells them (`contact.added`, 1.4.0) - as a request, when their client knows requests |
| `GET /v1/blocks`, `PUT` / `DELETE /v1/blocks/{id}` | the people you blocked: `{blocked: [{user_id, public_key, display_name}]}`, block, unblock (1.8.0). Nothing they send is kept, no frame of theirs is passed on, and they are not told |
| `POST /v1/groups` | `{title, members}` or, with a signed member list (1.8.0), `{title, group_id, entry}` → `{group_id, conversation: "group:<id>", title, owner, members, public, description, revision, log_seq}` — every answer and push that carries a group has this shape; an answer has the `log` too |
| `GET /v1/groups`, `GET /v1/groups/{id}` | the caller's groups |
| `PATCH /v1/groups/{id}` | `{title?, description?}` — what is given changes: any member of a private group (1.3.0; the description 1.5.0, up to 500 characters), the owner alone of a public one |
| `GET /v1/groups/{id}/log?since=<seq>` | `{group, entries}` — the group's signed member list, from that entry on; of a public group for anyone who wants to join (1.8.0) |
| `POST /v1/groups/{id}/log` | `{entry}` — a change of members, signed by whoever makes it: `add`, `remove`, `join`, `leave`, `public`, `private`, and `adopt` for a group from before 1.8.0. 400 `invalid_entry` when it does not hold, 403 `forbidden` when its signer may not do that, 409 `conflict` when the group has moved on (read the log, sign again) (1.8.0) |
| `POST /v1/groups/{id}/members` | `{user_id}` — any member adds; 409 `signature_required` in a group with a signed list, here and in the calls below that change its members |
| `DELETE /v1/groups/{id}/members/{user}` | the owner removes anyone; anyone leaves |
| `PUT /v1/groups/{id}/public` | `{public}` — the owner lists the group for everyone, or takes it off the list (1.5.0) |
| `GET /v1/public-groups?q=` | the public groups whose title holds `q`, the biggest first: `{groups: [{group_id, conversation, title, owner, member_count, joined}], max_members}` (1.5.0) |
| `POST /v1/groups/{id}/join` | anyone signed in joins a public group, unless its owner blocked them (403 `banned`) or it is full (1.5.0) |
| `PUT` / `DELETE /v1/groups/{id}/blocked/{user}` | the owner blocks (taken out when in it - with `{entry}`, the signed `remove`, in a group with a signed list; cannot join again or be added by another member) and unblocks (1.5.0) |
| `GET /v1/groups/{id}/blocked` | the owner's: `{blocked: [{user_id, public_key, display_name}]}` (1.5.0) |
| `POST /v1/messages` | `{messages: [{to, device, message_id, conversation, envelope}]}` → `{accepted: [{to, device, message_id, id}], devices: {<user id>: seq}}` — a copy for one device of `to` (1.11.0): offline 1:1 copies, or one per device of each group member (sender and recipient must both be members of a `group:` conversation). A `message_id` already queued for that device is not queued twice (`id: null`); a copy for a device that is not on the recipient's list is not kept (`gone: true`). `devices` says how far each recipient's device list was when the copies were taken, so a sender whose copy of it is older reads it again and sends the message to the devices that came on it meanwhile. Envelopes up to 64 KiB. To someone who has not accepted you: 403 `not_accepted` or `too_many_requests` past the limits (see *Contact requests and blocks*) |
| `GET /v1/messages?since=<id>` | `{messages: [{id, from, message_id, conversation, envelope, created_at}]}` — what waits for the calling device, and for no other |
| `POST /v1/messages/ack` | `{ids}` — deletes them: the calling device's own copies |
| `GET /v1/turn-credentials` | `{ice_servers: [{url, username?, credential?}], ttl}` — coturn `use-auth-secret` |
| `GET /v1/telegram-credentials` | `{api_id, api_hash}` — this ChatCube's Telegram application, from `CHATCUBE_RELAY_TELEGRAM_API_ID` / `_HASH`; 404 `not_configured` when the relay has none |
| `GET /healthz` | `{status, version, calls: {stun, turn}}` — whether calls get a STUN and a TURN server (1.9.1) |

WebSocket `/v1/ws`, JSON frames:

| Direction | Frame |
|---|---|
| server → | `hello {user_id, device, waits_for_email}` on connect |
| server → | `profile.update {waits_for_email}` — to the owner's devices: the ID may chat now, or not any more (1.20.0; see *Chatting waits for the e-mail address*) |
| server → | `presence {from, status: online\|offline, last_seen?}` — for the contacts who accepted you and fellow members of private groups; `last_seen` with `offline` only, as in `GET /v1/contacts` (1.7.0) |
| server → | `message.new {message}` — a queued copy for this device, as `GET /v1/messages` returns it |
| server → | `group.update {group}` (`removed: true` when you left or were removed, at the revision the removal made) |
| server → | `contact.added {contact: {user_id, public_key, display_name, presence}}` — someone added you; their chat appears before their first message (1.4.0). `devices.update {user_id, seq}` — a device list changed: the owner's own devices are told, and whoever sees whether the owner is online (1.10.0). `contact.accepted {contact}` — someone you had added accepted you (1.8.0) |
| server → | `devices.update {user_id, seq, skip}` — a device list changed, or who of its devices is logged out (`skip`, 1.13.0): its owner's devices are told, and whoever sees whether the owner is online; they read it again (1.10.0) |
| server → | `device.logged_out {device, by}` — to the owner's devices: one of them was logged out, asked for by another (1.13.0) |
| server → | `recovery.waiting {release_at}` — to the owner's devices: a recovery by the link texted to the ID's phone number was confirmed, and the ID is handed over then unless one of them stops it (`DELETE /v1/recovery/waiting`). `recovery.stopped`, `recovery.done` — it was stopped; the ID was handed over (1.19.0) |
| ↔ | `typing {to, conversation, typing}` (arrives with `from`) |
| ↔ | `signal {to, kind, session, payload}` — `kind` is `offer`, `answer`, `ice`, `hangup`, `call-invite`, `call-accept`, `call-reject` or `call-update` (a call's camera on or off); `payload` is forwarded untouched (arrives with `from`). Not online, or it has not accepted you: `signal.undeliverable {to, session}` comes back. With `to` the sender's own ID (1.15.0) it goes to that ID's **other** devices - two devices of one owner link directly this way, to hand each other the history; `signal.undeliverable` when none of them is connected |
| ↔ | `ping` → `pong` |

## When someone was last online

The relay keeps, for each user, when they were last online (1.7.0): the
moment their last device disconnected, noted at every connection too, so a
relay that stops without a goodbye loses no more than that one stay. It goes
where their presence goes - to the contacts they accepted (see *Contact
requests and blocks*) and to fellow members of private groups, not of public
ones - as `last_seen` in Unix seconds, and only while they are offline.
`GET /v1/users/{id}`, which needs no more than an id, does not say it.

Each user decides whether the others are told (`share_last_seen` in
`PUT /v1/profile`; in ChatCube, *Settings > Messages > Last online*), and the
relay enforces it: turned off, the time kept is deleted, none is kept from
then on, and whoever is online is sent the presence again without it.
Turned on again, it starts with the next time they are online. It is on for
everyone until they turn it off, existing users included. Being online or
offline is still shown either way.

A `presence`, a contact or a `contact.added` without `last_seen` means there
is nothing to tell - not shared, or not known yet - and a client drops the
time it had. A relay before 1.7.0 never sends one, and has no
`share_last_seen` in the profile: that is how a client tells that the relay
has no such switch.

## Chatting waits for the e-mail address

An ID chats once its e-mail address is confirmed (1.20.0): the link e-mailed
to it was opened. Until then - with no address at all, with one nobody
confirmed, and with one that was changed and not confirmed again - the relay
answers 403 `email_not_confirmed` to what reaches others: a message
(`POST /v1/messages` with a copy for anybody but the ID's own devices), a
contact added or let in, a group made, joined, renamed, opened to the public
or given a member. A `typing` is dropped, and a `signal` to somebody else is
answered `signal.undeliverable` - as is one *to* such an ID, which could not
answer the call.

What gets it there stays open: the profile, another link
(`POST /v1/profile/verify/resend`), its devices, a recovery. So does what
protects its owner or ends it: blocks, reports, leaving a group, taking
somebody out of one, deleting the ID. And it gets what others send it: no
message is lost to an ID that confirms its address later.

`waits_for_email` in the sign-in's answer, in the profile and in the
WebSocket's `hello` says so to the client, and `profile.update` the moment it
changes - the link is opened in a browser, and the ChatCube beside it goes on
by itself. A ChatCube from before 1.20.0 shows the refusal at the message.

**It holds for IDs from before as well:** one that never confirmed its address
cannot write after the update until its owner opens a link. How many that are:

```bash
sudo sqlite3 /home/chatcube-relay/data/relay.sqlite3 \
  "SELECT COUNT(*) FROM users u LEFT JOIN recovery r ON r.user_id=u.user_id
   WHERE COALESCE(r.email_verified, 0)=0"
```

(On PostgreSQL the same question goes to `sudo -u chatcube-relay psql
'postgresql:///chatcube_relay?host=/var/run/postgresql' -c "..."`.)

It needs a relay that can send e-mail; on one that cannot, nobody could
confirm anything, and everybody chats as before. `CHATCUBE_RELAY_REQUIRE_EMAIL=0`
switches it off.

## Account recovery

A ChatCube ID is its key, and the key lives on the computer that made it.
Without recovery, an ID lost with its computer is gone - which is the point
of an identity nobody else holds. Recovery trades a part of that for being
able to get the ID back, **for the users who turn it on** (ChatCube: *Edit
profile*, *Getting this ID back*), and the trade is said there in as many
words:

- The relay keeps a **copy of the user's key**, encrypted with the relay's
  recovery key (`CHATCUBE_RELAY_RECOVERY_KEY`, AES-256-GCM, the user id as
  associated data). A copy of the database alone does not give the keys;
  **whoever runs the relay, with its recovery key, can.** That is the cost:
  for these users the relay is trusted with the key itself, not only with
  envelopes it cannot open.
- **The e-mail address is confirmed by a link.** Setting or changing it
  e-mails a link to it (`/confirm-email`, good for a day, once); opening it
  shows a page that says the address is confirmed and records it
  (`email_verified`). Recovery can only be turned on with the address
  confirmed, and only with the account's own key. The phone number is
  confirmed by a code, for an ID with a paid plan (*Phone numbers and what
  an SMS costs*); recovery does not need it, and an owner who cannot read
  the address any more gets the ID back by it (*By the phone number*).
- **Recovery is by a link too.** A new computer asks with the ID's address
  (`POST /v1/recovery/start`). If an ID with recovery on has that address,
  the relay e-mails it a link to `/recover`, good for 30 minutes and once. The page asks before it approves: a button that sends a form
  `POST`, so a mail scanner that opens links by itself approves nothing,
  and the relay takes that `POST` only from its own page: a form on another
  site, which a browser marks with its `Origin`, is refused.
  Meanwhile the new computer asks every few seconds (`POST
  /v1/recovery/poll`) with a poll token it alone was given; once the owner
  has approved, it - and only it - gets the key back, once.
- Starting a recovery answers the same whether the address belongs to anyone
  (a recovery is recorded either way; one nobody has is never approved), and
  the e-mail is sent after the answer, so neither the answer nor its timing
  tells. Starts are limited to five an hour per address and thirty per
  client (network address - many people can share one), the one refused not
  counted against the other.
- **The address may not be confirmed** (1.20.0): an owner who changed it, or
  never opened the first link, gets the e-mails all the same. An ID that
  confirmed the address always comes first - whoever writes somebody else's
  address into their own ID takes nothing from its owner. Without one, the
  link goes to an ID that gave the address and did not confirm it; the e-mail
  names that ID, and approving the recovery confirms the address, because the
  link was opened in its mailbox - as the confirmation's own link would have
  been. When such an ID has no recovery copy, there is no key to hand out: the
  e-mail says that, and carries the link that confirms the address. A link
  dies when the ID's address is changed after it was sent.
- When an ID is recovered, its owner is e-mailed a notice. A recovered key
  cannot be taken back: an owner who did not do it secures the mailbox and
  makes a new ID. Whoever controls the mailbox controls a recovery-enabled
  ID, and ChatCube says so where recovery is turned on.

### By the phone number

An owner who lost the computer **and** can no longer read the e-mail address
has one thing left that is theirs: the phone number they confirmed. Since
1.19.0 `POST /v1/recovery/start` takes it instead of the address, and the
link to `/recover` goes by SMS - to an ID that has the number confirmed and
recovery on, with the same answer for a number nobody has.

A phone number is less than its owner. A carrier gives it to whoever asks
convincingly enough (a "SIM swap"), and to its next customer when the
contract ends. So the link's page does not hand the ID over; it starts a
wait (`CHATCUBE_RELAY_PHONE_RECOVERY_WAIT`, 86400 seconds, a day):

1. Every device signed in to the ID is told at once (`recovery.waiting`) and
   whenever it reads the profile (`recovery_waiting`); ChatCube shows it with
   a button that stops it (`DELETE /v1/recovery/waiting`).
2. The ID's e-mail address, if it has one, gets a message with a link that
   stops it (`/stop-recovery`, a page with a button, as every link's).
3. The computer that asked polls and is told to wait (`202`, `status:
   "waiting"`, `release_in`). A day later it gets the key, once, and then
   has another day to come for it; a recovery that was stopped answers `410
   stopped`.

Somebody who took over the number is therefore stopped by anything else the
owner still has. An owner who has nothing else - the case this is for - waits
a day. Setting the wait to 0 hands the ID over at once, as the e-mailed link
does: only for a relay whose operator knows why.

A texted link dies when the number is taken out of the profile or changed
after it was sent, as an e-mailed one does with the address. The address says
nothing about the number: an ID whose new address is not confirmed yet comes
back by its number as well, and waits for the address's link afterwards as it
did before (*Chatting waits for the e-mail address*).

Two links a day and five in thirty days are texted to one number
(`CHATCUBE_RELAY_RECOVERY_TEXTS_PER_DAY`, `_PER_MONTH`), counted by the
number asked for, whoever has it.

### With the ID's key

A computer can have an ID's key and not be let in: the data folder was copied
before devices had keys of their own, or the ID was recovered, and another
computer is the ID's main device. When that one is lost, nobody is left to
link this one - and an owner who never turned recovery on has no copy at the
relay. Since 1.17.0 the key that is still there and the mailbox do it
together, with recovery off:

1. the computer signs a challenge and the ID's address with the ID's key, and
   asks (`POST /v1/recovery/start`);
2. the owner opens the link e-mailed to the ID's address and confirms - the same page, the same half hour, the same `POST` from the
   relay's own page only;
3. the computer gets the leave to write itself into the device list as the
   main device (`main_token`), and **no key**: it has it, and the relay does
   not. The main device until then is out, and the owner is e-mailed a notice.

Neither half is enough. The mailbox alone gives nothing without the key, and
the key alone still signs nobody in. What is left is somebody who has both,
and that is what the two rules below are for. They do not hold for an ID with
recovery on: there the mailbox alone is enough by the owner's own choice.

- **An ID whose main device was replaced before has a former main device,
  which has the key too** - and may have been replaced because it was stolen.
  There the way opens only when none of the ID's devices was connected, or
  added, for seven days (`CHATCUBE_RELAY_KEY_RECOVERY_QUIET`, in seconds):
  while the owner uses one, it stays closed, and the owner can link the
  computer from the main device. Before that the answer is 409
  `devices_in_use`, with the day from which it can work.
- **An owner who has a logout confirmed by an authenticator** (*Confirmed by
  an authenticator's code*) chose that because the mailbox is open on their
  devices. The page then asks for the authenticator's code as well.

Whoever asks here has shown the ID's key, so they are told why it does not
work, unlike somebody who only knows an address: the address is not the ID's,
or the ID has none (409 `not_verified`: then there is nowhere to send a link,
and only the main device can link this computer). An address that was given
and never confirmed takes the link too (1.20.0) - it is the one a device of
the ID gave, not one typed here - and opening it there confirms it. Five an hour per ID, and the limit per
client above.

It needs an e-mail sender and no recovery key.

Links and poll tokens are stored as SHA-256 digests, never as themselves.
At every start and every hour the relay deletes what can no longer be used:
expired or used links, expired recoveries and codes, send counts older than
31 days (the limits of a month count by them), expired sessions.
Turning recovery off deletes the copy. Changing the address takes the
confirmation away until the link sent to the new one is opened: until then
the ID does not chat, and a recovery's link goes to the new address.

**Configuring it.** The relay offers recovery when it has a recovery key and
can send e-mail; SMS confirms the phone number and texts the recovery link
of *By the phone number* - what that takes besides is in *Phone numbers and
what an SMS costs*:

| Setting | |
|---|---|
| `CHATCUBE_RELAY_RECOVERY_KEY` | 32 random bytes, base64: `openssl rand -base64 32`. Keep it as you keep the database's backups - apart from them; lose it and no copy can be read |
| `CHATCUBE_RELAY_PUBLIC_URL` | the relay's address as browsers reach it (`https://relay.example.org`): the links in the e-mails start with it. Unset, the links use the address the request came to - right only when nothing (nginx) sits in front |
| `CHATCUBE_RELAY_SMTP_HOST`, `_PORT` (587), `_SECURITY` (`starttls`, `ssl` or `none`), `_USER`, `_PASSWORD`, `_FROM` | the SMTP server the e-mail goes through, and its sender (`ChatCube <no-reply@example.org>`) |
| `CHATCUBE_RELAY_SMS` | `budgetsms`, `twilio` or `webhook` (optional: the phone's confirmation code and the recovery link by SMS; a code also needs `CHATCUBE_RELAY_PLAN_ISSUER`) |
| `CHATCUBE_RELAY_BUDGETSMS_USERNAME`, `_USERID`, `_HANDLE`, `_FROM` (`ChatCube`) | the [BudgetSMS](https://www.budgetsms.net) account (1.16.0), all three as its control panel shows them, and the sender the SMS comes from: up to 11 letters and digits, or up to 16 digits. Without them, or with another sender, the relay sends no SMS and says so at its start |
| `CHATCUBE_RELAY_TWILIO_ACCOUNT_SID`, `_AUTH_TOKEN`, `_FROM` | Twilio's Messages API and the sending number |
| `CHATCUBE_RELAY_SMS_WEBHOOK_URL`, `_TOKEN` | any other gateway: one `POST` of `{"to", "text"}` per SMS, with `Authorization: Bearer <token>` when one is set; a 2xx answer counts as sent |
| `CHATCUBE_RELAY_RECOVERY_STARTS_PER_CLIENT` | recoveries one network address may start in an hour (30); each e-mail address has its own limit of five |
| `CHATCUBE_RELAY_KEY_RECOVERY_QUIET` | seconds none of an ID's devices may have been connected before a computer that has the ID's key becomes its main device, once a main device was replaced (604800, seven days) - *With the ID's key* |
| `CHATCUBE_RELAY_OUTBOX` | development and tests only: every e-mail and SMS is appended to this file as a JSON line instead of being sent |

BudgetSMS answers `OK <id>` or `ERR <code>`; the relay logs either, the id
because BudgetSMS asks for it when an SMS did not arrive. ChatCube tells the
owner of the number only that the SMS could not be sent. `ERR 1002` is a
wrong username, userid or handle, `ERR 1004` a server whose IP address the
account does not allow (add it to the account), `ERR 1001` an account without
enough credit. Try the account from the server first: `testsms` answers as
`sendsms` does, but sends nothing and costs nothing:

```bash
curl -G "https://api.budgetsms.net/testsms/" \
  --data-urlencode "username=USERNAME" --data-urlencode "userid=USERID" \
  --data-urlencode "handle=HANDLE" --data-urlencode "from=ChatCube" \
  --data-urlencode "to=49612345678" --data-urlencode "msg=Hello from ChatCube"
```

A relay without a recovery key or an e-mail sender works as before and says
`recovery_available: false`; ChatCube then tells the user that their ID
cannot come back without a computer it is on. A failed send is logged with
the address masked (`e***@example.org`, `+49 ••• 89`), never with a link or
a code.

## Phone numbers and what an SMS costs

Every SMS is paid for by whoever runs the relay, and a relay that texts on
request is a way to take that money: the fraud is called SMS pumping - the
number belongs to whoever asks, and its carrier shares what the SMS cost
with them. Before 1.19.0 any ID could ask for five codes an hour, and an ID
costs nothing to make: forty new IDs from one address had 200 SMS sent to
one number in under three seconds (`tests/test_phone_plans.py` keeps that
measurement, with its new result: none).

Since 1.19.0:

- **A code goes only to an ID whose owner pays for a plan.** The relay knows
  no accounts and no payments; the store's portal does. It signs a **pass**
  for one ChatCube ID - a JWT (RS256, the key of its identity tokens) with
  `iss` (the portal's account address), `aud: "chatcube-relay"`, `purpose:
  "chatcube_plan"`, `sub` (the account, under a name of its own for the
  relay), `chatcube_id`, `paid_until` (a date) and a life of minutes. The
  owner's ChatCube asks the portal for it with the account's sign-in (`POST
  /v1/chatcube/plan-pass` there) and hands it to the relay (`PUT
  /v1/profile/plan`), which checks the signature against the portal's keys
  (`<issuer>/oauth/jwks`, fetched once an hour at most). An ID without a
  plan keeps the number it typed, unconfirmed.
- **One account stands for one ID.** A pass for another ID moves the plan
  there, and the ID it stood for loses its phone number - or one plan would
  confirm a number a month for as many IDs as there are months.
- **Few codes:** three a day to one number whichever ID asks, ten in thirty
  days for one account whichever ID it stands for, and five an hour for one
  ID as before.
- **Few recovery links** by SMS: two a day and five in thirty days to one
  number (*By the phone number*).
- **All of a day have an end** (`CHATCUBE_RELAY_SMS_PER_DAY`, 200): past it
  the relay sends no SMS until some are a day old, answers `503 sms_paused`,
  logs an error and - once - e-mails `CHATCUBE_RELAY_OPERATOR_EMAIL`. That
  number is the bill's upper bound; set it to what the relay's people can
  plausibly need.

A plan that ends takes nothing away: the number stays confirmed and still
brings the ID back. It confirms no other number until the plan is paid again
and a new pass is shown (ChatCube does that by itself when the profile is
opened).

The worst a paid account can make the relay send is therefore ten codes and
five recovery links in thirty days - fifteen SMS, which is less than a plan
costs.

| Setting | |
|---|---|
| `CHATCUBE_RELAY_PLAN_ISSUER` | the store's account address (`https://account.ultraos.eu`): whose passes count. **Without it the relay confirms no phone number** (and says so at its start when an SMS sender is set) |
| `CHATCUBE_RELAY_PLAN_KEYS_URL` | where the portal's keys are, when not at `<issuer>/oauth/jwks` |
| `CHATCUBE_RELAY_PLAN_KEYS` | the portal's keys as a JWKS document, for a relay that must not fetch them: then nothing is fetched, and a rotated key has to be put here by hand |
| `CHATCUBE_RELAY_PHONE_CODES_PER_MONTH` (10), `CHATCUBE_RELAY_PHONE_CODES_PER_NUMBER_PER_DAY` (3) | codes for one paid account in thirty days; to one number in a day |
| `CHATCUBE_RELAY_RECOVERY_TEXTS_PER_DAY` (2), `CHATCUBE_RELAY_RECOVERY_TEXTS_PER_MONTH` (5) | recovery links texted to one number |
| `CHATCUBE_RELAY_SMS_PER_DAY` (200) | every SMS of 24 hours together; 0 sends none |
| `CHATCUBE_RELAY_OPERATOR_EMAIL` | who is told when that is reached |
| `CHATCUBE_RELAY_PHONE_RECOVERY_WAIT` (86400) | seconds between a texted link's confirmation and the ID being handed over |

## UltraShield: work before an ID

A ChatCube ID is a key, and a key costs nothing to make. Until 1.19.0 the
relay made an ID for every signed request: whoever wanted a hundred thousand -
to fill the database, to write to strangers under a new name every minute -
had them for the asking. A picture puzzle would stop that and ChatCube with
it, which has no browser and whose owner did nothing to earn one.

So the price is computing (`chatcube_relay/shield.py`). `POST /v1/register`
for an ID the relay does not have yet:

- **A household's IDs are free**: the first three a network asks for in an
  hour (`CHATCUBE_RELAY_REGISTER_FREE_PER_HOUR`; a network is an IPv4 /24 or
  an IPv6 /56, so a home or an office is one asker whichever of its addresses
  a request comes from). A person who makes an ID notices nothing.
- **Then each costs a puzzle.** The relay answers `428 puzzle_required` with
  `puzzle: {challenge, bits, algorithm: "sha256", expires_in}`. The solution
  is a `nonce` - decimal digits, at most twenty - with `SHA-256(
  SHA-256(challenge) || nonce )` starting with `bits` zero bits (the inner
  digest as its 32 bytes, the rest as ASCII: a try is one block). The same
  request with `puzzle: {challenge, nonce}` makes the ID. ChatCube (ChatCube
  Direct 0.22.0) does that by itself; a ChatCube from before reads
  the answer's words - update, or try again in an hour.
- **Harder as a network asks for more.** `CHATCUBE_RELAY_PUZZLE_BITS` (20: a
  million tries - a third of a second on the computer this was measured on,
  which does three million a second; a second or two on a phone) and one bit
  more each time the IDs past the free ones double, up to
  `CHATCUBE_RELAY_PUZZLE_MAX_BITS` (28: a minute and a half on that computer;
  the sixtieth ID of an hour costs 26 bits, about twenty seconds). Counted by the IDs
  made for the network or the puzzles handed to it, whichever is more - a
  thousand puzzles asked for while they are cheap buy nothing.
- **And an end:** sixty new IDs for one network in an hour
  (`CHATCUBE_RELAY_REGISTER_MOST_PER_HOUR`), then `429 too_many_ids`.
- **A flood from many networks** - two hundred new IDs in an hour in all
  (`CHATCUBE_RELAY_REGISTER_FREE_PER_HOUR_TOTAL`) - and every new ID costs the
  starting puzzle, a network's first ones too.

The challenge is the relay's signed word on which ID, how hard and until when
(ten minutes); nothing is kept for one handed out, and one from before a
restart is refused - the client asks again. A solved puzzle is good for its
ID alone, as often as it is shown: an ID that exists is not made again, and
asks no puzzle.

**What it is not.** Proof of a person: a computer solves it, and a larger one
faster. It puts a price on an ID - forty from one address were free and
instant, and now take three for nothing and some 600 million hashes for the
rest, a thousand an hour more than 2^37 - it does not make IDs scarce for
whoever pays. What an ID may do unasked stays bounded where it was: *Contact
requests and blocks*.

| Setting | |
|---|---|
| `CHATCUBE_RELAY_REGISTER_PUZZLE` | `auto` (as above), `always` (every new ID), `off` (none: a relay whose ChatCubes are older than the puzzle and must make IDs in numbers) |
| `CHATCUBE_RELAY_REGISTER_FREE_PER_HOUR` (3), `_FREE_PER_HOUR_TOTAL` (200) | new IDs without a puzzle: for one network, and in all before every ID costs one |
| `CHATCUBE_RELAY_PUZZLE_BITS` (20), `CHATCUBE_RELAY_PUZZLE_MAX_BITS` (28) | where the puzzle starts and where it stops getting harder |
| `CHATCUBE_RELAY_REGISTER_MOST_PER_HOUR` (60) | new IDs for one network in an hour, puzzle or not |

`deploy/nginx.conf` limits what nobody has to sign in for to two requests a
second from one address before they reach the relay. The sign-in challenges
waiting for their answer are at most 50,000 (1.19.0): the oldest goes.

## Public groups

A group its owner makes public (`PUT /v1/groups/{id}/public`; in ChatCube,
*Make public* in the group's menu) is listed for everyone signed in to the
relay and joined with one request - ChatCube shows the list as *Public
groups*, each with *Join*. Nothing about the messages changes: the sender's
ChatCube still seals a copy for each member with that member's key, so the
relay holds only ciphertext, as for any group. That is also what bounds a
public group: every message is one copy per member, so it holds at most
`CHATCUBE_RELAY_MAX_PUBLIC_GROUP_MEMBERS` (256, never more than the 256
copies one request carries) where a private group holds 64. Someone who
joins sees what is written from then on, not what came before.

Against misuse: whom the owner blocks cannot join the group again nor be
added by another member until unblocked (a member only removed may come
back by *Join*), only the owner changes a public group's name and
description, and one member may post
`CHATCUBE_RELAY_PUBLIC_POSTS_PER_MINUTE` messages a minute into it (30; the
copies of one message and a file's parts count once) - more is refused with
429 `slow_down`, and ChatCube sends it a little later.

## Contact requests and blocks

An ID is meant to be given away, so knowing one must not be worth much
(1.8.0). Whoever is new to someone **asks**: they are on that person's list
as a request until its owner accepts, and until then

- they are not told whether the person is online, nor when they last were
  (unless the two share a private group, whose members see that), and no `typing` or `signal`
  frame of theirs is passed on - no call rings, and no link is opened that
  would tell them the person's network address;
- they may leave `CHATCUBE_RELAY_MESSAGES_BEFORE_ACCEPTED` messages a day
  (30: a few words, or one small file's parts) and write to
  `CHATCUBE_RELAY_STRANGERS_PER_DAY` such people a day (50);
- they cannot put the person into a group (403 `not_a_contact`).

Writing to someone, adding them and accepting them are the same thing to the
relay: *your* side is open then. A person whose ChatCube is from before
contact requests has nobody to ask, so there an add still counts at once, as
it did.

Someone **blocked** is not told: their messages are taken and thrown away,
and the person is offline for them from then on, in a group both are in too.

## Keys for new sessions

Two devices write to each other in a *session* in which every message has
a key of its own, erased once it is used
(`UltraCanvas/Plugins/UltraIM/direct/DirectRatchet.h`): whoever kept a copy of
what passed the relay, and gets hold of somebody's key or a quantum computer
later, still cannot read it. To begin a session with a device that is not
online, the writer needs keys it left behind - so the relay keeps them
(1.9.0): public ones, one set for each **device** (1.11.0), renewed every
week. They are signed with the device's own key, which the ID's device list
names, and the writer checks both: the relay can withhold them, but not put
its own in their place. Where there are none, nothing is sealed any other
way: the message waits in its writer's ChatCube until they are there.

The private halves are on the device alone. Somebody who recovered their ID
on a new computer cannot read what still waited in the queue for the old
one: their ChatCube asks the senders for it again.

## The devices of an ID

One ChatCube ID can be used on several devices
(`Docs/Research/ChatCubeMultiDeviceDesignProposal.md`). Each device has a key
of its own, and which devices belong to an ID is a list the ID signs
(1.10.0) - a log like a group's member list below: every entry signed, and
naming the hash of the entry before. The relay keeps it and hands it out; a
ChatCube follows it from the first entry, so the relay cannot give an ID a
device of its own making.

| Entry | Signed with | |
|---|---|---|
| `main` | the ID's key | this device is the main one: the installation that holds the ID's key. The first entry of every list; a later one replaces the main device, and the one it replaces is out |
| `add` | the ID's key | this device belongs to the ID |
| `remove` | the ID's key | the device is out (`note: "erase"`: it is asked to delete its history) |
| `leave` | the device's own key | a device signs itself out |

An entry is `{seq, prev, action, device, key, at, note, cert, sig}`: `device`
is the first 16 hexadecimal digits of the SHA-256 of the device's Ed25519
key, `key` that key (base64, `main` and `add` only), `cert` the ID's
signature over `"chatcube-device-cert-v1\n" user_id "\n" key` - the device's
certificate, which it can show where no list is in reach - and `sig` the
signature over `"chatcube-device-v1\n" user_id \n seq \n prev \n action \n
device \n key \n at \n note`. A device that was taken out stays out: its key
is never listed again.

The relay checks each entry by the same rules the clients do
(`chatcube_relay/devices.py`), and takes one only into the list of whoever is
signed in. An ID has at most `CHATCUBE_RELAY_MAX_DEVICES` devices beside its
main one (5): every message will be sealed once for each of them. Who reads a
list: the owner, whom the owner let in, and fellow members of a group;
anybody else gets the main device and its certificate, enough to leave a few
words for it, and not how many devices there are.

Since 1.11.0 everything at the relay is a device's, not an ID's: a device
signs in with its own key, a queued copy waits for one device, and each
device publishes its own keys for new sessions. The ID's key registers the
ID and signs this list, and nothing else. A device that leaves the list -
taken out, or replaced as the main device - is out at once: its sign-ins
end, what waited for it and its keys go, its connection is closed.

**ChatCube and the relay are updated together** for 1.11: a ChatCube from
before devices signs in with the ID's key, which the relay no longer takes
(`upgrade_required`), and a ChatCube that signs in as a device needs relay
1.11. What still waited in the queue when the relay was updated was sealed
before there were devices; the main device is handed it and, unable to open
it, asks its sender for it again.

## A device that is out

A device leaves an ID in one of three ways, and the relay's part differs.

**Removed, or signed out.** The main device signs a `remove` entry, or the
device a `leave` entry of its own (`POST /v1/devices`). From then on the
device's sign-ins are gone, what waited for it is deleted, its keys for new
sessions too, and its connection is closed. When it next tries to sign in,
the relay tells it - `403 device_removed` with the ID's device list
(1.13.0) - but only once it has shown, by signing the challenge with its
key, that it is that device: nobody else learns that a device was removed.
The device believes it because the list says so, not because the relay
does: ChatCube follows the list it is shown from the entries it holds, and
only then forgets the ID - and deletes its chats when the entry says
`erase`. A relay that says "removed" without the ID's word locks a device
out, which it always could; it cannot make one forget anything.

### Logging a device out

Removing needs the main device, and the main device may be at home - or be
the one that was stolen. So any device of an ID can have **another** one
logged out at once (1.13.0), the main device included:

1. `POST /v1/devices/{device}/logout`, from another device of the ID.
2. More than a device's word is needed - a stolen device is a device too.
   The relay e-mails a link to the ID's **confirmed address**
   (`GET /logout-device?token=...`): a page that names both devices, with a
   button. Opening the link logs nothing out (mail scanners open links);
   the button's `POST` does, once. The link works for 30 minutes
   (`logout_link_ttl_seconds`), and an ID asks for at most 5 an hour.
   Whoever asks is told when the e-mail did not go out (`503 not_sent`,
   1.16.1): nothing is logged out then, and they would wait for a link that
   never comes. A mail server that takes longer than 20 seconds is not
   waited for; the answer is `pending`, and the relay's log has how it ended.
3. Confirmed, the device's sign-ins end and its connection is closed; it is
   let in no more (`403 logged_out`). It stays on the ID's list - only the
   ID takes a device off it - but the answers about that list name it under
   `skip`, so that nobody seals for it. The owner's other devices are told
   (`device.logged_out`), and the address gets a notice: which device, asked
   for on which, when.
4. What makes it final is the list: the main device removes the device, or -
   when it was the main device - another one becomes the main device.

It is the relay's doing, not a signed entry: it holds as far as the relay is
honest, and gives the relay nothing it lacks - it can only withhold, which
it always could. A mistake is undone by the main device
(`DELETE /v1/devices/{device}/logout`). A **main** device that was logged
out has nobody to let it back in, so it asks itself
(`POST /v1/devices/back-in`, proving its key as at a sign-in) and comes back
with the same confirmation: a link e-mailed to the owner, whose page says
not to confirm when the device was logged out because it is lost.

A relay that sends no e-mail, or an ID with no confirmed address, cannot do
this (`503 not_configured`; `logout_available: false` in `GET /v1/devices`,
`emergency_logout_available: false` in `GET /v1/profile`): a device is then
removed on the main device only - unless the ID has an authenticator
registered (below), which needs no e-mail.

An ID asks for at most 5 links an hour **from each of its devices**: counted
for the ID as a whole, a stolen device could use them up and keep the owner
from logging it out.

#### Confirmed by an authenticator's code

The link goes to the owner's mailbox - which whoever took a device may read
on that very device. An owner for whom that is so has a logout confirmed by
the **code of an authenticator** instead (1.14.0):

- The ID's **main** device registers one (`PUT /v1/profile/authenticator`):
  ChatCube makes the key, shows it as a QR code for the authenticator app,
  and sends it here with the first code the app shows. The relay has to
  check the codes, so it keeps the key - sealed with the recovery key
  (`CHATCUBE_RELAY_RECOVERY_KEY`), as the recovery copy is; a relay without
  one offers no authenticator (`logout_code_available: false`). It is not
  the authenticator that protects a device's sign-in: that one's key never
  leaves the device.
- Only the main device registers one or takes it off. A linked device that
  could would need nothing else to log the others out.
- From then on `POST /v1/devices/{device}/logout` takes `{code}` and logs
  the device out **at once**; no link is e-mailed, and a link from before
  confirms nothing (410). The link is no way around the code - else it
  would protect nothing from somebody who reads the mailbox.
- A main device that was logged out comes back the same way
  (`POST /v1/devices/back-in` with `code`).
- The codes are the ones every authenticator app makes (TOTP, RFC 6238:
  SHA-1, six digits, half a minute; `chatcube_relay/totp.py`). One is taken
  for its own half minute and the one before and after, and **once**. A
  device has 5 tries an hour, its own - not the ID's, for the reason above.
- The owner is told by e-mail, if the ID has a confirmed address, when an
  authenticator is registered or taken off: somebody with the main device
  could have done it. The owner's other devices are told to ask again what
  confirms a logout (`devices.update`).

What it does not do: an authenticator kept only on the device that is
stolen is lost with it - it belongs on a device the owner would still have.
And the relay could check the code wrongly on purpose; as with the logout
itself, that gives it nothing it lacks.

## Deleting an ID

The owner deletes an ID in ChatCube (*Settings > Extras > Delete my ID*, on
the main device) or, without the app, on the page `/delete-id` (1.18.0).

**In the app.** `POST /v1/login/challenge`, then `POST /v1/account/delete`
with the nonce and the ID's own key's signature of
`"chatcube-delete-v1\n" + nonce + "\n" + user_id`. A linked device cannot do
it: it does not hold that key. An owner whose authenticator confirms logouts
gives its code as well (`code_required`), so that a stolen main device
alone does not end the ID.

**On the web.** The page takes an e-mail address and says the same for one
nobody has. The link it sends works for 30 minutes, once, and opens a page
with a button - and a field for the authenticator's code, where there is one.

Gone at once: the ID's name, addresses, keys, devices, sign-ins, contacts,
blocks, paid plan (1.19.1), recovery copy, everything that waited for it and everything it had
sent that was not delivered yet, and its membership in groups. A group goes on without its
owner - a public one is offered to nobody new, since nobody could take members
out again -, one that is left empty is deleted. All its connections are closed, its contacts see it offline, and a confirmed
address gets a last e-mail. **What stays** is that the ID was deleted, when,
and what its key signed for it (`deleted_ids`): nobody can register it again,
and its other devices are answered `410 id_deleted` with that signature,
check it against the ID's key, and delete the ID and its chats too. Without
a signature - deleted on the web - they are only told, and the owner removes
what is left on each. A group's signed list keeps the entries the ID signed:
without them its other members could not check the list. Reports stay as
long as they would have.

Messages that were delivered are on the devices of those who got them; the
relay has nothing there to delete.

## Reports, and what the operator does about them

The relay carries sealed messages and reads none, so it learns of what is
forbidden from the people who got it. `POST /v1/reports` (1.18.0) takes a
person, a group, or a person in a group, one of these reasons:

`child-abuse`, `violence`, `hate`, `drugs-weapons`, `terrorism`,
`harassment`, `intimate`, `fraud`, `other` (with a note)

and, when whoever reports chose to show them, up to 20 messages **as their
device has them** - sender, time, kind and text. Nothing proves such a text:
it is what somebody says they got. Pictures and files are never sent, only
that there was one. The reported person is not told.

With `CHATCUBE_RELAY_REPORTS_TO` set, each report is e-mailed to that
address: its number, reason and how to read it - not the messages. They are
read and decided on the server; `deploy/moderate.sh` runs
`python -m chatcube_relay.moderate` as the service's user and with its
settings:

```bash
sudo /home/chatcube-relay/ChatCubeRelay/deploy/moderate.sh reports
```

It looks for the relay in the same folders as `deploy/update.sh`, and is told
another layout the same way (*Updating a running relay*).

| Command | |
|---|---|
| `reports` / `reports --all` | those not decided yet, urgent reasons first / all of them |
| `show R-…` | one report with its messages, and what else was reported of the same person |
| `dismiss R-… [--why "…"]` | nothing to do about it; whoever reported is told by e-mail |
| `block <ID> --why "…"` | the ID signs in no more: `403 id_blocked` with the reason and the address to object to; its connections end within a few seconds, its public groups leave the list, open reports about it are decided. The owner gets an e-mail with the reason |
| `unblock <ID>` | undoes it |
| `blocked` | the IDs that are blocked, since when and why |
| `close-group <id> --why "…"` | nobody joins it or writes in it any more (`403 group_closed`); its owner is told |
| `open-group <id>` | undoes it |

A blocked owner can still delete the ID on `/delete-id`. A report is deleted
180 days after it was decided (`CHATCUBE_RELAY_REPORTS_KEPT`, in seconds) -
one that was not decided stays. One person sends at most 20 a day
(`CHATCUBE_RELAY_REPORTS_PER_DAY`).

`CHATCUBE_RELAY_SUPPORT_ADDRESS` is the address people are told to write to
when they are blocked or want to object. Set both before the
[terms of service](../../Docs/Legal/Terms/ChatCube.md), which promise this,
take effect.

## Linking a device

A second device gets its place on an ID's list from the ID's main device -
nobody else can sign for it. But before that it has no ID and cannot sign in,
so the two meet in a **pairing** (1.12.0): the new device opens one with
nobody signed in (`POST /v1/link`) and shows its code, and as a QR code its
id; the main device joins with either (`POST /v1/link/join`); then each
leaves frames for the other and asks for the other's (`POST /v1/link/{id}`,
about once a second - a pairing lasts minutes).

The relay cannot read the frames. The two agree on a key in them, and make
sure they are talking to each other and to nobody in between - by a
six-digit number both screens show, which the owner compares, or by the QR
code the main device read off the new device's screen
(`UltraCanvas/Plugins/UltraIM/direct/DirectLinking.h`). A relay that puts
itself between the two makes the numbers differ. What it is trusted with is
small: a pairing ends after ten minutes (`link_ttl_seconds`), is joined
once, and only by a main device; one network address opens so many an hour
(`CHATCUBE_RELAY_LINK_STARTS_PER_CLIENT`, 30), and one ID tries so many codes
(30). Pairings are kept in memory: one that a restart loses is started
again.

When the owner has said yes, the main device signs the new device's key
into the list (`POST /v1/devices`, an `add` entry), names it
(`PUT /v1/devices/{device}`) and hands it, through the pairing, the ID's
public key and the list. The new device signs in with its own key. The ID's
key never leaves the main device, and never passes through here.

What a device is called, and when it was last connected, the relay keeps for
its owner alone (`GET /v1/devices`): contacts read the signed list, which
has neither.

## A group's signed member list

The relay keeps who is in a group, but its word alone would let whoever runs
it - or breaks into it - put a reader of their own into any group. So the
members sign (1.8.0): every change is an entry in the group's log, signed
with the identity key of whoever made it and naming the hash of the entry
before. A ChatCube follows the log from its first entry and seals its
messages for the members *that log* names. Somebody the relay lists without
one is sent nothing, and the chat says so.

A group's id is the hash of its owner and a random number, so nobody can
write another beginning for it. The relay checks each entry by the same
rules the clients do (`chatcube_relay/roster.py`), so nothing gets into a
log that the members would refuse. A group from before 1.8.0 has no log
until a member's new ChatCube writes down who is in it (`adopt`); from then
on, changing its members needs a ChatCube that signs (409
`signature_required` for one that does not). The name and the description
are not in the log: these the relay could still change.

An entry is signed with the ID's key - which only an ID's main device
holds - or, since 1.14.0, by the device that makes it, so that a linked
device makes a group and changes who is in it too. Such an entry names the
device (`device`) and carries its key (`dkey`) and the ID's certificate for
that key (`cert`, as in the ID's device list); what it signs is
`"chatcube-group-v2\n"`, the fields of the first form, and the device.
Whoever reads the log checks that the key is the ID's, that the certificate
is that key's word for the device's key, and that the device's key signed.

That says the device *was* its ID's. Whether it still is, only the relay can
ask, at the moment an entry comes in - so it takes an entry a device signed
from that device alone, signed in (403 `forbidden` from any other, the ID's
main device included): a device the ID's list took out, or its owner logged
out, has no sign-in and posts nothing, though its certificate still holds. A
reader of the log cannot ask that question afterwards: the log has to hold
for those who read it later, when the device may long be gone, and nothing
in it says the time. So against a relay that works together with a stolen
device this is no protection - as an entry signed with the ID's key is none
against one that holds that key.

## A group's revision

Every group carries a `revision` (1.6.0): 1 when it is made, one more with
every change - a new name or description, a member added or taken out, made
public or private (a change that changes nothing, such as adding someone
already in, leaves it). A client hears of a group on two connections, the
answers to its own requests and the pushes on its socket, in no set order,
so it keeps the highest revision it has applied and drops a record older
than that: without it, the group as it was just made could arrive after the
answer to renaming it, and put the old name back. The member taken out is
told at the revision the removal made, so a late record from before it does
not put the group back either. A relay before 1.6.0 sends no revision, and a
client then applies every record as it comes.

## The database and its migrations

`CHATCUBE_RELAY_DB` names it: the `postgresql://` address of a database on a
PostgreSQL server (14 or later; from relay 1.21.0), or the path of a file
(SQLite). Both hold the same and the relay does the same with either; the
file needs nothing beside the relay and is right for trying it out and for a
small network, PostgreSQL is for a relay many people depend on - it is made
for tables of many millions of rows, is backed up while the relay runs, and
can be on a server of its own. *Moving to PostgreSQL* below says how a relay
gets there with its data. `GET /healthz` says which one a relay runs on
(`database`: `postgresql` or `sqlite`).

Its schema has a version - SQLite's `PRAGMA user_version`, or the one row of
the table `relay_schema` on a server - and every start brings it to the
newest one, a step at a time (`chatcube_relay/migrations.py`; the steps are
the same for both, `chatcube_relay/database.py` has what differs). Each step
runs in a transaction of its own that also records its number, so a step that
fails leaves the database as it was, at the version before, and the relay
does not start. A database written by a newer relay is refused rather than
used: run that relay, or a newer one.

| Version | Relay | What it adds |
|---|---|---|
| 1 | 1.0 | accounts, sessions, contacts, groups, the offline queue |
| 2 | 1.1 | the owner's e-mail address and phone number |
| 4 | 1.5 | public groups and descriptions: the `public` mark on a group (every existing group stays private), its `description` (empty), and `group_bans`, whom an owner blocked |
| 5 | 1.6 | a group's `revision` (every existing group starts at 1) |
| 6 | 1.7 | when a user was last online (`last_seen`, 0 for every existing user until they next connect) and whether others are told (`share_last_seen`, on) |
| 7 | 1.8 | whether a contact is `accepted` (every existing one is), whether a client knows requests, the `blocks`, and the signed member lists (`group_log`) |
| 8 | 1.9 | the keys others begin a session with (`prekeys`) |
| 9 | 1.10 | the devices of an ID: the list's entries (`device_log`), each device it named (`devices`), and how far the list is (`device_seq`, `device_head` on a user) |
| 10 | 1.11 | everything per device: a sign-in's `device` (all sign-ins from before end), `prekeys` by user and device (those from before are dropped), the queue's `device` (what waited before is the main device's) |
| 11 | 1.12 | what the owner sees of a device: its `name`, and when it was last connected (`last_seen` on `devices`) |
| 12 | 1.13 | a device its owner had logged out (`logged_out_at`, `logged_out_by` on `devices`), and what an e-mailed link is about (`detail` on `links`) |
| 13 | 1.14 | the authenticator whose code confirms a logout (`authenticators`: its key, sealed, and the half minute of the last code taken) |
| 14 | 1.16 | whether the last code for the phone number could not be sent (`phone_code_failed` on `recovery`) |
| 15 | 1.16 | whether the last link for the e-mail address could not be sent (`email_link_failed` on `recovery`) |
| 16 | 1.17 | whether a recovery was started with the ID's key (`by_key` on `recoveries`) |
| 17 | 1.18 | the version of the terms an owner accepted (`terms`, `terms_at`) and whether the operator blocked the ID (`suspended_at`, `suspended_why`); a group taken off the public list or closed (`state`, `closed_why`); the IDs that were deleted (`deleted_ids`); the `reports` |
| 18 | 1.19 | the paid plan of an ID (`plans`: which account, paid until when); a recovery by the link texted to the phone (`channel`, `release_at`, `cancelled_at` on `recoveries`) |
| 3 | 1.2 | whether each is confirmed (`email_verified`, `phone_verified`, both starting unconfirmed - also what 1.1 kept), the confirmation and recovery links, the phone's codes, the recovery copies, recoveries under way, and the send counts behind the rate limits |

Relays before 1.2 did not record a version: their databases are recognised
by their tables (no `recovery` table: version 1) and brought forward with
their data. Take a copy of the file before upgrading all the same - after
the upgrade, the older relay refuses it (`deploy/update.sh` does that). To
change the schema, append a migration; never edit one that has shipped.

The indexes that keep a relay quick at any size (`INDEXES` in `database.py`)
are no part of the version: a start that finds one missing makes it. The
first start of 1.21.0 on a large database therefore takes longer, once.

A PostgreSQL server that is restarted - a system update does that - is no
reason to restart the relay: it connects again with the next question. While
the server is away, the relay answers `503 unavailable`, and what a client
sends then is sent again. At a start the relay waits up to a minute for the
server to be there.

### Moving to PostgreSQL

On a server set up as *Updating a running relay* describes, once
`deploy/update.sh` has installed 1.21.0 or later:

```bash
sudo Server/ChatCubeRelay/deploy/to-postgres.sh
```

It installs PostgreSQL when there is none (Debian and Ubuntu), makes the
database `chatcube_relay` and a login for the user the relay runs as - no
password: the server knows the user -, stops the relay, carries its data
over, writes the new address into the settings and starts the relay again.
Every row is read back from the server and compared before anything is
switched, and when a step fails the settings are put back and the relay runs
on its file as before. Sessions, contacts, groups and what waits for someone
who is away all go over, so nobody signs in again. The file is only read:
delete it when the relay has run on PostgreSQL for a while. The relay's
folders and user are given as for `update.sh`.

A database that is there already, on this server or another, is named instead
(it must be empty, in UTF-8, and belong to the login in the address):

```bash
sudo CHATCUBE_RELAY_POSTGRES='postgresql://relay@db.example.org/chatcube_relay?sslmode=require' \
     Server/ChatCubeRelay/deploy/to-postgres.sh
```

A password goes into the relay user's `~/.pgpass` rather than into the
address, which other users of the server can see while a script runs. The move
alone, for another layout: stop the relay, then `python -m
chatcube_relay.transfer relay.sqlite3 postgresql://...`.

A new relay needs no move: give it the address of an empty database.

From then on the data is not in one file any more. `deploy/update.sh` backs it
up before every update as before (`relay.dump` in the backup's folder); a copy
each night is a line in the relay user's crontab (`sudo crontab -u
chatcube-relay -e`), one for each day of the week. Keep a copy on another
machine too: a disk that fails takes both.

```bash
15 3 * * * umask 077; mkdir -p ~/nightly; pg_dump -Fc -Z1 'postgresql:///chatcube_relay?host=/var/run/postgresql' > ~/nightly/$(date +\%u).dump
```

`pg_restore --clean --if-exists --no-owner -d 'postgresql:///chatcube_relay?host=/var/run/postgresql' FILE`
puts one back, with the relay stopped.

**How much it holds.** Measured on 2026-12-31 with PostgreSQL 16 as it is
installed, on 4 cores, with ten million IDs (each with a confirmed address, a
device and a session), ten million messages waiting, about ten million
contacts and half a million groups, some 25 GB: finding an ID, its contacts,
its groups or what waits for it, and keeping a message each take less than a
millisecond, because none of the tables that grow with the IDs is read whole.
The slowest was the list of public groups, 30 ms with 5,000 of them. 400,000
messages past their time are deleted in about a second, during which others
wait less than 10 ms. A backup takes a minute and a half, moving a million
IDs from the file about a minute.

That is what is stored, not who is connected at once. The relay itself is one
process: there it answered between 630 and 780 requests a second, and the
780 are those that ask the database nothing - so it is the process, not the
database, that decides how many people one relay serves at a time.

## Running it

```bash
cd Server/ChatCubeRelay
python3 -m venv .venv && .venv/bin/pip install -e '.[test]'
.venv/bin/python -m pytest -q          # the test suite
# the same tests on a PostgreSQL server (in schemas of their own, dropped afterwards):
CHATCUBE_RELAY_TEST_POSTGRES=postgresql:///relaytest .venv/bin/python -m pytest -q
CHATCUBE_RELAY_DB=/tmp/relay.sqlite3 .venv/bin/chatcube-relay   # http://127.0.0.1:8790
```

Settings come from the environment (`.env.example` lists them). Deployment:
`deploy/chatcube-relay.service` (systemd), `deploy/to-postgres.sh` (its data
on a PostgreSQL server: *Moving to PostgreSQL*), `deploy/nginx.conf` (TLS and the
WebSocket upgrade in front of it), `deploy/turnserver.conf` (coturn, sharing
`CHATCUBE_RELAY_TURN_SECRET`).

### Updating a running relay

1.19.0 asks a puzzle for a new ID once a network has had three in an hour
(*UltraShield*). A ChatCube from before the puzzle (ChatCube Direct before
0.22.0) cannot solve it and says so in the
relay's words; where many people make their IDs from one address with older
ChatCubes - a classroom - set `CHATCUBE_RELAY_REGISTER_PUZZLE=off` until they
have updated. It needs no change to the database.

**1.19.0 stops confirming phone numbers until it is told whose plans count.**
Set `CHATCUBE_RELAY_PLAN_ISSUER` to the store's account address before the
update, or a relay that texted codes texts none afterwards (it says so at its
start). Numbers confirmed before stay confirmed. It adds schema version 18,
and with it a recovery by the phone number (*By the phone number*), which
needs a ChatCube that asks for one; an older ChatCube sends a phone number
with the profile as before, and it is kept unconfirmed.

Deleting an ID, reporting on ChatCube's own network and the terms of service
remembered for an owner's other devices need relay 1.18.0 (it adds schema
version 17): with an older one ChatCube says so ("This relay cannot delete an
ID yet - it needs ChatCube relay 1.18.0 or later"), offers no report, and
keeps the accepted terms on the device alone.

Becoming the main device of an ID on a computer that has its key, with
recovery off, needs relay 1.17.0 (*With the ID's key*; it adds schema version
16). An older relay takes the same request for a recovery with the address
alone, and e-mails a link only when the ID has recovery on.
The history going from one of an owner's devices to another when the two
are not on one local network needs relay 1.15.0: it passes the signalling
for their direct link (the history itself never goes through the relay).
With an older relay ChatCube brings the history over the local network
only. 1.15.0 also says at sign-in how long it keeps a message for a device
that is away (`keeps_seconds`), so that a device which was away for longer
asks the ID's other devices for what it missed. It changes nothing in the
database.
A linked device making a group, or changing who is in one, needs relay
1.14.0 ("This relay takes a group's changes from your main device only - it
needs ChatCube relay 1.14.0 or later"), and so does a logout confirmed by
an authenticator's code ("This relay keeps no authenticator for logging a
device out - it needs ChatCube relay 1.14.0 or later, set up for account
recovery"; 1.14.0 adds schema version 13). The main device makes and
changes groups with any relay, and everything else of ChatCube on several
devices - links between devices, the local network, calls on every device -
needs no relay newer than 1.13.0.
Logging a device out needs relay 1.13.0 ("This relay cannot log a device
out yet - it needs ChatCube relay 1.13.0 or later"), and so does a device
learning at once that it was removed: with an older relay it is told "This
device is no longer one of this ChatCube ID's devices" and keeps what it
has. Removing a device, signing one out and the spare key work with 1.12.0.
Linking a device needs relay 1.12.0 ("This relay cannot link devices yet -
it needs ChatCube relay 1.12.0 or later").
A ChatCube that signs in as a device needs relay 1.11.0: at an older one it
says "This relay is older than this ChatCube - it needs ChatCube relay 1.11.0
or later", and signs nobody in. (Among the relays before that, a ChatCube
newer than its relay worked, and what needed the newer relay said
so instead of happening: renaming a group needs 1.3.0 (and, with an older
relay than 1.4.0, the person added sees the chat only once the adder writes; public groups need 1.5.0; before 1.6.0 a group carries no revision, and a
name just changed can show its old value for a moment; when someone was last
online, and the switch that hides it, need 1.7.0; before 1.8.0 the relay
holds back nothing of a stranger's - ChatCube still asks its owner - and a
group's member list is the relay's word, which ChatCube marks in the chat
whenever someone appears in it; before 1.9.0 a first message, and the first
after one side lost its record, has no forward secrecy; before 1.10.0 an
ID's device list is kept on its devices alone), and an older relay
answers ChatCube with `405 Method Not Allowed`, which ChatCube shows as "This
relay cannot rename groups yet - it needs ChatCube relay 1.3.0 or later".) On
the server, with the layout of `deploy/chatcube-relay.service`:

```bash
curl -s https://relay.example.org/healthz          # {"status":"ok","version":"1.3.0"}
sudo systemctl stop chatcube-relay
# The database first: an upgrade migrates it, and the older relay then refuses it.
sudo cp /var/lib/chatcube-relay/relay.sqlite3 /var/lib/chatcube-relay/relay.sqlite3.bak
# This directory's new code into /opt/chatcube-relay (a checkout: git pull;
# a copy: rsync -a --exclude .venv Server/ChatCubeRelay/ /opt/chatcube-relay/)
sudo -u chatcube-relay /opt/chatcube-relay/.venv/bin/pip install -e /opt/chatcube-relay
sudo systemctl start chatcube-relay
curl -s https://relay.example.org/healthz          # {"status":"ok","version":"1.21.0","database":"sqlite","calls":{"stun":true,"turn":true}}
```

(The database is whatever `CHATCUBE_RELAY_DB` names in
`/etc/chatcube-relay.env`; one on PostgreSQL is copied with `pg_dump`, see
*Moving to PostgreSQL*.) Clients stay signed in across the restart: their
sessions are in the database, and they reconnect by themselves.

`deploy/update.sh` does all of that in one go and safely: it backs up the
database and the installed code (into `/home/chatcube-relay/backups`, the
last five kept), installs the code it is given, restarts the relay and asks
it for its version - and when the relay does not come back with the new
version, it puts the previous code and database back and starts that again
(exit 1). Run on the same version, it does nothing, and when it does not find
the database it changes nothing and says where it looked.

```bash
sudo Server/ChatCubeRelay/deploy/update.sh /path/to/Server/ChatCubeRelay
```

Unless it is told otherwise, the script expects the layout of the live
server, which is not the one of `deploy/chatcube-relay.service`:

| | Setting | `update.sh`, `to-postgres.sh` and `moderate.sh` | `chatcube-relay.service` |
|---|---|---|---|
| the installed code | `CHATCUBE_RELAY_HOME` | `/home/chatcube-relay/ChatCubeRelay` | `/opt/chatcube-relay` |
| the settings | `CHATCUBE_RELAY_ENV_FILE` | `/home/chatcube-relay/conf/.env` | `/etc/chatcube-relay.env` |
| the database | `CHATCUBE_RELAY_DB` in the settings (a path, or a `postgresql://` address) | `/home/chatcube-relay/data/relay.sqlite3`, when they name none | `/var/lib/chatcube-relay/relay.sqlite3` (`.env.example`) |
| the backups | `CHATCUBE_RELAY_BACKUPS` | `/home/chatcube-relay/backups` | none of its own |

Another layout is given with the first two and the backups' folder. sudo
clears the environment, so they go on its command line - for the service
file's layout:

```bash
sudo CHATCUBE_RELAY_HOME=/opt/chatcube-relay \
     CHATCUBE_RELAY_ENV_FILE=/etc/chatcube-relay.env \
     CHATCUBE_RELAY_BACKUPS=/var/lib/chatcube-relay/backups \
     Server/ChatCubeRelay/deploy/update.sh /path/to/Server/ChatCubeRelay
```

The other settings are `CHATCUBE_RELAY_USER`, `CHATCUBE_RELAY_SERVICE`,
`CHATCUBE_KEEP_BACKUPS`, `CHATCUBE_SYSTEMCTL`, `CHATCUBE_RUN_AS` and
`CHATCUBE_FORCE=1` (install even the version that runs) - the defaults and
what each is for are at the top of the script.
Before update.sh 0.2.0 they had no prefix (`RELAY_HOME`, `KEEP_BACKUPS`, ...);
an old name is still read when the new one is not set, and the script warns.

### Deploying from CI

The `ChatCube relay` workflow tests every change to this directory, and on
`main` - or started by hand, *Actions > ChatCube relay > Run workflow* -
copies the tested sources to the live server over SSH, into
`~/chatcube-relay-src` of the deploy user (the previous copy replaced whole),
and does nothing more. Installing them is the operator's: logged in on the
server, they run the copy's own `update.sh` with their own rights,

```bash
src=/home/relay-deploy/chatcube-relay-src
sudo "$src/deploy/update.sh" "$src"
```

and the job's summary says which version it copied. So the deploy user
needs no root rights and no sudo rule. Until the secrets below are set the
job fails at its first step, naming the secrets it cannot see, and nothing
is touched (in a fork, which has no server, it only says so). Its GitHub
environment, `chatcube-relay`, can be given a required reviewer (*Settings >
Environments*) so a copy waits for a click.

Once, on the server:

```bash
sudo useradd --create-home --shell /bin/bash relay-deploy
sudo -u relay-deploy mkdir -m 700 /home/relay-deploy/.ssh
# The public half of a key made for this alone (ssh-keygen -t ed25519 -N "" -f relay_deploy):
echo 'ssh-ed25519 AAAA... relay-deploy' | sudo -u relay-deploy tee /home/relay-deploy/.ssh/authorized_keys
```

The deploy user can change what lands in its folder, `update.sh` included,
so read what you are about to run as root.

In the repository's *Settings > Secrets and variables > Actions* (or the
`chatcube-relay` environment's secrets):

| Secret | |
|---|---|
| `CHATCUBE_RELAY_SSH_HOST` | the server's host name |
| `CHATCUBE_RELAY_SSH_USER` | `relay-deploy` |
| `CHATCUBE_RELAY_SSH_KEY` | the private half of that key |
| `CHATCUBE_RELAY_SSH_KNOWN_HOSTS` | `ssh-keyscan <host>` - checked against the server's own key first; the job never trusts a host key it has not been given. With SSH on another port, `ssh-keyscan -p <port> <host>`: its lines name the host as `[host]:port`, which is what ssh looks for there |
| `CHATCUBE_RELAY_SSH_PORT` | optional: the server's SSH port, when it is not 22. A port is no secret, so it may be an Actions variable instead (the secret wins when both are set) |

Give ChatCube the relay's `https://` address. A bare host is taken as
`https://`, and an `http://` address that the server redirects to `https://`
(the usual port-80 block in nginx) is followed and the new address kept -
but going straight there saves the detour on every start.

A relay with a self-signed certificate is trusted by key in ChatCube
(UltraNet's `pinnedPublicKey`), never by switching verification off.
