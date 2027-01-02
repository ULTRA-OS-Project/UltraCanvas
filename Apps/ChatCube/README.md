# ChatCube

The ULTRA OS native messenger. Chat directly with the people you know -
end-to-end encrypted, peer to peer when both of you are online, through a
relay server when the other person is offline and for groups. Your ChatCube
ID is a key made on your computer; a password and an authenticator code
protect it when you want them to.

ChatCube is the window; the networks are UltraIM providers
([`Docs/Modules/UltraIM`](../../Docs/Modules/UltraIM/README.md)). This release
uses ChatCube Direct (`UltraCanvas/Plugins/UltraIM/direct`), Matrix
(`.../matrix`), Telegram (`.../telegram`), the direct messages of
Mastodon (`.../mastodon`), the team chats Mattermost (`.../mattermost`)
and Zulip (`.../zulip`), Signal (`.../signal`, through signal-cli), XMPP
(`.../xmpp`) and IRC (`.../irc`).
Plan and decisions: [`Docs/Research/ChatCubeDirectPlan.md`](../../Docs/Research/ChatCubeDirectPlan.md).
The first ChatCube draft, which this replaces, is kept under
[`Docs/ChatCube/v1-draft`](../../Docs/ChatCube/v1-draft/README.md).

ChatCube also builds for Android, from the same code: the networks are
linked into the app instead of loaded as modules, Telegram and Signal are
left out, and on a narrow window - a phone, or a desktop window made
narrower than 640 pixels - the chat list and the open chat take turns, with
a back arrow. Building, packaging and what is not there yet:
[`android/README.md`](android/README.md).

ChatCube also builds for iPad and iPhone, as `ChatCube.app`. As on Android,
the networks are linked into the app, and Telegram and Signal are left out.
How to build it, install it, and what is not there yet:
[`ios/README.md`](ios/README.md).

On a Mac ChatCube is in the `UltraCanvas` folder of the DMG, and it is
packaged for the Mac App Store as well (arm64), in the App Sandbox: macOS's
own open and save panels, the system's login item, no Signal and no *Edit in
UltraPaint*. The package, the secrets and the upload:
[`macos/README.md`](macos/README.md).

On a phone - an iPhone, an Android phone, or a window made narrower than 640
pixels - ChatCube has a phone layout: *Chats*, *Me*, *New chat* and
*Messengers* are pages with a back arrow, the chat's search is behind a
button, the composer keeps the emoji, the text and a microphone that turns
into Send, the rest is in the **+** sheet, and menus rise from the bottom as
sheets. Press and hold opens what a right click opens. *Settings* lists its
pages, and a page replaces the list. Before your first chat, *Chats* says
there is none yet and offers **Start a chat** (which opens *New chat*);
when the search or the messengers chosen hide every chat, it says that
instead.

The terms of service and the privacy declaration are drafts for legal review:
[`Docs/Legal/Terms`](../../Docs/Legal/Terms/README.md) (which also lists what the
program still needs before the terms can take effect) and
[`Docs/Legal/Privacy/ChatCube.md`](../../Docs/Legal/Privacy/ChatCube.md). A change
to what ChatCube stores, sends or contacts changes them in the same pull request.

## Using it

1. Start ChatCube and make your ChatCube ID, in four steps: type your name
   and press **Next**; read the terms of service and the privacy declaration
   (**Read** opens each, in English or German) and tick **I accept the terms
   of service**; tick the eight house rules, one by one - no sexual abuse of
   children, no violence, no racism, no drugs or weapons and so on, each with
   a sentence that says what it means; then type your e-mail address and your
   phone number (with `+` and the country code), choose how this computer signs
   you in (below), and press **Create my ChatCube ID**. **Back** goes to the
   step before; **Recover my ChatCube ID**, on the first step, gets back an ID
   made elsewhere. The relay keeps which version of the terms you accepted.
   When they change - from version 1.0 on; what ChatCube brings now is a draft
   - whoever has an ID is asked once, and can answer **Later**. The texts are
   those of `Docs/Legal`, compiled in.
   The relay is not asked for: it is a setting, *Settings > Networks >
   Relay*, `https://relay-chatcube.ultraos.eu` unless you change it (any
   ChatCube relay will do - `Server/ChatCubeRelay`). The e-mail
   address and the phone number are how you recover the account: they are
   kept in the encrypted key vault on your computer and on the relay, for you
   alone - your contacts see your name, never these. The relay e-mails you a
   link to confirm the address right away: open it, and the page that opens
   says it is confirmed. *Signing in on this
   computer* chooses what a start asks for:
   - **No password** - the start signs in by itself (the key is still
     encrypted on disk, with a key kept beside it);
   - **A password** - the key to your ID is encrypted with it (Argon2id,
     XChaCha20-Poly1305), so nobody can read the key without it, not even
     from a copy of the files; nobody can recover it for you either;
   - **A code from UltraAuthenticator** - the 6-digit code that
     UltraAuthenticator (or any authenticator app) shows: ChatCube shows a
     QR code to add it, and asks for a code at every start;
   - **Both** - the password, then the code. The strongest: the code alone
     keeps someone at your computer out of ChatCube, the password is what
     keeps the key unreadable.

   A protected ID asks at every start: the password, then the code, each on
   the sign-in card. Each code works once; after five wrong codes ChatCube
   waits 30 seconds before it takes another, twice as long after each
   further one. Without a password, later starts sign in by themselves.
   While ChatCube connects - at every start with an ID on the computer, and
   after *Create* or *Unlock* - a **Connecting** page of its own shows the
   relay it is reaching. **The relay cannot be reached?** That keeps you
   from nothing else: your chats open all the same, and the other messengers
   sign in as soon as your ID is open - after the password and the code,
   when it asks for them. Over the chats a notice says why ChatCube is not
   connected, with *Try again*; it also tries again by itself, after 15
   seconds and then less and less often, every five minutes in the end. You
   can read your ChatCube chats meanwhile, and what you write goes once it
   is connected. (Only when the ID itself cannot be opened does the
   Connecting page stay, says why and offers *Try again* and *Settings*.)
   **No relay?** Empty the field in *Settings > Networks > Relay* before
   your ID is made: ChatCube then works on your local network alone - the
   ChatCubes there find each other (mDNS) and talk directly. *Also find
   people on this network* does that next to a relay.
2. **Edit profile** - the person button beside your ID, or your picture at
   its left (the ChatCube logo until you set one) - changes your
   picture, name, e-mail address and phone number, and how signing in is
   protected. *Choose a picture* opens a picture, the crop window places it
   in the circle (drag it, zoom with the slider or the wheel), and *Use this
   picture* saves it at once - no *Save profile* needed, that button is for
   the fields under the picture - and sends it to all your contacts, end to
   end encrypted like a message: your relay never sees it. A contact you add later gets it too;
   *Remove* takes it away again everywhere. Your contacts' pictures appear
   in your chat list, at the head of the chat and beside their messages in
   a group. A picture that did not reach someone is checked for: each
   message says which picture its sender has, and a ChatCube that has an
   older one - or lost its file - asks for it and is sent it again. The
   picture is kept also when your relay is out of reach or refuses the
   e-mail address or phone number saved with it: the window then says so.
   The pictures - yours and your contacts' - are kept with ChatCube's data
   (`direct/pictures` in the data folder), not in its cache, so emptying the
   cache does not take them, and so are the photos, videos and files your
   ChatCube contacts sent you (`direct/media`): nobody else keeps a copy; in a group, someone's messages show the picture
   they have now. The phone number is taken as the relay takes it: `+`, the
   country code, 7 to 15 digits, 24 characters after the `+` at most.
   Changing the protection asks for what protects it now (the current
   password, the code UltraAuthenticator shows); a new authenticator is a QR
   code - UltraAuthenticator's *Add account* scans it from the screen, a
   phone's authenticator app from across the desk, or type the key shown
   beside it - proven with the first code it shows.

   **On a second device.** Your ChatCube ID can be used on several devices.
   On the new one, choose *Link this device to my ChatCube ID* under the
   sign-in card, give it a name ("Phone") and it shows a pairing code - and
   the same as a QR code. On the device your ID is on (your *main device*),
   open *Settings > Networks > Devices*, type the code and choose *Link a
   device* (your password or authenticator code is asked first, when sign-in
   is protected). Both devices then show a six-digit number: if it is the
   same on both, say so on both, and the new device signs in as you. If it
   is not the same, say no - somebody may be between the two.
   The new device receives your messages from then on - the earlier ones
   it copies from another of your devices when you say so (*Your earlier
   chats on a new device*, below) - and what you write on one device is on
   the others as yours. What
   you do to a chat is, too: read on one device, it is read on the others;
   a message you delete for yourself, a chat you delete and somebody you
   block are gone or blocked on all of them. Nobody else is told any of
   that - the person you chat with sees that you read their message, once,
   as before. Each
   device has a key of its own; your ID's key stays on the main device, the
   only one that links another. Every device connects directly to the
   devices of the people you chat with when both are online, and - with
   *Also find people on this network* ticked when it is linked - takes part
   on your local network: your own devices then find each other at home
   and pass what you write between them without the relay. A call to you
   rings on all your devices: answer on one and the others stop ringing
   (decline on one and they stop too), and you can call from any of them.
   A linked device makes groups and changes who is in them like the main
   one (with a relay older than 1.14 it tells you to do that on the main
   device). Your contacts see one
   line in their chat with you when you link a device; the name you gave it
   they never see. *Settings > Networks > Devices* lists your devices on
   each of them, and *Manage* beside a device is what you can do about it
   from the device you are at.

   **Your earlier chats on a new device.** Right after linking, the new
   device asks *Copy your chats to this device?* - *Everything*, *The last
   30 days* or *Not now*; later the same is under *Manage* beside the device
   you are at. The chats come from another of your devices, directly from
   device to device and never through the relay, so ChatCube has to be
   running on both; after a break it goes on by itself, and the status line
   says when no other device is there to give them. A message from before
   comes with its small preview; its file is fetched from another of your
   devices when you open it. A device that was switched off for longer than
   the relay keeps a message (30 days) fetches what it missed the same way,
   without being asked.
   What was written before a device was linked is yours to give. Your main
   device gives it unasked only in the first quarter of an hour after it
   linked that device - you stood at both. Later, or when another of your
   devices is the one that is asked, that device asks you first: *Let
   "Laptop" copy your earlier chats?*, with how far back it asks; the device
   that asked says that it waits for your answer there. *Allow* lets it copy
   them, from then on without another question; *Don't allow* tells it no,
   and it asks no more until you start the copy there again. Allow it only
   if you asked for it on that device a moment ago: a linked device in
   someone else's hands can then not fetch the chats from before it was
   linked - log such a device out (below). The same question is in *Manage*
   beside the device that asks, should you have closed it. What was written
   since a device was linked was sent to it anyway, and it is given that
   again without a question; a file of a message it has is fetched without
   one too.

   **Taking a device out.** On the main device, *Manage > Remove* takes a
   linked device off your ID: it receives nothing more, and is told so the
   moment it connects - it is then a ChatCube with no ID, and can be linked
   again. You are asked whether it should delete its chats too (a device in
   somebody else's hands will not; what was on it stays readable to them,
   nothing written afterwards is). On a linked device, *Manage > Sign out of
   this device* does the same from there, and needs no main device.

   **A device that is lost or stolen.** Away from your main device - or when
   the main device is the one that is gone - *Manage > Log out now* on any
   of your devices has another one logged out at your relay at once. You
   confirm it by a link the relay e-mails to your ID's address (give and
   confirm one in *Edit profile*; without it a device can only be removed
   on the main device); nothing is logged out before you open the link and
   press its button. When the relay could not send that e-mail, ChatCube says
   so (relay 1.16.1). The device is then let in no more and is sent nothing.
   Your main device lets it back in (*Manage > Let it back in*) or removes
   it for good; a main device that was logged out by mistake asks to be let
   back in itself (*Manage > Ask to be let back in*), which you confirm the
   same way.

   If your e-mail can be read on the very devices that might be stolen, the
   link protects little. On the main device, *Manage > Confirm device
   logouts with an authenticator* sets up an authenticator app instead
   (UltraAuthenticator, or the one on your phone): scan the code, type the
   six digits it shows, and from then on *Log out now* asks for the
   authenticator's code and logs the device out at once - no link is
   e-mailed any more. Keep that authenticator on a device you would still
   have if another one were lost. *Manage > Confirm device logouts by
   e-mail again* goes back. (Needs relay 1.14.)

   **If the main device is lost: the spare key.** Your ID's key is on the
   main device alone, so losing that device would lose the ID. Give one
   linked device a spare key while you have both: on the main device,
   *Manage > Keep a spare key on it* beside it. ChatCube draws a
   passphrase of six words, shows them once - write them down on paper, and
   keep the paper away from that device - and has you type them back. The
   linked device then keeps a copy of your ID's key that only those six
   words open; it cannot open it itself. Should the main device be lost,
   *Manage > Make this the main device* on that device asks for the six
   words and makes it the main device: the same ID, the same chats, and the
   device that was main is no device of your ID any more (should it turn up
   again, it is told so and can be linked like a new one). One device keeps
   the spare key; to move it, delete it there first (*Manage > Delete the
   spare key*). Whoever has that device **and** the six words has your ID -
   which is why ChatCube draws the words and takes none of your own.
   Recovery by your relay (below) is the other way back; both can be on.

   **Your e-mail address comes first.** A ChatCube ID chats once its e-mail
   address is confirmed: open the link in the e-mail your relay sent you.
   Until then ChatCube says so over the chats, with *Send again* for a new
   link and *Edit profile* to correct the address - and nothing is written,
   called, added or joined on ChatCube's own network. The other messengers
   work, what others send you arrives, and what you typed stays in the field.
   ChatCube goes on by itself the moment the link is opened, on this device
   or any other. It is the same after you change the address: the new one is
   to be confirmed too. (Relay 1.20.0, and only one that can send e-mail.)

   **Getting your ID back.** Your relay confirms the e-mail address by the
   link it e-mails there (under the field in Edit profile: *Check* once you
   have opened it, *Send again* for a new one) and, if it can send SMS, the
   phone number by a code it texts - type it under that field. **A phone
   number is confirmed only with a paid ULTRA OS Cloud plan** (relay 1.19.0):
   an SMS costs whoever runs the relay money, and a relay that texts a code
   to anybody is paid for by its operator to whoever asks often enough. Sign
   in to your ULTRA OS Cloud account in *Settings > Networks > Cloud storage*
   (on a computer; a phone cannot yet) and ChatCube shows the relay, each
   time Edit profile opens, a pass your account signs - that it pays for a
   plan, for this ChatCube ID, and nothing else about it. Until then the row
   under the number says what is missing, with *See the plans* when your
   account has none. One account stands for one ChatCube ID at a time, a
   plan that ends takes a confirmed number away from nobody, and the relay
   texts ten codes a month for one account at most. An e-mail
   or an SMS the relay could not send is said there, and in the status line
   after signing in: check the address or the number, or *Send again* later.
   With the
   address confirmed, *Turn recovery on* (under *Getting this ID back*) lets
   the relay keep a copy of your key. On another computer, *Recover my
   ChatCube ID* under the sign-in card asks for your e-mail address (the
   relay is the one in *Settings > Networks > Relay*), and the relay e-mails a link there. Open it, press *Yes - sign
   that computer in as my ChatCube ID* on the page, and ChatCube - which
   has been waiting - signs in as you by itself: same ID, same contacts. You
   get an e-mail whenever it happens. The window says the price plainly:
   whoever runs the relay can read that copy, and whoever can read your
   e-mail can recover your ID - so turn it on only with a relay you trust,
   and keep the mailbox safe. Without it, an ID lost with the last computer
   that has it cannot come back (keep the data folder in your backups). The relay must
   be set up for it - an SMTP server and a recovery key
   ([`Server/ChatCubeRelay`](../../Server/ChatCubeRelay/README.md), *Account
   recovery*); one that is not says so. A recovered ID starts with
   no password and no authenticator on the new computer: those are each
   computer's to choose.

   **Making an ID may take a moment.** A relay that was asked for many IDs
   from your network (a school, or somebody making them by the thousand)
   makes one only for a computer that solves a puzzle first - a third of a
   second of computing as a rule, more the more IDs the network asked for.
   ChatCube does it by itself while the sign-in page says it is connecting
   (relay 1.19.0, [*UltraShield*](../../Server/ChatCubeRelay/README.md)). It
   is not a test of you: no pictures, nothing to type.

   **Without the mailbox: your phone number.** If you cannot read the address
   any more, type your ID's confirmed phone number into *Recover my ChatCube
   ID* instead (with `+` and the country's code): the relay texts the link.
   A phone number can come into other hands - a carrier gives it to whoever
   asks convincingly, and to its next customer - so confirming that link
   does not hand the ID over at once. The relay waits a day. Meanwhile every
   device signed in to the ID asks *Stop the recovery?*, and the ID's e-mail
   address gets a link that stops it; the computer that asked says when the
   ID arrives and signs in by itself then, also when ChatCube was closed in
   between. If you are asked and it was not you, stop it and take the number
   out of your profile: somebody else reads its SMS (relay 1.19.0,
   [*By the phone number*](../../Server/ChatCubeRelay/README.md)).

   You need not keep the page open for that day. Where there are other
   messengers, *Close and keep waiting*, Escape or the window's x takes you
   back to them and the recovery goes on: the notice over the chats says when
   the ID arrives, and *Recover my ChatCube ID* there opens the window again
   where it stood. *Cancel the recovery* gives it up - the ID does not come to
   this computer then, and asking again starts another day. Should you find
   your main device meanwhile, *Link this device* takes its place.

   **Your ID on a computer that is none of its devices.** An ID that was on
   two computers before devices had keys of their own (a copied data folder,
   an earlier recovery) has one of them as its main device: the one that
   started first since. The other one shows its chats and is not let in; the
   notice over them says so and offers both ways out. *Link this device*
   shows a pairing code, as on a new device, for *Settings > Networks >
   Devices* on the main device: then both are in use. *Recover my ChatCube
   ID* makes this computer the main device, by a link e-mailed to your ID's
   address, and the other one is out until it is linked. Recovery need not
   have been turned on for that, because this computer still has your ID's
   key; the address has to be confirmed (relay 1.17.0). If your ID had
   another main device before, that one has the key too, so this works once
   none of your devices was connected for seven days; and if you have a
   logout confirmed by an authenticator, the page asks for its code. The chats on this computer, its
   password and authenticator, and the messages that waited to be sent stay.

   Both open in a window of their own, beside the chats: the other messengers
   stay in use while you wait for the link or type the pairing code. *Cancel*,
   Escape or the window's x ends it at any step and leaves everything as it
   was - but for a recovery by the phone number, which goes on without the
   window (above). (On a phone the page takes the screen, with *Back to the
   chats*.)

   **No ChatCube ID on this computer, and other messengers on it** - the ID
   was removed on your main device, say. Your other messengers' chats stay,
   and sign in at the next start as well. The notice over them has the ways
   to have an ID here again: *Link this device*, *Recover my ChatCube ID*, or
   *Make a new ChatCube ID instead*, which is made on the first page, with
   *Back to the chats* on it.
3. **Copy** your ID and send it to the people who should reach you; paste
   theirs into *Contact's ChatCube ID* and press **Add**. People on your
   network are listed under *On this network* - **Add** takes them over
   without typing anything. The person you add is told: your chat appears in
   their list at once (or at their next sign-in), before you write - as a
   request they answer.
   **Someone new writes to you.** Knowing your ID lets a person ask, no
   more. Their chat says *Wants to chat with you*, and where the message
   field would be are their name, their ID and three buttons: **Accept**,
   **Delete** and **Block**. Until you accept they do not see whether you
   are online or when you last were, that you read what they wrote, or your
   picture; they cannot
   call you or learn your computer's address on the internet, and of what
   they send, ten short messages are kept (a file only by its name). Being
   put into a group by somebody who is no contact of yours asks in the same
   way. When a name is one another contact already has, the beginning of the
   ID stands beside it. Writing to someone first, or adding their ID, is an
   acceptance too.
   **Report…** beside them sends the request and what they wrote to the
   people who run the relay (*Report…*, below). **Block** - there, or in any
   ChatCube chat's right-click menu - deletes
   the chat on this computer and lets nothing of theirs reach you. They are
   not told. *Settings > Messages > Blocked people* lists them, each with
   **Unblock**; after that they have to ask again.
4. **Group** (beside *Add messenger*) opens the new group's form over the
   chat list: a name, the **Members** to tick - everyone you have a chat
   with on a network that makes groups, with the network beside each name
   when there are several - and, under them, the IDs of anyone else,
   separated by commas. A group is on one network: ticking someone greys
   out the people of the others. **Create group** makes it. While the form is open the **Group** button
   reads **Chats**, with an arrow back: it, **Cancel** or Escape closes the
   form and leaves the chats as they were.
   **Public groups** under it lists the ChatCube groups anyone may join -
   the biggest first, with how many are in each - and **Join** puts you in
   one at once, no invitation needed (what was written before you joined is
   not shown). A group of your own becomes one with *Make public* in its
   menu, and *Make private* takes it off the list; its messages stay
   end-to-end encrypted either way. A public group holds up to 256 people,
   and someone you take out of it cannot join again by themselves. Needs a
   relay of version 1.5.0 or later.
   **Who is in a group is signed by its members.** The chat says who added,
   removed or left; your messages are encrypted for the members the group's
   own signed list names, and for nobody else. When the server lists someone
   no member added, the chat says that too, and they are sent nothing. This
   needs a relay of version 1.8.0 or later and a ChatCube that signs:
   someone with an older one still reads and writes in the group but cannot
   change its members. On an older relay, a person who appears in a group is
   at least announced in the chat.
   **Add messenger**, beside *Group*, connects another network. Its menu
   lists, with logo and name, the messengers that are not connected yet -
   Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP, IRC, those
   whose module is installed - and the one you choose signs in in a window
   of its own, over the main one; the window closes by itself once you are
   signed in (also after the Telegram or Signal QR code was scanned), and
   Escape or its close button puts it away before. A connected messenger
   leaves the menu and has a row above the chat list instead - and ChatCube's
   own chats have one too from then on. The chats of all your messengers
   are in the one list, each with its messenger's logo on a small disc at
   the lower left of its picture (the person's presence has the right), and
   the open chat has it before its name at the top; a messenger row's logo
   and name are a switch that narrows the list:
   switch *Telegram* on and the list shows the Telegram chats only, switch
   *Matrix* on as well and it shows both, switch them off again for every
   chat. Beside the name the row says how many messages are new in its
   chats (*3 new messages*; *No new messages* otherwise), and while one of
   those messages is less than half an hour old the count blinks - so a
   messenger the list leaves out still shows when something came. A click
   on the count switches to that messenger as a click on its name does. The arrow at the end of the row opens its menu: *Open the newest
   unread chat*, *Sign out*, and for Matrix the room keys. With every
   messenger connected the button goes. A session that ended elsewhere says
   so in the status line, and the messenger is back in the menu to sign in
   again.
   **Matrix** signs in to a Matrix homeserver (`matrix.org`, or your
   own) with your user name and password; your Matrix rooms then sit in the
   same list, and a Matrix ID (`@name:server`) in *Add* or *New group* goes
   there. Encrypted rooms work as in Element, and the rooms ChatCube starts
   are encrypted (*end-to-end encrypted* under the name). Signed in, the
   menu of the Matrix row (its arrow) has **Export keys** / **Import keys**: a
   passphrase-protected file of the room keys, the one Element reads and
   writes, so a new device can read the messages from before it.
   **Telegram** signs in with your phone number: ChatCube asks for
   the code Telegram sends, then your two-step password if you have one (a
   new number asks for your name). Telegram also wants this application's
   API ID and hash from my.telegram.org: your relay hands them out when it
   has them (`CHATCUBE_RELAY_TELEGRAM_API_ID` / `_HASH` in its `.env`), and
   the two fields appear only when it does not, or when there is no relay.
   The status line at the bottom keeps one entry per network - *ChatCube:
   connected · Matrix: signed in as @you:matrix.org · Telegram: waiting for
   the network…* - beside what your last action said, so it shows what
   Telegram is doing while you wait, and a step Telegram does not answer
   within 45 seconds says so instead of waiting forever. The form says where the code went: as a
   rule Telegram sends it as a message to the Telegram apps where your
   number is already signed in - look in the "Telegram" chat on your phone,
   not for an SMS - and only offers SMS or a call for some numbers; when it
   does, a button under the code field asks for it that way. When no code
   comes at all - Telegram has delivered none to third-party applications
   for stretches since early 2026 - *Scan a QR code instead* (also *Sign in
   with a QR code instead* at the start) shows a QR code: scan it with the
   Telegram app on your phone (Settings, Devices, Link Desktop Device) and
   ChatCube is signed in with no code, after your two-step password if you
   have one. Your
   Telegram chats join the list; `@username`, `t.me/name` or `+phone` in
   *Add* or *New group* goes to Telegram.
   **Mastodon** asks for your server (`mastodon.social`,
   or any other) and opens its own sign-in page in your browser: you sign
   in there and allow ChatCube, and ChatCube is signed in - your password
   never passes through it. Your direct messages (statuses "only for the
   people mentioned") join the list, one chat per set of people however
   many threads they are; `@user@server` or a profile's address
   (`https://server/@user`) in *Add* or *New group* goes to Mastodon.
   Messages are text, pictures, videos and sound - Mastodon takes no other
   file - and come every few seconds (ChatCube asks the server; Mastodon
   has no typing, read ticks or calls).
   **Mattermost** and **Zulip**, the team chats, ask for your server, your user name or e-mail (Zulip: the e-mail) and
   your password; a Mattermost account with two-factor sign-in then asks
   for the code from your authenticator app. Mattermost brings your direct
   and group messages and your teams' channels (`Town Square (Team A)`),
   replies as threads; Zulip your direct and group messages and every topic
   of your streams (`#general > greetings`) as a chat of its own, news the
   moment it is sent. Files of any kind go both ways. An address in *Add*
   that more than one signed-in network takes - `@user` on Telegram and
   Mattermost, an e-mail address on Zulip and Mattermost - asks which; when
   none of them is signed in it names them.
   **Signal** shows a QR code: scan it with the Signal app on your phone
   (*Settings > Linked devices*) and ChatCube becomes a linked device, as
   Signal Desktop is. It needs [signal-cli](https://github.com/AsamK/signal-cli)
   installed (or the address of a signal-cli daemon you run); ChatCube sees
   messages from the moment it is linked. Numbers (`+49 ...`) and Signal
   usernames (`name.01`) can be added.
   **XMPP** takes your address (`erin@example.org`) and password - the server
   is found from the address, or typed in its own field (`chat.example.org`,
   `xmpps://chat.example.org`, or a `wss://` address). ChatCube connects
   over TLS, or through WebSocket where the server offers only that. Your contacts and rooms come along, with the server's history.
   **IRC** takes the server (`irc.libera.chat`; TLS unless it starts with
   `irc://`), your nickname and, for a registered nickname, the password.
   Add `#channel` to join a channel or a nickname for a private chat; the
   network's own conversation shows its notices and takes IRC commands.
   IRC has no files - share a link.
5. What you write stays with its chat: open another chat and the field
   empties, the chat you left says **Draft:** and the first words in the
   list, and opening it again gives back the words, the reply you were
   writing and the files waiting in the strip. An edit you leave unfinished
   is given up, and the words it took the field from are the draft. Drafts
   are kept over a restart, encrypted on disk with the chats ChatCube keeps
   (signed in with a password or a code, ChatCube keeps nothing on disk, and
   a draft lasts until it is closed).

   The icons beside the message field are its features: the paperclip,
   smileys & stickers, a screenshot, a location, a voice and a video
   message. Some are in the field's row, the rest behind the **+** at its
   left, which opens a menu of them (the + is not shown while nothing is
   behind it); *Settings > Display > Feature icons* puts each one in the
   field, behind the +, or away. The smiley opens a grid of the set used
   last - an emoji goes into the text at the caret, a sticker into the
   strip as a 256 x 256 picture - and the arrow beside it lists the sets,
   each by one example (Smileys, Hands, Hearts, Animals, Food & drink,
   Celebrations & things, and the example sticker set *Cubes*). Location
   opens a window with an OpenStreetMap map (UltraCanvasMapView): search a
   place by name or address (Nominatim), click the map to put the pin there
   (it is named by what is there), or press *My position* - where the
   system's location service says this computer is (UltraCanvasGeolocation:
   GeoClue, Location Services, Windows' location; hidden where there is
   none); the wheel and +/- zoom, a drag moves the map. Insert writes
   "📍 the place" and its openstreetmap.org link into the message. In the
   chat any message holding an openstreetmap.org link with a marker shows
   as a map card - the map, its pin and the place's name - and a click on
   the card opens the place in the browser; other programs show the text.
   The map and the search need tile.openstreetmap.org and
   nominatim.openstreetmap.org.
6. **Your spelling is checked while you write** (on a computer; a phone's
   keyboard does that itself): a misspelled word is underlined, and a right
   click on it - or F7 - offers what was meant, *Add to Dictionary* and
   *Ignore*. Code, addresses, @names, #tags and a command like `/join` are
   left alone. The two controls are at the right end of the status line:
   - **Auto-correct** corrects a misspelled word as soon as you typed the
     space, comma or other mark after it, where there is no doubt what was
     meant. It is off until you tick it. Ctrl+Z takes a correction back, and
     that word is then left as you write it. The last word of a message that
     you send with Enter right behind it is not corrected.
   - **The language** beside it. *Auto: Deutsch (Germany)* is the language ChatCube
     found you writing in: after about four words in another one it changes
     by itself. A click on it opens the list; choose a language there and it
     stays, shown without the *Auto*, until you choose *Detect Language
     Automatically* again. The list also has *Check spelling*, to switch all
     of it off, and the *Replacement List* of your own abbreviations, which
     Auto-correct applies.

   The languages are the dictionaries your computer has: those of Windows and
   macOS, and on Linux the installed hunspell ones (`hunspell-de-de`, ...).
   The words you add and the replacement list are shared with the other
   ULTRA OS applications.
   Enter sends, Shift+Enter starts a new line (or Ctrl+Enter sends - see
   *Settings* below). **Up** in the empty field goes to your last message to
   change it (*Edit*, below). A bubble's ticks:
   `…` sending, `✓` waiting on the relay, `✓✓` on the other computer,
   blue `✓✓` read, *Not sent* when it could not go (a click on such a
   message shows why, half a second later - a double click there selects a
   word instead) - and, hovering over the
   message, the same in words (drawn, not typed, so they show on a Windows whose fonts
   have no check mark). The paperclip puts a picture, a video or any file
   in a strip above the message field - so does Ctrl+V with a picture on
   the clipboard (a screenshot, a copy from a browser or a drawing program)
   or a file copied in a file manager, the Screenshot feature (the window
   hides, a window is clicked or an area dragged on the frozen screen), a
   sticker, and files dropped on the
   window (on a chat in the list, that chat opens and takes them; anywhere
   else, the open chat does) - each with a × to take it out again;
   Enter or the send button sends them to the open chat (every network but
   IRC; Mastodon takes pictures, videos and sound only), with what you typed as
   the caption of the first picture or video. A picture goes as an
   optimized copy - a JPEG of at most 2560 pixels a side, so a camera's 14 MB
   picture is less than 1 MB and arrives in a moment; your own file is never
   changed, and a picture the copy would not make smaller goes as it is.
   *Settings > Handling > Transfer images* has it asked each time instead
   (with the size of the original and of the copy, and *Send optimized*,
   *Send original*, *Cancel*), or always sends the original file. To Telegram
   the original goes as a file, since Telegram compresses every photo again;
   and should Telegram not take an optimized picture as a photo, it goes as a
   file by itself, shown with its picture all the same. In a ChatCube Direct
   chat a file of up to 64 MB goes as a message does; a larger one, up to
   2 GB, goes through your ULTRA OS Cloud (*Large files*, below). A photo shows as its picture,
   a video as its preview under a play mark with its length, a file as its
   name and size - an SVG drawing, which goes as a file, with its picture
   over them, as a photo; a click on a picture opens it full size, on a
   video or a file fetches it and opens it. People's Telegram profile
   pictures are their avatars in the sidebar, the header and, in a group,
   beside their bubbles.

   A right click on a message opens its menu. **Reply** answers it: a bar
   over the field shows what you answer (× or Escape gives it up), and your
   message shows it, quoted, at the top of its bubble. The quote names who
   wrote it, over its first words, and shows the picture of a photo or a
   video small beside them (a mark for a file, sound or a place); the bar
   over the field shows that picture too. A click on the small picture opens
   the photo full size, plays the video or opens the file. A click on the
   rest of the quote - or **Go to the replied message** in the menu - goes to
   the message itself, to read all of it: the chat scrolls there and the
   message is lit for a moment. One further back than the messages loaded is
   looked for in the chat's history, and what lies between is shown with it;
   the round button at the bottom right leads back to the newest message.
   (The small picture is there as long as the message replied to is among
   those loaded; in a ChatCube chat, whose history is on this computer, for
   older ones too.)
   **Edit** - or a double click on one of your own messages, or **Up** in the
   empty message field for the last one - puts its words
   back in the field to change; Enter keeps the change, Escape gives it up, and the
   bubble says *edited* on both sides. It works from the moment the message
   shows, also while it says *Sending…*: a large picture or file does not
   have to be uploaded first. The new words go along when the messenger has
   not taken the old ones yet, and follow as an edit when it has. A picture's
   and a video's caption can be changed too, and taken away - in XMPP only
   until it was sent, in Signal while the file is on this computer; IRC has no
   editing. A change the messenger refuses is taken back, and the status line
   says why. **Copy text** copies its words, and those of other messages
   with them (below). A
   picture, a video or a file has **Open** and **Save as** (a copy where you say, fetched first when it
   is not on this computer yet). A picture also has **Copy picture**, which puts
   the picture itself on the clipboard to paste into another program, and
   **Edit in UltraPaint**, which opens a copy of it in UltraPaint - the picture
   in the chat stays as it came. Saved in UltraPaint (Save, not Save as), the
   copy is offered back: it waits over the message field of its chat - the
   one open, or the chat when you next open it - and **Send** shares it, its
   x leaves it out; saved again, the newer picture takes its place.
   **Delete for me** removes a message from
   your side only; **Delete for everyone** removes it from the other side
   too and asks first, since it cannot be taken back. The menu offers what
   the chat's messenger allows for that message. In a ChatCube chat you can
   delete a text you sent for everyone until the other person has read it -
   after that only for yourself - while a picture, a video or a file you
   sent can be taken back at any time, and in a group so can any message of
   yours. A file deleted for everyone is removed from the other person's
   ChatCube as well; a copy they saved elsewhere is theirs. Matrix deletes
   for everyone only; Telegram has both.
   Each day of a chat starts with its **date**, centred between the
   messages. While that line is scrolled out of sight, the date of the
   messages at the top floats at the top centre of the chat instead, over
   them, until the next day's line comes up and pushes it out.
   A chat opens with its newest messages. **Scrolling up** brings the
   earlier ones, a page at a time and before you reach the top, back to the
   chat's first message; you stay where you are reading while they come.
   That holds while a linked device copies your earlier chats from another
   of your devices too: a chat that is open stays where you are reading,
   and what was copied is above it when you scroll up.

   Hovering over a message shows the most used of these as small icons
   standing on its top right corner, over its edge but not its words (under
   it when there is no room above): Reply, Forward, Edit, Copy, Delete and -
   on a picture, a video, a song or a file - Download, which is *Save as*.
   **Copy** there puts the message's words on the clipboard at once. On a
   picture it copies the picture; its words are *Copy text* in the menu.

   **Copy text** in a message's menu chooses messages the way Forward does,
   so that several can be copied at once: a box appears beside every
   message, the one you asked on ticked, and a click on another message
   ticks it or takes the tick away.
   In the field's place a bar says how many are chosen, with a **Copy**
   button: it - or Enter, or Ctrl+C - puts the words of the messages ticked
   on the clipboard, and **×** or Escape stops with nothing copied. One
   message is copied as its words. Several are copied in the chat's order,
   a line each with its time and who wrote it (`[14:05] Anna: the words`),
   and with the date before the time when they are not all of one day - so
   that a stretch of a chat pasted elsewhere still says who said what. A
   message without words (a picture with no caption) cannot be ticked. Part
   of a message's words selected with the mouse is copied at once, as
   before. With the switch in *Settings > Handling > Copy messages* off,
   *Copy text* copies the one message at once, too.

   **Translate** in a message's menu shows it in your language, under its own
   words. It is off until you turn on *Translate messages* in *Settings >
   Handling > Translation*, or download a language there; until then
   *Translate* opens that page. The message is translated on your device - by small
   translation models, no AI chat model and no server - so its words are not
   sent anywhere. What is downloaded is a language, once, and only after
   ChatCube has asked: 36 to 65 MB for most, up to 122 MB for Chinese, Japanese
   and Korean. There are 30 languages: Arabic, Catalan, Chinese (simplified and
   traditional), Czech, Danish, Dutch, English, Finnish, French, German, Greek,
   Hebrew, Hindi, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian (Bokmål), Polish, Portuguese, Romanian, Russian, Spanish, Swedish,
   Thai, Turkish, Ukrainian and Vietnamese. ChatCube finds out which language
   a message is in; where that is not clear (a lone "Tak"), or another one
   is right, choose it in the menu. A message already in your language has no
   *Translate*. A machine makes mistakes, most of all with slang:
   [what it does well and what not](../../Docs/Modules/UltraAI/OfflineTranslation.md#what-it-does-well-and-what-not).
   Not on iPhone and iPad yet.

   A message written in **Markdown** - pasted from a document, a note or an
   assistant's answer - shows formatted: headings, **bold**, *italic* and
   ~~struck~~ words, lists (with ☐ / ☑ for a task list), quotes with a bar
   at their left, `code` and fenced code blocks in the fixed-width font on a
   shade, pipe tables with their columns lined up, and `[label](url)` links
   (which open http and https addresses only). What counts as Markdown: a
   heading, a fenced block, a table, a quote, `**bold**`, `` `code` ``,
   `~~struck~~`, a link or a list of two items or more - a lone `*word*` or
   `_word_`, snake_case names and `2*3` stay as they were written. A
   message taller than the chat should give one - formatted or plain - is
   cut, and ends with **Show the whole message**, which opens it in a window
   of its own: all of it, scrolled there, with **Copy** (and **Save as
   Markdown…** for a formatted one). Such a message's menu has **Show the whole message** and
   **Save as Markdown…** (a `.md` file of its words as they were written,
   named after its first heading); **Copy text** copies it as it was
   written, marks and all, so it pastes as Markdown elsewhere. *Messages >
   Formatting* in the Settings turns it off: every message then shows as it
   was written. It is how ChatCube shows the words - what the network
   carries is the text with its marks, so another messenger shows them as
   they came.

   **Forward** (in the menu and among those icons) chooses messages to send
   on to other chats: a box appears beside every message, the one you asked
   on ticked, and a click on another message ticks it or takes the tick
   away. In the field's place a bar says how many are chosen; **×** or
   Escape stops choosing. Its **Forward** button opens a window over
   ChatCube that asks where they go: first the network, when more than one
   is signed in with chats (with one, that step is skipped); then that
   network's chats, each with a box and its picture, and a search over
   their names. Under the list it shows what is forwarded, a picture beside
   its words, and a field adds a message of your own, which goes after
   them. **Send** sends the messages chosen, in the
   chat's order, to every chat ticked, and then your words; a file not on
   this computer yet is fetched first. They go as new messages from you:
   the networks are not told they were forwarded.

   **Reactions** that people left on a message are shown under its words,
   one small pill per emoji with how many chose it (👍 116 · ❤️ 5), the
   most chosen first, the pills wrapping onto a second row when there are
   many; they change as people react. Every network that has reactions
   shows them (see the table under *The networks at a glance*): a Telegram
   channel's posts their readers' reactions, Telegram's paid star (⭐)
   first; a Mastodon status its favourites as ⭐ (and on Pleroma or Akkoma
   its emoji reactions). An emoji a server made itself (a Mattermost or
   Zulip custom emoji) shows by its name, `:partyparrot:`; a Telegram
   Premium custom emoji is left out.

   On Telegram you react yourself: a click on one of those pills gives the
   same reaction, which is then shown in the accent colour, and another click
   takes it back. For one that is not there yet, **React** - the smiley at
   the start of the icons over a message, or in its menu - lists the emoji the
   chat allows, the most used first. Telegram allows one reaction per message
   (more with Premium), so a new one takes the place of your last. ⭐ is
   Telegram's paid reaction, bought with Telegram Stars: a click on it spends
   nothing and says so - give it in the Telegram app.

   **Report…** in a chat's menu, or in the menu of someone else's message,
   sends it to those who can act on it. For ChatCube's own chats these are the
   people who run the relay (1.18.0 or later). A window asks what is wrong -
   one of the house rules, or something else - and for a few words, and says
   what goes with the report: from a message's menu that message's text, who
   wrote it and when; from a chat's menu no message. Pictures and files are
   never sent, and nobody is told that you reported them. A public group has
   a flag beside **Join** for it. What was decided comes by e-mail.
   A Telegram chat is reported to Telegram's moderators, and Telegram asks
   the questions: first the reason, from its own list in your language, then
   sometimes a few words. Some reasons are about messages rather than the
   whole chat. Choosing one of those from the chat's menu says so, and
   **Report…** on the message itself does it. The status line says when the
   report has gone, and when you cancel, that nothing was reported.

   A web address in a message (`https://…`, `http://…`, or one that starts
   with `www.`) is shown as a link - in the accent colour, underlined - and a
   click on it, or a tap, opens it in your browser. The punctuation that
   ends a sentence is left out of the link, and so is a closing bracket the
   address did not open. Drag across a message's words to select part of
   them: **Ctrl+C** (**Cmd+C** on a Mac), **Copy selection** in the menu or
   the hover bar's Copy then copies only that part, and Escape or a click
   elsewhere lets it go. A double click on someone else's message - or on
   one of yours that cannot be edited - selects the word under it (letters
   and digits of any script, an apostrophe inside a word included; on a
   punctuation mark that mark alone); on one of your own it opens the
   message to edit, and on a link it opens the link once. On a phone or a
   tablet a finger's drag scrolls the chat, so press and hold the message and choose
   **Select text**: its words are all selected, a drag across them chooses
   fewer, and in the field's place a bar offers **Select all**, **Copy** and
   × (done). A double tap on someone else's words starts *Select text* with
   the word under the finger chosen.

   In the message field, and in every other text field, a right click or a
   finger resting on it offers **Cut**, **Copy**, **Paste** and **Select
   All** (on an iPhone or iPad in iOS's own menu); a double tap selects a word.

   A file on its way shows a bar with how far it is (*Sending 42 %*,
   *Receiving 42 %*). Sending never holds up the window: the field is free at
   once and the file goes in the background. A video shows its preview
   picture and length and plays under the messages when clicked, in about
   two thirds of the chat's height. The bar between the two is dragged to
   make the video larger or smaller, and ChatCube keeps the size. The button
   at the end of the player's controls, or a double click on the picture,
   shows it on the whole screen; Esc, the button or another double click
   leads back, Space pauses, ← and → go 5 seconds back and on, and a
   call coming in ends it so that it can be answered.
   The picture is the one the network sends (Telegram, Matrix and Mastodon
   make one on the server or the sender's device; ChatCube Direct carries
   the one the sender's ChatCube made, since its relay only ever sees the
   video encrypted). A video without one gets one made here from its frame:
   at no cost when the video is here already (one you sent or played), and
   otherwise fetched in the background for it when *Settings > Handling >
   Video previews* allows its size - videos up to 10 MB by default, or up
   to 50 MB, every video, or none. A preview that is a short clip itself
   (a Telegram sender may give an MPEG-4 one) becomes a picture the same
   way; a song (MP3, OGG, M4A,
   FLAC, WAV ...) plays in its bubble like a voice message.

   The field over the messages searches the chat: what you type finds the
   messages with those words in all of its history, and the list shows only
   them (with how many) until the × shows the whole chat again. Beside it,
   in the same row, a segmented control - *All*, then pictures, videos,
   audio, files and links as icons that name themselves in a tooltip -
   shows only that kind of message, with or without words.

   The microphone beside the field records a **voice message** - the bar in
   its place shows how long, × throws it away, the send button sends it -
   and a voice message plays in its bubble with a click on it (again
   pauses). The camera button records a **video message**: the camera
   opens over the field, its red button records and stops, **Send** sends
   it, **Cancel** throws it away. Both need a microphone (and a camera) the
   system lets ChatCube use. On Matrix and Telegram a voice message is
   theirs too (Telegram's needs the recording in Ogg Opus, which ChatCube
   writes when this build has the Opus encoder; otherwise it goes as a file);
   the other networks get it as a sound file, and IRC takes neither.

7. **Call** rings the open contact, **Video** makes it a video call (1:1;
   the buttons are off for groups and while not connected). A bar across
   the top shows the call: *Accept* / *Decline* when it rings here, *Mute*,
   *Camera off* (video) and *Hang up* during it, with its duration. In a
   narrow window its buttons are icons alone, *Hang up* the last to give up
   its word; the tooltip says it, and a crossed-out microphone or camera is
   one that is off. It
   rings on both sides until it is answered or over: the one called hears
   the ring and sees ChatCube come to the front, the caller hears the
   calling tone (*Settings > Calls and sounds*, below: the devices, the
   sounds, and what an incoming call does). A video
   call shows the other person large and you, mirrored, small; when one of
   you turns the camera off the other sees "camera off" instead of a frozen
   picture. A microphone or speaker that cannot be opened, or that goes
   silent during the call - the headset was unplugged - is said in a red
   strip under the bar (*No microphone: you are not heard*), the call going
   on; *Look for devices again* there opens the headset again once it is back,
   or the system's own devices. A speaker is missed only while the other
   side is heard: until then nothing plays that could stop. A video call to a
   ChatCube that cannot show video (its FFmpeg has no VP8) goes on as a voice
   call, both sides told so. A call that never connects (after 20 seconds:
   *The call could not connect*) between two different networks usually
   needs a TURN server, which the relay hands out when its deployment sets
   one (`CHATCUBE_RELAY_TURN_URLS`, `Server/ChatCubeRelay/README.md`); the
   message says so when the relay gave none, and the relay's `/healthz`
   says whether it has one. Signed in on several ChatCubes, all of them
   ring; the one that answers or declines stops the others.
   **Share screen** in the bar - once the call is answered - shows the other
   person your screen: a menu asks what, **The whole screen** (with several
   monitors, each by its picture - a laptop, a monitor on its stand - its
   number, name and size) or **A window or an area…**, which
   hides ChatCube and opens the screenshot's picker (click a window, drag an
   area, Enter for the whole screen, Escape to give up). About ten pictures
   a second go out, at up to 1920 × 1080 and sharper than a camera's, so
   text can be read; your camera, if it was on, waits meanwhile. Your own
   small picture shows what goes out, the bar says *Sharing your screen*, and
   **Stop sharing** ends it (so does hanging up). A window picked is
   followed: moved or resized, what goes out moves with it (looked up every
   second; closed, the share ends), and on X11 what lies over it is shared
   too. The other person's screen takes most of the window, under the bar's
   *... is sharing the screen*; a double-click on it shows it across the
   whole window, the chat out of the way, until another double-click or
   Escape - for small text, and for a camera's picture too. It works in a
   voice call too, with someone whose ChatCube can show a screen; with an
   older ChatCube, in a video call only (it shows your screen where your
   camera was). Where the screen cannot be captured (Android, the browser)
   there is no button.

8. **A right-click on a chat** in the list opens its menu, and leaves the
   open chat as it is. Every chat: *Open*, *Mark as read* / *Mark as
   unread* (a dot until you open it), *Pin to top* / *Unpin* (pinned
   chats stay first, with a pin) and *Mute* / *Unmute* (a muted chat shows
   a bell crossed out and its count in grey, and announces nothing - see
   *New messages* below). A person: *Voice call*, *Video call*,
   *Copy ChatCube ID* (*Copy address* on the other networks), *Add to
   group*, *Block* (ChatCube: see *Someone new writes to you* above) and
   *Delete chat* - the chat and its messages go from this
   computer; they keep theirs. A group: *Members*, each with *Send a
   message*, *Copy ID* and, for the group's owner, *Remove from group*;
   *Group settings…*, *Add members*, *Rename group*, *Make public* /
   *Make private* (the owner's, ChatCube groups) and *Leave group*.
   **Group settings…** opens the group's editor: its name and, for a
   ChatCube group, a description (what it is about, up to 500 characters -
   shown when its name is hovered, and under *Public groups*), *Make public*
   / *Make private*, and every member with **Message** and, for the owner,
   **Remove** and **Block** - the members in a list that scrolls, with a
   search over it that finds them by name. Someone removed may come back (*Join*, or a
   member adds them); someone blocked is taken out and kept out until the
   owner unblocks them in the editor's *Blocked* list. *Block* is offered
   for ChatCube groups and for Telegram groups, where it is Telegram's ban
   (the *Blocked* list there is a supergroup's banned members). In a private group
   any member changes the name and description; in a public one, the owner. What the chat's network
   cannot do is not offered, and what it refuses the account (in most
   Telegram groups only administrators rename or take people out) says so
   on the status line. **Add members** (in the menu, and in the editor)
   opens a small window with the people of your chats on the group's
   network who are not in it yet, to tick, and a field for anyone else's
   ID or address; *Add* adds them all, and if the network refuses, the
   window says why and stays open. Pins, unread marks and muted chats are kept in the
   settings file.

   **Who a chat is with**: a click on the picture or the name over the open
   chat. For a group it opens the same *Group settings*; for a person their
   info - the picture, the name, the ChatCube ID (or the address on another
   network) with a button that copies it, whether they are online, and when
   they last were: *Today at 14:05*. ChatCube's relay (1.7.0 and later) says
   that for ChatCube contacts, Telegram and Matrix for theirs; it is *not
   known, or not shared* for someone who hides it, who has not been online
   since the relay was updated, or whose network does not say. It follows
   them while it is open.

   For a ChatCube contact the window also has a **security code**: 60 digits
   made of both people's keys. Read it to each other, face to face or in a
   video call; when both of you see the same one, what you write reaches this
   person and nobody in between. *We both see this code* keeps that on this
   computer with the day, and the chat says *verified* beside online or
   offline; *Undo* takes it back. Do not send the code in the chat it is
   about. The window also says when every message between you has a key of its
   own, so that a key stolen later does not open old messages (*Building and
   running*).

9. **Settings** - the gear beside the copy button at the top of the sidebar
   - opens a window laid out as UltraFiler's: the sections on the left, the
   chosen page on the right, *Restore defaults* and *Close* at the foot.
   *General*: the startup - *Manually* (when you open it) or *When the
   computer starts* (minimized, as you sign in). That choice is kept in the
   computer's own list of programs that start at sign-in (the Task Manager's
   Startup tab, macOS Login Items, `~/.config/autostart`), not in
   `settings.json`, so switching it off there shows here too.
   *Appearance*: the look - System, Light or Dark, shown at once - and how
   times and dates are written (`14:05` or `2:05 PM`; `31.10.2026`,
   `2026-10-31` or `10/31/2026`). *Display*: the feature icons - for each,
   in the message field, behind the + button, or not shown. *Messages*: whether Enter or Ctrl+Enter
   sends, and whether typing is shown to the other side and to you. Someone
   typing shows in the chat's header and in its row of the list, in the
   accent colour - in a group with their name ("Anna is typing…", "Anna and
   Ben are typing…"). *Messages > New messages*: how a message that comes
   while you look elsewhere is announced, each switch on its own - a
   **sound** (a short chime, for a message in another chat or while ChatCube
   is not in front), a **notification on the desktop** (the sender, the
   group and the start of the message; a click opens the chat, and opening
   the chat takes it away) and the **taskbar** (the button flashes, or the
   Dock icon bounces once, and the number of unread messages shows on the
   button on Windows, on the Dock icon on macOS and in the title -
   "(3) ChatCube" - everywhere). Nothing is announced during a call (one
   ringing too) - the count goes up quietly - nor for a muted chat, whose
   messages are not counted on the taskbar or in the title either.
   The sound is the one the *Sounds* page below sets for *A message came*:
   the switch here turns it off and on.
   *Messages > Formatting*: whether messages written in Markdown show
   formatted (on) or as they were written.
   *Messages > Last online*: whether others see when you were last online.
   The relay keeps this choice, not `settings.json`: it is your ChatCube ID's,
   on every device. Off, the relay deletes the time it kept and keeps none;
   being online now is shown either way, and you still see when others were.
   *Calls and sounds > Devices*: the **microphone**, the **speaker or
   headphones** and the **camera** a call uses, and the device the ring and
   ChatCube's other sounds play on - each *The system's choice* (whatever the
   computer uses by itself) or one of the devices there are. A change
   applies at once, in a call that is going on too; a device that is
   unplugged stays chosen (*not connected*), with the system's own in use
   until it is back - plugged in elsewhere, it is found by its name. When a
   call cannot open the device chosen, the page and the status line say so,
   and what the call uses instead. *Calls and sounds > Test*: **Test the microphone**
   records five seconds and plays them back on the speaker - a bar shows how
   loud the microphone is while you speak, and ChatCube says when it heard
   nothing or a device would not open; **Test the speaker** plays the ring
   on the call's speaker; **Show the camera's picture** shows what the
   camera sees. Not during a call: the devices are the call's then.
   *Calls and sounds > Incoming calls*: what happens besides the ring when
   someone calls - ChatCube **comes to the front** (out of the taskbar too;
   where the system lets no window do that, its taskbar button flashes), and
   a **notification on the desktop** says who is calling, with *Accept* and
   *Decline* on it, while ChatCube is not in front; it goes when the call is
   answered or over, and a call you missed leaves one of its own. *Calls and
   sounds > Sounds*: what you hear for **someone calling** (the ring, again
   and again until the call is answered or over), **your own call** (the
   calling tone, the same way), **a call that ended**, **a message that
   came** and **a message sent** - each ChatCube's own sound, no sound, or a
   sound file of yours, with *Play* to hear it. ChatCube's own sounds are
   made by the program (nothing to install); a file that cannot be played
   gives way to them.
   *Handling > Transfer images*: whether a picture is sent as an optimized
   copy without asking (the default), after asking with both sizes shown, or
   always as the original file. *Handling > Video previews*: which videos
   that came without a preview picture are fetched in the background to
   show one - never, up to 10 MB (the default), up to 50 MB or every video
   (one whose size the network does not say counts as large). *Handling >
   Copy messages*: whether *Copy text* in a message's menu chooses several
   messages before it copies (on by default). *Handling > Translation*: whether messages are
   translated (off by default; *Translate* in a message's menu opens this
   page until it is on, and downloading a language turns it on), the language to translate into, and the languages
   loaded on this device, each to download or remove - English is always
   loaded.
   *Networks*: where each network stands (and the version of its module),
   your ChatCube ID to copy, signing out of any other network you are signed
   in to, and whether the people on this network are
   listed in the sidebar. *Networks > Cloud storage*: signing in to your ULTRA
   OS Cloud, how much of it is used and how much of that by ChatCube, whether
   files over 64 MB go through it, and whether what ChatCube stored there is
   deleted after a time (*Large files*, below). *Extras*: the data folder, to open or copy;
   *Delete my ID* - on the main device, for good: the ID and what the relay
   keeps for it, and the key, the contacts and the ChatCube chats on every
   device (relay 1.18.0; without ChatCube, the relay's page `/delete-id` does
   it by e-mail) -; and *About*: the version, the terms of service and the
   privacy declaration. A change applies at once and is kept in
   `<settings folder>/ChatCube/settings.json` (`~/.config/UltraCanvas`,
   `%APPDATA%\UltraCanvas`, `~/Library/Application Support/UltraCanvas`).

### Large files

A file over 64 MB to a ChatCube Direct chat goes through **your ULTRA OS
Cloud**, the storage of your ULTRA OS account. How large it may be is part of
the storage plan: up to 2 GB with a paid one, unless the store's operator set
another size. Without one ChatCube sends up to 64 MB, as before.

- **Once:** *Settings > Networks > Cloud storage > Sign in* opens your
  account's page in the browser. Sending a file that needs it says so too, and
  leads there; the file waits in the strip meanwhile.
- **It is encrypted on this computer**, with a key drawn for this one file. The
  key goes to the chat in the encrypted message and nowhere else: the storage
  has bytes under a name of chance, and neither it nor ULTRA OS can open them
  or see the file's name.
- **Your other devices can fetch it too**, also one you link later and copy
  your chats to: ChatCube keeps the key with the message, in its encrypted
  record, until the message is deleted. No other device has to be switched on.
- **Whoever receives it needs no account.** They see the message at once and
  the file is fetched when they open it. A download that breaks off goes on
  where it was; an upload that breaks off is sent again from its beginning, by
  itself. Both go on after ChatCube was closed.
- **It stays in your storage, and counts there,** until you delete its message
  for everyone - or by itself after 30 days, 90 days, half a year or a year,
  when you choose so on the same page. Then it can no longer be fetched; who
  has it already keeps it. *Delete for me* leaves it for the others.
- A plan that ends takes nothing away: what was sent can still be fetched.
- A ChatCube from before this shows a line of text in the file's place, saying
  that it needs a newer one. On a phone, ChatCube fetches large files and does
  not send them yet.

## The networks at a glance

What each network does in ChatCube - ✓ yes, – not there (the network has
no such thing, or ChatCube does not do it yet):

| Network | Sign-in | Files | Edit, delete | Replies | Reactions | Typing | Read ticks | Groups | Calls | End-to-end | Search |
|---|---|---|---|---|---|---|---|---|---|---|---|
| ChatCube Direct | your key on this computer | ✓ | ✓ | ✓ | – | ✓ | ✓ | ✓ | ✓ voice, video | ✓ | ✓ |
| Matrix | homeserver, user, password | ✓ | ✓ | ✓ | shown | ✓ | ✓ | ✓ rooms | – | ✓ encrypted rooms | ✓ |
| Telegram | phone number, code | ✓ | ✓ | ✓ | ✓ shown and given | ✓ | ✓ | ✓ | – | – | ✓ |
| Mastodon | the server's page in the browser | pictures, videos, sound | ✓ | ✓ | shown: favourites (⭐); emoji on Pleroma, Akkoma | – | – | ✓ several people | – | – | ✓ |
| Mattermost | server, user, password (MFA) | ✓ | ✓ | ✓ threads | shown | ✓ | – | ✓ channels | – | – | ✓ |
| Zulip | organization, e-mail, password | ✓ | ✓ | – (quotes) | shown | ✓ | – | ✓ stream topics | – | – | ✓ |
| Signal | QR code (signal-cli) | ✓ | ✓ | ✓ | shown | ✓ | ✓ | ✓ | – | ✓ | what this ChatCube saw |
| XMPP | address, password | ✓ | ✓ | ✓ | shown (XEP-0444) | ✓ | ✓ | ✓ rooms | – | – (TLS to the server) | ✓ |
| IRC | server, nickname | – | – | ✓ | shown (IRCv3 servers) | ✓ | – | ✓ channels | – | – | ✓ |

What to type in *Add* for each: a ChatCube ID; `@name:server` (Matrix);
`@user`, `+49 …` or a t.me link (Telegram); `@user@server` (Mastodon);
`@user` or an e-mail (Mattermost); an e-mail (Zulip); `+49 …` or a
username `name.01` (Signal); `name@domain` (XMPP); `#channel` or a nickname
(IRC). An address more than one signed-in network takes asks which.

## Building and running

ChatCube builds with the framework (`BUILD_CHATCUBE`, on by default) and needs
UltraIM, UltraRTC (OpenSSL) and UltraNet; the provider modules are built next
to it in `<build>/Plugins/UltraIM/`. Only the modules in use are loaded:
ChatCube Direct, and the networks signed in to (UltraIM keeps them in
`ultraim-providers.txt` in ChatCube's data folder); another network's module
is loaded when it is chosen under *Add messenger*, and one signed out of is not loaded at
the next start. Matrix encryption needs a Rust toolchain
(cargo) at build time; without one the Matrix module cannot open encrypted
rooms. Telegram needs `libtdjson` from TDLib (Telegram Database Library) at
run time, not at build time: the configure step fetches TDLib 1.8.69 prebuilt into
`<build>/Plugins/UltraIM/tdlib/` (`cmake/UltraCanvasTdlib.cmake`; Linux
x86_64 and aarch64, macOS arm64, Windows x64; `ULTRAIM_TDJSON_FILE` for one
of your own, `ULTRAIM_FETCH_TDLIB=OFF` to skip) and the packages ship it;
elsewhere ChatCube looks on the system's library path. Where
`ULTRAIM_TDJSON_PATH` is set, the libtdjson it names is used instead of all
those, and no other: if it does not load, signing in to Telegram says so. To
try the Telegram side without Telegram, point
`ULTRAIM_TDJSON_PATH` at the test build's `libfaketdjson`
(`<build>/Tests/UltraIM/fake-tdjson/`): any number, code `12345`, and
`FAKE_TDJSON_ACCOUNTS="15550001:Echo:echobot:"` gives you someone who
answers. `CHATCUBE_PLUGIN_DIR` points it elsewhere.
Its data - the identity's key vault, contacts, history - is in the per-user
data folder (`~/.local/share/ChatCube`, `%APPDATA%\ChatCube`,
`~/Library/Application Support/ChatCube`), readable by you alone. ChatCube's
own contacts and messages (`direct/direct.sqlite3`) are encrypted with a key
that is in the vault: with a password or an authenticator set, they open
only once you are signed in. A history from an earlier version is encrypted
at the first sign-in. The pictures and files you received (`direct/media`)
are not encrypted, so that other programs can open them. What of it protects
you from what: without a password, someone who can read all of the folder
can also open the vault - set one (*Edit profile*) on a computer others can
get at.

Every message between two ChatCubes has a key of its own, thrown away once the
message was read - made with X25519 and ML-KEM-768, which a quantum computer is
not known to break. So whoever recorded your encrypted messages and gets hold of
your key or your computer later does not open them; what they do find there is
the history you keep (above). Each message is sealed for one device, by the
device that writes it: your ID's key signs the list of your devices and no
message, and ChatCube and its server (relay 1.11) are updated together.
How it works and where it ends: `Docs/Research/ChatCubeDirectPlan.md`, section 4.

`ChatCube --minimized` starts with the window minimized, so messages
arrive in the background - what *Settings > General > Startup* puts in the
computer's startup list, and what UltraDesktop's *Start with the desktop*
asks for (a running copy is left alone; a second start would only bring
its window forward).

`ChatCube --relay <url>` sets the relay (*Settings > Networks > Relay*)
before it starts, and keeps it there, as the Settings window would - how the
Android emulator test points ChatCube at a relay on the CI runner
(`scripts/android-emulator-chatcube.sh`).

`ChatCube --dark` is the dark look whatever Settings chose; the light one is
the default. Both are
one theme (`ui/ChatCubeTheme.h`: the ChatCube green on warm neutrals, the
avatar palette, the bubble and presence colours), so every element of the
window and everything the lists paint themselves take their colours from
the same place.

When a sign-in does not go through, `ChatCube --debug` says on stderr what
the networks do - the relay's answers, every object sent to and received
from TDLib (types and errors, never a number, code, password or message) -
and `ChatCube --log <file>` appends the same to a file
(`ULTRACANVAS_DEBUG_LOG` does either without the option). TDLib's own log
is `telegram/tdlib.log` in the data folder, always.

### Trying it alone

`chatcube-peer` (built with the app) is a second ChatCube identity on the
command line:

```bash
# a relay on this machine
cd Server/ChatCubeRelay && python3 -m venv .venv && .venv/bin/pip install -e .
CHATCUBE_RELAY_DB=/tmp/relay.sqlite3 .venv/bin/chatcube-relay &      # http://127.0.0.1:8790

# Bob, who answers everything for ten minutes
build/chatcube-peer --relay http://127.0.0.1:8790 --data /tmp/bob --name Bob --create --print-id
build/chatcube-peer --data /tmp/bob --add <your ChatCube ID> --echo 600
# ... with a face: --picture sets Bob's profile picture (a square JPEG,
# PNG or WebP of at most 32 KB) and sends it to his contacts
build/chatcube-peer --data /tmp/bob --picture bob.jpg --echo 600
```

A relay that can send e-mail lets Bob chat once his address is confirmed: give
it with `--email bob@example.org` beside `--create` and open the link - with
`CHATCUBE_RELAY_OUTBOX` it is in that file - or start the relay with
`CHATCUBE_RELAY_REQUIRE_EMAIL=0`. The relay above sends none and asks for none.

Then add Bob's ID in ChatCube and write to him. He accepts whoever asks;
with `--no-accept` he leaves them waiting. Added by him first, he is the one
who asks: *Accept* is where the message field would be.

### Screenshots without a display

`Apps/ChatCube/tools/screenshot.sh [--dark]` does the above by itself under
Xvfb: it starts a relay and Bob on this machine, drives ChatCube through
XTest (`tools/xinput.c`, built once into the build directory) - sign in as
Alice, add Bob, two messages each way, open Edit profile - and writes
`signin.png`, `empty.png`, `chat.png`, `message-menu.png`, `reply-bar.png`,
`reply.png`, `edit.png`, `edited.png`, `search.png`, `add-messenger.png` (the
Add messenger menu), `account-window.png` (a messenger's sign-in window) and
`profile.png` (and the list's menus) to `<build>/chatcube-screenshots/<look>/`
(`--out` elsewhere). For looking at a change to the window by eye and for
pictures in the docs. It needs `xvfb-run`, ImageMagick's `import`, a C
compiler with the libX11 and libXtst headers, and the relay's `.venv`.
The clicks are at fixed places in the window, so a change to the sign-in
card or the sidebar moves them; the pictures then show where they landed.

## Files

| | |
|---|---|
| `main.cpp` | start-up: UltraNet, UltraRTC, UltraIM with the UI-thread dispatcher, provider modules |
| `ui/ChatCubeWindow.*` | the window: sign-in page (a new ID, or the password and code a protected one asks for), sidebar, conversation pane, UltraIM events |
| `ui/ChatCubeTermsPage.*` | the terms and the house rules on the way to a new ID, and when they have changed |
| `ui/ChatCubeRules.*` | the house rules, the reasons of a report, and the terms and the privacy declaration as Markdown |
| `cmake/ChatCubeLegalTexts.cmake` | puts those texts from `Docs/Legal` into the program |
| `ui/ChatCubeLegalWindow.*` | the terms or the privacy declaration to read, in English or German |
| `ui/ChatCubeReportWindow.*` | Report… for ChatCube's own network: the reason, a few words, what is sent |
| `ui/ChatCubeGroupWindow.*` | Group settings: the name and description, public or private, the members and those blocked |
| `ui/ChatCubeUserWindow.*` | who a chat is with: the picture, name, ID, online or not, last online, the security code to compare |
| `ui/ChatCubeMessageWindow.*` | a message whole, in a window of its own: formatted when it is Markdown, Copy, Save as Markdown |
| `ui/ChatCubeScreenShare.*` | the screen shared in a call: an area captured about ten times a second on its own thread and sent |
| `ui/ChatCubeMarkdown.*` | a message written in Markdown read into its words and their styles (the bubbles draw them) |
| `ui/ChatCubeTranslation.*` | messages translated on this device with UltraAI's offline translator: the languages fetched and removed, what is shown under a message |
| `ui/ChatCubeForwardWindow.*` | Forward: the network, then the chats to send the chosen messages to, and the words to go with them |
| `ui/ChatCubeProfileWindow.*` | Edit profile: the name, e-mail and phone, and how signing in is protected (the UltraAuthenticator QR code) |
| `ui/ChatCubeControls.*` | the elements in ChatCube's look, shared by both windows |
| `ui/ChatCubeViews.*` | list models and delegates: conversation rows, chat bubbles, date separators |
| `ui/ChatCubeSettings.*` | the preferences the Settings window sets, in `settings.json` |
| `ui/ChatCubeCloud.*` | large files through the ULTRA OS Cloud (UltraCloud): the sign-in, what the plan has, storing, fetching and deleting them for ChatCube Direct (`IUltraIMFileStore`) |
| `ui/ChatCubeAlerts.*` | a new message, someone calling and a missed call announced: the desktop notification over UltraMessage, a click on it, Accept and Decline on a call's |
| `ui/ChatCubeSettingsWindow.*` | the Settings window: the tree of pages, each page, Restore defaults |
| `ui/ChatCubeFeatures.*` | the feature icons around the message field and where each one is (the field, behind the +, off) |
| `ui/ChatCubeEmoji.*` | the smiley button's sets and picker: the emoji grids, the sticker grid, the list of sets by example |
| `ui/ChatCubeLocationWindow.*` | Insert a location: Nominatim search, the map with its pin (UltraCanvasMapView), My position (UltraCanvasGeolocation); the location text and its parsing for the map cards |
| `ui/ChatCubeTheme.*` | the look: the light and the dark theme, avatars, icons, the colours the views paint with |
| `ui/ChatCubeSounds.*` | the ring, the calling tone, a call ended, a message in and out: each event's own sound made as a WAV, the choice per event, the thread that plays them |
| `ui/ChatCubeSpelling.*` | the message field's spelling: the marks, Auto-correct, the language found or chosen, and their two controls at the status line |
| `ui/ChatCubeCallDevices.*` | the microphones, speakers and cameras there are, the ones chosen handed to the calls, the microphone's echo test and the camera's picture |
| `linked/ChatCubeLinkedProviders.*` | Android and iOS: the providers linked into the app, registered with UltraIM at start |
| `android/`, `ios/` | the Android library's packaging, and the iOS app's notes |
| `peer/main.cpp` | `chatcube-peer` |
| `tools/screenshot.sh`, `tools/xinput.c` | screenshots of the app under Xvfb, driven through XTest |

Version: `Docs/ChatCube/CHANGELOG.md` (first line).

### Animated stickers

Telegram's animated stickers and animated emoji (`.tgs`, Lottie) play in
their bubble, drawn by rlottie. CMake uses the system's rlottie where there
is one (`librlottie-dev` on Debian / Ubuntu) and reports
`ChatCube: rlottie <version>`; elsewhere (Windows / MSYS2, macOS: neither
packages it) it builds the copy in `UltraCanvas/third_party/rlottie` with
ChatCube and reports `ChatCube: rlottie BUNDLED`. `-DCHATCUBE_BUNDLED_RLOTTIE=OFF`
leaves that copy out; ChatCube then shows the sticker's still picture, or
the emoji itself.
