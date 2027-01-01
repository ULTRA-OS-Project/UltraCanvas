# Privacy declaration — ChatCube

**Version 0.2 (draft for legal review) · 30 December 2026**

This declaration explains what personal data the messenger **ChatCube**
processes, where that happens, who receives it and why, and what rights you
have under the General Data Protection Regulation (GDPR). It covers two
things:

- the **ChatCube application** on Linux, Windows, macOS, Android, iPhone, iPad
  and ULTRA OS; and
- the **ChatCube relay** at `relay-chatcube.ultraos.eu`, the server ULTRA OS
  Development GmbH runs for it.

It is published at www.ultraos.eu. It does not cover the website itself, other
ULTRA OS applications, your ULTRA OS account and the ULTRA OS Cloud, the other
messengers you can connect to ChatCube, or a relay somebody else runs; each of
those has a declaration of its own. The rules for using ChatCube are in the
terms of service.

> **Review status.** This text was drafted from the source code and
> documentation of ChatCube 0.1.96 and its relay 1.18.0. The items in square
> brackets (`[…]`) must be filled in, and the whole text must be reviewed by a
> lawyer before it is published. The open questions are listed in
> the project's repository (Docs/Legal/Terms/README.md).

## 1. Who is responsible

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Germany

E-mail: [privacy@ultraos.eu]  
Managing director(s): […]  
Commercial register: […]  
Data protection officer: [name and contact, or "none, because none is
required" - confirm in legal review]

## 2. The short version

- **We cannot read your messages.** Messages, pictures, files and calls
  between ChatCube users are encrypted on the sender's device and decrypted on
  the recipient's. Our relay passes on what it cannot open.
- **Our relay does know some things about you**: the name you choose, your
  e-mail address and phone number, your contacts, your groups with their names
  and descriptions, your devices, and who a waiting message is from and for.
  Section 4 lists all of it.
- Your chats are stored **on your own devices**. A message waits on the relay
  only until your device has fetched it, for 30 days at most.
- **One exception to "we cannot read"**: if you turn on *account recovery*,
  the relay keeps a copy of your key which we could technically open. It is
  off until you turn it on.
- **Somebody who received a message from you can report it.** Then its text
  reaches us, from their device (4.8).
- ChatCube shows **no advertising**, sends us **no usage statistics, crash
  reports or telemetry**, and we do not sell your data or build profiles.
- If you connect **other messengers** (Telegram, Matrix, Signal and others),
  ChatCube talks to them directly. Those chats do not pass through us.
- A few functions contact **other servers**, such as OpenStreetMap for maps.
  Section 5 lists each one with its setting.
- ChatCube and its relay are open-source software. Anyone can check these
  statements against the source code.

## 3. What ChatCube stores on your device

Everything below is in ChatCube's data folder: `~/.local/share/ChatCube` on
Linux, `%APPDATA%\ChatCube` on Windows, `~/Library/Application Support/ChatCube`
on macOS, and the application's private storage on Android, iPhone and iPad.
The Mac App Store version keeps it in its own container.

| Data | What it is | Where, and how it is protected |
|---|---|---|
| Your keys | The key of your ChatCube ID, the key of this device, your e-mail address and phone number, the secret of your sign-in authenticator, and the key your chats are encrypted with | `direct/direct.vault`, encrypted (see 3.1) |
| Chats and contacts | Your ChatCube contacts, groups, messages, and messages waiting to be sent | `direct/direct.sqlite3`, encrypted with a key from the vault |
| Received files | The pictures, videos, voice messages and files your ChatCube contacts sent you | `direct/media`, **not encrypted**, so that other programs can open them |
| Profile pictures | Yours and your contacts' | `direct/pictures`, not encrypted |
| Start settings | Your display name, the name of this device, the address of the relay, whether a sign-in code is asked for | `direct/direct.json`, not encrypted |
| Other messengers | For each one you connect: the sign-in (a password, token or key), and what the messenger's own software stores | A folder for each messenger; the sign-ins are in an encrypted vault, Telegram's message database is encrypted |
| ULTRA OS Cloud | The sign-in to your cloud storage, if you use it | `cloud/`, with the tokens in an encrypted vault |
| Cache | Copies of recent chats and your drafts (encrypted; none are kept while a password or an authenticator protects your ID), and files and pictures fetched from other messengers, pasted, recorded or cropped | `cache/` |
| Preferences | Your settings, and which chats you pinned, muted or marked unread | `settings.json` in the settings folder (`~/.config/UltraCanvas/ChatCube`, `%APPDATA%\UltraCanvas\ChatCube`, `~/Library/Application Support/UltraCanvas/ChatCube`) |
| Translation languages | The language models you downloaded (see 5.4) | On your device, until you remove them in the settings |
| Logs | The log of Telegram's software library, if you use Telegram; a log of ChatCube itself only when you start it with `--debug` or `--log` | `telegram/tdlib.log`; the file you name |
| Crash dump (Windows only) | If ChatCube crashes, Windows' memory image of the program at that moment. It can contain parts of open chats. It stays on your device unless you send it to someone yourself | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

### 3.1 How this data is protected

The vault is an encrypted file (key derived with Argon2id, content encrypted
with XChaCha20-Poly1305). It opens in one of two ways:

- **with a password you choose** (*Edit profile*). Nobody can open the vault
  without it, and nobody, including us, can recover it for you; or
- **without a password**, with a key file beside it that only your user
  account on the device can read. Whoever can read the whole data folder can
  then open the vault as well.

A sign-in code from an authenticator application keeps others out of ChatCube
on your device; only a password encrypts your key against someone who has the
files. We recommend a password on any device other people can get at.

### 3.2 Who can read this data

You, and anyone with access to your user account on the device or to a backup
of the data folder - with a password set, only someone who also knows it, apart
from the files listed above as not encrypted. If you link several devices,
your chats are copied directly between them, encrypted; they do not go through
the relay.

Deleting a chat removes it from your device; your contact keeps their copy.
*Delete for everyone* asks the other devices to delete a message too. It
cannot reach a copy somebody has saved elsewhere, or a device that never
connects again.

### 3.3 Our role

What happens on your device happens under your control and for your own
purposes. For it, ULTRA OS Development GmbH is **not the controller** within
the meaning of Art. 4(7) GDPR; we describe it for transparency. For what
reaches our relay **we are the controller**; section 4 is about that.

## 4. What our relay receives and stores

The relay does what two devices cannot do for each other over the internet: it
says who a ChatCube ID belongs to, whether your contacts are online, sets up
direct connections and calls, and keeps a message for someone who is offline.

ChatCube uses our relay unless you enter another one, or none, in *Settings >
Networks > Relay* before your ID is made. Without a relay, ChatCube works on
your local network alone, and nothing in this section applies.

### 4.1 Your account

| Data | Why the relay has it | How long |
|---|---|---|
| Your ChatCube ID, the public key it is made from, and when it was made | They identify you; the signature of the key signs you in instead of a password | While your ID exists |
| Display name | Shown to people you write to and to members of your groups. It need not be your real name | While your ID exists; you can change it |
| E-mail address, and whether it is confirmed | To confirm it, to recover your ID, and to tell you about recoveries and devices logged out. Nobody else is shown it | Until you change it or your ID is deleted |
| Phone number, and whether it is confirmed | ChatCube asks for it when you create an ID, as a second way to reach you about your account. At present the relay only confirms it with a code; recovery itself works by e-mail. Nobody else is shown it | Until you change it or your ID is deleted |
| Your devices: a key and an identifier for each, when it was added or removed, the name you gave it, when it was last connected, and whether it was logged out and by which device | So that messages reach all your devices and you can manage them. Names and times are shown to you alone | The signed list of devices stays while your ID exists, removed devices included |
| Sign-ins | A fingerprint (hash) of the token of each signed-in device | 30 days, or until you sign out |
| Public keys for new conversations | Others need them to send you an encrypted first message while you are offline | Until replaced (weekly) or the device is removed |
| Which version of the terms of service you accepted, and when | To know what was agreed on, and to ask you about a newer version | While your ID exists |
| Whether we blocked your ID, since when and why | To carry out the block and to tell you the reason (terms of service, section 8) | Until we lift the block or your ID is deleted |
| When you were last online | Shown to the contacts you accepted and to members of private groups you share | Replaced each time you are online. Turned off in *Settings > Messages > Last online*, it is deleted and no longer kept for others; the time in your own list of devices remains |

### 4.2 Your contacts, groups and messages

| Data | Why the relay has it | How long |
|---|---|---|
| Your contacts: who you added, who asked you, who accepted, and when | To show you who is there, and to hold back strangers until you accept them | Until you remove the contact or your ID is deleted |
| Whom you blocked | To let nothing of theirs reach you. They are not told | Until you unblock them |
| Groups: name, description, owner, members, whether the group is public, whom its owner blocked, and the signed list of who joined, was added or left | To deliver messages to the members and to show that nobody was added secretly. **Group names and descriptions are not encrypted** | Without a time limit at present, also after the last member has left [decide: when an empty group is deleted], except that a group which is empty because its last member deleted their ID goes with that ID; see 7.2 for what stays after you leave |
| Messages that cannot be delivered at once, and messages to groups: the encrypted content, the sender, the receiving device, the conversation or group, a message number, and the time | To deliver them. The content is **end-to-end encrypted; we cannot read it**. It includes files up to 64 MB, sent in encrypted parts | Until your device has fetched them, 30 days at most |
| Signals for calls and direct connections (4.4), and "is typing" | Passed on to the other person | Not stored |
| Counters against misuse: how often you wrote to people who have not accepted you, and how many links or codes were requested, by ID, e-mail address or network address | To limit spam and attacks | 24 hours |

When both people are online, messages between two people normally travel
directly between their devices and do not pass through the relay.

### 4.3 Account recovery and logging out a device

- **Recovery** (*Edit profile > Getting this ID back*) is **off until you turn
  it on**. The relay then keeps a copy of the key of your ChatCube ID,
  encrypted with a key of ours. **For this copy we hold the means to decrypt
  it**; whoever has your key can act as you. We use it only to give your ID
  back to you after you confirm through the link e-mailed to your address.
  Turning recovery off deletes the copy.
- **A recovery under way** is kept for 30 minutes: which ID it is for and the
  network address it was started from. Links are stored only as fingerprints
  and are deleted once they are used or expired.
- **An authenticator for logging out devices**: if you register one, the relay
  keeps its secret, encrypted with the same key of ours, because it has to
  check the codes. You can remove it at any time.

### 4.4 Calls and direct connections

For a call, a direct message or a file, the two devices try to connect to each
other directly. For that they exchange their network addresses through the
relay. This means:

- **People you have accepted as a contact can learn your IP address**, and you
  can learn theirs. From an IP address one can estimate a rough location and
  the internet provider. Someone you have not accepted cannot start such a
  connection.
- To find out its own address, a device asks our STUN server; if no direct
  path exists, the encrypted call goes through our TURN server
  ([host name]). That server sees the IP addresses of both sides, the time and
  the amount of data, but not the content, and it stores [nothing - confirm
  the logging of the server].

### 4.5 Connection logs

Like any server, the relay and the web server in front of it write a log: your
IP address, the time, and the address of the request. That address can contain
a ChatCube ID (for example the one you looked up), a group's number, or the
one-time code of a link we e-mailed you. The log also notes failed e-mails and
SMS, with the address or number masked. It never contains message content.
**Purpose:** to run the service securely and find faults. **Kept for:**
[a short period - confirm the setting of the server; traffic data must in
principle be deleted as soon as the connection has ended, § 9 TDDDG].

### 4.6 E-mails and SMS

We send you only messages about your account: the link that confirms your
address, recovery links, links for logging out a device or deleting your ID, notices that
one of these has happened, what we decided about a report of yours, the reason
if we block your ID or close your group, and by SMS the code that confirms your phone number. We
send no newsletters or advertising this way.

### 4.7 Who can see what

| Who | What |
|---|---|
| Anyone who has your ChatCube ID and is signed in to the relay | Your display name, your public key and your main device's key. They can send you a request |
| Someone you accepted | Also whether you are online, when you last were (unless turned off), your profile picture, your list of devices without their names, and your IP address when a direct connection is made |
| Members of a private group you share | Your display name, whether you are online and when you last were, your list of devices |
| Anyone signed in to the relay | For a **public group**: its name, description, owner, number of members, and the signed list of its members. **If you join a public group, others can see that you are in it.** Its members also see your display name and your list of devices |
| Us | What this section 4 lists - not the content of your messages, files or calls, except the text of messages somebody reports to us (4.8) |

Your profile picture is sent to your contacts end-to-end encrypted. The relay
does not have it.

### 4.8 Purposes and legal bases

- **Providing ChatCube** (4.1 to 4.4 and 4.6): the contract with you, the
  terms of service (Art. 6(1)(b) GDPR). Recovery and an authenticator for
  logouts are part of it only when you turn them on.
- **Security, faults, and limits against spam and attacks** (counters in 4.2,
  logs in 4.5): our legitimate interest in a service that works and is not
  misused (Art. 6(1)(f) GDPR).
- **Handling reports of illegal content or misuse** (terms of service, section
  8): who reported whom or which group, when and for what reason, what the
  reporter wrote, **the text, sender and time of the messages the reporter chose
  to send with it** - never pictures or files -, and our decision. So a message
  you wrote can reach us when somebody who received it reports it. Legal basis:
  our legal obligations and our legitimate interest in stopping misuse
  (Art. 6(1)(c) and (f) GDPR). Kept until we have decided, and for 180 days after
  that [confirm the period]; reports by e-mail for [period].
- **Legal obligations**, such as a lawful order of an authority or court
  (Art. 6(1)(c) GDPR). We can hand over only what we have; we do not have the
  content of your messages.
- ChatCube is a telecommunications service. The secrecy of telecommunications
  (§ 3 of the German TDDDG) and the rules for traffic data (§§ 9 ff. TDDDG)
  apply as well [confirm in legal review].

You need to give a name, an e-mail address and a phone number in the
application to create an ID on our relay. No law requires you to; without
them you cannot use ChatCube with our relay.

There is no automated decision-making and no profiling (Art. 22 GDPR).

### 4.9 Who processes data for us, and where

| Service | Processor | Place |
|---|---|---|
| Hosting of the relay, STUN and TURN server | [name, address] | [Germany / EU] |
| Sending e-mails | [name, address] | [EU] |
| Sending SMS (your phone number and the code) | [BudgetSMS - name, address] | [country; for a country outside the EU, the safeguard] |

They act on our instructions under a contract (Art. 28 GDPR). We pass your
data to nobody else, unless the law obliges us to.

Before each update of the relay's software we make a copy of its database, and
keep the last five of these copies [and further backups: …]. Deleted data can
remain in them until they are replaced, after [period] at the latest.

### 4.10 A relay of somebody else

If you enter another relay in the settings, whoever runs it receives the data
described in this section and is the controller for it. We receive none of it.

## 5. Other servers ChatCube contacts, and why

### 5.1 Other messengers you connect

ChatCube can show the chats of other messengers beside its own. It connects
from your device straight to the messenger, with your account there.
**Neither the chats nor your sign-in pass through our servers.**

| Messenger | Who receives your data | What you sign in with |
|---|---|---|
| Telegram | Telegram (the operator Telegram names in its own privacy policy) | Your phone number and a code, or a QR code |
| Matrix | The operator of your homeserver, and the servers of the people you write to | User name and password |
| Mastodon | The operator of your server, and the servers of the people you write to | The server's page in your browser |
| Mattermost, Zulip | The operator of the server you enter | User name or e-mail address, and password |
| Signal | Signal Messenger LLC, through the program signal-cli on your computer | A QR code scanned with your phone |
| XMPP | The operator of your server, and the servers of the people you write to | Address and password |
| IRC | The operator of the network you enter, and everyone in the channel | Nickname, and a password if it is registered |

Each receives your messages, the usual account data, and your IP address, and
is the controller for them under its own privacy policy. Only Signal and
encrypted Matrix rooms are end-to-end encrypted in ChatCube; with the others
the operator can read your messages. Telegram is also told the kind of device
and the version of ChatCube, as it is by its own applications.

To sign in to Telegram, ChatCube asks our relay for the identification of the
application (not of you) that Telegram requires. The relay thereby learns that
your ID asked for it, and nothing about your Telegram account.

**Legal basis:** you ask for this by connecting the messenger (Art. 6(1)(b)
GDPR). **Setting:** each messenger is connected and signed out separately;
none is connected at the start.

### 5.2 Maps and places (OpenStreetMap)

- **A message with a place shows a small map.** To draw it, ChatCube loads map
  pictures from `tile.openstreetmap.org` **as soon as the message is on your
  screen, also when somebody else sent it**. The server learns your IP address
  and which area of the map you are looking at - for a place someone shared,
  roughly that place.
- **Insert a location** sends what you type into the search, or the point you
  click on the map, to `nominatim.openstreetmap.org`, together with the
  language of the application.
- **My position** asks your operating system for your position, only when you
  press it. The system may use services of its own for that (its settings and
  privacy policy apply) and may ask you first. ChatCube then looks up the
  position's address at the same OpenStreetMap server and puts it into the
  message; it is sent to nobody until you send the message.

**Recipient:** the OpenStreetMap Foundation, United Kingdom, for which the
European Commission has decided that data protection is adequate [confirm that
the decision is in force]. **Legal basis:** Art. 6(1)(b) GDPR for the
functions you use; Art. 6(1)(f) GDPR for showing a map you were sent.
**Setting:** there is currently none for the maps in messages.

### 5.3 Large files (ULTRA OS Cloud)

A file over 64 MB goes through the ULTRA OS Cloud, if you have signed in to it
in *Settings > Networks > Cloud storage*. ChatCube encrypts the file on your
device first. The storage receives encrypted data under a random name, your
account, the approximate size and the time; the key travels only in the
encrypted message. When your contact fetches the file, the storage learns
their IP address; they need no account.

The file stays in your storage until you delete its message for everyone, or
for as long as you set there. **Recipients:** ULTRA OS Development GmbH as the
operator of your ULTRA OS account, and for the encrypted files the provider of
the storage behind it, to which the devices connect directly [Cloudflare, Inc.,
USA (R2) - confirm the provider, the region and the safeguard for the USA].
What the account keeps and what happens when you buy a storage plan (order,
payment, invoice) is in the declaration of that service [link]. **Legal
basis:** Art. 6(1)(b) GDPR. **Setting:** *Settings > Networks > Cloud
storage*.

### 5.4 Translating messages

Translation is **off until you turn it on** (*Settings > Handling >
Translation*). Messages are translated **on your device**; their text is sent
to nobody. ChatCube has to download a language once, after asking you, from
`github.com` (GitHub, Inc., USA) or, if that fails, from `huggingface.co`
(Hugging Face, Inc., USA). The server learns your IP address and which
language file was asked for. **Legal basis:** your consent when ChatCube asks
(Art. 6(1)(a) GDPR). [Transfer to the USA: confirm the safeguard, for example
the EU-U.S. Data Privacy Framework.]

### 5.5 Your local network

If you tick *Also find people on this network*, or use ChatCube without a
relay, your device announces your **ChatCube ID, an identifier of the device
and your display name** on the local network, so that other ChatCubes there
find you. **Everyone on that network can see this** - think of it in a hotel
or a café. It does not leave the local network. **Setting:** off unless you
tick it when you create your ID or link a device; there is currently no setting
to change it later.

### 5.6 Links you click

A link in a message opens in your web browser, and from then on the browser's
and the website's privacy policies apply. ChatCube does not load previews of
links by itself.

### 5.7 Notifications

New messages and calls are shown through the notifications of your operating
system, with the sender and the beginning of the message. Depending on its
settings, the system may show them on a locked screen. ChatCube uses **no push
service** of Apple or Google at present. **Setting:** *Settings > Messages >
New messages* and *Settings > Calls and sounds > Incoming calls*.

### 5.8 Microphone, camera and screen

ChatCube uses the microphone, the camera or your screen only for what you
start: a call, a voice or video message, a screenshot, sharing your screen, or
a test in the settings. The other person sees everything in the part of the
screen you share.

### 5.9 A proxy

If you set a proxy in *Settings > Networks > Proxy*, connections go through it.
Its operator sees which servers you connect to and when, not the encrypted
content.

### 5.10 App stores

If you install ChatCube from an app store, the operator of the store handles
the download and updates under its own privacy policy, and may collect
diagnostic data according to your system's settings. We receive the statistics
the store gives every publisher; we cannot identify you from them.

## 6. What we do not do

We do not:

- read your messages, files or calls, or scan them on your device;
- show advertising, or use third-party advertising or tracking software;
- collect usage statistics, crash reports or telemetry;
- read your device's address book;
- sell your data, or use it to train artificial intelligence;
- create profiles about you.

## 7. Your rights

Under the GDPR you have the rights of access (Art. 15), rectification
(Art. 16), erasure (Art. 17), restriction of processing (Art. 18) and data
portability (Art. 20). You can withdraw a consent at any time with effect for
the future (Art. 7(3)).

**Right to object (Art. 21 GDPR): where we process data on the basis of our
legitimate interests, you can object at any time on grounds relating to your
particular situation.**

### 7.1 How to use them

- **On your device** you see, correct and delete your data yourself.
- **On the relay** you can change your name, e-mail address and phone number
  in *Edit profile*, remove contacts, leave groups, remove devices, turn
  recovery and *Last online* off, and delete your ID (7.2).
- For everything else write to [privacy@ultraos.eu], if possible from the
  confirmed e-mail address of your ID, and tell us your ChatCube ID. We have to
  be sure that the ID is yours and may ask you to confirm it. We answer within
  one month.

### 7.2 Deleting your ChatCube ID

You can delete it yourself at any time:

- in ChatCube on your main device: *Settings > Extras > Delete my ID*; or
- without the application, at <https://relay-chatcube.ultraos.eu/delete-id>: we
  send a link to the confirmed e-mail address of your ID.

If neither is possible, write to us as described above. Removing ChatCube from
your device does not delete your ID on the relay.

**Deleted on the relay at once:** your name, public key, e-mail address, phone
number, contacts, block list, devices, sign-ins, recovery copy, your membership
in groups, the messages waiting for you, and those of yours that were not
delivered yet. **On your devices** ChatCube deletes your key, your contacts and
your ChatCube chats as soon as each device is online; if you used the link in the
e-mail, each device tells you, and you delete them there with a button. Files you
saved elsewhere, the other messengers you connected, and your ULTRA OS account stay.

**What stays:**

- what you sent before, on the devices of the people who received it;
- the number of the deleted ID, when it was deleted, and the signature of its key
  for that, without a time limit: so nobody can take the ID over, and your other
  devices can check that it really was deleted;
- your ID's number as the owner of a group that still has other members;
- reports about you, for as long as section 4.8 says. In reports you made, your
  ID is removed.

The signed member lists of groups you were in keep the entries that name your
ID (a number without your name) for as long as the relay keeps the group: each
entry depends on the one before, and the members check with it that nobody was
added secretly [confirm in legal review].

We do not delete IDs that are no longer used by ourselves
[decide: a period after which unused IDs are deleted].

### 7.3 Complaints

You can complain to a supervisory authority (Art. 77 GDPR), for example at the
place where you live. For ChatCube as a telecommunications service this is, in
our view, the Bundesbeauftragte für den Datenschutz und die
Informationsfreiheit (§ 29 TDDDG), Graurheindorfer Straße 153, 53117 Bonn, Germany; for our
other processing the Landesbeauftragte für Datenschutz und
Informationsfreiheit Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213
Düsseldorf, Germany [confirm the division in legal review].

## 8. Children

ChatCube is not directed at children. Under the terms of service you must be
at least [16] years old to create a ChatCube ID. We do not check this; if we
learn that a younger child uses an ID on our relay, we delete it.

## 9. Changes to this declaration

We update this declaration whenever the data flows of ChatCube or its relay
change. The version and date at the top identify the current text; earlier
versions are available in the project's source repository. We tell you in the
application about changes that matter for you, together with the terms of service.
